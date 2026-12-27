// The Bruene coupler of the sheet RF out as the firmware sees it: FWD and REF at the ADC of the RP2350
// (sim/pa/README.md, "Coupler at 25 W" and the firmware limits of both boards). The numbers are those of the board in
// use (boards.h).
//
// The diodes compress small signals, and the phase of the load moves REF/FWD within a range for each SWR. The
// firmware does not know the phase, so for its limits it takes the worst SWR that a reading allows; for the
// display it takes the middle of the ranges.
// SPDX-License-Identifier: MIT
#pragma once

// Forward power into 50 ohm [W] from FWD at the ADC [V], and the inverse.
float coupler_power_w(float fwd_v);
float coupler_fwd_v(float p_w);

// Worst SWR consistent with a reading: 1..3, or 30 (an open or shorted line) when REF/FWD is beyond every
// ratio that SWR 3 gives. 0 when FWD is too small to tell (below 0.05 V, about 0.2 W, on the 5 W board 0.1 W).
float coupler_swr_max(float fwd_v, float ref_v);

// SWR for the display, from the middle of the ranges; 0 when FWD is too small to tell.
float coupler_swr_typ(float fwd_v, float ref_v);

// The inverse of coupler_swr_typ: REF/FWD at this FWD into a load of this SWR, the middle of the tables' ranges
// (the REF detector of the simulator, so that the firmware reads the simulated load as its SWR at any power).
float coupler_ref_ratio_typ(float fwd_v, float swr);

typedef enum {
    CPL_TRIP_NORMAL = 0,    // trip when REF/FWD passes the threshold between SWR 2 and 3
    CPL_TRIP_RELAXED = 1,   // trip only beyond every ratio of SWR 3 (tuning, tune_relaxed_w of boards.h or less)
    CPL_TRIP_OFF = 2,       // no trip on REF (tuning, tune_off_w or less: even an open line is safe there)
} cpl_trip_level;

// REF/FWD above which the transmitter trips at this FWD; a large number for CPL_TRIP_OFF.
float coupler_trip_ratio(float fwd_v, cpl_trip_level level);
