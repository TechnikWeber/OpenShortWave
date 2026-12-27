// The receive DSP of rxdsp.c: its filters, the demodulators (SSB, CW, AM, SAM, FM) with their levels and sidebands,
// the AGC, the I/Q correction and its measurement (iqcal.c), the noise blanker, noise reduction and notch (anr.c);
// then the receiver of the application on the simulated band, through the console, with rx iqcal, rx smcal, the
// S-meter between the bands and the squelch on a carrier of the simulator.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "interp.h"
#include "iqcal.h"
#include "rx.h"
#include "rxdsp.h"
#include "sim.h"
#include "simrx.h"
#include "test.h"

#define PI_D 3.14159265358979323846
#define FS_IN 93750.0
#define FS_A 15625.0
#define IF_HZ (-12000.0)   // the receive frequency from the LO, as the radio has it

static rxdsp_t g_d;
static float g_y[32768];   // audio
static cpx g_x[4096];

typedef struct {
    double f;       // frequency from the LO [Hz]
    double amp;
    double am_m, am_f;     // AM: depth and tone
    double fm_dev, fm_f;   // FM: deviation and tone
    double iq_g, iq_ph;    // I/Q impairment: Q = amp / g x sin(theta + ph)
    double t;              // time [s]
} sigdef;

static void gen(sigdef *s, cpx *x, int n) {
    for (int i = 0; i < n; i++, s->t += 1.0 / FS_IN) {
        double th = 2.0 * PI_D * s->f * s->t, a = s->amp;
        if (s->am_m > 0.0)
            a *= 1.0 + s->am_m * cos(2.0 * PI_D * s->am_f * s->t);
        if (s->fm_dev > 0.0)
            th += s->fm_dev / s->fm_f * sin(2.0 * PI_D * s->fm_f * s->t);
        x[i].re = (float)(a * cos(th));
        x[i].im = s->iq_g > 0.0 ? (float)(a / s->iq_g * sin(th + s->iq_ph * PI_D / 180.0)) : (float)(a * sin(th));
    }
}

// Run the chain for sec seconds of the signal; returns the audio samples in g_y, the newest last (of a long run
// the newest 1.0 to 2.1 s only).
static int run(sigdef *s, double sec) {
    int total = (int)(sec * FS_IN), na = 0;
    const int cap = (int)(sizeof g_y / sizeof g_y[0]), keep = cap / 2;
    while (total > 0) {
        int k = total > 4096 ? 4096 : total;
        if (na + k / RXD_DEC + 1 > cap) {
            memmove(g_y, g_y + na - keep, (size_t)keep * sizeof g_y[0]);
            na = keep;
        }
        gen(s, g_x, k);
        na += rxd_process(&g_d, g_x, k, g_y + na);
        total -= k;
    }
    return na;
}

// The amplitude of the audio at f over y[0..n), Hann window.
static double amp_at(const float *y, int n, double f) {
    double re = 0.0, im = 0.0, ws = 0.0;
    for (int i = 0; i < n; i++) {
        double w = 0.5 - 0.5 * cos(2.0 * PI_D * i / n), a = 2.0 * PI_D * f * i / FS_A;
        re += w * y[i] * cos(a);
        im -= w * y[i] * sin(a);
        ws += w;
    }
    return 2.0 * sqrt(re * re + im * im) / ws;
}

static double db(double x) {
    return 20.0 * log10(x + 1e-30);
}

static void config(rxd_kind k, float lo, float hi, float pitch, rxd_agc agc) {
    rxd_config c;
    memset(&c, 0, sizeof c);
    c.kind = k;
    c.lo_hz = lo;
    c.hi_hz = hi;
    c.pitch_hz = pitch;
    c.offset_hz = (float)IF_HZ;
    c.iq_gain = 1.0f;
    c.agc = agc;
    c.agc_max_db = 80.0f;
    c.gain_db = 0.0f;
    rxd_init(&g_d);
    rxd_set(&g_d, &c);
}

// A tone at f_rx from the receive frequency through mode k: the audio's amplitude at f_audio, after 0.25 s.
static double tone(rxd_kind k, float lo, float hi, float pitch, double f_rx, double f_audio) {
    config(k, lo, hi, pitch, RXD_AGC_OFF);
    sigdef s = {.f = IF_HZ + f_rx, .amp = 0.01};
    int n = run(&s, 0.5);
    return amp_at(g_y + n / 2, n / 2, f_audio);
}

static double response_db(const float *h, int n, double f, double fs) {
    double re = 0.0, im = 0.0;
    for (int i = 0; i < n; i++) {
        re += h[i] * cos(2.0 * PI_D * f * i / fs);
        im -= h[i] * sin(2.0 * PI_D * f * i / fs);
    }
    return db(sqrt(re * re + im * im));
}

