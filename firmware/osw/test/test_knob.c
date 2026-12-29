// The knob of the front: on 11 m it steps through the CB channels (set cb_knob), and while the display is touched it
// rests (set knob_quiet). The channels themselves, the knob and its push on simulated hardware, and what the display
// makes of them.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "bands.h"
#include "boards.h"
#include "gui.h"
#include "gui_host.h"
#include "mem.h"
#include "rx.h"
#include "sim.h"
#include "simrx.h"
#include "test.h"
#include "theme.h"

#define DETENT 4   // transitions of the encoder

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

static uint32_t dial(void) {
    return g_app.radio.vfo[g_app.radio.cur];
}

static void turn(int detents) {
    sim_turn(detents * DETENT);
    sim_run(20);
}

static void push(int ms) {   // the knob held so long, then the wait for a second push
    sim_button(KEY_ENC, true);
    sim_run((uint32_t)ms);
    sim_button(KEY_ENC, false);
    sim_run(400);
}

static void test_channels(void) {
    static const struct {
        int ch;
        uint32_t hz;
    } known[] = {{1, 26965000},  {3, 26985000},  {4, 27005000},  {9, 27065000},  {11, 27085000}, {19, 27185000},
                 {20, 27205000}, {22, 27225000}, {23, 27255000}, {24, 27235000}, {25, 27245000}, {26, 27265000},
                 {40, 27405000}, {41, 26565000}, {80, 26955000}};
    for (unsigned i = 0; i < sizeof known / sizeof known[0]; i++)
        CHECK(cb_channel_hz(known[i].ch) == known[i].hz && cb_channel(known[i].hz) == known[i].ch,
              "channel %d on %lu Hz (%lu)", known[i].ch, (unsigned long)known[i].hz,
              (unsigned long)cb_channel_hz(known[i].ch));
    bool apart = true, own = true;
    for (int a = 1; a <= CB_CHANNELS; a++)
        for (int b = 1; b <= CB_CHANNELS; b++)
            if (a != b) {
                int64_t d = (int64_t)cb_channel_hz(a) - (int64_t)cb_channel_hz(b);
                apart = apart && (d >= 10000 || d <= -10000);
            }
    for (int ch = 1; ch <= CB_CHANNELS; ch++)
        own = own && cb_channel(cb_channel_hz(ch)) == ch && cb_range(cb_channel_hz(ch));
    CHECK(apart && own && !cb_channel_hz(0) && !cb_channel_hz(81), "80 channels, 10 kHz apart and more");
    // 26.995, 27.045, 27.095, 27.145 and 27.195 MHz belong to model control
    CHECK(!cb_channel(26995000) && !cb_channel(27045000) && !cb_channel(27195000) && !cb_channel(27185010),
          "no channel between them");
    CHECK(!cb_range(26564999) && !cb_range(27405001) && cb_range(26960000), "from channel 41 to channel 40");
    CHECK(cb_step(27185000, 1) == 20 && cb_step(27185000, -1) == 18 && cb_step(27185000, 25) == 44, "by their numbers");
    CHECK(cb_step(26955000, 1) == 1 && cb_step(26965000, -1) == 80 && cb_step(27405000, 1) == 41 &&
              cb_step(26965000, -161) == 80 && cb_step(26965000, 160) == 1,
          "round from 80 to 1");
    CHECK(cb_step(27187000, 1) == 19 && cb_step(27187000, -1) == 19 && cb_step(27187000, 2) == 20 &&
              cb_step(27187000, 0) == 19,
          "from between two channels to the nearest one first");
    // one band, and with it one lock: from channel 41 to channel 40, in every region
    int b11 = bands_by_name("11m"), in = 0;
    for (int reg = 1; reg <= 3; reg++)
        for (int ch = 1; ch <= CB_CHANNELS; ch++)
            in += bands_find(reg, cb_channel_hz(ch)) == b11;
    CHECK(in == 3 * CB_CHANNELS && (bands_get(b11)->flags & BAND_F_CB), "all 80 lie in the band 11 m (%d)", in);
    CHECK(bands_find(1, 26564999) < 0 && bands_find(1, 27405001) < 0, "and nothing beside them");
    // the limits of the 10 m stage are computed from channel 41 on: below its first point a table only holds its end
    CHECK(g_brd->lim->band[OSW_BANK_10].f_mhz[0] < 26.571f, "the limits begin at channel 41: %.3f MHz",
          (double)g_brd->lim->band[OSW_BANK_10].f_mhz[0]);
}

