// The simulated codec: every simulated millisecond, the samples of simband.c around the receive LO go to the
// receiver (rx_iq), and the display runs when there is one. osw_sim, the tests and the browser use it.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>

// After app_init. display: set LVGL and the display up as well (once per process), else only the receiver.
void simrx_start(bool display);
void simrx_stop(void);