static void test_filters(void) {
    config(RXD_SSB, 300.0f, 3000.0f, 0.0f, RXD_AGC_OFF);
    double p = response_db(g_d.dec_h, RXD_DEC_TAPS, 5900.0, FS_IN), s = response_db(g_d.dec_h, RXD_DEC_TAPS, 9700.0, FS_IN);
    CHECK(p > -0.05 && s < -75.0, "decimation: %.3f dB at 5.9 kHz, %.1f dB at 9.7 kHz", p, s);
    double e = response_db(g_d.ch_h, g_d.ch_n, 1350.0, FS_A), f = response_db(g_d.ch_h, g_d.ch_n, 1100.0, FS_A),
           st = response_db(g_d.ch_h, g_d.ch_n, 1600.0, FS_A);
    CHECK(NEAR(e, -6.0, 0.3) && f > -0.1 && st < -65.0,
          "channel filter of 2.7 kHz (%d taps): %.2f dB at the edge, %.2f dB 250 Hz inside, %.1f dB 250 Hz out",
          g_d.ch_n, e, f, st);
    config(RXD_CW, -125.0f, 125.0f, 600.0f, RXD_AGC_OFF);
    CHECK(g_d.ch_n == RXD_CH_TAPS_MAX && response_db(g_d.ch_h, g_d.ch_n, 400.0, FS_A) < -65.0,
          "CW 250 Hz: %d taps, %.1f dB 400 Hz off the dial", g_d.ch_n, response_db(g_d.ch_h, g_d.ch_n, 400.0, FS_A));
    // the design in single precision, as core 1 makes the channel filter, against the double one
    static float hd[RXD_CH_TAPS_MAX], hf[RXD_CH_TAPS_MAX];
    static const struct {
        int n;
        double fc;
    } k[] = {{RXD_CH_TAPS_MAX, 125.0 / FS_A}, {201, 1350.0 / FS_A}, {15, 6500.0 / FS_A}};
    double worst = 0.0;
    for (size_t i = 0; i < sizeof k / sizeof k[0]; i++) {
        rxd_lowpass(hd, k[i].n, k[i].fc, 70.0);
        rxd_lowpass_f(hf, k[i].n, k[i].fc, 70.0);
        for (int j = 0; j < k[i].n; j++)
            worst = fmax(worst, fabs((double)hd[j] - (double)hf[j]));
    }
    CHECK(worst < 1e-6, "the channel filter in single precision: the taps within %.2g of the double design", worst);
}

static void test_demod(void) {
    double a = tone(RXD_SSB, 300.0f, 3000.0f, 0.0f, 1000.0, 1000.0);
    CHECK(NEAR(db(a / 0.01), 0.0, 0.3), "USB: a tone 1 kHz above the dial gives 1 kHz at its level (%.2f dB)",
          db(a / 0.01));
    a = tone(RXD_SSB, 300.0f, 3000.0f, 0.0f, -1000.0, 1000.0);
    CHECK(db(a / 0.01) < -65.0, "USB: the other sideband %.1f dB", db(a / 0.01));
    a = tone(RXD_SSB, -3000.0f, -300.0f, 0.0f, -1000.0, 1000.0);
    CHECK(NEAR(db(a / 0.01), 0.0, 0.3), "LSB: 1 kHz below the dial (%.2f dB)", db(a / 0.01));
    a = tone(RXD_SSB, -3000.0f, -300.0f, 0.0f, 1000.0, 1000.0);
    CHECK(db(a / 0.01) < -65.0, "LSB: the other sideband %.1f dB", db(a / 0.01));
    a = tone(RXD_CW, -250.0f, 250.0f, 600.0f, 0.0, 600.0);
    CHECK(NEAR(db(a / 0.01), 0.0, 0.3), "CW: a carrier on the dial sounds at 600 Hz (%.2f dB)", db(a / 0.01));
    a = tone(RXD_CW, -250.0f, 250.0f, 600.0f, 100.0, 700.0);
    CHECK(NEAR(db(a / 0.01), 0.0, 0.5), "CW: 100 Hz higher sounds at 700 Hz (%.2f dB)", db(a / 0.01));
    a = tone(RXD_CW, -250.0f, 250.0f, -600.0f, 100.0, 500.0);
    CHECK(NEAR(db(a / 0.01), 0.0, 0.5), "CWR: 100 Hz higher sounds at 500 Hz (%.2f dB)", db(a / 0.01));
    a = tone(RXD_CW, -250.0f, 250.0f, 600.0f, 1000.0, 1600.0);
    CHECK(db(a / 0.01) < -60.0, "CW 500 Hz: a carrier 1 kHz off %.1f dB", db(a / 0.01));

    config(RXD_AM, -4500.0f, 4500.0f, 0.0f, RXD_AGC_OFF);
    sigdef s = {.f = IF_HZ, .amp = 0.02, .am_m = 0.5, .am_f = 1000.0};
    int n = run(&s, 0.8);
    a = amp_at(g_y + n / 2, n / 2, 1000.0);
    CHECK(NEAR(db(a / 0.01), 0.0, 0.3), "AM: 50 %% of a carrier of 0.02 gives 0.01 (%.2f dB)", db(a / 0.01));
    sigdef faded = {.f = IF_HZ + 40.0, .amp = 0.005, .am_m = 2.0, .am_f = 1000.0};   // the carrier 12 dB down
    n = run(&faded, 0.8);
    double e1 = amp_at(g_y + n / 2, n / 2, 1000.0), e2 = amp_at(g_y + n / 2, n / 2, 2000.0);

    // SAM: the synchronous detector on a carrier 40 Hz off the dial; with the carrier faded under its sidebands
    rxd_config cs = g_d.cfg;
    cs.sam = true;
    rxd_set(&g_d, &cs);
    sigdef sm = {.f = IF_HZ + 40.0, .amp = 0.02, .am_m = 0.5, .am_f = 1000.0};
    n = run(&sm, 0.8);
    a = amp_at(g_y + n / 2, n / 2, 1000.0);
    CHECK(NEAR(db(a / 0.01), 0.0, 0.3) && rxd_sam_lock(&g_d) > 0.9f && NEAR(rxd_sam_hz(&g_d), 40.0, 1.0),
          "SAM: 50 %% of a carrier 40 Hz off gives 0.01 (%.2f dB), lock %.2f at %.1f Hz", db(a / 0.01),
          (double)rxd_sam_lock(&g_d), (double)rxd_sam_hz(&g_d));
    faded.t = 0.0;
    n = run(&faded, 0.8);
    double s1 = amp_at(g_y + n / 2, n / 2, 1000.0), s2 = amp_at(g_y + n / 2, n / 2, 2000.0);
    CHECK(db(s2 / s1) < -40.0 && db(e2 / e1) > -15.0 && rxd_sam_lock(&g_d) > 0.9f,
          "SAM: the carrier faded 12 dB under its sidebands: second harmonic %.1f dBc (the envelope's %.1f dBc), lock "
          "%.2f", db(s2 / s1), db(e2 / e1), (double)rxd_sam_lock(&g_d));
    sigdef ssb = {.f = IF_HZ + 1000.0, .amp = 0.01};   // no carrier: nothing to lock to
    run(&ssb, 0.8);
    CHECK(rxd_sam_lock(&g_d) < 0.3f, "SAM: a tone 1 kHz off and no carrier: lock %.2f", (double)rxd_sam_lock(&g_d));

    config(RXD_FM, -6000.0f, 6000.0f, 0.0f, RXD_AGC_OFF);
    sigdef f = {.f = IF_HZ, .amp = 0.001, .fm_dev = 2500.0, .fm_f = 1000.0};
    n = run(&f, 0.5);
    a = amp_at(g_y + n / 2, n / 2, 1000.0);
    CHECK(NEAR(db(a / RXD_TARGET), 0.0, 0.3), "FM: 2.5 kHz deviation gives the target level (%.2f dB)",
          db(a / RXD_TARGET));
}

