// The display: the receive screen of the mockup (docs/ui/screen1.png) with LVGL, the spectrum and the waterfall
// drawn by OSW itself (wfall.c). Status line at the top, the frequency with the tuning step underlined, the
// S-meter, spectrum and waterfall, six keys at the bottom; the keys open sheets that slide in from below. Tap or
// drag in the spectrum or the waterfall to tune, tap a digit of the frequency to make it the tuning step.
//
// Core 0 runs the display: gui_init once, after the platform has set LVGL up (lv_init, the display, the touch),
// then gui_poll in its loop.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "console.h"

void gui_init(void);   // builds the screens; adds the console group "gui"
void gui_poll(void);   // follows the radio, then LVGL's timers

// What the platform provides (platform/host/gui_host.c on the PC; the display driver on the board, later).
void gui_plat_touch(int x, int y, bool down);   // a touch as the touch controller would report it
bool gui_plat_shot(const char *file);           // a screenshot; the PC writes a PNG file
uint32_t gui_plat_frames(void);                 // areas sent to the display so far
bool gui_plat_touch_raw(int *rx, int *ry);       // the panel's raw reading of the last touch (its mean while held)
