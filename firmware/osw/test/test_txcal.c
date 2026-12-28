// The self-calibration (txcal.c) on the simulated board, and its pieces: the measurement of the receiver's bins (tapm),
// the predistortion's tables (txd_pd), and every routine against a model with known errors: a stage with AM-AM, AM-PM
// and feedthrough, the Si5351 115 PIO cycles late (cal polar finds the latency and corrects the stage), the crystal
// 1.5 ppm fast (cal freq), the detector's I/Q error (cal iqtap), the S-meter through the tap (cal smtap), the meters
// against a wattmeter and a multimeter (cal hold, pwr, venv, vin, ipa), a band's sweep, and a stage that is soldered
// well or badly (cal stage). The routines that transmit on both boards, the powers of the 5 W board a fifth (pw).
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "boards.h"
#include "rx.h"
#include "sim.h"
#include "simrx.h"
#include "tapm.h"
#include "test.h"
#include "tx.h"
#include "txcal.h"
#include "txdsp.h"
#include "util.h"

#define PI_D 3.14159265358979323846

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

// A number of the last answer: the first "key": after `in` (an object's key, or NULL for the start).
static double field_in(const char *in, const char *key) {
    const char *p = g_con;
    if (in) {
        char o[48];
        snprintf(o, sizeof o, "\"%s\":", in);
        p = strstr(g_con, o);
        if (!p)
            return -999.0;
    }
    char k[48];
    snprintf(k, sizeof k, "\"%s\":", key);
    p = strstr(p, k);
    return p ? atof(p + strlen(k)) : -999.0;
}

static double field(const char *key) {
    return field_in(NULL, key);
}

static bool has(const char *s) {
    return strstr(g_con, s) != NULL;
}

// Run the simulation until the routine ends, at most max_ms; true if it ended done.
static bool cal_wait(int max_ms) {
    txcal_view v;
    for (int t = 0; t < max_ms; t += 10) {
        sim_run(10);
        txcal_get(&v);
        if (v.state != TXCAL_RUN)
            break;
    }
    txcal_get(&v);
    cmd("cal status", 0);
    return v.state == TXCAL_DONE;
}

static osw_board_id g_id = BOARD_25W;   // the board that boots

static float pw(float w25) {   // a power of the 25 W board as this board's
    return w25 * board_rated_w() / 25.0f;
}

static void cmd_w(const char *fmt, float w25, int ms) {   // a command with a power
    char b[64];
    snprintf(b, sizeof b, fmt, (double)pw(w25));
    cmd(b, ms);
}

static void boot(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_board(g_id);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    simrx_start(false);
    cmd(g_id == BOARD_5W ? "set board 5w" : "set board 25w", 0);
    cmd("set stages 15", 0);
    sim_set_antenna(1.0f);
    sim_set_drive_lost(false);
    sim_set_mic(0.0f, 0.0f);
}

