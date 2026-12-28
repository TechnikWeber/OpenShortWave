// SSTV: the modes, a sender and a receiver, see sstv.h.
// SPDX-License-Identifier: MIT
#include "sstv.h"

#include <math.h>
#include <string.h>

#include "util.h"

#define TWO_PI 6.28318531f

// ---------------------------------------------------------------- the table
#define MARTIN(px) { \
    {SSTV_PULSE, 0, 1200, 4862000}, {SSTV_TONE, 0, 1500, 572000}, {SSTV_G, 0, 0, px}, {SSTV_TONE, 0, 1500, 572000}, \
    {SSTV_B, 0, 0, px}, {SSTV_TONE, 0, 1500, 572000}, {SSTV_R, 0, 0, px}, {SSTV_TONE, 0, 1500, 572000}}
#define SCOTTIE(px) { \
    {SSTV_TONE, 0, 1500, 1500000}, {SSTV_G, 0, 0, px}, {SSTV_TONE, 0, 1500, 1500000}, {SSTV_B, 0, 0, px}, \
    {SSTV_PULSE, 0, 1200, 9000000}, {SSTV_TONE, 0, 1500, 1500000}, {SSTV_R, 0, 0, px}}

static const sstv_part k_martin1[] = MARTIN(457600), k_martin2[] = MARTIN(228800);
static const sstv_part k_scottie1[] = SCOTTIE(432000), k_scottie2[] = SCOTTIE(275200);
static const sstv_part k_robot36[] = {
    {SSTV_PULSE, 0, 1200, 9000000}, {SSTV_TONE, 0, 1500, 3000000}, {SSTV_Y, 0, 0, 275000},
    {SSTV_TONE, 0, 1500, 4500000}, {SSTV_TONE, 0, 1900, 1500000}, {SSTV_RY, 0, 0, 137500},
    {SSTV_PULSE, 1, 1200, 9000000}, {SSTV_TONE, 1, 1500, 3000000}, {SSTV_Y, 1, 0, 275000},
    {SSTV_TONE, 1, 2300, 4500000}, {SSTV_TONE, 1, 1900, 1500000}, {SSTV_BY, 1, 0, 137500}};

static const sstv_mode k_modes[SSTV_MODES] = {
    [SSTV_M1] = {"martin1", "Martin 1", 44, 1, 256, 0, OSW_COUNT(k_martin1), k_martin1},
    [SSTV_M2] = {"martin2", "Martin 2", 40, 1, 256, 0, OSW_COUNT(k_martin2), k_martin2},
    [SSTV_S1] = {"scottie1", "Scottie 1", 60, 1, 256, 9000000, OSW_COUNT(k_scottie1), k_scottie1},
    [SSTV_S2] = {"scottie2", "Scottie 2", 56, 1, 256, 9000000, OSW_COUNT(k_scottie2), k_scottie2},
    [SSTV_R36] = {"robot36", "Robot 36", 8, 2, 240, 0, OSW_COUNT(k_robot36), k_robot36},
};

const sstv_mode *sstv_get(int id) {
    return id >= 0 && id < SSTV_MODES ? &k_modes[id] : NULL;
}

int sstv_by_vis(int vis) {
    for (int i = 0; i < SSTV_MODES; i++)
        if (k_modes[i].vis == vis)
            return i;
    return -1;
}

int sstv_by_key(const char *key) {
    for (int i = 0; i < SSTV_MODES; i++)
        if (key && !strcmp(k_modes[i].key, key))
            return i;
    return -1;
}

static uint32_t part_ns(const sstv_part *p) {
    return p->what >= SSTV_G ? p->ns * SSTV_W : p->ns;
}

uint32_t sstv_cycle_ns(const sstv_mode *m) {
    uint32_t s = 0;
    for (int i = 0; i < m->n; i++)
        s += part_ns(&m->part[i]);
    return s;
}

#define HEAD 13          // the parts of the header
#define BIT_NS 30000000u

uint32_t sstv_ms(const sstv_mode *m) {
    uint32_t head = 610u + 10u * (BIT_NS / 1000000u) + m->lead_ns / 1000000u;
    return head + (uint32_t)((uint64_t)sstv_cycle_ns(m) * (m->lines / m->per) / 1000000u);
}

bool sstv_step(const sstv_mode *m, uint32_t i, sstv_part *p, int *line) {
    *p = (sstv_part){SSTV_TONE, 0, 1200, BIT_NS};   // the start bit, the stop bit
    *line = -1;
    if (i < HEAD) {
        if (i == 0 || i == 2) {
            p->hz = 1900;
            p->ns = 300000000u;
        } else if (i == 1) {
            p->ns = 10000000u;
        } else if (i >= 4 && i <= 11) {   // seven bits, the lowest first, then the parity: 1100 Hz is a 1
            uint32_t k = i - 4u, v = m->vis;
            uint32_t bit = k < 7u ? v >> k & 1u : (v ^ v >> 1 ^ v >> 2 ^ v >> 3 ^ v >> 4 ^ v >> 5 ^ v >> 6) & 1u;
            p->hz = bit ? 1100 : 1300;
        }
        return true;
    }
    i -= HEAD;
    if (m->lead_ns) {
        if (i == 0) {
            p->what = SSTV_PULSE;
            p->ns = m->lead_ns;
            return true;
        }
        i--;
    }
    uint32_t c = i / m->n;
    if (c * m->per >= m->lines)
        return false;
    *p = m->part[i - c * m->n];
    *line = (int)(c * m->per) + p->line;
    return true;
}

