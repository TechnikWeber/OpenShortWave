// Complex FFT, radix 2, in place, single precision, for up to FFT_MAX_N points. No hardware: the same code runs on
// the RP2350 (core 1) and on the PC. If it turns out too slow on the Cortex-M33, CMSIS-DSP's arm_cfft_f32 can take
// its place behind the same function.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#define FFT_MAX_LOG2 11
#define FFT_MAX_N (1 << FFT_MAX_LOG2)

typedef struct {
    float re, im;
} cpx;

// Forward transform of n = 2^log2n points: X[k] = sum x[i] e^(-j 2 pi k i / n), not normalised.
void fft(cpx *x, int log2n);
