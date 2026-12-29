// The forward power held at the power asked for (txg_match in txguard.h). First the measurement alone: the envelope of
// speech through the fast checks (txfast.h) into antennas that take more and less than 50 ohm. Then the whole radio on
// both boards, with the class E stages as computed (sim pa real) and an antenna of SWR 2: a carrier and loud speech at
// the angle that takes the most, the first word and the next transmission, an antenna that changes, the angle that
// takes the least, and what V_ENV must not follow, the self-calibration and the analyser. On demand (osw_tests
// holdswr): both boards, all bands, eight angles of SWR 1.5 and 2, for the table in the README.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ana.h"
#include "app.h"
#include "board.h"
#include "boards.h"
#include "coupler.h"
#include "paheat.h"
#include "sim.h"
#include "simrx.h"
#include "test.h"
#include "txcal.h"
#include "txfast.h"

// ---------------------------------------------------------------- the measurement
// Half a second of three tones that beat, up to full power into 50 ohm, into an antenna that takes k times the
// amplitude. rc: the detectors' filter, a sample. Returns the ratio over the loud milliseconds, and its worst one.
static float ratio(float k, float rc, float gain, float zero_v, float *worst) {
    const float vin = 13.8f, f_mhz = 14.2f, rated = paheat_venv_rated(OSW_BANK_20, f_mhz);
    txf_table t;
    txf_state s;
    txf_build(&t, CPL_TRIP_OFF, OSW_BANK_20, f_mhz, vin, gain, zero_v);
    txf_reset(&s, &t);
    float top = coupler_fwd_v(board_rated_w() / gain), det = zero_v, err = 0.0f, sum = 0.0f;
    int n = 0;
    *worst = 0.0f;
    for (int ms = 0; ms < 500; ms++) {
        for (int i = 0; i < 125; i++) {
            float x = 6.2831853f * 8e-6f * (float)(ms * 125 + i), re = 0.0f, im = 0.0f;
            static const float hz[3] = {430.0f, 1270.0f, 2380.0f}, a[3] = {0.45f, 0.35f, 0.2f};
            for (int j = 0; j < 3; j++) {
                re += a[j] * cosf(hz[j] * x + (float)j);
                im += a[j] * sinf(hz[j] * x + (float)j);
            }
            float q = hypotf(re, im) * rated / vin * (float)(ENV_PWM_TOP + 1u) + err;   // the PWM's steps, shaped
            int qi = (int)(q + 0.5f);
            err = q - (float)qi;
            float v = (float)qi / (float)(ENV_PWM_TOP + 1u) * vin / rated * k;
            det += (coupler_fwd_v(board_rated_w() * v * v / gain) + zero_v - det) * rc;
            txf_sample(&s, (uint16_t)(det * (ADC_CODES / ADC_VREF)), 0, (uint32_t)qi);
        }
        float fwd, exp;
        bool any = txf_means(&s.sum, &fwd, &exp);
        s.sum = (txf_sums){0, 0, 0};
        if (!any || exp - zero_v < 0.4f * top || ms < 2)
            continue;
        float r = sqrtf(coupler_power_w(fwd - zero_v) / coupler_power_w(exp - zero_v));
        sum += r;
        n++;
        *worst = fmaxf(*worst, fabsf(r / k - 1.0f));
    }
    CHECK(n > 100, "%s: %d loud milliseconds of 500", g_brd->name, n);
    return n ? sum / (float)n : 0.0f;
}

static void test_means(void) {
    static const float k[] = {0.78f, 1.0f, 1.2f, 1.39f};
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) {
        float w, r = ratio(k[i], 0.148f, 1.0f, 0.0f, &w);
        CHECK(NEAR(r, k[i], 0.004 * k[i]) && w < 0.015f, "%s: an antenna that takes %.2f: %.3f, a millisecond off by "
              "%.1f %%", g_brd->name, k[i], r, 100.0f * w);
    }
    // the calibration of the power reading and the detector's offset, and parts of the RC that are 20 % off
    float w, r = ratio(1.2f, 0.148f, 1.15f, 0.03f, &w);
    CHECK(NEAR(r, 1.2, 0.006) && w < 0.02f, "%s: with a gain of 1.15 and 30 mV of offset %.3f, %.1f %%", g_brd->name, r,
          100.0f * w);
    float slow = ratio(1.2f, 0.125f, 1.0f, 0.0f, &w), fast = ratio(1.2f, 0.18f, 1.0f, 0.0f, &w);
    CHECK(NEAR(slow, 1.2, 0.02) && NEAR(fast, 1.2, 0.02), "%s: with an RC 20 %% longer %.3f, shorter %.3f", g_brd->name,
          slow, fast);
}

// ---------------------------------------------------------------- the whole radio
static char g_con[16384];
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

static void boot(osw_board_id id, const char *freq) {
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
    cmd("set comp 10", 0);
    snprintf(l, sizeof l, "freq %s", freq);
    cmd(l, 100);
    cmd("tx arm on", 0);
    sim_set_antenna(1.0f);
    sim_set_drive_lost(false);
    sim_set_mic(0.0f, 0.0f);
    sim_set_pa_real(true);
}

