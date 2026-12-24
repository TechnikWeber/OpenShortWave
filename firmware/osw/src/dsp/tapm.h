// Measurements on the receiver's I/Q, for the self-calibration through the measurement tap (while transmitting the
// receiver hears the own transmitter there, 87 to 91 dB below the antenna line) and on any steady carrier: the
// complex amplitude of up to TAPM_BINS frequencies (Hz from the receive LO) in a window of n samples with a Hann
// window. The bins' phase reference runs on from tapm_start, so windows taken one after the other give phases that
// compare: a carrier's phase over the steps of its envelope (AM-PM), or its drift (its frequency).
//
// Core 0 starts it and arms the windows, one at a time; the receive path (core 1 on the board) feeds every sample in
// order; core 0 takes a window once it is done. Cost on core 1: about 10 operations a bin and a sample.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "fft.h"

#define TAPM_BINS 12

typedef struct {
    float re[TAPM_BINS], im[TAPM_BINS];   // complex amplitude of each bin [full scale]: a tone A e^(j phi) gives A
    float peak;                           // the largest |I| or |Q| in the window (1: clipped)
    float rms;                            // all of the window's power [full scale rms]
    uint32_t t0;                          // the window's first sample, counted from tapm_start
} tapm_win;

typedef struct {
    // set by core 0
    int nbins;
    uint64_t inc[TAPM_BINS];              // the bins' phase a sample [2^-64 turns], for -f (the DFT's kernel)
    cpx rot[TAPM_BINS];                   // the same as a rotation
    uint32_t skip, n;                     // the armed window: samples to pass first, samples in it
    volatile uint32_t armed;              // the armed window's number
    volatile uint32_t done;               // the last finished window's number
    volatile bool on;
    volatile bool busy;                   // core 1 is in tapm_feed (tapm_start waits for it to leave)
    // core 1
    uint32_t t;                           // samples since tapm_start
    uint32_t gen, left, i, cur_n;         // the window under way (0: none), samples to pass, samples in it so far,
                                          // its length
    uint64_t ph[TAPM_BINS];               // the bins' phase at sample t
    double acc_re[TAPM_BINS], acc_im[TAPM_BINS], pw;
    float peak;
    tapm_win res;
} tapm_t;

// Core 0: the bins [Hz from the receive LO, within +-fs/2] at fs [Hz]; their phases start at the next sample fed.
void tapm_start(tapm_t *m, const double *f_hz, int nbins, double fs);
void tapm_stop(tapm_t *m);
bool tapm_running(const tapm_t *m);
// Core 0: the next window, after skip samples, of n (>= 16) samples; returns its number. One at a time: arm the next
// once tapm_get has the last.
uint32_t tapm_arm(tapm_t *m, uint32_t skip, uint32_t n);
// Core 0: true once window gen is done (and a copy of it in w).
bool tapm_get(const tapm_t *m, uint32_t gen, tapm_win *w);
// Core 1: every sample of the receiver, in order.
void tapm_feed(tapm_t *m, const cpx *iq, int n);

// The level of a bin [dBFS], and the phase of a bin [rad].
float tapm_dbfs(const tapm_win *w, int bin);
float tapm_phase(const tapm_win *w, int bin);
