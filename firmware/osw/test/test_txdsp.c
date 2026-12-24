// Tests of the transmit chain (txdsp.c) and of the PIO program that writes the Si5351 (sipio.h): the program runs
// in a small emulator of the PIO, whose bus is decoded as the Si5351 would see it; the chain's PWM words and frames
// are put together again into the RF it makes (the envelope after the converter, the phase from the frequency of
// each frame from when the Si5351 takes it), and its spectrum is measured: a two-tone, single tones on both
// sidebands, AM, FM and the keyed carrier of CW.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "si5351.h"
#include "sipio.h"
#include "test.h"
#include "txdsp.h"

#define PI_D 3.14159265358979323846
#define PWM_BITS 17
#define PIO_BITS 15
#define D_PEAK 0.9f

static uint32_t g_pwm[1u << PWM_BITS];
static uint32_t g_pio[1u << PIO_BITS];
static txd_t g_t;

// ---------------------------------------------------------------- an emulator of one PIO state machine
typedef struct {
    int pc, delay;
    uint32_t x, y, osr;
    bool sda_low, scl_low;   // the directions: true = driven low
    const uint32_t *fifo;
    int fifo_n, fifo_i;
    bool stalled;
} pio_emu;

static void emu_cycle(pio_emu *e) {
    if (e->delay > 0) {
        e->delay--;
        return;
    }
    uint16_t in = sipio_prog[e->pc];
    if (in & 0x1000u)   // side-set: SCL, at the start of the instruction even if it stalls
        e->scl_low = (in >> 11) & 1u;
    int d = (in >> 8) & 7, op = in >> 13, next = e->pc + 1;
    e->stalled = false;
    switch (op) {
    case 0: {   // JMP
        int cond = (in >> 5) & 7, addr = in & 31;
        bool jump = cond == 0 || (cond == 2 && e->x != 0) || (cond == 4 && e->y != 0);
        if (cond == 2)
            e->x--;
        if (cond == 4)
            e->y--;
        if (jump)
            next = addr;
        break;
    }
    case 3: {   // OUT, shifting left
        int dst = (in >> 5) & 7, n = in & 31 ? in & 31 : 32;
        uint32_t v = n == 32 ? e->osr : e->osr >> (32 - n);
        e->osr = n == 32 ? 0 : e->osr << n;
        if (dst == 1)
            e->x = v;
        else if (dst == 2)
            e->y = v;
        else if (dst == 4)
            e->sda_low = v & 1u;
        break;
    }
    case 4:   // PULL block
        if (e->fifo_i >= e->fifo_n) {
            e->stalled = true;
            return;
        }
        e->osr = e->fifo[e->fifo_i++];
        break;
    case 5:   // MOV: only nop
        break;
    case 7: {   // SET
        int dst = (in >> 5) & 7, v = in & 31;
        if (dst == 1)
            e->x = (uint32_t)v;
        else if (dst == 4)
            e->sda_low = v & 1;
        break;
    }
    default:
        break;
    }
    e->delay = d;
    e->pc = next >= SIPIO_LEN ? 0 : next;
}

// The bus as the Si5351 sees it: STARTs, STOPs, bits on rising SCL, and data that changes while SCL is high.
typedef struct {
    bool sda, scl;
    int starts, stops, glitches, nbits;
    uint32_t start_at[16];
    uint8_t bytes[16][SIPIO_BYTES];
    int nbytes[16];
    bool ack_released;
    uint32_t bitbuf;
    int frame;
} i2c_mon;

static void mon_sample(i2c_mon *m, bool sda, bool scl, uint32_t cyc) {
    if (scl && m->scl && sda != m->sda) {   // SDA moved while SCL was high: START or STOP
        if (!sda) {
            m->frame = m->starts < 16 ? m->starts : 15;
            if (m->starts < 16)
                m->start_at[m->starts] = cyc;
            m->starts++;
            m->nbits = 0;
        } else {
            if (m->nbits < 1 || (m->nbits - 1) % 9)
                m->glitches++;   // a STOP in the middle of a byte (the SCL rise before it is no bit)
            m->stops++;
        }
    }
    if (scl && !m->scl) {   // a bit
        int i = m->nbits % 9, b = m->nbits / 9;
        if (i < 8) {
            m->bitbuf = (m->bitbuf << 1) | (sda ? 1u : 0u);
            if (i == 7 && b < SIPIO_BYTES) {
                m->bytes[m->frame][b] = (uint8_t)m->bitbuf;
                m->nbytes[m->frame] = b + 1;
            }
        } else if (!sda) {
            m->ack_released = false;   // the master held SDA low in the ACK slot
        }
        m->nbits++;
    }
    m->sda = sda;
    m->scl = scl;
}

