// The calibration of the polar transmitter follows the antenna: the stage's characteristic, measured while it speaks.
//
// cal polar measures c(V), the stage's output phasor over its supply V, into a dummy load, and the predistortion
// (txdsp.h, txd_pd) inverts it. Into an antenna that is not 50 ohm the characteristic is another one, mostly in its
// phase, and the correction is wrong (sim/pa/README.md, The calibration and the antenna). But while transmitting the
// receiver hears the own signal through the measurement tap, and the chain knows what it sent. So short stretches of
// both are compared: at every instant
//
//     tap(t + late) = gain . c(V(t)) . e^(j theta(t)) . e^(j 2 pi f t)
//
// with V the supply the chain asked for, theta the phase the Si5351 runs and f the carrier's distance from the receive
// LO. c is a line through PDT_N points, so this is linear in those points: least squares over a second of speech or so
// give them. What is found is the stage itself, not what the correction leaves over: it does not depend on the table in
// use, and a wrong table cannot lead it astray.
//
//   1. pdt_step finds how late the tap is (the codec's filter, a few hundred microseconds; the first time by a search,
//      then around the last value), where the known characteristic explains the most of what the tap heard. A stretch
//      it does not explain to 90 % is dropped, as is one that is too quiet, or without a varying envelope (a steady
//      tone tells one point of c and nothing about the others).
//   2. It turns the stretch to the phase of the known characteristic, adds it to the sums of the normal equations, in
//      which the stretches before fade away (PDT_MEMORY of them count), and solves these for the ratio of the
//      characteristic to the one it began with: smooth from point to point, so points the voice has not reached
//      follow their neighbours. Scaled to the top, c(vtop) = vtop, it is the characteristic known from now on. When
//      it suddenly explains less, the antenna is another one: the stretches before are forgotten at once.
//   3. Where the envelope rises or falls, the tap's amplitude tells whether the supply comes in time with the phase
//      (pdt_skew).
//
// Core 1 records a stretch (tx.c), core 0 evaluates it, one pass over its samples a call: 0.2 ms on the RP2350.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "fft.h"
#include "txdsp.h"

#define PDT_N 16          // points of the characteristic: c at V = vtop k / (N - 1), as the stored one (settings.h)
#define PDT_REF 512       // a stretch of the transmission: samples at 78.125 kHz, 6.6 ms ...
#define PDT_TAP 168       // ... and what the tap heard of it: every third sample at 93.75 kHz, 5.4 ms
#define PDT_TAP_EVERY 3
#define PDT_STEP 2.5f     // samples of the transmission from one sample of the tap to the next
#define PDT_LATE_MIN (-8.0f)   // the tap's delay lies in this range [samples of the transmission, 12.8 us]: the codec's
#define PDT_LATE_MAX 78.0f     // filter gives some 20 to 40, the simulator none; what each stretch holds allows it
#define PDT_FIRST (PDT_LATE_MAX + 2.0f)   // so the tap's first sample belongs at least so far into the transmission's

typedef struct {   // a stretch: what was sent, and what the tap heard
    txd_ref ref[PDT_REF];
    struct {
        int16_t re, im;   // of the receiver's full scale, in 1/32767
    } tap[PDT_TAP];
    float at;             // where in ref the tap's first sample would belong if it were not late
    float peak;           // the largest |I| or |Q| the receiver had (1: clipped)
} pdt_rec;

typedef struct {
    // the characteristic known, c(vtop) = vtop
    float vtop;                 // the highest point's V_ENV, of V_ENV for the rated power
    cpx c[PDT_N];
    cpx ref[PDT_N];             // ... and the one it began with
    // the sums over the stretches: of the points' weights, and of these with what the tap heard
    float g0[PDT_N], g1[PDT_N];   // G[k][k] and G[k][k + 1]
    cpx b[PDT_N];
    // the delay of the tap [samples of the transmission]
    bool locked;                // known
    float late;
    float skew_s, skew_w;       // of the supply against the phase: sums over skew_n stretches (pdt_skew)
    int skew_n;
    // the stretch under way
    int state;
    uint32_t turn;              // the carrier's turn a sample of the tap [2^-32]
    float at, q0, q1, q2;       // the delay looked at and how well c explains the tap there and beside
    int tries, bad;
    float best, best_q;
    int summed, jumps;          // stretches in the sums; stretches in a row explained much worse than those
    // for the console and the screens
    uint32_t good, dropped;     // stretches used, and dropped
    float left;                 // the share of a stretch's power that the characteristic known before it left
                                // unexplained, smoothed
} pdt_t;

typedef enum { PDT_BUSY = 0, PDT_USED, PDT_DROPPED } pdt_result;

// Start from a characteristic: magnitude and phase at vtop k / (PDT_N - 1); NULL: the ideal stage, c = V. The delay
// stays known.
void pdt_start(pdt_t *t, const float *mag, const float *ph, float vtop);

// The same characteristic on points up to another vtop: another power. Above the old points it goes on as the one given
// here does (mag, ph and its own highest supply `top`; NULL: as the ideal stage).
void pdt_regrid(pdt_t *t, float vtop, const float *mag, const float *ph, float top);

// A characteristic given as magnitude and phase, at the supply v: straight between its points and on above them, as
// txd_pd_build has it.
cpx pdt_table(const float *mag, const float *ph, float vtop, float v);

// A stretch, evaluated in steps: call pdt_begin once, then pdt_step until it is not PDT_BUSY. f_hz: the carrier's
// distance from the receive LO, fs: the codec's rate. The record changes: the tap's samples lose the carrier's turn.
void pdt_begin(pdt_t *t, double f_hz, double fs);
pdt_result pdt_step(pdt_t *t, pdt_rec *r);

// How much later than the phase the supply comes to the stage [samples of the transmission], from the last stretches;
// false while they are too few. The antenna loads the envelope's filter through the stage, and that moves its delay
// by some microseconds. Each result begins anew, so the chain may follow it (txd_config.si_lat).
bool pdt_skew(pdt_t *t, float *late);

// The characteristic known, as magnitude and phase (0 at vtop), for txd_pd_build; false if it makes no sense as a
// stage's: the output must rise with V, and the phase stay within 120 degrees.
bool pdt_get(const pdt_t *t, float *mag, float *ph);
