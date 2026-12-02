// PC tests of the hardware-independent firmware parts: Si5351 register
// arithmetic, I2C waveform, update schedules, helpers.
// Build and run: make -C firmware/si5351-quicktest/test check
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cmdcfg.h"
#include "i2c_wave.h"
#include "sched.h"
#include "si5351_regs.h"
#include "util.h"

static int fails, checks;

static void check(int ok, const char *fmt, ...) {
    checks++;
    if (ok)
        return;
    fails++;
    va_list ap;
    va_start(ap, fmt);
    printf("FAIL: ");
    vprintf(fmt, ap);
    printf("\n");
    va_end(ap);
}

// ---------------------------------------------------------------- registers

static double ratio_from_regs(const uint8_t r[8]) {
    uint32_t p1 = ((uint32_t)(r[2] & 3) << 16) | ((uint32_t)r[3] << 8) | r[4];
    uint32_t p2 = ((uint32_t)(r[5] & 15) << 16) | ((uint32_t)r[6] << 8) | r[7];
    uint32_t p3 = ((uint32_t)(r[5] >> 4) << 16) | ((uint32_t)r[0] << 8) | r[1];
    return (p1 + 512 + (double)p2 / p3) / 128.0;
}

static void test_registers(void) {
    uint8_t r[8];
    si_ms p = si_encode(36, 0, 1);
    si_pack(&p, 0, r);
    const uint8_t e1[8] = {0x00, 0x01, 0x00, 0x10, 0x00, 0x00, 0x00, 0x00};
    check(!memcmp(r, e1, 8), "integer multiplier 36 packs to the AN619 values");
    p = si_encode(34, 83886, SI_C_MAX);
    check(p.p1 == 3850 && p.p2 == 251658 && p.p3 == SI_C_MAX, "P1/P2/P3 of 34 + 83886/1048575");
    si_pack(&p, 0, r);
    const uint8_t e2[8] = {0xFF, 0xFF, 0x00, 0x0F, 0x0A, 0xF3, 0xD7, 0x0A};
    check(!memcmp(r, e2, 8), "fractional multiplier packs correctly");
    check(fabs(ratio_from_regs(r) - (34 + 83886.0 / SI_C_MAX)) < 1e-12, "registers decode to a + b/c");

    si_plan pl;
    check(!si_plan_make(&pl, SI_TARGET_PLL, 25e6, 14.2e6), "PLL plan for 14.2 MHz, 25 MHz crystal");
    check(pl.ms_a == 60 && pl.pll_a == 34, "PLL plan: MS0 = 60, PLL integer part 34 (got %u, %u)",
          pl.ms_a, pl.pll_a);
    check(fabs(pl.vco_hz - 852e6) < 1.0, "PLL plan: VCO 852 MHz");
    check(fabs(pl.f0_hz - 14.2e6) < fabs(pl.lsb_hz), "PLL plan: f0 within one step (%.4f Hz off)",
          pl.f0_hz - 14.2e6);
    check(fabs(pl.lsb_hz - 0.3974) < 1e-3, "PLL plan: 0.397 Hz per step (%.5f)", pl.lsb_hz);
    check(si_update_base(&pl) == 26, "PLL plan updates registers 26..33");

    si_plan pm;
    check(!si_plan_make(&pm, SI_TARGET_MS, 25e6, 14.2e6), "MS plan for 14.2 MHz, 25 MHz crystal");
    double fr = pm.vco_hz / pm.f0_hz - pm.ms_a;
    check(pm.pll_b == 0 && pm.vco_hz <= 875e6 && fr > 0.2 && fr < 0.8,
          "MS plan: integer PLL, fraction inside 0.2..0.8 (VCO %.0f, frac %.3f)", pm.vco_hz, fr);
    check(si_update_base(&pm) == 42, "MS plan updates registers 42..49");
    check(pm.lsb_hz < 0 && fabs(pm.lsb_hz) < 0.5, "MS plan: step below 0.5 Hz, negative slope");

    si_plan p27;
    check(!si_plan_make(&p27, SI_TARGET_PLL, 27e6, 14.2e6), "PLL plan with a 27 MHz crystal");
    check(!si_plan_make(&p27, SI_TARGET_MS, 27e6, 14.2e6), "MS plan with a 27 MHz crystal");

    // numerator <-> frequency, and the update registers decode to the frequency
    const si_plan *plans[2] = {&pl, &pm};
    for (int k = 0; k < 2; k++) {
        const si_plan *q = plans[k];
        double worst = 0, worst_reg = 0;
        for (int i = -100; i <= 100; i++) {
            double f = q->f0_hz + i * 113.7;
            uint32_t b;
            if (si_b_for_freq(q, f, &b)) {
                check(0, "frequency %+.0f Hz inside the update range", f - q->f0_hz);
                continue;
            }
            double err = fabs(si_freq_for_b(q, b) - f);
            if (err > worst)
                worst = err;
            uint8_t rr[8];
            si_update_regs(q, b, rr);
            double ratio = ratio_from_regs(rr);
            double fx = q->target == SI_TARGET_PLL ? q->xtal_hz * ratio / q->ms_a : q->vco_hz / ratio;
            double er = fabs(fx - si_freq_for_b(q, b));
            if (er > worst_reg)
                worst_reg = er;
        }
        check(worst <= fabs(q->lsb_hz) * 0.5001 + 1e-6, "plan %d: rounding within half a step (%.4f)",
              k, worst);
        check(worst_reg < 1e-6, "plan %d: registers give the frequency (%.2e Hz)", k, worst_reg);
    }
    uint32_t b;
    check(si_b_for_freq(&pl, pl.f0_hz + 500e3, &b) == -1, "500 kHz offset is out of range");

    uint8_t pairs[64][2];
    int n = si_init_sequence(&pl, 3, 3, pairs, 64);
    check(n > 20 && n <= 64, "init sequence length %d", n);
    check(pairs[0][0] == 3 && pairs[0][1] == 0xFF, "init starts by disabling the outputs");
    check(pairs[n - 1][0] == 3 && pairs[n - 1][1] == 0xFE, "init ends by enabling CLK0");
    int found16 = 0;
    for (int i = 0; i < n; i++)
        if (pairs[i][0] == 16 && pairs[i][1] == 0x4F)
            found16 = 1;
    check(found16, "CLK0 control 0x4F: integer MS0, PLLA, MultiSynth 0, 8 mA");
}

