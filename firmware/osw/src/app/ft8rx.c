// FT8 reception in the radio, see ft8rx.h. bp_decode follows ft8_lib's (lib/ft8_lib/ft8/ldpc.c, MIT, Copyright (c)
// 2018 Kārlis Goba), with its messages in the decoder's memory and a stop once it gets no closer.
// SPDX-License-Identifier: MIT
#include "ft8rx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "fft.h"
#include "ft8/constants.h"
#include "ft8compat.h"
#include "ft8/decode.h"
#include "ft8/encode.h"
#include "ft8/ldpc.h"
#include "ft8/message.h"
#include "hal.h"
#include "rx.h"

#define SLOT_MS 15000
#define BLOCK_MS 160
#define MIN_BIN (FT8RX_F_MIN * 4 / 25)   // the waterfall's lowest bin of 6.25 Hz
#define MIN_SCORE 10                      // ft8_lib's demo: the least sync score worth a decoding
#define LDPC_ITER 25                      // ... and the LDPC decoder's iterations
#define SCALE 8192.0f                     // the 6.4 kHz samples as int16: the receiver's full scale 1.0
#define BUDGET_US 3000u                   // decoding in a call of ft8rx_poll (one candidate at least)
#define RS_FC 3200.0f                     // the resampler's cutoff [Hz]: flat to 2.8 kHz, what would fold onto
#define RS_BETA 5.0f                      // 200 to 2800 Hz 54 dB down (from 3.6 kHz on)
#define FIRST_DATA 7                      // the first data symbol (after the first Costas array)
// SNR: a bin holds the noise of 4.69 Hz (Hann over 2048 points of 6.4 kHz), and the symbol of a tone fills the
// middle of the two symbols of a spectrum (1.8 dB less than a steady tone). K_SNR: what the tests found besides.
#define SNR_BW_DB 27.27f   // 10 log10(2500 / 4.6875)
#define SNR_FILL_DB 1.76f
#define K_SNR 0.0f

typedef struct {
    char call[12];
    uint32_t hash;   // the 22-bit hash; its age in slots above it
} hash_entry;

enum { DEC_IDLE, DEC_SEARCH, DEC_RUN };

static struct {
    bool on;
    ft8rx_variant variant, next_variant;
    int osr;   // spectra a symbol in the waterfall
    // the memory, carved from the caller's
    uint8_t *wf_mag;
    int16_t *ring;
    cpx *fft;
    float *rs;           // the resampler's phases: (FT8RX_RS_PHASES + 1) x FT8RX_RS_TAPS
    float *tov, *toc;    // bp_decode's messages
    uint8_t *noise;      // each block's noise between the signals (as the waterfall's values)
    ftx_candidate_t *cand;
    ft8rx_msg *msgs, *work;   // the last slot's messages; those of the slot being decoded
    uint16_t *msg_hash;
    int16_t *msg_pos;    // where the decoded candidates were: half blocks, half bins
    hash_entry *hashes;
    ftx_waterfall_t wf;
    // the resampler
    uint32_t rd;   // the receiver's next sample
    float hist[2 * FT8RX_RS_TAPS];
    int hi;        // the newest input in hist (and FT8RX_RS_TAPS above it)
    int rem;       // the next output after the newest input [1/256 of an input sample]
    uint32_t dw;   // 6.4 kHz samples written
    // the blocks
    bool clock, collect;   // the UTC clock is known; this slot's blocks go into the waterfall
    int64_t slot;
    int blocks;
    int64_t next_ms;   // the end of the next block [UTC ms, or hal_ms without the clock]
    // the decoding
    int dec;
    int64_t dec_slot;
    int cands, tried, n_new;
    // the results
    int64_t last_slot;
    int n;
    uint32_t slots, spectra, late, skipped;
} R;

// ---------------------------------------------------------------- callsign hashes (as ft8_lib's demo keeps them)
static bool hash_lookup(ftx_callsign_hash_type_t type, uint32_t hash, char *callsign) {
    int shift = type == FTX_CALLSIGN_HASH_10_BITS ? 12 : type == FTX_CALLSIGN_HASH_12_BITS ? 10 : 0;
    for (int i = 0; i < FT8RX_HASHES; i++)
        if (R.hashes[i].call[0] && ((R.hashes[i].hash & 0x3FFFFFu) >> shift) == hash) {
            strcpy(callsign, R.hashes[i].call);
            return true;
        }
    callsign[0] = '\0';
    return false;
}

