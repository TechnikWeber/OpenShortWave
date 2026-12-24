// Si5351A register arithmetic and frequency plans, see si5351.h. si_encode and si_pack come from the quick
// test (firmware/si5351-quicktest), which verified them on the bench.
// SPDX-License-Identifier: MIT
#include "si5351.h"

#include <math.h>
#include <stdio.h>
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

static int fit(si_clk *c, double f_hz, uint32_t ms) {
    if (ms < 6 || ms > 2048 || (ms & 1u))
        return -1;
    double vco = f_hz * ms;
    if (vco < SI_VCO_LO || vco > SI_VCO_HI)
        return -1;
    double mult = vco / c->xtal_hz;
    uint32_t a = (uint32_t)floor(mult);
    double b = floor((mult - a) * SI_C_MAX + 0.5);
    if (b >= SI_C_MAX) {
        a++;
        b = 0.0;
    }
    if (a < 15 || a > 90)
        return -1;
    c->ms = ms;
    c->a = a;
    c->b = (uint32_t)b;
    c->vco_hz = c->xtal_hz * (a + b / SI_C_MAX);
    c->f_hz = c->vco_hz / ms;
    return 0;
}

int si_clk_plan(si_clk *c, double xtal_hz, double f_hz, uint32_t keep_ms) {
    if (xtal_hz < 10e6 || xtal_hz > 40e6 || !(f_hz > 0.0))
        return -1;
    si_clk t = *c;
    t.xtal_hz = xtal_hz;
    if (keep_ms && fit(&t, f_hz, keep_ms) == 0) {
        *c = t;
        return 0;
    }
    uint32_t ms = 2u * (uint32_t)floor(SI_VCO_MID / f_hz / 2.0 + 0.5);
    if (ms < 6)
        ms = 6;
    if (fit(&t, f_hz, ms) == 0 || fit(&t, f_hz, ms + 2) == 0 || (ms > 6 && fit(&t, f_hz, ms - 2) == 0)) {
        *c = t;
        return 0;
    }
    return -1;
}

int si_clk_retune(si_clk *c, double f_hz) {
    if (!(f_hz > 0.0))
        return -1;
    return fit(c, f_hz, c->ms);
}

double si_clk_window_hz(const si_clk *c) {
    double span = 2.0 * c->xtal_hz, r = fmod(c->vco_hz, span);
    return (r < span - r ? r : span - r) / c->ms;
}

static bool tx_window_ok(const si_clk *c) {
    return si_clk_window_hz(c) >= SI_TX_DEV_HZ + SI_TX_MARGIN_HZ / c->ms;
}

int si_clk_plan_tx(si_clk *c, double xtal_hz, double f_hz, uint32_t keep_ms) {
    if (xtal_hz < 10e6 || xtal_hz > 40e6 || !(f_hz > 0.0))
        return -1;
    si_clk t = *c;
    t.xtal_hz = xtal_hz;
    if (keep_ms && fit(&t, f_hz, keep_ms) == 0 && tx_window_ok(&t)) {
        *c = t;
        return 0;
    }
    // the divider nearest the middle of the VCO's range, then its neighbours outwards
    int ms0 = 2 * (int)floor(SI_VCO_MID / f_hz / 2.0 + 0.5);
    for (int k = 0; k <= 16; k++) {
        int ms = ms0 + (k & 1 ? -1 : 1) * 2 * ((k + 1) / 2);
        if (ms >= 6 && fit(&t, f_hz, (uint32_t)ms) == 0 && tx_window_ok(&t)) {
            *c = t;
            return 0;
        }
    }
    return -1;
}

double si_clk_step_hz(const si_clk *c) {
    return c->xtal_hz / SI_C_MAX / c->ms;
}

void si_pll_regs(const si_clk *c, uint8_t r[8]) {
    si_ms p = si_encode(c->a, c->b, SI_C_MAX);
    si_pack(&p, 0, r);
}

void si_ms_regs(uint32_t ms, uint8_t r[8]) {
    si_ms p = si_encode(ms, 0, 1);
    si_pack(&p, 0, r);
}

uint8_t si_clk_ctrl(bool pll_b, int drive) {
    return (uint8_t)(0x40 | (pll_b ? 0x20 : 0x00) | 0x0C | (drive & 3));
}

static int put(uint8_t pairs[][2], int n, int max, uint8_t reg, uint8_t val) {
    if (n < max) {
        pairs[n][0] = reg;
        pairs[n][1] = val;
    }
    return n + 1;
}

int si_init_pairs(const si_clk *rx, const si_clk *tx, int drive_rx, int drive_tx, int load, uint8_t pairs[][2],
                  int max) {
    int n = 0;
    uint8_t r[8];
    n = put(pairs, n, max, SI_REG_OE, 0xFF);              // every output off
    for (uint8_t reg = SI_REG_CLK0; reg <= SI_REG_CLK7; reg++)
        n = put(pairs, n, max, reg, 0x80);                // every driver powered down, FBA_INT = FBB_INT = 0
    n = put(pairs, n, max, SI_REG_SSC, 0x00);             // spread spectrum off
    n = put(pairs, n, max, SI_REG_PLL_SRC, 0x00);         // both PLLs from the crystal
    n = put(pairs, n, max, SI_REG_XTAL_LOAD, (uint8_t)(((load & 3) << 6) | 0x12));
    si_pll_regs(rx, r);
    for (int i = 0; i < 8; i++)
        n = put(pairs, n, max, (uint8_t)(SI_REG_PLLA + i), r[i]);
    si_pll_regs(tx, r);
    for (int i = 0; i < 8; i++)
        n = put(pairs, n, max, (uint8_t)(SI_REG_PLLB + i), r[i]);
    si_ms_regs(rx->ms, r);
    for (int i = 0; i < 8; i++)
        n = put(pairs, n, max, (uint8_t)(SI_REG_MS0 + i), r[i]);
    si_ms_regs(tx->ms, r);
    for (int i = 0; i < 8; i++)
        n = put(pairs, n, max, (uint8_t)(SI_REG_MS2 + i), r[i]);
    n = put(pairs, n, max, SI_REG_PHASE0, 0x00);
    n = put(pairs, n, max, SI_REG_PHASE2, 0x00);
    n = put(pairs, n, max, SI_REG_CLK0, si_clk_ctrl(false, drive_rx));
    n = put(pairs, n, max, SI_REG_CLK2, si_clk_ctrl(true, drive_tx));
    n = put(pairs, n, max, SI_REG_PLL_RESET, 0xAC);       // reset both PLLs
    n = put(pairs, n, max, SI_REG_STICKY, 0x00);          // clear the latched status bits
    n = put(pairs, n, max, SI_REG_OE, SI_OE_RX);          // CLK0 on, CLK2 waits for the transmitter
    return n;
}

const char *si_status_text(uint8_t st, char *buf, int size) {
    static const struct {
        uint8_t bit;
        const char *name;
    } bits[] = {{SI_ST_SYS_INIT, "SYS_INIT"}, {SI_ST_LOL_B, "LOL_B"}, {SI_ST_LOL_A, "LOL_A"}, {SI_ST_LOS, "LOS"}};
    if (size <= 0)
        return buf;
    buf[0] = '\0';
    int len = 0;
    for (unsigned i = 0; i < sizeof bits / sizeof bits[0]; i++) {
        if (st & bits[i].bit) {
            int w = snprintf(buf + len, (size_t)(size - len), "%s%s", len ? " " : "", bits[i].name);
            if (w < 0 || w >= size - len)
                break;
            len += w;
        }
    }
    if (!len)
        snprintf(buf, (size_t)size, "ok");
    return buf;
}