static osw_mode mode(void) {
    return g_app.radio.mode;
}

static void test_cb_mode(void) {   // 11 m begins in FM, and the bands after it in SSB again
    run("freq 14.2M", 0);
    run("mode usb", 0);
    run("band 11m", 100);
    CHECK(dial() == 27185000 && mode() == MODE_FM, "from USB to 11 m: channel 19 in FM (%s)", mode_name(mode()));
    run("band 11m", 20);
    CHECK(mode() == MODE_FM, "11 m again: FM (%s)", mode_name(mode()));
    run("band 40m", 100);
    CHECK(mode() == MODE_LSB, "from there to 40 m: LSB (%s)", mode_name(mode()));
    run("freq 24.95M", 20);
    run("mode usb", 20);
    run("band up", 100);
    CHECK(dial() == 27185000 && mode() == MODE_FM, "a band up from 12 m: FM (%s)", mode_name(mode()));
    run("mode am", 20);
    run("band up", 100);
    CHECK(dial() == 28400000 && mode() == MODE_USB, "from AM on a channel to 10 m: USB (%s)", mode_name(mode()));
    run("mode fm", 20);
    run("band 20m", 100);
    CHECK(mode() == MODE_FM, "FM that was chosen on 10 m stays (%s)", mode_name(mode()));
    run("mode lsb", 20);
    run("band 40m", 100);
    run("channel 9", 100);
    CHECK(dial() == 27065000 && mode() == MODE_FM, "channel 9 from 40 m: FM (%s)", mode_name(mode()));
    run("mode usb", 20);
    run("channel 15", 100);
    CHECK(dial() == 27135000 && mode() == MODE_USB, "USB chosen on a channel stays on the next (%s)",
          mode_name(mode()));
    run("mode cw", 20);
    run("band 11m", 100);
    CHECK(mode() == MODE_CW, "CW stays on 11 m (%s)", mode_name(mode()));
    run("set cb_knob 0", 0);
    run("mode usb", 20);
    run("band 11m", 100);
    CHECK(mode() == MODE_USB, "without the channels 11 m is a band as every other (%s)", mode_name(mode()));
    run("mode fm", 20);
    run("band 20m", 100);
    CHECK(mode() == MODE_FM, "... and FM stays (%s)", mode_name(mode()));
    run("set cb_knob 1", 0);
}