static void test_pio(void) {
    // three frames: a delay of 11 (the uniform rate: STARTs 300 cycles, 25 PWM periods apart), then 0, then 100
    static const uint8_t fb[3][SIPIO_BYTES] = {
        {0xC0, 0x26, 0x12, 0xF3, 0x45, 0x67}, {0xC0, 0x26, 0xFF, 0x00, 0x80, 0x01}, {0xC0, 0x26, 0x00, 0xFF, 0x7E, 0xA5}};
    static const uint32_t delays[3] = {11, 0, 100};
    uint32_t fifo[3 * SIPIO_WORDS];
    for (int f = 0; f < 3; f++)
        sipio_frame(&fifo[SIPIO_WORDS * f], delays[f], fb[f]);
    pio_emu e = {.fifo = fifo, .fifo_n = 3 * SIPIO_WORDS};
    i2c_mon m = {.sda = true, .scl = true, .ack_released = true};
    uint32_t idle_at = 0;
    for (uint32_t c = 0; c < 2000; c++) {
        emu_cycle(&e);
        mon_sample(&m, !e.sda_low, !e.scl_low, c);
        if (e.stalled && !idle_at)
            idle_at = c;
    }
    CHECK(m.starts == 3 && m.stops == 3 && m.glitches == 0 && m.ack_released,
          "PIO: 3 STARTs (%d), 3 STOPs (%d), no data while SCL is high (%d), the ACK slots released (%d)", m.starts,
          m.stops, m.glitches, m.ack_released);
    bool bytes_ok = true;
    for (int f = 0; f < 3 && f < m.starts; f++)
        bytes_ok = bytes_ok && m.nbytes[f] == SIPIO_BYTES && !memcmp(m.bytes[f], fb[f], SIPIO_BYTES);
    CHECK(bytes_ok, "PIO: the bytes on the bus are the frames' bytes");
    uint32_t s0 = SIPIO_START + delays[0], s1 = s0 + SIPIO_FRAME + delays[1], s2 = s1 + SIPIO_FRAME + delays[2];
    CHECK(m.starts == 3 && m.start_at[0] == s0 && m.start_at[1] == s1 && m.start_at[2] == s2,
          "PIO: STARTs at %u, %u, %u (expected %u, %u, %u: the frame is %d cycles plus its delay)", m.start_at[0],
          m.start_at[1], m.start_at[2], s0, s1, s2, SIPIO_FRAME);
    CHECK(idle_at == s2 - SIPIO_START + SIPIO_FRAME && !e.sda_low && !e.scl_low,
          "PIO: then it waits for the next frame with the bus released (from cycle %u, expected %u)", idle_at,
          s2 - SIPIO_START + SIPIO_FRAME);
    // the frame at the uniform rate: 25 PWM periods are 300 PIO cycles, a frame and its START fit in them (65 us)
    CHECK(SIPIO_FRAME <= TXD_MIN_INTERVAL * SIPIO_PER_PWM && SIPIO_STOP < SIPIO_FRAME,
          "PIO: a frame (%d cycles) fits in 25 PWM periods (%d)", SIPIO_FRAME, TXD_MIN_INTERVAL * SIPIO_PER_PWM);
}

// ---------------------------------------------------------------- the chain, put together again
typedef struct {
    double fr[12];      // frequencies to measure [Hz from the carrier]
    int nf;
    double re[12], im[12];
    double wsum;
} dft_set;

static txd_si g_si;

static void plan_si(double f_hz) {
    si_clk c = {0};
    si_clk_plan(&c, SI_XTAL_HZ, f_hz, 0);
    txd_si_from_plan(&g_si, c.ms, c.a, c.b, SI_C_MAX, SI_XTAL_HZ);
}

static void start(const txd_config *c) {
    txd_rings r = {g_pwm, (1u << PWM_BITS) - 1, g_pio, (1u << PIO_BITS) - 1};
    g_t.d_peak = D_PEAK;
    txd_start(&g_t, c, &g_si, &r);
}

typedef float (*src_fn)(int i);

// Run n samples of a source; returns the PIO words written.
static uint32_t run_src(src_fn src, int n) {
    for (int i = 0; i < n; i++)
        txd_push(&g_t, src(i));
    return g_t.pio_w;
}