// ---------------------------------------------------------------- colours
// The brightness and the colour differences of Robot 36 are those of ITU-R BT.601, as the paper's appendix B has them
static float shade(uint16_t c, int what) {   // 0 to 255
    int r5 = c >> 11, g6 = c >> 5 & 63, b5 = c & 31;
    float r = (float)(r5 << 3 | r5 >> 2), g = (float)(g6 << 2 | g6 >> 4), b = (float)(b5 << 3 | b5 >> 2);
    switch (what) {
    case SSTV_R: return r;
    case SSTV_G: return g;
    case SSTV_B: return b;
    case SSTV_Y: return 16.0f + (65.738f * r + 129.057f * g + 25.064f * b) / 256.0f;
    case SSTV_RY: return 128.0f + (112.439f * r - 94.154f * g - 18.285f * b) / 256.0f;
    default: return 128.0f + (-37.945f * r - 74.494f * g + 112.439f * b) / 256.0f;
    }
}

static uint16_t rgb565(float r, float g, float b) {   // rounded, 0 to 255 each
    int ri = (int)(osw_clampf(r, 0.0f, 255.0f) * (31.0f / 255.0f) + 0.5f);
    int gi = (int)(osw_clampf(g, 0.0f, 255.0f) * (63.0f / 255.0f) + 0.5f);
    int bi = (int)(osw_clampf(b, 0.0f, 255.0f) * (31.0f / 255.0f) + 0.5f);
    return (uint16_t)(ri << 11 | gi << 5 | bi);
}

// ---------------------------------------------------------------- the sender
static float tx_tone(const sstv_tx *t) {   // of the tone or pixel under way
    if (t->p.what < SSTV_G)
        return t->p.hz;
    float v;
    if (t->p.what >= SSTV_RY) {   // over the pair of lines
        const uint16_t *a = t->img + (t->line & ~1) * SSTV_W + t->x;
        v = 0.5f * (shade(a[0], t->p.what) + shade(a[SSTV_W], t->p.what));
    } else {
        v = shade(t->img[t->line * SSTV_W + t->x], t->p.what);
    }
    return SSTV_BLACK + (SSTV_WHITE - SSTV_BLACK) / 255.0f * v;
}

static void tx_load(sstv_tx *t) {   // the part i from its start
    int line;
    if (!sstv_step(t->m, t->i, &t->p, &line)) {
        t->end = true;
        t->hz = 0.0f;
        return;
    }
    t->line = (int16_t)line;
    t->x = 0;
    t->left_ns = t->p.ns;
    t->hz = tx_tone(t);
}

void sstv_tx_init(sstv_tx *t, int id, const uint16_t *img, uint32_t dt_ns) {
    memset(t, 0, sizeof *t);
    t->m = sstv_get(id);
    t->img = img;
    t->dt_ns = dt_ns;
    t->end = !t->m || !img || !dt_ns;
    if (!t->end)
        tx_load(t);
}

float sstv_tx_hz(sstv_tx *t) {
    float sum = 0.0f;
    uint32_t left = t->dt_ns;
    while (left && !t->end) {
        uint32_t n = left < t->left_ns ? left : t->left_ns;
        sum += t->hz * (float)n;
        left -= n;
        t->left_ns -= n;
        if (t->left_ns)
            break;
        if (t->p.what >= SSTV_G && t->x + 1 < SSTV_W) {
            t->x++;
            t->left_ns = t->p.ns;
            t->hz = tx_tone(t);
        } else {
            t->i++;
            tx_load(t);
        }
    }
    return left == t->dt_ns ? 0.0f : sum / (float)(t->dt_ns - left);
}

// ---------------------------------------------------------------- the receiver: its samples
#define DEC 3
#define TS (3.0f / SSTV_FS)              // between two samples of the ring: 192 us
#define NS(ns) ((float)(ns) * 1e-9f / TS)   // [samples]
#define RM (SSTV_RING - 1)
#define IQ_ONE 16384.0f

#define BP_HZ 1500.0f      // the half width of the band-pass

static inline cpx at(const sstv_rx *r, uint32_t m) {
    const int16_t *p = r->iq[m & RM];
    return (cpx){(float)p[0], (float)p[1]};
}

static inline cpx mul(cpx a, cpx b) {
    return (cpx){a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re};
}

static inline cpx mulc(cpx a, cpx b) {   // a times b conjugated
    return (cpx){a.re * b.re + a.im * b.im, a.im * b.re - a.re * b.im};
}

static inline cpx turn(float hz) {   // of a tone over one sample
    return (cpx){cosf(TWO_PI * TS * hz), sinf(TWO_PI * TS * hz)};
}

static void mixer(sstv_rx *r, float off) {   // a tone of 1900 Hz + off comes to 0 Hz
    r->off_hz = off;
    r->step = turn(-SSTV_LEAD - off);
}

// How much of the power of n samples from a on a tone of hz holds, 0 to 1. Here and below frequencies are those of the
// sender, as far as the mixer knows the tuning error: 1900 Hz lies at 0 Hz in the ring
static float purity(const sstv_rx *r, uint32_t a, int n, float hz) {
    cpx w = {1.0f, 0.0f}, d = turn(SSTV_LEAD - hz), s = {0.0f, 0.0f};
    float p = 1e-3f;
    for (int i = 0; i < n; i++) {
        cpx z = at(r, a + (uint32_t)i), v = mul(z, w);
        s.re += v.re;
        s.im += v.im;
        p += z.re * z.re + z.im * z.im;
        w = mul(w, d);
    }
    return (s.re * s.re + s.im * s.im) / ((float)n * p);
}