static void test_agc(void) {
    config(RXD_SSB, 300.0f, 3000.0f, 0.0f, RXD_AGC_MID);
    sigdef s = {.f = IF_HZ + 1000.0, .amp = 1e-4};   // -80 dBFS
    int n = run(&s, 0.5);
    double a = amp_at(g_y + n / 2, n / 2, 1000.0);
    CHECK(NEAR(db(a / RXD_TARGET), 0.0, 1.0), "AGC: -80 dBFS reaches the target (%.2f dB)", db(a / RXD_TARGET));
    s.amp = 0.1;   // 60 dB up at once
    n = run(&s, 0.1);
    float pk = 0.0f;
    for (int i = 0; i < n; i++)
        pk = fabsf(g_y[i]) > pk ? fabsf(g_y[i]) : pk;
    a = amp_at(g_y + n - 512, 512, 1000.0);
    CHECK(db(pk / RXD_TARGET) < 3.0 && NEAR(db(a / RXD_TARGET), 0.0, 1.0),
          "AGC: 60 dB up at once: peak %.1f dB over the target, then %.2f dB", db(pk / RXD_TARGET), db(a / RXD_TARGET));
    s.amp = 1e-4;   // and down again: the gain holds for the hang time, then rises at 25 dB/s
    n = run(&s, 0.2);
    double held = amp_at(g_y + n - 512, 512, 1000.0);
    n = run(&s, 3.0);
    double back = amp_at(g_y + n - 1024, 1024, 1000.0);
    CHECK(db(held / RXD_TARGET) < -50.0 && NEAR(db(back / RXD_TARGET), 0.0, 1.0),
          "AGC: 60 dB down: after 0.2 s still %.1f dB (hang), after 3.2 s %.2f dB", db(held / RXD_TARGET),
          db(back / RXD_TARGET));
}

static void test_iq(void) {
    // a strong tone where the image of 1 kHz above the dial lies; I/Q off by 10 % and 5 degrees
    for (int corr = 0; corr < 2; corr++) {
        rxd_config c;
        memset(&c, 0, sizeof c);
        c.kind = RXD_SSB;
        c.lo_hz = 300.0f;
        c.hi_hz = 3000.0f;
        c.offset_hz = (float)IF_HZ;
        c.iq_gain = corr ? 1.1f : 1.0f;
        c.iq_phase_deg = corr ? 5.0f : 0.0f;
        c.agc = RXD_AGC_OFF;
        rxd_init(&g_d);
        rxd_set(&g_d, &c);
        sigdef s = {.f = -(IF_HZ + 1000.0), .amp = 0.01, .iq_g = 1.1, .iq_ph = 5.0};
        int n = run(&s, 0.5);
        double a = db(amp_at(g_y + n / 2, n / 2, 1000.0) / 0.01);
        if (corr)
            CHECK(a < -60.0, "I/Q corrected: the image at %.1f dB", a);
        else
            CHECK(a > -30.0 && a < -20.0, "I/Q off by 10 %% and 5 degrees: the image at %.1f dB", a);
    }
}