static void test_cb_knob(void) {
    run("set knob_quiet 1", 0);
    run("mode fm", 0);
    run("band 11m", 100);
    CHECK(app_cb_knob() && dial() == 27185000, "11 m: channel 19, and the knob steps channels (%lu)",
          (unsigned long)dial());
    turn(1);
    CHECK(dial() == 27205000, "a detent: channel 20 (%lu)", (unsigned long)dial());
    turn(-3);
    CHECK(dial() == 27165000, "three back: channel 17, past 19 and 18 (%lu)", (unsigned long)dial());
    turn(-17);
    CHECK(dial() == 26955000, "on to channel 80 (%lu)", (unsigned long)dial());
    turn(1);
    CHECK(dial() == 26965000, "and back to channel 1 (%lu)", (unsigned long)dial());
    run("freq", 0);
    CHECK(has("\"channel\":1") && has("\"band\":\"11m\""), "the console: %s", g_con);
    run("channel 41", 20);
    CHECK(dial() == 26565000 && has("\"channel\":41") && has("\"band\":\"11m\""), "channel 41: %s", g_con);
    run("channel 81", 20);
    CHECK(dial() == 26565000 && has("\"ok\":false"), "no channel 81: %s", g_con);
    run("keys show", 0);
    CHECK(has("\"knob\":\"channel\""), "keys show: %s", g_con);

    // one lock for all 80: transmitting needs JP203 cut and the setting, receiving neither
    run("set board 25w", 0);
    run("set stages 15", 0);
    for (int k = 0; k < 4; k++) {
        bool cut = k & 1, on = k & 2;
        run(cut ? "sim jp203 cut" : "sim jp203 closed", 0);
        CHECK(has(cut ? "\"cut\":true" : "\"cut\":false"), "sim jp203: %s", g_con);
        run(on ? "set tx11 1" : "set tx11 0", 100);
        int open = 0;
        for (int ch = 1; ch <= CB_CHANNELS; ch++) {
            char l[32];
            snprintf(l, sizeof l, "channel %d", ch);
            run(l, 2);
            run("tx check", 0);
            open += has("\"allowed\":true");
            if (!open)
                CHECK(has(cut ? "not enabled" : "JP203"), "channel %d: %s", ch, g_con);
            CHECK(dial() == cb_channel_hz(ch), "channel %d is received", ch);
        }
        CHECK(open == (cut && on ? CB_CHANNELS : 0), "JP203 %s, tx11 %d: %d channels transmit",
              cut ? "cut" : "closed", on, open);
    }
    sim_set_jp203_cut(false);
    run("set tx11 0", 100);

    // its push: from the channels through the steps and back
    run("channel 19", 20);
    push(60);
    CHECK(!app_cb_knob() && g_app.radio.step_hz == 10, "a push: the frequency, step 10 Hz (%lu)",
          (unsigned long)g_app.radio.step_hz);
    turn(2);
    CHECK(dial() == 27185020, "the knob tunes (%lu)", (unsigned long)dial());
    push(60);
    push(60);
    push(60);
    CHECK(!app_cb_knob() && g_app.radio.step_hz == 10000, "then 100 Hz, 1 kHz, 10 kHz (%lu)",
          (unsigned long)g_app.radio.step_hz);
    push(60);
    CHECK(app_cb_knob(), "and the channels again");
    turn(1);
    CHECK(dial() == 27185000, "from beside a channel first onto it (%lu)", (unsigned long)dial());
    run("lock on", 0);
    turn(1);
    CHECK(dial() == 27185000, "the lock holds the channel (%lu)", (unsigned long)dial());
    run("lock off", 0);

    // everywhere else the knob tunes and its push steps as ever
    run("step 10", 0);
    run("freq 14.2M", 100);
    turn(1);
    CHECK(!app_cb_knob() && dial() == 14200010, "20 m: the frequency (%lu)", (unsigned long)dial());
    push(60);
    push(60);
    push(60);
    push(60);
    CHECK(g_app.radio.step_hz == 10 && g_app.set.cb_knob == 1, "20 m: the steps in turn, no channels (%lu)",
          (unsigned long)g_app.radio.step_hz);
}

