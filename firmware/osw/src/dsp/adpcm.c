// IMA ADPCM, see adpcm.h.
// SPDX-License-Identifier: MIT
#include "adpcm.h"

static const int16_t k_step[89] = {
    7,     8,     9,     10,    11,    12,    13,    14,    16,    17,    19,    21,    23,    25,    28,
    31,    34,    37,    41,    45,    50,    55,    60,    66,    73,    80,    88,    97,    107,   118,
    130,   143,   157,   173,   190,   209,   230,   253,   279,   307,   337,   371,   408,   449,   494,
    544,   598,   658,   724,   796,   876,   963,   1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
    2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,  5894,  6484,  7132,  7845,  8630,
    9493,  10442, 11487, 12635, 13899, 15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};

static const int8_t k_index[8] = {-1, -1, -1, -1, 2, 4, 6, 8};

// The predictor and the step after a nibble: the same in the encoder and the decoder.
static int16_t step(adpcm_state *s, uint8_t nib) {
    int st = k_step[s->index], d = st >> 3;
    if (nib & 4)
        d += st;
    if (nib & 2)
        d += st >> 1;
    if (nib & 1)
        d += st >> 2;
    int p = s->pred + ((nib & 8) ? -d : d);
    p = p > 32767 ? 32767 : p < -32768 ? -32768 : p;
    s->pred = (int16_t)p;
    int i = s->index + k_index[nib & 7];
    s->index = (int8_t)(i < 0 ? 0 : i > 88 ? 88 : i);
    return s->pred;
}

uint8_t adpcm_encode(adpcm_state *s, int16_t x) {
    int st = k_step[s->index], diff = x - s->pred;
    uint8_t nib = 0;
    if (diff < 0) {
        nib = 8;
        diff = -diff;
    }
    if (diff >= st) {
        nib |= 4;
        diff -= st;
    }
    st >>= 1;
    if (diff >= st) {
        nib |= 2;
        diff -= st;
    }
    st >>= 1;
    if (diff >= st)
        nib |= 1;
    step(s, nib);
    return nib;
}

int16_t adpcm_decode(adpcm_state *s, uint8_t nib) {
    return step(s, nib & 15);
}