// ---------------------------------------------------------------- tapm
static void test_tapm(void) {
    static tapm_t m;
    static cpx x[20000];
    const double fs = CODEC_FS_HZ, f1 = -12000.0, f2 = -11300.0, f3 = 5000.25;   // f3: 0.25 Hz off its bin
    const double a1 = 0.3, a2 = 0.01, ph1 = 0.7, ph2 = -2.0;
    double f[3] = {f1, f2, 5000.0};
    for (int i = 0; i < 20000; i++) {
        double t = i / fs;
        double p1 = 2 * PI_D * f1 * t + ph1, p2 = 2 * PI_D * f2 * t + ph2, p3 = 2 * PI_D * f3 * t;
        x[i].re = (float)(a1 * cos(p1) + a2 * cos(p2) + 0.1 * cos(p3));
        x[i].im = (float)(a1 * sin(p1) + a2 * sin(p2) + 0.1 * sin(p3));
    }
    tapm_start(&m, f, 3, fs);
    uint32_t g = tapm_arm(&m, 100, 1875);   // 20 ms
    tapm_win w;
    int k = 0;
    while (!tapm_get(&m, g, &w) && k + 94 <= 20000) {   // in blocks of 94, as the codec
        tapm_feed(&m, x + k, 94);
        k += 94;
    }
    CHECK(tapm_get(&m, g, &w) && w.t0 == 100, "tapm: the window done, from sample 100 (%u)", w.t0);
    double ph_at = 2 * PI_D * f1 * (100.0 / fs) + ph1;   // the bins' phase runs from tapm_start: the tone's phase
    float e1 = (float)(atan2(sin(tapm_phase(&w, 0) - ph1), cos(tapm_phase(&w, 0) - ph1)));
    CHECK(NEAR(tapm_dbfs(&w, 0), 20 * log10(a1), 0.01) && fabsf(e1) < 0.002f,
          "tapm: the tone of -12 kHz, %.3f dBFS (%.3f), its phase %.4f rad off", tapm_dbfs(&w, 0), 20 * log10(a1), e1);
    (void)ph_at;
    CHECK(NEAR(tapm_dbfs(&w, 1), 20 * log10(a2), 0.05), "tapm: the weak tone 700 Hz away: %.2f dBFS (%.2f)",
          tapm_dbfs(&w, 1), 20 * log10(a2));
    float p3a = tapm_phase(&w, 2);
    uint32_t t0a = w.t0;
    g = tapm_arm(&m, 1000, 1875);
    while (!tapm_get(&m, g, &w) && k + 94 <= 20000) {
        tapm_feed(&m, x + k, 94);
        k += 94;
    }
    double dt = (double)(w.t0 - t0a) / fs, want = 2 * PI_D * 0.25 * dt;
    float d3 = (float)atan2(sin(tapm_phase(&w, 2) - p3a - want), cos(tapm_phase(&w, 2) - p3a - want));
    CHECK(w.t0 > t0a + 1875 + 999 && fabsf(d3) < 0.01f,
          "tapm: the next window after a skip; a tone 0.25 Hz off its bin turns %.3f rad in %.3f s (%.4f off)", want,
          dt, d3);
    CHECK(NEAR(tapm_dbfs(&w, 0), 20 * log10(a1), 0.01), "tapm: the second window, %.3f dBFS", tapm_dbfs(&w, 0));
    tapm_stop(&m);
}

// ---------------------------------------------------------------- the predistortion's tables
static cpx stage(double v) {   // the model of the simulator (hal_host.c)
    double g = v * (1.0 + 0.1 * (1.0 - v)), th = 20.0 * PI_D / 180.0 * exp(-v / 0.2);
    return (cpx){(float)(g * cos(th)), (float)(g * sin(th) + 0.01)};
}

static void test_pd(void) {
    const int n = 16;
    const double vtop = 0.8;
    float mag[16], ph[16];
    cpx top = stage(vtop);
    double at = atan2(top.im, top.re), am = sqrt(top.re * top.re + top.im * top.im);
    for (int k = 0; k < n; k++) {
        cpx c = stage(vtop * k / (n - 1));
        mag[k] = (float)(sqrt(c.re * c.re + c.im * c.im) / am * vtop);
        ph[k] = (float)(atan2(c.im, c.re) - at);
    }
    txd_pd pd;
    CHECK(txd_pd_build(&pd, mag, ph, n, (float)vtop), "txd_pd_build takes the characteristic");
    double worst_a = 0, worst_p = 0;
    for (int i = 1; i <= 40; i++) {   // the output asked for, 2 to 80 % of 25 W's amplitude
        double a = 0.02 * i, v = txd_pd_v(&pd, (float)a);
        cpx c = stage(v);
        double got = sqrt(c.re * c.re + c.im * c.im) / am * vtop;
        double e = fabs(got - a) / a, p = fabs(txd_pd_th(&pd, (float)v) - (atan2(c.im, c.re) - at));
        if (a > 0.05)
            worst_a = e > worst_a ? e : worst_a;
        if (a > 0.1)   // below, the feedthrough turns the phase faster than 16 points follow
            worst_p = p > worst_p ? p : worst_p;
    }
    CHECK(worst_a < 0.01 && worst_p < 0.01, "txd_pd: |c(V(a))| = a within %.4f, the phase within %.4f rad", worst_a,
          worst_p);
    double v1 = txd_pd_v(&pd, 1.0f);
    CHECK(NEAR(v1, 1.0, 0.002), "txd_pd: above the table the stage counts as ideal: V(1) = %.4f", v1);
    float bad[16];
    memcpy(bad, ph, sizeof bad);
    bad[3] = 4.0f;
    CHECK(!txd_pd_build(&pd, mag, bad, n, (float)vtop) && !pd.on, "txd_pd_build refuses a phase of 4 rad");
}