// The I/Q measurement on a carrier with I and Q off: either side of the LO, a DC offset and noise, a station 7 Hz
// from the image's frequency; the correction it finds takes the image out of the audio.
static float noise(uint32_t *s) {   // about normal, variance 1
    float a = 0.0f;
    for (int k = 0; k < 4; k++) {
        *s ^= *s << 13;
        *s ^= *s >> 17;
        *s ^= *s << 5;
        a += (float)(*s >> 8) * (1.0f / 16777216.0f);
    }
    return (a - 2.0f) * 1.7320508f;
}

static void iqc_run(iqcal_t *m, sigdef *s, double dc, double sigma, const sigdef *other, iqcal_result *r) {
    iqcal_start(m, s->f, FS_IN, IQC_BLOCKS);
    uint32_t rng = 12345;
    static cpx o[4096];
    bool done = false;
    while (!done) {
        gen(s, g_x, 4096);
        if (other) {   // another station, through the same detector
            sigdef t = *other;
            gen(&t, o, 4096);
            for (int i = 0; i < 4096; i++) {
                g_x[i].re += o[i].re;
                g_x[i].im += o[i].im;
            }
            ((sigdef *)other)->t = t.t;
        }
        for (int i = 0; i < 4096; i++) {
            g_x[i].re += (float)(dc + sigma * noise(&rng));
            g_x[i].im += (float)(dc + sigma * noise(&rng));
        }
        done = iqcal_push(m, g_x, 4096);
    }
    iqcal_result_get(m, 1.0f, 0.0f, r);
}

static void test_iqcal(void) {
    static const struct {
        double f, g, ph, dc, sigma;
    } k[] = {{IF_HZ, 1.1, 5.0, 0.0, 0.0}, {20000.0, 0.95, -3.0, 0.02, 3e-5}};
    static iqcal_t m;
    iqcal_result r;
    for (size_t t = 0; t < sizeof k / sizeof k[0]; t++) {
        sigdef s = {.f = k[t].f, .amp = 0.01, .iq_g = k[t].g, .iq_ph = k[t].ph};
        iqc_run(&m, &s, k[t].dc, k[t].sigma, NULL, &r);
        // the image without a correction: |1 - e^(-j ph) / g|^2 / |1 + e^(j ph) / g|^2
        double ph = k[t].ph * PI_D / 180.0, g = k[t].g, c = cos(ph) / g, sn = sin(ph) / g;
        double raw = 10.0 * log10(((1.0 - c) * (1.0 - c) + sn * sn) / ((1.0 + c) * (1.0 + c) + sn * sn));
        CHECK(NEAR(r.gain, g, 0.001) && NEAR(r.phase_deg, k[t].ph, 0.02) && NEAR(r.image_raw_db, raw, 0.3) &&
                  r.image_new_db < -70.0 && NEAR(r.level_dbfs, -40.0, 0.1) && r.scatter_db < -60.0 &&
                  r.blocks == IQC_BLOCKS,
              "I/Q measured on %+.0f Hz: gain %.4f (%.2f), phase %.3f (%.1f), image %.1f dB (%.1f), with the new "
              "correction %.1f dB, carrier %.2f dBFS, scatter %.1f dB",
              k[t].f, r.gain, g, r.phase_deg, k[t].ph, r.image_raw_db, raw, r.image_new_db, r.level_dbfs,
              r.scatter_db);
        // the correction found, in the DSP: a tone at the image's frequency is gone from the audio
        rxd_config c2;
        memset(&c2, 0, sizeof c2);
        c2.kind = RXD_SSB;
        c2.lo_hz = 300.0f;
        c2.hi_hz = 3000.0f;
        c2.offset_hz = (float)IF_HZ;
        c2.iq_gain = r.gain;
        c2.iq_phase_deg = r.phase_deg;
        c2.agc = RXD_AGC_OFF;
        rxd_init(&g_d);
        rxd_set(&g_d, &c2);
        sigdef img = {.f = -(IF_HZ + 1000.0), .amp = 0.01, .iq_g = g, .iq_ph = k[t].ph};
        int n = run(&img, 0.5);
        double a = db(amp_at(g_y + n / 2, n / 2, 1000.0) / 0.01);
        CHECK(a < -60.0, "with the measured correction the image of 1 kHz is %.1f dB", a);
    }
    // a station 7 Hz from the image's frequency, 20 dB under the carrier: it turns between the blocks
    sigdef s = {.f = IF_HZ, .amp = 0.01, .iq_g = 1.08, .iq_ph = 4.0};
    sigdef st = {.f = -IF_HZ + 7.0, .amp = 0.001, .iq_g = 1.08, .iq_ph = 4.0};
    iqc_run(&m, &s, 0.0, 0.0, &st, &r);
    CHECK(r.scatter_db > -35.0, "a station 7 Hz from the image: the scatter %.1f dB gives it away", r.scatter_db);
}

// Speech-like bursts: a pitch of 110-200 Hz with its harmonics up to 3.4 kHz under two formants, 300 ms on with
// ramps of 20 ms, 150 ms off; a new voice in each burst.
#define SP_PERIOD 7031   // 0.45 s
#define SP_ON 4688       // 0.3 s
typedef struct {
    uint32_t rng;
    double f0, ph[32], amp[32];
    int nh;
} speech_t;

