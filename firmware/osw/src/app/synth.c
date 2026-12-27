// Si5351 driver, see synth.h.
// SPDX-License-Identifier: MIT
#include "synth.h"

#include <string.h>

#include "hal.h"

#define DRIVE_RX 3   // 8 mA into the 74LVC74A
#define DRIVE_TX 3
#define XTAL_LOAD 3  // 10 pF (TCXO: the load setting does not matter)

static bool wr(synth_t *s, uint8_t reg, const uint8_t *d, int n) {
    s->writes++;
    if (!hal_si_write(reg, d, n)) {
        s->errors++;
        s->ok = false;
        return false;
    }
    return true;
}

static bool wr1(synth_t *s, uint8_t reg, uint8_t v) {
    return wr(s, reg, &v, 1);
}

// After a PLL reset the Si5351 needs milliseconds to lock again: on the bench Pico's module a `si status` sent with
// `freq` to another band found LOL_B, one 20 ms later never. Wait for it, so that the status is fresh when the
// caller goes on: a CAT packet may set a frequency on another band and key at once (app_tx_request), and the
// transmitter must not start on a PLL still finding its frequency. Only the status register: its sticky bits stay
// for app_poll's log. A PLL not locked after SETTLE_MS stays so in the status, and the protection refuses.
#define SETTLE_MS 30
static void settle(synth_t *s) {
    hal_delay_ms(2);   // at least a millisecond: LOL shows the reset
    for (int ms = 2;; ms++) {
        uint8_t st;
        if (!hal_si_read(SI_REG_STATUS, &st, 1)) {
            s->errors++;
            return;
        }
        s->status = st;
        if (!(st & (SI_ST_SYS_INIT | SI_ST_LOL_A | SI_ST_LOL_B)) || ms >= SETTLE_MS)
            return;
        hal_delay_ms(1);
    }
}

// Write a plan: PLL registers, and if the divider changed also the MultiSynth and a PLL reset, then wait for the lock.
static bool apply(synth_t *s, const si_clk *c, bool pll_b, bool new_ms) {
    uint8_t r[8];
    si_pll_regs(c, r);
    if (!wr(s, pll_b ? SI_REG_PLLB : SI_REG_PLLA, r, 8))
        return false;
    if (new_ms) {
        si_ms_regs(c->ms, r);
        if (!wr(s, pll_b ? SI_REG_MS2 : SI_REG_MS0, r, 8))
            return false;
        s->resets++;
        if (!wr1(s, SI_REG_PLL_RESET, pll_b ? 0x8C : 0x2C))
            return false;
        settle(s);
    }
    return true;
}

bool synth_init(synth_t *s, double xtal_hz, double rx_lo_hz, double tx_hz, bool powered) {
    memset(s, 0, sizeof *s);
    s->xtal_hz = xtal_hz;
    s->present = powered && hal_si_probe(SI5351_ADDR);
    if (si_clk_plan(&s->rx, xtal_hz, 4.0 * rx_lo_hz, 0) || si_clk_plan_tx(&s->tx, xtal_hz, tx_hz, 0))
        return false;
    if (!s->present)
        return false;
    uint8_t pairs[64][2];
    int n = si_init_pairs(&s->rx, &s->tx, DRIVE_RX, DRIVE_TX, XTAL_LOAD, pairs, 64);
    if (n > 64)
        return false;
    s->ok = true;
    for (int i = 0; i < n; i++)
        if (!wr1(s, pairs[i][0], pairs[i][1]))
            return false;
    hal_delay_ms(2);   // PLL lock
    synth_poll_status(s);
    return s->ok;
}

bool synth_set_rx(synth_t *s, double lo_hz) {
    si_clk c = s->rx;
    if (si_clk_plan(&c, s->xtal_hz, 4.0 * lo_hz, s->rx.ms))
        return false;
    bool new_ms = c.ms != s->rx.ms;
    if (!apply(s, &c, false, new_ms))
        return false;
    s->rx = c;
    s->ok = true;
    return true;
}

bool synth_set_tx(synth_t *s, double hz) {
    si_clk c = s->tx;
    if (si_clk_plan_tx(&c, s->xtal_hz, hz, s->tx.ms))
        return false;
    bool new_ms = c.ms != s->tx.ms;
    if (!apply(s, &c, true, new_ms))
        return false;
    s->tx = c;
    s->ok = true;
    return true;
}

bool synth_clk2(synth_t *s, bool on) {
    if (!wr1(s, SI_REG_OE, on ? SI_OE_RXTX : SI_OE_RX))
        return false;
    s->clk2_on = on;
    return true;
}

bool synth_set_xtal(synth_t *s, double xtal_hz) {
    si_clk rx = s->rx, tx = s->tx;
    if (si_clk_plan(&rx, xtal_hz, s->rx.f_hz, s->rx.ms) || si_clk_plan_tx(&tx, xtal_hz, s->tx.f_hz, s->tx.ms))
        return false;
    s->xtal_hz = xtal_hz;
    bool ok = apply(s, &rx, false, rx.ms != s->rx.ms) && apply(s, &tx, true, tx.ms != s->tx.ms);
    s->rx = rx;
    s->tx = tx;
    return ok;
}

bool synth_poll_status(synth_t *s) {
    uint8_t st[2];
    if (!hal_si_read(SI_REG_STATUS, st, 2)) {
        s->errors++;
        return false;
    }
    s->status = st[0];
    uint8_t latched = st[1] & 0xF0;   // the low bits of register 1 are not status bits
    s->sticky |= latched;
    if (latched)
        wr1(s, SI_REG_STICKY, 0);
    return true;
}

bool synth_locked(const synth_t *s) {
    return s->present && s->ok && !(s->status & (SI_ST_SYS_INIT | SI_ST_LOL_A | SI_ST_LOL_B | SI_ST_LOS));
}

double synth_rx_lo_hz(const synth_t *s) {
    return s->rx.f_hz / 4.0;
}
