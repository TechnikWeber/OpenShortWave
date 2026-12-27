// The transmit chain, see txdsp.h.
// SPDX-License-Identifier: MIT
#include "txdsp.h"

#include <math.h>
#include <string.h>

#include "rxdsp.h"
#include "si5351.h"

#define PI_F 3.14159265f
#define TWO_PI_F 6.28318531f
#define T_PWM (1.0f / TXD_PWM_FS)
#define SB_TW_HZ 300.0f       // transition of the sideband filter: USB 300 Hz passes, 0 Hz is 60 dB down
#define SB_ATT_DB 60.0
#define IP_TAPS (TXD_L1 * TXD_IP)
#define ALC_ATT 0.15f         // the limiter's attack: 0.4 ms, done within its look-ahead
#define ALC_REL 2.1e-4f       // and release: 0.3 s

// ---------------------------------------------------------------- small helpers
static inline float wrapf(float x) {   // to -pi..pi
    return x - TWO_PI_F * floorf(x * (1.0f / TWO_PI_F) + 0.5f);
}

// sin and cos within 3e-7, a fraction of newlib's time
static void fsincos(float x, float *s, float *c) {
    float qf = floorf(x * 0.63661977f + 0.5f);   // quadrant: x / (pi / 2), rounded
    float r = x - qf * 1.57079633f, r2 = r * r;
    float sr = r * (1.0f + r2 * (-1.6666667e-1f + r2 * (8.3333333e-3f + r2 * -1.9841270e-4f)));
    float cr = 1.0f + r2 * (-0.5f + r2 * (4.1666667e-2f + r2 * (-1.3888889e-3f + r2 * 2.4801587e-5f)));
    switch ((int)qf & 3) {
    case 0:
        *s = sr;
        *c = cr;
        break;
    case 1:
        *s = cr;
        *c = -sr;
        break;
    case 2:
        *s = -sr;
        *c = -cr;
        break;
    default:
        *s = -cr;
        *c = sr;
        break;
    }
}

// atan2 within 1e-5 rad
static float fatan2(float y, float x) {
    float ax = fabsf(x), ay = fabsf(y), mx = ax > ay ? ax : ay;
    if (mx < 1e-30f)
        return 0.0f;
    float a = (ax < ay ? ax : ay) / mx, s = a * a;
    float r = a * (0.9998660f + s * (-0.3302995f + s * (0.1801410f + s * (-0.0851330f + s * 0.0208351f))));
    if (ay > ax)
        r = 1.57079633f - r;
    if (x < 0.0f)
        r = PI_F - r;
    return y < 0.0f ? -r : r;
}

static int lag(const txd_t *t);

// ---------------------------------------------------------------- set-up
void txd_default_config(txd_config *c) {
    memset(c, 0, sizeof *c);
    c->kind = TXD_SSB;
    c->lo_hz = 300.0f;
    c->hi_hz = 2700.0f;
    c->am_depth = 0.9f;
    c->fm_dev_hz = 2500.0f;
    c->edge_ms = 5.0f;
    c->alc = true;
    c->project = true;
    c->nullsync = true;
    c->null_thr = 0.3f;
    c->interval = TXD_MIN_INTERVAL;
    c->env_lead = 4;
    c->si_lat = SIPIO_STOP;
}

void txd_si_from_plan(txd_si *s, uint32_t ms, uint32_t a, uint32_t b, uint32_t c, double xtal_hz) {
    si_ms p = si_encode(a, b, c);
    s->p1 = p.p1;
    s->p2 = p.p2;
    s->p3 = p.p3;
    s->k_hz = (float)((double)ms * 128.0 * (double)c / xtal_hz);
}

void txd_si_regs(const txd_si *s, int32_t df, uint8_t r[4]) {
    int32_t c = (int32_t)s->p3, q = (int32_t)s->p2 + df;
    int32_t carry = q >= 0 ? q / c : -((-q + c - 1) / c);   // floor
    uint32_t p1 = s->p1 + (uint32_t)carry, p2 = (uint32_t)(q - carry * c);
    r[0] = (uint8_t)p1;
    r[1] = (uint8_t)(((s->p3 >> 12) & 0xF0u) | ((p2 >> 16) & 0x0Fu));
    r[2] = (uint8_t)(p2 >> 8);
    r[3] = (uint8_t)p2;
}

