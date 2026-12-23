// The simulated codec: every simulated millisecond, the samples of simband.c around the receive LO go to the
// receiver (rx_iq), as core 1 would take them, also while core 0 waits in hal_delay_ms; the display runs in sim_run
// when there is one. osw_sim, the tests and the browser use it. The console group "sim": the detector's I/Q error
// and a test carrier, for rx iqcal.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>

// After app_init. display: set LVGL and the display up as well (once per process), else only the receiver.
void simrx_start(bool display);
void simrx_stop(void);
