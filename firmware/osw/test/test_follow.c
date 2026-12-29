// The calibration that follows the antenna (pdtrack.h, txfollow.h). First the method alone: a characteristic known
// exactly, speech made of tones, a tap that hears it late, off frequency and with noise. Then the whole radio on both
// boards, with the class E stages as computed (sim pa real) and an antenna of SWR 2 at the angle where the calibration
// into 50 ohm fits worst: the intermodulation before and after a second of speech, what must teach it nothing, an
// antenna that changes while somebody speaks, a new calibration, and that the power stays the same. On demand
// (osw_tests followswr): both boards, all bands, eight angles of SWR 1.5 and 2, for the table in the README.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "boards.h"
#include "pdtrack.h"
#include "rx.h"
#include "sim.h"
#include "simrx.h"
#include "tapm.h"
#include "test.h"
#include "tx.h"
#include "txcal.h"
#include "txfollow.h"

#define PI_D 3.14159265358979323846
#define FS_TAP CODEC_FS_HZ

// ---------------------------------------------------------------- the method
typedef struct {   // a stage and the way to the receiver
    double amam, ampm_deg, ft;   // c(v) = v (1 + amam (1 - v)) e^(j ampm e^(-v / 0.25)) + j ft
    double late, env_late;       // the tap's delay, and the supply's against the phase [samples of the transmission]
    double f_hz, gain, noise;
} model;

static uint32_t g_rng;

static double rnd(void) {   // uniform, -1..1
    g_rng = g_rng * 1664525u + 1013904223u;
    return (double)(g_rng >> 8) / 8388608.0 - 1.0;
}

static void c_of(const model *m, double v, double *re, double *im) {
    double g = v * (1.0 + m->amam * (1.0 - v)), th = m->ampm_deg * PI_D / 180.0 * exp(-v / 0.25);
    *re = g * cos(th);
    *im = g * sin(th) + m->ft;
}

static double g_t0;   // where the next stretch lies in the speech [samples of the transmission]

// The speech at a time: three tones that beat, its envelope (the supply) up to `top` and its phase.
static void speech(double t, double top, double *v, double *ph) {
    static const double hz[3] = {430.0, 1270.0, 2380.0}, a[3] = {0.45, 0.35, 0.2};
    double re = 0.0, im = 0.0;
    for (int i = 0; i < 3; i++) {
        double p = 2.0 * PI_D * hz[i] * t / 78125.0 + (double)i;
        re += a[i] * cos(p);
        im += a[i] * sin(p);
    }
    *v = top * sqrt(re * re + im * im);
    *ph = atan2(im, re);
}

static void stretch(const model *m, double top, pdt_rec *r) {   // the next one, 15 ms after the last
    g_t0 += 1171.0;
    for (int j = 0; j < PDT_REF; j++) {
        double v, ph;
        speech(g_t0 + j, top, &v, &ph);
        r->ref[j].v = (uint16_t)lround(v * TXD_REF_V);
        r->ref[j].th = (uint16_t)(int32_t)lround(ph / (2.0 * PI_D) * 65536.0);
    }
    r->at = PDT_FIRST + 0.3f;
    r->peak = 0.3f;
    double turn0 = rnd() * PI_D;   // the receive LO's phase is another one in every stretch
    for (int i = 0; i < PDT_TAP; i++) {
        double p = g_t0 + (double)r->at + PDT_STEP * i - m->late, v, ph, x, re, im;
        speech(p - m->env_late, top, &v, &x);
        speech(p, top, &x, &ph);
        c_of(m, v, &re, &im);
        double a = turn0 + ph + 2.0 * PI_D * m->f_hz * i * PDT_TAP_EVERY / FS_TAP, c = cos(a), s = sin(a);
        r->tap[i].re = (int16_t)lround(32767.0 * (m->gain * (re * c - im * s) + m->noise * rnd()));
        r->tap[i].im = (int16_t)lround(32767.0 * (m->gain * (re * s + im * c) + m->noise * rnd()));
    }
}

static pdt_result give(pdt_t *t, const model *m, pdt_rec *r) {
    pdt_begin(t, m->f_hz, FS_TAP);
    for (int i = 0; i < 100; i++) {
        pdt_result x = pdt_step(t, r);
        if (x != PDT_BUSY)
            return x;
    }
    return PDT_BUSY;
}