static void design(txd_t *t) {
    const txd_config *c = &t->cfg;
    float h[TXD_SSB_MAX];
    if (c->kind == TXD_CARRIER) {
        t->sb_n = 0;
    } else {
        float tw = c->kind == TXD_SSB ? SB_TW_HZ : 500.0f;
        int n = rxd_kaiser_taps(SB_ATT_DB, tw / TXD_FS);
        n = n > TXD_SSB_MAX ? TXD_SSB_MAX : n;
        float half = c->kind == TXD_SSB ? 0.5f * (c->hi_hz - c->lo_hz) : c->hi_hz;
        float centre = c->kind == TXD_SSB ? 0.5f * (c->lo_hz + c->hi_hz) : 0.0f;
        rxd_lowpass_f(h, n, (half + 0.5f * tw) / TXD_FS, SB_ATT_DB);
        // the bandpass passes one side of a real tone: twice the taps give it the tone's amplitude. The real part of
        // the taps is symmetric about the middle, the imaginary part antisymmetric: the first half is enough.
        float g = c->kind == TXD_SSB ? 2.0f : 1.0f, w = TWO_PI_F * centre / TXD_FS;
        int m = (n - 1) / 2;
        for (int k = 0; k <= m; k++) {
            float s, co;
            fsincos(w * (float)(k - m), &s, &co);
            t->sb_re[k] = g * h[k] * co;
            t->sb_im[k] = k < m ? g * h[k] * s : 0.0f;
        }
        t->sb_n = n;
    }
    float hp[IP_TAPS];   // x5: a lowpass at half the audio rate, 70 dB, times 5
    rxd_lowpass_f(hp, IP_TAPS, 0.5 / TXD_L1, 70.0);
    for (int i = 0; i < IP_TAPS; i++)
        t->ip_h[i] = (float)TXD_L1 * hp[i];
}

void txd_start(txd_t *t, const txd_config *c, const txd_si *si, const txd_rings *r) {
    float d_peak = t->d_peak, d_rated = t->d_rated;
    memset(t, 0, sizeof *t);
    t->d_peak = d_peak;
    t->d_rated = d_rated;
    t->lvl = 1.0f;
    t->cfg = *c;
    if (t->cfg.interval < TXD_MIN_INTERVAL)
        t->cfg.interval = TXD_MIN_INTERVAL;
    t->si = *si;
    t->ring = *r;
    design(t);
    t->alc_g = 1.0f;
    t->alc_gmin = 1.0f;
    // the window of the numerator in which only registers 38..41 change (P1 keeps its bits above 8)
    int64_t cc = si->p3, lo = (int64_t)(si->p1 & 0xFFu), p2 = si->p2;
    int64_t dmin = -lo * cc - p2, dmax = (255 - lo) * cc + (cc - 1 - p2);
    t->df_min = dmin < INT32_MIN ? INT32_MIN : (int32_t)dmin;
    t->df_max = dmax > INT32_MAX ? INT32_MAX : (int32_t)dmax;
    t->q[0] = (txd_upd){0, 0.0f, 0.0f, 0};
    t->qn = 1;
    t->p_neg = t->cfg.env_lead - lag(t);
}

// ---------------------------------------------------------------- the modulator, 15.625 kHz
static cpx modulate(txd_t *t, float u) {
    const txd_config *c = &t->cfg;
    if (c->kind == TXD_CARRIER) {
        float step = 1.0f / (c->edge_ms * 1e-3f * TXD_FS + 1.0f);
        t->key_s += t->key ? step : -step;
        t->key_s = t->key_s < 0.0f ? 0.0f : t->key_s > 1.0f ? 1.0f : t->key_s;
        float s, co;
        fsincos(PI_F * t->key_s, &s, &co);
        return (cpx){(0.5f - 0.5f * co) * t->lvl, 0.0f};
    }
    int n = t->sb_n, m = (n - 1) / 2;
    t->u_buf[t->u_pos] = t->u_buf[t->u_pos + n] = u;
    const float *x = &t->u_buf[t->u_pos + n];   // x[-k]: the sample k ago; x[-(n - 1 - k)] meets the same tap
    float re = t->sb_re[m] * x[-m], im = 0.0f;
    if (c->kind == TXD_SSB) {
        for (int k = 0; k < m; k++) {
            float a = x[-k], b = x[k + 1 - n];
            re += t->sb_re[k] * (a + b);
            im += t->sb_im[k] * (a - b);
        }
    } else {
        for (int k = 0; k < m; k++)
            re += t->sb_re[k] * (x[-k] + x[k + 1 - n]);
    }
    t->u_pos = t->u_pos + 1 == n ? 0 : t->u_pos + 1;
    if (c->kind == TXD_AM) {
        float a = 0.5f * (1.0f + c->am_depth * re);
        return (cpx){a < 0.0f ? 0.0f : a, 0.0f};
    }
    if (c->kind == TXD_FM) {
        t->fm_ph = wrapf(t->fm_ph + TWO_PI_F * c->fm_dev_hz * re / TXD_FS);
        float s, co;
        fsincos(t->fm_ph, &s, &co);
        return (cpx){0.999f * co, 0.999f * s};
    }
    return (cpx){re, im};
}

