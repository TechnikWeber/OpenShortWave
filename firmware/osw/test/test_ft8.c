// FT8 in the radio (ft8rx.c): messages of ft8_lib's encoder as audio in the receiver's ring, with white noise, through
// the decoder on the simulated clock. The text, the audio frequency, DT and SNR; a weak and a strong station in one
// slot (the waterfall's 4 bits over their range); the share of 20 stations decoded over the SNR (printed), their
// symbols everywhere between the decoder's time steps; a nonstandard callsign through the hash table; the slot's
// timing and the start without a clock. On demand (osw_tests ft8wf): the waterfall's 4 bits against 8.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "ft8/constants.h"
#include "ft8/encode.h"
#include "ft8/message.h"
#include "ft8rx.h"
#include "rx.h"
#include "sim.h"
#include "test.h"

#define FS 15625.0
#define NOISE 0.01          // the noise's rms (of the receiver's full scale 1.0)
#define T0_MS (12 * 3600 * 1000LL - 2000)   // the clock at the start: 2 s before 12:00:00 UTC, an even slot
#define MAXST 24

typedef struct {
    int64_t slot;   // the UTC slot it sends in
    double f0, dt, amp;
    uint8_t tones[FT8_NN];
    char text[40];
    double ph;
} station;

static struct {
    station st[MAXST];
    int n;
    uint64_t samples;   // written since the feed began
    double frac;
    int64_t t0_ms;      // the clock at the first sample
    uint32_t rng;
    int64_t seed_slot;   // the noise from 1 s before this slot on begins with seed: a slot heard twice alike
    uint32_t seed;
    bool seeded;
} G;

static uint8_t g_mem[FT8RX_MEM + FT8RX_WF8_MORE + 64] __attribute__((aligned(8)));

static double gauss(void) {
    double u1, u2;
    do {
        G.rng ^= G.rng << 13;
        G.rng ^= G.rng >> 17;
        G.rng ^= G.rng << 5;
        u1 = (G.rng + 1.0) / 4294967297.0;
        G.rng ^= G.rng << 13;
        G.rng ^= G.rng >> 17;
        G.rng ^= G.rng << 5;
        u2 = (G.rng + 1.0) / 4294967297.0;
    } while (u1 <= 0.0);
    return sqrt(-2.0 * log(u1)) * cos(2.0 * 3.14159265358979 * u2);
}

static void feed(void) {   // core 1 of the simulation: 15.625 samples a millisecond into the receiver's ring
    G.frac += FS / 1000.0;
    int n = (int)G.frac;
    G.frac -= n;
    for (int i = 0; i < n; i++, G.samples++) {
        double ms = (double)G.t0_ms + (double)G.samples * 1000.0 / FS;
        int64_t slot = (int64_t)floor(ms / 15000.0);
        double pos = (ms - (double)slot * 15000.0) / 1000.0;
        if (!G.seeded && slot + 1 == G.seed_slot && pos >= 14.0) {
            G.rng = G.seed;
            G.seeded = true;
        }
        double x = NOISE * gauss();
        for (int k = 0; k < G.n; k++) {
            station *s = &G.st[k];
            int sym = (int)floor((pos - 0.5 - s->dt) / 0.16);
            if (s->slot != slot || sym < 0 || sym >= FT8_NN)
                continue;
            s->ph += 2.0 * 3.14159265358979 * (s->f0 + 6.25 * s->tones[sym]) / FS;
            if (s->ph > 6.283185307179586)
                s->ph -= 6.283185307179586;
            x += s->amp * cos(s->ph);
        }
        g_rx.audio[g_rx.audio_w & (RX_AUDIO_N - 1)] = (float)x;
        g_rx.audio_w++;
    }
}

// SNR in 2500 Hz: the tone's power A^2 / 2 over the noise in 2500 of the 7812.5 Hz
static double amp_of(double snr_db) {
    return NOISE * sqrt(2.0 * 2500.0 / (FS / 2.0) * pow(10.0, snr_db / 10.0));
}

static bool add(int64_t slot, const char *text, double f0, double dt, double snr_db, bool nonstd) {
    if (G.n >= MAXST)
        return false;
    station *s = &G.st[G.n];
    memset(s, 0, sizeof *s);
    ftx_message_t m;
    ftx_message_init(&m);
    ftx_message_rc_t rc;
    if (nonstd) {   // "CQ CALL": the call whole, as WSJT-X sends a nonstandard one
        char c1[16], c2[16];
        sscanf(text, "%15s %15s", c1, c2);
        rc = ftx_message_encode_nonstd(&m, NULL, c1, c2, "");
    } else
        rc = ftx_message_encode(&m, NULL, text);
    if (rc != FTX_MESSAGE_RC_OK)
        return false;
    ft8_encode(m.payload, s->tones);
    s->slot = slot;
    s->f0 = f0;
    s->dt = dt;
    s->amp = amp_of(snr_db);
    snprintf(s->text, sizeof s->text, "%s", text);
    G.n++;
    return true;
}

