// Noise reduction and the automatic notch, on the spectrum of the audio (15.625 kHz): frames of ANR_N samples, half
// overlapping, under a square-root Hann window both ways, so that the frames add up to the signal again. Per bin:
//   - the noise: the minimum of the smoothed power, rising by 6 dB/s where the power stays above it;
//   - noise reduction: a Wiener gain from the a priori SNR, decision-directed (Ephraim and Malah), which keeps the
//     "musical noise" of plain spectral subtraction down; levels 1 to 3 take the noise as stronger and let the
//     gain fall further (-10, -15, -20 dB);
//   - the notch: a bin that stays a peak 15 dB over the noise of the band (the quietest quarter of the bins),
//     steady within 3 dB, for a third of a second is a carrier (a heterodyne); it and two bins either side go
//     (-40 dB; 300 Hz wide, as the window spreads a carrier over them) while it stays 9 dB over the noise. Speech
//     moves on before the third of a second.
// The audio comes out ANR_N samples later (16 ms).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "fft.h"

#define ANR_LOG2 8
#define ANR_N (1 << ANR_LOG2)   // 256: 61 Hz per bin
#define ANR_H (ANR_N / 2)
#define ANR_K (ANR_N / 2 + 1)
#define ANR_STEADY 40           // frames (8.2 ms each) a peak must hold to be notched: 0.33 s

typedef struct {
    int level;               // noise reduction 0 (off) to 3
    bool notch;
    float in[ANR_N];         // in[0..H) the half before, in[H..N) the half coming in
    float out[ANR_H];        // the audio ready to go
    float tail[ANR_H];       // the second half of the last frame, to add to the next
    int pos;                 // samples since the last frame
    cpx buf[ANR_N];
    float smooth[ANR_K];     // per bin: the smoothed power ...
    float noise[ANR_K];      // ... the noise ...
    float last[ANR_K];       // ... G^2 P of the last frame ...
    float slow[ANR_K];       // ... the power over 80 ms (the notch) ...
    float gain[ANR_K];       // ... and this frame's gain
    uint8_t steady[ANR_K];   // frames the bin has been a steady peak
    uint32_t frames;
} anr_t;

void anr_init(anr_t *a);
void anr_set(anr_t *a, int level, bool notch);   // keeps what it has learnt
void anr_flush(anr_t *a);                         // empties the frames (the noise learnt stays)
float anr_push(anr_t *a, float x);               // one sample in, one out, ANR_N samples later

static inline bool anr_active(const anr_t *a) {
    return a->level > 0 || a->notch;
}
