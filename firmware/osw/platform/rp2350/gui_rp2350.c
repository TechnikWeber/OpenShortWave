// The display's part of the platform on the RP2350: LVGL with the ST7796S (lcd.c) and the touch (touch.c), then the
// screens of src/gui; and what gui.h asks of a platform.
// SPDX-License-Identifier: MIT
#include "app.h"
#include "gui.h"
#include "hal.h"
#include "lcd.h"
#include "lvgl.h"
#include "platform.h"
#include "touch.h"

static bool g_on;

void plat_gui_start(void) {
    lv_init();
    lv_tick_set_cb(hal_ms);
    lv_delay_set_cb(hal_delay_ms);   // the controller's start waits 0.6 s: USB goes on meanwhile
    touch_lcd_reset();               // the controller in step, whatever a reset left it in (it has no CS)
    lcd_init();
    touch_init();
    gui_init();
    lv_refr_now(NULL);   // the first picture, then the light
    lcd_backlight(g_app.set.backlight);
    g_on = true;
}

void plat_gui_poll(void) {
    if (g_on)
        gui_poll();
}

void gui_plat_touch(int x, int y, bool down) {
    touch_inject(x, y, down);
}

// A screenshot: the whole screen drawn again, each band to the console as well (lcd_capture), at most 8 s: a PC that
// keeps the port open without reading would hold the display that long, no longer. Not while transmitting: core 0
// reads the buttons, CAT and the console, so a PTT let go would end the transmission only after the picture.
static struct {
    out_t *o;
    uint32_t t0;
    bool late;
} g_shot;

static void shot_band(int x0, int y0, int x1, int y1, const uint16_t *px) {
    if (g_shot.late || hal_ms() - g_shot.t0 > 8000u) {
        g_shot.late = true;
        return;
    }
    gui_shot_band(g_shot.o, x0, y0, x1 - x0 + 1, y1 - y0 + 1, px);
    plat_idle();   // USB and the watchdog between the bands
}

const char *gui_plat_shot(out_t *o, const char *file, bool stream) {
    (void)stream;   // the board always sends it
    if (file)
        return "the board has no files: gui shot alone sends the picture to the PC (tools/osw.py shot)";
    if (!o)
        return "screenshots go to the PC with events on (tools/osw.py shot --wait)";
    if (!o->json)
        return "the picture comes as JSON: json on first (tools/osw.py does it)";
    if (app_transmitting())
        return "not while transmitting";
    gui_shot_begin(o);
    g_shot.o = o;
    g_shot.t0 = hal_ms();
    g_shot.late = false;
    lcd_capture(shot_band);
    lv_obj_invalidate(lv_screen_active());
    lv_refr_now(NULL);
    lcd_capture(NULL);
    gui_shot_end(o);
    return g_shot.late ? "the PC did not read it in time" : NULL;
}

uint32_t gui_plat_frames(void) {
    return lcd_flushes();
}

bool gui_plat_touch_raw(int *rx, int *ry) {
    return touch_raw_last(rx, ry);
}