// ---------------------------------------------------------------- cal polar
static void test_cal_polar(void) {
    boot();
    cmd("mode usb", 0);
    cmd("freq 14.2M", 100);
    cmd("cal polar", 0);
    CHECK(has("\"ok\":true") || has("running"), "cal polar starts: %s", g_con);
    CHECK(!cal_wait(3000) && has("tx arm"), "cal polar without tx arm: refused, with the hint: %s", g_con);
    cmd("tx arm on", 0);
    cmd("sim pa amam=0.1 ampm=20 v0=0.2 ft=-40 ftdeg=90", 0);
    cmd("sim tx si=397", 0);   // the Si5351 takes the frames 115 PIO cycles (25 us) later than the default
    cmd("cal polar", 0);
    bool done = cal_wait(20000);
    double before = field_in("before", "imd3_dbc"), after = field_in("after", "imd3_dbc");
    double si = field("si_lat"), ampm = field("ampm_deg"), ft = field("feedthrough_db");
    printf("%s board, cal polar: IMD3 %.1f -> %.1f dBc, si_lat %.0f, AM-PM %.1f deg, feedthrough %.1f dB\n%s\n",
           g_brd->name, before, after, si, ampm, ft, g_con);
    CHECK(done, "cal polar ends done: %s", g_con);
    // the calibration looks for the least distortion: in this simulation (the stage with its AM-PM) the walls of D over
    // the latency centre about 10 cycles before the true 397, and its bottom stays within half a dB from 354 to 426
    CHECK(NEAR(si, 397.0, 15.0), "cal polar finds the Si5351's latency: %.0f PIO cycles (397)", si);
    // the chain itself reaches about -43 dBc with an ideal stage (sim/polar, S3); this stage's AM-PM sits where the
    // envelope passes its nulls, faster than the Si5351's updates follow: about -39 dBc
    CHECK(after < before - 8.0 && after < -37.0, "cal polar: IMD3 %.1f dBc before, %.1f after", before, after);
    // the stage's own phase at the first step, V = 1/15: 20 deg (e^(-1/3) - e^(-5)) = 14.2 deg
    CHECK(NEAR(ft, -40.0, 1.5) && NEAR(ampm, 14.2, 1.5),
          "cal polar: the stage's feedthrough %.1f dB (-40), its own phase over the supply %.1f deg (14.2)", ft, ampm);
    int b = OSW_BANK_20;
    CHECK(g_app.cal.pd_valid[b] && g_app.cal.si_lat[b] == (int16_t)si && g_app.cal.pd_vtop[b] > 0.5f,
          "cal polar: the 20 m bank keeps the table (vtop %.3f) and the latency %d", g_app.cal.pd_vtop[b],
          g_app.cal.si_lat[b]);
    // the phase of the table against the model: c(V) = V (1 + 0.1 (1 - V)) e^(j 20 deg e^(-V / 0.2)) + 0.01 j
    double vtop = g_app.cal.pd_vtop[b], worst = 0;
    cpx top = stage(vtop);
    for (int k = 1; k < CAL_PD_N; k++) {
        cpx c = stage(vtop * k / (CAL_PD_N - 1));
        double want = atan2(c.im, c.re) - atan2(top.im, top.re), e = fabs(g_app.cal.pd_ph[b][k] - want);
        worst = e > worst ? e : worst;
    }
    CHECK(worst < 1.5 * PI_D / 180.0, "cal polar: the table's phase within %.2f deg of the model's", worst * 180 / PI_D);
    // a two-tone now: the band's predistortion and latency in use
    cmd("tx twotone", 0);
    sim_run(300);
    cmd("tx status", 0);
    CHECK(has("\"running\":true"), "a two-tone with the calibration: %s", g_con);
    cmd("tx stop", 300);
    cmd("cal save", 0);
    CHECK(!has("error"), "cal save keeps it: %s", g_con);
    simrx_stop();
}

