// Si5351A register arithmetic and frequency plans. No hardware access, so it also builds and runs on the PC
// for the tests.
//
// The plan of the radio (docs/01-architecture.md, section 4.1): CLK0 = 4 x the receive LO from PLL A, CLK2 =
// the transmit carrier from PLL B, CLK1 unused. Each output divider is an even integer (the lowest jitter, and
// the only choice above 112.5 MHz); tuning moves the fractional feedback divider of the PLL. Both PLLs always
// get a valid divider, so that register 1 latches every real loss of lock. CLK2 is enabled only while the
// transmitter needs its carrier: a carrier at the receive frequency would sit in the passband.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SI5351_ADDR 0x60
#define SI_C_MAX 1048575u      // largest fractional denominator, 2^20 - 1
#define SI_XTAL_HZ 25000000.0  // TCXO X301, nominal
#define SI_VCO_LO 600e6        // the plans keep the VCO in 600..875 MHz (rated up to 900 MHz)
#define SI_VCO_HI 875e6
#define SI_VCO_MID 737.5e6

enum {
    SI_REG_STATUS = 0,       // SYS_INIT, LOL_B, LOL_A, LOS
    SI_REG_STICKY = 1,       // latched copies of the status bits; write 0 to clear
    SI_REG_OE = 3,           // output disable, one bit per clock (1 = off)
    SI_REG_PLL_SRC = 15,
    SI_REG_CLK0 = 16,        // CLKx control
    SI_REG_CLK1 = 17,
    SI_REG_CLK2 = 18,
    SI_REG_CLK6 = 22,        // also FBA_INT (bit 6)
    SI_REG_CLK7 = 23,        // also FBB_INT (bit 6)
    SI_REG_PLLA = 26,        // 8 registers each
    SI_REG_PLLB = 34,
    SI_REG_MS0 = 42,
    SI_REG_MS1 = 50,
    SI_REG_MS2 = 58,
    SI_REG_SSC = 149,
    SI_REG_PHASE0 = 165,
    SI_REG_PHASE2 = 167,
    SI_REG_PLL_RESET = 177,
    SI_REG_XTAL_LOAD = 183,
};

#define SI_ST_SYS_INIT 0x80
#define SI_ST_LOL_B 0x40
#define SI_ST_LOL_A 0x20
#define SI_ST_LOS 0x10

#define SI_OE_RX 0xFEu      // CLK0 on
#define SI_OE_RXTX 0xFAu    // CLK0 and CLK2 on

// MultiSynth parameters P1, P2, P3 of a divider a + b/c (AN619).
typedef struct {
    uint32_t p1, p2, p3;
} si_ms;

si_ms si_encode(uint32_t a, uint32_t b, uint32_t c);

// Pack P1..P3 into the 8 registers of one MultiSynth. `extra` holds the bits that share a register with
// P1[17:16] (R divider and DIVBY4 of an output MultiSynth).
void si_pack(const si_ms *p, uint8_t extra, uint8_t r[8]);

// One output: an even integer output divider behind a fractional PLL.
typedef struct {
    double xtal_hz;   // crystal frequency as calibrated
    uint32_t ms;      // output divider, even, 6..2048
    uint32_t a, b;    // PLL feedback divider a + b / SI_C_MAX
    double vco_hz;
    double f_hz;      // output frequency as set
} si_clk;

// Plan an output frequency. If keep_ms is not 0 and the frequency fits with that divider, keep it (then
// only the PLL registers change and the PLL needs no reset); otherwise take the even divider that puts the
// VCO nearest the middle of its range. 0 on success, -1 if no plan exists.
int si_clk_plan(si_clk *c, double xtal_hz, double f_hz, uint32_t keep_ms);

// Retune with the same output divider; -1 (and c unchanged) if the VCO would leave its range.
int si_clk_retune(si_clk *c, double f_hz);

// The transmitter's phase path moves PLL B by registers 38..41 alone (P1[7:0] and P2), so P1's bits above 8 must not
// change: the VCO must stay within the same span between two multiples of 2 x xtal (50 MHz). How far the output may
// move either way before that happens [Hz]:
double si_clk_window_hz(const si_clk *c);

// The transmit plan: as si_clk_plan, but only with a divider that leaves the phase path SI_TX_DEV_HZ either way, and
// SI_TX_MARGIN_HZ of VCO for the crystal's calibration. keep_ms is kept if it allows that. 0 on success, -1 if none.
#define SI_TX_DEV_HZ 8000.0      // the largest offset of the phase path: half a turn in one update of 64 us
#define SI_TX_MARGIN_HZ 50e3
int si_clk_plan_tx(si_clk *c, double xtal_hz, double f_hz, uint32_t keep_ms);

// Frequency step of one numerator step at the output.
double si_clk_step_hz(const si_clk *c);

// The 8 PLL registers (from SI_REG_PLLA or SI_REG_PLLB) of a plan.
void si_pll_regs(const si_clk *c, uint8_t r[8]);

// The 8 registers of an output MultiSynth with an even integer divider (R divider 1).
void si_ms_regs(uint32_t ms, uint8_t r[8]);

// CLKx control byte: powered up, MultiSynth integer mode, its own MultiSynth as source, PLL A or B,
// drive 0..3 = 2/4/6/8 mA.
uint8_t si_clk_ctrl(bool pll_b, int drive);

// Full start-up as (register, value) pairs in write order: CLK0 from PLL A (rx), CLK2 from PLL B (tx) but
// disabled, CLK1 off, both PLLs reset at the end. load: 1..3 = 6/8/10 pF. Returns the number of pairs.
int si_init_pairs(const si_clk *rx, const si_clk *tx, int drive_rx, int drive_tx, int load, uint8_t pairs[][2],
                  int max);

// Status register as text, e.g. "ok" or "SYS_INIT LOL_B".
const char *si_status_text(uint8_t st, char *buf, int size);
