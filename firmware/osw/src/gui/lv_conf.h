// LVGL configuration of OSW, for LVGL 9.6.1 in lib/lvgl. Only what differs from LVGL's defaults; its
// lv_conf_internal.h fills in the rest. The display: MSP4021, 4.0" 480 x 320 with the ST7796S on SPI, RGB565.
// SPDX-License-Identifier: MIT
#ifndef LV_CONF_H
#define LV_CONF_H

#include <stdint.h>
#include <stdlib.h>

#define LV_COLOR_FORMAT_DEFAULT LV_COLOR_FORMAT_RGB565   // LVGL derives LV_COLOR_DEPTH (16) from it
#define LV_USE_STDLIB_MALLOC LV_STDLIB_BUILTIN
#if UINTPTR_MAX > 0xFFFFFFFFu
#define LV_MEM_SIZE (128u * 1024u)   // the PC tests on 64 bits: pointers, and with them the objects, are larger
#else
#define LV_MEM_SIZE (64u * 1024u)    // the RP2350 and the browser (32 bits); gui status shows the use
#endif
#define LV_USE_STDLIB_STRING LV_STDLIB_BUILTIN
#define LV_USE_STDLIB_SPRINTF LV_STDLIB_BUILTIN
#define LV_USE_OS LV_OS_NONE   // core 0 runs LVGL in its loop, cooperatively (no FreeRTOS: firmware README)
#define LV_DEF_REFR_PERIOD 20  // at most 50 frames per second
#define LV_DPI_DEF 144         // 480 x 320 on 4.0 inches

// drawing in software, in the formats the GUI uses
#define LV_USE_DRAW_SW 1
#define LV_DRAW_SW_SUPPORT_RGB565 1
#define LV_DRAW_SW_SUPPORT_RGB565_SWAPPED 1   // the ST7796S takes the high byte first
#define LV_DRAW_SW_SUPPORT_RGB565A8 1
#define LV_DRAW_SW_SUPPORT_RGB888 0
#define LV_DRAW_SW_SUPPORT_XRGB8888 0
#define LV_DRAW_SW_SUPPORT_ARGB8888 1         // layers and images with alpha
#define LV_DRAW_SW_SUPPORT_ARGB8888_PREMULTIPLIED 0
#define LV_DRAW_SW_SUPPORT_L8 0
#define LV_DRAW_SW_SUPPORT_AL88 0
#define LV_DRAW_SW_SUPPORT_A8 1
#define LV_DRAW_SW_SUPPORT_I1 0
#define LV_USE_SNAPSHOT 1   // screenshots over USB

#define LV_USE_LOG 0
#define LV_USE_ASSERT_NULL 1
#define LV_USE_ASSERT_MALLOC 1
// A failed assertion (LVGL's memory used up, say) aborts instead of LVGL's endless loop: the PC tests stop with the
// place, the browser shows the error, the board's watchdog restarts it.
#define LV_ASSERT_HANDLER abort();

#define LV_FONT_MONTSERRAT_12 1
#define LV_FONT_MONTSERRAT_14 1
#define LV_FONT_MONTSERRAT_16 1
#define LV_FONT_MONTSERRAT_20 1
#define LV_FONT_MONTSERRAT_24 1
#define LV_FONT_MONTSERRAT_28 1
#define LV_FONT_MONTSERRAT_40 1
#define LV_FONT_DEFAULT &lv_font_montserrat_14

#define LV_USE_THEME_DEFAULT 1
#define LV_THEME_DEFAULT_DARK 1

// the display controller: LVGL's generic MIPI DBI driver with the ST7796 init sequence
#define LV_USE_GENERIC_MIPI 1
#define LV_USE_ST7796 1

#endif