// The mean frequency of n samples from a on [Hz]: the angle of the sum of the products lag samples apart, unambiguous
// for 1 / (2 lag TS) around `about`
static float freq(const sstv_rx *r, uint32_t a, int n, int lag, float about) {
    cpx s = {0.0f, 0.0f};
    for (int i = lag; i < n; i++) {
        cpx v = mulc(at(r, a + (uint32_t)i), at(r, a + (uint32_t)(i - lag)));
        s.re += v.re;
        s.im += v.im;
    }
    cpx d = turn(SSTV_LEAD - about), w = {1.0f, 0.0f};
    for (int i = 0; i < lag; i++)
        w = mul(w, d);
    s = mul(s, w);
    return about + atan2f(s.im, s.re) / (TWO_PI * TS * (float)lag);
}

// ---------------------------------------------------------------- the picture: its lines
#define SEEK 5.0f          // a sync pulse is looked for in 5 standard deviations around its place, ...
#define SEEK_MIN 10        // ... at least 1.9 ms
#define SEEK_MAX 48        // ... at most 9.2 ms
#define ARM 2              // samples between the points of the parabola at the correlation's peak
#define PULSE_Q 0.35f      // purity of a pulse that counts (4.9 ms; 0.25 for 9 ms)
#define LOST_S 10.0f       // no signal for so long, which 3 pulses of 16 are (noise passes for a pulse once in 60)
#define TAIL 16            // so many lines without a pulse at the end of a picture are not its lines
#define GAP 4              // pulses missed one after the other: perhaps the sender's sound had a gap

// How a scan is taken at a signal over noise of so many dB: the half width of the filter before the products [Hz] and
// how long they are summed for a pixel [samples]. The least error of a photograph (mean and rms) in noise, sim.
#define LAW 6
static const float k_snr[LAW] = {4.0f, 7.0f, 10.0f, 15.0f, 20.0f, 25.0f};
static const float k_hz[LAW] = {500.0f, 550.0f, 650.0f, 800.0f, 950.0f, 1300.0f};
static const float k_sum[LAW] = {8.0f, 7.0f, 6.0f, 5.0f, 3.5f, 1.0f};
static const float k_chz[LAW] = {400.0f, 400.0f, 450.0f, 500.0f, 700.0f, 1300.0f};
static const float k_csum[LAW] = {8.0f, 8.0f, 8.0f, 7.0f, 5.0f, 1.0f};

static void set_filter(sstv_rx *r, float hz) {   // a lowpass of hz, windowed (Hann)
    float sum = 0.0f;
    for (int k = 0; k <= SSTV_VT; k++) {
        float a = TWO_PI * TS * hz * (float)k;
        float w = 0.5f + 0.5f * cosf(TWO_PI * 0.5f * (float)k / (float)(SSTV_VT + 1));
        r->vh[k] = (k ? sinf(a) / a : 1.0f) * w;
        sum += k ? 2.0f * r->vh[k] : r->vh[k];
    }
    for (int k = 0; k <= SSTV_VT; k++)
        r->vh[k] /= sum;
}

static void shape(sstv_rx *r, const sstv_mode *m);

static void begin(sstv_rx *r, int id, double t, bool by_hand) {
    const sstv_mode *m = &k_modes[id];
    uint32_t base = r->m > 2u * SSTV_RING ? (r->m & ~(uint32_t)RM) - SSTV_RING : 0u;   // keeps t small
    r->m -= base;
    r->t = t - (double)base;
    r->id = (int8_t)id;
    r->state = SSTV_PICTURE;
    r->by_hand = by_hand;
    r->line = r->good = 0;
    r->pictures++;
    r->part = 0;
    r->t_part = 0.0f;
    r->cyc = NS(sstv_cycle_ns(m));
    r->rate = 0.0f;
    r->ptt = by_hand ? 16.0f : 4.0f;    // 0.8 or 0.4 ms
    r->ptr = 0.0f;
    r->prr = 4e-8f;                     // 200 ppm
    r->pff = by_hand ? 1e4f : 4.0f;     // 100 Hz or 2 Hz
    r->heard = r->m;
    r->hits = r->miss = 0;
    r->odd = by_hand ? 0 : 6;
    r->sync_q = r->snr_db = 0.0f;
    r->pulses = 0;
    memset(r->img, 0, (size_t)SSTV_W * SSTV_H * sizeof r->img[0]);
    shape(r, m);
}

static void filtered(const sstv_rx *r, uint32_t m, cpx *v) {
    cpx z = at(r, m);
    float re = r->vh[0] * z.re, im = r->vh[0] * z.im;
    for (uint32_t k = 1; k <= SSTV_VT; k++) {
        const int16_t *a = r->iq[(m - k) & RM], *b = r->iq[(m + k) & RM];
        re += r->vh[k] * (float)(a[0] + b[0]);
        im += r->vh[k] * (float)(a[1] + b[1]);
    }
    *v = (cpx){re, im};
}

