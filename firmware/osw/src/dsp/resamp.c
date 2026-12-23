// SPDX-License-Identifier: MIT
#include "resamp.h"

#include <math.h>
#include <string.h>

#include "rxdsp.h"

#define PI_D 3.14159265358979323846
#define ONE ((int64_t)1 << 32)
#define P_BITS 5   // RS_P = 2^P_BITS
#define LK (RS_L * RS_LK)

_Static_assert(RS_P == 1 << P_BITS, "RS_P is a power of two");

static float g_up[RS_L][RS_LK];         // by 3 up: phase p, tap k = the prototype's tap k L + p, times L
static float g_dn[LK];                  // by 3 down
static float g_frac[RS_P + 1][RS_K];    // phase p, the input k samples before the newest: h(k - K/2 + p/P)
static int g_ready;

void rs_init(void) {
    if (g_ready)
        return;
    float proto[LK];
    // 23 taps, odd and symmetric, the 24th zero; cut off at the low rate's Nyquist (-6 dB), as interp.c
    proto[LK - 1] = 0.0f;
    rxd_lowpass(proto, LK - 1, (RS_FS_LOW / 2.0) / (RS_L * RS_FS_LOW), 60.0);
    for (int p = 0; p < RS_L; p++)
        for (int k = 0; k < RS_LK; k++)
            g_up[p][k] = proto[k * RS_L + p] * (float)RS_L;   // zero stuffing keeps 1 sample in L
    g_dn[LK - 1] = 0.0f;
    rxd_lowpass(g_dn, LK - 1, 0.95 * (RS_FS_LOW / 2.0) / (RS_L * RS_FS_LOW), 60.0);
    // the fractional stage: a sinc cut off a little below the Nyquist of 46.875 kHz, each phase with DC gain 1
    double fc = 0.98 * 0.5 * (RS_L * RS_FS_LOW) / RS_FS_USB;
    for (int p = 0; p <= RS_P; p++) {
        double sum = 0.0, h[RS_K];
        for (int k = 0; k < RS_K; k++) {
            double d = k - RS_K / 2 + (double)p / RS_P;   // from the input to the output [samples]
            double s = fabs(d) < 1e-12 ? 2.0 * fc : sin(2.0 * PI_D * fc * d) / (PI_D * d);
            h[k] = s * rxd_kaiser_win(d / (RS_K / 2.0), 70.0);
            sum += h[k];
        }
        for (int k = 0; k < RS_K; k++)
            g_frac[p][k] = (float)(h[k] / sum);
    }
    g_ready = 1;
}

// ---------------------------------------------------------------- 46.875 kHz <-> 48 kHz
static void frac_init(rs_frac_t *f, int64_t step) {
    memset(f, 0, sizeof *f);
    f->step = step;
    f->t = (int64_t)(1 - RS_K / 2) * ONE;
}

// One input; the outputs whose taps it completes (none to two). Each output lies between the inputs K/2 and K/2 - 1
// before the newest: t from -K/2 up to 1 - K/2.
static int frac_push(rs_frac_t *f, float in, float *out) {
    f->pos = f->pos ? f->pos - 1 : RS_K - 1;
    f->x[f->pos] = f->x[f->pos + RS_K] = in;
    f->t -= ONE;
    const int64_t lim = (int64_t)(1 - RS_K / 2) * ONE;
    const float *x = &f->x[f->pos];
    int n = 0;
    while (f->t < lim) {
        uint32_t mu = (uint32_t)(uint64_t)f->t;   // the fraction: t's integer part is -K/2 here
        int p = (int)(mu >> (32 - P_BITS));
        float fr = (float)(mu & ((1u << (32 - P_BITS)) - 1u)) * (1.0f / (float)(1u << (32 - P_BITS)));
        const float *a = g_frac[p], *b = g_frac[p + 1];
        float acc = 0.0f;
        for (int k = 0; k < RS_K; k++)
            acc += (a[k] + fr * (b[k] - a[k])) * x[k];
        out[n++] = acc;
        f->t += f->step;
    }
    return n;
}

// ---------------------------------------------------------------- 15.625 kHz -> 48 kHz
void rs_up_init(rs_up_t *s) {
    rs_init();
    memset(s, 0, sizeof *s);
    frac_init(&s->f, (ONE * 125) / 128);   // exactly 0xFA000000
}

int rs_up_push(rs_up_t *s, float in, float out[RS_UP_MAX]) {
    s->pos = s->pos ? s->pos - 1 : RS_LK - 1;
    s->x[s->pos] = s->x[s->pos + RS_LK] = in;
    const float *x = &s->x[s->pos];
    int n = 0;
    for (int p = 0; p < RS_L; p++) {   // three inputs of the fractional stage take at most four outputs
        float acc = 0.0f;
        for (int k = 0; k < RS_LK; k++)
            acc += g_up[p][k] * x[k];
        n += frac_push(&s->f, acc, out + n);
    }
    return n;
}

// ---------------------------------------------------------------- 48 kHz -> 15.625 kHz
void rs_down_init(rs_down_t *s) {
    rs_init();
    memset(s, 0, sizeof *s);
    frac_init(&s->f, (ONE * 128) / 125);
}

void rs_down_trim(rs_down_t *s, double ppm) {
    s->ppm = ppm;
    s->f.step = (int64_t)llround((double)ONE * (128.0 / 125.0) * (1.0 + ppm * 1e-6));
}

int rs_down_push(rs_down_t *s, float in, float *out) {
    float m[2];
    int nm = frac_push(&s->f, in, m), n = 0;
    for (int i = 0; i < nm; i++) {
        s->pos = s->pos ? s->pos - 1 : LK - 1;
        s->x[s->pos] = s->x[s->pos + LK] = m[i];
        if (++s->phase == RS_L) {   // every third sample at 46.875 kHz
            s->phase = 0;
            const float *x = &s->x[s->pos];
            float acc = 0.0f;
            for (int k = 0; k < LK; k++)
                acc += g_dn[k] * x[k];
            out[n++] = acc;
        }
    }
    return n;
}
