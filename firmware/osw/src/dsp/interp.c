// SPDX-License-Identifier: MIT
#include "interp.h"

#include <string.h>

void interp_init(interp_t *s) {
    float proto[INTERP_L * INTERP_K];
    memset(s, 0, sizeof *s);
    // odd and symmetric, 47 taps; the 48th is zero. Cutoff at the low rate's Nyquist, 7.8 kHz (-6 dB).
    proto[INTERP_L * INTERP_K - 1] = 0.0f;
    rxd_lowpass(proto, INTERP_L * INTERP_K - 1, (RXD_FS / 2.0) / RXD_IN_FS, 60.0);
    for (int p = 0; p < INTERP_L; p++)
        for (int k = 0; k < INTERP_K; k++)
            s->h[p][k] = proto[k * INTERP_L + p] * (float)INTERP_L;   // zero stuffing keeps 1 sample in L
}

void interp_push(interp_t *s, float in, float out[INTERP_L]) {
    s->pos = s->pos ? s->pos - 1 : INTERP_K - 1;
    s->x[s->pos] = s->x[s->pos + INTERP_K] = in;
    const float *x = &s->x[s->pos];   // x[k]: the input k samples ago
    for (int p = 0; p < INTERP_L; p++) {
        const float *h = s->h[p];
        float acc = 0.0f;
        for (int k = 0; k < INTERP_K; k++)
            acc += h[k] * x[k];
        out[p] = acc;
    }
}