// How far the characteristic known lies off the true one, turned and scaled alike at the top, from v = lo on: the
// magnitude [of the output there] and the phase [degrees].
static void off(const pdt_t *t, const model *m, double lo, double *dm, double *dp) {
    float mag[PDT_N], ph[PDT_N];
    *dm = *dp = 1e9;
    if (!pdt_get(t, mag, ph))
        return;
    double tr, ti;
    c_of(m, (double)t->vtop, &tr, &ti);
    *dm = *dp = 0.0;
    for (int k = 0; k < PDT_N; k++) {
        double v = (double)t->vtop * k / (PDT_N - 1), re, im;
        if (v < lo)
            continue;
        c_of(m, v, &re, &im);
        double a = sqrt(re * re + im * im) / sqrt(tr * tr + ti * ti) * (double)t->vtop;
        double p = atan2(im, re) - atan2(ti, tr), e = fabs((double)ph[k] - p) * 180.0 / PI_D;
        *dm = fmax(*dm, fabs((double)mag[k] - a) / a);
        *dp = fmax(*dp, e);
    }
}

static void test_method(void) {
    static pdt_t t;
    static pdt_rec r;
    memset(&t, 0, sizeof t);
    g_rng = 1;
    g_t0 = 0.0;
    model m = {.amam = 0.1, .ampm_deg = 25.0, .ft = 0.01, .late = 16.4, .f_hz = -11718.75, .gain = 0.3,
               .noise = 0.0005};
    double dm, dp;
    pdt_start(&t, NULL, NULL, 1.0f);   // from the ideal stage
    off(&t, &m, 0.15, &dm, &dp);
    CHECK(dp > 10.0, "it starts from the ideal stage, %.1f degrees off", dp);
    int used = 0;
    for (int i = 0; i < 40; i++) {
        stretch(&m, 0.98, &r);
        used += give(&t, &m, &r) == PDT_USED;
    }
    off(&t, &m, 0.15, &dm, &dp);
    CHECK(used >= 38 && dm < 0.01 && dp < 1.0, "40 stretches of speech, %d used: the characteristic within %.2f %% and "
          "%.2f degrees", used, 100.0 * dm, dp);
    CHECK(t.locked && fabs((double)t.late - m.late) < 0.1, "the tap's delay: %.2f samples (%.2f)", (double)t.late,
          m.late);
    float late;
    CHECK(pdt_skew(&t, &late) && fabsf(late) < 0.1f, "the supply in time: %.2f samples", (double)late);

    // a supply that comes 0.4 samples (5 us) late is noticed, one that comes early too
    for (int s = -1; s <= 1; s += 2) {
        m.env_late = 0.4 * s;
        for (int i = 0; i < 12; i++) {
            stretch(&m, 0.98, &r);
            give(&t, &m, &r);
        }
        CHECK(pdt_skew(&t, &late) && late * (float)s > 0.2f && late * (float)s < 0.6f,
              "the supply %.1f samples late: %.2f", m.env_late, (double)late);
        CHECK(!pdt_skew(&t, &late), "each result begins anew");
    }
    m.env_late = 0.0;

    // what tells nothing is dropped and changes nothing
    pdt_t before = t;
    stretch(&m, 0.1, &r);
    CHECK(give(&t, &m, &r) == PDT_DROPPED, "a quiet stretch is dropped");
    stretch(&m, 0.98, &r);
    for (int j = 0; j < PDT_REF; j++)
        r.ref[j].v = (uint16_t)(0.7f * TXD_REF_V);
    CHECK(give(&t, &m, &r) == PDT_DROPPED, "a steady tone is dropped");
    stretch(&m, 0.98, &r);
    r.peak = 0.95f;
    CHECK(give(&t, &m, &r) == PDT_DROPPED, "a receiver at its limit is dropped");
    stretch(&m, 0.98, &r);
    for (int i = 0; i < PDT_TAP; i++) {
        r.tap[i].re = (int16_t)(9000.0 * rnd());
        r.tap[i].im = (int16_t)(9000.0 * rnd());
    }
    CHECK(give(&t, &m, &r) == PDT_DROPPED, "noise instead of the own signal is dropped");
    CHECK(!memcmp(before.c, t.c, sizeof t.c), "and nothing of it is learnt");

    // another antenna, at once: what was learnt before does not hold it back
    m.ampm_deg = -20.0;
    m.amam = -0.05;
    for (int i = 0; i < 12; i++) {
        stretch(&m, 0.98, &r);
        give(&t, &m, &r);
    }
    off(&t, &m, 0.15, &dm, &dp);
    CHECK(dm < 0.02 && dp < 2.0, "12 stretches after a change: within %.2f %% and %.2f degrees", 100.0 * dm, dp);

    // less than half the supply reached: what lies above follows its neighbours, and stays a stage
    pdt_start(&t, NULL, NULL, 1.0f);
    for (int i = 0; i < 40; i++) {
        stretch(&m, 0.45, &r);
        give(&t, &m, &r);
    }
    float mag[PDT_N], ph[PDT_N];
    CHECK(pdt_get(&t, mag, ph) && fabsf(ph[PDT_N - 4]) < 0.1f, "a low voice: the top stays as it was (%.3f rad)",
          (double)ph[PDT_N - 4]);

    // the same characteristic on other points
    pdt_start(&t, NULL, NULL, 1.0f);
    for (int i = 0; i < 40; i++) {
        stretch(&m, 0.98, &r);
        give(&t, &m, &r);
    }
    CHECK(pdt_get(&t, mag, ph), "the characteristic up to 1");
    pdt_regrid(&t, 0.6f, NULL, NULL, 0.0f);
    off(&t, &m, 0.15, &dm, &dp);
    CHECK(t.vtop == 0.6f && dm < 0.03 && dp < 2.0, "on points up to 0.6: within %.2f %% and %.2f degrees", 100.0 * dm,
          dp);
    pdt_regrid(&t, 1.0f, mag, ph, 1.0f);   // and up again, above 0.6 as the one given
    off(&t, &m, 0.15, &dm, &dp);
    CHECK(t.vtop == 1.0f && dm < 0.03 && dp < 2.0, "again up to 1: within %.2f %% and %.2f degrees", 100.0 * dm, dp);
    double re, im, tr, ti, m1;
    for (int k = 0; k < PDT_N; k++)
        ph[k] += 0.1f, mag[k] *= 1.2f;   // turned and larger throughout, it joins just as well
    pdt_regrid(&t, 0.6f, NULL, NULL, 0.0f);
    pdt_regrid(&t, 1.0f, mag, ph, 1.0f);
    off(&t, &m, 0.15, &dm, &dp);
    CHECK(dm < 0.03 && dp < 2.0, "... whatever its scale and phase: %.2f %%, %.2f degrees", 100.0 * dm, dp);
    pdt_regrid(&t, 0.6f, NULL, NULL, 0.0f);
    pdt_regrid(&t, 1.0f, NULL, NULL, 0.0f);   // without one as the ideal stage
    CHECK(pdt_get(&t, mag, ph) && fabsf(ph[13]) < 0.01f && fabsf(mag[12] - 0.8f) < 0.01f, "or as the ideal stage");
    c_of(&m, 0.4, &re, &im);
    c_of(&m, 0.6, &tr, &ti);
    m1 = sqrt((re * re + im * im) / (tr * tr + ti * ti)) * 0.6;
    CHECK(fabs((double)mag[6] - m1) < 0.01, "... and below as it was: %.3f (%.3f)", (double)mag[6], m1);

    // a tap later or earlier than the range: the delay stays in it, and with it what is read of the record
    for (int i = 0; i < 2; i++) {
        pdt_start(&t, NULL, NULL, 1.0f);
        t.locked = false;
        m.late = i ? (double)PDT_LATE_MIN - 3.0 : (double)PDT_LATE_MAX + 3.0;
        float lo = 0.0f, hi = 0.0f;
        for (int k = 0; k < 12; k++) {
            stretch(&m, 0.98, &r);
            used = give(&t, &m, &r) == PDT_USED;
            lo = k ? fminf(lo, t.late) : t.late;
            hi = k ? fmaxf(hi, t.late) : t.late;
        }
        CHECK(used && lo >= PDT_LATE_MIN && hi <= PDT_LATE_MAX, "a tap %.0f samples late: taken as %.1f to %.1f",
              m.late, (double)lo, (double)hi);
    }
    t.locked = false;

    // no stage: an output that falls while the supply rises
    pdt_start(&t, NULL, NULL, 1.0f);
    t.c[10].re = 0.2f;
    CHECK(!pdt_get(&t, mag, ph), "an output that falls with the supply is refused");
}

