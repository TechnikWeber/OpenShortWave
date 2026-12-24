// The receiver's I/Q balance, measured on a steady carrier (a signal generator, a broadcast carrier or the own
// transmitter through the tap: cal iqtap): the DFTs of I and of Q at the carrier's frequency give Q's gain and phase
// against I, and with them the correction of rxdsp.c (iq_gain, iq_phase_deg). Blocks of IQC_N samples with a Hann
// window; the cross-spectra of the blocks are summed, so that the carrier's phase drops out. From the same sums
// come the image (the carrier mirrored about the LO) without a correction, with the one in use and with the new
// one, and the scatter between the blocks, the measurement's noise.
//
// The model, as rxdsp.c corrects it: I = A cos(wt), Q = A / g sin(wt + ph). For a carrier at w, on either side of
// the LO, the DFTs at w give Q / I = -j e^(j ph) / g; the carrier and its image are I + jQ at w and at -w.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>

#include "fft.h"

#define IQC_N 2048      // samples per block: 22 ms at 93.75 kHz
#define IQC_BLOCKS 40   // blocks of a measurement: 0.87 s

typedef struct {
    cpx rot, wrot;            // e^(-jw) and e^(j 2 pi / IQC_N) per sample
    int want;                 // blocks
    cpx ph, wph;              // the mixer's and the window's phasor
    int n, blocks;
    float xr, xi, yr, yi;     // this block: the DFTs of I and of Q at w
    float peak;               // the largest |I| or |Q|
    double sxx, syy;          // over the blocks: the sums of |X|^2 and |Y|^2 ...
    double sxy_re, sxy_im;    // ... and of X conj(Y)
    double r_re, r_im, r2;    // the sums of Y / X and of |Y / X|^2
} iqcal_t;

typedef struct {
    float gain, phase_deg;    // the correction (rxd_config's iq_gain and iq_phase_deg)
    float level_dbfs;         // the carrier at the ADC, corrected (a complex tone of amplitude 1: 0 dBFS)
    float peak;               // the largest |I| or |Q| (full scale 1)
    float image_raw_db;       // the image against the carrier: without a correction ...
    float image_now_db;       // ... with the correction in use ...
    float image_new_db;       // ... with the new one (what is left: noise at the image, the scatter)
    float scatter_db;         // the scatter of Q / I between the blocks against its mean
    int blocks;
} iqcal_result;

// A measurement of `blocks` blocks of a carrier at f_hz from the LO (signed), at the sample rate fs.
void iqcal_start(iqcal_t *m, double f_hz, double fs, int blocks);
bool iqcal_push(iqcal_t *m, const cpx *iq, int n);   // true when the last block is in
// The result; qa, qb: the correction in use (Q' = qa Q + qb I, rxd_iq_coeffs).
void iqcal_result_get(const iqcal_t *m, float qa, float qb, iqcal_result *r);
