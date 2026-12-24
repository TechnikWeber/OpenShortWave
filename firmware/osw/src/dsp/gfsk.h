// GFSK of FT8 and FT4: M-FSK whose frequency steps pass a Gaussian filter of bandwidth-time product bt, as the
// protocols define it (FT8: 8 tones, bt 2; FT4: 4 tones, bt 1). Between two symbols the frequency moves smoothly:
// at the point u (0 to 1) of symbol j the tone is
//     t(j) + (t(j-1) - t(j)) h(u) + (t(j+1) - t(j)) h(1 - u),   h(x) = erfc(k bt x) / 2,   k = pi sqrt(2 / ln 2),
// which is the sum of the symbols' Gaussian-filtered pulses (the pulses of j - 2 and j + 2 are below 1e-13 here);
// the symbol before the first and the one after the last repeat them. Written from the protocols' description.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#define GFSK_H 65   // h over half a symbol, in steps of 1/128 (beyond it below 1e-4)

void gfsk_table(float bt, float h[GFSK_H]);

// The tone (0 .. M - 1, a fraction between symbols) at sample k of n symbols of sps samples each (k < n sps).
float gfsk_tone(const float h[GFSK_H], const uint8_t *tones, int n, uint32_t sps, uint32_t k);

// The amplitude's rise over the first r samples a transmission sends and its fall over the last r of its message,
// as a raised cosine: sent = samples sent so far, left = samples of the message after this one.
float gfsk_ramp(uint32_t sent, uint32_t left, uint32_t r);
