// SSTV pictures sent, on the simulated board: why the radio refuses; the test card in Robot 36 through the transmit
// chain, the PWM and the Si5351 to the antenna, where Q1TV (simband.c) takes it with a receiver of its own and sends it
// back, onto the display and into the flash; STOP, the PTT, a bad antenna and another screen in the middle of a
// picture; a painting that is kept or put away meanwhile; a kept and a received one; the console's sstv tx; the 5 W
// board. With OSW_SHOT_DIR set, the screens are written there.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "gui_host.h"
#include "gui_kit.h"
#include "pics.h"
#include "sim.h"
#include "simband.h"
#include "simrx.h"
#include "sstvrx.h"
#include "sstvtx.h"
#include "test.h"

static char g_con[16384];
static size_t g_con_n;
static uint16_t g_ref[SSTV_W * SSTV_H];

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

static const char *status(void) {
    return run("gui status", 0);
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

static float error(const uint16_t *a, const uint16_t *b, int y0, int y1) {   // the mean difference, of 255
    double e = 0.0;
    for (int i = y0 * SSTV_W; i < y1 * SSTV_W; i++) {
        uint16_t p = a[i], q = b[i];
        e += abs((p >> 11) - (q >> 11)) * (255.0 / 31.0) + abs((p >> 5 & 63) - (q >> 5 & 63)) * (255.0 / 63.0) +
             abs((p & 31) - (q & 31)) * (255.0 / 31.0);
    }
    return (float)(e / (3.0 * (double)((y1 - y0) * SSTV_W)));
}

static int worst_red(const uint16_t *a, const uint16_t *b, int y) {   // in the last 40 pixels of a line, of 31
    int w = 0;
    for (int i = y * SSTV_W + SSTV_W - 40; i < (y + 1) * SSTV_W; i++) {
        int d = abs((a[i] >> 11) - (b[i] >> 11));
        w = d > w ? d : w;
    }
    return w;
}

static bool sending(void) {
    sstvtx_status s;
    sstvtx_get(&s);
    return s.busy;
}

static bool on_line(int line, int ms) {   // until this line is on the air
    sstvtx_status s;
    for (int i = 0; i < ms; i += 10) {
        sstvtx_get(&s);
        if (s.on && s.line >= line)
            return true;
        sim_run(10);
    }
    return false;
}

static bool ended(int ms) {
    for (int i = 0; i < ms && sending(); i += 10)
        sim_run(10);
    return !sending();
}

static bool at_rest(int ms) {   // nothing on its way into the flash
    for (int i = 0; i < ms; i += 20) {
        sim_run(20);
        if (!pics_busy() && i > 100)
            return true;
    }
    return false;
}

static void stroke(int x0, int y0, int x1, int y1) {
    char t[48];
    for (int i = 0; i <= 5; i++) {
        snprintf(t, sizeof t, "gui touch x=%d y=%d", x0 + (x1 - x0) * i / 5, y0 + (y1 - y0) * i / 5);
        run(t, 20);
    }
    run("gui touch up", 40);
}

static void radio(osw_board_id board) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_board(board);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    cons_exec(&g_app.con, "events on");
    app_set_utc_ms(1798036327000LL);
    run(board == BOARD_5W ? "set board 5w" : "set board 25w", 0);
    run("set stages 15", 0);
    run("set sstv_mode 4", 0);
    run("freq 14.23M", 300);
}

static void refusals(void) {
    run("sstv tx", 0);
    CHECK(has("the SSTV screen is not shown"), "sstv tx without the screen: %s", g_con);
    run("gui screen sstv", 300);
    run("sstv tx", 0);
    CHECK(has("set your callsign first"), "without a callsign: %s", g_con);
    run("gui key 4", 300);
    CHECK(strstr(status(), "\"sheet\":\"SEND ...\""), "SEND with nothing in memory asks what: %s", g_con);
    run("gui pick 1", 100);
    run("gui key 4", 700);
    CHECK(strstr(status(), "\"view\":\"send\"") && has("\"hint\":\"set your callsign first (set callsign).\"") &&
              has("\"text\":\"not now\"") && !has("Not sent"),
          "the test card in the sending view; a double tap does not start it: %s", g_con);
    run("gui key 4", 100);
    CHECK(strstr(status(), "Not sent: set your callsign first (set callsign).") && !sending(), "SEND: %s", g_con);
    run("set callsign Q2OSW", 0);
    run("set locator FN42", 0);
    run("mode cw", 100);
    CHECK(strstr(status(), "\"hint\":\"SSTV is sent in USB or LSB.\""), "in CW: %s", g_con);
    run("mode usb", 0);
    run("set tx_timeout 100", 0);
    run("set sstv_mode 0", 100);
    CHECK(strstr(status(), "\"hint\":\"tx_timeout is too short for Martin 1: 117 s at least.\"") &&
              has("\"mode\":\"Martin 1\",\"left\":\"1:55\""), "a time limit of 100 s: %s", g_con);
    run("set sstv_mode 4", 100);
    CHECK(strstr(status(), "\"text\":\"ready\"") && has("\"left\":\"0:37\"") && has("\"on\":\"14.230 USB\"") &&
              has("\"power\":\"10 W\"") && has("\"button\":\"START\""), "Robot 36 fits into it: %s", g_con);
    run("set stages 1", 100);
    CHECK(strstr(status(), "\"text\":\"not now\"") && has("\"hint\":\"the stage of this band is not fitted.\""),
          "without the stage of 20 m: %s", g_con);
    run("set stages 15", 100);
    shot("gui-sstv-send.png");
}

