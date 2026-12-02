// Register arithmetic for the Si5351A (and the MS5351M clone). No hardware access,
// so it also builds and runs on the PC for the tests.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#define SI5351_ADDR 0x60
#define SI_C_MAX 1048575u          // largest fractional denominator (2^20 - 1)

// MultiSynth parameters P1, P2, P3 for a divider a + b/c (AN619).
typedef struct {
    uint32_t p1, p2, p3;
} si_ms;

si_ms si_encode(uint32_t a, uint32_t b, uint32_t c);

// Pack P1..P3 into the 8 registers of one MultiSynth. `extra` holds the bits that
// share the register with P1[17:16] (R divider and DIVBY4 of an output MultiSynth).
void si_pack(const si_ms *p, uint8_t extra, uint8_t r[8]);

typedef enum {
    SI_TARGET_PLL = 0,   // fast updates go to the PLL feedback divider (MSNA), MS0 is an even integer
    SI_TARGET_MS = 1     // fast updates go to the output divider MS0 (fractional), the PLL is an integer
} si_target;

// Frequency plan for CLK0.
typedef struct {
    si_target target;
    double xtal_hz;
    double f0_req_hz;      // requested output frequency
    uint32_t pll_a, pll_b, pll_c;   // PLLA multiplier a + b/c
    uint32_t ms_a, ms_b, ms_c;      // MS0 divider a + b/c
    uint32_t b0;           // numerator of the updated divider at f0
    double vco_hz;         // VCO frequency at f0
    double f0_hz;          // output frequency actually set at f0
    double lsb_hz;         // frequency change of one numerator step near f0 (signed)
} si_plan;

// 0 on success, -1 if no plan exists for these frequencies.
int si_plan_make(si_plan *pl, si_target target, double xtal_hz, double f0_hz);

// Register address of the first of the 8 registers that fast updates write.
uint8_t si_update_base(const si_plan *pl);

// Output frequency for numerator b of the updated divider.
double si_freq_for_b(const si_plan *pl, uint32_t b);

// Nearest numerator for an output frequency. 0 on success, -1 if the frequency
// needs a different integer part (outside the update range).
int si_b_for_freq(const si_plan *pl, double f_hz, uint32_t *b);

// The 8 registers (from si_update_base) for numerator b.
void si_update_regs(const si_plan *pl, uint32_t b, uint8_t r[8]);

// Full start-up configuration as (register, value) pairs, in write order. Returns
// the number of pairs. drive: 0..3 = 2/4/6/8 mA, load: 1..3 = 6/8/10 pF.
int si_init_sequence(const si_plan *pl, int drive, int load, uint8_t pairs[][2], int max);