// The limiter: the largest |z| of the next 2 ms sets the gain; never above 1.
static cpx limit(txd_t *t, cpx z) {
    float m = sqrtf(z.re * z.re + z.im * z.im);
    t->pk_in = m > t->pk_in ? m : t->pk_in;
    cpx out = t->alc_dl[t->alc_pos];
    t->alc_dl[t->alc_pos] = z;
    t->alc_mag[t->alc_pos] = m;
    t->alc_pos = t->alc_pos + 1 == TXD_ALC_LA ? 0 : t->alc_pos + 1;
    if (t->cfg.alc) {
        float mx = 0.0f;
        for (int i = 0; i < TXD_ALC_LA; i++)
            mx = t->alc_mag[i] > mx ? t->alc_mag[i] : mx;
        float want = mx > 1.0f ? 1.0f / mx : 1.0f;
        t->alc_g += (want - t->alc_g) * (want < t->alc_g ? ALC_ATT : ALC_REL);
        t->alc_gmin = t->alc_g < t->alc_gmin ? t->alc_g : t->alc_gmin;
        out.re *= t->alc_g;
        out.im *= t->alc_g;
    }
    float mo = out.re * out.re + out.im * out.im;
    if (mo > 1.0f) {   // what is left above full scale: clipped
        float g = 1.0f / sqrtf(mo);
        out.re *= g;
        out.im *= g;
    }
    return out;
}

// x5 into the ring of z
static void interpolate(txd_t *t, cpx z) {
    t->ip_buf[t->ip_pos] = t->ip_buf[t->ip_pos + TXD_IP] = z;
    const cpx *x = &t->ip_buf[t->ip_pos + TXD_IP];
    for (int p = 0; p < TXD_L1; p++) {
        float re = 0.0f, im = 0.0f;
        for (int k = 0; k < TXD_IP; k++) {
            float h = t->ip_h[TXD_L1 * k + p];
            re += h * x[-k].re;
            im += h * x[-k].im;
        }
        t->z[t->zj & (TXD_ZN - 1)] = (cpx){re, im};
        t->zj++;
    }
    t->ip_pos = t->ip_pos + 1 == TXD_IP ? 0 : t->ip_pos + 1;
}

static inline cpx zat(const txd_t *t, uint32_t j) {
    return t->z[j & (TXD_ZN - 1)];
}

// z at air time a [PWM periods], linear between its samples
static cpx zat_pwm(const txd_t *t, uint32_t a) {
    uint32_t p = a * TXD_TK_PWM, j = p / TXD_TK_Z;
    float fr = (float)(p % TXD_TK_Z) * (1.0f / TXD_TK_Z);
    cpx za = zat(t, j), zb = zat(t, j + 1);
    return (cpx){za.re + fr * (zb.re - za.re), za.im + fr * (zb.im - za.im)};
}

static inline float zmag2(const txd_t *t, uint32_t j) {
    cpx z = zat(t, j);
    return z.re * z.re + z.im * z.im;
}

// ---------------------------------------------------------------- the predistortion
static float tab(const float *y, float x) {   // y over 0..1 in TXD_PD_N points, linear between them
    float p = x * (float)(TXD_PD_N - 1);
    if (p <= 0.0f)
        return y[0];
    if (p >= (float)(TXD_PD_N - 1))
        return y[TXD_PD_N - 1];
    int i = (int)p;
    return y[i] + (p - (float)i) * (y[i + 1] - y[i]);
}

float txd_pd_v(const txd_pd *pd, float a) {
    if (a >= pd->a_max)   // beyond the table: as ideal as its top
        return pd->v_of_a[TXD_PD_N - 1] + (a - pd->a_max);
    return tab(pd->v_of_a, a / pd->a_max);
}

