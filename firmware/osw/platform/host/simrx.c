// SPDX-License-Identifier: MIT
#include "simrx.h"

#include <stdint.h>

#include "app.h"
#include "board.h"
#include "gui.h"
#include "gui_host.h"
#include "hal.h"
#include "rx.h"
#include "sim.h"
#include "simband.h"

static bool g_display;
static uint64_t g_n;    // samples so far
static uint32_t g_ms;   // simulated milliseconds so far

static void idle(void) {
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
    if (g_display)
        gui_poll();
}

void simrx_start(bool display) {
    static bool lvgl;
    simband_init(1);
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
    sim_set_idle(idle);
}

void simrx_stop(void) {
    sim_set_idle(NULL);
    g_display = false;
}
