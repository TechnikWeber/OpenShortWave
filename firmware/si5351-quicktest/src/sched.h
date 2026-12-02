// Update schedules: test patterns, update instants and the closed phase loop.
//
// The firmware precomputes one period of a periodic test pattern: when each
// frequency update takes effect (the "commit point", see i2c_wave.h), which
// frequency it sets, and which register bytes it writes. The algorithm is the
// one of the polar simulation (sim/polar/polarsim.py, phase_si5351): every
// update aims at the target phase of the next update instant, starting from the
// phase actually reached, so frequency quantisation does not accumulate.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#include "i2c_wave.h"
#include "si5351_regs.h"

typedef enum { PAT_TWOTONE = 0, PAT_FM = 1, PAT_STEPS = 2 } sched_pattern;
typedef enum { TIM_UNIFORM = 0, TIM_NULLSYNC = 1 } sched_timing;
typedef enum { WR_AUTO = 0, WR_FIXED = 1 } sched_write;

typedef struct {
    sched_pattern pattern;
    double f1, f2;           // two-tone: the two audio tones [Hz]
    double fm, beta;         // FM: modulation frequency [Hz] and index
    double step_hz;          // steps: frequency step [Hz]
    int n_steps;             // steps: commits per period, alternately +step_hz and 0
    double period_s;         // pattern period [s]
    double rate;             // nominal update rate [1/s] (two-tone, FM)
    sched_timing timing;     // null-synchronous only applies to the two-tone
    double t_off;            // signal shifted against the update grid [s]
    double step_s;           // waveform step [s] (PIO clock divider / system clock)
    sched_write write;
    int first_reg;           // WR_FIXED: first register of every write
} sched_cfg;

typedef struct {
    uint32_t commit;         // waveform step of the commit point (buffer coordinates)
    uint32_t start;          // first step of the transfer (buffer coordinates)
    uint8_t first_reg;       // first register written
    uint8_t ndata;           // number of data bytes
    uint8_t data[8];
    uint32_t b;              // numerator written
    double t;                // commit time in pattern time [s], 0 <= t < period
    double f_off;            // frequency offset from f0 that this update sets [Hz]
    double phi;              // phase the firmware expects at t [rad]
    double tgt;              // target phase at t [rad]
} sched_update;

typedef struct {
    int n;                   // updates per period
    uint32_t period_steps;   // waveform steps per pattern period
    int loop_periods;        // pattern periods in one waveform loop (word alignment)
    int32_t origin;          // pattern step of buffer step 0
    uint8_t init_regs[8];    // update registers to write before the loop starts
    double max_dev_hz;       // largest frequency offset
    uint32_t min_gap_steps;  // smallest idle gap between two transfers
    int bytes_hist[9];       // number of updates per count of data bytes
} sched_info;

// Target phase of the pattern at pattern time t [rad] (steps pattern: 0).
double sched_target_phase(const sched_cfg *cfg, double t);

// Wrap a phase to (-pi, pi].
double sched_wrap(double p);

// Build the schedule of one period. 0, or -1 with a message in err.
int sched_build(const sched_cfg *cfg, const si_plan *pl, sched_update *up, int max_up,
                sched_info *info, char *err, int errlen);

// Write one waveform loop (loop_periods periods) into w. 0, or -1 if it does not fit.
int sched_wave(const sched_update *up, const sched_info *info, wave_t *w);