static void test_cb_scan(void) {
    scan_view v;
    run("mode fm", 0);
    run("channel 78", 100);
    run("mem scan band", 0);   // the first stations from there: channels 9 and 14
    int t = 0;
    do {
        sim_run(20);
        scan_get(&v);
        t += 20;
    } while (v.kind != SCAN_OFF && !v.hold && t < 6000);
    int ch = cb_channel(v.hz);
    CHECK(v.hold && (ch == 9 || ch == 14) && v.steps == (uint32_t)ch + 2u && dial() == v.hz,
          "the scan goes through the channels, 79, 80, 1 and on: holds on channel %d after %lu of them", ch,
          (unsigned long)v.steps);
    turn(1);
    sim_run(100);
    CHECK(cb_channel(dial()) == ch + 1, "the knob goes on from there (channel %d)", cb_channel(dial()));
    scan_get(&v);
    CHECK(v.kind == SCAN_OFF, "... and ends the scan");
    run("set cb_knob 0", 0);
    run("mem scan band", 300);
    scan_get(&v);
    CHECK(v.kind == SCAN_BAND && v.hz % 10000 == 0, "without the channels by the mode's step (%lu Hz)",
          (unsigned long)v.hz);
    run("mem stop", 0);
    run("freq 26.5M", 100);
    run("mem scan band", 0);
    CHECK(has("\"ok\":false"), "... and only in the band: %s", g_con);
    run("channel 60", 100);
    run("set cb_knob 1", 0);

    // the bands' keys: from any channel 11 m is the band the dial is in
    run("band up", 100);
    CHECK(dial() == 28400000, "a band up from channel 60: 10 m (%lu)", (unsigned long)dial());
    run("channel 60", 100);
    run("band down", 100);
    CHECK(dial() == 24950000, "a band down: 12 m (%lu)", (unsigned long)dial());
}

static void test_cb_screen(void) {
    run("mode fm", 0);
    run("channel 19", 400);
    run("gui status", 0);
    CHECK(has("\"frequency\":\"1927.185\""), "the channel large, its frequency after it: %s", g_con);
    CHECK(gui_host_fb()[64 * GUI_W + 7] == RGB565(K_ON_BG), "the box CH is lit (0x%04X)",
          gui_host_fb()[64 * GUI_W + 7]);
    run("gui tap x=80 y=50", 300);
    run("gui status", 0);
    CHECK(!app_cb_knob() && has("\"frequency\":\"27.185.000\""), "a tap on the channel: the frequency: %s", g_con);
    CHECK(gui_host_fb()[64 * GUI_W + 7] == RGB565(K_PANEL2), "the box CH is dark (0x%04X)",
          gui_host_fb()[64 * GUI_W + 7]);
    run("gui tap x=16 y=64", 300);
    CHECK(app_cb_knob(), "a tap on the box CH: the channels again");
    run("gui tap x=340 y=200", 300);   // 10 kHz up is 27.195 MHz, where no channel is
    CHECK(cb_channel(dial()) == 19 || cb_channel(dial()) == 20, "a tap in the waterfall finds a channel (%lu)",
          (unsigned long)dial());
    run("gui tap x=140 y=200", 300);
    CHECK(cb_channel(dial()) != 0, "and another (%lu)", (unsigned long)dial());
    run("freq 27.1901M", 300);
    run("gui status", 0);
    CHECK(has("\"frequency\":\"27.190.100\""), "between two channels the frequency: %s", g_con);
    run("channel 60", 300);
    run("gui status", 0);
    CHECK(has("\"frequency\":\"6026.755\""), "channel 60: %s", g_con);
    run("gui screen transmit", 300);
    run("gui status", 0);
    CHECK(has("\"frequency\":\"6026.755\"") && has("JP203"), "the transmit screen: %s", g_con);
    run("gui screen receive", 300);
    run("freq 14.2M", 300);
    run("gui tap x=16 y=64", 300);   // where the box CH is on 11 m
    CHECK(g_app.set.cb_knob == 1, "on 20 m there is no box CH to tap");
}