static int64_t now_slot(void) {
    int64_t ms;
    app_utc_ms(&ms);
    return ms / 15000;
}

// runs until slot's decoding is done (at most 40 s); false if it was not
static bool until_decoded(int64_t slot) {
    for (int i = 0; i < 40000; i++) {
        ft8rx_status s;
        ft8rx_get(&s);
        if (s.last_slot >= slot && !s.decoding)
            return s.last_slot == slot;
        sim_run(1);
    }
    return false;
}

static const ft8rx_msg *find(const char *text) {
    int n;
    const ft8rx_msg *m = ft8rx_msgs(&n, NULL);
    for (int i = 0; i < n; i++)
        if (!strcmp(m[i].text, text))
            return &m[i];
    return NULL;
}

static void start(void) {
    const char *why = ft8rx_start(g_mem, sizeof g_mem, FT8RX_FT8);
    CHECK(why == NULL, "the decoder starts: %s", why ? why : "");
}

// 20 stations in one slot at one SNR, spread over 300 to 2900 Hz and over DT -0.25 to +0.7 s (so that their symbols
// fall everywhere between the decoder's steps); returns how many were decoded, and their errors
typedef struct {
    int decoded, false_;
    double snr_err, dt_err_max, hz_err_max;
} sweep;

static sweep tally(double snr_db);

static sweep one_snr(double snr_db) {
    sweep r = {0};
    int64_t slot = now_slot() + 1;
    if (slot % 2)
        slot++;
    G.n = 0;
    char text[40];
    for (int j = 0; j < 20; j++) {
        snprintf(text, sizeof text, "CQ Q%dX%c JO62", 1 + j % 9, 'A' + j);
        add(slot, text, 300.0 + 136.0 * j + 0.73 * j, -0.25 + 0.05 * j, snr_db, false);
    }
    if (!until_decoded(slot)) {
        r.false_ = -1;
        return r;
    }
    return tally(snr_db);
}

// the stations of the slot just decoded against its messages
static sweep tally(double snr_db) {
    sweep r = {0};
    int n;
    const ft8rx_msg *m = ft8rx_msgs(&n, NULL);
    for (int i = 0; i < n; i++) {
        int j = -1;
        for (int k = 0; k < G.n; k++)
            if (!strcmp(G.st[k].text, m[i].text))
                j = k;
        if (j < 0) {
            r.false_++;
            printf("  ft8 at %.0f dB: a false decode \"%s\" at %.1f Hz\n", snr_db, m[i].text, (double)m[i].hz);
            continue;
        }
        r.decoded++;
        r.snr_err += m[i].snr_db - snr_db;
        double de = fabs(m[i].dt_cs / 100.0 - G.st[j].dt), fe = fabs(m[i].hz - G.st[j].f0);
        r.dt_err_max = de > r.dt_err_max ? de : r.dt_err_max;
        r.hz_err_max = fe > r.hz_err_max ? fe : r.hz_err_max;
    }
    if (r.decoded)
        r.snr_err /= r.decoded;
    return r;
}

// the study: one slot of 20 stations at snr_db, its noise from seed, the stations moved by k (fractions of a bin and
// of a time step)
static sweep one_slot(double snr_db, uint32_t seed, int k) {
    int64_t slot = now_slot() + 1;
    G.n = 0;
    G.seed_slot = slot;
    G.seed = seed;
    G.seeded = false;
    char text[40];
    for (int j = 0; j < 20; j++) {
        snprintf(text, sizeof text, "CQ Q%dX%c JO62", 1 + j % 9, 'A' + j);
        add(slot, text, 300.0 + 136.73 * j + 1.9 * k, -0.25 + 0.05 * j + 0.023 * k, snr_db, false);
    }
    if (!until_decoded(slot))
        return (sweep){.false_ = -1};
    return tally(snr_db);
}

