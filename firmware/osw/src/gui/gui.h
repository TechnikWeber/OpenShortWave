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

// The deepest nesting of LVGL's objects on any screen, the screen itself counted: a sheet's button is the screen, the
// backdrop, the panel, the button and its text. LVGL draws the children of an object by calling itself, about 600 bytes
// of core 0's stack a level, and tools/stack_usage.py counts that many levels; test_gui.c holds the number against every
// screen and sheet.
#define GUI_NEST 5

void gui_init(void);   // builds the screens; adds the console group "gui"
void gui_poll(void);   // follows the radio, then LVGL's timers

// What the platform provides (platform/host/gui_host.c on the PC; the display driver on the board, later).
void gui_plat_touch(int x, int y, bool down);   // a touch as the touch controller would report it
// A screenshot (gui shot, the screenshot button). o: the answer or the event it goes into (NULL: none); file: the
// PNG file of the simulator (NULL: its default; the board has no files). NULL when done, else why not.
const char *gui_plat_shot(out_t *o, const char *file, bool stream);
uint32_t gui_plat_frames(void);                 // areas sent to the display so far
bool gui_plat_touch_raw(int *rx, int *ry);       // the panel's raw reading of the last touch (its mean while held)

// A screenshot over the console, for the board (no frame buffer: each band as the display gets it) and for
// gui shot stream in the simulator: the size, then the bands, each with its place and its pixels (RGB565, low byte
// first) in base64. tools/osw.py shot makes a PNG of it.
void gui_shot_begin(out_t *o);
void gui_shot_band(out_t *o, int x, int y, int w, int h, const uint16_t *px);
void gui_shot_end(out_t *o);