static void test_quiet(void) {
    run("step 100", 0);
    run("freq 14.2M", 700);
    turn(1);
    CHECK(dial() == 14200100, "nobody touches the display: the knob tunes (%lu)", (unsigned long)dial());
    run("gui touch x=240 y=10", 100);   // the status line, where a touch does nothing
    CHECK(app_knob_quiet() && !app_knob_ignored(), "touched: the knob rests");
    turn(3);
    CHECK(dial() == 14200100 && app_knob_ignored(), "a turn does nothing (%lu)", (unsigned long)dial());
    run("keys show", 0);
    CHECK(has("\"quiet\":true"), "keys show: %s", g_con);
    push(60);
    CHECK(g_app.radio.step_hz == 100, "nor does a push (step %lu)", (unsigned long)g_app.radio.step_hz);
    push(900);
    CHECK(!strstr(run("gui status", 0), "\"sheet\":\"MENU\""), "nor a long one: %s", g_con);
    run("gui touch up", 300);
    turn(1);
    CHECK(dial() == 14200100, "0.3 s after the touch it still rests (%lu)", (unsigned long)dial());
    sim_run(400);
    CHECK(!app_knob_quiet(), "0.7 s after it no more");
    turn(1);
    CHECK(dial() == 14200200, "the knob tunes, and what it ignored does not come after (%lu)", (unsigned long)dial());
    sim_run(1100);
    CHECK(!app_knob_ignored(), "the note on the display is gone");

    // the two buttons are no part of it, and a push held when the touch ends stays ignored
    run("gui touch x=240 y=10", 100);
    sim_button(KEY_BTN2, true);   // the next filter
    sim_run(60);
    sim_button(KEY_BTN2, false);
    uint16_t w = g_rx.width_hz[g_app.radio.mode];
    sim_run(100);
    CHECK(g_rx.width_hz[g_app.radio.mode] != w || w != 2700, "button 2 works while the display is touched (%u Hz)", w);
    sim_button(KEY_ENC, true);
    sim_run(60);
    run("gui touch up", 900);
    sim_button(KEY_ENC, false);
    sim_run(400);
    CHECK(g_app.radio.step_hz == 100 && !strstr(run("gui status", 0), "\"sheet\":\"MENU\""),
          "a push that began then does nothing to its end: %s", g_con);

    // a PTT on the knob: held it goes on, and it always ends
    run("keys map enc short ptt_hold", 0);
    sim_button(KEY_ENC, true);
    sim_run(100);
    CHECK(app_transmitting(), "the PTT on the knob transmits");
    run("gui touch x=240 y=10", 200);
    CHECK(app_transmitting(), "a touch does not end it");
    sim_button(KEY_ENC, false);
    sim_run(300);
    CHECK(!app_transmitting(), "letting go ends it, while the display is touched");
    sim_button(KEY_ENC, true);
    sim_run(200);
    CHECK(!app_transmitting(), "a push while it is touched does not transmit");
    sim_button(KEY_ENC, false);
    run("gui touch up", 700);
    run("keys map enc short ptt_toggle", 0);
    push(60);
    CHECK(app_transmitting(), "a push starts it");
    run("gui touch x=240 y=10", 200);
    push(60);
    CHECK(!app_transmitting(), "another one ends it, while the display is touched too");
    run("gui touch up", 700);
    run("keys defaults", 0);

    // a panel that is stuck, or something that lies on it, does not hold the knob for ever
    run("gui touch x=240 y=10", 9000);
    uint32_t f = dial();
    turn(1);
    CHECK(dial() == f, "touched for 9 s: it rests (%lu)", (unsigned long)dial());
    sim_run(1200);
    turn(1);
    CHECK(dial() == f + 100, "for more than 10 s: that is no finger (%lu)", (unsigned long)dial());
    run("gui touch up", 100);
    turn(1);
    CHECK(dial() == f + 200, "and letting go changes nothing (%lu)", (unsigned long)dial());

    run("set knob_quiet 0", 700);
    run("gui touch x=240 y=10", 100);
    turn(1);
    CHECK(dial() == f + 300, "set knob_quiet 0: it always works (%lu)", (unsigned long)dial());
    run("gui touch up", 700);
    run("set knob_quiet 1", 0);
}

void test_knob(void) {
    test_channels();
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    simrx_start(true);
    run("rx status", 300);
    test_cb_mode();
    test_cb_knob();
    test_cb_scan();
    test_cb_screen();
    test_quiet();
}
