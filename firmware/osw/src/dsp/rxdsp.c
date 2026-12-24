// SPDX-License-Identifier: MIT
#include "rxdsp.h"

#include <math.h>
#include <string.h>

#define PI_D 3.14159265358979323846
#define DC_COEF 2e-4f        // DC removal at the input: about 3 Hz
#define AM_COEF 6.4e-4f      // the carrier of AM: 0.1 s
#define SAM_KP 0.01706f      // the synchronous detector's PLL: 30 Hz natural frequency, damping 0.707 ...
#define SAM_KI 1.455e-4f
#define SAM_WMAX 0.1206f     // ... and the carrier at most 300 Hz from the dial
#define HP_POLE 0.995f       // DC blocker of the audio: 12 Hz
#define FM_REF_HZ 2500.0f    // FM: this deviation gives RXD_TARGET
#define NB_THR 20.0f         // the noise blanker: a pulse 13 dB over the band's average power ...
#define NB_PRE 12            // ... blanks the samples from 12 before it ...
#define NB_POST 20           // ... to 20 after it
#define NB_COEF 1.07e-3f     // the average over 10 ms

static inline cpx cmul(cpx a, cpx b) {
    return (cpx){a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re};
}

static cpx phasor(double hz, double fs) {
    double a = 2.0 * PI_D * hz / fs;
    return (cpx){(float)cos(a), (float)sin(a)};
}

static void unit(cpx *p) {
    float m = sqrtf(p->re * p->re + p->im * p->im);
    if (m > 1e-6f) {
        p->re /= m;
        p->im /= m;
    } else {
        p->re = 1.0f;
        p->im = 0.0f;
    }
}

// ---------------------------------------------------------------- filter design
static double bessel_i0(double x) {
    double s = 1.0, t = 1.0, q = x * x / 4.0;
    for (int k = 1; k < 50; k++) {
        t *= q / ((double)k * (double)k);
        s += t;
        if (t < 1e-12 * s)
            break;
    }
    return s;
}

static double kaiser_beta(double a) {
    if (a > 50.0)
        return 0.1102 * (a - 8.7);
    if (a >= 21.0)
        return 0.5842 * pow(a - 21.0, 0.4) + 0.07886 * (a - 21.0);
    return 0.0;
}

double rxd_kaiser_win(double r, double atten_db) {
    if (r <= -1.0 || r >= 1.0)
        return 0.0;
    double beta = kaiser_beta(atten_db);
    return bessel_i0(beta * sqrt(1.0 - r * r)) / bessel_i0(beta);
}

static float bessel_i0_f(float x) {
    static float inv_k2[32];   // 1 / k^2
    if (inv_k2[1] == 0.0f)
        for (int k = 1; k < 32; k++)
            inv_k2[k] = 1.0f / (float)(k * k);
    float s = 1.0f, t = 1.0f, q = 0.25f * x * x;
    for (int k = 1; k < 32; k++) {
        t *= q * inv_k2[k];
        s += t;
        if (t < 1e-8f * s)
            break;
    }
    return s;
}

void rxd_lowpass_f(float *h, int n, double fc_norm, double atten_db) {
    int m = (n - 1) / 2;
    float beta = (float)kaiser_beta(atten_db), i0b = bessel_i0_f(beta), fc = (float)fc_norm, sum = 0.0f;
    const float pi = 3.14159265f;
    for (int k = 0; k <= m; k++) {   // k taps from the middle
        float r = m > 0 ? (float)k / (float)m : 0.0f;
        float ph = fc * (float)k;
        ph -= floorf(ph);   // sin(2 pi fc k) from the fraction of a turn: the argument stays small
        float s = k == 0 ? 2.0f * fc : sinf(2.0f * pi * ph) / (pi * (float)k);
        float v = s * bessel_i0_f(beta * sqrtf(fmaxf(0.0f, 1.0f - r * r))) / i0b;
        h[m + k] = h[m - k] = v;
        sum += k == 0 ? v : 2.0f * v;
    }
    float g = 1.0f / sum;
    for (int i = 0; i < n; i++)   // DC gain 1
        h[i] *= g;
}

int rxd_kaiser_taps(double atten_db, double transition_norm) {
    int n = (int)ceil((atten_db - 7.95) / (14.36 * transition_norm)) + 1;
    return n | 1;
}