static void hash_save(const char *callsign, uint32_t n22) {
    int free_i = -1, oldest = 0;
    for (int i = 0; i < FT8RX_HASHES; i++) {
        hash_entry *e = &R.hashes[i];
        if (e->call[0] && (e->hash & 0x3FFFFFu) == n22 && !strcmp(e->call, callsign)) {
            e->hash &= 0x3FFFFFu;   // heard again: young
            return;
        }
        if (!e->call[0] && free_i < 0)
            free_i = i;
        if ((e->hash >> 22) > (R.hashes[oldest].hash >> 22))
            oldest = i;
    }
    hash_entry *e = &R.hashes[free_i >= 0 ? free_i : oldest];
    snprintf(e->call, sizeof e->call, "%s", callsign);
    e->hash = n22 & 0x3FFFFFu;
}

static void hash_age(void) {   // once a slot: a callsign not heard for 40 slots (10 minutes) goes
    for (int i = 0; i < FT8RX_HASHES; i++) {
        hash_entry *e = &R.hashes[i];
        if (!e->call[0])
            continue;
        uint32_t age = e->hash >> 22;
        if (age >= 40)
            memset(e, 0, sizeof *e);
        else
            e->hash = ((age + 1u) << 22) | (e->hash & 0x3FFFFFu);
    }
}

static ftx_callsign_hash_interface_t g_hash_if = {hash_lookup, hash_save};

char *osw_stpcpy(char *dst, const char *src) {   // for ft8_lib (ft8compat.h)
    size_t n = strlen(src);
    memcpy(dst, src, n + 1);
    return dst + n;
}

// ---------------------------------------------------------------- LDPC (ft8_lib's bp_decode, see the top)
static int ldpc_check(const uint8_t codeword[]) {
    int errors = 0;
    for (int m = 0; m < FTX_LDPC_M; ++m) {
        uint8_t x = 0;
        for (int i = 0; i < kFTX_LDPC_Num_rows[m]; ++i)
            x ^= codeword[kFTX_LDPC_Nm[m][i] - 1];
        if (x != 0)
            ++errors;
    }
    return errors;
}

static float fast_tanh(float x) {
    if (x < -4.97f)
        return -1.0f;
    if (x > 4.97f)
        return 1.0f;
    float x2 = x * x;
    float a = x * (945.0f + x2 * (105.0f + x2));
    float b = 945.0f + x2 * (420.0f + x2 * 15.0f);
    return a / b;
}

static float fast_atanh(float x) {
    float x2 = x * x;
    float a = x * (945.0f + x2 * (-735.0f + x2 * 64.0f));
    float b = (945.0f + x2 * (-1050.0f + x2 * 225.0f));
    return a / b;
}

// Called by ft8_lib's ftx_decode_candidate. The stop: after 8 iterations, when more than 12 checks still fail and
// none fewer did for 4 iterations (a candidate that is no signal no longer takes all 25).
void bp_decode(float codeword[], int max_iters, uint8_t plain[], int *ok) {
    float(*tov)[3] = (float(*)[3])(void *)R.tov;
    float(*toc)[7] = (float(*)[7])(void *)R.toc;
    int min_errors = FTX_LDPC_M, best_iter = 0;
    for (int n = 0; n < FTX_LDPC_N; ++n)
        tov[n][0] = tov[n][1] = tov[n][2] = 0.0f;
    for (int iter = 0; iter < max_iters; ++iter) {
        int plain_sum = 0;   // the hard decision (tov = 0 in the first iteration)
        for (int n = 0; n < FTX_LDPC_N; ++n) {
            plain[n] = (codeword[n] + tov[n][0] + tov[n][1] + tov[n][2]) > 0.0f ? 1 : 0;
            plain_sum += plain[n];
        }
        if (plain_sum == 0)
            break;   // all zeros, which is no message
        int errors = ldpc_check(plain);
        if (errors < min_errors) {
            min_errors = errors;
            best_iter = iter;
            if (errors == 0)
                break;
        } else if (iter >= 8 && iter - best_iter >= 4 && min_errors > 12)
            break;
        for (int m = 0; m < FTX_LDPC_M; ++m)   // from the bits to the checks
            for (int n_idx = 0; n_idx < kFTX_LDPC_Num_rows[m]; ++n_idx) {
                int n = kFTX_LDPC_Nm[m][n_idx] - 1;
                float t = codeword[n];
                for (int m_idx = 0; m_idx < 3; ++m_idx)
                    if ((kFTX_LDPC_Mn[n][m_idx] - 1) != m)
                        t += tov[n][m_idx];
                toc[m][n_idx] = fast_tanh(-t / 2.0f);
            }
        for (int n = 0; n < FTX_LDPC_N; ++n)   // from the checks to the bits
            for (int m_idx = 0; m_idx < 3; ++m_idx) {
                int m = kFTX_LDPC_Mn[n][m_idx] - 1;
                float t = 1.0f;
                for (int n_idx = 0; n_idx < kFTX_LDPC_Num_rows[m]; ++n_idx)
                    if ((kFTX_LDPC_Nm[m][n_idx] - 1) != n)
                        t *= toc[m][n_idx];
                tov[n][m_idx] = -2.0f * fast_atanh(t);
            }
    }
    *ok = min_errors;
}