float txd_pd_th(const txd_pd *pd, float v) {
    return tab(pd->th_of_v, v / pd->v_max);
}

bool txd_pd_build(txd_pd *pd, const float *mag, const float *ph, int n, float vtop) {
    memset(pd, 0, sizeof *pd);
    if (n < 4 || n > 64 || !(vtop > 0.05f && vtop <= 1.5f))
        return false;
    // the measured points and above them the ideal stage, as far as 1.3 of V_ENV for the rated power
    enum { M = 72 };
    float vm[M], am[M], pm[M];
    int m = 0;
    for (int k = 0; k < n; k++, m++) {
        vm[m] = vtop * (float)k / (float)(n - 1);
        am[m] = mag[k];
        pm[m] = ph[k];
        if (!(am[m] >= 0.0f && am[m] < 3.0f && fabsf(pm[m]) < 3.2f))
            return false;
    }
    float step = vtop / (float)(n - 1);
    while (vm[m - 1] < 1.3f && m < M) {
        vm[m] = vm[m - 1] + step;
        am[m] = am[m - 1] + step * (am[n - 1] / vtop);   // the top's gain
        pm[m] = pm[n - 1];
        m++;
    }
    // AM-AM: rising from its least value on (polarsim.Predistorter), then inverted
    int i0 = 0;
    for (int k = 1; k < m; k++)
        if (am[k] < am[i0])
            i0 = k;
    for (int k = i0 + 1; k < m; k++)
        if (am[k] <= am[k - 1])
            am[k] = am[k - 1] + 1e-6f;
    pd->a_max = am[m - 1];
    pd->v_max = vm[m - 1];
    if (!(pd->a_max > 0.1f))
        return false;
    int k = i0;
    for (int i = 0; i < TXD_PD_N; i++) {
        float a = pd->a_max * (float)i / (float)(TXD_PD_N - 1);
        if (a <= am[i0]) {
            pd->v_of_a[i] = vm[i0];
            continue;
        }
        while (k + 1 < m - 1 && am[k + 1] < a)
            k++;
        float f = (a - am[k]) / (am[k + 1] - am[k]);
        f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
        pd->v_of_a[i] = vm[k] + f * (vm[k + 1] - vm[k]);
    }
    k = 0;
    for (int i = 0; i < TXD_PD_N; i++) {   // AM-PM over the supply
        float v = pd->v_max * (float)i / (float)(TXD_PD_N - 1);
        while (k + 1 < m - 1 && vm[k + 1] < v)
            k++;
        float f = (v - vm[k]) / (vm[k + 1] - vm[k]);
        f = f < 0.0f ? 0.0f : f > 1.0f ? 1.0f : f;
        pd->th_of_v[i] = pm[k] + f * (pm[k + 1] - pm[k]);
    }
    pd->on = true;
    return true;
}

void txd_set_pd(txd_t *t, const txd_pd *pd) {
    if (pd && pd->on)
        t->pd = *pd;
    else
        t->pd.on = false;
}

// The stage's phase for an envelope of magnitude m (of full scale) now, and with it the supply's scale.
static float pd_phase(const txd_t *t, float m) {
    float d_rated = t->d_rated;
    if (!t->pd.on || d_rated < 1e-4f)
        return 0.0f;
    float apk = t->d_peak / d_rated;
    return txd_pd_th(&t->pd, txd_pd_v(&t->pd, m * apk));
}

// ---------------------------------------------------------------- the phase
static int look(const txd_t *t) {
    return (5 * t->cfg.interval) / 2 + 10;
}

static int lag(const txd_t *t) {
    return look(t) + t->cfg.env_lead + 20;
}

static bool has_phase(const txd_t *t) {
    return t->cfg.kind == TXD_SSB || t->cfg.kind == TXD_FM;
}

