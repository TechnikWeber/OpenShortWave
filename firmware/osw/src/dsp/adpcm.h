// IMA ADPCM (the Interactive Multimedia Association's of 1992): 4 bits a sample of 16, for the voice memories. The
// decoder follows the encoder's state from the same start (predictor 0, step index 0).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

typedef struct {
    int16_t pred;
    int8_t index;
} adpcm_state;

uint8_t adpcm_encode(adpcm_state *s, int16_t x);   // the nibble of x
int16_t adpcm_decode(adpcm_state *s, uint8_t nib);