void rxd_lowpass(float *h, int n, double fc_norm, double atten_db) {
    double beta = kaiser_beta(atten_db), i0b = bessel_i0(beta), m = (n - 1) / 2.0, sum = 0.0;
    for (int i = 0; i < n; i++) {
        double x = i - m, r = m > 0.0 ? x / m : 0.0;
        double s = x == 0.0 ? 2.0 * fc_norm : sin(2.0 * PI_D * fc_norm * x) / (PI_D * x);
        double v = s * bessel_i0(beta * sqrt(fmax(0.0, 1.0 - r * r))) / i0b;
        h[i] = (float)v;
        sum += v;
    }
    for (int i = 0; i < n; i++)   // DC gain 1
        h[i] = (float)((double)h[i] / sum);
}

void rxd_iq_coeffs(float gain, float phase_deg, float *qa, float *qb) {
    double ph = (double)phase_deg * PI_D / 180.0;
    *qa = (float)((double)gain / cos(ph));
    *qb = (float)-tan(ph);
}

// ---------------------------------------------------------------- the chain
void rxd_init(rxdsp_t *d) {
    memset(d, 0, sizeof *d);
    d->nco = d->nco_rot = d->bfo = d->bfo_rot = (cpx){1.0f, 0.0f};
    d->fm_prev = (cpx){1.0f, 0.0f};
    d->qa = 1.0f;
    d->agc_gain = 1.0f;
    d->nb_avg = 1e-12f;
    d->nb_to = d->nb_from - 1u;   // nothing to blank
    anr_init(&d->anr);
    // decimation by 6: flat to 6.0 kHz, 80 dB from 9.6 kHz, where aliases would fold into +-6 kHz
    rxd_lowpass(d->dec_h, RXD_DEC_TAPS, (RXD_FS / 2.0) / RXD_IN_FS, 80.0);
}

void rxd_set(rxdsp_t *d, const rxd_config *c) {
    bool first = !d->have_cfg;
    bool pass = first || c->lo_hz != d->cfg.lo_hz || c->hi_hz != d->cfg.hi_hz;
    if (first || c->kind != d->cfg.kind || c->sam != d->cfg.sam) {   // the synchronous detector starts afresh
        d->sam_nco = (cpx){1.0f, 0.0f};
        d->sam_w = d->sam_q2 = d->sam_p2 = 0.0f;
    }
    d->cfg = *c;
    d->have_cfg = true;

    rxd_iq_coeffs(c->iq_gain, c->iq_phase_deg, &d->qa, &d->qb);
    bool was = anr_active(&d->anr);
    anr_set(&d->anr, c->nr, c->anf && c->kind != RXD_CW);   // a notch would take CW's own tone
    if (!was && anr_active(&d->anr))
        anr_flush(&d->anr);   // no old audio from the last time it was on

    float centre = 0.5f * (c->lo_hz + c->hi_hz);
    d->nco_rot = phasor(-((double)c->offset_hz + centre), RXD_IN_FS);
    d->bfo_rot = phasor(centre + (c->kind == RXD_CW ? c->pitch_hz : 0.0f), RXD_FS);

    if (pass) {   // the channel filter: a lowpass of half the passband, 70 dB
        double w = fmin(fmax((double)(c->hi_hz - c->lo_hz), 50.0), 13000.0);
        double tw = fmin(fmax(0.12 * w, 100.0), 600.0);
        int n = rxd_kaiser_taps(70.0, tw / RXD_FS);
        n = n > RXD_CH_TAPS_MAX ? RXD_CH_TAPS_MAX : n < 15 ? 15 : n;
        rxd_lowpass_f(d->ch_h, n, 0.5 * w / RXD_FS, 70.0);   // on core 1: quick
        if (n != d->ch_n) {
            memset(d->ch_buf, 0, sizeof d->ch_buf);
            d->ch_pos = 0;
            d->ch_n = n;
        }
    }

    static const float hang_s[4] = {0.0f, 0.1f, 0.3f, 1.0f}, decay_dbs[4] = {0.0f, 60.0f, 25.0f, 10.0f};
    int a = (unsigned)c->agc < 4 ? (int)c->agc : RXD_AGC_MID;
    d->agc_att = 1.0f - expf(-1.0f / (RXD_FS * 0.0005f));   // 0.5 ms: done within the look-ahead
    d->agc_hang_n = (int)(hang_s[a] * RXD_FS);
    d->agc_dec = powf(10.0f, -decay_dbs[a] / 20.0f / RXD_FS);
    d->agc_lowest = RXD_TARGET / powf(10.0f, c->agc_max_db / 20.0f);
    d->man_gain = powf(10.0f, c->gain_db / 20.0f);
}

