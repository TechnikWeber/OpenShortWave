// Si5351 register arithmetic and frequency plans.
// SPDX-License-Identifier: MIT
#include <string.h>

#include "si5351.h"
#include "test.h"

static double ratio_from_regs(const uint8_t r[8]) {
    uint32_t p1 = ((uint32_t)(r[2] & 3) << 16) | ((uint32_t)r[3] << 8) | r[4];
    uint32_t p2 = ((uint32_t)(r[5] & 15) << 16) | ((uint32_t)r[6] << 8) | r[7];
    uint32_t p3 = ((uint32_t)(r[5] >> 4) << 16) | ((uint32_t)r[0] << 8) | r[1];
    return (p1 + 512 + (double)p2 / p3) / 128.0;
}

static void check_plan(double f, uint32_t keep) {
    si_clk c = {0};
    int rc = si_clk_plan(&c, SI_XTAL_HZ, f, keep);
    CHECK(rc == 0, "plan for %.0f Hz", f);
    if (rc)
        return;
    CHECK(c.ms >= 6 && !(c.ms & 1), "even output divider for %.0f Hz (%u)", f, c.ms);
    CHECK(c.vco_hz >= SI_VCO_LO && c.vco_hz <= SI_VCO_HI, "VCO in range for %.0f Hz (%.0f)", f, c.vco_hz);
    CHECK(NEAR(c.f_hz, f, 0.51 * si_clk_step_hz(&c)), "%.0f Hz set within half a step (%.3f)", f, c.f_hz - f);
    uint8_t r[8];
    si_pll_regs(&c, r);
    CHECK(NEAR(ratio_from_regs(r), c.a + (double)c.b / SI_C_MAX, 1e-9), "PLL registers of %.0f Hz", f);
}

