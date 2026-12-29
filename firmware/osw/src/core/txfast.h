// The fast checks of the transmitter, one sample of FWD and REF at a time (every 8 us; docs/01-architecture.md, 4.6
// "Trip"; HISTORY.md, rule 36). The RP2350 runs them in the interrupt on core 1 that reads the ADC's ring, the PC in
// its simulated hardware; on a trip the caller sets the converter to D = 0 at once and tells the protection.
//
//   REF: above the limit of the FWD sample's bucket (txg_fast_build): the SWR trip, about 35 us after a line opens.
//   FWD: below half of what the commanded V_ENV gives into 50 ohm, TXF_LOW_N samples in a row, once that is above
//        2 V: a shorted transistor or a lost drive (rule 36: within 0.1 ms). The commanded V_ENV is the PWM level of
//        the word the converter's output carries now (env_lead words ago); the expectation passes a model of the
//        detectors' RC filters (about 50 us), so it follows the envelope of speech as FWD does.
//
// And a measurement: FWD against that expectation, summed for txg_match, which holds the forward power at the power
// asked for. Both sums are weighted with the expectation, so that the peaks of the envelope count; there the
// expectation runs between the points of the table, while the FWD check keeps to the lower one.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "bands.h"
#include "txguard.h"

#define TXF_NQ 49                // the PWM's high-side level in buckets of 4 (0..195)
#define TXF_LOW_N 6              // FWD low this many samples in a row: 48 us
#define TXF_RC_Q8 38             // the RC of about 50 us at 8 us a sample: 1 - exp(-8 / 50) = 0.148, times 256
#define TXF_VENV_MIN 2.0f        // the FWD check runs above this V_ENV
#define TXF_TRIP_SWR 1u
#define TXF_TRIP_FWD_LOW 2u

typedef struct txf_table {
    txg_fast ref;                // the REF limit per FWD bucket
    uint16_t fwd_exp[TXF_NQ + 1];   // the FWD code that the level gives into 50 ohm (at the lower edge of its bucket)
    uint16_t floor;              // that at TXF_VENV_MIN
} txf_table;

typedef struct {   // the samples of a millisecond (there is room for those of thirty)
    uint32_t m;                  // the expected FWD [codes]
    uint32_t mm, fm;             // its square, and FWD times it [codes^2 / 16]
} txf_sums;

typedef struct {
    const txf_table *tab;
    int32_t model;               // the expected FWD behind the RC [code x 256]
    int32_t fine;                // ... without the steps of the buckets, for the sums
    txf_sums sum;
    uint8_t low_n;
    uint32_t tripped;            // TXF_TRIP_* since the reset
} txf_state;

// The table for a bank at f and an input voltage. fwd_gain: the calibration of the power reading on this band (1 = as
// coupler25.py computed), fwd_zero_v: the detector's offset at the ADC.
void txf_build(txf_table *t, cpl_trip_level level, osw_bank bank, float f_mhz, float vin, float fwd_gain,
               float fwd_zero_v);
void txf_reset(txf_state *s, const txf_table *t);

// FWD and what V_ENV gives into 50 ohm, the means of the sums [V at the ADC, both with fwd_zero_v]; false: no RF was
// asked for.
bool txf_means(const txf_sums *s, float *fwd_v, float *exp_v);

// One pair of samples (12-bit codes); q: the high-side level of the PWM word the converter carries now.
// Returns the TXF_TRIP_* bits of this sample.
static inline uint32_t txf_sample(txf_state *s, uint16_t fwd, uint16_t ref, uint32_t q) {
    const txf_table *t = s->tab;
    uint32_t trip = txg_fast_trip(&t->ref, fwd, ref) ? TXF_TRIP_SWR : 0u;
    uint32_t b = q >> 2;
    b = b < TXF_NQ ? b : TXF_NQ - 1;
    int32_t e = (int32_t)t->fwd_exp[b] << 8, up = (int32_t)t->fwd_exp[b + 1u] << 8;
    s->model += ((e - s->model) * TXF_RC_Q8) / 256;
    s->fine += ((e + (up - e) * (int32_t)(q & 3u) / 4 - s->fine) * TXF_RC_Q8) / 256;
    uint32_t m = (uint32_t)s->fine >> 8;
    s->sum.m += m;
    s->sum.mm += (m * m) >> 4;
    s->sum.fm += (m * fwd) >> 4;
    if (s->model > ((int32_t)t->floor << 8) && ((int32_t)fwd << 9) < s->model) {
        if (s->low_n < TXF_LOW_N)
            s->low_n++;
        if (s->low_n >= TXF_LOW_N)
            trip |= TXF_TRIP_FWD_LOW;
    } else {
        s->low_n = 0;
    }
    s->tripped |= trip;
    return trip;
}
