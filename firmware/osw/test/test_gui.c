// The display on simulated devices with the invented band: the receive screen as drawn, tuning by touch, the
// sheets of the keys. With OSW_SHOT_DIR set, the screens are written there as PNG files (the CI keeps them).
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "fonts.h"
#include "gui.h"
#include "gui_host.h"
#include "rx.h"
#include "sim.h"
#include "simrx.h"
#include "test.h"
#include "theme.h"

static char g_con[8192];
static size_t g_con_n;

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
}

static const char *run(const char *line, uint32_t ms) {
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, line);
    sim_run(ms);
    return g_con;
}

static bool has(const char *s) {
    return strstr(g_con, s) != NULL;
}

static uint16_t px(int x, int y) {
    return gui_host_fb()[y * GUI_W + x];
}

static int bright(int x, int y0, int y1) {   // mean of r + g + b over a column
    long s = 0;
    for (int y = y0; y <= y1; y++) {
        uint16_t c = px(x, y);
        s += ((c >> 11) & 31) * 8 + ((c >> 5) & 63) * 4 + (c & 31) * 8;
    }
    return (int)(s / (y1 - y0 + 1));
}

static void shot(const char *name) {
    const char *dir = getenv("OSW_SHOT_DIR");
    if (!dir)
        return;
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    lv_refr_now(NULL);
    CHECK(gui_host_png(path), "screenshot %s", path);
}

void test_gui(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    app_set_utc_ms(1798036327000LL);   // 23 December 2026, 14:32:07 UTC
    simrx_start(true);
    run("rx status", 500);   // at the default frequency, FT8 on 20 m
    CHECK(g_rx.s_dbm > -125.0f && g_rx.s_dbm < -60.0f, "S-meter on 14.074 MHz: %.1f dBm", g_rx.s_dbm);
    run("freq 14.2M", 0);
    run("mode usb", 1500);
    CHECK(g_rx.lines >= 20, "spectrum lines in 1.5 s: %lu", (unsigned long)g_rx.lines);

    run("gui status", 0);
    CHECK(has("\"frequency\":\"14.200.000\"") && has("\"sheet\":\"none\""), "gui status: %s", g_con);
    CHECK(px(240, 1) == RGB565(K_PANEL), "the status line (0x%04X)", px(240, 1));
    CHECK(px(4, 300) == RGB565(K_PANEL2), "the BAND key (0x%04X)", px(4, 300));
    CHECK(px(240, 94) == RGB565(K_AMBER), "the tuning mark in the spectrum (0x%04X)", px(240, 94));
    CHECK(px(2, 85) == RGB565(K_BG), "the spectrum's background (0x%04X)", px(2, 85));
    int text = 0;
    for (int y = 22; y < 70; y++)
        for (int x = 34; x < 290; x++)
            text += px(x, y) == RGB565(K_TEXT);
    CHECK(text > 300, "the digits of the frequency: %d pixels", text);
    int b_car = bright(438, 163, 178), b_noise = bright(310, 163, 178);   // 14.2198 MHz; 14.207, nobody there
    CHECK(b_car > b_noise + 40, "the carrier of 14.2198 MHz in the waterfall (%d against %d)", b_car, b_noise);
    shot("gui-receive.png");

    run("gui tap x=340 y=200", 250);   // the waterfall: 10 kHz up
    CHECK(g_app.radio.vfo[0] == 14210000u, "tap in the waterfall tunes there (%lu)", (unsigned long)g_app.radio.vfo[0]);
    run("gui touch x=240 y=200", 60);   // drag 50 px to the right: 5 kHz down
    run("gui touch x=290 y=200", 60);
    run("gui touch up", 60);
    CHECK(g_app.radio.vfo[0] == 14205000u, "drag in the waterfall (%lu)", (unsigned long)g_app.radio.vfo[0]);

    gui_plat_touch(40, 296, true);   // a click quicker than LVGL reads the touch, as a mouse in the browser
    gui_plat_touch(40, 296, false);
    sim_run(300);
    run("gui status", 0);
    CHECK(has("\"sheet\":\"BAND\""), "a quick click on BAND opens its sheet: %s", g_con);
    shot("gui-band.png");
    run("gui pick 3", 300);   // 80 m, 60 m, 40 m
    CHECK(g_app.radio.vfo[0] == 7150000u && g_app.radio.mode == MODE_LSB, "40 m, lower sideband (%lu, %s)",
          (unsigned long)g_app.radio.vfo[0], mode_name(g_app.radio.mode));
    run("gui status", 0);
    CHECK(has("\"sheet\":\"none\""), "the sheet closes after the pick: %s", g_con);

    run("step 1000", 50);
    lv_point_t p;
    lv_text_get_size(&p, "7.150", &osw_font_freq_44, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    int x = 34 + p.x;
    lv_text_get_size(&p, ".", &osw_font_freq_26, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    char cmd[48];
    snprintf(cmd, sizeof cmd, "gui tap x=%d y=55", x + p.x + 4);
    run(cmd, 250);
    CHECK(g_app.radio.step_hz == 100u, "a tap on the 100 Hz digit makes it the step (%lu)",
          (unsigned long)g_app.radio.step_hz);

    run("gui key 2", 300);
    run("gui pick 2", 300);   // LSB, USB
    CHECK(g_app.radio.mode == MODE_USB, "MODE: USB (%s)", mode_name(g_app.radio.mode));
    run("gui key 4", 300);
    run("gui pick 1", 300);
    CHECK(g_rx.nr == 1 && has("\"sheet\":\"DSP\""), "DSP: NR 1, the sheet stays open (%d): %s", g_rx.nr, g_con);
    shot("gui-dsp.png");
    run("gui close", 300);
    run("rx status", 0);
    CHECK(has("\"nr\":1") && has("\"filter_hz\":2700"), "rx status: %s", g_con);
    run("time", 0);
    CHECK(has("\"set\":true") && has("\"utc\":\"14:3"), "time: %s", g_con);
    simrx_stop();
}