// The pixels of a scan from t0 on, px samples each: the mean frequency over each, 0 (black) to 255 (white)
static void scan(sstv_rx *r, double t0, float px, bool chroma, uint8_t *out) {
    float wide = osw_interp(k_snr, chroma ? k_csum : k_sum, LAW, r->snr_db);
    float pass = osw_interp(k_snr, chroma ? k_chz : k_hz, LAW, r->snr_db), edge = 0.3f / (pass * TS);
    set_filter(r, pass);
    wide = wide < px ? px : wide;
    uint32_t m = (uint32_t)t0;   // the first sum
    float t = (float)(t0 - (double)m), first = t - 0.5f * (wide - px);
    float lo = t + edge, hi = t + (float)SSTV_W * px - edge - wide;   // the tone beside the scan stays out
    cpx sum[16] = {{0.0f, 0.0f}}, s = {0.0f, 0.0f}, v0, v1;
    filtered(r, m, &v0);
    int have = 0;
    for (int i = 0; i < SSTV_W; i++) {
        float a = osw_clampf(first + (float)i * px, lo, hi), b = a + wide;
        while (have < (int)b + 1) {
            have++;
            filtered(r, m + (uint32_t)have, &v1);
            cpx q = mulc(v1, v0);
            v0 = v1;
            s.re += q.re;
            s.im += q.im;
            sum[have & 15] = s;
        }
        int ia = (int)a, ib = (int)b;
        float fa = a - (float)ia, fb = b - (float)ib;
        cpx a0 = sum[ia & 15], a1 = sum[(ia + 1) & 15], b0 = sum[ib & 15], b1 = sum[(ib + 1) & 15];
        float re = b0.re + fb * (b1.re - b0.re) - a0.re - fa * (a1.re - a0.re);
        float im = b0.im + fb * (b1.im - b0.im) - a0.im - fa * (a1.im - a0.im);
        float hz = SSTV_LEAD + atan2f(im, re) * (1.0f / (TWO_PI * TS));
        float y = (hz - SSTV_BLACK) * (255.0f / (SSTV_WHITE - SSTV_BLACK));
        out[i] = (uint8_t)(osw_clampf(y, 0.0f, 255.0f) + 0.5f);
    }
}

// What a sync pulse looks like, with the tones beside it: 1200 Hz between 1500 Hz, the phase running on. A pulse alone
// would be found up to 0.3 ms too late when a bright pixel comes before it, as the porch of 1500 Hz after it still
// fits a tone of 1200 Hz for a while.
static void shape(sstv_rx *r, const sstv_mode *m) {
    float before = 0.0f, after = 0.0f, len = 0.0f;
    for (int i = 0; i < m->n; i++) {
        if (m->part[i].what != SSTV_PULSE)
            continue;
        const sstv_part *a = &m->part[(i + m->n - 1) % m->n], *b = &m->part[(i + 1) % m->n];
        before = a->what == SSTV_TONE ? NS(a->ns) : 0.0f;
        after = b->what == SSTV_TONE ? NS(b->ns) : 0.0f;
        len = NS(m->part[i].ns);
        break;
    }
    int n = (int)(before + len + after);
    n = n > SSTV_SHAPE ? SSTV_SHAPE : n;
    float ph = 0.0f, lead = 0.5f * (before + len + after - (float)(n - 1));   // of the first sample in the shape
    r->shape_n = (uint8_t)n;
    r->shape_t = lead - before;
    for (int i = 0; i < n; i++) {
        float t = lead + (float)i;   // the 1500 Hz share of the time up to t
        float w = (t < before ? t : before) + (t > before + len ? t - before - len : 0.0f);
        ph = -TWO_PI * TS * (SSTV_SYNC - SSTV_LEAD) * t - TWO_PI * TS * (SSTV_BLACK - SSTV_SYNC) * w;
        r->shape[i] = (cpx){cosf(ph), sinf(ph)};
    }
}

// Looks for the pulse that should begin at t0, w samples around it: how pure it is, and where it begins from t0 on
static float seek(const sstv_rx *r, double t0, int w, float *e) {
    double first = t0 + (double)r->shape_t, a0 = floor(first + 0.5) - (double)w;
    uint32_t a = (uint32_t)a0;
    int n = r->shape_n, ib = 0;
    float y[3] = {0.0f, 0.0f, 0.0f}, best = -1.0f, q = 0.0f, last[ARM] = {0.0f};
    for (int i = 0; i <= 2 * w; i++) {
        cpx s = {0.0f, 0.0f};
        float p = 1e-3f;
        for (int k = 0; k < n; k++) {
            cpx z = at(r, a + (uint32_t)(i + k)), v = mul(z, r->shape[k]);
            s.re += v.re;
            s.im += v.im;
            p += z.re * z.re + z.im * z.im;
        }
        float c = s.re * s.re + s.im * s.im;
        if (c > best) {
            best = c;
            q = c / ((float)n * p);
            ib = i;
            y[0] = last[i % ARM];
        } else if (i == ib + ARM) {
            y[2] = c;
        }
        last[i % ARM] = c;
    }
    if (ib < ARM || ib > 2 * w - ARM)   // at the end: not a pulse
        return 0.0f;
    y[1] = y[0] + y[2] - 2.0f * best;   // the vertex of the parabola through three points
    *e = (float)(a0 + (double)ib - first) + (y[1] < 0.0f ? 0.5f * (float)ARM * (y[0] - y[2]) / y[1] : 0.0f);
    return q;
}

static void tune(sstv_rx *r, uint32_t a, int n, float q) {   // by the frequency of a pulse
    float e = freq(r, a, n, 4, SSTV_SYNC) - SSTV_SYNC;
    float sd = 40.0f / (float)n * sqrtf((1.0f - q) / q + 0.01f) * 25.0f, v = sd * sd;   // about what noise leaves of it
    float k = r->pff / (r->pff + v);
    r->pff = (1.0f - k) * r->pff + 0.05f;
    mixer(r, r->off_hz + k * e);
}

static float line_of(const sstv_rx *r) {   // the time of a line [samples]
    return r->cyc / (float)k_modes[r->id].per * (1.0f + r->rate);
}

static void fold_new(sstv_rx *r) {
    r->folds = 0;
    r->fold_m = r->m;
    memset(r->fold, 0, sizeof r->fold);
}