// The frequency offset [Hz] in a frame, and its START [PIO cycles]; false if the frame is malformed.
static bool parse_frame(const uint32_t *w, uint32_t *start, uint32_t *prev, bool first, double *f_hz) {
    if (w[1] != 1)
        return false;
    uint8_t b[SIPIO_BYTES];
    for (int k = 0; k < 2; k++)
        for (int i = 0; i < 3; i++)
            b[3 * k + i] = (uint8_t)(~(w[2 + k] >> (24 - 9 * i)) & 0xFFu);
    if (b[0] != (SI5351_ADDR << 1) || b[1] != SI_REG_PLLB + 4 || (b[3] >> 4) != ((g_si.p3 >> 16) & 0xFu))
        return false;
    uint32_t p1 = (g_si.p1 & ~0xFFu) | b[2], p2 = ((uint32_t)(b[3] & 0xFu) << 16) | ((uint32_t)b[4] << 8) | b[5];
    int64_t df = ((int64_t)p1 - (int64_t)g_si.p1) * (int64_t)g_si.p3 + ((int64_t)p2 - (int64_t)g_si.p2);
    *f_hz = (double)df / (double)g_si.k_hz;
    *start = first ? w[0] + SIPIO_START : *prev + SIPIO_FRAME + w[0];
    *prev = *start;
    return true;
}

// The RF the words make, from PWM period i0 for n periods, into the DFTs at the set's frequencies (Blackman).
// The envelope: the duty of PWM period i - env_lead (the converter's filter as a delay); the phase: the frequency of
// each frame from its START + si_lat on. Returns false if a word or a frame is malformed.
static bool rf_dft(uint32_t i0, uint32_t n, dft_set *s, float *env_min, float *env_max) {
    const txd_config *c = &g_t.cfg;
    uint32_t fi = 0, nf = g_t.pio_w / SIPIO_WORDS, prev = 0, start = 0;
    double f_cur = 0.0, f_next = 0.0, ph = 0.0;
    uint32_t t_ev = UINT32_MAX;   // when the next frequency applies [PIO cycles]
    bool ok = true;
    if (nf) {
        ok = parse_frame(&g_pio[0], &start, &prev, true, &f_next);
        t_ev = start + (uint32_t)c->si_lat;
    }
    double tprev = 0.0;
    *env_min = 1e9f;
    *env_max = 0.0f;
    double cs[12], sn[12], rc[12], rs[12];
    for (int k = 0; k < s->nf; k++) {
        cs[k] = 1.0;
        sn[k] = 0.0;
        rc[k] = cos(-2.0 * PI_D * s->fr[k] / TXD_PWM_FS);
        rs[k] = sin(-2.0 * PI_D * s->fr[k] / TXD_PWM_FS);
        s->re[k] = s->im[k] = 0.0;
    }
    s->wsum = 0.0;
    for (uint32_t i = 0; i < i0 + n; i++) {
        double t = (double)i * SIPIO_PER_PWM;   // PIO cycles
        while (ok && t_ev <= t) {   // frequency changes up to now
            ph += 2.0 * PI_D * f_cur * ((double)t_ev - tprev) / (SIPIO_PER_PWM * TXD_PWM_FS);
            tprev = t_ev;
            f_cur = f_next;
            if (++fi < nf) {
                ok = parse_frame(&g_pio[SIPIO_WORDS * fi], &start, &prev, false, &f_next);
                t_ev = start + (uint32_t)c->si_lat;
            } else {
                t_ev = UINT32_MAX;
            }
        }
        ph += 2.0 * PI_D * f_cur * (t - tprev) / (SIPIO_PER_PWM * TXD_PWM_FS);
        tprev = t;
        if (i < i0)
            continue;
        int32_t iw = (int32_t)i - c->env_lead;
        uint32_t w = iw >= 0 ? g_pwm[(uint32_t)iw & ((1u << PWM_BITS) - 1)] : 0u;
        uint32_t hi = w & 0xFFFFu, lo = w >> 16;
        if (hi > TXD_Q_MAX || lo != (hi ? hi + TXD_DEAD : 0u))
            ok = false;
        float v = (float)hi / (TXD_STEPS * D_PEAK);
        *env_min = v < *env_min ? v : *env_min;
        *env_max = v > *env_max ? v : *env_max;
        double u = (double)(i - i0) / (double)(n - 1);
        double win = 0.42 - 0.5 * cos(2.0 * PI_D * u) + 0.08 * cos(4.0 * PI_D * u);
        double yr = v * cos(ph), yi = v * sin(ph);
        s->wsum += win;
        for (int k = 0; k < s->nf; k++) {
            s->re[k] += win * (yr * cs[k] - yi * sn[k]);
            s->im[k] += win * (yr * sn[k] + yi * cs[k]);
            double a = cs[k] * rc[k] - sn[k] * rs[k];
            sn[k] = cs[k] * rs[k] + sn[k] * rc[k];
            cs[k] = a;
        }
        if (((i - i0) & 1023u) == 0)
            for (int k = 0; k < s->nf; k++) {   // keep the phasors on the unit circle
                double m = 1.0 / sqrt(cs[k] * cs[k] + sn[k] * sn[k]);
                cs[k] *= m;
                sn[k] *= m;
            }
    }
    return ok;
}