static bool g_free;   // V_ENV as it would be without the hold

// Time goes on. Returns the largest forward power meanwhile, at any moment [of the power asked for]; high: the
// milliseconds in which it was more than 8 % above.
static double run_top(int ms, int *high) {
    double top = 0.0;
    if (high)
        *high = 0;
    for (int t = 0; t < ms; t++) {
        if (g_free)
            g_app.txg.hold = false;
        sim_tx_state s;
        sim_tx_clear();
        sim_run(1);
        sim_tx_get(&s);
        double w = s.top_w / board_rated_w();
        top = fmax(top, w);
        if (high && w > 1.08)
            ++*high;
    }
    return top;
}

static void key(bool on) {
    sim_set_ptt(on);
    if (!on)
        sim_run(150);
}

static double carrier(void) {   // in FM, once it is steady
    key(true);
    run_top(80, NULL);
    double w = run_top(40, NULL);
    key(false);
    return w;
}

static bool wait_cal(int max_ms, float *v_most) {   // the highest V_ENV meanwhile
    txcal_view v;
    *v_most = 0.0f;
    for (int t = 0; t < max_ms; t++) {
        sim_run(1);
        *v_most = fmaxf(*v_most, g_app.txg.out.env_peak_v);
        txcal_get(&v);
        if (v.state != TXCAL_RUN)
            break;
    }
    return v.state == TXCAL_DONE;
}

static void test_board_on(osw_board_id id, const char *freq, const char *mode, float most, float least) {
    boot(id, freq);
    const char *b = g_brd->name;
    const float rated = paheat_venv_rated(g_app.radio.rx_bank, (float)g_app.radio.vfo[0] * 1e-6f);
    txg *g = &g_app.txg;
    char l[64];
    int high;
    cmd("mode fm", 20);
    double w50 = carrier();
    CHECK(NEAR(w50, 1.0, 0.03) && g->over == 1.0f, "%s, %s, 50 ohm: %.2f of the power, V_ENV as it was", b, freq, w50);

    // the angle that takes the most: what it would be, and what it is
    sim_set_antenna_deg(2.0f, most);
    g_free = true;
    double without = carrier();
    g_free = false;
    double with = carrier();
    CHECK(without > 1.3, "%s, %s, SWR 2 at %.0f degrees without the hold: %.2f of the power", b, freq, (double)most,
          without);
    CHECK(with > 0.94 && with < 1.06, "%s, %s: held at %.2f", b, freq, with);
    CHECK(g->limit == TXL_NONE && g->last == TXR_OK, "%s, %s: that is no limit (%s, %s)", b, freq,
          txg_limit_text(g->limit), txg_reason_text(g->last));

    // speech into an antenna not known yet: the first word, then all of it; V_ENV rests, and nothing trips
    boot(id, freq);
    snprintf(l, sizeof l, "mode %s", mode);
    cmd(l, 20);
    sim_set_antenna_deg(2.0f, most);
    sim_set_mic(SIM_MIC_VOICE, 1.0f);
    key(true);
    run_top(100, &high);
    CHECK(high <= 6, "%s, %s: more than asked for in %d ms of the first word", b, freq, high);
    double top = run_top(900, NULL);
    float over = g->over;
    double top2 = run_top(700, &high);
    CHECK(top > 0.85 && top < 1.08 && top2 < 1.08 && high == 0, "%s, %s: speech up to %.2f and %.2f", b, freq, top,
          top2);
    CHECK(g->over == over && over > 1.15f, "%s, %s: V_ENV rests, divided by %.3f and %.3f", b, freq, over, g->over);
    cmd("tx status", 1);
    CHECK(NEAR(field("held_db"), 20.0 * log10(over), 0.06) && strstr(g_con, "\"limit\":\"\""), "%s, %s: tx status: %s",
          b, freq, g_con);
    // another antenna while somebody speaks: one that takes less than 50 ohm gets the V_ENV for 50 ohm and no more
    sim_set_antenna_deg(2.0f, least);
    run_top(1000, NULL);
    CHECK(g->over == 1.0f && g->out.env_peak_v <= 1.0001f * rated, "%s, %s: at %.0f degrees V_ENV is not divided, "
          "%.2f V", b, freq, (double)least, g->out.env_peak_v);
    double less = run_top(700, NULL);
    CHECK(less > 0.5 && less < 0.9, "%s, %s: ... for %.2f of the power", b, freq, less);
    // and back, in the middle of a word: known after a millisecond or two. The SWR trip may be faster; the next
    // transmission begins with what it saw
    sim_set_antenna_deg(2.0f, most);
    run_top(60, &high);
    bool on = app_transmitting();
    CHECK(high <= 10 && g->over > 1.15f && (on || g->last == TXR_SWR), "%s, %s: the first antenna again: more than "
          "asked for in %d ms, V_ENV divided by %.3f, %s", b, freq, high, g->over,
          on ? "on the air" : txg_reason_text(g->last));
    key(false);
    key(true);
    top = run_top(700, &high);
    CHECK(top > 0.85 && top < 1.08 && high == 0 && app_transmitting(), "%s, %s: the next transmission: %.2f from its "
          "first word", b, freq, top);
    key(false);
    over = g->over;

    // the self-calibration and the analyser take V_ENV as the table has it, whatever is known of the antenna
    float v;
    sim_set_mic(0.0f, 0.0f);
    snprintf(l, sizeof l, "cal hold w=%.0f", (double)board_rated_w());
    cmd(l, 0);
    wait_cal(300, &v);
    CHECK(v > 0.96f * rated && over > 1.15f, "%s, %s: cal hold with %.2f V, that of full power (%.2f V)", b, freq, v,
          rated);
    cmd("cal stop", 0);
    wait_cal(500, &v);
    sim_run(100);
    ana_status st;
    float lo = 99.0f, hi = 0.0f, k = sqrtf(g_brd->ana_w / board_rated_w());   // where the antenna is known
    double f0 = (double)g_app.radio.vfo[0];
    snprintf(l, sizeof l, "ana sweep from=%.0f to=%.0f n=3", 0.998 * f0, 1.002 * f0);
    cmd(l, 0);
    for (int t = 0; t < 600; t++) {
        sim_run(1);
        if (g->state == TXS_ON) {
            lo = fminf(lo, g->out.env_peak_v);
            hi = fmaxf(hi, g->out.env_peak_v);
        }
    }
    ana_get(&st);
    float lo0 = k * paheat_venv_rated(g->bank, (float)st.from_hz * 1e-6f);
    float hi0 = k * paheat_venv_rated(g->bank, (float)st.to_hz * 1e-6f);
    CHECK(st.state == ANA_DONE && NEAR(lo, lo0, 0.01f) && NEAR(hi, hi0, 0.01f), "%s, %s: the analyser's carrier: %.2f "
          "to %.2f V, %.2f to %.2f as in the table", b, freq, lo, hi, lo0, hi0);
}

