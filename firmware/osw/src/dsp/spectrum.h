// The spectrum of the receive I/Q for the display (spectrum and waterfall) and for levels in a band: a
// Blackman-Harris window (sidelobes -92 dB), an FFT of SPEC_N points, the power of `avg` FFTs averaged into one
// line. The line runs from -fs/2 (index 0) through 0 Hz (index SPEC_N / 2, the receive LO) to +fs/2.
//
// The I/Q correction of the receiver applies here too (spec_set_iq), so that the images of strong stations leave the
// waterfall with the calibration.
//
// Levels in dBFS: a complex tone of amplitude 1 (full scale) reads 0 dBFS in its bin. Noise reads lower per bin
// than over a band by the bandwidth of a bin; spec_band_dbfs integrates it correctly, through the window's
// equivalent noise bandwidth.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "fft.h"

#define SPEC_LOG2 11
#define SPEC_N (1 << SPEC_LOG2)   // 2048 points: 45.8 Hz per bin at 93.75 kHz

typedef struct {
    cpx buf[SPEC_N];      // the samples of the next FFT, then the FFT itself
    int fill;
    float win[SPEC_N];
    float acc[SPEC_N];    // power of the FFTs of this line, summed
    int nacc, avg;
    float pw[SPEC_N];     // the last line: power per bin, linear, full scale = 1
    float db[SPEC_N];     // the same in dBFS
    uint32_t lines;       // lines finished so far
    float norm;           // 1 / (sum of the window)^2
    float enbw;           // equivalent noise bandwidth of the window, in bins
    float qa, qb;         // the I/Q correction: Q' = qa Q + qb I
} spectrum_t;

void spec_init(spectrum_t *s, int avg);
void spec_set_avg(spectrum_t *s, int avg);            // FFTs per line, 1 to 32
void spec_set_iq(spectrum_t *s, float qa, float qb);   // the I/Q correction (rxd_iq_coeffs); 1, 0: none
bool spec_push(spectrum_t *s, const cpx *iq, int n);   // true when a new line is in pw[] and db[]

// Power between f0 and f1 [Hz from the LO] in the last line, in dBFS; noise and tones alike.
float spec_band_dbfs(const spectrum_t *s, float f0, float f1, float fs);

static inline float spec_bin_hz(float fs) {
    return fs / SPEC_N;
}