static double amp(const dft_set *s, int k) {
    return 2.0 * sqrt(s->re[k] * s->re[k] + s->im[k] * s->im[k]) / s->wsum / 2.0;   // a complex tone's amplitude
}

static double rel_db(const dft_set *s, int k, int ref) {
    return 20.0 * log10(amp(s, k) / amp(s, ref) + 1e-12);
}

static float two_tone(int i) {
    double t = i / (double)TXD_FS;
    return (float)(0.5 * sin(2.0 * PI_D * 700.0 * t) + 0.5 * sin(2.0 * PI_D * 1900.0 * t));
}

static float tone_1k(int i) {
    return (float)(0.7 * sin(2.0 * PI_D * 1000.0 * i / (double)TXD_FS));
}

// IM3..IM9 of the two-tone (700 and 1900 Hz) against one tone [dBc]; im[0] is the worst.
static bool imd(const txd_config *c, double im[5], uint32_t *late) {
    start(c);
    int n = (int)(0.3 * TXD_FS);
    run_src(two_tone, n);
    dft_set s = {.fr = {700, 1900, -500, 3100, -1700, 4300, -2900, 5500, -4100, 6700}, .nf = 10};
    float mn, mx;
    bool ok = rf_dft((uint32_t)(0.08 * TXD_PWM_FS), (uint32_t)(0.2 * TXD_PWM_FS), &s, &mn, &mx);
    im[0] = -200.0;
    for (int o = 0; o < 4; o++) {
        double a = rel_db(&s, 2 + 2 * o, 0), b = rel_db(&s, 3 + 2 * o, 0);
        im[1 + o] = a > b ? a : b;
        im[0] = im[1 + o] > im[0] ? im[1 + o] : im[0];
    }
    *late = g_t.late;
    return ok && fabs(rel_db(&s, 1, 0)) < 0.5;
}

static void test_twotone(void) {
    txd_config c;
    txd_default_config(&c);
    double a[5], b[5], d[5];
    uint32_t la, lb, ld;
    c.project = false;
    c.nullsync = false;
    bool oka = imd(&c, a, &la);
    c.project = true;
    bool okb = imd(&c, b, &lb);
    c.nullsync = true;
    bool okd = imd(&c, d, &ld);
    CHECK(oka && okb && okd && !la && !lb && !ld, "two-tone: words and frames well formed, nothing late (%u %u %u)",
          la, lb, ld);
    printf("  two-tone, worst of IM3..IM9: %.1f dBc (|z|), %.1f (projected), %.1f (+ updates on the nulls)\n", a[0],
           b[0], d[0]);
    // the simulation at 16 kS/s (docs/02-polar-simulation.md, 4.1): -42.5, -46.7 and -50.0 dBc of IM3
    CHECK(a[0] < -40.0, "two-tone, updates every 65 us, envelope |z|: IM3 %.1f IM5 %.1f IM7 %.1f IM9 %.1f dBc", a[1],
          a[2], a[3], a[4]);
    CHECK(b[0] < -43.5, "two-tone, + the envelope projected: IM3 %.1f IM5 %.1f IM7 %.1f IM9 %.1f dBc", b[1], b[2],
          b[3], b[4]);
    CHECK(d[0] < -46.5 && d[1] < -47.5, "two-tone, + updates centred on the nulls: IM3 %.1f IM5 %.1f IM7 %.1f IM9 %.1f dBc",
          d[1], d[2], d[3], d[4]);
}