static void there_and_back(void) {   // the test card, by the button START
    run("gui tap x=400 y=138", 100);
    CHECK(on_line(0, 2000), "on the air: %s", status());
    memcpy(g_ref, gk_pool, sizeof g_ref);
    float lo = 1e9f, hi = 0.0f;
    int ms = 0;
    sstvtx_status s;
    for (sstvtx_get(&s); s.busy && ms < 60000; sstvtx_get(&s), ms++) {
        sim_tx_state t;
        sim_tx_get(&t);
        if (s.line >= 0 && s.line < 170) {   // the finest lines below lose some in the 2.4 kHz of the filter
            lo = fminf(lo, t.fwd_w);
            hi = fmaxf(hi, t.fwd_w);
        }
        if (ms == 15000) {
            CHECK(strstr(status(), "\"text\":\"on the air: line ") && has("\"button\":\"STOP\"") &&
                      has("\"swr\":\"1.0\""), "the view meanwhile: %s", g_con);
            shot("gui-sstv-sending.png");
            run("gui key 2", 100);
            CHECK(strstr(status(), "The picture is on the air") && has("\"view\":\"send\""), "no painting: %s", g_con);
        }
        if (ms == 15100)
            g_con_n = 0;
        sim_run(1);
    }
    CHECK(!s.busy && s.sent == 1 && !s.why && NEAR(ms, 36000, 400), "a whole Robot 36: %d ms after its header (%s)", ms,
          s.why ? s.why : "-");
    CHECK(lo > 8.5f && hi < 11.0f, "its envelope is steady: %.2f to %.2f W", (double)lo, (double)hi);
    CHECK(has("\"event\":\"sstv\",\"data\":{\"state\":\"sent\",\"mode\":\"robot36\"}"), "the event: %s", g_con);
    sim_run(200);
    CHECK(strstr(status(), "\"view\":\"receive\"") && has("\"state\":\"listening\"") && has("The picture is out."),
          "the radio receives again: %s", g_con);

    uint32_t n;
    static uint16_t heard[SSTV_W * SSTV_H];
    const uint16_t *h = simband_sstv_heard(&n);
    CHECK(h && n == 1, "Q1TV has the picture (%u)", (unsigned)n);
    if (!h)
        return;
    memcpy(heard, h, sizeof heard);
    float e = error(g_ref, heard, 0, 170), last = error(g_ref, heard, 236, 240);
    printf("  a picture through the transmitter into another receiver: off by %.1f of 255\n", (double)e);
    CHECK(e < 5.0f && last < 5.0f, "the callsign, the colours, the last lines: off by %.1f and %.1f of 255", (double)e,
          (double)last);

    // four seconds later it comes back, with their call
    sstvrx_status r;
    for (int i = 0; i < 500; i++) {
        sstvrx_get(&r);
        if (r.state == SSTV_DONE)
            break;
        sim_run(100);
    }
    CHECK(r.state == SSTV_DONE && r.id == SSTV_R36, "it comes back in the same mode: %s", run("sstv status", 0));
    CHECK(error(heard, gk_pool, 16, 170) < 8.0f && error(heard, gk_pool, 0, 16) > 10.0f,
          "off by %.1f of 255, the top lines are theirs (%.1f)", (double)error(heard, gk_pool, 16, 170),
          (double)error(heard, gk_pool, 0, 16));
    CHECK(at_rest(5000) && pics_get(0) && pics_get(0)->kind == PICS_RX, "it is kept: %s", run("sstv list", 0));
}