// The first null of the envelope in air time (a, b] [PWM periods], refined to a PWM period; 0 if none.
static uint32_t find_null(const txd_t *t, uint32_t a, uint32_t b) {
    float thr2 = t->cfg.null_thr * t->cfg.null_thr;
    uint32_t j1 = b * TXD_TK_PWM / TXD_TK_Z;   // the last sample of z at or before b
    for (uint32_t j = a * TXD_TK_PWM / TXD_TK_Z + 1; j <= j1; j++) {
        float p0 = zmag2(t, j - 1), p1 = zmag2(t, j), p2 = zmag2(t, j + 1);
        if (p1 < thr2 && p1 < p0 && p1 <= p2) {
            float den = p0 - 2.0f * p1 + p2, d = den > 0.0f ? 0.5f * (p0 - p2) / den : 0.0f;
            d = d < -0.5f ? -0.5f : d > 0.5f ? 0.5f : d;
            uint32_t n0 = (uint32_t)lroundf(((float)j + d) * ((float)TXD_TK_Z / TXD_TK_PWM));
            if (n0 > a)
                return n0;
        }
    }
    return 0;
}

static void emit_frame(txd_t *t, uint32_t t_air, int32_t df) {
    uint32_t start = (t_air + (uint32_t)lag(t)) * SIPIO_PER_PWM - (uint32_t)t->cfg.si_lat;
    int32_t delay = t->framed ? (int32_t)(start - t->start_last) - SIPIO_FRAME : (int32_t)start - SIPIO_START;
    if (delay < 0) {   // too close to the last one: it goes out late
        t->late++;
        delay = 0;
        start = t->framed ? t->start_last + SIPIO_FRAME : SIPIO_START;
    }
    uint8_t b[SIPIO_BYTES] = {SI5351_ADDR << 1, SI_REG_PLLB + 4};
    txd_si_regs(&t->si, df, &b[2]);
    uint32_t w[SIPIO_WORDS];
    sipio_frame(w, (uint32_t)delay, b);
    for (int i = 0; i < SIPIO_WORDS; i++)
        t->ring.pio[(t->pio_w + (uint32_t)i) & t->ring.pio_mask] = w[i];
    t->pio_w += SIPIO_WORDS;
    t->start_last = start;
    t->framed = true;
    t->df_sent = df;
    t->frames++;
}

// Plan the updates as far as z reaches; the frame of an update goes out once its frequency is known.
static void schedule(txd_t *t) {
    if (!has_phase(t))
        return;
    uint32_t a_z = (t->zj - 1) * TXD_TK_Z / TXD_TK_PWM;   // air time of the newest z [PWM periods]
    int ts = t->cfg.interval, lk = look(t);
    for (;;) {
        txd_upd *u = &t->q[(t->qn - 1) & (TXD_QN - 1)];
        if ((int32_t)(a_z - u->t) < lk || t->qn - t->qe >= TXD_QN - 1)
            return;
        uint32_t tk = u->t, tn = tk + (uint32_t)ts;
        if (t->cfg.nullsync && t->cfg.kind == TXD_SSB) {   // centre an update interval on the next null
            uint32_t n0 = find_null(t, tk + (uint32_t)ts / 2, tk + (uint32_t)(5 * ts) / 2);
            if (n0) {
                int32_t gap = (int32_t)(n0 - (uint32_t)ts / 2 - tk);
                if (gap >= ts) {
                    int32_t m = gap / ts;
                    tn = tk + (uint32_t)((gap + m / 2) / m);
                }
            }
        }
        cpx zn = zat_pwm(t, tn);
        float dt = (float)(tn - tk) * T_PWM;
        float th = pd_phase(t, sqrtf(zn.re * zn.re + zn.im * zn.im));   // the stage adds it: the Si5351 leaves it out
        float step = wrapf(fatan2(zn.im, zn.re) - th - u->ph);
        int32_t df = (int32_t)lroundf(step / (TWO_PI_F * dt) * t->si.k_hz);
        if (df < t->df_min || df > t->df_max) {
            df = df < t->df_min ? t->df_min : t->df_max;
            t->clamps++;
        }
        u->df = df;
        u->f_hz = (float)df / t->si.k_hz;
        emit_frame(t, tk, df);
        t->q[t->qn & (TXD_QN - 1)] = (txd_upd){tn, wrapf(u->ph + TWO_PI_F * u->f_hz * dt), 0.0f, 0};
        t->qn++;
    }
}

