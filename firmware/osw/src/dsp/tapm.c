// Measurements on the receiver's I/Q, see tapm.h.
// SPDX-License-Identifier: MIT
#include "tapm.h"

#include <math.h>
#include <string.h>

#define STRETCH 32   // samples between two exact phases of the bins and of the window

static inline void fence(void) {
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
}

// sin and cos of 2 pi x, x in turns, within 3e-7 (no double arithmetic: core 1 has no double FPU)
static cpx turn(float x) {
    x -= floorf(x + 0.5f);                       // -0.5..0.5
    float qf = floorf(x * 4.0f + 0.5f);          // quadrant
    float r = (x - 0.25f * qf) * 6.28318531f, r2 = r * r;
    float s = r * (1.0f + r2 * (-1.6666667e-1f + r2 * (8.3333333e-3f + r2 * -1.9841270e-4f)));
    float c = 1.0f + r2 * (-0.5f + r2 * (4.1666667e-2f + r2 * (-1.3888889e-3f + r2 * 2.4801587e-5f)));
    switch ((int)qf & 3) {
    case 0: return (cpx){c, s};
    case 1: return (cpx){-s, c};
    case 2: return (cpx){-c, -s};
    default: return (cpx){s, -c};
    }
}

static cpx phasor(uint64_t ph) {   // e^(j 2 pi ph / 2^64)
    return turn((float)(uint32_t)(ph >> 40) * (1.0f / 16777216.0f));
}

void tapm_start(tapm_t *m, const double *f_hz, int nbins, double fs) {
    m->on = false;
    fence();
    for (int spin = 0; m->busy && spin < 1000000; spin++)   // core 1 leaves a block it is in (microseconds)
        fence();
    nbins = nbins < 0 ? 0 : nbins > TAPM_BINS ? TAPM_BINS : nbins;
    m->nbins = nbins;
    for (int k = 0; k < nbins; k++) {
        double turns = -f_hz[k] / fs;   // a sample's turn of the kernel e^(-j 2 pi f t / fs)
        turns -= floor(turns);
        m->inc[k] = (uint64_t)(turns * 18446744073709551616.0);
        m->rot[k] = phasor(m->inc[k]);
        m->ph[k] = 0;
    }
    m->t = 0;
    m->gen = 0;
    m->armed = m->done = 0;
    fence();
    m->on = true;
}

void tapm_stop(tapm_t *m) {
    m->on = false;
}

bool tapm_running(const tapm_t *m) {
    return m->on;
}

uint32_t tapm_arm(tapm_t *m, uint32_t skip, uint32_t n) {
    m->skip = skip;
    m->n = n < 16u ? 16u : n;
    fence();
    m->armed = m->armed + 1u;
    return m->armed;
}

bool tapm_get(const tapm_t *m, uint32_t gen, tapm_win *w) {
    if (gen == 0 || m->done != gen)
        return false;
    fence();
    *w = m->res;
    return true;
}

static void finish(tapm_t *m) {
    float ws = 0.5f * (float)m->cur_n;   // the sum of the periodic Hann window
    for (int k = 0; k < m->nbins; k++) {
        m->res.re[k] = (float)m->acc_re[k] / ws;
        m->res.im[k] = (float)m->acc_im[k] / ws;
    }
    m->res.peak = m->peak;
    m->res.rms = sqrtf((float)(m->pw / (double)m->cur_n));
    fence();
    m->done = m->gen;
    m->gen = 0;
}

static void feed(tapm_t *m, const cpx *iq, int n);

void tapm_feed(tapm_t *m, const cpx *iq, int n) {
    m->busy = true;   // before looking at on: tapm_start sets on, then waits for busy
    fence();
    if (m->on)
        feed(m, iq, n);
    fence();
    m->busy = false;
}

static void feed(tapm_t *m, const cpx *iq, int n) {
    int j = 0;
    while (j < n) {
        if (m->gen == 0 && m->armed != m->done) {   // the armed window begins
            fence();
            m->gen = m->armed;
            m->left = m->skip;
            m->cur_n = m->n;
            m->i = 0;
            for (int k = 0; k < m->nbins; k++)
                m->acc_re[k] = m->acc_im[k] = 0.0;
            m->pw = 0.0;
            m->peak = 0.0f;
        }
        int c = n - j;   // a stretch with nothing to change in between
        if (m->gen != 0 && m->left > 0) {
            if ((uint32_t)c > m->left)
                c = (int)m->left;
            m->left -= (uint32_t)c;
        } else if (m->gen != 0) {
            uint32_t rest = m->cur_n - m->i;
            if ((uint32_t)c > rest)
                c = (int)rest;
            if (c > STRETCH)
                c = STRETCH;
            if (m->i == 0)
                m->res.t0 = m->t;
            float wv[STRETCH], pw = 0.0f, pk = m->peak, dn = 1.0f / (float)m->cur_n;
            for (int i = 0; i < c; i++) {   // the Hann window 0.5 - 0.5 cos(2 pi i / n)
                wv[i] = 0.5f - 0.5f * turn((float)(m->i + (uint32_t)i) * dn).re;
                const cpx x = iq[j + i];
                pw += x.re * x.re + x.im * x.im;
                float ax = fabsf(x.re), ay = fabsf(x.im);
                pk = ax > pk ? ax : pk;
                pk = ay > pk ? ay : pk;
            }
            m->pw += pw;
            m->peak = pk;
            for (int k = 0; k < m->nbins; k++) {
                cpx p = phasor(m->ph[k]), r = m->rot[k];
                float sr = 0.0f, si = 0.0f;
                for (int i = 0; i < c; i++) {
                    const cpx x = iq[j + i];
                    float a = wv[i] * x.re, b = wv[i] * x.im;
                    sr += a * p.re - b * p.im;
                    si += a * p.im + b * p.re;
                    float t = p.re * r.re - p.im * r.im;
                    p.im = p.re * r.im + p.im * r.re;
                    p.re = t;
                }
                m->acc_re[k] += sr;
                m->acc_im[k] += si;
            }
            m->i += (uint32_t)c;
        }
        for (int k = 0; k < m->nbins; k++)
            m->ph[k] += m->inc[k] * (uint64_t)c;
        m->t += (uint32_t)c;
        j += c;
        if (m->gen != 0 && m->left == 0 && m->i >= m->cur_n)
            finish(m);
    }
}

float tapm_dbfs(const tapm_win *w, int bin) {
    float p = w->re[bin] * w->re[bin] + w->im[bin] * w->im[bin];
    return 10.0f * log10f(p + 1e-30f);
}

float tapm_phase(const tapm_win *w, int bin) {
    return atan2f(w->im[bin], w->re[bin]);
}
