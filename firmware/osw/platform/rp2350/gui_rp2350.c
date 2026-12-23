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

bool gui_plat_shot(const char *file) {   // the picture over USB comes later
    (void)file;
    return false;
}

uint32_t gui_plat_frames(void) {
    return lcd_flushes();
}

bool gui_plat_touch_raw(int *rx, int *ry) {
    return touch_raw_last(rx, ry);
}
