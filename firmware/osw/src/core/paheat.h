// Junction estimate of the class E transistors: T(U803) + the sum of three first-order low-passes of the loss P of one
// transistor, P from the table of the board in use (boards.h) at the worst phase, times (V_ENV / 11 V)^2.
//   25 W board (sim/pa/README.md, "Heat path at 25 W" and "Firmware limits at 25 W"):
//     5.3 K/W x LP10ms(P) + 11.7 K/W x LP50ms(P) + 2.0 K/W x LP5s(P)
//   5 W board ("Firmware limits at 5 W"), per BS170:
//     31.7 K/W x LP50ms(P) + 64.1 K/W x LP1s(P) + 54.3 K/W x LP30s(P)
// SPDX-License-Identifier: MIT
#pragma once
#include "bands.h"

typedef struct {
    float lp[3];   // the three low-passes of the loss [W]
} paheat;

void paheat_reset(paheat *h);

// Advance by dt with the loss p.
void paheat_step(paheat *h, float p_w, float dt_s);

// Junction above U803 [K], and the junction itself for a sensor reading.
float paheat_rise(const paheat *h);
float paheat_tj(const paheat *h, float t_sensor_c);

// Loss of the transistor of a bank [W] at f, at the worst SWR (1..3, above 3 counts as an open or shorted
// line), for the mean of V_ENV^2 [V^2] over the step.
float paheat_loss_w(osw_bank bank, float f_mhz, float swr, float venv_ms);

// V_ENV [V] for a carrier of the rated power into 50 ohm at f. 11 V at most, but from the middle of 10 m on the 25 W
// board needs more, up to 12.6 V at 29.7 MHz (sim/pa/README.md, "The top of 10 m"); the ceiling rises with it.
float paheat_venv_rated(osw_bank bank, float f_mhz);

// Drain peak [V] at the same conditions, for the peak of V_ENV.
float paheat_vds_v(osw_bank bank, float f_mhz, float swr, float venv_peak);

// Highest V_ENV that keeps the drain within its limit at that SWR.
float paheat_venv_drain(osw_bank bank, float swr);