// ---------------------------------------------------------------- memory
static void *carve(uint8_t **p, uint8_t *end, size_t n, size_t *need) {
    uintptr_t a = ((uintptr_t)*p + 7u) & ~(uintptr_t)7u;
    *need += (size_t)(a - (uintptr_t)*p) + n;
    *p = (uint8_t *)(a + n);
    return *p <= end ? (void *)a : NULL;
}

static bool layout(uint8_t *base, size_t len, int osr) {
    uint8_t *p = base, *end = base + len;
    size_t need = 0;
    R.wf_mag = carve(&p, end, (size_t)FT8RX_BLOCKS * (size_t)osr * 2u * FT8RX_WF_BINS, &need);
    R.ring = carve(&p, end, 2u * FT8RX_RING, &need);
    R.fft = carve(&p, end, sizeof(cpx) * FT8RX_NFFT, &need);
    R.rs = carve(&p, end, sizeof(float) * (FT8RX_RS_PHASES + 1u) * FT8RX_RS_TAPS, &need);
    R.tov = carve(&p, end, sizeof(float) * FTX_LDPC_N * 3u, &need);
    R.toc = carve(&p, end, sizeof(float) * FTX_LDPC_M * 7u, &need);
    R.noise = carve(&p, end, 96u, &need);
    R.cand = carve(&p, end, sizeof(ftx_candidate_t) * FT8RX_CAND, &need);
    R.msgs = carve(&p, end, sizeof(ft8rx_msg) * FT8RX_MSGS, &need);
    R.work = carve(&p, end, sizeof(ft8rx_msg) * FT8RX_MSGS, &need);
    R.msg_hash = carve(&p, end, 2u * FT8RX_MSGS, &need);
    R.msg_pos = carve(&p, end, 4u * FT8RX_MSGS, &need);
    R.hashes = carve(&p, end, sizeof(hash_entry) * FT8RX_HASHES, &need);
    return need <= len && need <= FT8RX_MEM_OSR(osr);
}

static float bessel_i0(float x) {
    float s = 1.0f, t = 1.0f;
    for (int k = 1; k < 25; k++) {
        float q = x / (float)(2 * k);
        t *= q * q;
        s += t;
    }
    return s;
}

// The resampler's taps: a windowed sinc, tap k of phase p at k + p / FT8RX_RS_PHASES input samples.
static void rs_design(float *h) {
    const float w = 2.0f * RS_FC / RX_AUDIO_FS, i0b = bessel_i0(RS_BETA);
    for (int p = 0; p <= FT8RX_RS_PHASES; p++)
        for (int k = 0; k < FT8RX_RS_TAPS; k++) {
            float u = (float)k + (float)p / (float)FT8RX_RS_PHASES - (float)(FT8RX_RS_TAPS - 1) * 0.5f;
            float x = 3.14159265f * w * u, r = u / ((float)FT8RX_RS_TAPS * 0.5f);
            float sinc = fabsf(x) < 1e-6f ? 1.0f : sinf(x) / x;
            float win = r > -1.0f && r < 1.0f ? bessel_i0(RS_BETA * sqrtf(1.0f - r * r)) / i0b : 0.0f;
            h[p * FT8RX_RS_TAPS + k] = w * sinc * win;
        }
}

void ft8rx_set_variant(ft8rx_variant v) {
    R.next_variant = v;
}

