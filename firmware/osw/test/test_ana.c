// The antenna analyser on the simulated board: its refusals, a sweep over 20 m into a resonant antenna (the points in
// order, each reading as the coupler's tables give it for the simulated FWD and REF, the minimum at the resonance,
// the window of SWR 2 around it), the radio as before afterwards, the stop and the operator taking over; then the 5 W
// board's analyser.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "ana.h"
#include "app.h"
#include "coupler.h"
#include "hal.h"
#include "sim.h"
#include "test.h"
#include "tx.h"

static char g_con[16384];
static size_t g_con_n;

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
}

static void cat_sink(const char *s, size_t n) {
    (void)s;
    (void)n;
}

static const char *run(const char *line) {
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, line);
    sim_run(5);
    return g_con;
}

static bool has(const char *s) {
    return strstr(g_con, s) != NULL;
}

static bool wait_done(int max_ms) {
    ana_status s;
    for (int i = 0; i < max_ms; i++) {
        ana_get(&s);
        if (s.state != ANA_RUN)
            return true;
        sim_run(1);
    }
    return false;
}

// The 5 W board: half a watt a point, and its own tables.
static void test_5w(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_board(BOARD_5W);
    sim_set_sinks(con_sink, cat_sink);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    run("set board 5w");
    run("set stages 15");
    sim_set_antenna_res(28.5e6, 20.0);
    run("ana sweep band=10m w=1");
    CHECK(has("0.25 to 0.80 W"), "5 W board: 1 W: refused: %s", g_con);
    run("ana sweep band=10m from=28.0M to=29.0M n=11");
    CHECK(wait_done(3000), "5 W board: done within 3 s");
    ana_status s;
    ana_get(&s);
    int n, off = 0;
    const ana_point *p = ana_points(&n);
    for (int i = 0; i < n; i++) {
        double want = sim_antenna_swr(p[i].f_hz);
        off += fabs(p[i].swr - want) > 0.03 * want || !(p[i].fwd_w > 0.4f && p[i].fwd_w < 0.6f);
    }
    CHECK(s.state == ANA_DONE && n == 11 && off == 0 && s.best == 5,
          "5 W board: 11 points of half a watt, each the antenna's SWR (%d, %d off, the lowest %d)", n, off, s.best);
    sim_set_antenna(1.0f);
    sim_erase_flash();
}