static double urand(uint32_t *s) {
    *s ^= *s << 13;
    *s ^= *s >> 17;
    *s ^= *s << 5;
    return (double)(*s >> 8) / 16777216.0;
}

static float speech(speech_t *s, int i) {
    int p = i % SP_PERIOD;
    if (p == 0) {
        s->f0 = 110.0 + 90.0 * urand(&s->rng);
        double fa = 500.0 + 400.0 * urand(&s->rng), fb = 1200.0 + 1000.0 * urand(&s->rng);
        s->nh = (int)(3400.0 / s->f0);
        s->nh = s->nh > 31 ? 31 : s->nh;
        for (int h = 1; h <= s->nh; h++) {
            double fh = h * s->f0, a = (fh - fa) / 250.0, b = (fh - fb) / 350.0;
            s->amp[h] = exp(-a * a) + 0.6 * exp(-b * b) + 0.02;
            s->ph[h] = 2.0 * PI_D * urand(&s->rng);
        }
    }
    if (p >= SP_ON)
        return 0.0f;
    double t = p / FS_A, env = fmin(1.0, fmin(t / 0.02, (SP_ON / FS_A - t) / 0.02)), v = 0.0;
    for (int h = 1; h <= s->nh; h++)
        v += s->amp[h] * sin(2.0 * PI_D * h * s->f0 * t + s->ph[h]);
    return (float)(0.05 * v * env);
}

static bool speech_on(int i) {
    return i >= 0 && i % SP_PERIOD < SP_ON;
}

typedef struct {
    double pause_in, pause_out, burst_in, burst_out;   // powers, after 1.5 s
    double tc, ts, tw;                                  // the carrier's DFT over the last 2 s
} anr_meas;

// 4 s through anr at a level, with or without the notch: speech (or not), noise of 0.01, a carrier of 0.05 at fc
// (0 for none).
static void anr_run(int level, bool notch, bool talk, double fc, anr_meas *m) {
    static anr_t a;
    static float ring[ANR_N];   // the inputs, to compare with the output ANR_N samples later
    static float clean[ANR_N];
    anr_init(&a);
    anr_set(&a, level, notch);
    speech_t sp = {.rng = 99};
    uint32_t rng = 7;
    memset(m, 0, sizeof *m);
    const int n = (int)(4.0 * FS_A), m0 = (int)(2.0 * FS_A);
    for (int i = 0; i < n; i++) {
        float s = talk ? speech(&sp, i) : 0.0f, nz = 0.01f * noise(&rng);
        float c = fc > 0.0 ? (float)(0.05 * sin(2.0 * PI_D * fc * i / FS_A)) : 0.0f;
        float x = s + nz + c, y = anr_push(&a, x);
        int j = i - ANR_N;   // the input y belongs to
        float xj = ring[i % ANR_N], nj = xj - clean[i % ANR_N];
        ring[i % ANR_N] = x;
        clean[i % ANR_N] = s + c;
        if (j < (int)(1.5 * FS_A))
            continue;
        if (talk && speech_on(j)) {
            m->burst_in += (double)xj * xj;
            m->burst_out += (double)y * y;
        } else if (!speech_on(j) || !talk) {
            m->pause_in += (double)nj * nj;
            m->pause_out += (double)y * y;
        }
        if (fc > 0.0 && j >= m0 && j < m0 + (int)(1.5 * FS_A)) {   // the carrier, Hann window
            int k = j - m0, len = (int)(1.5 * FS_A);
            double w = 0.5 - 0.5 * cos(2.0 * PI_D * k / len), ph = 2.0 * PI_D * fc * j / FS_A;
            m->tc += w * y * cos(ph);
            m->ts += w * y * sin(ph);
            m->tw += w;
        }
    }
}

static void test_anr(void) {
    static const double k_pause[4] = {0.0, -7.0, -10.0, -13.0};
    anr_meas m;
    for (int lv = 1; lv <= 3; lv++) {
        anr_run(lv, false, true, 0.0, &m);
        double p = 10.0 * log10(m.pause_out / m.pause_in), b = 10.0 * log10(m.burst_out / m.burst_in);
        CHECK(p < k_pause[lv] && b > -1.0, "NR %d on speech in noise: the pauses %+.1f dB, the speech %+.2f dB", lv, p,
              b);
    }
    anr_run(0, false, true, 0.0, &m);
    double off = 10.0 * log10(m.burst_out / m.burst_in);
    CHECK(NEAR(off, 0.0, 0.05), "NR off: the audio as it was, 16 ms later (%+.3f dB)", off);
    for (int t = 0; t < 2; t++) {   // a carrier of 1500 Hz, alone and under speech with NR 2
        anr_run(t ? 2 : 0, true, t == 1, 1500.0, &m);
        double c = db(2.0 * hypot(m.tc, m.ts) / m.tw / 0.05);
        CHECK(c < -30.0, "notch: a steady carrier %s goes to %.1f dB", t ? "under speech, NR 2," : "alone", c);
    }
    anr_run(0, true, true, 0.0, &m);
    CHECK(NEAR(10.0 * log10(m.burst_out / m.burst_in), 0.0, 0.5), "notch on speech: it stays (%+.2f dB)",
          10.0 * log10(m.burst_out / m.burst_in));
}