void test_si5351(void) {
    uint8_t r[8];
    si_ms p = si_encode(36, 0, 1);
    si_pack(&p, 0, r);
    const uint8_t e1[8] = {0x00, 0x01, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00};
    CHECK(!memcmp(r, e1, 8), "integer multiplier 36 packs to the AN619 values");
    p = si_encode(34, 83886, SI_C_MAX);
    CHECK(p.p1 == 3850 && p.p2 == 251658 && p.p3 == SI_C_MAX, "P1/P2/P3 of 34 + 83886/1048575");

    // receive LO (4 x f) across the receive range, transmit carrier on every transmit band
    const double rx[] = {2.5e6, 3.5e6, 3.8e6, 4.0e6, 7.0e6, 7.3e6, 10.1e6, 14.0e6, 14.35e6, 18.1e6,
                         21.2e6, 24.9e6, 26.965e6, 27.405e6, 28.0e6, 29.7e6, 33e6};
    for (unsigned i = 0; i < sizeof rx / sizeof rx[0]; i++)
        check_plan(4.0 * rx[i], 0);
    const double tx[] = {3.5e6, 3.8e6, 7.0e6, 7.2e6, 14.0e6, 14.35e6, 26.965e6, 27.405e6, 28.0e6, 29.7e6};
    for (unsigned i = 0; i < sizeof tx / sizeof tx[0]; i++)
        check_plan(tx[i], 0);

    // 10 m: MultiSynth 6 at a PLL of 672-712.8 MHz (docs/01-architecture.md, 4.1), about 1 Hz steps
    si_clk c = {0};
    CHECK(si_clk_plan(&c, SI_XTAL_HZ, 4 * 28.85e6, 0) == 0 && c.ms == 6, "10 m receive LO on MultiSynth 6");
    CHECK(NEAR(si_clk_step_hz(&c) / 4.0, 0.99, 0.01), "10 m tunes in steps of about 1 Hz (%.3f)",
          si_clk_step_hz(&c) / 4.0);

    // tuning across a whole band keeps the output divider: no PLL reset, no mute
    const double band[][3] = {{3.65e6, 3.5e6, 4.0e6},   {7.1e6, 7.0e6, 7.3e6},   {14.175e6, 14.0e6, 14.35e6},
                              {28.85e6, 26.965e6, 29.7e6}};
    for (int b = 0; b < 4; b++) {
        si_clk k = {0};
        si_clk_plan(&k, SI_XTAL_HZ, 4 * band[b][0], 0);
        uint32_t ms = k.ms;
        CHECK(si_clk_retune(&k, 4 * band[b][1]) == 0 && k.ms == ms, "band %d: lower edge on the same divider", b);
        CHECK(si_clk_retune(&k, 4 * band[b][2]) == 0 && k.ms == ms, "band %d: upper edge on the same divider", b);
        CHECK(si_clk_plan(&k, SI_XTAL_HZ, 4 * band[b][1], ms) == 0 && k.ms == ms, "band %d: keep_ms is kept", b);
    }
    // a retune that leaves the VCO range is refused and leaves the plan alone
    si_clk k = {0};
    si_clk_plan(&k, SI_XTAL_HZ, 4 * 14.2e6, 0);
    si_clk before = k;
    CHECK(si_clk_retune(&k, 4 * 7.1e6) != 0 && !memcmp(&k, &before, sizeof k), "retune out of range refused");
    CHECK(si_clk_plan(&k, SI_XTAL_HZ, 200e6, 0) != 0, "no plan above the VCO range with MultiSynth 6");

    // the transmit plan leaves the phase path its window on every transmit band (80, 40, 20, 11 and 10 m)
    const double txb[][2] = {{3.5e6, 3.8e6}, {7.0e6, 7.2e6}, {14.0e6, 14.35e6}, {26.965e6, 27.405e6}, {28.0e6, 29.7e6}};
    int tx_bad = 0, tx_n = 0, tx_moved = 0;
    double tx_min = 1e9;
    for (int b = 0; b < 5; b++) {
        si_clk w = {0};
        for (double f = txb[b][0]; f <= txb[b][1]; f += 500.0, tx_n++) {
            uint32_t ms = w.ms;
            if (si_clk_plan_tx(&w, SI_XTAL_HZ, f, w.ms) != 0 || !NEAR(w.f_hz, f, si_clk_step_hz(&w))) {
                tx_bad++;
                continue;
            }
            tx_moved += ms && w.ms != ms;
            double win = si_clk_window_hz(&w) - SI_TX_MARGIN_HZ / w.ms;
            tx_min = win < tx_min ? win : tx_min;
        }
    }
    CHECK(tx_bad == 0 && tx_min >= SI_TX_DEV_HZ, "transmit plans on %d frequencies: %d without one, the window at "
          "least %.0f Hz (%.0f) besides the margin, %d changes of the divider", tx_n, tx_bad, tx_min, SI_TX_DEV_HZ,
          tx_moved);
    // on 20 m the usual divider 52 puts the VCO on 750 MHz at 14.4231 MHz: the transmit plan takes another one
    si_clk w = {0};
    CHECK(si_clk_plan(&w, SI_XTAL_HZ, 750e6 / 52, 0) == 0 && w.ms == 52 && si_clk_window_hz(&w) < 1.0 &&
              si_clk_plan_tx(&w, SI_XTAL_HZ, 750e6 / 52, 52) == 0 && w.ms != 52 &&
              si_clk_window_hz(&w) >= SI_TX_DEV_HZ,
          "the transmit plan avoids a VCO on a multiple of 50 MHz (divider %u, window %.0f Hz)", w.ms,
          si_clk_window_hz(&w));

    // calibrated crystal: the plan still lands on the frequency
    double xtal = SI_XTAL_HZ * (1.0 + 12.5e-6);
    CHECK(si_clk_plan(&k, xtal, 4 * 14.074e6, 0) == 0 && NEAR(k.f_hz, 4 * 14.074e6, 0.51 * si_clk_step_hz(&k)),
          "plan with a calibrated crystal");

    // start-up sequence
    si_clk crx = {0}, ctx = {0};
    si_clk_plan(&crx, SI_XTAL_HZ, 4 * 14.074e6, 0);
    si_clk_plan(&ctx, SI_XTAL_HZ, 14.074e6, 0);
    uint8_t pairs[64][2];
    int n = si_init_pairs(&crx, &ctx, 3, 3, 3, pairs, 64);
    CHECK(n > 30 && n <= 64, "init sequence length %d", n);
    CHECK(pairs[0][0] == SI_REG_OE && pairs[0][1] == 0xFF, "init starts with every output off");
    CHECK(pairs[n - 1][0] == SI_REG_OE && pairs[n - 1][1] == SI_OE_RX, "init ends with only CLK0 on");
    int reset = -1, plla = -1, pllb = -1, clk2 = -1;
    for (int i = 0; i < n; i++) {
        if (pairs[i][0] == SI_REG_PLL_RESET)
            reset = i;
        if (pairs[i][0] == SI_REG_PLLA && plla < 0)
            plla = i;
        if (pairs[i][0] == SI_REG_PLLB && pllb < 0)
            pllb = i;
        if (pairs[i][0] == SI_REG_CLK2)
            clk2 = pairs[i][1];
    }
    CHECK(reset > plla && reset > pllb && plla >= 0 && pllb >= 0, "PLLs reset after both get their dividers");
    CHECK(clk2 == 0x6F, "CLK2 from PLL B, integer MultiSynth, 8 mA (0x%02X)", clk2);
    si_pll_regs(&crx, r);
    CHECK(!memcmp(&pairs[plla][1], &r[0], 1) && pairs[plla + 7][1] == r[7], "PLL A registers in the sequence");

    char buf[40];
    CHECK(!strcmp(si_status_text(0x00, buf, sizeof buf), "ok"), "status ok");
    CHECK(!strcmp(si_status_text(0xE0, buf, sizeof buf), "SYS_INIT LOL_B LOL_A"), "status bits");
}
