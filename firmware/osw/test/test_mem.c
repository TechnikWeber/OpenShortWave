// The memory channels and the scan (mem.c) on the simulated receiver: storing, recalling and clearing channels; the
// channels' scan stops on a carrier, stays while it lasts and goes on 3 s after it has gone; tuning by hand ends it;
// the band's scan steps up from the dial and stops on the first signal; the settings keep the channels.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "mem.h"
#include "sim.h"
#include "simrx.h"
#include "test.h"

static char g_con[8192];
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

static bool has(const char *s) {
    return strstr(g_con, s) != NULL;
}

// Runs until the scan holds (or no longer holds, when want is false), at most max_ms; the time it took, or -1.
static int wait_hold(bool want, int max_ms) {
    scan_view v;
    for (int t = 0; t <= max_ms; t += 10) {
        scan_get(&v);
        if (v.kind != SCAN_OFF && v.hold == want)
            return t;
        sim_run(10);
    }
    return -1;
}

void test_mem(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    simrx_start(false);
    cmd("mode usb", 0);
    cmd("freq 14.1M", 100);
    cmd("mem store 1", 0);
    cmd("freq 14.11M", 0);
    cmd("mem store 2", 0);
    cmd("freq 14.13M", 0);
    cmd("mem store 3", 0);
    CHECK(has("\"channel\":3") && has("\"f_hz\":14130000") && mem_used(2) && !mem_used(3),
          "mem store: three channels: %s", g_con);
    cmd("mem recall 1", 300);
    CHECK(g_app.radio.vfo[g_app.radio.cur] == 14100000u, "mem recall 1: 14.1 MHz (%lu)",
          (unsigned long)g_app.radio.vfo[g_app.radio.cur]);
    cmd("mem recall 5", 0);
    CHECK(has("empty"), "mem recall of an empty channel: %s", g_con);

    // the channels' scan: a carrier on channel 2 (1.5 kHz above its dial, in the passband)
    cmd("sim carrier 14.1115M dbm=-60", 0);
    cmd("mem scan", 0);
    int t = wait_hold(true, 1500);
    scan_view v;
    scan_get(&v);
    CHECK(t >= 0 && v.ch == 1 && v.hz == 14110000u, "mem scan: holds on channel 2 after %d ms (channel %d, %lu Hz)", t,
          v.ch + 1, (unsigned long)v.hz);
    sim_run(2000);
    scan_get(&v);
    CHECK(v.hold && v.ch == 1, "mem scan: stays on the carrier");
    cmd("sim carrier off", 0);
    t = wait_hold(false, 4500);
    uint32_t steps = v.steps;
    sim_run(600);
    scan_get(&v);
    CHECK(t > 2800 && v.kind == SCAN_MEM && !v.hold && v.steps > steps,
          "mem scan: on %d ms after the carrier went (steps %lu then %lu)", t, (unsigned long)steps,
          (unsigned long)v.steps);
    cmd("freq 14.2M", 300);
    scan_get(&v);
    CHECK(v.kind == SCAN_OFF, "tuning by hand ends the scan");

    // the band's scan: up from 14.1 MHz in steps of 1 kHz, the first signal at 14.1125 MHz
    cmd("freq 14.1M", 100);
    cmd("sim carrier 14.1125M dbm=-60", 0);
    cmd("mem scan band", 0);
    CHECK(has("\"kind\":\"band\""), "mem scan band: %s", g_con);
    t = wait_hold(true, 3000);
    scan_get(&v);
    CHECK(t >= 0 && v.hz == 14110000u && v.steps == 10, "mem scan band: holds at %lu Hz after %d ms, %lu steps",
          (unsigned long)v.hz, t, (unsigned long)v.steps);
    cmd("mem stop", 0);
    scan_get(&v);
    CHECK(v.kind == SCAN_OFF && has("\"kind\":\"off\""), "mem stop: %s", g_con);
    cmd("sim carrier off", 0);

    // the settings keep them
    cmd("mem clear 2", 0);
    CHECK(!mem_used(1) && !has("\"channel\":2"), "mem clear 2: %s", g_con);
    cmd("set save", 0);
    CHECK(has("\"ok\":true"), "set save: %s", g_con);
    simrx_stop();
    sim_reset(true);   // a restart: the flash stays
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    CHECK(mem_used(0) && !mem_used(1) && mem_used(2) && g_app.set.mem[2].hz == 14130000u,
          "the channels after a restart (%lu)", (unsigned long)g_app.set.mem[2].hz);
}
