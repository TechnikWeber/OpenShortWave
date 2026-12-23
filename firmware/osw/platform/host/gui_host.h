// The display on the PC and in the browser: LVGL draws into a 480 x 320 RGB565 frame buffer, the mouse (or the
// console's gui commands) is the touch. Screenshots are PNG files.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define GUI_W 480
#define GUI_H 320

void gui_host_init(void);              // lv_init, the display, the touch, then gui_init; once per process
const uint16_t *gui_host_fb(void);     // the frame buffer, RGB565, row by row
void gui_host_rgba(uint8_t *out);      // the same as RGBA, GUI_W * GUI_H * 4 bytes
bool gui_host_png(const char *path);
