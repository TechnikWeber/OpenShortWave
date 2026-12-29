// The computed class E stages for the simulator, see simpa.h.
// SPDX-License-Identifier: MIT
#include "simpa.h"

#include <math.h>
#include <stdbool.h>
#include <string.h>

#include "simpa_tab.h"

#define T_PWM (390.0 / 150e6)
#define NF 256                  // steps of the characteristic, over 0..V_MAX
#define V_MAX 1.4f
#define NS 6                    // the filter's states: L1, C2, L3, C4, C at the choke, the choke

static struct {
    int board, bank;
    cpx gamma;
    bool on;
    cpx c[NF + 1];
    double a[NS][NS], b[NS], out;   // a PWM period of the filter, and V_ENV from its last state
    double x[NS];
} P;

// A line of the characteristic's points through (v[k], y[k]) as a smooth curve: cubic between them, each point's slope
// that of the parabola through it and its neighbours.
static float smooth(const float *v, const float *y, int n, float x) {
    int k = 0;
    while (k < n - 2 && x > v[k + 1])
        k++;
    float s[2];
    for (int j = 0; j < 2; j++) {
        int m = k + j, a = m == 0 ? 0 : m == n - 1 ? n - 3 : m - 1;
        float h0 = v[a + 1] - v[a], h1 = v[a + 2] - v[a + 1];
        float d0 = (y[a + 1] - y[a]) / h0, d1 = (y[a + 2] - y[a + 1]) / h1;
        s[j] = m == 0 ? d0 - h0 * (d1 - d0) / (h0 + h1) : m == n - 1 ? d1 + h1 * (d1 - d0) / (h0 + h1)
                                                                   : (h1 * d0 + h0 * d1) / (h0 + h1);
    }
    float h = v[k + 1] - v[k], t = (x - v[k]) / h;
    if (t > 1.0f)   // beyond the last point: straight on
        return y[k + 1] + s[1] * (x - v[k + 1]);
    float t2 = t * t, t3 = t2 * t;
    return (2 * t3 - 3 * t2 + 1) * y[k] + (t3 - 2 * t2 + t) * h * s[0] + (3 * t2 - 2 * t3) * y[k + 1] +
           (t3 - t2) * h * s[1];
}

typedef struct {   // the filter's states and its input
    double m[NS + 1][NS + 1];
} mat;

static mat times(const mat *l, const mat *r, double f) {
    mat y;
    for (int i = 0; i <= NS; i++)
        for (int j = 0; j <= NS; j++) {
            y.m[i][j] = 0.0;
            for (int k = 0; k <= NS; k++)
                y.m[i][j] += f * l->m[i][k] * r->m[k][j];
        }
    return y;
}

// The filter into the load r_dc, x' = A x + B u, over a PWM period of constant u: e^(A T) by its series for T / 2^14,
// then squared.
static void filter(const double *f, double r_dc) {
    const double l1 = f[0], r1 = f[1], c2 = f[2], l3 = f[3], r3 = f[4], c4 = f[5], rs = f[6], c6 = f[7], lc = f[8],
                 rc = f[9];
    mat a = {{{-r1 / l1, -1.0 / l1, 0, 0, 0, 0, 1.0 / l1},
              {1.0 / c2, 0, -1.0 / c2},
              {0, 1.0 / l3, -r3 / l3, -1.0 / l3},
              {0, 0, 1.0 / c4, -1.0 / (rs * c4), 1.0 / (rs * c4)},
              {0, 0, 0, 1.0 / (rs * c6), -1.0 / (rs * c6), -1.0 / c6},
              {0, 0, 0, 0, 1.0 / lc, -(rc + r_dc) / lc}}};
    mat e = {{{0}}}, p;
    for (int i = 0; i <= NS; i++)
        e.m[i][i] = 1.0;
    p = e;
    for (int n = 1; n < 12; n++) {
        p = times(&p, &a, T_PWM / 16384.0 / n);
        for (int i = 0; i <= NS; i++)
            for (int j = 0; j <= NS; j++)
                e.m[i][j] += p.m[i][j];
    }
    for (int n = 0; n < 14; n++)
        e = times(&e, &e, 1.0);
    for (int i = 0; i < NS; i++) {
        memcpy(P.a[i], e.m[i], sizeof P.a[i]);
        P.b[i] = e.m[i][NS];
    }
    P.out = r_dc + rc + rs + r3 + r1;   // V at the stage over the choke's current, times what the resistances take
}

void simpa_load(int board, int bank, cpx gamma) {
    if (P.on && P.board == board && P.bank == bank && P.gamma.re == gamma.re && P.gamma.im == gamma.im)
        return;
    const simpa_band *b = &k_simpa[board & 1].band[bank & 3];
    // the loads around this one, and their shares
    float g = hypotf(gamma.re, gamma.im), a = atan2f(gamma.im, gamma.re) / 0.78539816f, w[3];
    a = a < 0.0f ? a + 8.0f : a;
    int i = (int)a & 7;
    float fa = a - floorf(a);
    const float g1 = 0.2f, g2 = 1.0f / 3.0f;
    w[0] = g < g1 ? 1.0f - g / g1 : 0.0f;
    w[2] = g > g1 ? g < g2 ? (g - g1) / (g2 - g1) : 1.0f : 0.0f;
    w[1] = 1.0f - w[0] - w[2];
    int l[5] = {0, 1 + i, 1 + ((i + 1) & 7), 9 + i, 9 + ((i + 1) & 7)};
    float s[5] = {w[0], w[1] * (1.0f - fa), w[1] * fa, w[2] * (1.0f - fa), w[2] * fa};
    float re[SIMPA_NV] = {0}, im[SIMPA_NV] = {0}, r = 0.0f;
    for (int n = 0; n < 5; n++) {
        for (int k = 0; k < SIMPA_NV; k++) {
            re[k] += s[n] * (float)b->c[l[n]][k][0] * SIMPA_UNIT;
            im[k] += s[n] * (float)b->c[l[n]][k][1] * SIMPA_UNIT;
        }
        r += s[n] / b->r_dc[l[n]];
    }
    for (int k = 0; k <= NF; k++) {
        float v = V_MAX * (float)k / NF;
        P.c[k] = (cpx){smooth(b->v, re, SIMPA_NV, v), smooth(b->v, im, SIMPA_NV, v)};
    }
    filter(k_simpa[board & 1].filter, 1.0 / (double)r);
    P.board = board;
    P.bank = bank;
    P.gamma = gamma;
    P.on = true;
}

cpx simpa_c(float v) {
    float x = v <= 0.0f ? 0.0f : v * (NF / V_MAX);
    int k = x >= (float)(NF - 1) ? NF - 1 : (int)x;
    float f = x - (float)k;
    return (cpx){P.c[k].re + f * (P.c[k + 1].re - P.c[k].re), P.c[k].im + f * (P.c[k + 1].im - P.c[k].im)};
}

void simpa_env_reset(void) {
    memset(P.x, 0, sizeof P.x);
}

float simpa_env(float u) {
    double y[NS];
    for (int i = 0; i < NS; i++) {
        y[i] = P.b[i] * (double)u;
        for (int j = 0; j < NS; j++)
            y[i] += P.a[i][j] * P.x[j];
    }
    memcpy(P.x, y, sizeof y);
    return (float)(P.x[NS - 1] * P.out);
}
