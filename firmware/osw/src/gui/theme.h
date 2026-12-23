// The colours of the display, those of the mockup (tools/ui_mockup.py): dark with high contrast, one colour per
// state. Green marks receive, red transmit; cyan the spectrum, the passband and what is selected; amber the tuned
// frequency and warnings.
//
// Each colour is three numbers, for LVGL's styles (COL) and for the canvases OSW draws itself (RGB565).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#include "lvgl.h"

#define K_BG 8, 11, 16
#define K_PANEL 16, 22, 30
#define K_PANEL2 24, 33, 44
#define K_BORDER 42, 56, 72
#define K_TEXT 234, 239, 245
#define K_DIM 130, 146, 162
#define K_FAINT 66, 80, 96
#define K_CYAN 56, 189, 248
#define K_AMBER 255, 183, 3
#define K_GREEN 48, 209, 88
#define K_RED 255, 69, 58
#define K_PURPLE 167, 139, 250
#define K_DARK 10, 14, 20
#define K_ON_BG 18, 46, 64      // a key that is on
#define K_PRESSED 36, 50, 66    // a key while pressed
#define K_TX_BG 60, 20, 20      // a key that transmits
#define K_TX_TEXT 255, 150, 140
#define K_WARN_BG 58, 42, 6     // a warning line
#define K_WARN_TEXT 255, 214, 120
#define K_CQ_BG 14, 44, 26      // FT8: a CQ in the list
#define K_KEY_MACRO 40, 32, 10  // CW: a key that sends a text

#define COL_(r, g, b) lv_color_make((r), (g), (b))
#define COL(c) COL_(c)
#define RGB565_(r, g, b) ((uint16_t)((((r) & 0xF8) << 8) | (((g) & 0xFC) << 3) | ((b) >> 3)))
#define RGB565(c) RGB565_(c)
