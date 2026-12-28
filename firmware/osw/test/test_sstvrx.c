// SSTV in the radio, on the simulated board and band: the screen from the menu, the band's image frequency, a picture
// of Q1TV (simband.c) through the whole receiver onto the display, with the dial turned meanwhile, a picture on 80 m in
// the lower sideband, one taken by hand in its middle, STOP; the receiver's settings meanwhile and afterwards. With
// OSW_SHOT_DIR set, the screens are written there.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "gui_host.h"
#include "gui_kit.h"
#include "rx.h"
#include "sim.h"
#include "simband.h"
#include "simrx.h"
#include "sstvrx.h"
#include "test.h"

static char g_con[8192];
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

static void shot(const char *name) {
    const char *dir = getenv("OSW_SHOT_DIR");
    if (!dir)
        return;
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    lv_refr_now(NULL);
    CHECK(gui_host_png(path), "screenshot %s", path);
}

// The mean difference of the colours [of 255] between lines a to b of the picture received and the sent one's from
// line a + from on
static float error(int a, int b, int from) {
    double e = 0.0;
    for (int i = a * SSTV_W; i < b * SSTV_W; i++) {
        uint16_t p = g_ref[i + from * SSTV_W], q = gk_pool[i];
        e += abs((p >> 11) - (q >> 11)) * (255.0 / 31.0) + abs((p >> 5 & 63) - (q >> 5 & 63)) * (255.0 / 63.0) +
             abs((p & 31) - (q & 31)) * (255.0 / 31.0);
    }
    return (float)(e / (3.0 * (double)((b - a) * SSTV_W)));
}

static bool wait_for(int state, int line, int seconds) {   // until the decoder is there
    sstvrx_status s;
    for (int i = 0; i < seconds * 10; i++) {
        sstvrx_get(&s);
        if (s.state == state && s.line >= line)
            return true;
        sim_run(100);
    }
    return false;
}

