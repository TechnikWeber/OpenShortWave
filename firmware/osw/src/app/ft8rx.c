// FT8 reception in the radio, see ft8rx.h. From ft8_lib (lib/ft8_lib/ft8, MIT, Copyright (c) 2018 Kārlis Goba): the
// search (ftx_find_candidates, ft8_sync_score and the heap of decode.c), here on the waterfall of 4 bits and in steps,
// and bp_decode (ldpc.c), with its messages in the decoder's memory and a stop once it gets no closer.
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
#define MIN_SCORE 10                      // ft8_lib's demo: the least sync score worth a decoding [0.5 dB]
#define LDPC_ITER 25                      // ... and the LDPC decoder's iterations
#define SCALE 8192.0f                     // the 6.4 kHz samples as int16: the receiver's full scale 1.0
#define BUDGET_US 3000u                   // searching or decoding in a call of ft8rx_poll (one step at least)
#define RS_FC 3200.0f                     // the resampler's cutoff [Hz]: flat to 2.8 kHz, -1.1 dB at 3 kHz; what
#define RS_BETA 5.0f                      // would fold onto the waterfall, from 3.36 kHz on, is 31 dB down here and
                                          // 70 dB in the receiver's channel filter of DIGU before
#define FIRST_DATA 7                      // the first data symbol (after the first Costas array)
#define TO_MIN (-10)                      // the search's time offsets [blocks], as ft8_lib's
#define TO_N 30
#define STEPS (4 * TO_N)                  // the search's steps: four planes (time step, sub-bin) x the offsets
#define NF (FT8RX_WF_BINS - 7)            // the frequency offsets that have all eight tones in the waterfall
#define ROWI 452                          // an unpacked row in the scratch (FT8RX_WF_BINS and a little)
#define FLAT 128                          // ft8_lib's scale: a symbol without information has all tones at this
#define BLOCK_BYTES (4u * FT8RX_ROW_BYTES)
#define SCRATCH (4u * (FTX_LDPC_N * 3u + FTX_LDPC_M * 7u))   // bp_decode's messages
// SNR: a bin holds the noise of 4.69 Hz (Hann over 2048 points of 6.4 kHz), and the symbol of a tone fills the
// middle of the two symbols of a spectrum (1.8 dB less than a steady tone; up to 2.8 dB less when it lies a quarter
// symbol off). K_SNR: what the tests found besides.
#define SNR_BW_DB 27.27f   // 10 log10(2500 / 4.6875)
#define SNR_FILL_DB 1.76f
#define K_SNR 0.2f

_Static_assert(SCRATCH >= 4u * FT8RX_WF_BINS + 1024u && SCRATCH >= 3u * ROWI + 2u * NF && ROWI >= 2 * FT8RX_ROW_BYTES,
               "the scratch of the spectra and of the search fits into bp_decode's messages");

// The waterfall's 4 bits: the level against the spectrum's noise (the level 30 % of its 898 bins lie below, 4.5 dB
// under the noise's mean), in steps of 2 dB from 2 dB below it to 14.5 dB above, where weak signals are decided,
// then wider, up to 49 dB above. No step is wider than 8 dB, so a signal's tone stays apart from what its
// neighbouring symbols and tones leave in the other bins (8.8 dB down at least, in the time step and sub-bin that
// fit it best) until that too lies above the top: a signal of some +28 dB in 2500 Hz.
static const int8_t k_edge[15] = {-4, 0, 4, 8, 12, 16, 20, 24, 29, 35, 43, 53, 66, 82, 98};   // lower edges [0.5 dB]
static const int8_t k_level[16] = {-10, -2, 2, 6, 10, 14, 18, 22, 27, 32, 39, 48, 60, 74, 90, 106};   // their middles

typedef struct {
    char call[12];
    uint32_t hash;   // the 22-bit hash; its age in slots above it
} hash_entry;

enum { DEC_IDLE, DEC_SEARCH, DEC_RUN };