// The share decoded: with 8 bits a bin, two time steps a symbol decoded all 20 down to -16 dB and 8 at -19 dB; one
// step a symbol lost a strong station whose symbols fell between the steps, and 5 at -16 dB. The 4 bits against 8 on
// the same slots: test_ft8wf.
static void test_sensitivity(void) {
    static const double snrs[] = {-6, -10, -13, -16, -19, -22};
    static const int least[] = {20, 19, 18, 15, 3, 0};
    start();
    printf("  ft8: 20 stations a slot over 300 to 2900 Hz, DT -0.25 to +0.7 s\n");
    for (int i = 0; i < 6; i++) {
        sweep r = one_snr(snrs[i]);
        printf("    SNR %+3.0f dB: %2d of 20 decoded, SNR read %+.1f dB off, DT within %.2f s, Hz within %.1f\n",
               snrs[i], r.decoded, r.snr_err, r.dt_err_max, r.hz_err_max);
        CHECK(r.false_ == 0, "at %.0f dB: no false decodes (%d)", snrs[i], r.false_);
        CHECK(r.decoded >= least[i], "at %.0f dB: %d of 20 decoded, at least %d", snrs[i], r.decoded, least[i]);
        if (snrs[i] >= -13.0 && r.decoded) {
            CHECK(r.dt_err_max <= 0.08, "at %.0f dB: DT within 0.08 s (%.2f)", snrs[i], r.dt_err_max);
            // the bins lie 3.125 Hz apart: half of it, and a little where a signal lies between two
            CHECK(r.hz_err_max <= 2.5, "at %.0f dB: within 2.5 Hz (%.1f)", snrs[i], r.hz_err_max);
            CHECK(fabs(r.snr_err) <= 3.0, "at %.0f dB: SNR within 3 dB on average (%+.1f)", snrs[i], r.snr_err);
        }
    }
    ft8rx_stop();
}

// a nonstandard callsign, sent whole after CQ, then only as its hash: the decoder's table gives it back
static void test_hash(void) {
    start();
    int64_t slot = now_slot() + 1;
    if (slot % 2)
        slot++;
    G.n = 0;
    CHECK(add(slot, "CQ Q1ABCDE", 1200.0, 0.1, 0.0, true), "CQ Q1ABCDE encodes (nonstandard)");
    CHECK(until_decoded(slot), "the slot of CQ Q1ABCDE is decoded");
    int n;
    ft8rx_msgs(&n, NULL);
    CHECK(find("CQ Q1ABCDE") != NULL, "CQ Q1ABCDE decoded (%d decodes)", n);
    G.n = 0;
    CHECK(add(slot + 2, "Q2XY Q1ABCDE RR73", 1210.0, 0.1, 0.0, false), "Q2XY Q1ABCDE RR73 encodes (its hash)");
    CHECK(until_decoded(slot + 2), "the slot of the reply is decoded");
    const ft8rx_msg *m = ft8rx_msgs(&n, NULL);
    CHECK(n == 1 && !strcmp(m[0].text, "Q2XY <Q1ABCDE> RR73"), "the hashed call from the table: %s",
          n ? m[0].text : "(nothing)");
    ft8rx_stop();
}

// a station on time and a strong one late: their decodes by 14.3 s into the slot, DT, the frequency, SNR; the status;
// the console
static void test_timing(void) {
    start();
    int64_t slot = now_slot() + 1;
    if (slot % 2)
        slot++;
    G.n = 0;
    add(slot, "CQ Q7PQR FN31", 1503.125, 0.0, -5.0, false);
    add(slot, "Q7PQR Q5KL R-07", 2953.0, 0.62, 25.0, false);   // near the waterfall's top in level and in Hz
    for (int i = 0; i < 40000 && now_slot() < slot; i++)
        sim_run(1);
    sim_run(14300);
    ft8rx_status s;
    ft8rx_get(&s);
    CHECK(s.last_slot == slot && !s.decoding, "decoded by 14.3 s into the slot (last %lld of %lld)",
          (long long)s.last_slot, (long long)slot);
    const ft8rx_msg *m = find("CQ Q7PQR FN31");
    CHECK(m != NULL, "CQ Q7PQR FN31 decoded");
    if (m) {
        CHECK(abs(m->dt_cs) <= 8, "on time: DT %+.2f s", m->dt_cs / 100.0);
        CHECK(NEAR(m->hz, 1503.125, 1.6), "at 1503 Hz: %.1f", (double)m->hz);
        CHECK(NEAR(m->snr_db, -5, 3), "SNR -5 dB: %d", m->snr_db);
    }
    m = find("Q7PQR Q5KL R-07");
    CHECK(m != NULL, "the strong one decoded too");
    if (m) {
        CHECK(abs(m->dt_cs - 62) <= 8, "DT +0.62 s: %+.2f s", m->dt_cs / 100.0);
        CHECK(NEAR(m->hz, 2953.0, 2.5), "at 2953 Hz: %.1f", (double)m->hz);
        CHECK(m->snr_db >= 15, "SNR +25 dB: %d", m->snr_db);
        CHECK(ft8rx_msgs(&(int){0}, NULL)[0].snr_db == m->snr_db, "the strongest first");
    }
    CHECK(s.late == 0, "no block lost (%u)", (unsigned)s.late);
    uint32_t seq;
    const float *p = ft8rx_power(&seq);
    CHECK(p != NULL && seq > 90, "the spectra for the display (%u)", (unsigned)seq);
    cons_exec(&g_app.con, "ft8 decodes");
    ft8rx_stop();
}

