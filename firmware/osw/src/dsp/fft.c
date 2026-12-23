// SPDX-License-Identifier: MIT
#include "fft.h"

#include <math.h>
#include <stdbool.h>

#define PI_D 3.14159265358979323846

static cpx g_tw[FFT_MAX_N / 2];   // e^(-j 2 pi k / FFT_MAX_N)
static bool g_ready;

static void twiddles(void) {
    for (int k = 0; k < FFT_MAX_N / 2; k++) {
        double a = -2.0 * PI_D * k / FFT_MAX_N;
        g_tw[k].re = (float)cos(a);
        g_tw[k].im = (float)sin(a);
    }
    g_ready = true;
}

void fft(cpx *x, int log2n) {
    if (log2n < 1 || log2n > FFT_MAX_LOG2)
        return;
    if (!g_ready)
        twiddles();
    int n = 1 << log2n;
    for (int i = 1, j = 0; i < n; i++) {   // bit reversal
        int bit = n >> 1;
        for (; j & bit; bit >>= 1)
            j ^= bit;
        j |= bit;
        if (i < j) {
            cpx t = x[i];
            x[i] = x[j];
            x[j] = t;
        }
    }
    for (int len = 2; len <= n; len <<= 1) {
        int half = len >> 1, stride = FFT_MAX_N / len;
        for (int i = 0; i < n; i += len) {
            for (int k = 0; k < half; k++) {
                cpx w = g_tw[k * stride];
                cpx *a = &x[i + k], *b = &x[i + k + half];
                float tr = b->re * w.re - b->im * w.im;
                float ti = b->re * w.im + b->im * w.re;
                b->re = a->re - tr;
                b->im = a->im - ti;
                a->re += tr;
                a->im += ti;
            }
        }
    }
}
