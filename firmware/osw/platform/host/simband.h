// Invented signals for the simulator: what the codec would deliver at the receive LO, complex, CODEC_FS_HZ samples
// per second, in full-scale units (amplitude 1 = 0 dBFS). Stations at fixed frequencies on 80, 40, 20, 11 and 10 m
// and a few broadcasters: SSB voices (noise shaped by two formants and band-limited, switched by syllables and
// phrases), CW calls, FT8 in its 15 s slots, AM, FM and carriers, over band noise that rises towards 80 m.
// The call signs use Q prefixes, which belong to no country. Only the host build has this file.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#include "fft.h"

#define SIM_DBM_FS (-10.0f)   // the antenna level that would reach full scale of the codec

void simband_init(uint32_t seed);

// n samples from time t_s [s, UTC of the day; FT8 and CW follow it], the receive LO at lo_hz.
void simband_gen(uint32_t lo_hz, double t_s, cpx *out, int n);

// The level of band noise at f_hz [dBm/Hz].
float simband_noise_dbm_hz(uint32_t f_hz);
