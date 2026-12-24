// The transmitter's speech processing, see speech.h.
// SPDX-License-Identifier: MIT
#include "speech.h"

#include <math.h>
#include <string.h>

#define TWO_PI 6.2831853f
#define COMP_TARGET 0.5f       // the speech's peaks after the compressor: half of full scale
#define COMP_ATT 0.12f         // the follower rises in 0.5 ms ...
#define COMP_REL 0.999573f     // ... and falls in 150 ms
#define COMP_SMOOTH 0.0127f    // the gain follows in 5 ms: no clicks
#define COMP_KNEE 0.3f         // the full gain from this much below the level that gets it (10 dB); below, less
#define VOX_HP 0.8864f         // e^(-2 pi 300 Hz / 15.625 kHz)
#define VOX_REL 0.998721f      // e^(-1 / 50 ms)

void sp_eq_design(sp_eq *e, const int8_t db[SP_EQ_BANDS], float fs) {
    static const float f0[SP_EQ_BANDS] = {250.0f, 1200.0f, 2500.0f};
    memset(e, 0, sizeof *e);
    for (int i = 0; i < SP_EQ_BANDS; i++) {
        if (!db[i])
            continue;
        float a = powf(10.0f, (float)db[i] / 40.0f), w = TWO_PI * f0[i] / fs, cw = cosf(w), sw = sinf(w);
        float b0, b1, b2, a0, a1, a2;
        if (i == 1) {   // the peak, Q 1
            float al = 0.5f * sw;
            b0 = 1.0f + al * a;
            b1 = -2.0f * cw;
            b2 = 1.0f - al * a;
            a0 = 1.0f + al / a;
            a1 = -2.0f * cw;
            a2 = 1.0f - al / a;
        } else {   // the shelves, slope 1
            float sq = 2.0f * sqrtf(a) * (0.5f * sw * 1.41421356f);
            if (i == 0) {
                b0 = a * ((a + 1.0f) - (a - 1.0f) * cw + sq);
                b1 = 2.0f * a * ((a - 1.0f) - (a + 1.0f) * cw);
                b2 = a * ((a + 1.0f) - (a - 1.0f) * cw - sq);
                a0 = (a + 1.0f) + (a - 1.0f) * cw + sq;
                a1 = -2.0f * ((a - 1.0f) + (a + 1.0f) * cw);
                a2 = (a + 1.0f) + (a - 1.0f) * cw - sq;
            } else {
                b0 = a * ((a + 1.0f) + (a - 1.0f) * cw + sq);
                b1 = -2.0f * a * ((a - 1.0f) + (a + 1.0f) * cw);
                b2 = a * ((a + 1.0f) + (a - 1.0f) * cw - sq);
                a0 = (a + 1.0f) - (a - 1.0f) * cw + sq;
                a1 = 2.0f * ((a - 1.0f) - (a + 1.0f) * cw);
                a2 = (a + 1.0f) - (a - 1.0f) * cw - sq;
            }
        }
        float *c = e->c[e->n++];
        c[0] = b0 / a0;
        c[1] = b1 / a0;
        c[2] = b2 / a0;
        c[3] = a1 / a0;
        c[4] = a2 / a0;
    }
}

float sp_eq_run(const sp_eq *e, sp_eq_state *s, float x) {
    for (int i = 0; i < e->n; i++) {   // transposed direct form II
        const float *c = e->c[i];
        float *z = s->s[i];
        float y = c[0] * x + z[0];
        z[0] = c[1] * x - c[3] * y + z[1];
        z[1] = c[2] * x - c[4] * y;
        x = y;
    }
    return x;
}

float sp_eq_gain_db(const sp_eq *e, float hz, float fs) {
    double w = 6.283185307179586 * hz / fs, g = 1.0;
    for (int i = 0; i < e->n; i++) {
        const float *c = e->c[i];
        double cr = cos(w), ci = -sin(w), c2r = cos(2.0 * w), c2i = -sin(2.0 * w);   // z^-1, z^-2
        double nr = c[0] + c[1] * cr + c[2] * c2r, ni = c[1] * ci + c[2] * c2i;
        double dr = 1.0 + c[3] * cr + c[4] * c2r, di = c[3] * ci + c[4] * c2i;
        g *= sqrt((nr * nr + ni * ni) / (dr * dr + di * di));
    }
    return (float)(20.0 * log10(g));
}

void sp_comp_init(sp_comp *c, int max_db) {
    c->max = max_db > 0 ? powf(10.0f, (float)max_db / 20.0f) : 1.0f;
    c->env = 0.0f;
    c->g = 1.0f;
}

float sp_comp_run(sp_comp *c, float x) {
    if (c->max <= 1.0f)
        return x;
    float a = fabsf(x);
    c->env = a > c->env ? c->env + (a - c->env) * COMP_ATT : c->env * COMP_REL;
    float full = COMP_TARGET / c->max, knee = COMP_KNEE * full, want;
    if (c->env >= full)   // the gain that lifts the peaks to the target
        want = COMP_TARGET / c->env;
    else if (c->env >= knee)
        want = c->max;
    else   // well below the speech: back towards 1
        want = 1.0f + (c->max - 1.0f) * c->env / knee;
    want = want < 1.0f ? 1.0f : want;
    c->g += (want - c->g) * COMP_SMOOTH;
    return x * c->g;
}

float sp_comp_db(const sp_comp *c) {
    return 20.0f * log10f(c->g > 1e-6f ? c->g : 1e-6f);
}

void sp_vox_feed(sp_vox *v, float x) {
    v->hy = VOX_HP * (v->hy + x - v->hx);
    v->hx = x;
    float a = fabsf(v->hy);
    v->env = a > v->env ? a : v->env * VOX_REL;
}

float sp_vox_db(const sp_vox *v) {
    return 20.0f * log10f(v->env > 1e-6f ? v->env : 1e-6f);
}