static void test_sidebands(void) {
    txd_config c;
    txd_default_config(&c);
    for (int lsb = 0; lsb < 2; lsb++) {
        c.lo_hz = lsb ? -2700.0f : 300.0f;
        c.hi_hz = lsb ? -300.0f : 2700.0f;
        start(&c);
        run_src(tone_1k, (int)(0.25 * TXD_FS));
        double f = lsb ? -1000.0 : 1000.0;
        dft_set s = {.fr = {f, -f, 0.0, 2.0 * f, -3.0 * f}, .nf = 5};
        float mn, mx;
        bool ok = rf_dft((uint32_t)(0.08 * TXD_PWM_FS), (uint32_t)(0.15 * TXD_PWM_FS), &s, &mn, &mx);
        double a = amp(&s, 0);
        CHECK(ok && NEAR(a, 0.7, 0.03) && rel_db(&s, 1, 0) < -55.0 && rel_db(&s, 2, 0) < -55.0 &&
                  rel_db(&s, 3, 0) < -50.0 && rel_db(&s, 4, 0) < -50.0 && !g_t.late && !g_t.clamps,
              "%s, a tone of 1 kHz: at %+.0f Hz %.3f (0.7), the other sideband %.1f dB, the carrier %.1f dB, "
              "products %.1f %.1f dB, late %u, clamped %u",
              lsb ? "LSB" : "USB", f, a, rel_db(&s, 1, 0), rel_db(&s, 2, 0), rel_db(&s, 3, 0), rel_db(&s, 4, 0),
              g_t.late, g_t.clamps);
        // the end: one more frame puts the PLL back at the carrier (the frames before it ran at the tone, within
        // the 0.3 Hz the images of the x5 interpolator, 70 dB down, move them)
        uint32_t n0 = g_t.pio_w / SIPIO_WORDS, st = 0, prev = 0;
        double f_end = 1.0, f_last = 0.0;
        int w = txd_finish(&g_t);
        bool fok = w == SIPIO_WORDS;
        for (uint32_t i = 0; fok && i <= n0; i++)
            fok = parse_frame(&g_pio[SIPIO_WORDS * i], &st, &prev, i == 0, i < n0 ? &f_last : &f_end);
        CHECK(fok && NEAR(f_last, f, 1.0) && f_end == 0.0 && txd_finish(&g_t) == 0,
              "%s: the frames ran at %+.3f Hz, the last one at %+.3f Hz (0), and only once", lsb ? "LSB" : "USB",
              f_last, f_end);
    }
}

static void test_am_fm_cw(void) {
    txd_config c;
    txd_default_config(&c);
    c.kind = TXD_AM;
    c.hi_hz = 3000.0f;
    c.am_depth = 0.9f;
    start(&c);
    run_src(tone_1k, (int)(0.2 * TXD_FS));
    dft_set s = {.fr = {0.0, 1000.0, -1000.0}, .nf = 3};
    float mn, mx;
    bool ok = rf_dft((uint32_t)(0.08 * TXD_PWM_FS), (uint32_t)(0.1 * TXD_PWM_FS), &s, &mn, &mx);
    // the audio tone of 0.7 at 90 %: carrier 0.5, each sideband 0.5 x 0.9 x 0.7 / 2 = 0.158
    CHECK(ok && g_t.pio_w == 0 && NEAR(amp(&s, 0), 0.5, 0.02) && NEAR(amp(&s, 1), 0.158, 0.01) &&
              NEAR(amp(&s, 2), 0.158, 0.01),
          "AM: no frames (%u), carrier %.3f (0.5), sidebands %.3f %.3f (0.158)", g_t.pio_w, amp(&s, 0), amp(&s, 1),
          amp(&s, 2));

    c.kind = TXD_FM;
    c.fm_dev_hz = 2500.0f;
    start(&c);
    run_src(tone_1k, (int)(0.2 * TXD_FS));
    dft_set f = {.fr = {0.0, 1000.0, -1000.0, 2000.0}, .nf = 4};
    ok = rf_dft((uint32_t)(0.08 * TXD_PWM_FS), (uint32_t)(0.1 * TXD_PWM_FS), &f, &mn, &mx);
    // the deviation of 0.7 x 2500 = 1750 Hz at 1 kHz: beta 1.75, J0 0.369, J1 0.580, J2 0.294
    CHECK(ok && NEAR(amp(&f, 0), 0.369, 0.015) && NEAR(amp(&f, 1), 0.580, 0.015) && NEAR(amp(&f, 2), 0.580, 0.015) &&
              NEAR(amp(&f, 3), 0.294, 0.015) && mn > 0.95f,
          "FM, beta 1.75: carrier %.3f (0.369), first sidebands %.3f %.3f (0.580), second %.3f (0.294), envelope "
          "%.3f..%.3f",
          amp(&f, 0), amp(&f, 1), amp(&f, 2), amp(&f, 3), mn, mx);

    c.kind = TXD_CARRIER;
    c.edge_ms = 5.0f;
    start(&c);
    float e[3200];   // the envelope at 15.625 kHz: key down from 10 ms to 110 ms
    int n = (int)(sizeof e / sizeof e[0]);
    for (int i = 0; i < n; i++) {
        g_t.key = i >= 156 && i < 1719;
        txd_push(&g_t, 0.0f);
        uint32_t w = g_pwm[(g_t.n_out - 1) & ((1u << PWM_BITS) - 1)];
        e[i] = (float)(w & 0xFFFFu) / (TXD_STEPS * D_PEAK);
    }
    int t10 = -1, t90 = -1, d10 = -1, d90 = -1;
    for (int i = 1; i < n; i++) {
        if (t10 < 0 && e[i] >= 0.1f)
            t10 = i;
        if (t90 < 0 && e[i] >= 0.9f)
            t90 = i;
        if (t90 > 0 && d90 < 0 && i > t90 && e[i] < 0.9f)
            d90 = i;
        if (d90 > 0 && d10 < 0 && e[i] < 0.1f)
            d10 = i;
    }
    double rise = (t90 - t10) / TXD_FS * 1e3, fall = (d10 - d90) / TXD_FS * 1e3;
    double len = (d90 - t90) / TXD_FS * 1e3;
    // a raised cosine over 79.1 samples (5.06 ms): 10..90 % in 0.59 x 5.06 = 2.99 ms
    CHECK(g_t.pio_w == 0 && NEAR(rise, 2.99, 0.2) && NEAR(fall, 2.99, 0.2) && NEAR(len, 100.0 - 2.99, 0.5),
          "CW: no frames (%u), rise %.2f ms and fall %.2f ms (2.99), %.1f ms above 90 %% (97.0)", g_t.pio_w, rise, fall,
          len);
}