static void painted(void) {
    // a painting with a text that still floats: SEND puts it down; KEEP waits for the end of the transmission
    run("gui key 2", 200);
    run("gui pick 2", 300);   // white
    CHECK(strstr(status(), "\"view\":\"paint\""), "PAINT on white: %s", g_con);
    stroke(30, 80, 280, 220);
    run("gui tap x=440 y=193", 300);
    run("gui pick 31", 100);
    run("gui pick 40", 300);
    run("gui key 4", 700);
    CHECK(strstr(status(), "\"view\":\"send\"") && g_pic.i.kind == PICS_PAINTED, "SEND shows the painting: %s", g_con);
    run("gui key 4", 0);
    CHECK(on_line(3, 3000), "on the air: %s", status());
    memcpy(g_ref, gk_pool, sizeof g_ref);
    run("gui key 3", 300);
    run("gui tap x=400 y=140", 1500);
    CHECK(sending() && !pics_get(1), "PICTURES, KEEP IT while it is on the air: nothing goes into the flash");
    run("gui key 4", 100);
    CHECK(ended(200) && strstr(status(), "\"note\":\"Stopped.\""), "SEND stops it from there too: %s", g_con);
    CHECK(at_rest(5000) && pics_get(1) && !memcmp(pics_pixels(1), g_ref, PICS_BYTES), "then it is kept as it was sent");
    sim_run(500);
    CHECK(strstr(status(), "\"view\":\"pictures\"") && !sstvrx_dsp(), "the painting stays in memory: %s", g_con);
    uint32_t n;
    simband_sstv_heard(&n);
    CHECK(n == 1, "Q1TV sends no half picture back (%u)", (unsigned)n);

    // another screen in the middle of a picture, with a painting that is in no place
    run("gui key 2", 200);
    CHECK(strstr(status(), "\"view\":\"paint\""), "PAINT goes on with it: %s", g_con);
    stroke(30, 220, 280, 80);
    run("gui key 4", 700);
    run("gui key 4", 0);
    CHECK(on_line(3, 3000), "on the air again: %s", status());
    memcpy(g_ref, gk_pool, sizeof g_ref);
    run("gui screen receive", 1);
    CHECK(strstr(status(), "\"screen\":\"sstv\"") && sending(), "another screen waits for its end: %s", g_con);
    CHECK(ended(100) && g_app.txg.state == TXS_RX, "the transmission ends");
    CHECK(at_rest(6000) && strstr(status(), "\"screen\":\"receive\"") && pics_get(PICS_DRAFT) &&
              !memcmp(pics_pixels(PICS_DRAFT), g_ref, PICS_BYTES), "the painting is in the flash, then the screen: %s",
          g_con);
}

static void ended_early(void) {
    run("gui screen sstv", 300);
    run("gui key 4", 300);
    run("gui pick 1", 700);
    CHECK(strstr(status(), "\"view\":\"send\"") && !memcmp(gk_pool, g_ref, PICS_BYTES), "SEND, my painting: %s", g_con);
    run("gui key 4", 0);
    CHECK(on_line(3, 3000), "on the air: %s", status());
    sim_set_ptt(true);
    sim_run(300);
    CHECK(!sending() && g_app.txg.src == TXSRC_PTT && g_app.txg.state == TXS_ON && strstr(status(), "took over"),
          "the PTT takes over: %s", g_con);
    run("gui key 4", 100);
    CHECK(strstr(status(), "transmitter busy") && !sending(), "SEND during the PTT's transmission: %s", g_con);
    sim_set_ptt(false);
    sim_run(200);

    run("gui key 4", 0);
    CHECK(on_line(3, 3000), "on the air: %s", status());
    sim_set_antenna(99.0f);
    CHECK(ended(500), "without an antenna it ends");
    sim_run(50);
    sstvtx_status s;
    sstvtx_get(&s);
    CHECK(s.why && strstr(s.why, "SWR") && strstr(status(), "The picture ended early: ") && has("\"view\":\"send\""),
          "and says why (%s): %s", s.why ? s.why : "-", g_con);
    sim_set_antenna(1.0f);
    run("tx clear", 300);

    // RECEIVE ends it as well, and receives
    run("gui key 4", 0);
    CHECK(on_line(0, 3000), "on the air: %s", status());
    run("gui key 1", 300);
    CHECK(!sending() && strstr(status(), "\"view\":\"receive\"") && has("\"state\":\"listening\""), "RECEIVE: %s", g_con);
    run("sstv list", 0);
    CHECK(has("\"n\":9,\"kind\":\"painted\""), "the painting is still there: %s", g_con);
}

