// The receive DSP of rxdsp.c: its filters, the demodulators (SSB, CW, AM, FM) with their levels and sidebands,
// the AGC, the I/Q correction; then the receiver of the application on the simulated band, through the console.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "interp.h"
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

    // the knob's functions, from a double push of the encoder
    cmd("keys map enc double knob_fn", 0);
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
    uint32_t f0 = g_app.radio.vfo[g_app.radio.cur];
    cmd("keys turn 2", 0);
    CHECK(g_app.knob == KNOB_FREQ && g_app.radio.vfo[g_app.radio.cur] == f0 + 2 * g_app.radio.step_hz,
          "knob: back on the frequency, 2 steps up (%lu)", (unsigned long)g_app.radio.vfo[g_app.radio.cur]);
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
    test_app_rx();
}
