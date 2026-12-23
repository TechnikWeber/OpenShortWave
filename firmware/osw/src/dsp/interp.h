// Interpolation by RXD_DEC (6): the receiver's audio at 15.625 kHz to the codec's 93.75 kHz, for its DAC. A
// polyphase lowpass, 8 taps per output phase (47 taps, Kaiser): flat to 4 kHz, and the images of the audio (around
// 15.625 kHz and its multiples) 60 dB down for tones up to 4 kHz. Gain 1: a tone of amplitude A comes out with
// amplitude A at six times the rate, 0.25 ms later.
// SPDX-License-Identifier: MIT
#pragma once
#include "rxdsp.h"

#define INTERP_L RXD_DEC
#define INTERP_K 8   // taps per phase

typedef struct {
    float h[INTERP_L][INTERP_K];   // phase p, tap k: the prototype's tap k L + p, times L
    float x[2 * INTERP_K];         // the last inputs, twice, so that x[pos..pos + K) is linear, newest first
    int pos;
} interp_t;

void interp_init(interp_t *s);

// One sample in at 15.625 kHz, INTERP_L samples out at 93.75 kHz, in the order of time.
void interp_push(interp_t *s, float in, float out[INTERP_L]);