static void others(void) {   // a kept picture, from the screen and from the console; a received one
    run("sstv tx 5 mode=martin2", 0);
    CHECK(has("no picture there") && g_app.set.sstv_mode == SSTV_R36, "sstv tx 5, the mode stays: %s", g_con);
    run("sstv tx 1", 0);
    CHECK(has("the painting is in no place yet"), "sstv tx 1 with a painting that would be lost: %s", g_con);
    run("sstv delete 9", 300);
    run("sstv tx 1 mode=scottie2", 0);
    CHECK(has("\"mode\":\"scottie2\",\"w\":10.0,\"f_hz\":14230000,\"s\":72"), "sstv tx 1: %s", g_con);
    CHECK(on_line(2, 3000) && strstr(status(), "\"view\":\"send\"") && has("\"mode\":\"Scottie 2\""), "on the air: %s",
          g_con);
    CHECK(!memcmp(&gk_pool[SSTV_W * 16], &pics_pixels(0)[SSTV_W * 16], PICS_BYTES - SSTV_W * 32u) &&
              memcmp(gk_pool, pics_pixels(0), SSTV_W * 32u), "the kept picture under our own callsign");
    run("sstv status", 0);
    CHECK(has("\"tx\":{\"on_air\":true,\"mode\":\"scottie2\",\"line\":"), "sstv status: %s", g_con);
    run("sstv tx 2", 0);
    CHECK(has("a picture is on the air already"), "another one meanwhile: %s", g_con);
    run("sstv stop", 100);
    run("sstv status", 0);
    CHECK(!sending() && has("\"why\":\"sstv stop\""), "sstv stop: %s", g_con);
    run("gui key 3", 300);
    run("gui tap x=160 y=60", 300);   // the second place
    CHECK(strstr(status(), "\"view\":\"picture\",\"n\":2"), "picture 2: %s", g_con);
    run("gui key 4", 800);
    CHECK(strstr(status(), "\"view\":\"send\"") && error(gk_pool, pics_pixels(1), 16, 256) == 0.0f,
          "SEND there takes it: %s", g_con);
    run("gui key 1", 300);

    // the picture of Q1TV that is coming in: not while it is received, then it is sent back
    run("sstv rx robot36", 0);
    run("sstv tx", 0);
    CHECK(has("there is no picture in memory"), "nothing received yet: %s", g_con);
    sstvrx_status r;
    for (int i = 0; i < 400; i++) {
        sstvrx_get(&r);
        if (r.state == SSTV_PICTURE && r.line >= 12)
            break;
        sim_run(100);
    }
    run("sstv tx", 0);
    CHECK(has("a picture is being received"), "while one is being received: %s", g_con);
    run("gui key 4", 300);
    run("gui pick 1", 300);
    CHECK(strstr(status(), "\"view\":\"receive\"") && has("A picture is being received"), "SEND meanwhile: %s", g_con);
    run("sstv rx stop", 300);
    run("gui key 4", 300);
    run("gui pick 1", 0);
    CHECK(at_rest(6000) && strstr(status(), "\"view\":\"send\"") && has("\"text\":\"ready\""), "the received one: %s",
          g_con);
}

void test_sstvtx(void) {
    radio(BOARD_25W);
    simrx_start(true);
    refusals();
    there_and_back();
    painted();
    ended_early();
    others();
    simrx_stop();

    radio(BOARD_5W);
    simrx_start(true);
    run("set callsign Q2OSW", 0);
    run("set sstv_mode 1", 0);
    run("gui screen sstv", 300);
    run("gui key 4", 300);
    run("gui pick 1", 800);
    CHECK(strstr(status(), "\"power\":\"2.0 W\""), "the 5 W board: %s", g_con);
    run("gui key 4", 0);
    CHECK(on_line(5, 3000), "on the air: %s", status());
    sim_tx_state t;
    sim_tx_get(&t);
    CHECK(NEAR(t.fwd_w, 2.0, 0.2), "with its 2 W (%.2f)", (double)t.fwd_w);
    memcpy(g_ref, gk_pool, sizeof g_ref);
    CHECK(ended(60000), "to its end");
    sim_run(50);
    const uint16_t *h = simband_sstv_heard(NULL);   // red is the last colour of a line in Martin 2
    CHECK(h && error(g_ref, h, 0, 170) < 4.0f && worst_red(g_ref, h, 255) <= 2,
          "whole up to the last pixel: off by %.1f, the end of the last line by %d of 31",
          h ? (double)error(g_ref, h, 0, 170) : -1.0, h ? worst_red(g_ref, h, 255) : -1);
    run("sstv tx 9", 0);
    CHECK(has("no picture there"), "the test card needed no place: %s", g_con);
    run("gui screen receive", 300);
    CHECK(!sending() && strstr(status(), "\"screen\":\"receive\""), "and off: %s", g_con);
    simrx_stop();
}