void test_sstvrx(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    cons_exec(&g_app.con, "events on");
    app_set_utc_ms(1798036327000LL);
    simrx_start(true);
    run("freq 14.2M", 0);
    run("rx nr 2", 0);
    run("rx anf on", 0);
    run("rx filter 1800", 0);
    run("mode cw", 300);

    // the menu's last entry; USB instead of CW, the dial stays; no noise reduction, no notch, 2.7 kHz
    run("keys inject enc long", 300);
    run("gui pick 13", 400);
    run("gui status", 0);
    CHECK(has("\"screen\":\"sstv\"") && has("\"state\":\"listening\"") && has("SSTV stations meet on 14.230 MHz"),
          "MENU, SSTV: %s", g_con);
    CHECK(g_app.radio.mode == MODE_USB && g_app.radio.vfo[0] == 14200000u, "in USB on the same dial (%s, %lu)",
          mode_name(g_app.radio.mode), (unsigned long)g_app.radio.vfo[0]);
    const rxd_config *c = &g_rx.dsp.cfg;
    CHECK(c->nr == 0 && !c->anf && c->hi_hz - c->lo_hz == 2700.0f,
          "the receiver while the decoder runs: noise reduction %d, notch %d, %.0f Hz", c->nr, c->anf,
          (double)(c->hi_hz - c->lo_hz));
    shot("gui-sstv-waiting.png");

    // the button with the band's frequency; Q1TV begins there after 6 s with a Robot 36
    run("gui tap x=362 y=186", 300);
    CHECK(g_app.radio.vfo[0] == 14230000u && g_app.radio.mode == MODE_USB, "the image frequency of 20 m (%lu)",
          (unsigned long)g_app.radio.vfo[0]);
    CHECK(wait_for(SSTV_PICTURE, 60, 25), "a picture begins: %s", run("sstv status", 0));
    CHECK(simband_sstv(NULL) == SSTV_R36, "Q1TV sends in Robot 36");
    run("freq 14.23006M", 3000);   // 60 Hz up in the middle: the tones come 60 Hz lower
    sstvrx_status s;
    sstvrx_get(&s);
    CHECK(s.state == SSTV_PICTURE && NEAR(s.off_hz, -60.0, 3.0), "the dial 60 Hz up: the signal %.1f Hz off",
          (double)s.off_hz);
    run("gui status", 0);
    CHECK(has("\"mode\":\"Robot 36\"") && has("\"hand\":\"STOP\"") && has(" of 240\""), "the screen meanwhile: %s",
          g_con);
    shot("gui-sstv.png");
    g_con_n = 0;
    CHECK(wait_for(SSTV_DONE, 240, 30), "the picture is complete: %s", run("sstv status", 0));
    simband_sstv_picture(0, g_ref);
    sstvrx_get(&s);
    float e = error(0, 150, 0);   // without the fine lines below, which Robot 36 cannot show
    printf("  a picture of the simulated station, %.0f dB: off by %.1f of 255, their clock %.0f ppm\n",
           (double)s.snr_db, (double)e, (double)s.ppm);
    CHECK(e < 10.0f && s.snr_db > 15.0f && NEAR(s.ppm, -31.0, 3.0), "off by %.1f of 255 at %.1f dB, clock %.1f ppm",
          (double)e, (double)s.snr_db, (double)s.ppm);
    sim_run(300);
    lv_refr_now(NULL);
    int differ = 0;
    for (int y = 0; y < KEYS_Y - 21; y++)
        for (int x = 0; x < SSTV_W; x++)
            differ += gui_host_fb()[(21 + y) * GUI_W + x] != gk_pool[y * SSTV_W + x];
    CHECK(differ == 0, "the display shows the picture (%d pixels differ)", differ);

    // Scottie 1 comes next: the screen left and opened again in its middle, then started by hand
    run("gui screen receive", 300);
    CHECK(c->nr == 2 && c->anf && c->hi_hz - c->lo_hz == 1800.0f,
          "the receiver as before once the screen is left: noise reduction %d, notch %d, %.0f Hz", c->nr, c->anf,
          (double)(c->hi_hz - c->lo_hz));
    run("sstv rx scottie1", 0);
    CHECK(has("the SSTV screen is not shown"), "sstv rx without the screen: %s", g_con);
    for (int i = 0; i < 100 && simband_sstv(NULL) < 0; i++)
        sim_run(100);
    CHECK(simband_sstv(NULL) == SSTV_S1, "Q1TV sends in Scottie 1");
    sim_run(9000);
    run("gui screen sstv", 300);
    run("gui tap x=440 y=186", 300);
    run("gui pick 3", 200);
    run("gui status", 0);
    CHECK(has("looking for the lines") && has("\"sheet\":\"none\""), "BY HAND, Scottie 1: %s", g_con);
    CHECK(wait_for(SSTV_PICTURE, 40, 25), "its lines are found: %s", run("sstv status", 0));
    simband_sstv_picture(1, g_ref);
    int from = 0;
    float best = 99.0f;
    for (int f = 10; f < 40; f++)
        if (error(5, 35, f) < best) {
            best = error(5, 35, f);
            from = f;
        }
    CHECK(best < 9.0f, "by hand: from line %d on, off by %.1f", from, (double)best);
    run("gui tap x=440 y=186", 200);   // STOP
    run("gui status", 0);
    CHECK(has("\"state\":\"stopped\"") && has("stopped in line ") && has("\"hand\":\"BY HAND\""), "STOP: %s", g_con);
    shot("gui-sstv-stopped.png");

    // 80 m, the lower sideband: the station goes on with its Scottie 1 there; a new one from its start on
    run("band 80m", 100);
    run("sstv tune", 100);
    CHECK(g_app.radio.vfo[0] == 3735000u && g_app.radio.mode == MODE_LSB, "sstv tune on 80 m: %s", g_con);
    run("sstv rx scottie1", 0);
    CHECK(wait_for(SSTV_PICTURE, 20, 20), "by hand in the lower sideband: %s", run("sstv status", 0));
    run("freq 3.73505M", 3000);
    sstvrx_get(&s);
    CHECK(s.state == SSTV_PICTURE && NEAR(s.off_hz, 50.0, 4.0), "the dial 50 Hz up: the signal %.1f Hz off",
          (double)s.off_hz);
    run("freq 14.23M", 500);
    sstvrx_get(&s);
    CHECK(s.state == SSTV_LISTEN && s.stopped, "another band ends the picture");
    simrx_stop();
}