// ---------------------------------------------------------------- the envelope
// The envelope at z's samples as far as the updates reach (the projection needs the frequency of each interval).
static void envelope(txd_t *t) {
    for (;;) {
        uint32_t a = t->ej * TXD_TK_Z;   // air time of the sample [ticks]
        if (t->ej + 1 >= t->zj)
            return;
        cpx z = zat(t, t->ej);
        float e;
        if (!has_phase(t)) {
            e = z.re > 0.0f ? z.re : 0.0f;
        } else {
            const txd_upd *nw = &t->q[(t->qn - 1) & (TXD_QN - 1)];
            if ((int32_t)(nw->t * TXD_TK_PWM - a) <= 0)
                return;   // the interval around a is not planned yet
            while (t->qe + 1 < t->qn && (int32_t)(t->q[(t->qe + 1) & (TXD_QN - 1)].t * TXD_TK_PWM - a) <= 0)
                t->qe++;
            if (t->cfg.project) {
                const txd_upd *u = &t->q[t->qe & (TXD_QN - 1)];
                float da = (float)(int32_t)(a - u->t * TXD_TK_PWM) * (1.0f / TXD_TK_PWM);   // PWM periods since u
                float th = pd_phase(t, sqrtf(z.re * z.re + z.im * z.im));
                float s, c;
                fsincos(u->ph + TWO_PI_F * u->f_hz * da * T_PWM + th, &s, &c);
                e = z.re * c + z.im * s;   // the part of z along the phase the stage puts out
                e = e > 0.0f ? e : 0.0f;
            } else {
                e = sqrtf(z.re * z.re + z.im * z.im);
            }
        }
        e = e > 1.0f ? 1.0f : e;
        float d_rated = t->d_rated, dp = t->d_peak;
        if (t->pd.on && d_rated > 1e-4f && dp > 0.02f * d_rated) {   // AM-AM: the supply for e, not in the fades
            float apk = dp / d_rated;
            float v = txd_pd_v(&t->pd, e * apk) / apk;
            e = v < 1.0f ? v : 1.0f;   // never above d_peak: the protection's limit of V_ENV
        }
        t->pk_e = e > t->pk_e ? e : t->pk_e;
        t->e_last = e;
        t->e_hist[t->ej & (TXD_EN - 1)] = e;
        t->ej++;
    }
}

uint32_t txd_pwm_word(float d, float *err) {
    float x = d * (float)TXD_STEPS + *err;
    int q = x > 0.0f ? (int)(x + 0.5f) : 0;
    q = q > TXD_Q_MAX ? TXD_Q_MAX : q;
    float e = x - (float)q;
    *err = e > 1.0f ? 1.0f : e < -1.0f ? -1.0f : e;
    return q == 0 ? TXD_PWM_ZERO : ((uint32_t)(q + TXD_DEAD) << 16) | (uint32_t)q;
}

// The envelope at the next PWM word's air time, between z's samples.
static float env_next(txd_t *t) {
    if (t->p_neg < 0) {   // before the start
        t->p_neg++;
        return 0.0f;
    }
    uint32_t j = t->p_j;
    int f = t->p_f;
    t->p_f += TXD_TK_PWM;
    if (t->p_f >= TXD_TK_Z) {
        t->p_f -= TXD_TK_Z;
        t->p_j++;
    }
    if (j + 1 >= t->ej || t->ej - j > TXD_EN) {   // not there (never once running): hold
        t->late++;
        return t->e_last;
    }
    float e0 = t->e_hist[j & (TXD_EN - 1)], e1 = t->e_hist[(j + 1) & (TXD_EN - 1)];
    return e0 + (float)f * (1.0f / TXD_TK_Z) * (e1 - e0);
}

// The PWM words of a sample of audio (24 or 25), times d_peak.
static void pwm_out(txd_t *t) {
    float dp = t->d_peak;
    for (t->acc += TXD_TK_BB; t->acc >= TXD_TK_PWM; t->acc -= TXD_TK_PWM, t->n_out++)
        t->ring.pwm[t->n_out & t->ring.pwm_mask] = txd_pwm_word(env_next(t) * dp, &t->ns_err);
}

int txd_push(txd_t *t, float u) {
    uint32_t w0 = t->pio_w;
    cpx z = limit(t, modulate(t, u));
    interpolate(t, z);
    schedule(t);
    envelope(t);
    pwm_out(t);
    return (int)(t->pio_w - w0);
}

int txd_finish(txd_t *t) {
    uint32_t w0 = t->pio_w;
    if (has_phase(t) && t->framed && t->df_sent != 0)
        emit_frame(t, t->q[(t->qn - 1) & (TXD_QN - 1)].t, 0);
    return (int)(t->pio_w - w0);
}

uint32_t txd_lag(const txd_t *t) {
    return (uint32_t)lag(t);
}