// ---------------------------------------------------------------- waveform

typedef struct {
    int nbytes, starts, stops, errors;
    uint8_t bytes[4096];
    uint32_t commit[4096];   // falling SCL edge after each ACK
    uint32_t xfer_start[512];
    int nxfer;
    char msg[160];
} dec_t;

static void dec_err(dec_t *d, const char *m, uint32_t i) {
    if (!d->errors)
        snprintf(d->msg, sizeof d->msg, "%s at step %u", m, i);
    d->errors++;
}

// Replays the waveform on an ideal bus (released = high) and decodes it.
static void decode(const uint32_t *w, uint32_t nsteps, dec_t *d) {
    memset(d, 0, sizeof *d);
    int sda_p = 1, scl_p = 1, in_x = 0, bits = 0, ack_fall = 0;
    uint32_t cur = 0, last_rise = 0, last_fall = 0;
    for (uint32_t i = 0; i < nsteps; i++) {
        uint32_t st = (w[i >> 4] >> ((i & 15u) * 2u)) & 3u;
        int sda = !(st & WAVE_SDA_LOW), scl = !(st & WAVE_SCL_LOW);
        if (scl && scl_p && sda != sda_p) {
            if (!sda) {   // START
                if (in_x)
                    dec_err(d, "repeated START", i);
                in_x = 1;
                bits = 0;
                cur = 0;
                d->starts++;
                if (d->nxfer < 512)
                    d->xfer_start[d->nxfer++] = i;
            } else {      // STOP (the SCL rise just before it is no data bit)
                if (!in_x || bits > 1)
                    dec_err(d, "STOP inside a byte", i);
                in_x = 0;
                d->stops++;
            }
        }
        if (scl && !scl_p) {   // rising edge
            if (in_x && i - last_fall < 3)
                dec_err(d, "SCL low for less than 3 steps", i);
            last_rise = i;
            if (in_x) {
                bits++;
                if (bits <= 8) {
                    cur = (cur << 1) | (uint32_t)sda;
                } else {
                    if (!sda)
                        dec_err(d, "ACK slot not released", i);
                    d->bytes[d->nbytes] = (uint8_t)cur;
                    bits = 0;
                    cur = 0;
                    ack_fall = 1;
                }
            }
        }
        if (!scl && scl_p) {   // falling edge
            if (in_x && d->nbytes + bits > 0 && i - last_rise != 2 && (bits || ack_fall))
                dec_err(d, "SCL high for other than 2 steps", i);
            last_fall = i;
            if (ack_fall) {
                d->commit[d->nbytes] = i;
                d->nbytes++;
                ack_fall = 0;
            }
        }
        sda_p = sda;
        scl_p = scl;
    }
    if (in_x)
        dec_err(d, "transfer not closed", nsteps);
}

static uint32_t wbuf[1 << 15];