// ---------------------------------------------------------------- cal freq
static void test_cal_freq(void) {
    boot();
    cmd("mode usb", 0);
    cmd("freq 14.1M", 100);   // the LO 12 kHz above
    cmd("sim xtal 1500", 0);  // the Si5351's crystal 1.5 ppm fast: the LO 21 Hz high
    cmd("sim carrier 14.1M dbm=-70", 200);
    cmd("cal freq 14.1M apply", 0);
    bool done = cal_wait(10000);
    double ppb = field("xtal_ppb"), err = field("error_hz");
    printf("cal freq: %.0f ppb, the carrier %.3f Hz off, phase %.1f deg rms\n", ppb, err, field("phase_rms_deg"));
    CHECK(done && NEAR(ppb, 1500.0, 20.0) && g_app.cal.xtal_ppb == (int32_t)lround(ppb),
          "cal freq finds the crystal's 1500 ppb: %s", g_con);
    CHECK(NEAR(err, -0.0015 * 14.112e6 / 1000.0, 1.0), "cal freq: the carrier appeared %.2f Hz off (%.2f)", err,
          -0.0015 * 14.112e6 / 1000.0);
    cmd("cal freq 14.1M", 0);   // measured again: the LO is right now
    done = cal_wait(10000);
    CHECK(done && NEAR(field("error_hz"), 0.0, 0.3) && NEAR(field("xtal_ppb"), 1500.0, 20.0),
          "cal freq again: %.3f Hz off: %s", field("error_hz"), g_con);
    cmd("cal freq 14.0995M", 0);   // 500 Hz away: no carrier there (the search is 564 Hz wide)
    CHECK(!cal_wait(10000) || NEAR(field("error_hz"), 500.0, 2.0), "cal freq on a wrong frequency: %s", g_con);
    cmd("sim carrier off", 0);
    cmd("cal freq 14.1M", 0);
    CHECK(!cal_wait(10000) && has("no carrier"), "cal freq without a carrier: %s", g_con);
    simrx_stop();
}

// ---------------------------------------------------------------- the tap: S-meter and I/Q
static void test_cal_tap(void) {
    boot();
    cmd("mode usb", 0);
    cmd("freq 14.2M", 100);
    cmd("tx arm on", 0);
    cmd("cal smtap", 0);
    bool done = cal_wait(5000);
    printf("%s board, cal smtap: %.2f W, %.1f dBm at the receiver, %.1f dBFS, smeter_db %.2f\n", g_brd->name,
           field("fwd_w"), field("rx_dbm"), field("level_dbfs"), field("smeter_db"));
    CHECK(done && NEAR(field("smeter_db"), 0.0, 0.7) && NEAR(field("fwd_w"), pw(2), pw(0.3f)),
          "cal smtap: the simulator's receiver is as designed: %s", g_con);
    cmd("sim iq gain=1.05 phase=3", 0);
    cmd("cal iqtap", 0);
    done = cal_wait(8000);
    int b = OSW_BANK_20;
    CHECK(done && NEAR(g_app.cal.rx_iq_gain[b], 1.05, 0.005) && NEAR(g_app.cal.rx_iq_phase[b], 3.0, 0.15),
          "cal iqtap: the detector's error on the own carrier, gain %.4f, phase %.3f: %s", g_app.cal.rx_iq_gain[b],
          g_app.cal.rx_iq_phase[b], g_con);
    CHECK(field("image_new_db") < -50.0, "cal iqtap: the image %.1f dB with the new correction",
          field("image_new_db"));
    simrx_stop();
}

