// The calibration follows the antenna, see pdtrack.h.
// SPDX-License-Identifier: MIT
#include "pdtrack.h"

#include <math.h>
#include <string.h>

#include "turn.h"

#define PDT_MEMORY 40.0f      // stretches that count: a new antenna is learnt in some 40 of them
#define PDT_STIFF 3000.0f     // how stiff the ratio is from point to point: it changes by some 3 % (1000 = 1 / 0.03^2),
                              // and of the tap's samples only every third or so has an error of its own
#define PDT_REST 10.0f        // ... and the feedthrough on its ratio to the point after it: by 1 % of the rated output
#define PDT_LEFT_LEAST 3e-4f  // the tap's error counts as so much of its power at least
#define PDT_EXPLAINED 0.9f    // a stretch the known characteristic explains less is dropped, ...
#define PDT_JUMP 3.0f         // ... and so many times as much left over as before, in PDT_JUMPS stretches in a row,
#define PDT_JUMPS 3           // means another antenna
#define PDT_SKEW_N 9          // stretches for how late the supply comes, at least, ...
#define PDT_SKEW_W 0.02f      // ... and their weight, of vtop^2: a slow envelope tells little about it
#define PDT_BAD 3             // ... and after so many in a row the delay is searched again
#define PDT_V_LEAST 0.2f      // the highest supply of a stretch, of vtop, below which it tells too little
#define PDT_SPREAD 0.02f      // the variance of the supply over its mean square, below which it is a steady tone
#define PDT_V_OVER 1.03f      // the supply may be so much above vtop (the points' line goes on)
#define SEARCH_STEP 4.0f      // the first search for the delay [samples of the transmission]
#define TRIES 14              // steps to the best delay at most, ...
#define STEP_GAIN 1e-4f       // ... each to a share that is so much better: a slow signal has no best delay

enum { S_TURN, S_SEARCH, S_MID, S_LOW, S_HIGH, S_SUM };

static inline cpx mul(cpx a, cpx b) {
    return (cpx){a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re};
}

static inline cpx mulc(cpx a, cpx b) {   // conj(a) b
    return (cpx){a.re * b.re + a.im * b.im, a.re * b.im - a.im * b.re};
}

static inline float abs2(cpx a) {
    return a.re * a.re + a.im * a.im;
}

static void clear_sums(pdt_t *t) {
    memset(t->g0, 0, sizeof t->g0);
    memset(t->g1, 0, sizeof t->g1);
    memset(t->b, 0, sizeof t->b);
    t->summed = t->jumps = 0;
}

void pdt_start(pdt_t *t, const float *mag, const float *ph, float vtop) {
    t->vtop = vtop;
    for (int k = 0; k < PDT_N; k++) {
        float v = vtop * (float)k / (float)(PDT_N - 1);
        t->c[k] = mag ? (cpx){mag[k] * cosf(ph[k]), mag[k] * sinf(ph[k])} : (cpx){v, 0.0f};
    }
    memcpy(t->ref, t->c, sizeof t->ref);
    clear_sums(t);
    t->left = 0.0f;
    t->good = t->dropped = 0;
    t->skew_s = t->skew_w = 0.0f;
    t->skew_n = 0;
}

// c at a supply v, its place among the points in *k and *f
static inline cpx c_at(const pdt_t *t, float v, int *k, float *f) {
    float x = v / t->vtop * (float)(PDT_N - 1);
    int i = (int)x;
    i = i > PDT_N - 2 ? PDT_N - 2 : i;
    float fr = x - (float)i;
    *k = i;
    *f = fr;
    return (cpx){t->c[i].re + fr * (t->c[i + 1].re - t->c[i].re), t->c[i].im + fr * (t->c[i + 1].im - t->c[i].im)};
}

cpx pdt_table(const float *mag, const float *ph, float vtop, float v) {
    float x = v / vtop * (float)(PDT_N - 1);
    int k = x >= (float)(PDT_N - 1) ? PDT_N - 2 : (int)x;
    float g1 = mag[k + 1] * (x - (float)k), g0 = mag[k] * (1.0f - (x - (float)k));
    return (cpx){g0 * cosf(ph[k]) + g1 * cosf(ph[k + 1]), g0 * sinf(ph[k]) + g1 * sinf(ph[k + 1])};
}

