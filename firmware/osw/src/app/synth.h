// Si5351 driver: the receive LO on CLK0 (4 x f_LO, PLL A) and the transmit carrier on CLK2 (PLL B), with the
// plans of core/si5351.h. Tuning within a band changes only the 8 PLL registers; a new output divider (band
// change) also writes the MultiSynth and resets that PLL.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "si5351.h"

typedef struct {
    bool present;      // answered on its bus
    bool ok;           // initialized, last write succeeded
    double xtal_hz;    // calibrated crystal
    si_clk rx;         // CLK0 = 4 x LO
    si_clk tx;         // CLK2
    bool clk2_on;
    uint8_t status, sticky;
    uint32_t writes, errors, resets;
} synth_t;

// Probe and initialize; rx_lo_hz is the receive LO (CLK0 runs at 4 x), tx_hz the carrier (CLK2 stays off). Not powered
// (the PC's USB alone): only the plans, not present. Its bus hangs low then, which would read as an answer.
bool synth_init(synth_t *s, double xtal_hz, double rx_lo_hz, double tx_hz, bool powered);
bool synth_set_rx(synth_t *s, double lo_hz);   // false if no plan or the bus failed
bool synth_set_tx(synth_t *s, double hz);
bool synth_clk2(synth_t *s, bool on);
bool synth_set_xtal(synth_t *s, double xtal_hz);   // replan both outputs
bool synth_poll_status(synth_t *s);   // reads status and sticky registers, clears sticky
bool synth_locked(const synth_t *s);  // both PLLs locked, no SYS_INIT
double synth_rx_lo_hz(const synth_t *s);