static void test_no_clock(void) {
    CHECK(ft8rx_start(g_mem, 1000, FT8RX_FT8) != NULL, "too little memory: refused");
    CHECK(!ft8rx_running(), "and not running");
    CHECK(FT8RX_MEM <= 125760u, "the decoder fits beside the FT8 screen's waterfall (%u bytes)",
          (unsigned)FT8RX_MEM);
    int64_t ms;   // app_init: no clock
    bool clock = app_utc_ms(&ms);
    start();
    sim_run(20000);
    ft8rx_status s;
    ft8rx_get(&s);
    uint32_t seq;
    CHECK(clock || (s.phase == FT8RX_WAIT && s.slots == 0), "no clock: it waits (phase %d, %u slots)", (int)s.phase,
          (unsigned)s.slots);
    CHECK(ft8rx_power(&seq) != NULL && seq > 100, "and the display has its spectra (%u)", (unsigned)seq);
    ft8rx_stop();
}

// On demand (osw_tests ft8wf; in the CI the workflow "tests" started by hand with the study ft8wf): what the
// waterfall's 4 bits cost against 8 bits (0.5 dB steps, as ft8_lib keeps it). Each slot twice, alike to the sample
// (the same stations, the noise from the same seed), once with each; 20 stations a slot, WF_SLOTS slots an SNR.
#define WF_SLOTS 3
void test_ft8wf(void) {
    static const double snrs[] = {-17, -18, -19, -20, -21};
    enum { NS = sizeof snrs / sizeof snrs[0] };
    int got[2][NS] = {{0}}, false_ = 0, lost = 0;
    sim_reset(true);
    app_init(false);
    memset(&G, 0, sizeof G);
    G.rng = 12345u;
    sim_run(10);
    app_set_utc_ms(T0_MS);
    G.t0_ms = T0_MS;
    sim_set_core1(feed);
    for (int i = 0; i < NS; i++)
        for (int k = 0; k < WF_SLOTS; k++)
            for (int v = 0; v < 2; v++) {   // 4 bits, then 8
                ft8rx_test_wf8(v == 1);
                start();
                sweep r = one_slot(snrs[i], 0x9E3779B9u * (uint32_t)(i * WF_SLOTS + k + 1), k);
                ft8rx_stop();
                if (r.false_ < 0) {
                    lost++;
                    continue;
                }
                got[v][i] += r.decoded;
                false_ += r.false_;
            }
    ft8rx_test_wf8(false);
    sim_set_core1(NULL);
    printf("  ft8's waterfall, 4 bits against 8: 20 stations a slot, %d slots an SNR, each slot alike for both\n",
           WF_SLOTS);
    int total[2] = {0, 0};
    double half[2] = {NAN, NAN};
    for (int i = 0; i < NS; i++) {
        printf("    SNR %+3.0f dB: 4 bits %2d, 8 bits %2d of %d\n", snrs[i], got[0][i], got[1][i], 20 * WF_SLOTS);
        for (int v = 0; v < 2; v++) {
            total[v] += got[v][i];
            double p0 = i ? got[v][i - 1] / (20.0 * WF_SLOTS) : 1.0, p1 = got[v][i] / (20.0 * WF_SLOTS);
            if (i && isnan(half[v]) && p0 >= 0.5 && p1 < 0.5)   // the SNR where half are decoded
                half[v] = snrs[i - 1] + (p0 - 0.5) / (p0 - p1) * (snrs[i] - snrs[i - 1]);
        }
    }
    printf("    half decoded at %.2f dB with 4 bits, at %.2f dB with 8 bits; %d against %d in all\n", half[0], half[1],
           total[0], total[1]);
    CHECK(lost == 0, "every slot decoded in time (%d were not)", lost);
    CHECK(false_ == 0, "no false decodes (%d)", false_);
    CHECK(10 * total[0] >= 9 * total[1], "4 bits decode at least 90 %% of what 8 bits do: %d against %d", total[0],
          total[1]);
}

void test_ft8(void) {
    sim_reset(true);
    app_init(false);
    memset(&G, 0, sizeof G);
    G.rng = 12345u;
    sim_run(10);
    test_no_clock();
    app_set_utc_ms(T0_MS);
    G.t0_ms = T0_MS;
    G.samples = 0;
    sim_set_core1(feed);
    test_timing();
    test_hash();
    test_sensitivity();
    sim_set_core1(NULL);
}