void pdt_regrid(pdt_t *t, float vtop, const float *mag, const float *ph, float top) {
    cpx c[PDT_N], on = {1.0f, 0.0f};   // where the other one goes on: turned and scaled to meet this one's top
    if (mag) {
        cpx e = pdt_table(mag, ph, top, t->vtop);
        if (abs2(e) > 0.0f)
            on = (cpx){e.re / abs2(e) * t->vtop, -e.im / abs2(e) * t->vtop};
    }
    for (int i = 0; i < PDT_N; i++) {
        float v = vtop * (float)i / (float)(PDT_N - 1), f;
        int k;
        if (v <= t->vtop)
            c[i] = c_at(t, v, &k, &f);
        else
            c[i] = mag ? mul(pdt_table(mag, ph, top, v), on) : (cpx){v, 0.0f};
    }
    cpx e = c[PDT_N - 1], n = {e.re / abs2(e) * vtop, -e.im / abs2(e) * vtop};
    for (int i = 0; i < PDT_N; i++)   // the top is another point now: again c(vtop) = vtop
        c[i] = mul(c[i], n);
    memcpy(t->c, c, sizeof c);
    memcpy(t->ref, c, sizeof c);
    t->vtop = vtop;
    clear_sums(t);
}

// The supply and the Si5351's phase [turns] when the tap's sample i left the stage, if the tap is late by `late`.
static inline float sent(const pdt_rec *r, int i, float late, float *turns) {
    float p = r->at + PDT_STEP * (float)i - late;
    int j = (int)p;
    float f = p - (float)j;
    const txd_ref *a = &r->ref[j], *b = a + 1;
    *turns = ((float)a->th + f * (float)(int16_t)(b->th - a->th)) * (1.0f / 65536.0f);
    return ((float)a->v + f * ((float)b->v - (float)a->v)) * (1.0f / TXD_REF_V);
}

// How well the known characteristic explains the tap at a delay: the share of its power, 0..1.
static float explained(const pdt_t *t, const pdt_rec *r, float late) {
    cpx s = {0.0f, 0.0f};
    float pm = 0.0f, py = 0.0f;
    for (int i = 0; i < PDT_TAP; i++) {
        float th, f;
        int k;
        float v = sent(r, i, late, &th);
        cpx m = mul(c_at(t, v, &k, &f), turn_cpx(th)), y = {r->tap[i].re, r->tap[i].im}, x = mulc(m, y);
        s.re += x.re;
        s.im += x.im;
        pm += abs2(m);
        py += abs2(y);
    }
    return pm * py > 0.0f ? abs2(s) / (pm * py) : 0.0f;
}

// The receiver's DC and the carrier's turn out of the tap's samples; false if the stretch tells nothing.
static bool prepare(const pdt_t *t, pdt_rec *r) {
    float mean = 0.0f, sq = 0.0f, top = 0.0f;
    int32_t dc_re = 0, dc_im = 0;
    for (int i = 0; i < PDT_TAP; i++) {
        dc_re += r->tap[i].re;
        dc_im += r->tap[i].im;
    }
    const cpx dc = {(float)dc_re / (float)PDT_TAP, (float)dc_im / (float)PDT_TAP};
    uint32_t ph = 0;
    for (int i = 0; i < PDT_TAP; i++, ph -= t->turn) {
        cpx y = {(float)r->tap[i].re - dc.re, (float)r->tap[i].im - dc.im};
        y = mul(y, turn_cpx((float)(int32_t)ph * (1.0f / 4294967296.0f)));
        r->tap[i].re = (int16_t)lroundf(y.re);
        r->tap[i].im = (int16_t)lroundf(y.im);
        float th, v = sent(r, i, t->locked ? t->late : 0.5f * (PDT_LATE_MIN + PDT_LATE_MAX), &th);
        mean += v;
        sq += v * v;
        top = v > top ? v : top;
    }
    mean /= (float)PDT_TAP;
    sq /= (float)PDT_TAP;
    return top > PDT_V_LEAST * t->vtop && top < PDT_V_OVER * t->vtop && sq - mean * mean > PDT_SPREAD * sq;
}