void test_ana(void) {
    test_5w();
    sim_reset(true);
    sim_set_sinks(con_sink, cat_sink);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    run("set board 25w");
    run("set stages 15");
    sim_set_drive_lost(false);
    sim_set_mic(0.0f, 0.0f);
    ana_status s;

    // the refusals
    run("freq 18.1M");
    run("ana sweep");
    CHECK(has("band the radio transmits on"), "17 m: refused: %s", g_con);
    run("ana sweep band=20m from=13.9M");
    CHECK(has("inside 20m"), "below the band: refused: %s", g_con);
    run("ana sweep band=20m w=5");
    CHECK(has("0.50 to 1.20 W"), "5 W: refused: %s", g_con);
    run("ana sweep band=20m n=200");
    CHECK(has("3 to 101"), "200 points: refused: %s", g_con);
    run("set stages 11");   // the 20 m stage not fitted
    run("ana sweep band=20m");
    CHECK(has("not fitted"), "no stage: refused: %s", g_con);
    run("set stages 15");
    ana_get(&s);
    CHECK(s.state == ANA_IDLE, "nothing started");

    // a sweep over 20 m into an antenna resonant at 14.150 MHz (SWR 2 at about +-125 kHz)
    sim_set_antenna_res(14.15e6, 40.0);
    run("freq 7.1M");
    run("mode lsb");
    uint32_t vfo0 = g_app.radio.vfo[g_app.radio.cur];
    osw_mode mode0 = g_app.radio.mode;
    run("events on");
    run("ana sweep band=20m from=14.0M to=14.3M n=31");
    CHECK(has("\"state\":\"sweeping\""), "ana sweep: %s", g_con);
    CHECK(wait_done(5000), "done within 5 s");
    ana_get(&s);
    CHECK(s.state == ANA_DONE && s.done == 31 && !s.why, "done, 31 points (%d, %s)", s.done, s.why ? s.why : "-");
    int n;
    const ana_point *p = ana_points(&n);
    int order = 0, off = 0, low = 0;
    double worst = 0.0;
    for (int i = 0; i < n; i++) {
        uint32_t want_f = 14000000u + (uint32_t)i * 10000u;
        if (p[i].f_hz < want_f - 2u || p[i].f_hz > want_f + 2u)
            order++;
        // the simulated REF follows the coupler's tables, so the reading is the antenna's SWR there
        float want = sim_antenna_swr(p[i].f_hz);
        double e = fabs(p[i].swr - want) / want;
        worst = e > worst ? e : worst;
        off += e > 0.03;
        low += !(p[i].fwd_w > 0.8f && p[i].fwd_w < 1.2f);
    }
    CHECK(order == 0, "the points 10 kHz apart from 14.0 MHz: %d out of place", order);
    CHECK(off == 0, "each reading the antenna's SWR: %d off by more than 3 %% (the worst %.1f %%)", off,
          worst * 100.0);
    CHECK(low == 0, "the carrier at 1 W: %d points outside 0.8 to 1.2 W (the first %.2f W)", low,
          (double)p[0].fwd_w);
    CHECK(s.best == 15 && p[15].f_hz >= 14149998u && p[15].f_hz <= 14150002u, "the lowest SWR at 14.150 MHz (%d)",
          s.best);
    CHECK(s.lo2_hz && s.hi2_hz && s.lo2_hz < 14150000u && s.hi2_hz > 14150000u &&
              (int)(s.lo2_hz + s.hi2_hz) / 2 - 14150000 < 5000 && 14150000 - (int)(s.lo2_hz + s.hi2_hz) / 2 < 5000,
          "the window of SWR 2 around the resonance: %u to %u Hz", (unsigned)s.lo2_hz, (unsigned)s.hi2_hz);
    run("ana status");
    CHECK(has("\"state\":\"done\"") && has("\"best_hz\":14150000") && has("swr2_mid_hz"), "ana status: %s", g_con);
    run("ana points");
    CHECK(has("\"points\":[{\"f_hz\":14000000"), "ana points: %s", g_con);
    sim_run(100);
    CHECK(g_app.radio.vfo[g_app.radio.cur] == vfo0 && g_app.radio.mode == mode0 && !g_app.radio.split,
          "the radio as before: %u Hz, mode %d", (unsigned)g_app.radio.vfo[g_app.radio.cur], (int)g_app.radio.mode);
    CHECK(lround(g_app.synth.tx.f_hz) == (long)vfo0 && g_app.txg.state == TXS_RX && g_app.txg.fault == TXR_OK,
          "the synthesizer back at 7.1 MHz (%.3f), receiving (%s), no fault (%s)", g_app.synth.tx.f_hz,
          txg_state_name(g_app.txg.state), txg_reason_text(g_app.txg.fault));

    // stopped in the middle, and the operator's PTT ends it
    run("ana sweep band=20m");
    sim_run(400);
    run("ana stop");
    sim_run(50);
    ana_get(&s);
    CHECK(s.state == ANA_STOPPED && s.done > 2 && s.done < 41 && s.why && !strcmp(s.why, "ana stop") &&
              g_app.txg.state == TXS_RX && g_app.radio.vfo[g_app.radio.cur] == vfo0,
          "ana stop: stopped after %d points, receiving, the radio back", s.done);
    run("ana sweep band=20m");
    sim_run(300);
    sim_set_ptt(true);
    sim_run(2);
    ana_get(&s);
    CHECK(s.state == ANA_STOPPED && s.why && strstr(s.why, "operator") && g_app.radio.vfo[g_app.radio.cur] == vfo0,
          "the PTT: stopped at once, the radio back (%s)", s.why ? s.why : "-");
    bool on20 = false;
    for (int i = 0; i < 300; i++) {   // a transmission of the operator's only on their own frequency
        sim_run(1);
        if (g_app.txg.state != TXS_RX && g_app.txg.src == TXSRC_PTT && g_app.txg.f_hz != vfo0)
            on20 = true;
    }
    CHECK(!on20, "no PTT transmission on the analyser's frequency");
    sim_set_ptt(false);
    sim_run(300);
    CHECK(g_app.txg.state == TXS_RX, "PTT released: receiving");
    run("ana sweep band=20m");
    sim_run(300);
    run("cat send TX;");
    sim_run(5);
    ana_get(&s);
    CHECK(s.state == ANA_STOPPED, "CAT transmits: the sweep stopped (%s)", s.why ? s.why : "-");
    run("cat send RX;");
    sim_run(300);
    sim_set_antenna(1.0f);
    run("events off");
}