// ---------------------------------------------------------------- the radio
static char g_con[32768];
static size_t g_con_n;

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
}

static void cmd(const char *line, int ms) {
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, line);
    sim_run((uint32_t)ms);
}

static double field(const char *key) {
    char k[48];
    snprintf(k, sizeof k, "\"%s\":", key);
    const char *p = strstr(g_con, k);
    return p ? atof(p + strlen(k)) : -999.0;
}

static bool cal_wait(int max_ms) {
    txcal_view v;
    for (int t = 0; t < max_ms; t += 10) {
        sim_run(10);
        txcal_get(&v);
        if (v.state != TXCAL_RUN)
            break;
    }
    return v.state == TXCAL_DONE;
}

static void boot(osw_board_id id, const char *freq, const char *mode, const osw_cal *cal) {
    char l[48];
    sim_erase_flash();
    sim_reset(true);
    sim_set_board(id);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    simrx_start(false);
    cmd(id == BOARD_5W ? "set board 5w" : "set board 25w", 0);
    cmd("set stages 15", 0);
    snprintf(l, sizeof l, "mode %s", mode);
    cmd(l, 0);
    snprintf(l, sizeof l, "freq %s", freq);
    cmd(l, 100);
    cmd("tx arm on", 0);
    sim_set_antenna(1.0f);
    sim_set_drive_lost(false);
    sim_set_mic(0.0f, 0.0f);
    sim_set_pa_real(true);
    if (cal)
        g_app.cal = *cal;
}