const char *ft8rx_start(void *mem, size_t len) {
    ft8rx_variant v = R.next_variant;
    memset(&R, 0, sizeof R);
    R.next_variant = R.variant = v;
    R.osr = v == FT8RX_V_TWO ? 2 : 1;
    R.last_slot = -1;
    if (!mem || !layout((uint8_t *)mem, len, R.osr))
        return "too little memory for the FT8 decoder";
    memset(R.ring, 0, 2u * FT8RX_RING);
    memset(R.hashes, 0, sizeof(hash_entry) * FT8RX_HASHES);
    rs_design(R.rs);
    R.wf.max_blocks = FT8RX_BLOCKS;
    R.wf.num_bins = FT8RX_WF_BINS;
    R.wf.time_osr = R.osr;
    R.wf.freq_osr = 2;
    R.wf.block_stride = R.osr * 2 * FT8RX_WF_BINS;
    R.wf.mag = R.wf_mag;
    R.wf.protocol = FTX_PROTOCOL_FT8;
    R.rd = g_rx.audio_w;
    R.next_ms = -1;
    R.on = true;
    return NULL;
}

void ft8rx_stop(void) {
    R.on = false;
}

bool ft8rx_running(void) {
    return R.on;
}

// ---------------------------------------------------------------- the audio at 6.4 kHz
static void take_audio(void) {
    uint32_t w = g_rx.audio_w;
    if (w - R.rd > RX_AUDIO_N - 64u) {   // fell behind the receiver: what is lost is lost
        R.rd = w - (RX_AUDIO_N - 64u);
        R.late++;
    }
    for (; R.rd != w; R.rd++) {
        R.hi = R.hi == 0 ? FT8RX_RS_TAPS - 1 : R.hi - 1;
        R.hist[R.hi] = R.hist[R.hi + FT8RX_RS_TAPS] = rx_audio_at(R.rd);   // the newest FT8RX_RS_TAPS in a row
        if (R.rem < 256) {   // an output between this input and the next: 6400 / 15625 = 256 / 625
            const float *x = &R.hist[R.hi];
            float mu = (float)R.rem * ((float)FT8RX_RS_PHASES / 256.0f);
            int p = (int)mu;
            float a = mu - (float)p, y0 = 0.0f, y1 = 0.0f;
            const float *h0 = R.rs + p * FT8RX_RS_TAPS, *h1 = h0 + FT8RX_RS_TAPS;
            for (int k = 0; k < FT8RX_RS_TAPS; k++) {
                y0 += x[k] * h0[k];
                y1 += x[k] * h1[k];
            }
            float v = ((1.0f - a) * y0 + a * y1) * SCALE;
            R.ring[R.dw & (FT8RX_RING - 1u)] = (int16_t)(v > 32767.0f ? 32767 : v < -32768.0f ? -32768 : (int)v);
            R.dw++;
            R.rem += 625;
        }
        R.rem -= 256;
    }
}

// ---------------------------------------------------------------- the spectra
static uint8_t wf_value(float p) {   // ft8_lib's scale: 0.5 dB a step, 240 at 0 dB
    float v = 20.0f * log10f(p + 1e-12f) + 240.0f;
    return (uint8_t)(v < 0.0f ? 0 : v > 255.0f ? 255 : (int)v);
}

