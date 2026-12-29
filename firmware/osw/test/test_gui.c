// The display on simulated devices with the invented band: the receive screen as drawn, tuning by touch, the
// sheets of the keys, the menu and the other screens (transmit, FT8, CW with its keyboard, self-test), the
// guided touch calibration, the frequency keypad, a screenshot as the board sends it, and how deep the objects of the
// screens nest (GUI_NEST). With OSW_SHOT_DIR set, the screens are written there as PNG files (the CI keeps them).
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "bands.h"
#include "beacon.h"
#include "fonts.h"
#include "ft8rx.h"
#include "gui.h"
#include "gui_host.h"
#include "rx.h"
#include "sim.h"
#include "simrx.h"
#include "test.h"
#include "theme.h"
#include "touchcal.h"
#include "txcal.h"

#define MON_SIG_X 203   // the transmit screen's monitor: 1 kHz above the carrier (at 120, 80 px a kHz), beside
#define MON_OPP_X 37    // its grid line; and 1 kHz under it, the opposite sideband

static char g_con[8192];
static size_t g_con_n;

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
}

static int g_nest;             // the deepest nesting of LVGL's objects so far (GUI_NEST),
static char g_nest_at[48];     // and the command it came with

static int nest(const lv_obj_t *o) {   // the levels from o down, hidden objects too
    int deepest = 0;
    for (uint32_t i = 0; i < lv_obj_get_child_count(o); i++) {
        int n = nest(lv_obj_get_child(o, (int32_t)i));
        deepest = n > deepest ? n : deepest;
    }
    return deepest + 1;
}

static const char *run(const char *line, uint32_t ms) {
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, line);
    sim_run(ms);
    lv_obj_t *const root[] = {lv_layer_bottom(), lv_screen_active(), lv_layer_top(), lv_layer_sys()};
    for (unsigned i = 0; i < sizeof root / sizeof root[0]; i++) {
        int n = nest(root[i]);
        if (n > g_nest) {
            g_nest = n;
            snprintf(g_nest_at, sizeof g_nest_at, "%s", line);
        }
    }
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

// ---------------------------------------------------------------- the screenshot over the console
static char *g_cap;
static size_t g_cap_n, g_cap_max;

static void cap_sink(void *ctx, const char *s, size_t n) {
    (void)ctx;
    if (g_cap_n + n < g_cap_max) {
        memcpy(g_cap + g_cap_n, s, n);
        g_cap_n += n;
        g_cap[g_cap_n] = '\0';
    }
}

static int b64v(char c) {
    if (c >= 'A' && c <= 'Z')
        return c - 'A';
    if (c >= 'a' && c <= 'z')
        return c - 'a' + 26;
    if (c >= '0' && c <= '9')
        return c - '0' + 52;
    return c == '+' ? 62 : c == '/' ? 63 : -1;
}

static size_t b64_decode(const char *s, uint8_t *out, size_t max) {   // up to the closing quote
    size_t k = 0;
    for (; s[0] && s[0] != '"'; s += 4) {
        int a = b64v(s[0]), b = b64v(s[1]), c = b64v(s[2]), d = b64v(s[3]);
        if (a < 0 || b < 0)
            break;
        uint32_t v = (uint32_t)a << 18 | (uint32_t)b << 12;
        v |= (c >= 0 ? (uint32_t)c << 6 : 0u) | (d >= 0 ? (uint32_t)d : 0u);
        if (k < max)
            out[k++] = (uint8_t)(v >> 16);
        if (c >= 0 && k < max)
            out[k++] = (uint8_t)(v >> 8);
        if (d >= 0 && k < max)
            out[k++] = (uint8_t)v;
    }
    return k;
}