static inline cpx fir(const float *h, const cpx *x, int n) {
    float re = 0.0f, im = 0.0f;
    for (int k = 0; k < n; k++) {
        re += h[k] * x[k].re;
        im += h[k] * x[k].im;
    }
    return (cpx){re, im};
}

static float agc(rxdsp_t *d, float env) {
    if (d->cfg.agc == RXD_AGC_OFF)
        return d->man_gain;
    if (env > d->agc_peak) {
        d->agc_peak += (env - d->agc_peak) * d->agc_att;
        d->agc_hang = d->agc_hang_n;
    } else if (d->agc_hang > 0) {
        d->agc_hang--;
    } else {
        d->agc_peak *= d->agc_dec;
    }
    return RXD_TARGET / (d->agc_peak > d->agc_lowest ? d->agc_peak : d->agc_lowest);
}

static float demod(rxdsp_t *d, cpx z) {
    float env = sqrtf(z.re * z.re + z.im * z.im);
    cpx zd = d->agc_dl[d->agc_pos];   // the sample of 4 ms ago gets the gain of now: no clicks on a rise
    d->agc_dl[d->agc_pos] = z;
    if (++d->agc_pos >= RXD_AGC_DELAY)
        d->agc_pos = 0;
    float y;
    if (d->cfg.kind == RXD_FM) {   // the change of phase; no AGC needed
        cpx p = d->fm_prev;
        d->fm_prev = zd;
        float re = zd.re * p.re + zd.im * p.im, im = zd.im * p.re - zd.re * p.im;
        y = atan2f(im, re) * (RXD_FS / (2.0f * (float)PI_D * FM_REF_HZ)) * RXD_TARGET;
        d->agc_gain = 1.0f;
    } else {
        float g = agc(d, env);
        d->agc_gain = g;
        cpx a = {zd.re * g, zd.im * g};
        if (d->cfg.kind == RXD_AM && d->cfg.sam) {   // the part in phase with the carrier, without the carrier
            float c = d->sam_nco.re, s = d->sam_nco.im;
            float bi = a.re * c + a.im * s, bq = a.im * c - a.re * s;   // turned back by the PLL's phase
            // the error: the quadrature part over the carrier (not over the envelope, which the sidebands may take
            // through zero), about the phase error in radians while locked
            float car = d->am_dc > 1e-6f ? d->am_dc : 1e-6f, err = bq / car;
            err = err > 1.0f ? 1.0f : err < -1.0f ? -1.0f : err;
            d->sam_w += SAM_KI * err;
            d->sam_w = d->sam_w > SAM_WMAX ? SAM_WMAX : d->sam_w < -SAM_WMAX ? -SAM_WMAX : d->sam_w;
            // the oscillator turned by its step (at most 0.14 rad: cos and sin to the third order, the rest left to the
            // loop) and kept on the unit circle; no sinf and cosf on core 1
            float dp = d->sam_w + SAM_KP * err, cr = 1.0f - 0.5f * dp * dp, ci = dp * (1.0f - dp * dp / 6.0f);
            float nr = c * cr - s * ci, ni = c * ci + s * cr, u = 1.5f - 0.5f * (nr * nr + ni * ni);
            d->sam_nco = (cpx){nr * u, ni * u};
            d->sam_q2 += (bq * bq - d->sam_q2) * AM_COEF;   // locked, nothing is left in quadrature
            d->sam_p2 += (bi * bi + bq * bq - d->sam_p2) * AM_COEF;
            d->am_dc += (bi - d->am_dc) * AM_COEF;
            y = bi - d->am_dc;
        } else if (d->cfg.kind == RXD_AM) {   // the envelope without its carrier
            float e = sqrtf(a.re * a.re + a.im * a.im);
            d->am_dc += (e - d->am_dc) * AM_COEF;
            y = e - d->am_dc;
        } else {   // SSB and CW: back to the passband, or to the tone, and the real part
            y = a.re * d->bfo.re - a.im * d->bfo.im;
        }
    }
    d->bfo = cmul(d->bfo, d->bfo_rot);
    if (++d->bfo_n >= 1024) {
        d->bfo_n = 0;
        unit(&d->bfo);
    }
    float hp = y - d->hp_x + HP_POLE * d->hp_y;
    d->hp_x = y;
    d->hp_y = hp;
    return hp;
}