// Frames A and B before `end` as one complex FFT; into the waterfall's block b unless b < 0, frame B's power for
// the display in the FFT's memory (over the bins already read).
static void spectra(uint32_t end, int b) {
    cpx *z = R.fft;
    const uint32_t m = FT8RX_RING - 1u, a0 = end - FT8RX_NFFT - FT8RX_BLOCK / 2u, b0 = end - FT8RX_NFFT;
    const float cr = cosf(2.0f * 3.14159265f / (float)FT8RX_NFFT), sr = sinf(2.0f * 3.14159265f / (float)FT8RX_NFFT);
    float c = 1.0f, s = 0.0f;   // the Hann window (1 - cos) / 2, the cosine by a rotation
    for (int i = 0; i < FT8RX_NFFT; i++) {
        float win = 0.5f - 0.5f * c, t = c * cr - s * sr;
        z[i].re = win * (float)R.ring[(a0 + (uint32_t)i) & m];
        z[i].im = win * (float)R.ring[(b0 + (uint32_t)i) & m];
        s = s * cr + c * sr;
        c = t;
    }
    fft(z, 11);
    const float norm = 1.0f / (4.0f * SCALE * SCALE * 512.0f * 512.0f);   // a tone at full scale: 1
    float *pw = (float *)(void *)z;
    uint8_t *row = b >= 0 ? R.wf_mag + (size_t)b * (size_t)R.wf.block_stride : NULL;
    for (int k = 0; k <= FT8RX_NFFT / 2; k++) {
        cpx zk = z[k], zn = z[(FT8RX_NFFT - k) & (FT8RX_NFFT - 1)];
        float pa = ((zk.re + zn.re) * (zk.re + zn.re) + (zk.im - zn.im) * (zk.im - zn.im)) * norm;
        float pb = ((zk.im + zn.im) * (zk.im + zn.im) + (zk.re - zn.re) * (zk.re - zn.re)) * norm;
        pw[k] = pb;
        int j = k - 2 * MIN_BIN;   // the waterfall's bin j / 2, its sub-bin j % 2
        if (row && j >= 0 && j < 2 * FT8RX_WF_BINS) {
            uint8_t va = wf_value(pa), vb = wf_value(pb);
            uint8_t *e = row + (j & 1) * FT8RX_WF_BINS + (j >> 1);
            if (R.osr == 2) {   // [time step][sub-bin][bin]: A the earlier
                e[0] = va;
                e[2 * FT8RX_WF_BINS] = vb;
            } else
                *e = R.variant == FT8RX_V_ONE ? vb : va > vb ? va : vb;
        }
    }
    R.spectra++;
}

// ---------------------------------------------------------------- decoding
// The noise between the signals in each block: 30 % of the block's bins lie below it.
static void noise_floors(void) {
    uint16_t h[256];
    int n = R.wf.block_stride, want = n * 3 / 10;
    for (int b = 0; b < R.wf.num_blocks; b++) {
        memset(h, 0, sizeof h);
        const uint8_t *row = R.wf_mag + (size_t)b * (size_t)n;
        for (int i = 0; i < n; i++)
            h[row[i]]++;
        int v = 0, sum = 0;
        while (v < 255 && sum + h[v] <= want)
            sum += h[v++];
        R.noise[b] = (uint8_t)v;
    }
}

static float wf_power(uint8_t v) {
    return powf(10.0f, ((float)v - 240.0f) / 20.0f);
}

// rows of the waterfall the next slot has written over
static int overwritten(void) {
    if (R.slot == R.dec_slot)
        return 0;
    if (R.slot == R.dec_slot + 1)
        return R.collect ? R.blocks : 0;
    return FT8RX_BLOCKS;
}

// SNR in 2500 Hz: the message's tones over the noise of their blocks, from the first data symbol on.
static int8_t snr_of(const ftx_candidate_t *c, const ftx_message_t *msg) {
    uint8_t tones[FT8_NN];
    ft8_encode(msg->payload, tones);
    const int sub = R.osr == 2 ? c->time_sub : 0, over = overwritten();
    float sig = 0.0f, noise = 0.0f;
    for (int k = FIRST_DATA; k < FT8_NN; k++) {
        int b = c->time_offset + k;
        if (b < over || b < 0 || b >= R.wf.num_blocks)
            continue;
        const uint8_t *row = R.wf_mag + (size_t)b * (size_t)R.wf.block_stride +
                             (size_t)(sub * 2 + c->freq_sub) * FT8RX_WF_BINS;
        sig += wf_power(row[c->freq_offset + tones[k]]);
        noise += wf_power(R.noise[b]);
    }
    if (!(noise > 0.0f))
        return -30;
    // the noise's mean: 30 % of an exponential distribution lie below 0.357 of its mean
    float r = sig / (noise / 0.357f) - 1.0f;
    float db = 10.0f * log10f(r > 1e-3f ? r : 1e-3f) - SNR_BW_DB + SNR_FILL_DB + K_SNR;
    return (int8_t)(db < -30.0f ? -30 : db > 40.0f ? 40 : lroundf(db));
}