// The normal equations, solved for the ratio x of the characteristic to its reference: a Hermitian tridiagonal system.
// Two things are known beforehand, and weigh as much as the tap's error makes them: x changes little from one point to
// the next, and the feedthrough, c at V = 0, turns and grows as the point after it.
static void solve(pdt_t *t) {
    enum { N = PDT_N };
    const cpx *r = t->ref;
    const float d0 = 0.25f * t->vtop / (float)(N - 1);   // c at V = 0 may be 0 in the reference: its unknown is c / d0
    float d[N], p = 0.0f, n = 0.0f;
    cpx u[N], x[N];
    for (int k = 0; k < N; k++) {
        cpx c = k ? r[k] : (cpx){d0, 0.0f};
        d[k] = abs2(c) * t->g0[k];
        x[k] = mulc(c, t->b[k]);
        if (k < N - 1) {
            cpx m = mulc(c, r[k + 1]);
            u[k] = (cpx){m.re * t->g1[k], m.im * t->g1[k]};
        }
        p += abs2(r[k]) * t->g0[k];
        n += t->g0[k];
    }
    const float s = PDT_STIFF * t->left * p / n, w = PDT_REST * s;
    for (int k = 1; k < N - 1; k++) {
        d[k] += s;
        d[k + 1] += s;
        u[k].re -= s;
    }
    d[0] += w * d0 * d0;
    d[1] += w * abs2(r[0]);
    u[0].re -= w * d0 * r[0].re;
    u[0].im -= w * d0 * r[0].im;
    for (int k = 1; k < N; k++) {
        float f = 1.0f / d[k - 1];
        cpx l = {u[k - 1].re * f, -u[k - 1].im * f}, q = mul(l, x[k - 1]);
        d[k] -= abs2(u[k - 1]) * f;
        x[k].re -= q.re;
        x[k].im -= q.im;
    }
    for (int k = N - 1; k >= 0; k--) {
        if (k < N - 1) {
            cpx q = mul(u[k], x[k + 1]);
            x[k].re -= q.re;
            x[k].im -= q.im;
        }
        x[k].re /= d[k];
        x[k].im /= d[k];
    }
    float top2 = abs2(x[N - 1]);
    if (!(top2 > 0.0f && top2 < 1e12f))
        return;
    cpx inv = {x[N - 1].re / top2, -x[N - 1].im / top2};   // 1 / the ratio at the top
    for (int k = 0; k < N; k++) {
        cpx q = mul(x[k], inv);
        t->c[k] = k ? mul(r[k], q) : (cpx){d0 * q.re, d0 * q.im};
    }
    t->c[N - 1] = (cpx){t->vtop, 0.0f};
    float a = sqrtf(top2);   // the characteristic's phase is another one now: the sums follow
    cpx turn = {inv.re * a, inv.im * a};
    for (int k = 0; k < N; k++)
        t->b[k] = mul(t->b[k], turn);
}

// The stretch into the sums; the share of it the characteristic known before explains.
static float add(pdt_t *t, const pdt_rec *r) {
    cpx s = {0.0f, 0.0f}, sd = {0.0f, 0.0f}, b[PDT_N];
    float pm = 0.0f, py = 0.0f, d1 = 0.0f, d2 = 0.0f;
    const float keep = 1.0f - 1.0f / PDT_MEMORY, slope = (float)(PDT_N - 1) / t->vtop * (1.0f / TXD_REF_V);
    memset(b, 0, sizeof b);
    for (int k = 0; k < PDT_N; k++) {
        t->g0[k] *= keep;
        t->g1[k] *= keep;
        t->b[k].re *= keep;
        t->b[k].im *= keep;
    }
    for (int i = 0; i < PDT_TAP; i++) {
        float th, f;
        int k;
        float v = sent(r, i, t->late, &th);
        cpx m = c_at(t, v, &k, &f), y = {r->tap[i].re, r->tap[i].im};
        y = mulc(turn_cpx(th), y);
        cpx x = mulc(m, y);
        s.re += x.re;
        s.im += x.im;
        pm += abs2(m);
        py += abs2(y);
        t->g0[k] += (1.0f - f) * (1.0f - f);
        t->g0[k + 1] += f * f;
        t->g1[k] += (1.0f - f) * f;
        b[k].re += (1.0f - f) * y.re;
        b[k].im += (1.0f - f) * y.im;
        b[k + 1].re += f * y.re;
        b[k + 1].im += f * y.im;
        // how fast |c| changes there, of |c|: along it a supply that comes late leaves its error
        const txd_ref *q = &r->ref[(int)(r->at + PDT_STEP * (float)i - t->late)];
        cpx dc = {t->c[k + 1].re - t->c[k].re, t->c[k + 1].im - t->c[k].im};
        float m2 = abs2(m), d = mulc(m, dc).re * slope * ((float)q[1].v - (float)q[0].v);
        if (m2 > 1e-4f * t->vtop * t->vtop) {
            float rel = d / m2;
            sd.re += rel * x.re;
            sd.im += rel * x.im;
            d1 += d;
            d2 += d * rel;
        }
    }
    float a = sqrtf(abs2(s));
    if (!(a > 0.0f && pm > 0.0f))
        return 0.0f;
    cpx turn = {s.re / a, -s.im / a};   // to the phase of the known characteristic
    for (int k = 0; k < PDT_N; k++) {
        cpx x = mul(b[k], turn);
        t->b[k].re += x.re;
        t->b[k].im += x.im;
    }
    t->skew_s += d1 - (s.re * sd.re + s.im * sd.im) * pm / (a * a);
    t->skew_w += d2;
    t->skew_n++;
    return a * a / (pm * py);
}

bool pdt_skew(pdt_t *t, float *late) {
    if (t->skew_n < PDT_SKEW_N || !(t->skew_w > PDT_SKEW_W * t->vtop * t->vtop))
        return false;
    *late = 2.0f * t->skew_s / t->skew_w;   // the delay found lies between the two, about half-way
    t->skew_s = t->skew_w = 0.0f;
    t->skew_n = 0;
    return true;
}