static void test_words(void) {
    float err = 0.0f;
    uint32_t w0 = txd_pwm_word(0.0f, &err), w1 = txd_pwm_word(1.0f, &err);
    err = 0.0f;
    uint32_t wh = txd_pwm_word(0.5f, &err), qh = (TXD_STEPS + 1) / 2;   // 97.5 rounds up
    CHECK(w0 == TXD_PWM_ZERO && w1 == (((uint32_t)(TXD_Q_MAX + TXD_DEAD) << 16) | TXD_Q_MAX) &&
              wh == (((qh + TXD_DEAD) << 16) | qh),
          "PWM words: D 0 -> %08x (the low side on), D 1 -> %08x (clipped at %d), D 0.5 -> %08x", w0, w1, TXD_Q_MAX,
          wh);
    // noise shaping: the mean level of a constant duty is exact
    err = 0.0f;
    double sum = 0.0;
    for (int i = 0; i < 1000; i++)
        sum += txd_pwm_word(0.3333f, &err) & 0xFFFFu;
    CHECK(NEAR(sum / 1000.0, 0.3333 * TXD_STEPS, 0.01), "noise shaping: the mean level of D 0.3333 is %.3f (%.3f)",
          sum / 1000.0, 0.3333 * TXD_STEPS);
    // the registers: an offset of df numerator steps is df / k_hz at the output
    plan_si(14.2e6);
    bool ok = true;
    static const int32_t dfs[] = {0, 1, -1, 1234567, -1234567, 1048575, -1048576};
    for (unsigned i = 0; i < sizeof dfs / sizeof dfs[0]; i++) {
        uint8_t r[4];
        txd_si_regs(&g_si, dfs[i], r);
        uint32_t p1 = (g_si.p1 & ~0xFFu) | r[0], p2 = ((uint32_t)(r[1] & 0xFu) << 16) | ((uint32_t)r[2] << 8) | r[3];
        int64_t back = ((int64_t)p1 - (int64_t)g_si.p1) * (int64_t)g_si.p3 + ((int64_t)p2 - (int64_t)g_si.p2);
        ok = ok && back == dfs[i] && (r[1] >> 4) == ((g_si.p3 >> 16) & 0xFu);
    }
    CHECK(ok, "Si5351 registers 38..41 for numerator offsets of 0 to +-1.2 M come back exactly");
}

void test_txdsp(void) {
    test_pio();
    test_words();
    plan_si(14.2e6);
    test_twotone();
    test_sidebands();
    test_am_fm_cw();
}
