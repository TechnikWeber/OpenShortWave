// The phasor of an angle in turns, within 3e-7: a fraction of newlib's time, and without double arithmetic (core 1 has
// no double FPU).
// SPDX-License-Identifier: MIT
#pragma once
#include <math.h>

#include "fft.h"

static inline cpx turn_cpx(float x) {   // e^(j 2 pi x)
    x -= floorf(x + 0.5f);                       // -0.5..0.5
    float qf = floorf(x * 4.0f + 0.5f);          // quadrant
    float r = (x - 0.25f * qf) * 6.28318531f, r2 = r * r;
    float s = r * (1.0f + r2 * (-1.6666667e-1f + r2 * (8.3333333e-3f + r2 * -1.9841270e-4f)));
    float c = 1.0f + r2 * (-0.5f + r2 * (4.1666667e-2f + r2 * (-1.3888889e-3f + r2 * 2.4801587e-5f)));
    switch ((int)qf & 3) {
    case 0: return (cpx){c, s};
    case 1: return (cpx){-s, c};
    case 2: return (cpx){-c, -s};
    default: return (cpx){s, -c};
    }
}