// The noise blanker: the sample RXD_NB_D before (x, q), or nothing if it lies in a pulse's window.
static inline void blank(rxdsp_t *d, float *x, float *q) {
    float m = *x * *x + *q * *q, lim = NB_THR * d->nb_avg;
    uint32_t n = d->nb_n++;
    if (m > lim) {   // a pulse: blank from NB_PRE before it to NB_POST after, or longer the window still open
        if ((int32_t)(n - RXD_NB_D - d->nb_to) > 0) {   // the last window has gone out: a new one
            d->nb_from = n - NB_PRE;
            d->nb_pulses++;
        }
        d->nb_to = n + NB_POST;
        m = lim;   // the average without the pulse, but free to follow a stronger band
    }
    d->nb_avg += (m - d->nb_avg) * NB_COEF;
    if (d->nb_avg < 1e-12f)
        d->nb_avg = 1e-12f;
    cpx old = d->nb_dl[d->nb_pos];
    d->nb_dl[d->nb_pos] = (cpx){*x, *q};
    d->nb_pos = d->nb_pos + 1 == RXD_NB_D ? 0 : d->nb_pos + 1;
    uint32_t o = n - RXD_NB_D;   // the sample going out now
    bool b = (int32_t)(o - d->nb_from) >= 0 && (int32_t)(d->nb_to - o) >= 0;
    *x = b ? 0.0f : old.re;
    *q = b ? 0.0f : old.im;
}

int rxd_process(rxdsp_t *d, const cpx *in, int n, float *audio) {
    if (!d->have_cfg)
        return 0;
    int na = 0;
    bool nb = d->cfg.nb, nr = anr_active(&d->anr);
    for (int i = 0; i < n; i++) {
        float x = in[i].re, y = in[i].im;
        d->dc_i += (x - d->dc_i) * DC_COEF;
        d->dc_q += (y - d->dc_q) * DC_COEF;
        x -= d->dc_i;
        y -= d->dc_q;
        float q = d->qa * y + d->qb * x;
        if (nb)
            blank(d, &x, &q);
        cpx s = {x * d->nco.re - q * d->nco.im, x * d->nco.im + q * d->nco.re};
        d->nco = cmul(d->nco, d->nco_rot);
        if (++d->nco_n >= 1024) {
            d->nco_n = 0;
            unit(&d->nco);
        }
        d->dec_pos = d->dec_pos ? d->dec_pos - 1 : RXD_DEC_TAPS - 1;
        d->dec_buf[d->dec_pos] = d->dec_buf[d->dec_pos + RXD_DEC_TAPS] = s;
        if (++d->dec_ph < RXD_DEC)
            continue;
        d->dec_ph = 0;
        cpx z = fir(d->dec_h, &d->dec_buf[d->dec_pos], RXD_DEC_TAPS);
        if (d->tap)
            d->tap[(*d->tap_w)++ & d->tap_mask] = z;
        int nc = d->ch_n;
        d->ch_pos = d->ch_pos ? d->ch_pos - 1 : nc - 1;
        d->ch_buf[d->ch_pos] = d->ch_buf[d->ch_pos + nc] = z;
        z = fir(d->ch_h, &d->ch_buf[d->ch_pos], nc);
        float a = demod(d, z);
        audio[na++] = nr ? anr_push(&d->anr, a) : a;
    }
    return na;
}

void rxd_set_tap(rxdsp_t *d, cpx *ring, int n, uint32_t *w) {
    d->tap = ring;
    d->tap_w = w;
    d->tap_mask = (uint32_t)n - 1u;
}

// 1 - 2 q2 / p2: 1 with nothing in quadrature (locked, whatever the sidebands do to the envelope), 0 for a phase at
// random, where half the power is in quadrature.
float rxd_sam_lock(const rxdsp_t *d) {
    if (d->cfg.kind != RXD_AM || !d->cfg.sam || d->sam_p2 <= 0.0f)
        return 0.0f;
    float l = 1.0f - 2.0f * d->sam_q2 / d->sam_p2;
    return l < 0.0f ? 0.0f : l > 1.0f ? 1.0f : l;
}

float rxd_sam_hz(const rxdsp_t *d) {
    return d->sam_w * RXD_FS / (2.0f * (float)PI_D);
}

float rxd_gain_db(const rxdsp_t *d) {
    return 20.0f * log10f(d->agc_gain > 1e-9f ? d->agc_gain : 1e-9f);
}
