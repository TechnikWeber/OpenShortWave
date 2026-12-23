// Junction estimate of the class E transistors (sim/pa/README.md, "Heat path at 25 W" and "Firmware limits at
// 25 W"): T(U803) + 5.3 K/W x LP10ms(P) + 11.7 K/W x LP50ms(P) + 2.0 K/W x LP5s(P), with P the loss of the
// transistor from the table of limits25.py at the worst phase, times (V_ENV / 11 V)^2.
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

// Drain peak [V] at the same conditions, for the peak of V_ENV.
float paheat_vds_v(osw_bank bank, float f_mhz, float swr, float venv_peak);

// Highest V_ENV that keeps the drain within its limit at that SWR.
float paheat_venv_drain(osw_bank bank, float swr);
