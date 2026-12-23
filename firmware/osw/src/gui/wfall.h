// The spectrum and the waterfall of the receive screen, drawn by OSW itself into LVGL canvases (RGB565): the
// spectrum with its grid, the passband and the tuning mark; the frequency scale; the waterfall, which moves
// sideways with the tuning so that a station stays where it is; and the band plan under it. 480 pixels show
// 48 kHz around the receive frequency. The levels hang on the noise floor, which the display follows.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "spectrum.h"

#define WF_W 480
#define WF_SPEC_H 66   // the spectrum: rows 84 to 149 of the screen
#define WF_SCALE_H 12  // the scale: 150 to 161
#define WF_WF_H 108    // the waterfall: 162 to 269
#define WF_PLAN_H 3    // the band plan: 270 to 272

typedef struct {
    float hz_px;           // Hz per pixel
    uint32_t centre_hz;    // the frequency in the middle (the receive frequency)
    int32_t pass_lo, pass_hi;
    float floor_dbm;       // the noise floor of the spectrum, as the display follows it
    int base;              // the levels hang on it: spectrum base-10 to base+62 dBm, waterfall base-6 to base+54
    uint32_t lines;        // spectrum lines drawn
} wf_view;

// The display below y (84 on the receive screen): spectrum, scale, waterfall, band plan.
void wf_create(lv_obj_t *parent, int y);

// Called often: draws what changed. s: the spectrum, measured with the receive LO at s_lo_hz; s_lines counts its
// lines; dbm_fs: the antenna level of full scale; centre_hz: the receive frequency; pass: the passband from it.
void wf_update(const spectrum_t *s, uint32_t s_lo_hz, uint32_t s_lines, float dbm_fs, uint32_t centre_hz,
               int32_t pass_lo, int32_t pass_hi, int avg);

const wf_view *wf_view_get(void);
int32_t wf_offset_hz(int x);   // the frequency at x [screen pixel] from the centre
lv_obj_t *wf_spectrum_obj(void);
lv_obj_t *wf_waterfall_obj(void);

// The colours of the waterfall (0..255, dark navy to white), for the other screens' waterfalls; and a colour
// blended over a pixel (a: 0..255).
uint16_t wf_lut(int i);
uint16_t wf_blend(int r, int g, int b, uint16_t under, int a);
