// The radio in the browser (web/sim): the firmware on simulated devices, the receiver on the invented band of
// simband.c, the display in a frame buffer. The page calls web_step with the time that passed, draws the frame
// that web_rgba returns, and hands over mouse, wheel, keys and console lines. Built with Emscripten
// (CMakeLists.txt, OSW_WEB).
// SPDX-License-Identifier: MIT
#include <emscripten.h>
#include <stdint.h>
#include <string.h>

#include "app.h"
#include "gui.h"
#include "gui_host.h"
#include "sim.h"
#include "simrx.h"

static uint8_t g_rgba[GUI_W * GUI_H * 4];
static char g_out[32768];   // console output that the page has not fetched yet
static int g_out_n;
static char g_line[CONS_LINE_MAX + 1];
static uint32_t g_frames_drawn = 0xFFFFFFFFu;

static void con_sink(const char *s, size_t n) {
    if (g_out_n + (int)n > (int)sizeof g_out)
        g_out_n = 0;   // the page fell behind: start over
    memcpy(g_out + g_out_n, s, n);
    g_out_n += (int)n;
}

// Start: unix_ms is the page's clock (UTC), so that FT8 keeps its slots.
EMSCRIPTEN_KEEPALIVE void web_init(double unix_ms) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    g_app.con.echo = false;
    app_set_utc_ms((int64_t)unix_ms);
    simrx_start(true);
    sim_run(20);
}

// The page's clock (UTC) again: the browser stops the frames of a hidden page, and with them the radio's time.
EMSCRIPTEN_KEEPALIVE void web_utc(double unix_ms) {
    app_set_utc_ms((int64_t)unix_ms);
}

// Let ms milliseconds pass (at most 200 at a time).
EMSCRIPTEN_KEEPALIVE void web_step(int ms) {
    sim_run((uint32_t)(ms < 0 ? 0 : ms > 200 ? 200 : ms));
}

// The frame as RGBA, or 0 if nothing changed since the last call.
EMSCRIPTEN_KEEPALIVE uint8_t *web_rgba(void) {
    if (gui_plat_frames() == g_frames_drawn)
        return 0;
    g_frames_drawn = gui_plat_frames();
    gui_host_rgba(g_rgba);
    return g_rgba;
}

EMSCRIPTEN_KEEPALIVE void web_touch(int x, int y, int down) {
    gui_plat_touch(x, y, down != 0);
}

// The wheel as the encoder: detents, positive clockwise (up in frequency).
EMSCRIPTEN_KEEPALIVE void web_wheel(int detents) {
    sim_turn(detents * 4);
}

// The buttons: 0 BTN1, 1 BTN2, 2 the encoder's push.
EMSCRIPTEN_KEEPALIVE void web_button(int ctrl, int down) {
    sim_button(ctrl, down != 0);
}

// A console line: the page writes it into web_line_buf (UTF-8), then calls web_line with its length.
EMSCRIPTEN_KEEPALIVE char *web_line_buf(void) {
    return g_line;
}

EMSCRIPTEN_KEEPALIVE void web_line(int n) {
    g_line[n < 0 ? 0 : n > CONS_LINE_MAX ? CONS_LINE_MAX : n] = '\0';
    cons_exec(&g_app.con, g_line);
}

// Console output: web_out points at it, web_out_len is its length; web_out_clear when the page has it.
EMSCRIPTEN_KEEPALIVE char *web_out(void) {
    return g_out;
}

EMSCRIPTEN_KEEPALIVE int web_out_len(void) {
    return g_out_n;
}

EMSCRIPTEN_KEEPALIVE void web_out_clear(void) {
    g_out_n = 0;
}

int main(void) {
    return 0;   // the page calls web_init when the module is ready
}