static void run_alive(int ms) {   // with the console's line that a test transmission waits for
    for (int t = 0; t < ms; t += 500) {
        cons_exec(&g_app.con, "tx status");
        g_con_n = 0;
        sim_run((uint32_t)(ms - t < 500 ? ms - t : 500));
    }
}

static void speak(float amp, int ms) {
    sim_set_mic(SIM_MIC_VOICE, amp);
    sim_set_ptt(true);
    run_alive(ms);
    sim_set_ptt(false);
    sim_run(150);
    sim_set_mic(0.0f, 0.0f);
}

static double g_peak_v;   // the highest supply of the last two-tone, of V_ENV for the rated power

// The third-order intermodulation of the console's two-tone at the tap, the worse side [dB against one of the tones].
// It begins with the table known; the two-tone teaches the radio too, so it lasts no longer than a window.
static double imd3(void) {
    static const double hz[] = {700, 1900, -500, 3100};
    double f[4], p[4], fc = g_app.synth.tx.f_hz - 0.25 * g_app.synth.rx.f_hz;
    bool usb = g_app.radio.mode != MODE_LSB;
    for (int i = 0; i < 4; i++)
        f[i] = fc + (usb ? 1.0 : -1.0) * hz[i];
    uint8_t follow = g_app.set.follow;
    cmd("tx twotone", 60);
    tapm_start(&g_tapm, f, 4, CODEC_FS_HZ);
    uint32_t g = tapm_arm(&g_tapm, 100, 3750);   // 40 ms
    tapm_win w;
    int t = 0;
    while (!tapm_get(&g_tapm, g, &w) && t++ < 200)
        sim_run(1);
    tapm_stop(&g_tapm);
    tx_cal_view v;
    tx_cal_get(&v);
    g_peak_v = (double)v.vtop;
    cmd("tx stop", 200);
    g_app.set.follow = follow;
    for (int i = 0; i < 4; i++)
        p[i] = (double)w.re[i] * w.re[i] + (double)w.im[i] * w.im[i];
    return 10.0 * log10(fmax(p[2], p[3]) / (0.5 * (p[0] + p[1])));
}

