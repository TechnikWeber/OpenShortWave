// SPDX-License-Identifier: MIT
#include "iqcal.h"

#include <math.h>
#include <string.h>

#include "rxdsp.h"

#define PI_D 3.14159265358979323846

static cpx cmul(cpx a, cpx b) {
    return (cpx){a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re};
}

static void unit(cpx *p) {
    float r = sqrtf(p->re * p->re + p->im * p->im);
    if (r > 0.0f) {
        p->re /= r;
        p->im /= r;
    }
}

void iqcal_start(iqcal_t *m, double f_hz, double fs, int blocks) {
    memset(m, 0, sizeof *m);
    double w = 2.0 * PI_D * f_hz / fs;
    m->rot = (cpx){(float)cos(w), (float)-sin(w)};
    m->wrot = (cpx){(float)cos(2.0 * PI_D / IQC_N), (float)sin(2.0 * PI_D / IQC_N)};
    m->ph = m->wph = (cpx){1.0f, 0.0f};
    m->want = blocks < 1 ? 1 : blocks;
}

static void block_done(iqcal_t *m) {
    double xr = m->xr, xi = m->xi, yr = m->yr, yi = m->yi;
    double xx = xr * xr + xi * xi;
    m->sxx += xx;
    m->syy += yr * yr + yi * yi;
    m->sxy_re += xr * yr + xi * yi;   // X conj(Y)
    m->sxy_im += xi * yr - xr * yi;
    if (xx > 0.0) {   // Y / X = Y conj(X) / |X|^2
        double rr = (yr * xr + yi * xi) / xx, ri = (yi * xr - yr * xi) / xx;
        m->r_re += rr;
        m->r_im += ri;
        m->r2 += rr * rr + ri * ri;
    }
    m->xr = m->xi = m->yr = m->yi = 0.0f;
    m->n = 0;
    m->wph = (cpx){1.0f, 0.0f};
    unit(&m->ph);
    m->blocks++;
}

bool iqcal_push(iqcal_t *m, const cpx *iq, int n) {
    for (int i = 0; i < n && m->blocks < m->want; i++) {
        float x = iq[i].re, y = iq[i].im;
        float ax = fabsf(x), ay = fabsf(y);
        if (ax > m->peak)
            m->peak = ax;
        if (ay > m->peak)
            m->peak = ay;
        float w = 0.5f - 0.5f * m->wph.re, wx = w * x, wy = w * y;
        m->xr += wx * m->ph.re;
        m->xi += wx * m->ph.im;
        m->yr += wy * m->ph.re;
        m->yi += wy * m->ph.im;
        m->ph = cmul(m->ph, m->rot);
        m->wph = cmul(m->wph, m->wrot);
        if (++m->n == IQC_N)
            block_done(m);
    }
    return m->blocks >= m->want;
}

// The power of c1 X + c2 Y, summed over the blocks: |c1|^2 Sxx + |c2|^2 Syy + 2 Re(c1 conj(c2) Sxy).
static double power(const iqcal_t *m, double c1r, double c1i, double c2r, double c2i) {
    double pr = c1r * c2r + c1i * c2i, pi = c1i * c2r - c1r * c2i;
    return (c1r * c1r + c1i * c1i) * m->sxx + (c2r * c2r + c2i * c2i) * m->syy +
           2.0 * (pr * m->sxy_re - pi * m->sxy_im);
}

// With the correction Q' = qa Q + qb I the carrier is X + jQ' = (1 + j qb) X + j qa Y, and the image, conjugated,
// X - jQ' = (1 - j qb) X - j qa Y.
static double carrier(const iqcal_t *m, double qa, double qb) {
    return power(m, 1.0, qb, 0.0, qa);
}

static float image_db(const iqcal_t *m, double qa, double qb) {
    double c = carrier(m, qa, qb), i = power(m, 1.0, -qb, 0.0, -qa);
    return (float)(10.0 * log10((fmax(i, 0.0) + 1e-300) / (c + 1e-300)));
}

void iqcal_result_get(const iqcal_t *m, float qa, float qb, iqcal_result *r) {
    memset(r, 0, sizeof *r);
    r->peak = m->peak;
    r->blocks = m->blocks;
    r->gain = 1.0f;
    r->level_dbfs = -200.0f;
    if (m->blocks < 1 || !(m->sxx > 0.0) || !(m->syy > 0.0))
        return;
    // Y / X over the blocks, weighted by |X|^2: conj(Sxy) / Sxx; it is -j e^(j ph) / g
    double rr = m->sxy_re / m->sxx, ri = -m->sxy_im / m->sxx;
    r->gain = (float)(1.0 / hypot(rr, ri));
    r->phase_deg = (float)(atan2(rr, -ri) * 180.0 / PI_D);
    float qa1, qb1;
    rxd_iq_coeffs(r->gain, r->phase_deg, &qa1, &qb1);
    r->image_raw_db = image_db(m, 1.0, 0.0);
    r->image_now_db = image_db(m, qa, qb);
    r->image_new_db = image_db(m, qa1, qb1);
    double a = sqrt(carrier(m, qa1, qb1) / m->blocks) / (IQC_N / 2.0);   // the Hann window sums to N / 2
    r->level_dbfs = (float)(20.0 * log10(a + 1e-30));
    double k = 1.0 / m->blocks, mr = m->r_re * k, mi = m->r_im * k, mm = mr * mr + mi * mi;
    double var = m->r2 * k - mm;
    r->scatter_db = (float)(10.0 * log10((fmax(var, 0.0) + 1e-30) / (mm + 1e-300)));
}