static void test_waveform(void) {
    wave_t w;
    wave_init(&w, wbuf, 1u << 15);
    const uint8_t msg[6] = {0xC0, 30, 0x0A, 0xF3, 0xD7, 0x0A};
    check(!wave_idle_until(&w, 10), "idle prefix");
    check(!wave_xfer(&w, msg, 6), "transfer fits");
    check(w.n_steps == 10 + wave_xfer_steps(6), "transfer length %u steps", w.n_steps - 10);
    check(wave_xfer_steps(6) == 281, "6-byte transfer = 281 steps (56 us at 1 MHz)");
    check(!wave_finish(&w, 2), "finish");
    check(w.n_steps % 16 == 0, "finished on a word boundary");
    dec_t d;
    decode(wbuf, w.n_steps, &d);
    check(!d.errors, "waveform decodes cleanly: %s", d.msg);
    check(d.starts == 1 && d.stops == 1 && d.nbytes == 6, "one transfer of 6 bytes (%d/%d/%d)",
          d.starts, d.stops, d.nbytes);
    check(!memcmp(d.bytes, msg, 6), "bytes survive the round trip");
    check(d.commit[5] == 10 + wave_commit_offset(6), "commit point = SCL fall after last ACK (%u vs %u)",
          d.commit[5], 10 + wave_commit_offset(6));
    check(d.xfer_start[0] == 10, "transfer starts at its first step (%u)", d.xfer_start[0]);
}

// ---------------------------------------------------------------- schedules

static sched_update ups[1024];

static int build(const char *args, si_target tgt, sched_cfg *c, sched_info *in, si_plan *pl,
                 char *err) {
    uint32_t clkdiv;
    si_plan_make(pl, tgt, 25e6, 14.2e6);
    if (cmd_parse_sched(args, 150e6, c, &clkdiv, err, 160))
        return -1;
    return sched_build(c, pl, ups, 1024, in, err, 160);
}

static void check_wave_matches(const sched_info *in, const char *name) {
    wave_t w;
    wave_init(&w, wbuf, 1u << 15);
    int e = sched_wave(ups, in, &w);
    check(!e, "%s: waveform fits", name);
    if (e)
        return;
    check(w.n_steps == (uint32_t)in->loop_periods * in->period_steps, "%s: loop length", name);
    check(w.n_steps % 16 == 0, "%s: loop is whole words (%d periods)", name, in->loop_periods);
    static dec_t d;
    decode(wbuf, w.n_steps, &d);
    check(!d.errors, "%s: decodes cleanly: %s", name, d.msg);
    check(d.nxfer == in->n * in->loop_periods, "%s: %d transfers (got %d)", name,
          in->n * in->loop_periods, d.nxfer);
    // every transfer: address, register, data, and its commit point
    int bi = 0, ok = 1, okc = 1;
    for (int i = 0; i < in->n && ok; i++) {
        if (d.bytes[bi] != 0xC0 || d.bytes[bi + 1] != ups[i].first_reg ||
            memcmp(d.bytes + bi + 2, ups[i].data, ups[i].ndata))
            ok = 0;
        bi += 2 + ups[i].ndata;
        if (d.commit[bi - 1] != ups[i].commit)
            okc = 0;
    }
    check(ok, "%s: transfers carry the scheduled bytes", name);
    check(okc, "%s: commit points on the scheduled steps", name);
}