static void test_board_on(osw_board_id id, const char *freq, const char *mode, float deg) {
    const char *b = id == BOARD_5W ? "5 W" : "25 W";
    boot(id, freq, mode, NULL);
    cmd("cal polar", 0);
    CHECK(cal_wait(20000), "%s, %s: cal polar into 50 ohm", b, freq);
    osw_cal cal = g_app.cal;
    double dummy = imd3();
    CHECK(dummy < -44.0, "%s, %s, 50 ohm: IMD3 %.1f dB", b, freq, dummy);

    // the antenna, and nothing learnt yet: without following, the calibration of the dummy load is wrong
    boot(id, freq, mode, &cal);
    sim_set_antenna_deg(2.0f, deg);
    cmd("set follow 0", 0);
    speak(0.3f, 1000);
    double without = imd3(), v0 = g_peak_v;
    cmd("cal follow", 0);
    CHECK(without > -38.5 && strstr(g_con, "\"learnt\":false") && strstr(g_con, "\"follow\":false"),
          "%s, %s, SWR 2 at %.0f degrees without following: IMD3 %.1f dB, %s", b, freq, (double)deg, without, g_con);

    // a second of speech
    cmd("set follow 1", 0);
    speak(0.3f, 1000);
    cmd("cal follow", 0);
    double used = field("used"), left = field("left_db"), late = field("late_us"), turned = field("turned_deg");
    CHECK(strstr(g_con, "\"learnt\":true") && used >= 20 && left < -30.0 && late > 150.0 && late < 260.0 &&
              fabs(turned) > 2.0,
          "%s, %s: learnt from speech: %s", b, freq, g_con);
    tx_meter m;
    tx_meter_get(&m);
    double with = imd3();
    CHECK(with < -43.0 && with < without - 7.0, "%s, %s: a second of speech: IMD3 %.1f dB, before it %.1f dB", b, freq,
          with, without);
    CHECK(fabs(g_peak_v - v0) < 0.002 * v0, "%s, %s: the supply at full scale is what the protection allows, %.4f and "
          "%.4f before", b, freq, g_peak_v, v0);

    // what must teach it nothing: silence, a whisper, a carrier, one tone, AM and FM
    cmd("cal follow", 0);
    used = field("used");
    speak(0.0f, 300);
    speak(0.003f, 300);
    cmd("tx tone 1000", 400);
    cmd("tx stop", 200);
    cmd("tx carrier", 400);
    cmd("tx stop", 200);
    cmd("mode am", 20);
    speak(0.3f, 400);
    cmd("mode fm", 20);
    speak(0.3f, 400);
    char l[48];
    snprintf(l, sizeof l, "mode %s", mode);
    cmd(l, 20);
    cmd("cal follow", 0);
    CHECK(field("used") == used, "%s, %s: silence, tones, AM and FM teach it nothing: %.0f stretches, %.0f before", b,
          freq, field("used"), used);
    double after = imd3();
    CHECK(after < -43.0, "%s, %s: ... and spoil nothing: IMD3 %.1f dB", b, freq, after);

    // the antenna changes while somebody speaks
    sim_set_mic(SIM_MIC_VOICE, 0.3f);
    sim_set_ptt(true);
    run_alive(500);
    sim_set_antenna_deg(1.5f, deg + 180.0f);
    run_alive(1000);
    CHECK(app_transmitting(), "%s, %s: still transmitting", b, freq);
    sim_set_ptt(false);
    sim_run(150);
    sim_set_mic(0.0f, 0.0f);
    double other = imd3();
    CHECK(other < -42.0, "%s, %s: another antenna, a second later: IMD3 %.1f dB", b, freq, other);

    // forgotten, by the operator or by a new calibration; the settings' switch
    cmd("cal follow forget", 0);
    CHECK(strstr(g_con, "\"learnt\":false"), "%s: cal follow forget: %s", b, g_con);
    speak(0.3f, 400);
    cmd("cal follow", 0);
    CHECK(strstr(g_con, "\"learnt\":true"), "%s: learnt again: %s", b, g_con);
    sim_set_mic(SIM_MIC_VOICE, 0.3f);
    sim_set_ptt(true);
    sim_run(300);
    follow_view w;
    for (int i = 0; i < 16; i++) {   // at every moment of the third stretch, the one that gives the chain its table
        follow_forget();
        for (int t = 0; t < 200; t++) {
            sim_run(1);
            follow_get(&w);
            if (w.used == 2)
                break;
        }
        CHECK(w.used == 2 && !w.learnt, "%s: two stretches again: %u", b, (unsigned)w.used);
        sim_run(2u * (uint32_t)i);
    }
    follow_forget();
    follow_get(&w);
    CHECK(!w.learnt && app_transmitting(), "%s: forgotten again and again while somebody speaks", b);
    run_alive(1000);
    sim_set_ptt(false);
    sim_run(150);
    sim_set_mic(0.0f, 0.0f);
    after = imd3();
    CHECK(after < -42.0, "%s: ... and learnt a second later: IMD3 %.1f dB", b, after);
    g_app.cal.pd_ph[g_app.radio.rx_bank][3] += 0.01f;   // as another calibration would
    sim_run(50);
    cmd("cal follow", 0);
    CHECK(strstr(g_con, "\"learnt\":false"), "%s: a new calibration counts at once: %s", b, g_con);
    cmd("cal follow off", 0);
    speak(0.3f, 300);
    cmd("cal follow", 0);
    CHECK(strstr(g_con, "\"learnt\":false") && strstr(g_con, "\"follow\":false") && !g_app.set.follow,
          "%s: cal follow off: %s", b, g_con);
}