static void quality(sstv_rx *r, float q) {   // of the pulses: a mean over the last 10
    r->pulses += r->pulses < 10;
    r->sync_q += (q - r->sync_q) / (float)r->pulses;
    float v = osw_clampf(r->sync_q, 0.01f, 0.999f);
    r->snr_db = 10.0f * log10f(v / (1.0f - v));
}

static int ones(uint32_t v) {
    int n = 0;
    for (; v; v &= v - 1u)
        n++;
    return n;
}

static void hit(sstv_rx *r, bool yes) {   // a pulse where it should be, or none
    r->hits = (uint16_t)(r->hits << 1 | yes);
    r->miss = yes ? 0 : (uint8_t)(r->miss + (r->miss < 255));
    if (yes && ones(r->hits) >= 3)
        r->heard = r->m;
    if (yes && ones(r->hits & 0x1fu) >= 2)
        r->good = (uint16_t)(r->line + k_modes[r->id].per);
}

static void on_pulse(sstv_rx *r, float ns) {
    float len = NS(ns) * (1.0f + r->rate), h = r->t_part;
    double t0 = r->t + (double)(h * (1.0f + r->rate));
    if (!r->by_hand && !r->line && !r->part)   // it runs together with the stop bit
        return;
    if (r->pff > 400.0f)   // the tuning is not known yet: from the middle of the pulse
        tune(r, (uint32_t)(t0 + 0.25 * (double)len), (int)(0.5f * len), 0.5f);
    float var = r->ptt + 2.0f * h * r->ptr + h * h * r->prr;
    int w = (int)osw_clampf(SEEK * sqrtf(var) + 4.0f, SEEK_MIN, SEEK_MAX);
    float e = 0.0f, q = seek(r, t0, w, &e);
    float g = (1.0f - q) / (q + 1e-6f), s = var + 0.05f + g + 2.0f * g * g;   // the variance of e, sim
    quality(r, q);
    if (q < (len > 40.0f ? 0.25f : PULSE_Q) ||
        e * e > 16.0f * var + 12.0f) {   // none, or where it cannot be: 4 standard deviations and 0.7 ms away
        hit(r, false);
        if (r->miss == GAP)
            fold_new(r);
        return;
    }
    hit(r, true);
    float kt = (r->ptt + h * r->ptr) / s, kr = (r->ptr + h * r->prr) / s;
    float pt = r->ptt + h * r->ptr, pr = r->ptr + h * r->prr;
    r->t += (double)(kt * e);
    r->rate += kr * e;
    r->ptt -= kt * pt;
    r->ptr -= kt * pr;
    r->prr -= kr * pr;
    r->ppm = 1e6f * r->rate;
    t0 = r->t + (double)(h * (1.0f + r->rate));
    tune(r, (uint32_t)(t0 + 0.15 * (double)len) + 1u, (int)(0.7f * len), q);
}

static void draw(sstv_rx *r) {   // the lines of the cycle
    const sstv_mode *m = &k_modes[r->id];
    for (int l = 0; l < m->per && r->line + l < SSTV_H; l++) {
        uint16_t *o = r->img + (r->line + l) * SSTV_W;
        for (int x = 0; x < SSTV_W; x++) {
            if (m->per == 1) {
                o[x] = rgb565(r->c[2][x], r->c[0][x], r->c[1][x]);
                continue;
            }
            float y = 298.082f / 256.0f * ((float)r->c[2 * l][x] - 16.0f);
            float ry = (float)r->c[1][x] - 128.0f, by = (float)r->c[3][x] - 128.0f;
            o[x] = rgb565(y + 408.583f / 256.0f * ry, y - 100.291f / 256.0f * by - 208.12f / 256.0f * ry,
                          y + 516.411f / 256.0f * by);
        }
    }
}

static void listen_again(sstv_rx *r, sstv_state s) {
    r->state = (uint8_t)s;
    r->lead_q = 0.0f;
    r->trig = 0u;
    mixer(r, 0.0f);
}

static void picture(sstv_rx *r) {   // every part that is in the ring now
    const sstv_mode *m = &k_modes[r->id];
    while (r->state == SSTV_PICTURE) {
        const sstv_part *p = &m->part[r->part];
        double t0 = r->t + (double)(r->t_part * (1.0f + r->rate)), t1 = t0 + (double)NS(part_ns(p));
        double need = p->what == SSTV_PULSE ? (double)(SEEK_MAX + 2) : (double)(SSTV_VT + 4);
        if ((double)r->m < t1 + need)
            return;
        if (p->what == SSTV_PULSE) {
            on_pulse(r, (float)p->ns);
        } else if (p->what >= SSTV_G) {
            int k = m->per == 1 ? p->what - SSTV_G : p->what == SSTV_Y ? 2 * p->line : p->what == SSTV_RY ? 1 : 3;
            scan(r, t0, NS(p->ns) * (1.0f + r->rate), p->what >= SSTV_RY, r->c[k]);
        } else if (m->per == 2 && p->hz != 1900 && p->ns > 4000000u) {   // Robot 36: 1500 Hz in even lines, 2300 in odd
            float hz = freq(r, (uint32_t)(t0 + 4.0), (int)NS(p->ns) - 7, 1, SSTV_LEAD);
            bool agree = (hz > SSTV_LEAD) == (p->hz > 1900);
            r->odd = (int8_t)osw_clampi(r->odd + (agree ? 1 : -1), -6, 6);
        }
        r->t_part += NS(part_ns(p));
        if (++r->part < m->n)
            continue;
        draw(r);
        r->line = (uint16_t)(r->line + m->per);
        r->part = 0;
        r->t_part = 0.0f;
        r->t += (double)(r->cyc * (1.0f + r->rate));
        r->ptt += 2.0f * r->cyc * r->ptr + r->cyc * r->cyc * r->prr + 0.002f;
        r->ptr += r->cyc * r->prr;
        r->prr += 1e-14f;   // 0.1 ppm a line
        if (r->odd < -2) {   // the even lines are the odd ones
            r->t += 0.5 * (double)(r->cyc * (1.0f + r->rate));
            r->odd = 3;
        }
        bool last = r->line >= m->lines;
        if (last ? r->line > r->good + TAIL : (float)(r->m - r->heard) * TS > LOST_S) {
            memset(r->img + r->good * SSTV_W, 0, (size_t)(r->line - r->good) * SSTV_W * sizeof r->img[0]);
            r->line = r->good;   // broken off: the noise after the last pulse goes
            listen_again(r, SSTV_LOST);
        } else if (last) {
            listen_again(r, SSTV_DONE);
        }
    }
}

