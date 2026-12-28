// The pictures of the simulated SSTV station (simband.c), drawn by code: a test card, a sunset at sea, an antenna in
// the mountains. The tests of the decoder use them too.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#define SIMPIC_N 3

// Picture k in SSTV_W x SSTV_H pixels, RGB565, with call in its top 16 lines
void simpic_draw(int k, const char *call, uint16_t *img);
void simpic_head(uint16_t *img, const char *left, const char *right);   // these lines alone
