// SPDX-License-Identifier: MIT
#include "meter.h"

#include <math.h>

#include "fft.h"

void meter_measure(float (*at)(void *ctx, uint32_t i), void *ctx, uint32_t n, float fs, meter_t *m) {
    static cpx x[METER_N];   // not on the stack
    double sum = 0.0;
    float peak = 0.0f;
    for (uint32_t i = 0; i < n; i++) {
        float y = at(ctx, i);
        sum += (double)y * y;
        peak = fabsf(y) > peak ? fabsf(y) : peak;
    }
    uint32_t nf = n < METER_N ? n : METER_N;
    for (uint32_t i = 0; i < METER_N; i++) {   // Hann window over the newest nf samples
        float w = i < nf ? 0.5f - 0.5f * cosf(2.0f * 3.14159265f * (float)i / (float)nf) : 0.0f;
        x[i].re = i < nf ? at(ctx, n - nf + i) * w : 0.0f;
        x[i].im = 0.0f;
    }
    fft(x, 10);
    int kp = 1;
    float pk = 0.0f;
    for (int k = 1; k < METER_N / 2 - 1; k++) {
        float p = x[k].re * x[k].re + x[k].im * x[k].im;
        if (p > pk) {
            pk = p;
            kp = k;
        }
    }
    float a = sqrtf(x[kp - 1].re * x[kp - 1].re + x[kp - 1].im * x[kp - 1].im);
    float b = sqrtf(pk), c = sqrtf(x[kp + 1].re * x[kp + 1].re + x[kp + 1].im * x[kp + 1].im);
    float den = a - 2.0f * b + c, d = den != 0.0f ? 0.5f * (a - c) / den : 0.0f;   // between the bins
    m->n = n;
    m->rms_dbfs = n ? (float)(10.0 * log10(sum / n + 1e-20)) : -200.0f;
    m->peak = peak;
    m->tone_hz = (kp + d) * fs / METER_N;
    m->tone_dbfs = nf ? 20.0f * log10f(b * 4.0f / (float)nf + 1e-10f) : -200.0f;   // Hann: x 2, one side: x 2
}