// ---------------------------------------------------------------- the header
#define LAG 5              // samples between the factors of the leader's products: 0.96 ms, clear up to +-520 Hz, ...
#define LAG2 20            // ... and 3.84 ms, four times as exact, where noise of 2.7 kHz has nothing in common
#define BLK 64             // samples of a block: 12.3 ms
#define LEAD_Q 0.25f
#define LEAD_MAX 250.0f    // the largest tuning error [Hz]
#define START_N 128        // the start bit's window [samples]: 24.6 ms
#define START_Q 0.2f
#define START_AGO 25       // blocks from it to the code's evaluation: 307 ms
#define BIT NS(BIT_NS)     // 156.25 samples
#define CODE_Q 0.2f

// How far the phase of a tone of hz runs from the first half of n samples to the second: adds the product to h
static void halves(const sstv_rx *r, uint32_t a, int n, float hz, cpx *h) {
    cpx w = {1.0f, 0.0f}, d = turn(SSTV_LEAD - hz), s[2] = {{0.0f, 0.0f}, {0.0f, 0.0f}};
    n &= ~1;
    for (int i = 0; i < n; i++) {
        cpx v = mul(at(r, a + (uint32_t)i), w);
        s[i >= n / 2].re += v.re;
        s[i >= n / 2].im += v.im;
        w = mul(w, d);
    }
    cpx v = mulc(s[1], s[0]);
    h->re += v.re;
    h->im += v.im;
}

static void code(sstv_rx *r, uint32_t about) {   // a header whose start bit begins about there?
    float off = r->lead_hz, lead = SSTV_LEAD + off, low = SSTV_SYNC + off;
    // where the leader ends and the start bit begins: both correlated over 30 ms, in steps of 4 samples
    enum { B = 4, N = 39, S = 40 };   // samples of a step; steps in 30 ms; steps tried
    cpx *a = r->z, *b = r->z + (N + S);
    cpx da = turn(SSTV_LEAD - lead), db = turn(SSTV_LEAD - low), wa = {1.0f, 0.0f}, wb = wa;
    uint32_t ma = about - (uint32_t)(B * (N + S / 2)), mb = about - (uint32_t)(B * S / 2);
    for (int i = 0; i < N + S; i++) {
        a[i] = b[i] = (cpx){0.0f, 0.0f};
        for (int k = 0; k < B; k++) {
            cpx u = mul(at(r, ma++), wa), v = mul(at(r, mb++), wb);
            a[i].re += u.re;
            a[i].im += u.im;
            b[i].re += v.re;
            b[i].im += v.im;
            wa = mul(wa, da);
            wb = mul(wb, db);
        }
    }
    cpx sa = {0.0f, 0.0f}, sb = sa;
    for (int i = 0; i < N; i++) {
        sa.re += a[i].re, sa.im += a[i].im;
        sb.re += b[i].re, sb.im += b[i].im;
    }
    float best = -1.0f, y0 = 0.0f, y1 = 0.0f, last = 0.0f;
    int ib = 0;
    for (int i = 0; i < S; i++) {
        float y = sa.re * sa.re + sa.im * sa.im + sb.re * sb.re + sb.im * sb.im;
        if (y > best) {
            best = y;
            y0 = last;
            ib = i;
        } else if (i == ib + 1) {
            y1 = y;
        }
        last = y;
        sa.re += a[i + N].re - a[i].re, sa.im += a[i + N].im - a[i].im;
        sb.re += b[i + N].re - b[i].re, sb.im += b[i + N].im - b[i].im;
    }
    float f = 0.0f;   // the peak is a cusp: from the two points beside it
    if (ib > 0 && ib + 1 < S && best > 0.0f)
        f = 0.5f * (y1 - y0) / (best - osw_minf(y0, y1) + 1e-9f);
    double t = (double)about - (double)(B * S / 2) + (double)((float)B * ((float)ib + f)) - 0.5;
    int bits = 0, n = (int)BIT - 4;
    cpx h = {0.0f, 0.0f};
    float q = purity(r, (uint32_t)(t + 2.5), n, low);
    if (q < START_Q)
        return;
    halves(r, (uint32_t)(t + 2.5), n, low, &h);
    for (int k = 0; k < 9; k++) {   // seven bits, the parity, the stop bit
        uint32_t m = (uint32_t)(t + (double)(BIT * (float)(k + 1)) + 2.5);
        float one = purity(r, m, n, 1100.0f + off), zero = purity(r, m, n, 1300.0f + off), stop = purity(r, m, n, low);
        if (k == 8) {
            if (stop < one || stop < zero)
                return;
            q += stop;
        } else {
            if (stop > one && stop > zero)
                return;
            bits |= (one > zero) << k;
            q += osw_maxf(one, zero);
        }
        halves(r, m, n, k == 8 ? low : (one > zero ? 1100.0f : 1300.0f) + off, &h);
    }
    int par = bits ^ bits >> 4;
    par ^= par >> 2;
    par ^= par >> 1;
    if (q < 10.0f * CODE_Q || (par & 1))
        return;
    int id = sstv_by_vis(bits & 127);
    r->trig = 0u;
    if (id < 0) {
        r->other = (int16_t)(bits & 127);
        return;
    }
    r->other = -1;
    off += atan2f(h.im, h.re) / (TWO_PI * TS * (float)(n / 2));
    // from its end on the tuning error is out
    t += (double)(10.0f * BIT);
    uint32_t from = (uint32_t)t;
    mixer(r, r->off_hz + off);
    cpx d = turn(-off), w = {1.0f, 0.0f};
    for (uint32_t m = from; m != r->m; m++) {
        cpx z = mul(at(r, m), w);
        r->iq[m & RM][0] = (int16_t)lroundf(osw_clampf(z.re, -32767.0f, 32767.0f));
        r->iq[m & RM][1] = (int16_t)lroundf(osw_clampf(z.im, -32767.0f, 32767.0f));
        w = mul(w, d);
    }
    const sstv_mode *m = &k_modes[id];
    if (m->lead_ns) {   // Scottie's first pulse, which some senders leave out
        float len = NS(m->lead_ns);
        if (purity(r, from + 6u, (int)len - 10, SSTV_SYNC) > 0.05f * q)   // half the code's purity
            t += (double)len;
    }
    begin(r, id, t, false);
    quality(r, r->lead_q);
}