// ---------------------------------------------------------------- the meters, and a band's sweep
static void test_cal_meters(void) {
    boot();
    cmd("mode usb", 0);
    cmd("freq 14.2M", 100);
    cmd("cal vin 14.0", 0);   // the simulated supply has 13.8 V
    CHECK(cal_wait(2000) && NEAR(g_app.cal.ads_gain[ADS_CH_VIN], 14.0 / 13.8, 0.003),
          "cal vin 14.0 at 13.8 V: gain %.4f: %s", g_app.cal.ads_gain[ADS_CH_VIN], g_con);
    cmd("cal ipa", 0);   // the simulated sensor reads 50 mA in receive
    CHECK(cal_wait(2000) && NEAR(g_app.cal.ads_offset[ADS_CH_IPA], -0.05 / g_brd->ipa_a_per_v, 0.002),
          "cal ipa: offset %.4f V: %s", g_app.cal.ads_offset[ADS_CH_IPA], g_con);
    cmd_w("cal pwr %g", 9, 0);
    CHECK(!cal_wait(2000) && has("cal hold"), "cal pwr without a carrier: %s", g_con);
    cmd("tx arm on", 0);
    cmd_w("cal hold w=%g", 10, 400);
    txcal_view v;
    txcal_get(&v);
    tx_meter m;
    tx_meter_get(&m);
    CHECK(v.state == TXCAL_RUN && v.hold && NEAR(m.fwd_w, pw(10), pw(1)), "cal hold: a carrier of %.2f W", m.fwd_w);
    float p0 = m.fwd_w;
    cmd_w("cal pwr %g", 9, 500);
    cmd("cal status", 0);
    float want = pw(9) / p0;
    CHECK(NEAR(g_app.cal.fwd_gain[OSW_BANK_20], want, 0.02) && has("\"measured\":\"done\""),
          "cal pwr %.1f at %.2f W: fwd_gain %.4f (%.4f): %s", pw(9), p0, g_app.cal.fwd_gain[OSW_BANK_20], want, g_con);
    cmd("cal venv", 500);
    cmd("cal status", 0);
    txcal_get(&v);
    CHECK(v.hold && NEAR(g_app.cal.venv_gain, 1.0, 0.03), "cal venv against the command: gain %.4f: %s",
          g_app.cal.venv_gain, g_con);
    cmd("cal stop", 300);
    txcal_get(&v);
    CHECK(v.state == TXCAL_DONE && !v.hold && g_app.txg.state == TXS_RX, "cal stop ends the hold (%d)", v.state);
    // the sweep: 3 points across 20 m at a fifth of the power
    uint32_t dial = g_app.radio.vfo[g_app.radio.cur];
    cmd_w("cal sweep n=3 w=%g", 5, 0);
    bool done = cal_wait(15000);
    printf("%s board, cal sweep: %s\n", g_brd->name, g_con);
    CHECK(done && has("as designed") && g_app.radio.vfo[g_app.radio.cur] == dial,
          "cal sweep: 3 points, as designed, the dial back: %s", g_con);
    simrx_stop();
}

// The first power on a stage: one that works, and the joints that do not. V_ENV stays below 2 V throughout.
static void test_cal_stage(void) {
    static const struct { const char *sim, *want; bool ok; } k[] = {
        {"sim stage ok", "works as designed", true}, {"sim stage short", "a short", false},
        {"sim stage open", "does not switch", false}, {"sim stage network", "but no power", false}};
    static const char *const f[] = {"freq 3.6M", "freq 7.1M", "freq 14.2M", "freq 28.4M", "freq 29.6M"};
    boot();
    cmd("mode usb", 0);
    cmd("freq 14.2M", 50);
    cmd("cal stage", 0);
    CHECK(!cal_wait(1000) && has("tx arm"), "cal stage without tx arm: %s", g_con);
    cmd("tx arm on", 0);
    for (int i = 0; i < 5; i++) {
        cmd(f[i], 100);
        for (int s = 0; s < 4; s++) {
            if (i != 2 && s)
                continue;   // the faults on 20 m
            cmd(k[s].sim, 0);
            cmd("cal stage", 0);
            float vmax = 0.0f;
            txcal_view v;
            for (int t = 0; t < 300; t++) {
                txcal_get(&v);
                if (v.state != TXCAL_RUN)
                    break;
                sim_run(10);
                vmax = osw_maxf(vmax, g_app.txg.meas.venv);
            }
            cmd("cal status", 0);
            CHECK(v.state == (k[s].ok ? TXCAL_DONE : TXCAL_FAIL) && has(k[s].want) && g_app.txg.state == TXS_RX,
                  "%s board, %s, %s: %s", g_brd->name, f[i], k[s].sim, g_con);
            CHECK(vmax < (s == 1 ? 0.4f : 1.99f) && g_app.txg.fault == TXR_OK, "V_ENV at most %.2f V, nothing latched",
                  vmax);
            if (i == 2 || !s)
                printf("%s board, %s, %s: %s\n", g_brd->name, f[i], k[s].sim, g_con);
        }
    }
    cmd("sim stage ok", 0);
    cmd("freq 14.2M", 100);
    sim_set_antenna(4.0f);
    cmd("cal stage", 0);
    CHECK(!cal_wait(3000) && has("dummy load"), "into SWR 4: %s", g_con);
    sim_set_antenna(1.0f);
    simrx_stop();
}

void test_txcal(void) {
    test_tapm();
    test_pd();
    for (int id = BOARD_COUNT - 1; id > BOARD_NONE; id--) {   // the 25 W board last: it stays
        int f0 = t_fails;
        g_id = (osw_board_id)id;
        test_cal_polar();
        test_cal_tap();
        test_cal_meters();
        test_cal_stage();
        CHECK(t_fails == f0, "these failed on the %s board", g_brd->name);
    }
    test_cal_freq();
}