// On demand (osw_tests holdswr): the power towards the antenna without the hold and with it, for the table in the
// README: a carrier, and the peaks of loud speech after its first word, the least and the most of eight angles.
void test_holdswr(void) {
    static const char *const dial[4][3] = {{"3.7M", "lsb", "80 m"}, {"7.1M", "lsb", "40 m"},
                                           {"14.175M", "usb", "20 m"}, {"28.5M", "usb", "10 m"}};
    printf("The power towards the antenna [W], the least and the most of eight angles:\n"
           "                        carrier, not held |  held   | peaks of speech, held\n");
    for (int id = 0; id < 2; id++)
        for (int b = 0; b < 4; b++)
            for (int s = 0; s < 2; s++) {
                double lo[3] = {99.0, 99.0, 99.0}, hi[3] = {0.0};
                for (int deg = 0; deg < 360; deg += 45) {
                    double w[3];
                    char l[32];
                    boot(id ? BOARD_5W : BOARD_25W, dial[b][0]);
                    cmd("mode fm", 20);
                    sim_set_antenna_deg(s ? 2.0f : 1.5f, (float)deg);
                    g_free = true;
                    w[0] = carrier();
                    g_free = false;
                    w[1] = carrier();
                    snprintf(l, sizeof l, "mode %s", dial[b][1]);
                    cmd(l, 20);
                    sim_set_mic(SIM_MIC_VOICE, 1.0f);
                    key(true);
                    run_top(100, NULL);
                    w[2] = run_top(900, NULL);
                    key(false);
                    CHECK(g_app.txg.last == TXR_OK, "%s, %s, SWR %s at %d degrees: %s", g_brd->name, dial[b][2],
                          s ? "2" : "1.5", deg, txg_reason_text(g_app.txg.last));
                    for (int k = 0; k < 3; k++) {
                        lo[k] = fmin(lo[k], w[k] * board_rated_w());
                        hi[k] = fmax(hi[k], w[k] * board_rated_w());
                    }
                }
                printf("%-5s %-5s SWR %-4s  %7.1f to %4.1f  | %4.1f to %4.1f | %4.1f to %4.1f\n", id ? "5 W" : "25 W",
                       dial[b][2], s ? "2" : "1.5", lo[0], hi[0], lo[1], hi[1], lo[2], hi[2]);
                fflush(stdout);
            }
}

void test_hold(void) {
    osw_board_id was = g_brd->id;
    for (int id = 0; id < 2; id++) {
        board_use(id ? BOARD_5W : BOARD_25W);
        test_means();
    }
    board_use(was);
    test_board_on(BOARD_25W, "28.5M", "usb", 270.0f, 90.0f);
    test_board_on(BOARD_25W, "3.7M", "lsb", 225.0f, 45.0f);
    test_board_on(BOARD_5W, "14.175M", "usb", 225.0f, 45.0f);
}