static void listening(sstv_rx *r) {   // every block
    cpx s = {0.0f, 0.0f}, l = s;
    float p = 1e-3f;
    for (uint32_t m = r->m - BLK; m != r->m; m++) {
        cpx z = at(r, m), v = mulc(z, at(r, m - LAG)), u = mulc(z, at(r, m - LAG2));
        s.re += v.re;
        s.im += v.im;
        l.re += u.re;
        l.im += u.im;
        p += z.re * z.re + z.im * z.im;
    }
    uint32_t k = r->m / BLK & 15u;
    r->blk[k].s = s;
    r->blk[k].l = l;
    r->blk[k].p = p;
    s = l = (cpx){0.0f, 0.0f};
    p = 0.0f;
    for (k = 0; k < 16; k++) {
        s.re += r->blk[k].s.re;
        s.im += r->blk[k].s.im;
        l.re += r->blk[k].l.re;
        l.im += r->blk[k].l.im;
        p += r->blk[k].p;
    }
    float q = sqrtf(l.re * l.re + l.im * l.im) / p;
    float off = atan2f(s.im, s.re) / (TWO_PI * TS * (float)LAG);   // roughly, and then within a turn of the long lag
    float turns = atan2f(l.im, l.re) / TWO_PI, step = 1.0f / (TS * (float)LAG2);
    off = step * (turns + floorf(off / step - turns + 0.5f));
    bool old = r->m - r->lead_m > 1600u && !(r->trig << (31 - START_AGO));   // 0.3 s, and no start bit waits for it
    if (q > LEAD_Q && fabsf(off) <= LEAD_MAX && (q >= r->lead_q || old)) {
        r->lead_q = q;
        r->lead_hz = off;
        r->lead_m = r->m;
    }
    r->trig <<= 1;
    if (r->lead_q > 0.0f && r->m - r->lead_m < 2600u &&   // 0.5 s
        purity(r, r->m - START_N, START_N, SSTV_SYNC + r->lead_hz) > START_Q)
        r->trig |= 1u;
    if (r->trig & 1u << START_AGO)
        code(r, r->m - START_AGO * BLK - START_N);
}

// ---------------------------------------------------------------- the sum of the sync pulses over a line
#define STEP 4             // samples a step
#define TOLD 16            // samples of the correlation: 3 ms
#define FOLD_K 0.75f       // what a line leaves of the sum before it

static void folding(sstv_rx *r) {   // every STEP samples
    float line = line_of(r);
    double pos = (double)r->m - 0.5 * (double)(TOLD + 1) - r->t;
    pos -= floor(pos / (double)line) * (double)line;
    int k = (int)(pos / (double)STEP);
    float q = purity(r, r->m - TOLD, TOLD, SSTV_SYNC);
    if (k < SSTV_FOLD)
        r->fold[k] = (uint16_t)((float)r->fold[k] * FOLD_K + q * (1.0f - FOLD_K) * 65535.0f);
}

// The place of the pulse in the sum: its middle from the start of the cycle on [samples], and its mean purity
static float folded(const sstv_rx *r, float *mid) {
    const sstv_mode *m = &k_modes[r->id];
    int n = (int)(r->cyc / (float)m->per / (float)STEP + 0.5f), w = 0, ib = 0;
    for (int i = 0; i < m->n; i++)
        if (m->part[i].what == SSTV_PULSE)
            w = (int)(NS(m->part[i].ns) / (float)STEP + 0.5f);
    n = n > SSTV_FOLD ? SSTV_FOLD : n;
    uint32_t s = 0u, best = 0u;
    for (int i = 0; i < w; i++)
        s += r->fold[i];
    for (int i = 0; i < n; i++) {
        if (s > best) {
            best = s;
            ib = i;
        }
        s += (uint32_t)r->fold[(i + w) % n] - r->fold[i];
    }
    float c = 0.0f, g = 1.0f;   // the centre of gravity
    for (int i = -2; i < w + 2; i++) {
        float v = (float)r->fold[(ib + i + n) % n];
        c += v * (float)i;
        g += v;
    }
    *mid = ((float)ib + c / g + 0.5f) * (float)STEP;
    return (float)best / (float)w / 65535.0f;
}

