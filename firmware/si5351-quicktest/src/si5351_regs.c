// Register arithmetic for the Si5351A, see si5351_regs.h.
// SPDX-License-Identifier: MIT
#include "si5351_regs.h"

#include <math.h>
#include <string.h>

si_ms si_encode(uint32_t a, uint32_t b, uint32_t c) {
    si_ms p;
    uint32_t fl = (uint32_t)(((uint64_t)128 * b) / c);
    p.p1 = 128 * a + fl - 512;
    p.p2 = (uint32_t)((uint64_t)128 * b - (uint64_t)c * fl);
    p.p3 = c;
    return p;
}

void si_pack(const si_ms *p, uint8_t extra, uint8_t r[8]) {
    r[0] = (uint8_t)(p->p3 >> 8);
    r[1] = (uint8_t)p->p3;
    r[2] = (uint8_t)(extra | ((p->p1 >> 16) & 0x03));
    r[3] = (uint8_t)(p->p1 >> 8);
    r[4] = (uint8_t)p->p1;
    r[5] = (uint8_t)(((p->p3 >> 12) & 0xF0) | ((p->p2 >> 16) & 0x0F));
    r[6] = (uint8_t)(p->p2 >> 8);
    r[7] = (uint8_t)p->p2;
}

int si_plan_make(si_plan *pl, si_target target, double xtal_hz, double f0_hz) {
    memset(pl, 0, sizeof *pl);
    pl->target = target;
    pl->xtal_hz = xtal_hz;
    pl->f0_req_hz = f0_hz;
    if (xtal_hz < 10e6 || xtal_hz > 40e6 || f0_hz < 1e6 || f0_hz > 100e6)
        return -1;
    if (target == SI_TARGET_PLL) {
        // largest even integer output divider that keeps the VCO in 600..875 MHz
        // (away from the 900 MHz limit)
        uint32_t m = (uint32_t)floor(875e6 / f0_hz);
        if (m & 1u)
            m--;
        if (m < 8 || m > 2048 || f0_hz * m < 600e6)
            return -1;
        double mult = f0_hz * m / xtal_hz;
        if (mult < 15.0 || mult > 90.0)
            return -1;
        pl->ms_a = m;
        pl->ms_b = 0;
        pl->ms_c = 1;
        pl->pll_a = (uint32_t)floor(mult);
        pl->pll_c = SI_C_MAX;
        double b = floor((mult - pl->pll_a) * SI_C_MAX + 0.5);
        if (b >= SI_C_MAX)
            return -1;
        pl->pll_b = (uint32_t)b;
        pl->b0 = pl->pll_b;
        pl->vco_hz = xtal_hz * (pl->pll_a + (double)pl->pll_b / pl->pll_c);
        pl->f0_hz = pl->vco_hz / m;
        pl->lsb_hz = xtal_hz / ((double)SI_C_MAX * m);
        return 0;
    }
    // integer PLL, fractional MS0 whose fraction lies well inside (0, 1), so that
    // updates of a few kHz never change the integer part
    for (uint32_t mult = 90; mult >= 15; mult--) {
        double vco = xtal_hz * mult;
        if (vco > 875e6 || vco < 600e6)   // keep away from the 900 MHz limit
            continue;
        double d = vco / f0_hz;
        double fr = d - floor(d);
        if (d < 8.0 || d > 2048.0 || fr < 0.2 || fr > 0.8)
            continue;
        pl->pll_a = mult;
        pl->pll_b = 0;
        pl->pll_c = 1;
        pl->ms_a = (uint32_t)floor(d);
        pl->ms_c = SI_C_MAX;
        pl->ms_b = (uint32_t)floor(fr * SI_C_MAX + 0.5);
        pl->b0 = pl->ms_b;
        pl->vco_hz = vco;
        pl->f0_hz = vco / (pl->ms_a + (double)pl->ms_b / pl->ms_c);
        pl->lsb_hz = -pl->f0_hz * pl->f0_hz / (vco * SI_C_MAX);
        return 0;
    }
    return -1;
}

uint8_t si_update_base(const si_plan *pl) {
    return pl->target == SI_TARGET_PLL ? 26 : 42;
}

double si_freq_for_b(const si_plan *pl, uint32_t b) {
    if (pl->target == SI_TARGET_PLL)
        return pl->xtal_hz * (pl->pll_a + (double)b / SI_C_MAX) / pl->ms_a;
    return pl->vco_hz / (pl->ms_a + (double)b / SI_C_MAX);
}

int si_b_for_freq(const si_plan *pl, double f_hz, uint32_t *b) {
    double x;
    if (pl->target == SI_TARGET_PLL)
        x = (f_hz * pl->ms_a / pl->xtal_hz - pl->pll_a) * SI_C_MAX;
    else
        x = (pl->vco_hz / f_hz - pl->ms_a) * SI_C_MAX;
    x = floor(x + 0.5);
    if (x < 0.0 || x >= (double)SI_C_MAX)
        return -1;
    *b = (uint32_t)x;
    return 0;
}

void si_update_regs(const si_plan *pl, uint32_t b, uint8_t r[8]) {
    si_ms p;
    if (pl->target == SI_TARGET_PLL)
        p = si_encode(pl->pll_a, b, SI_C_MAX);
    else
        p = si_encode(pl->ms_a, b, SI_C_MAX);
    si_pack(&p, 0, r);   // MS0: R divider 1, no DIVBY4
}

static int put(uint8_t pairs[][2], int n, int max, uint8_t reg, uint8_t val) {
    if (n < max) {
        pairs[n][0] = reg;
        pairs[n][1] = val;
    }
    return n + 1;
}

int si_init_sequence(const si_plan *pl, int drive, int load, uint8_t pairs[][2], int max) {
    int n = 0;
    uint8_t r[8];
    n = put(pairs, n, max, 3, 0xFF);                      // all outputs off
    for (uint8_t reg = 16; reg <= 23; reg++)
        n = put(pairs, n, max, reg, 0x80);                // power down all output drivers
    n = put(pairs, n, max, 149, 0x00);                    // spread spectrum off
    n = put(pairs, n, max, 15, 0x00);                     // both PLLs from the crystal
    n = put(pairs, n, max, 183, (uint8_t)(((load & 3) << 6) | 0x12));   // crystal load capacitance
    si_ms p = si_encode(pl->pll_a, pl->pll_b, pl->pll_c);
    si_pack(&p, 0, r);
    for (int i = 0; i < 8; i++)
        n = put(pairs, n, max, (uint8_t)(26 + i), r[i]);  // PLLA
    p = si_encode(pl->ms_a, pl->ms_b, pl->ms_c);
    si_pack(&p, 0, r);
    for (int i = 0; i < 8; i++)
        n = put(pairs, n, max, (uint8_t)(42 + i), r[i]);  // MS0, R0 = 1
    n = put(pairs, n, max, 165, 0x00);                    // CLK0 phase offset 0
    // CLK6 control also carries FBA_INT (integer mode of PLLA)
    n = put(pairs, n, max, 22, (uint8_t)(0x80 | (pl->target == SI_TARGET_MS ? 0x40 : 0x00)));
    // CLK0: powered up, MS0 integer mode for the PLL target, source PLLA, MultiSynth 0, drive
    uint8_t clk0 = (uint8_t)(0x0C | (drive & 3) | (pl->target == SI_TARGET_PLL ? 0x40 : 0x00));
    n = put(pairs, n, max, 16, clk0);
    n = put(pairs, n, max, 177, 0xAC);                    // PLL reset
    n = put(pairs, n, max, 3, 0xFE);                      // CLK0 on
    return n;
}