static void decode_one(void) {
    const ftx_candidate_t *c = &R.cand[R.tried++];
    if (c->time_offset + FIRST_DATA < overwritten()) {
        R.skipped++;
        return;
    }
    int t2 = 2 * c->time_offset + (R.osr == 2 ? c->time_sub : 0), f2 = 2 * c->freq_offset + c->freq_sub;
    for (int i = 0; i < R.n_new; i++)   // beside a message decoded already: the same signal
        if (abs(R.msg_pos[2 * i] - t2) <= 2 && abs(R.msg_pos[2 * i + 1] - f2) <= 2)
            return;
    ftx_message_t m;
    ftx_decode_status_t st;
    if (!ftx_decode_candidate(&R.wf, c, LDPC_ITER, &m, &st))
        return;
    for (int i = 0; i < R.n_new; i++)
        if (R.msg_hash[i] == m.hash)
            return;
    char text[FTX_MAX_MESSAGE_LENGTH + 1];
    if (R.n_new >= FT8RX_MSGS || ftx_message_decode(&m, &g_hash_if, text) != FTX_MESSAGE_RC_OK)
        return;
    ft8rx_msg *o = &R.work[R.n_new];
    R.msg_hash[R.n_new] = m.hash;
    R.msg_pos[2 * R.n_new] = (int16_t)t2;
    R.msg_pos[2 * R.n_new + 1] = (int16_t)f2;
    R.n_new++;
    snprintf(o->text, sizeof o->text, "%s", text);
    o->hz = (float)(MIN_BIN + c->freq_offset) * 6.25f + (float)c->freq_sub * 3.125f;
    // the middle of frame B lies 0.16 s before its block's end, frame A 80 ms before it; the middle of a symbol that
    // starts on time is 0.58 s into the slot
    float mid = (float)c->time_offset * 0.16f;
    if (R.osr == 2)
        mid += (float)c->time_sub * 0.08f - 0.08f;
    else if (R.variant == FT8RX_V_MAX)
        mid -= 0.04f;
    o->dt_cs = (int16_t)lroundf((mid - 0.58f) * 100.0f);
    o->snr_db = snr_of(c, &m);
    o->score = (uint8_t)(c->score > 255 ? 255 : c->score < 0 ? 0 : c->score);
    out_t *e = app_event_begin("ft8");
    if (e) {
        out_int(e, "slot_s", (int)(R.dec_slot * (SLOT_MS / 1000) % 86400));
        out_int(e, "snr", o->snr_db);
        out_float(e, "dt", o->dt_cs / 100.0, 2);
        out_float(e, "hz", o->hz, 1);
        out_str(e, "text", o->text);
        out_end(e, 0);
    }
}

static void finish(void) {   // the decoded slot's messages become the list, strongest first
    for (int i = 0; i < R.n_new; i++) {
        ft8rx_msg t = R.work[i];
        int j = i;
        for (; j > 0 && R.msgs[j - 1].snr_db < t.snr_db; j--)
            R.msgs[j] = R.msgs[j - 1];
        R.msgs[j] = t;
    }
    R.n = R.n_new;
    R.last_slot = R.dec_slot;
    R.slots++;
    hash_age();
    R.dec = DEC_IDLE;
}

// ---------------------------------------------------------------- the loop
static void new_base(bool clock, int64_t now) {   // the clock came, went or jumped: begin at the next block
    R.clock = clock;
    R.slot = now / SLOT_MS;
    R.blocks = (int)((now - R.slot * SLOT_MS) / BLOCK_MS);
    if (R.blocks >= FT8RX_BLOCKS) {
        R.slot++;
        R.blocks = 0;
    }
    R.next_ms = R.slot * SLOT_MS + (int64_t)(R.blocks + 1) * BLOCK_MS;
    R.collect = clock && R.blocks == 0;
    R.dec = DEC_IDLE;
}

static void block(int64_t now) {
    uint32_t back = (uint32_t)((now - R.next_ms) * FT8RX_FS / 1000);   // the newest sample stands for now
    int b = R.blocks;
    if (back + FT8RX_NFFT + FT8RX_BLOCK / 2u <= FT8RX_RING)
        spectra(R.dw - back, R.collect ? b : -1);
    else {
        R.late++;
        if (R.collect)
            memset(R.wf_mag + (size_t)b * (size_t)R.wf.block_stride, 0, (size_t)R.wf.block_stride);
    }
    R.blocks++;
    R.next_ms += BLOCK_MS;
    if (R.collect && R.blocks == FT8RX_DECODE_AT) {   // the slot is in: search it
        if (R.dec != DEC_IDLE)
            finish();   // the slot before is still being decoded: what it has is its list
        R.wf.num_blocks = FT8RX_DECODE_AT;
        R.dec_slot = R.slot;
        R.dec = DEC_SEARCH;
    }
    if (R.blocks >= FT8RX_BLOCKS) {   // the next slot, its first block ending 0.16 s after its start
        R.slot++;
        R.blocks = 0;
        R.next_ms = R.slot * SLOT_MS + BLOCK_MS;
        R.collect = R.clock;
    }
}