// One band of the screen as the board sends it (gui_shot_band), decoded again and compared with the frame buffer.
static void shot_stream(void) {
    g_cap_max = 64 * 1024;
    g_cap = malloc(g_cap_max);
    g_cap_n = 0;
    out_t o;
    out_init(&o, cap_sink, NULL, true);
    out_begin(&o, "gui.shot");
    gui_shot_begin(&o);
    gui_shot_band(&o, 0, 40, GUI_W, 20, gui_host_fb() + 40 * GUI_W);
    gui_shot_end(&o);
    out_end(&o, 0);
    const char *head = "{\"cmd\":\"gui.shot\",\"data\":{\"w\":480,\"h\":320,\"format\":\"rgb565le\",\"bands\":"
                       "[{\"x\":0,\"y\":40,\"w\":480,\"h\":20,\"px\":\"";
    bool framed = !strncmp(g_cap, head, strlen(head)) && strstr(g_cap, "\"}]},\"ok\":true}\n");
    static uint8_t raw[GUI_W * 20 * 2 + 4];
    size_t n = framed ? b64_decode(g_cap + strlen(head), raw, sizeof raw) : 0;
    int bad = 0;
    for (size_t i = 0; i + 1 < n; i += 2) {
        uint16_t v = (uint16_t)(raw[i] | raw[i + 1] << 8);
        bad += v != gui_host_fb()[40 * GUI_W + i / 2];
    }
    CHECK(framed && n == (size_t)GUI_W * 20 * 2 && bad == 0,
          "screenshot over the console: framed %d, %u bytes, %d pixels differ", framed, (unsigned)n, bad);
    free(g_cap);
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
    lv_mem_monitor_t mm;   // the largest sheet over the receive screen
    lv_mem_monitor(&mm);
    CHECK(mm.total_size - mm.free_size < mm.total_size * 3 / 4, "LVGL's memory with the band sheet: %lu of %lu bytes",
          (unsigned long)(mm.total_size - mm.free_size), (unsigned long)mm.total_size);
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

    // the menu (the knob's long press) and the transmit screen
    run("keys inject enc long", 300);
    run("gui status", 0);
    CHECK(has("\"sheet\":\"MENU\""), "the knob's long press opens the menu: %s", g_con);
    run("gui pick 2", 300);   // Receive, Transmit
    run("gui status", 0);
    CHECK(has("\"screen\":\"transmit\"") && has("\"sheet\":\"none\"") && has("\"verdict\":\""),
          "MENU, Transmit: %s", g_con);
    CHECK(px(240, 1) == RGB565(K_PANEL), "the transmit screen's status line (0x%04X)", px(240, 1));
    shot("gui-transmit.png");
    run("gui key 4", 300);   // PWR, on 40 m
    run("gui pick 2", 300);   // 1 W, 5 W
    const osw_band *b40 = bands_get(bands_find(g_app.radio.region, g_app.radio.vfo[0]));
    CHECK(b40 && b40->tx_bank >= 0 && g_app.set.max_pep_dw[b40->tx_bank] == 50, "PWR: 5 W on 40 m (%d)",
          b40 && b40->tx_bank >= 0 ? g_app.set.max_pep_dw[b40->tx_bank] : -1);

    // FT8: DIGU on the band's FT8 frequency, a waterfall row a second, a tap sets the transmit offset, the decodes
    run("gui screen ft8", 2600);
    CHECK(g_app.radio.mode == MODE_DIGU && g_app.radio.vfo[0] == 7074000u, "FT8: DIGU on 7.074 MHz (%s, %lu)",
          mode_name(g_app.radio.mode), (unsigned long)g_app.radio.vfo[0]);
    int kinds = 0;
    for (int xx = 1; xx < GUI_W; xx++)
        kinds += px(xx, 24) != px(xx - 1, 24);
    CHECK(kinds > 20, "FT8: the waterfall's newest row (%d changes)", kinds);
    run("gui tap x=200 y=50", 250);
    run("gui status", 0);
    CHECK(has("\"screen\":\"ft8\"") && has("\"tx_hz\":1250"), "FT8: a tap sets the transmit offset: %s", g_con);
    CHECK(has("Listening"), "FT8: listening until the first slot is decoded: %s", g_con);
    // the decoder on the simulated band: the next whole slot's messages in the list (Q calls, simband.c)
    ft8rx_status fs;
    for (int i = 0; i < 70; i++) {
        ft8rx_get(&fs);
        if (fs.slots)
            break;
        sim_run(500);
    }
    run("gui status", 100);
    CHECK(fs.slots >= 1 && fs.n >= 1 && has("\"top\":\"") && (has("\"top\":\"CQ Q") || has(" Q")),
          "FT8: the simulated stations decoded (%u slots, %d messages): %s", (unsigned)fs.slots, fs.n, g_con);
    run("ft8 decodes", 0);
    printf("  ft8 on the simulated 40 m: %s\n", g_con);
    shot("gui-ft8.png");
    // its keys and rows, with no callsign set: CQ and an answer refused, AUTO, the log
    run("gui key 1", 250);   // CQ
    run("gui status", 0);
    CHECK(has("No CQ: set your callsign first") && has("\"qso\":\"idle\"") && has("\"key_reply\":\""),
          "FT8: CQ without a callsign: %s", g_con);
    run("gui tap x=300 y=116", 250);   // the first row: a decoded message
    run("gui status", 0);
    CHECK(has("Not answered: set your callsign first"), "FT8: a tap on a message answers it: %s", g_con);
    run("gui key 3", 250);   // AUTO
    CHECK(g_app.set.ft8_auto == 0, "FT8: AUTO off");
    run("gui key 3", 250);
    CHECK(g_app.set.ft8_auto == 1, "FT8: AUTO on again");
    run("gui key 5", 250);   // LOG
    run("gui status", 0);
    CHECK(has("No QSO in the log yet") && has("\"key_log\":\"0 QSOs\""), "FT8: LOG: %s", g_con);

    // FT4 from the menu: the same screen on the band's FT4 frequency, slots of 7.5 s, its decodes
    run("keys inject enc long", 300);
    run("gui pick 4", 300);   // Receive, Transmit, FT8, FT4
    run("gui status", 0);
    CHECK(has("\"screen\":\"ft4\"") && has("\"mode\":\"FT4\"") && has(" / 7.5 s"), "MENU, FT4: %s", g_con);
    CHECK(g_app.radio.mode == MODE_DIGU && g_app.radio.vfo[0] == 7047500u, "FT4: DIGU on 7.0475 MHz (%s, %lu)",
          mode_name(g_app.radio.mode), (unsigned long)g_app.radio.vfo[0]);
    for (int i = 0; i < 40; i++) {
        ft8rx_get(&fs);
        if (fs.slots)
            break;
        sim_run(500);
    }
    run("gui status", 100);
    CHECK(fs.proto == FT8RX_FT4 && fs.slots >= 1 && fs.n >= 1 && (has("\"top\":\"CQ Q") || has("\"top\":\"Q")),
          "FT4: the simulated stations decoded (%u slots, %d messages): %s", (unsigned)fs.slots, fs.n, g_con);
    run("ft8 decodes", 0);
    printf("  ft4 on the simulated 40 m: %s\n", g_con);
    shot("gui-ft4.png");

    // CW: the keyboard, and the carrier of 14.2198 MHz in the middle of the zoomed spectrum
    run("gui screen cw", 100);
    run("freq 14.2198M", 800);
    CHECK(g_app.radio.mode == MODE_CW, "CW screen: mode CW (%s)", mode_name(g_app.radio.mode));
    run("gui tap x=121 y=267", 250);   // C
    run("gui tap x=25 y=203", 250);    // Q
    run("gui status", 0);
    CHECK(has("\"to_send\":\"CQ\"") && has("\"decoded\":\""), "CW: typed CQ: %s", g_con);
    gui_plat_touch(121, 267, true);   // two clicks between two readings of the touch (a slow browser tab)
    gui_plat_touch(121, 267, false);
    gui_plat_touch(25, 203, true);
    gui_plat_touch(25, 203, false);
    sim_run(200);
    run("gui status", 0);
    CHECK(has("\"to_send\":\"CQCQ\""), "CW: two quick clicks count twice: %s", g_con);
    int b_k = bright(241, 62, 108), b_n = bright(225, 62, 108);
    CHECK(b_k > b_n + 20, "CW: the carrier in the middle of the spectrum (%d against %d)", b_k, b_n);
    shot("gui-cw.png");
    run("gui tap x=455 y=299", 250);   // ESC: clears the text
    run("gui tap x=455 y=299", 250);   // ESC: back to receive
    run("gui status", 0);
    CHECK(has("\"screen\":\"receive\""), "CW: ESC twice goes back: %s", g_con);

    // the self-test: the checks of the start, and REPEAT
    run("gui screen selftest", 300);
    run("gui key 3", 300);
    run("gui status", 0);
    CHECK(has("\"screen\":\"selftest\"") && has("\"checks\":13") && has("\"runs\":1"), "self-test: %s",
          g_con);
    shot("gui-selftest.png");

    lv_refr_now(NULL);
    shot_stream();

    // the guided touch calibration: four crosses, tapped a little beside their centres; the simulator's panel reads
    // turned against the screen (gui_host.c)
    static const int k_cross[4][2] = {{41, 39}, {439, 41}, {441, 281}, {39, 279}};
    uint8_t valid0 = g_app.cal.touch_valid;
    run("gui screen touchcal", 300);
    shot("gui-touchcal.png");
    for (int i = 0; i < 4; i++) {
        char c[40];
        snprintf(c, sizeof c, "gui tap x=%d y=%d", k_cross[i][0], k_cross[i][1]);
        run(c, 250);
    }
    run("gui status", 0);
    CHECK(has("\"point\":4") && has("\"good\":true"), "touch calibration, four taps: %s", g_con);
    int tx, ty;
    touchcal_map(g_app.cal.touch, 3900 - 160 * 3500 / 319, 300 + 240 * 3400 / 479, &tx, &ty);
    CHECK(g_app.cal.touch_valid && abs(tx - 240) <= 2 && abs(ty - 160) <= 2,
          "touch calibration: the middle of the screen maps to %d, %d", tx, ty);
    run("gui tap x=240 y=160", 250);   // a dot where it lands
    shot("gui-touchcal-done.png");
    run("gui key 3", 300);   // BACK: without it
    run("gui status", 0);
    CHECK(g_app.cal.touch_valid == valid0 && has("\"screen\":\"selftest\""),
          "touch calibration: BACK goes to the self-test without it: %s", g_con);
    run("gui key 5", 300);   // CALIB. on the self-test screen
    for (int i = 0; i < 4; i++) {
        char c[40];
        snprintf(c, sizeof c, "gui tap x=%d y=%d", k_cross[i][0], k_cross[i][1]);
        run(c, 250);
    }
    run("gui key 1", 300);   // SAVE
    run("gui status", 0);
    CHECK(has("\"screen\":\"touchcal\"") && has("\"saved\":true") && g_app.cal_loaded == STORE_LOADED,
          "touch calibration from CALIB., saved: %s", g_con);

    // the guided self-test: the S-meter through the tap on 20 m, from the screen (the touch is calibrated now)
    run("set board 25w", 0);
    run("set stages 15", 0);
    run("mode usb", 0);
    run("freq 14.2M", 100);
    sim_set_antenna(1.0f);
    run("gui screen selftest", 300);
    run("gui status", 0);
    CHECK(has("\"step\":\"Receiver: I/Q balance through the tap\"") && has("\"step_state\":\"80 \xe2\x80\x93"),
          "self-test: the first step after the touch: %s", g_con);
    run("gui key 2", 300);   // NEXT: the S-meter
    run("gui key 1", 300);   // START: asks first
    run("gui status", 0);
    CHECK(has("\"sheet\":\"TRANSMIT\"") && !txg_transmitting(&g_app.txg), "START asks before it transmits: %s",
          g_con);
    shot("gui-selftest-confirm.png");
    run("gui pick 1", 0);   // transmit now
    txcal_view cv;
    int ms = 0;
    do {
        sim_run(10);
        ms += 10;
        txcal_get(&cv);
    } while (cv.state == TXCAL_RUN && ms < 6000);
    run("gui status", 300);
    run("gui status", 0);
    CHECK(cv.state == TXCAL_DONE && (g_app.cal.rx_cal[OSW_BANK_20] & CAL_RX_SM) && has("done and saved") &&
              has("20 \xe2\x9c\x93") && !g_app.txg.armed,
          "the S-meter's step: done after %d ms, saved, disarmed again: %s", ms, g_con);
    shot("gui-selftest-done.png");

    // the keypad from the menu: 14.2 MHz
    run("gui screen receive", 300);
    run("gui key 6", 300);
    run("gui pick 8", 300);   // Frequency
    run("gui status", 0);
    CHECK(has("\"sheet\":\"FREQUENCY\""), "MENU, Frequency: %s", g_con);
    static const char *const digits[] = {"gui pick 1", "gui pick 4", "gui pick 12", "gui pick 2"};
    for (int i = 0; i < 4; i++)
        run(digits[i], 50);
    shot("gui-keypad.png");
    run("gui pick 14", 300);   // MHz
    CHECK(g_app.radio.vfo[0] == 14200000u, "the keypad: 14.2 MHz (%lu)", (unsigned long)g_app.radio.vfo[0]);
    run("gui status", 0);
    CHECK(has("\"sheet\":\"none\""), "the keypad closes: %s", g_con);

    // the transmit screen: the microphone's meter, then VOX keys and the monitor shows the own signal
    run("set stages 15", 0);
    run("mode usb", 0);   // the CW screen left CW
    sim_set_antenna(1.0f);
    run("gui screen transmit", 300);
    run("set vox 1", 0);
    run("set vox_level 30", 0);
    run("set anti_vox 0", 0);
    run("gui key 2", 300);   // COMP
    run("gui pick 3", 300);   // off, 6, 10 dB
    run("gui key 3", 300);   // EQ
    run("gui pick 2", 300);   // flat, clear
    CHECK(g_app.set.comp_db == 10 && g_app.set.eq_db[0] == -3 && g_app.set.eq_db[2] == 3,
          "COMP 10 dB, EQ clear (%d; %d %d %d)", g_app.set.comp_db, g_app.set.eq_db[0], g_app.set.eq_db[1],
          g_app.set.eq_db[2]);
    sim_set_mic(1000.0f, 0.01f);   // -40 dBFS: under VOX's level
    sim_run(300);
    run("gui status", 0);
    CHECK(has("\"meter0\":\"MIC\"") && has("\"meter0_value\":\"-4") && !txg_transmitting(&g_app.txg),
          "the transmit screen, receiving: the microphone's level: %s", g_con);
    sim_set_mic(1000.0f, 0.1f);   // -20 dBFS: VOX keys
    run("gui status", 700);
    run("gui status", 0);
    lv_refr_now(NULL);
    CHECK(txg_transmitting(&g_app.txg) && has("\"meter0\":\"PWR\"") && has("\"monitor\":true"),
          "the transmit screen, VOX on the air: the monitor: %s", g_con);
    int b_sig = bright(MON_SIG_X, 90, 190), b_opp = bright(MON_OPP_X, 90, 190);
    CHECK(b_sig > b_opp + 30, "the monitor: the tone at +1 kHz above the opposite side (%d against %d)", b_sig, b_opp);
    shot("gui-transmit-on.png");
    sim_set_mic(0.0f, 0.0f);
    run("set vox 0", 1200);
    CHECK(!txg_transmitting(&g_app.txg), "VOX off: receive");

    // the receive and the CW screen on the air: a red TX, and the power and the SWR where the S-meter stands
    static const char *const on_air[2][2] = {{"receive", "mode fm"}, {"cw", "mode cw"}};
    for (int i = 0; i < 2; i++) {
        char l[40];
        snprintf(l, sizeof l, "gui screen %s", on_air[i][0]);
        run(on_air[i][1], 0);
        run(l, 400);
        run("gui status", 0);
        CHECK(has("\"pill\":\"RX\"") && has("\"s_meter\":\"S"), "the %s screen: RX and the S-meter: %s", on_air[i][0],
              g_con);
        lv_refr_now(NULL);
        uint16_t green = px(9, 10);
        run("tx arm on", 0);
        run("tx carrier w=5", 400);
        run("gui status", 0);
        lv_refr_now(NULL);
        CHECK(txg_transmitting(&g_app.txg) && has("\"pill\":\"TX\"") && has(" W\"") && !has("\"s_meter\":\"0.0"),
              "a carrier: TX and its power: %s", g_con);
        CHECK(px(9, 10) != green, "the pill is red (0x%04X, receiving 0x%04X)", px(9, 10), green);
        snprintf(l, sizeof l, "gui-%s-on.png", on_air[i][0]);
        shot(l);
        run("tx stop", 1200);
        run("gui status", 0);
        CHECK(has("\"pill\":\"RX\"") && has("\"s_meter\":\"S"), "receiving again: %s", g_con);
        lv_refr_now(NULL);
        CHECK(px(9, 10) == green, "the pill is green again (0x%04X)", px(9, 10));
    }
    run("mode usb", 0);
    run("gui screen transmit", 300);

    // the settings: from the menu; the last one (wspr_pct) up by its unit, then saved
    run("keys inject enc long", 300);
    run("gui pick 9", 300);   // Settings
    run("gui status", 0);
    CHECK(has("\"screen\":\"settings\"") && has("\"setting\":\"callsign\""), "MENU, Settings: %s", g_con);
    run("gui key 1", 200);   // up: from the first to the last
    run("gui key 4", 200);   // +
    run("gui status", 0);
    CHECK(g_app.set.wspr_pct == 21 && has("\"setting\":\"wspr_pct\"") && has("\"changed\":true"),
          "settings: wspr_pct 20 -> 21 %%: %s", g_con);
    run("gui key 1", 200);   // up to wspr_dbm, and + to the next power WSPR has
    run("gui key 4", 200);
    CHECK(g_app.set.wspr_dbm == 40, "settings: wspr_dbm 37 -> 40 dBm (%u)", g_app.set.wspr_dbm);
    shot("gui-settings.png");
    run("gui key 5", 300);   // SAVE
    run("gui status", 0);
    CHECK(has("\"changed\":false") && g_app.set_loaded == STORE_LOADED, "settings: SAVE: %s", g_con);
    run("gui key 6", 300);   // BACK
    run("gui status", 0);
    CHECK(has("\"screen\":\"transmit\""), "settings: BACK to the screen before: %s", g_con);

    // the analyser: from the menu, a sweep over 20 m into an antenna resonant at 14.150 MHz
    run("sim antenna res=14.15M q=40", 0);
    CHECK(has("\"res_hz\":14150000") && has("\"swr2_width_hz\":250137"), "sim antenna: %s", g_con);
    run("freq 14.2M", 100);
    run("keys inject enc long", 300);
    run("gui pick 11", 300);   // Analyser
    run("gui status", 0);
    CHECK(has("\"screen\":\"analyser\"") && has("SWEEP measures"), "MENU, Analyser: %s", g_con);
    run("gui key 1", 3500);   // SWEEP: 41 points
    run("gui status", 0);
    CHECK(has("SWR below 2 from") && has("the middle 14.15"), "the analyser after a sweep: %s", g_con);
    int curve = 0;
    for (int y = 44; y < 233; y++)
        for (int x = 34; x < 471; x++)
            curve += px(x, y) == RGB565(K_CYAN);
    CHECK(curve > 300, "the curve of the SWR: %d pixels", curve);
    CHECK(lround(g_app.synth.tx.f_hz) == 14200000L, "the dial back at 14.2 MHz (%.3f)", g_app.synth.tx.f_hz);
    shot("gui-analyser.png");
    run("sim antenna swr=1", 0);
    CHECK(!has("res_hz") && has("\"swr\":1.00"), "sim antenna swr=1: %s", g_con);

    // the WSPR beacon's sheet: START without a callsign says why not; with one it waits for the even minute
    run("keys inject enc long", 300);
    run("gui pick 12", 300);   // WSPR
    run("gui status", 0);
    CHECK(has("\"sheet\":\"WSPR BEACON\""), "MENU, WSPR: %s", g_con);
    run("gui pick 1", 300);   // START
    CHECK(beacon_running() == false, "N0CALL: no beacon");
    run("set callsign K1ABC", 0);   // the WSPR protocol's example
    run("set locator FN42", 0);
    run("gui pick 1", 300);
    CHECK(beacon_running(), "START: the beacon waits for its slot");
    shot("gui-wspr.png");
    run("gui pick 1", 300);   // STOP
    CHECK(!beacon_running(), "STOP: off");

    // the sheets not opened yet, from their screens
    static const struct {
        const char *line[4], *sheet;
    } k_sheets[] = {
        {{"gui screen receive", "gui key 3"}, "FILTER"},
        {{"gui key 1", "gui tap x=60 y=294"}, "MEMORY"},   // BAND, and its MEMORY key
        {{"gui screen transmit", "gui key 1"}, "MIC"},
        {{"gui pick 4"}, "VOICE"},   // from MIC
        {{"gui key 5"}, "VOX"},
        {{"gui screen selftest", "gui key 2", "gui key 2", "gui key 2"}, "none"},   // NEXT, to the crystal's step
        {{"gui key 1"}, "STATION"},
        {{"keys inject enc long", "gui pick 13", "gui tap x=440 y=186"}, "BY HAND: THE MODE BEING SENT"},   // SSTV
        {{"gui key 3", "gui key 5"}, "THE MODE OF A PICTURE THAT IS SENT"},                                 // PICTURES
        {{"gui close", "gui key 2"}, "PAINT ON ..."},
        {{"gui pick 1", "gui tap x=440 y=193"}, "TEXT"},
        {{"gui close", "gui key 4", "gui key 5"}, "THE MODE OF A PICTURE THAT IS SENT"},                    // SEND
    };
    for (unsigned i = 0; i < sizeof k_sheets / sizeof k_sheets[0]; i++) {
        for (int k = 0; k < 4 && k_sheets[i].line[k]; k++)
            run(k_sheets[i].line[k], 300);
        run("gui status", 0);
        char want[40];
        snprintf(want, sizeof want, "\"sheet\":\"%s\"", k_sheets[i].sheet);
        CHECK(has(want), "the sheet %s: %s", k_sheets[i].sheet, g_con);
    }
    CHECK(g_nest == GUI_NEST, "the screens' objects nest %d deep (\"%s\"), but GUI_NEST in gui.h is %d: the estimate of "
          "core 0's stack counts with it", g_nest, g_nest_at, GUI_NEST);
    simrx_stop();
}