static void test_no_cal(void) {   // a radio that has never been calibrated learns it by itself
    boot(BOARD_25W, "14.2M", "usb", NULL);
    sim_set_antenna_deg(1.5f, 90.0f);
    cmd("set follow 0", 0);
    double without = imd3();
    cmd("set follow 1", 0);
    speak(0.3f, 1200);
    double with = imd3();
    CHECK(with < -40.0 && with < without - 5.0, "no calibration: IMD3 %.1f dB, %.1f dB before the speech", with,
          without);

    // learnt at a tenth of the power, then the full one: the points reach on
    cmd("set pep20 2.5", 50);
    speak(0.3f, 800);
    cmd("set pep20 25", 50);
    speak(0.3f, 800);
    with = imd3();
    CHECK(with < -40.0 && app_post(NULL) == 0, "from 2.5 W to 25 W: IMD3 %.1f dB", with);
}

// On demand (osw_tests followswr): what the calibration into 50 ohm leaves of the intermodulation at an antenna, at
// the worst of eight angles, and what is left after two seconds of speech.
void test_followswr(void) {
    static const char *const dial[4][3] = {{"3.7M", "lsb", "80 m"}, {"7.1M", "lsb", "40 m"},
                                           {"14.175M", "usb", "20 m"}, {"28.5M", "usb", "10 m"}};
    printf("IMD3 [dBc], the worst of eight angles; |  calibrated into 50 ohm: |  two seconds of speech later:\n"
           "                        dummy load     |  SWR 1.5   SWR 2         |  SWR 1.5   SWR 2\n");
    for (int id = 0; id < 2; id++)
        for (int b = 0; b < 4; b++) {
            osw_board_id board = id ? BOARD_5W : BOARD_25W;
            boot(board, dial[b][0], dial[b][1], NULL);
            cmd("cal polar", 0);
            CHECK(cal_wait(20000), "cal polar, %s", dial[b][2]);
            osw_cal cal = g_app.cal;
            double dummy = imd3(), w[2][2] = {{-99.0, -99.0}, {-99.0, -99.0}};
            for (int s = 0; s < 2; s++)
                for (int deg = 0; deg < 360; deg += 45) {
                    boot(board, dial[b][0], dial[b][1], &cal);
                    sim_set_antenna_deg(s ? 2.0f : 1.5f, (float)deg);
                    cmd("set follow 0", 0);
                    w[0][s] = fmax(w[0][s], imd3());
                    cmd("set follow 1", 0);
                    speak(0.3f, 2000);
                    w[1][s] = fmax(w[1][s], imd3());
                }
            printf("%-5s %-5s               %6.1f        | %7.1f %8.1f         | %7.1f %8.1f\n", id ? "5 W" : "25 W",
                   dial[b][2], dummy, w[0][0], w[0][1], w[1][0], w[1][1]);
            fflush(stdout);
        }
}

void test_follow(void) {
    test_method();
    test_board_on(BOARD_25W, "3.7M", "lsb", 180.0f);
    test_board_on(BOARD_5W, "28.5M", "usb", 315.0f);
    test_no_cal();
}
