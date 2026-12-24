// The transmitter's speech processing at the chain's rate (TXD_FS, 15.625 kHz), and VOX's detector:
//
//   sp_eq     the equaliser: a shelf at 250 Hz, a peak at 1.2 kHz (Q 1) and a shelf at 2.5 kHz, each -12..+12 dB
//             (biquads after R. Bristow-Johnson's cookbook); a band at 0 dB costs nothing.
//   sp_comp   the compressor: quiet speech up to max_db louder. A peak follower (0.5 ms up, 150 ms down) sets the gain
//             that lifts the speech's peaks to half of full scale; well below the speech (the room's noise between
//             the words) the gain falls back to 1, so the pauses do not hiss. The chain's limiter takes what is left.
//   sp_vox    VOX's level: the microphone through a highpass at 300 Hz (hum and handling noise do not key), a peak
//             follower that falls by 1/e in 50 ms.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#define SP_EQ_BANDS 3

typedef struct {
    float c[SP_EQ_BANDS][5];   // b0 b1 b2 a1 a2 of the bands not at 0 dB
    int n;
} sp_eq;

typedef struct {
    float s[SP_EQ_BANDS][2];
} sp_eq_state;

typedef struct {
    float max;                 // the largest gain (1: off)
    float env, g;
} sp_comp;

typedef struct {
    float hx, hy, env;
} sp_vox;

void sp_eq_design(sp_eq *e, const int8_t db[SP_EQ_BANDS], float fs);
float sp_eq_run(const sp_eq *e, sp_eq_state *s, float x);
float sp_eq_gain_db(const sp_eq *e, float hz, float fs);   // the equaliser's response at hz

void sp_comp_init(sp_comp *c, int max_db);
float sp_comp_run(sp_comp *c, float x);
float sp_comp_db(const sp_comp *c);                        // the gain now [dB]

void sp_vox_feed(sp_vox *v, float x);
float sp_vox_db(const sp_vox *v);                          // the level [dBFS of the microphone]