// The noise blanker: pulses every 10 ms on a weak SSB tone; blanked, the clicks go and the tone stays (the gaps
// cost it 3.5 % of its samples: sidebands 15 dB down, which is what is left).
static void test_nb(void) {
    double resid[2], amp[2];
    uint32_t pulses = 0;
    for (int nb = 0; nb < 2; nb++) {
        rxd_config c;
        memset(&c, 0, sizeof c);
        c.kind = RXD_SSB;
        c.lo_hz = 300.0f;
        c.hi_hz = 3000.0f;
        c.offset_hz = (float)IF_HZ;
        c.iq_gain = 1.0f;
        c.agc = RXD_AGC_OFF;
        c.nb = nb == 1;
        rxd_init(&g_d);
        rxd_set(&g_d, &c);
        sigdef s = {.f = IF_HZ + 1000.0, .amp = 0.001};
        uint32_t rng = 5;
        int na = 0, total = (int)(0.6 * FS_IN);
        for (int done = 0; done < total; done += 4096) {
            int k = total - done > 4096 ? 4096 : total - done;
            gen(&s, g_x, k);
            for (int i = 0; i < k; i++) {
                g_x[i].re += 1e-4f * noise(&rng);
                g_x[i].im += 1e-4f * noise(&rng);
                if ((done + i) % 938 < 2) {   // a pulse of two samples, 54 dB over the tone
                    g_x[i].re += 0.5f;
                    g_x[i].im += 0.5f;
                }
            }
            na += rxd_process(&g_d, g_x, k, g_y + na);
        }
        int n0 = na / 3, n = na - n0;   // after the filters have settled
        double a, snr;
        double cr = 0.0, si = 0.0;
        for (int i = 0; i < n; i++) {
            cr += g_y[n0 + i] * cos(2.0 * PI_D * 1000.0 * i / FS_A);
            si += g_y[n0 + i] * sin(2.0 * PI_D * 1000.0 * i / FS_A);
        }
        double ar = 2.0 * cr / n, ai = 2.0 * si / n, pe = 0.0;
        for (int i = 0; i < n; i++) {
            double v = ar * cos(2.0 * PI_D * 1000.0 * i / FS_A) + ai * sin(2.0 * PI_D * 1000.0 * i / FS_A);
            pe += (g_y[n0 + i] - v) * (g_y[n0 + i] - v);
        }
        a = hypot(ar, ai);
        snr = 10.0 * log10(a * a / 2.0 / (pe / n));
        resid[nb] = snr;
        amp[nb] = a;
        if (nb)
            pulses = rxd_nb_pulses(&g_d);
    }
    CHECK(resid[1] - resid[0] > 15.0 && NEAR(db(amp[1] / 0.001), 0.0, 1.0) && pulses >= 55 && pulses <= 65,
          "noise blanker: pulses every 10 ms, the tone %.1f dB over the rest, blanked %.1f dB (%u pulses), the tone "
          "%+.2f dB",
          resid[0], resid[1], pulses, db(amp[1] / 0.001));
}

// ---------------------------------------------------------------- the application on the simulated band
static char g_con[8192];
static size_t g_con_n;

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
}

static const char *cmd(const char *line, uint32_t ms) {
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, line);
    sim_run(ms);
    return g_con;
}

static double field(const char *key) {
    char k[48];
    snprintf(k, sizeof k, "\"%s\":", key);
    const char *p = strstr(g_con, k);
    return p ? atof(p + strlen(k)) : -999.0;
}

