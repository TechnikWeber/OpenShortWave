// SPDX-License-Identifier: MIT
#include "simrx.h"

#include <stdint.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "console.h"
#include "gui.h"
#include "gui_host.h"
#include "hal.h"
#include "rx.h"
#include "sim.h"
#include "simband.h"

static bool g_display;
static uint64_t g_n;    // samples so far
static uint32_t g_ms;   // simulated milliseconds so far
static float g_iq_gain = 1.0f, g_iq_phase, g_car_dbm = -60.0f;
static uint32_t g_car_f;

// Core 1: every simulated millisecond, in sim_run and in hal_delay_ms alike, the codec's samples to the receiver.
static void core1(void) {
    static cpx buf[128];
    g_ms++;
    uint64_t want = (uint64_t)g_ms * (uint64_t)CODEC_FS_HZ / 1000u;   // 93.75 samples per millisecond
    int n = (int)(want - g_n);
    g_n = want;
    int64_t utc;
    double t = app_utc_ms(&utc) ? (double)(utc % 86400000) / 1000.0 : hal_ms() / 1000.0;   // FT8 follows UTC
    uint32_t lo = app_rx_lo_hz();
    simband_gen(lo, t, buf, n);
    rx_iq(buf, n, lo);
}

static void idle(void) {
    if (g_display)
        gui_poll();
}

// ---------------------------------------------------------------- console
static int c_iq(out_t *o, int argc, char **argv) {
    const char *s;
    double v;
    if ((s = arg_kv(argc, argv, "gain")) != NULL) {
        if (!parse_double(s, &v) || v < 0.8 || v > 1.25) {
            out_errorf(o, "usage: sim iq [gain=<0.8-1.25>] [phase=<-10..10 degrees>]");
            return 1;
        }
        g_iq_gain = (float)v;
    }
    if ((s = arg_kv(argc, argv, "phase")) != NULL) {
        if (!parse_double(s, &v) || v < -10.0 || v > 10.0) {
            out_errorf(o, "usage: sim iq [gain=<0.8-1.25>] [phase=<-10..10 degrees>]");
            return 1;
        }
        g_iq_phase = (float)v;
    }
    simband_set_iq(g_iq_gain, g_iq_phase);
    out_float(o, "gain", g_iq_gain, 4);
    out_float(o, "phase_deg", g_iq_phase, 3);
    return 0;
}

static int c_carrier(out_t *o, int argc, char **argv) {
    static const char u[] = "usage: sim carrier [<Hz>|off] [dbm=<-140..-10>]";
    for (int i = 1; i < argc; i++) {
        double v;
        if (!strncmp(argv[i], "dbm=", 4)) {
            if (!parse_double(argv[i] + 4, &v) || v < -140.0 || v > -10.0) {
                out_errorf(o, "%s", u);
                return 1;
            }
            g_car_dbm = (float)v;
        } else if (!strcmp(argv[i], "off")) {
            g_car_f = 0;
        } else if (parse_freq(argv[i], &v) && v >= 1e5 && v <= 6e7) {
            g_car_f = (uint32_t)(v + 0.5);
        } else {
            out_errorf(o, "%s", u);
            return 1;
        }
    }
    simband_set_carrier(g_car_f, g_car_dbm);
    out_uint(o, "f_hz", g_car_f);
    out_float(o, "dbm", g_car_dbm, 1);
    return 0;
}

static const cons_cmd k_sim[] = {
    {"iq", "[gain=] [phase=]", "the detector's I/Q error (Q = A / gain sin(wt + phase))", c_iq},
    {"carrier", "[<Hz>|off] [dbm=]", "a steady carrier at the antenna, as from a signal generator", c_carrier},
};
static const cons_group g_sim = {"sim", "the simulated band (host only)", k_sim,
                                 (int)(sizeof k_sim / sizeof k_sim[0])};

void simrx_start(bool display) {
    static bool lvgl;
    simband_init(1);
    g_iq_gain = 1.0f;
    g_iq_phase = 0.0f;
    g_car_f = 0;
    g_n = 0;
    g_ms = 0;
    g_display = display;
    if (display) {
        if (!lvgl)
            gui_host_init();
        else
            gui_init();   // LVGL stays; the screens are built again
        lvgl = true;
    }
    bool have = false;
    for (int i = 0; i < g_app.con.ngroups; i++)
        have = have || g_app.con.groups[i] == &g_sim;
    if (!have)
        cons_add(&g_app.con, &g_sim);
    sim_set_core1(core1);
    sim_set_idle(idle);
}

void simrx_stop(void) {
    sim_set_core1(NULL);
    sim_set_idle(NULL);
    g_display = false;
}
