// The antenna analyser (milestone M5, core 0): the SWR over a band, point by point. Each point is a short
// transmission of the tuning carrier (source tune) at its frequency and 1 W: at 1.2 W or less the protection does
// not trip on REF, so an open or shorted line is safe, and the sweep runs into any antenna. The relays switch, the
// carrier runs 16 ms, FWD and REF are averaged over its last 10 ms, the relays switch back: about 50 ms a point.
// Afterwards the radio's frequency, mode, split and XIT are as before. The operator's PTT, key, TUNE or any other
// transmission ends the sweep at once, and the radio is back on the operator's frequency before a transmission of
// theirs begins. At 1 W the coupler's diodes cannot tell SWR 1.0 from 1.3 (sim/pa, coupler25.py), so the analyser
// gives the window of SWR 2 and its middle as well as the lowest point. Console group "ana".
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "console.h"

#define ANA_MAX 101          // points of a sweep at most
#define ANA_W_MIN 0.5f       // the carrier's power [W]
#define ANA_W_MAX 1.2f       // ... at most this: no trip on REF (CPL_TRIP_OFF)
#define ANA_EDGE_HZ 1000u    // the default sweep stays this far inside the band's edges

typedef enum { ANA_IDLE = 0, ANA_RUN, ANA_DONE, ANA_STOPPED } ana_state;

typedef struct {
    uint32_t f_hz;           // the carrier
    float swr;               // the middle of the range the reading allows (coupler_swr_typ), 0: too little FWD
    float swr_max;           // the worst it allows (coupler_swr_max; 30: beyond SWR 3)
    float fwd_w;             // the forward power
} ana_point;

typedef struct {
    ana_state state;
    int n, done;             // points planned and measured
    uint32_t from_hz, to_hz;
    float w;
    int best;                // the point of the lowest SWR, -1 for none
    uint32_t lo2_hz, hi2_hz; // where the SWR crosses 2 below and above the best point, 0 if not within the sweep
    const char *why;         // why it stopped, NULL when done
} ana_status;

void ana_init(cons *con);
void ana_poll(void);   // each pass of core 0's loop
// A sweep from..to in n points at w watts (0s: the band of the transmit frequency, its edges, 41 points, 1 W); band
// -1: the band from or the transmit frequency is in. NULL when it runs, else why not.
const char *ana_start(int band, uint32_t from_hz, uint32_t to_hz, int n, float w);
void ana_stop(const char *why);
bool ana_running(void);
void ana_get(ana_status *s);
const ana_point *ana_points(int *n);   // the points measured so far
