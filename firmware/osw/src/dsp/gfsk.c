// GFSK of FT8 and FT4, see gfsk.h.
// SPDX-License-Identifier: MIT
#include "gfsk.h"

#include <math.h>

#define K_GAUSS 5.336446f   // pi sqrt(2 / ln 2)

// erfc(x) for x >= 0 to 1.5e-7 (Abramowitz and Stegun 7.1.26). Not libm's erfcf: the RP2350's link puts libm into RAM,
// and erfcf with erff would take 1.9 kB of it.
static float erfc_pos(float x) {
    float t = 1.0f / (1.0f + 0.3275911f * x);
    float p = t * (0.254829592f + t * (-0.284496736f + t * (1.421413741f + t * (-1.453152027f + t * 1.061405429f))));
    return p * expf(-x * x);
}

void gfsk_table(float bt, float h[GFSK_H]) {
    for (int i = 0; i < GFSK_H; i++)
        h[i] = 0.5f * erfc_pos(K_GAUSS * bt * (float)i / (float)(2 * (GFSK_H - 1)));
}

static float half(const float h[GFSK_H], float x) {   // h(x), x >= 0 [symbols]
    float f = x * (float)(2 * (GFSK_H - 1));
    if (f >= (float)(GFSK_H - 1))
        return 0.0f;
    int i = (int)f;
    float a = f - (float)i;
    return h[i] + a * (h[i + 1] - h[i]);
}

float gfsk_tone(const float h[GFSK_H], const uint8_t *tones, int n, uint32_t sps, uint32_t k) {
    uint32_t j = k / sps;
    if (j >= (uint32_t)n)
        j = (uint32_t)n - 1u;
    float u = (float)(k - j * sps) / (float)sps;
    float c = (float)tones[j];
    float prev = j > 0 ? (float)tones[j - 1] : c, next = j + 1u < (uint32_t)n ? (float)tones[j + 1] : c;
    return c + (prev - c) * half(h, u) + (next - c) * half(h, 1.0f - u);
}

float gfsk_ramp(uint32_t sent, uint32_t left, uint32_t r) {
    uint32_t m = sent < left ? sent : left;
    if (m >= r)
        return 1.0f;
    return 0.5f - 0.5f * cosf(3.14159265f * (float)m / (float)r);
}