// At the end of each line of the sum: when it shows the pulses, the picture begins there, or goes on there after a gap
static void finding(sstv_rx *r) {
    float mid, q = folded(r, &mid);
    r->folds += r->folds < 255;
    q /= 1.0f - powf(FOLD_K, (float)r->folds);   // of the first lines the sum still lacks a part
    if (r->folds < 2 || q < (r->folds < 4 ? 0.55f : 0.4f))
        return;
    const sstv_mode *m = &k_modes[r->id];
    float off = 0.0f, len = 0.0f;   // of the first pulse in the cycle
    for (int i = 0; i < m->n; i++) {
        if (m->part[i].what == SSTV_PULSE) {
            len = NS(m->part[i].ns);
            break;
        }
        off += NS(part_ns(&m->part[i]));
    }
    float d = mid - 0.5f * len - off;
    if (r->state == SSTV_PICTURE) {
        float l = line_of(r);
        d -= l * floorf(d / l + 0.5f);
        r->t += (double)d;
        r->ptt = 16.0f;
        r->ptr = 0.0f;
        r->miss = 0;
        r->odd = 0;
        return;
    }
    double t = r->t + (double)d;
    while (t < (double)r->m - (double)(SSTV_RING - 100))
        t += (double)r->cyc;
    begin(r, r->id, t, true);
    quality(r, q);
}

// ---------------------------------------------------------------- the receiver
void sstv_rx_init(sstv_rx *r, uint16_t *img) {
    memset(r, 0, sizeof *r);
    r->img = img;
    r->id = r->other = -1;
    r->osc = (cpx){1.0f, 0.0f};
    float sum = 0.0f;
    for (int k = 0; k < SSTV_NT; k++) {   // a lowpass of BP_HZ (Blackman), turned to 1900 Hz
        float d = (float)k - 0.5f * (float)(SSTV_NT - 1), a = TWO_PI * BP_HZ / SSTV_FS * d;
        float w = TWO_PI * ((float)k + 0.5f) / (float)SSTV_NT;
        float h = sinf(a) / a * (0.42f - 0.5f * cosf(w) + 0.08f * cosf(2.0f * w));
        r->hr[k] = h * cosf(TWO_PI * SSTV_LEAD / SSTV_FS * d);
        r->hi[k] = h * sinf(TWO_PI * SSTV_LEAD / SSTV_FS * d);
        sum += h;
    }
    for (int k = 0; k < SSTV_NT; k++) {
        r->hr[k] *= 2.0f * IQ_ONE / sum;
        r->hi[k] *= 2.0f * IQ_ONE / sum;
    }
    r->m = SSTV_RING;
    listen_again(r, SSTV_LISTEN);
}

void sstv_rx_feed(sstv_rx *r, const float *x, int n) {
    for (int i = 0; i < n; i++) {
        r->xi = r->xi ? r->xi - 1u : SSTV_NT - 1u;   // the newest sample first
        r->x[r->xi] = r->x[r->xi + SSTV_NT] = x[i];
        if (++r->dec < DEC)
            continue;
        r->dec = 0;
        const float *p = &r->x[r->xi];
        cpx y = {0.0f, 0.0f};
        for (int k = 0; k < SSTV_NT; k++) {
            y.re += r->hr[k] * p[k];
            y.im += r->hi[k] * p[k];
        }
        y = mul(y, r->osc);
        r->osc = mul(r->osc, r->step);
        int16_t *o = r->iq[r->m & RM];
        o[0] = (int16_t)osw_clampf(y.re, -32767.0f, 32767.0f);
        o[1] = (int16_t)osw_clampf(y.im, -32767.0f, 32767.0f);
        r->m++;
        if (r->m & (STEP - 1))
            continue;
        if (!(r->m & (BLK - 1))) {
            float g = 1.5f - 0.5f * (r->osc.re * r->osc.re + r->osc.im * r->osc.im);   // its length stays 1
            r->osc.re *= g;
            r->osc.im *= g;
            if (r->state != SSTV_PICTURE || r->miss > 3)
                listening(r);
        }
        if (r->state == SSTV_PICTURE)
            picture(r);
        if (r->state == SSTV_FIND || (r->state == SSTV_PICTURE && r->miss >= GAP)) {
            folding(r);
            if ((float)(r->m - r->fold_m) >= line_of(r) * (float)(r->folds + 1))
                finding(r);
        }
    }
}

void sstv_rx_start(sstv_rx *r, int id) {
    const sstv_mode *m = sstv_get(id);
    if (!m)
        return;
    listen_again(r, SSTV_FIND);
    r->id = (int8_t)id;
    r->by_hand = true;
    r->line = r->good = 0;
    r->t = (double)r->m;
    r->cyc = NS(sstv_cycle_ns(m));
    r->rate = 0.0f;
    fold_new(r);
}

void sstv_rx_stop(sstv_rx *r) {
    listen_again(r, SSTV_LISTEN);
}

void sstv_rx_shift(sstv_rx *r, float hz) {
    if (r->state == SSTV_PICTURE || r->state == SSTV_FIND)   // else the next leader tells
        mixer(r, r->off_hz + hz);
}
