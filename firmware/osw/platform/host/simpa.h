// The computed class E stages of both boards for the simulator (console: sim pa real): what a stage puts out over its
// supply into the antenna it has now, with the filter of the envelope before it (sim/pa/antenna.py; simpa_tab.h).
// Without it the simulator's stage is ideal but for what sim pa sets (hal_host.c).
// SPDX-License-Identifier: MIT
#pragma once
#include "fft.h"

// The stage of a board (0: 25 W, 1: 5 W) and bank into an antenna of this reflection: between the loads computed,
// beyond SWR 2 as at SWR 2. Takes some 0.1 ms when anything has changed, else nothing.
void simpa_load(int board, int bank, cpx gamma);

// The wave towards the antenna at the supply v (of that for the rated power): 1 at the rated power into 50 ohm.
cpx simpa_c(float v);

// The envelope's filter, a PWM period on: the mean voltage at the switches in, V_ENV at the stage out.
float simpa_env(float u);
void simpa_env_reset(void);