static struct {
    bool on;
    // the memory, carved from the caller's
    uint8_t *wf;         // [block][time step][sub-bin][bin / 2], frame A the earlier step; 4 bits a bin, low first
    int16_t *ring;
    cpx *fft;
    float *rs;           // the resampler's phases: (FT8RX_RS_PHASES + 1) x FT8RX_RS_TAPS
    uint8_t *scratch;    // bp_decode's messages; between two of its calls the scratch of the spectra and the search
    float *tov, *toc;
    uint8_t *mini;       // a candidate's symbols x tones on ft8_lib's scale
    ftx_candidate_t *cand;
    ft8rx_msg *msgs, *work;   // the last slot's messages; those of the slot being decoded
    uint16_t *msg_hash;
    int16_t *msg_pos;    // where the decoded candidates were: half blocks, half bins
    hash_entry *hashes;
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
    int nblk;   // the blocks the search and the decoding look at
    int step;   // the search's next step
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

static bool layout(uint8_t *base, size_t len) {
    uint8_t *p = base, *end = base + len;
    size_t need = 0;
    R.wf = carve(&p, end, (size_t)FT8RX_BLOCKS * BLOCK_BYTES, &need);
    R.ring = carve(&p, end, 2u * FT8RX_RING, &need);
    R.fft = carve(&p, end, sizeof(cpx) * FT8RX_NFFT, &need);
    R.rs = carve(&p, end, sizeof(float) * (FT8RX_RS_PHASES + 1u) * FT8RX_RS_TAPS, &need);
    R.scratch = carve(&p, end, SCRATCH, &need);
    R.mini = carve(&p, end, 8u * FT8_NN, &need);
    R.cand = carve(&p, end, sizeof(ftx_candidate_t) * FT8RX_CAND, &need);
    R.msgs = carve(&p, end, sizeof(ft8rx_msg) * FT8RX_MSGS, &need);
    R.work = carve(&p, end, sizeof(ft8rx_msg) * FT8RX_MSGS, &need);
    R.msg_hash = carve(&p, end, 2u * FT8RX_MSGS, &need);
    R.msg_pos = carve(&p, end, 4u * FT8RX_MSGS, &need);
    R.hashes = carve(&p, end, sizeof(hash_entry) * FT8RX_HASHES, &need);
    if (need > len || need > FT8RX_MEM)
        return false;
    R.tov = (float *)(void *)R.scratch;
    R.toc = R.tov + FTX_LDPC_N * 3;
    return true;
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

const char *ft8rx_start(void *mem, size_t len) {
    memset(&R, 0, sizeof R);
    R.last_slot = -1;
    if (!mem || !layout((uint8_t *)mem, len))
        return "too little memory for the FT8 decoder";
    memset(R.ring, 0, 2u * FT8RX_RING);
    memset(R.hashes, 0, sizeof(hash_entry) * FT8RX_HASHES);
    rs_design(R.rs);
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

// the noise of a spectrum: the level 30 % of its bins lie below [0.5 dB], from their histogram
static int floor_of(const uint16_t *h, int n) {
    int v = 0, sum = 0, want = n * 3 / 10;
    while (v < 255 && sum + h[v] <= want)
        sum += h[v++];
    return v;
}

static uint8_t quant(int d) {   // a level against the noise [0.5 dB] in the waterfall's 4 bits
    uint8_t q = 0;
    while (q < 15 && d >= k_edge[q])
        q++;
    return q;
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
    uint8_t *va = R.scratch, *vb = va + 2 * FT8RX_WF_BINS;   // the levels of both frames [0.5 dB], j = 2 bin + sub
    uint16_t *ha = (uint16_t *)(void *)(vb + 2 * FT8RX_WF_BINS), *hb = ha + 256;
    if (b >= 0)
        memset(ha, 0, 2u * 256u * sizeof(uint16_t));
    for (int k = 0; k <= FT8RX_NFFT / 2; k++) {
        cpx zk = z[k], zn = z[(FT8RX_NFFT - k) & (FT8RX_NFFT - 1)];
        float pa = ((zk.re + zn.re) * (zk.re + zn.re) + (zk.im - zn.im) * (zk.im - zn.im)) * norm;
        float pb = ((zk.im + zn.im) * (zk.im + zn.im) + (zk.re - zn.re) * (zk.re - zn.re)) * norm;
        pw[k] = pb;
        int j = k - 2 * MIN_BIN;   // the waterfall's bin j / 2, its sub-bin j % 2
        if (b >= 0 && j >= 0 && j < 2 * FT8RX_WF_BINS) {
            va[j] = wf_value(pa);
            vb[j] = wf_value(pb);
            ha[va[j]]++;
            hb[vb[j]]++;
        }
    }
    R.spectra++;
    if (b < 0)
        return;
    uint8_t *blk = R.wf + (size_t)b * BLOCK_BYTES;
    for (int t = 0; t < 2; t++) {   // frame A, the earlier time step, then frame B
        const uint8_t *v = t ? vb : va;
        int fl = floor_of(t ? hb : ha, 2 * FT8RX_WF_BINS);
        for (int fs = 0; fs < 2; fs++) {
            uint8_t *row = blk + (t * 2 + fs) * FT8RX_ROW_BYTES;
            for (int i = 0; i < FT8RX_WF_BINS; i += 2) {
                uint8_t lo = quant(v[2 * i + fs] - fl);
                uint8_t hi = i + 1 < FT8RX_WF_BINS ? quant(v[2 * i + 2 + fs] - fl) : 0;
                row[i >> 1] = (uint8_t)(lo | hi << 4);
            }
        }
    }
}

// ---------------------------------------------------------------- the search
static inline int nib(const uint8_t *row, int i) {
    return (row[i >> 1] >> ((i & 1) << 2)) & 15;
}

static const uint8_t *plane_row(int b, int plane) {   // plane: time step x 2 + sub-bin
    return R.wf + (size_t)b * BLOCK_BYTES + (size_t)plane * FT8RX_ROW_BYTES;
}

static void unpack(int b, int plane, int8_t *out) {   // a row's levels [0.5 dB]
    const uint8_t *row = plane_row(b, plane);
    for (int i = 0; i < FT8RX_ROW_BYTES; i++) {
        out[2 * i] = k_level[row[i] & 15];
        out[2 * i + 1] = k_level[row[i] >> 4];
    }
}

// rows of the waterfall the next slot has written over
static int overwritten(void) {
    if (R.slot == R.dec_slot)
        return 0;
    if (R.slot == R.dec_slot + 1)
        return R.collect ? R.blocks : 0;
    return FT8RX_BLOCKS;
}

// ft8_lib's heap of the best candidates, the worst at its top
static void heap_down(int n) {
    ftx_candidate_t *h = R.cand;
    for (int cur = 0;;) {
        int l = 2 * cur + 1, r = l + 1, least = cur;
        if (l < n && h[l].score < h[least].score)
            least = l;
        if (r < n && h[r].score < h[least].score)
            least = r;
        if (least == cur)
            break;
        ftx_candidate_t t = h[least];
        h[least] = h[cur];
        h[cur] = t;
        cur = least;
    }
}

static void heap_add(const ftx_candidate_t *c) {
    ftx_candidate_t *h = R.cand;
    if (R.cands == FT8RX_CAND && c->score > h[0].score) {   // full: the worst goes for a better one
        h[0] = h[--R.cands];
        heap_down(R.cands);
    }
    if (R.cands >= FT8RX_CAND)
        return;
    int cur = R.cands++;
    h[cur] = *c;
    while (cur > 0) {
        int up = (cur - 1) / 2;
        if (!(h[cur].score < h[up].score))
            break;
        ftx_candidate_t t = h[up];
        h[up] = h[cur];
        h[cur] = t;
        cur = up;
    }
}

static void heap_sort(void) {   // the best first
    for (int n = R.cands; n > 1; n--) {
        ftx_candidate_t t = R.cand[n - 1];
        R.cand[n - 1] = R.cand[0];
        R.cand[0] = t;
        heap_down(n - 1);
    }
}

// One step of ft8_lib's search: every frequency of one time offset in one plane, scored by how far each Costas tone
// stands above its neighbours in frequency and in time (the mean of those steps [0.5 dB]); the rows of a Costas
// symbol are unpacked once for all frequencies.
static void search_step(int step) {
    const int plane = step / TO_N, to = TO_MIN + step % TO_N, over = overwritten();
    int8_t *cur = (int8_t *)R.scratch, *prev = cur + ROWI, *next = prev + ROWI;
    int16_t *score = (int16_t *)(void *)(next + ROWI);
    memset(score, 0, sizeof(int16_t) * NF);
    int count = 0;
    for (int m = 0; m < FT8_NUM_SYNC; m++)
        for (int k = 0; k < FT8_LENGTH_SYNC; k++) {
            int b = to + FT8_SYNC_OFFSET * m + k;
            if (b < 0 || b < over)
                continue;
            if (b >= R.nblk)
                break;
            const int sm = kFT8_Costas_pattern[k];
            const bool back = k > 0 && b > over, fwd = k + 1 < FT8_LENGTH_SYNC && b + 1 < R.nblk;
            unpack(b, plane, cur);
            if (back)
                unpack(b - 1, plane, prev);
            if (fwd)
                unpack(b + 1, plane, next);
            count += (sm > 0) + (sm < 7) + back + fwd;
            for (int f = 0; f < NF; f++) {
                const int i = f + sm, v = cur[i];
                int d = 0;
                if (sm > 0)
                    d += v - cur[i - 1];
                if (sm < 7)
                    d += v - cur[i + 1];
                if (back)
                    d += v - prev[i];
                if (fwd)
                    d += v - next[i];
                score[f] = (int16_t)(score[f] + d);
            }
        }
    if (!count)
        return;
    ftx_candidate_t c = {.time_offset = (int16_t)to, .time_sub = (uint8_t)(plane >> 1), .freq_sub = (uint8_t)(plane & 1)};
    for (int f = 0; f < NF; f++) {
        c.score = (int16_t)(score[f] / count);
        if (c.score < MIN_SCORE)
            continue;
        c.freq_offset = (int16_t)f;
        heap_add(&c);
    }
}

// ---------------------------------------------------------------- decoding
// SNR in 2500 Hz: the message's tones over the noise of their spectra.
static int8_t snr_of(const ftx_candidate_t *c, const ftx_message_t *msg) {
    uint8_t tones[FT8_NN];
    ft8_encode(msg->payload, tones);
    const int plane = c->time_sub * 2 + c->freq_sub, over = overwritten();
    float sig = 0.0f;
    int n = 0;
    for (int k = 0; k < FT8_NN; k++) {
        int b = c->time_offset + k;
        if (b < over || b < 0 || b >= R.nblk)
            continue;
        sig += powf(10.0f, 0.05f * (float)k_level[nib(plane_row(b, plane), c->freq_offset + tones[k])]);
        n++;
    }
    if (!n)
        return -30;
    // over the noise's mean: 30 % of an exponential distribution lie below 0.357 of its mean
    float r = sig / (float)n * 0.357f - 1.0f;
    float db = 10.0f * log10f(r > 1e-3f ? r : 1e-3f) - SNR_BW_DB + SNR_FILL_DB + K_SNR;
    return (int8_t)(db < -30.0f ? -30 : db > 40.0f ? 40 : lroundf(db));
}

static void decode_one(void) {
    const ftx_candidate_t *c = &R.cand[R.tried++];
    const int over = overwritten();
    if (c->time_offset + FIRST_DATA < over) {
        R.skipped++;
        return;
    }
    int t2 = 2 * c->time_offset + c->time_sub, f2 = 2 * c->freq_offset + c->freq_sub;
    for (int i = 0; i < R.n_new; i++)   // beside a message decoded already: the same signal
        if (abs(R.msg_pos[2 * i] - t2) <= 2 && abs(R.msg_pos[2 * i + 1] - f2) <= 2)
            return;
    // the candidate's symbols on ft8_lib's scale, for its ftx_decode_candidate; a symbol outside the waterfall, or
    // written over by the next slot, has all its tones alike
    const int plane = c->time_sub * 2 + c->freq_sub;
    for (int s = 0; s < FT8_NN; s++) {
        int b = c->time_offset + s;
        uint8_t *o = R.mini + 8 * s;
        if (b < 0 || b < over || b >= R.nblk) {
            memset(o, FLAT, 8);
            continue;
        }
        const uint8_t *row = plane_row(b, plane);
        for (int t = 0; t < 8; t++)
            o[t] = (uint8_t)(FLAT + k_level[nib(row, c->freq_offset + t)]);
    }
    ftx_waterfall_t wf = {.max_blocks = FT8_NN, .num_blocks = FT8_NN, .num_bins = 8, .time_osr = 1, .freq_osr = 1,
                          .mag = R.mini, .block_stride = 8, .protocol = FTX_PROTOCOL_FT8};
    ftx_candidate_t one = {.score = c->score};
    ftx_message_t m;
    ftx_decode_status_t st;
    if (!ftx_decode_candidate(&wf, &one, LDPC_ITER, &m, &st))
        return;
    for (int i = 0; i < R.n_new; i++)
        if (R.msg_hash[i] == m.hash)
            return;
    char text[FTX_MAX_MESSAGE_LENGTH + 1];
    if (R.n_new >= FT8RX_MSGS || ftx_message_decode(&m, &g_hash_if, text) != FTX_MESSAGE_RC_OK)
        return;
    size_t len = strlen(text);   // ft8_lib leaves a space where a message has no third field
    while (len > 0 && text[len - 1] == ' ')
        text[--len] = '\0';
    ft8rx_msg *o = &R.work[R.n_new];
    R.msg_hash[R.n_new] = m.hash;
    R.msg_pos[2 * R.n_new] = (int16_t)t2;
    R.msg_pos[2 * R.n_new + 1] = (int16_t)f2;
    R.n_new++;
    snprintf(o->text, sizeof o->text, "%s", text);
    o->hz = (float)(MIN_BIN + c->freq_offset) * 6.25f + (float)c->freq_sub * 3.125f;
    // the middle of frame B lies 0.16 s before its block's end, frame A 80 ms before it; the middle of a symbol that
    // starts on time is 0.58 s into the slot
    float mid = (float)c->time_offset * 0.16f + (float)c->time_sub * 0.08f - 0.08f;
    o->dt_cs = (int16_t)lroundf((mid - 0.58f) * 100.0f);
    o->snr_db = snr_of(c, &m);
    o->score = (uint8_t)(c->score > 255 ? 255 : c->score < 0 ? 0 : c->score);
    out_t *e = app_event_begin("ft8");
    if (e) {
        out_int(e, "slot_s", (int)(R.dec_slot * (SLOT_MS / 1000) % 86400));
        out_int(e, "snr", o->snr_db);
        out_float(e, "dt", o->dt_cs / 100.0, 2);
        out_int(e, "hz", (int)lroundf(o->hz));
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
        if (R.collect)   // all its tones alike: no information
            memset(R.wf + (size_t)b * BLOCK_BYTES, 0, BLOCK_BYTES);
    }
    R.blocks++;
    R.next_ms += BLOCK_MS;
    if (R.collect && R.blocks == FT8RX_DECODE_AT) {   // the slot is in: search it
        if (R.dec != DEC_IDLE)
            finish();   // the slot before is still being decoded: what it has is its list
        R.nblk = FT8RX_DECODE_AT;
        R.dec_slot = R.slot;
        R.step = R.cands = 0;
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
    if (R.dec == DEC_SEARCH) {   // 120 steps of some 1.5 ms on the RP2350
        uint64_t t0 = hal_us();
        do
            search_step(R.step++);
        while (R.step < STEPS && hal_us() - t0 < BUDGET_US);
        if (R.step >= STEPS) {
            heap_sort();
            R.tried = R.n_new = 0;
            R.dec = DEC_RUN;
        }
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
        out_int(o, "hz", (int)lroundf(m[i].hz));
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
