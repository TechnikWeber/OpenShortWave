// The display on the RP2350: MSP4021 (4.0", 480 x 320, ST7796S) on SPI0, write only (SCK GP2, MOSI GP3, D/C GP5,
// CS tied low, RESET from R1022/C1021 and GPIO1 of U1003), the backlight by GP1 (low = on; PWM below 100 %).
// LVGL's ST7796 driver (its generic MIPI driver) sends the controller's commands and pixels through the two
// callbacks of lcd.c: commands in 8-bit frames, pixels by DMA in 16-bit frames, RGB565 with the high byte first as
// the controller wants it. LVGL draws into two bands of 20 rows: one is drawn while the other goes out.
//
// Without CS the controller cannot find the start of a byte again: a reset in the middle of a transfer leaves it
// some bits out of step. So the firmware resets it at every start through GPIO1 of the touch bridge (R1032, since
// 23 December 2026; touch_lcd_reset), and lets the last transfer finish (lcd_idle) before each reboot it makes
// itself.
//
// The module lives on the 13.8 V (+3V3F). Until they are there (lcd_power, hal_supply) its pins are low, the
// backlight's is let go, and nothing is sent, so that the Pico does not feed the module through its inputs. LVGL draws
// all the same: the console's screenshots work with the PC's USB alone.
//
// The bench build runs all of it without a display: SPI0 and its DMA send every band, to no pin (GP2 and GP3 carry
// the bench's Si5351), so screenshots and the stacks are as on the board.
//
// The console group "lcd" turns the picture by 180 degrees, swaps red and blue, inverts the colours (the settings'
// lcd bits, set save keeps them), sets the SPI clock and the backlight.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#include "lvgl.h"

#define LCD_TURNED 0x01   // osw_settings.lcd: the picture turned by 180 degrees
#define LCD_RGB 0x02      // red and blue in RGB order (the MSP4021 wants BGR)
#define LCD_INVERT 0x04   // colours inverted (INVON)

lv_display_t *lcd_init(void);   // after lv_init and lv_tick_set_cb: LVGL's display, landscape 480 x 320, no pin yet
// The module's supply came: its pins, the controller's reset and start (0.4 s), the picture to be drawn, the light
// still off (plat_gui_poll). Or it went: the pins low.
void lcd_power(bool on);
bool lcd_on(void);

// A screenshot: each band LVGL sends goes to fn as well, with its window on the screen (NULL: no more).
typedef void (*lcd_band_fn)(int x0, int y0, int x1, int y1, const uint16_t *px);
void lcd_capture(lcd_band_fn fn);
void lcd_backlight(int percent);
void lcd_idle(void);            // wait until the last pixels are out
uint32_t lcd_flushes(void);     // bands sent so far
