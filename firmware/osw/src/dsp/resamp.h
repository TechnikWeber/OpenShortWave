// The rate converters of the USB sound card: the radio's audio at 15.625 kHz to 48 kHz for the PC, and the PC's
// 48 kHz to 15.625 kHz for the radio. Two stages each way:
//   - by 3 to and from 46.875 kHz, a polyphase lowpass of 35 taps (Kaiser, 70 dB), cut off at 7.8 kHz (down a
//     little lower, so that what folds into 0-4 kHz is in its stopband);
//   - between 46.875 and 48 kHz (125/128), a windowed sinc of 8 taps (Kaiser, 70 dB) tabulated in 32 phases,
//     interpolated between them.
// Flat to 4 kHz within 0.01 dB; a tone up to 4 kHz comes out with its spurs 70 dB down (the image of 4 kHz at
// 11.6 kHz 78 dB), and what the PC sends between 11.6 and 24 kHz folds into 0-4 kHz 73 dB down. Tones above 4 kHz
// keep weaker images (AM and FM only).
//
// Up runs at exactly 384/125 (32.32 fixed point holds 125/128 exactly): the PC takes the radio's samples as they
// come (an asynchronous USB endpoint). Down follows the PC's clock: rs_down_trim sets by how much the PC's 48 kHz
// differs from the radio's, so that the radio takes 15625 samples per second of its own.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#define RS_FS_LOW 15625.0
#define RS_FS_USB 48000.0
#define RS_L 3          // the integer stage
#define RS_LK 12        // its taps per phase (the 36th is zero)
#define RS_K 8          // taps of the fractional stage
#define RS_P 32         // its phases
#define RS_UP_MAX 4     // outputs at most per input of rs_up_push

typedef struct {
    float x[2 * RS_K];   // the last inputs, twice: x[pos + k] is the input k samples ago
    int pos;
    int64_t t;           // the next output's time after the newest input [samples, 32.32]; outputs at t < 1 - K/2
    int64_t step;        // input samples per output [32.32]
} rs_frac_t;

typedef struct {
    float x[2 * RS_LK];   // the 15.625 kHz inputs, twice
    int pos;
    rs_frac_t f;          // 46.875 kHz -> 48 kHz
} rs_up_t;

typedef struct {
    rs_frac_t f;          // 48 kHz -> 46.875 kHz
    float x[2 * RS_L * RS_LK];   // the 46.875 kHz samples, twice
    int pos, phase;
    double ppm;
} rs_down_t;

void rs_init(void);   // the filters' taps, once (both directions share them)

void rs_up_init(rs_up_t *s);
// One sample at 15.625 kHz in, 3 or 4 at 48 kHz out (returns how many).
int rs_up_push(rs_up_t *s, float in, float out[RS_UP_MAX]);

void rs_down_init(rs_down_t *s);
// The PC's 48 kHz is (1 + ppm / 1e6) times the radio's 48 kHz: the PC's samples come that much faster.
void rs_down_trim(rs_down_t *s, double ppm);
// One sample at 48 kHz in, none or one at 15.625 kHz out (returns how many).
int rs_down_push(rs_down_t *s, float in, float *out);