static void test_app_rx(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    app_set_utc_ms(1798036327000LL);
    simrx_start(false);
    CHECK(app_rx_lo_hz() == radio_rx_hz(&g_app.radio) + RX_IF_HZ, "the receive LO %d Hz above the dial", RX_IF_HZ);
    cmd("mode cw", 0);
    cmd("freq 14219800", 600);   // the carrier of the band, -109 dBm
    cmd("rx audio", 0);
    // 14 dB under the AGC's threshold of -95 dBm, so 14 dB under its -12 dBFS; volume 50 takes 12 dB more
    double f = field("tone_hz"), l = field("tone_dbfs"), want = (-109.0 - RX_AGC_THR_DBM) + db(RXD_TARGET) + db(0.25);
    CHECK(NEAR(f, 600.0, 3.0) && NEAR(l, want, 3.0), "CW on the carrier of 14.2198 MHz: %.1f Hz at %.1f dBFS "
          "(%.1f expected): %s", f, l, want, g_con);
    cmd("rx pitch 700", 400);
    cmd("rx audio", 0);
    CHECK(NEAR(field("tone_hz"), 700.0, 3.0), "pitch 700 Hz: %.1f Hz", field("tone_hz"));
    cmd("rx vol 0", 300);
    cmd("rx audio", 0);
    CHECK(field("rms_dbfs") < -150.0, "volume 0: %.1f dBFS", field("rms_dbfs"));
    cmd("rx vol 50", 0);
    cmd("rx mute on", 300);
    cmd("rx audio", 0);
    CHECK(field("rms_dbfs") < -150.0, "muted: %.1f dBFS", field("rms_dbfs"));
    cmd("rx mute off", 0);
    cmd("mode usb", 0);
    cmd("freq 14.2M", 1500);   // the station of 14.200 MHz, talking or between overs
    cmd("rx status", 0);
    double g = field("agc_gain_db");
    CHECK(g > 10.0 && g < 80.0 && field("if_hz") == RX_IF_HZ, "USB on 14.200 MHz: AGC gain %.1f dB: %s", g, g_con);
    cmd("keys inject btn2 short", 50);   // filter_next: 2.7 kHz -> 3 kHz
    CHECK(g_rx.width_hz[MODE_USB] == 3000, "BTN2: the next filter (%d)", g_rx.width_hz[MODE_USB]);

    // the knob's functions, from a double push of the encoder (its default)
    cmd("keys inject enc double", 0);
    cmd("keys turn 5", 0);
    CHECK(g_app.knob == KNOB_VOL && g_rx.vol == 60, "knob: volume 50 + 5 detents = %d", g_rx.vol);
    cmd("keys turn 50", 0);
    CHECK(g_rx.vol == 100, "knob: volume holds at %d", g_rx.vol);
    cmd("keys inject enc double", 0);
    cmd("keys turn -1", 0);
    CHECK(g_app.knob == KNOB_FILTER && g_rx.width_hz[MODE_USB] == 2700, "knob: filter one narrower (%d)",
          g_rx.width_hz[MODE_USB]);
    cmd("keys turn -9", 0);
    CHECK(g_rx.width_hz[MODE_USB] == 1800, "knob: the narrowest filter holds (%d)", g_rx.width_hz[MODE_USB]);
    cmd("keys inject enc double", 0);
    cmd("keys turn 3", 0);
    CHECK(g_app.knob == KNOB_RIT && g_app.radio.rit_on && g_app.radio.rit_hz == 30, "knob: RIT %d Hz",
          (int)g_app.radio.rit_hz);
    cmd("keys inject enc double", 0);
    uint16_t p0 = g_app.set.max_pep_dw[OSW_BANK_20];
    cmd("keys turn -2", 0);
    CHECK(g_app.knob == KNOB_POWER && g_app.set.max_pep_dw[OSW_BANK_20] == p0 - 20,
          "knob: the band's power 2 W lower (%u dW)", g_app.set.max_pep_dw[OSW_BANK_20]);
    cmd("keys inject enc double", 0);
    uint32_t f0 = g_app.radio.vfo[g_app.radio.cur];
    cmd("keys turn 2", 0);
    CHECK(g_app.knob == KNOB_FREQ && g_app.radio.vfo[g_app.radio.cur] == f0 + 2 * g_app.radio.step_hz,
          "knob: back on the frequency, 2 steps up (%lu)", (unsigned long)g_app.radio.vfo[g_app.radio.cur]);

    // SAM on the broadcast station of 7.205 MHz; the RIT of 30 Hz from the knob above puts its carrier 30 Hz under the
    // receive frequency
    cmd("mode am", 0);
    cmd("freq 7205000", 0);
    cmd("rx sam on", 1500);
    cmd("rx status", 0);
    CHECK(strstr(g_con, "\"sam\":true") && field("sam_lock") > 0.5 && NEAR(field("sam_hz"), -30.0, 3.0),
          "rx sam on 7.205 MHz with RIT +30 Hz: lock %.2f, carrier %.1f Hz: %s", field("sam_lock"), field("sam_hz"),
          g_con);
    cmd("rx sam off", 0);
    simrx_stop();
}

