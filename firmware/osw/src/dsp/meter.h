// The level of a stretch of audio and its strongest tone: for `rx audio` (what the loudspeaker plays) and for the
// USB sound card (`usb status`: what the PC sends). The tone from a 1024-point FFT with a Hann window over the newest
// samples (bins of 15.3 Hz at 15.625 kHz), interpolated between the bins, its level corrected for the window there.
// About 3 ms of core 0 on the RP2350.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#define METER_N 1024   // the samples the tone is measured over at most

typedef struct {
    uint32_t n;         // samples measured
    float rms_dbfs;     // their mean power [dBFS]
    float peak;         // their largest magnitude (1 = full scale)
    float tone_hz;      // the strongest tone
    float tone_dbfs;    // its level (a full-scale sine: 0 dBFS)
} meter_t;

// n samples at fs, sample i (0 the oldest) read as at(ctx, i). Not reentrant (one static buffer of 8 kB).
void meter_measure(float (*at)(void *ctx, uint32_t i), void *ctx, uint32_t n, float fs, meter_t *m);