static void test_schedules(void) {
    sched_cfg c;
    sched_info in;
    si_plan pl;
    char err[160];
    const double TWO_PI = 6.283185307179586;

    // uniform two-tone at 16 kS/s, 1 MHz I2C
    int e = build("pattern=twotone rate=16000 timing=uniform speed=1000000", SI_TARGET_PLL, &c, &in, &pl, err);
    check(!e, "two-tone 16 kS/s schedule: %s", err);
    if (!e) {
        check(in.n == 160, "160 updates per 10 ms (%d)", in.n);
        check(in.period_steps == 50000 && in.loop_periods == 1, "50000 steps per period");
        check(in.max_dev_hz > 5000 && in.max_dev_hz < 12000, "largest offset %.0f Hz", in.max_dev_hz);
        // closed loop: the phase reached at every update instant is the target
        double worst = 0;
        for (int i = 0; i < in.n; i++) {
            double tn = (i + 1 < in.n) ? ups[i + 1].t : ups[0].t + c.period_s;
            double reached = ups[i].phi + TWO_PI * ups[i].f_off * (tn - ups[i].t);
            double tg = sched_target_phase(&c, tn);
            double er = fabs(sched_wrap(reached - tg));
            if (er > worst)
                worst = er;
        }
        check(worst < 2e-4, "phase target reached at every update (worst %.2e rad)", worst);
        check_wave_matches(&in, "two-tone 16k");
    }

    // null-synchronous: one update interval centred on every envelope null
    e = build("pattern=twotone rate=16000 timing=nullsync speed=1000000 toff_us=37", SI_TARGET_PLL, &c, &in, &pl, err);
    check(!e, "null-synchronous schedule: %s", err);
    if (!e) {
        check(in.n >= 140 && in.n <= 160, "null-synchronous: %d updates (about 5 %% fewer)", in.n);
        int centred = 0;
        for (int k = 0; k < 12; k++) {
            double tn = (k + 0.5) / 1200.0 - c.t_off;
            if (tn < 0)
                tn += c.period_s;
            for (int i = 0; i < in.n; i++) {
                double a = ups[i].t, b = (i + 1 < in.n) ? ups[i + 1].t : ups[0].t + c.period_s;
                double mid = 0.5 * (a + b);
                if (fabs(mid - tn) < 0.25e-6 && fabs((b - a) - 62.5e-6) < 0.25e-6)
                    centred++;
            }
        }
        check(centred == 12, "all 12 nulls sit in the middle of an update interval (%d)", centred);
        check_wave_matches(&in, "null-synchronous");
    }

    // an update instant exactly at the period end (t_off = 0) wraps to step 0
    e = build("pattern=twotone rate=16000 timing=nullsync", SI_TARGET_PLL, &c, &in, &pl, err);
    check(!e, "null-synchronous with an update at the period end: %s", err);

    // fixed 4-byte writes from register 30 (as QMX and uSDX do)
    e = build("pattern=twotone rate=16000 write=fixed first=30", SI_TARGET_PLL, &c, &in, &pl, err);
    check(!e, "fixed writes from register 30: %s", err);
    if (!e)
        check(in.bytes_hist[4] == in.n, "every update writes 4 bytes");
    e = build("pattern=twotone rate=16000 write=fixed first=31", SI_TARGET_PLL, &c, &in, &pl, err);
    check(e && strstr(err, "register 30"), "writes from 31 are refused when P1 changes (%s)", err);

    // 400 kHz I2C cannot carry 16 kS/s
    e = build("pattern=twotone rate=16000 speed=400000", SI_TARGET_PLL, &c, &in, &pl, err);
    check(e && strstr(err, "does not fit"), "400 kHz at 16 kS/s is refused (%s)", err);
    e = build("pattern=twotone rate=7000 speed=400000 write=fixed first=30", SI_TARGET_PLL, &c, &in, &pl, err);
    check(!e, "400 kHz at 7 kS/s fits: %s", err);

    // 1.5 MHz: 75000 steps per period, the loop needs two periods
    e = build("pattern=twotone rate=20000 speed=1500000", SI_TARGET_PLL, &c, &in, &pl, err);
    check(!e, "1.5 MHz at 20 kS/s: %s", err);
    if (!e) {
        check(in.loop_periods == 2, "1.5 MHz loop holds two periods (%d)", in.loop_periods);
        check_wave_matches(&in, "1.5 MHz");
    }

    // steps pattern and the output-divider target
    e = build("pattern=steps df=5000 n=16", SI_TARGET_MS, &c, &in, &pl, err);
    check(!e, "steps on MS0: %s", err);
    if (!e) {
        check(in.n == 16 && fabs(ups[0].f_off - 5000) < 1 && fabs(ups[1].f_off) < 1, "steps alternate +5 kHz / 0");
        check(ups[0].first_reg >= 42 && ups[0].first_reg <= 49, "MS target writes registers 42..49");
        check_wave_matches(&in, "steps on MS0");
    }
    e = build("pattern=fm fm=1000 beta=2.405 rate=16000", SI_TARGET_PLL, &c, &in, &pl, err);
    check(!e, "FM pattern: %s", err);
    if (!e)
        check(fabs(in.max_dev_hz - 2405) < 400, "FM deviation about 2.4 kHz (%.0f)", in.max_dev_hz);
}

// ---------------------------------------------------------------- helpers

static void test_util(void) {
    check(crc32_update(0, "123456789", 9) == 0xCBF43926u, "CRC-32 check value");
    uint32_t c = crc32_update(0, "1234", 4);
    check(crc32_update(c, "56789", 5) == 0xCBF43926u, "CRC-32 in pieces");
    char v[16];
    check(kv_str("stream rate=16000 timing=nullsync", "timing", v, 16) && !strcmp(v, "nullsync"), "kv_str");
    check(kv_double("x rate=16000", "rate", 0) == 16000, "kv_double");
    check(kv_long("x n=0x10", "n", 0) == 16, "kv_long hex");
    check(kv_double("x rates=5", "rate", 7) == 7, "keys must match exactly");
}

int main(void) {
    test_registers();
    test_waveform();
    test_schedules();
    test_util();
    printf("%d checks, %d failed\n", checks, fails);
    return fails ? 1 : 0;
}
