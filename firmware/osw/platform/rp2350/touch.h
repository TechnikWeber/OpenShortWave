// The touch on the RP2350: the resistive panel's XPT2046 on the display module, behind the I2C-SPI bridge
// SC18IS606 (U1003: I2C1 at 0x28, its SPI at 455 kHz, SS0 = T_CS). T_IRQ is not wired to the Pico, so LVGL polls it
// 30 times a second: a short transfer reads the pressure, and only a touch reads the place (three X and three Y,
// the median of each). The calibration (cal touch, cal save keeps it) maps the raw values to the screen; until there
// is one, a rough default.
//
// The console group "touch": the raw values and the screen point, and a calibration from the raw values at the
// edges of the screen.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>

#include "lvgl.h"

bool touch_init(void);                  // after lcd_init; false if the bridge does not answer
void touch_power(bool on);              // the module has its supply (after lcd_power); without it T_CS is low
bool touch_lcd_reset(void);             // the display's reset through GPIO1 of the bridge (140 ms); false: no bridge
void touch_inject(int x, int y, bool down);   // a touch from the console (gui tap): it wins over the panel
bool touch_raw_last(int *rx, int *ry);        // the mean raw reading of the press that runs or ran last