// rx iqcal on the simulator's carrier with the detector off by 8 % and 4 degrees: the measurement, apply, the image
// gone from the spectrum, and a second measurement with the correction in use.
static void test_app_iqcal(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    simrx_start(false);
    cmd("mode usb", 0);
    cmd("freq 14.1M", 0);   // the LO 12 kHz above: the image of 14.100 at 14.124 MHz, where the band is quiet
    cmd("sim iq gain=1.08 phase=4", 0);
    cmd("sim carrier 14.1M dbm=-50", 400);
    float hz = spec_bin_hz((float)CODEC_FS_HZ);
    int kc = SPEC_N / 2 - (int)lroundf(12000.0f / hz), ki = SPEC_N / 2 + (int)lroundf(12000.0f / hz);
    float before = -200.0f;
    for (int k = ki - 3; k <= ki + 3; k++)
        before = g_rx.spec.db[k] > before ? g_rx.spec.db[k] : before;
    before -= g_rx.spec.db[kc];
    cmd("rx iqcal", 0);
    CHECK(strstr(g_con, "\"ok\":true") && NEAR(field("gain"), 1.08, 0.003) && NEAR(field("phase_deg"), 4.0, 0.1) &&
              NEAR(field("f_hz"), 14100000.0, 30.0) && strstr(g_con, "\"good\":true") &&
              strstr(g_con, "\"applied\":false"),
          "rx iqcal finds the carrier of 14.100 MHz and the detector's error: %s", g_con);
    CHECK(NEAR(field("image_raw_db"), -25.7, 1.0) && field("image_new_db") < -55.0,
          "rx iqcal: the image %.1f dB, %.1f dB with the new correction", field("image_raw_db"),
          field("image_new_db"));
    cmd("rx iqcal apply", 300);
    CHECK(strstr(g_con, "\"applied\":true") && NEAR(g_app.cal.rx_iq_gain[g_app.radio.rx_bank], 1.08, 0.003),
          "rx iqcal apply: the 20 m bank takes gain %.4f, phase %.3f", g_app.cal.rx_iq_gain[g_app.radio.rx_bank],
          g_app.cal.rx_iq_phase[g_app.radio.rx_bank]);
    float after = -200.0f;
    for (int k = ki - 3; k <= ki + 3; k++)
        after = g_rx.spec.db[k] > after ? g_rx.spec.db[k] : after;
    after -= g_rx.spec.db[kc];
    CHECK(before > -30.0f && before < -22.0f && after < -55.0f,
          "the image in the spectrum: %.1f dB under the carrier, with the correction %.1f dB", before, after);
    cmd("rx iqcal", 0);
    CHECK(field("image_now_db") < -50.0, "measured again: the image %.1f dB with the correction in use",
          field("image_now_db"));
    cmd("rx iqcal f=14.1115M", 0);   // 500 Hz under the LO
    CHECK(strstr(g_con, "\"ok\":false"), "rx iqcal refuses a carrier within 1.5 kHz of the LO: %s", g_con);
    // the S-meter: the generator claims -73 dBm, the antenna has -63: the band takes 10 dB less
    cmd("sim carrier 14.1015M dbm=-63", 400);   // 1.5 kHz above the dial, in the passband
    cmd("rx smcal -73", 0);
    CHECK(strstr(g_con, "\"applied\":true") && NEAR(field("smeter_db"), -10.0, 0.3) &&
              NEAR(field("dbm_fs"), rx_design_dbm_fs(OSW_BANK_20) - 10.0, 0.3),
          "rx smcal -73 on a carrier of -63 dBm: %s", g_con);
    cmd("rx status", 600);
    cmd("rx status", 0);
    CHECK(NEAR(field("s_dbm"), -73.0, 1.5), "the S-meter then reads %.1f dBm (-73)", field("s_dbm"));
    // the squelch on that carrier: closed above it, open below it; the loudspeaker only
    cmd("rx vol 50", 0);
    cmd("rx mute off", 0);
    cmd("rx sql -60", 800);
    float shut = rx_out_gain();
    cmd("rx sql -90", 100);
    float open = rx_out_gain();
    cmd("rx sql off", 0);
    CHECK(shut == 0.0f && NEAR(open, 0.25, 0.001) && NEAR(rx_out_gain(), 0.25, 0.001),
          "squelch at -60 dBm on a carrier of -73: %.3f; at -90: %.3f; off: %.3f (volume 50: 0.25)", shut, open,
          rx_out_gain());
    // between the bands: at 5 MHz the filters of the 80 m bank lose 7.9 dB more than in its band (the simulator has
    // them too); the S-meter puts that back
    cmd("freq 5M", 0);
    cmd("mode usb", 0);
    cmd("sim carrier 5.0015M dbm=-63", 600);
    cmd("rx status", 0);
    float extra = bands_rx_extra_db(OSW_BANK_80, 5000000u);
    CHECK(g_app.radio.rx_bank == OSW_BANK_80 && extra > 7.0f && NEAR(field("extra_db"), extra, 0.1) &&
              NEAR(field("s_dbm"), -63.0, 1.5),
          "5 MHz: the 80 m bank loses %.1f dB more (%.2f), the S-meter reads %.1f dBm (-63)", field("extra_db"), extra,
          field("s_dbm"));
    simrx_stop();
}

// The interpolation to the DAC's rate: a tone keeps its level, its images are 60 dB down.
static double tone_level(const float *y, int n, double f, double fs) {   // amplitude, Hann window
    double re = 0.0, im = 0.0, wsum = 0.0;
    for (int i = 0; i < n; i++) {
        double w = 0.5 - 0.5 * cos(2.0 * PI_D * i / n), ph = 2.0 * PI_D * f * i / fs;
        re += w * y[i] * cos(ph);
        im += w * y[i] * sin(ph);
        wsum += w;
    }
    return 2.0 * sqrt(re * re + im * im) / wsum;
}

static void test_interp(void) {
    static interp_t ip;
    static float out[1000 * INTERP_L];
    interp_init(&ip);
    for (int n = 0; n < 1000; n++)
        interp_push(&ip, (float)(0.5 * sin(2.0 * PI_D * 1000.0 * n / FS_A)), &out[n * INTERP_L]);
    const float *y = out + 600;   // after the filter has filled
    double a = tone_level(y, 4800, 1000.0, FS_IN);
    double i1 = tone_level(y, 4800, FS_A - 1000.0, FS_IN), i2 = tone_level(y, 4800, FS_A + 1000.0, FS_IN);
    double i3 = tone_level(y, 4800, 2.0 * FS_A + 1000.0, FS_IN);
    CHECK(NEAR(a, 0.5, 0.005), "interpolation: 1 kHz keeps its level (%.4f)", a);
    CHECK(i1 < 1e-3 && i2 < 1e-3 && i3 < 1e-3, "interpolation: the images 54 dB or more down (%.2g %.2g %.2g)", i1,
          i2, i3);
}

void test_rxdsp(void) {
    test_interp();
    test_filters();
    test_demod();
    test_agc();
    test_iq();
    test_iqcal();
    test_anr();
    test_nb();
    test_app_rx();
    test_app_iqcal();
}