void ft8rx_poll(void) {
    if (!R.on)
        return;
    take_audio();
    int64_t utc;
    bool clock = app_utc_ms(&utc);
    int64_t now = clock ? utc : (int64_t)hal_ms();
    if (clock != R.clock || R.next_ms < 0 || now - R.next_ms > 2000 || R.next_ms - now > 2000)
        new_base(clock, now);
    while (now >= R.next_ms)
        block(now);
    if (R.dec == DEC_SEARCH) {   // a long step (some 15 ms on the RP2350): the decoding begins in the next call
        noise_floors();
        R.cands = ftx_find_candidates(&R.wf, FT8RX_CAND, R.cand, MIN_SCORE);
        R.tried = R.n_new = 0;
        R.dec = DEC_RUN;
    } else if (R.dec == DEC_RUN) {
        uint64_t t0 = hal_us();
        do {
            if (R.tried >= R.cands) {
                finish();
                break;
            }
            decode_one();
        } while (hal_us() - t0 < BUDGET_US);
    }
}

void ft8rx_get(ft8rx_status *s) {
    memset(s, 0, sizeof *s);
    s->phase = !R.on ? FT8RX_OFF : R.collect ? FT8RX_COLLECT : FT8RX_WAIT;
    s->decoding = R.on && R.dec != DEC_IDLE;
    s->slot = R.slot;
    s->blocks = R.blocks;
    s->cands = R.cands;
    s->tried = R.tried;
    s->last_slot = R.on ? R.last_slot : -1;
    s->n = R.on ? R.n : 0;
    s->slots = R.slots;
    s->spectra = R.spectra;
    s->late = R.late;
    s->skipped = R.skipped;
}

const ft8rx_msg *ft8rx_msgs(int *n, int64_t *slot) {
    *n = R.on ? R.n : 0;
    if (slot)
        *slot = R.on ? R.last_slot : -1;
    return R.msgs;
}

const float *ft8rx_power(uint32_t *seq) {
    *seq = R.spectra;
    return R.on && R.spectra ? (const float *)(const void *)R.fft : NULL;
}

// ---------------------------------------------------------------- console
static void out_status(out_t *o) {
    static const char *const ph[] = {"off", "waiting", "collecting"};
    ft8rx_status s;
    ft8rx_get(&s);
    out_str(o, "state", ph[s.phase]);
    if (s.phase == FT8RX_OFF) {
        out_str(o, "note", "the FT8 screen runs the decoder");
        return;
    }
    out_bool(o, "decoding", s.decoding);
    out_int(o, "block", s.blocks);
    out_uint(o, "slots", s.slots);
    out_int(o, "decoded", s.n);
    out_int(o, "candidates", s.cands);
    out_uint(o, "late", s.late);
    out_uint(o, "skipped", s.skipped);
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_status(o);
    return 0;
}

static int c_decodes(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    int n;
    int64_t slot;
    const ft8rx_msg *m = ft8rx_msgs(&n, &slot);
    if (slot >= 0)
        out_int(o, "slot_s", (int)(slot * (SLOT_MS / 1000) % 86400));
    out_arr(o, "decodes");
    for (int i = 0; i < n; i++) {
        out_obj(o, NULL);
        out_int(o, "snr", m[i].snr_db);
        out_float(o, "dt", m[i].dt_cs / 100.0, 2);
        out_float(o, "hz", m[i].hz, 1);
        out_str(o, "text", m[i].text);
        out_close(o);
    }
    out_close(o);
    return 0;
}

static const cons_cmd k_ft8[] = {
    {"status", "", "the decoder: the slot's block, the slots decoded, blocks lost", c_status},
    {"decodes", "", "the messages of the last slot: SNR, DT, audio frequency, text", c_decodes},
};
static const cons_group g_ft8 = {"ft8", "FT8 in the radio: the decoder of the FT8 screen", k_ft8,
                                 (int)(sizeof k_ft8 / sizeof k_ft8[0])};

void ft8rx_init(cons *con) {
    memset(&R, 0, sizeof R);
    R.last_slot = -1;
    if (con)
        cons_add(con, &g_ft8);
}