void pdt_begin(pdt_t *t, double f_hz, double fs) {
    double turns = f_hz * PDT_TAP_EVERY / fs;
    turns -= floor(turns);
    t->turn = (uint32_t)(turns * 4294967296.0);
    t->state = S_TURN;
    t->tries = 0;
}

static pdt_result drop(pdt_t *t) {
    t->dropped++;
    return PDT_DROPPED;
}

pdt_result pdt_step(pdt_t *t, pdt_rec *r) {
    switch (t->state) {
    case S_TURN:
        if (r->peak > 0.9f || r->at < PDT_FIRST || r->at > PDT_FIRST + 2.0f || !prepare(t, r))
            return drop(t);
        t->at = t->locked ? t->late : PDT_LATE_MIN;
        t->best_q = -1.0f;
        t->state = t->locked ? S_MID : S_SEARCH;
        return PDT_BUSY;
    case S_SEARCH: {
        float q = explained(t, r, t->at);
        if (q > t->best_q + 1e-3f) {   // a two-tone looks the same every period: the first one
            t->best_q = q;
            t->best = t->at;
        }
        t->at += SEARCH_STEP;
        if (t->at <= PDT_LATE_MAX)
            return PDT_BUSY;
        t->at = t->best;
        t->state = S_MID;
        return PDT_BUSY;
    }
    case S_MID:
        t->q1 = explained(t, r, t->at);
        t->state = S_LOW;
        return PDT_BUSY;
    case S_LOW:
        t->q0 = explained(t, r, t->at - 1.0f);
        t->tries++;
        if (t->q0 > t->q1 + STEP_GAIN && t->tries < TRIES && t->at - 1.0f >= PDT_LATE_MIN) {
            t->q2 = t->q1;
            t->q1 = t->q0;
            t->at -= 1.0f;
            return PDT_BUSY;
        }
        t->state = t->tries == 1 ? S_HIGH : S_SUM;   // after a step down the one above is known
        return PDT_BUSY;
    case S_HIGH:
        t->q2 = explained(t, r, t->at + 1.0f);
        t->tries++;
        if (t->q2 > t->q1 + STEP_GAIN && t->tries < TRIES && t->at + 1.0f <= PDT_LATE_MAX) {
            t->q0 = t->q1;
            t->q1 = t->q2;
            t->at += 1.0f;
            return PDT_BUSY;
        }
        t->state = S_SUM;
        return PDT_BUSY;
    default: {
        float den = t->q0 - 2.0f * t->q1 + t->q2, d = den < -STEP_GAIN ? 0.5f * (t->q0 - t->q2) / den : 0.0f;
        if (t->q1 < PDT_EXPLAINED) {   // the delay is not this one, or the tap hears something else
            if (++t->bad >= PDT_BAD)
                t->locked = false;
            return drop(t);
        }
        t->late = t->at + (d > 1.0f ? 1.0f : d < -1.0f ? -1.0f : d);
        t->late = t->late > PDT_LATE_MAX ? PDT_LATE_MAX : t->late < PDT_LATE_MIN ? PDT_LATE_MIN : t->late;
        t->locked = true;
        t->bad = 0;
        float left = 1.0f - add(t, r);
        left = left > PDT_LEFT_LEAST ? left : PDT_LEFT_LEAST;
        t->jumps = t->summed >= PDT_JUMPS && left > PDT_JUMP * t->left ? t->jumps + 1 : 0;
        if (t->jumps >= PDT_JUMPS) {   // another antenna: from what is known now, with this stretch alone
            memcpy(t->ref, t->c, sizeof t->ref);
            clear_sums(t);
            add(t, r);
        }
        t->left = t->jumps ? t->left : t->left + (left - t->left) / (float)(t->summed < 9 ? t->summed + 1 : 10);
        if (!t->summed)
            t->left = left;
        t->summed++;
        t->good++;
        solve(t);
        return PDT_USED;
    }
    }
}

bool pdt_get(const pdt_t *t, float *mag, float *ph) {
    const float pi = 3.14159265f;
    for (int k = PDT_N - 1; k >= 0; k--) {
        mag[k] = sqrtf(abs2(t->c[k]));
        ph[k] = 0.0f;
        if (k < PDT_N - 1) {
            ph[k] = ph[k + 1];
            if (mag[k] > 0.003f * t->vtop) {
                float d = atan2f(t->c[k].im, t->c[k].re) - ph[k + 1];
                ph[k] += d > pi ? d - 2.0f * pi : d < -pi ? d + 2.0f * pi : d;
            }
        }
        if (!(mag[k] < 3.0f && fabsf(ph[k]) < (k ? 2.1f : 3.2f)))
            return false;
        if (k < PDT_N - 1 && k >= PDT_N / 4 && mag[k] >= mag[k + 1])
            return false;
    }
    return true;
}
