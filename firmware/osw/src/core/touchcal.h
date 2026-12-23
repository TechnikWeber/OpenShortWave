// The touch calibration: from taps on crosses at known places of the screen and the panel's raw readings there, the
// map from raw to screen by least squares, as osw_cal.touch keeps it:
//   x = (t0 rx + t1 ry + t2) / 65536,   y = (t3 rx + t4 ry + t5) / 65536
// An affine map takes the panel's turn and mirror, its scale and offset, and a panel mounted a little askew.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef struct {
    int rx, ry;   // the panel's raw reading, 0..4095
    int x, y;     // the place on the screen
} touchcal_pt;

// False if the taps do not span the panel (fewer than three, or all in a line). err_px: the largest distance between
// a tap, mapped with the result, and its cross.
bool touchcal_fit(const touchcal_pt *p, int n, int32_t t[6], float *err_px);

// The map itself, without limits (the touch driver clamps to the screen).
void touchcal_map(const int32_t t[6], int rx, int ry, int *x, int *y);
