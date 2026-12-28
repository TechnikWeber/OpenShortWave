// Invented signals for the simulator: what the codec would deliver at the receive LO, complex, CODEC_FS_HZ samples
// per second, in full-scale units (amplitude 1 = 0 dBFS). Stations at fixed frequencies on 80, 40, 20, 11 and 10 m
// and a few broadcasters: SSB voices (noise shaped by two formants and band-limited, switched by syllables and
// phrases), CW calls, FT8 in its 15 s slots (FT4 in its 7.5 s slots on 40 and 20 m), SSTV pictures, AM, FM and
// carriers, over band noise that rises towards 80 m; through the filters of the bank in use (simband_set_bank), with
// the receiver's own noise behind them.
// The call signs use Q prefixes, which belong to no country. Only the host build has this file.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "fft.h"

// Without a bank the receiver of 20 m: the antenna level that would reach full scale of the codec, and its own noise
// at its input, -174 dBm/Hz and the noise figure. With a bank, that bank's (rx.h RX_DBM_FS; sim/qsd/README.md).
#define SIM_DBM_FS (-26.9f)
#define SIM_RX_NOISE_DBM_HZ (-158.9f)

void simband_init(uint32_t seed);

// n samples from time t_s [s, UTC of the day; FT8 and CW follow it], the receive LO at lo_hz (as the Si5351 really
// runs it: with the crystal's error, sim xtal).
void simband_gen(double lo_hz, double t_s, cpx *out, int n);

// While transmitting the receiver hangs on the measurement tap: the band is 90 dB down, only the receiver's own noise
// is left. Adds it to out, then the detector's I/Q error (simband_set_iq) as simband_gen has it.
void simband_tap(cpx *out, int n);

// The level of band noise at f_hz [dBm/Hz].
float simband_noise_dbm_hz(uint32_t f_hz);

// The FT8 and FT4 stations send real messages (ft8_lib's encoder): the text of a station's n-th transmission; false if
// the station (its index in the band's list) is no FT8 or FT4 station. Each starts its slots late by -0.2 to +0.6 s
// (FT4: -0.1 to +0.3 s).
bool simband_ft8_text(int station, uint32_t n, char *text, size_t len);
// Q1SIM (JN48), the station that answers the radio's FT8 and FT4: simrx.c tells it each slot what the radio sends
// (slot: UTC of the day / the slot of the protocol; proto FT8RX_FT8 or FT8RX_FT4); it answers in the next slot,
// 1234 Hz above the band's FT8 or FT4 dial, and calls CQ in every fourth slot when it has nobody to answer.
void simband_heard(const char *text, long slot, int proto);

// Q1TV, the SSTV station on the image frequencies of 80, 40, 20 and 10 m: the pictures of simpic.h in turn, in
// Robot 36, Scottie 1 and Martin 1. The mode it sends in now (sstv_id), -1 in its pauses, and the pictures begun so far;
// and its n-th picture (SSTV_W x SSTV_H, RGB565), from 0.
int simband_sstv(uint32_t *sent);
void simband_sstv_picture(uint32_t n, uint16_t *img);
// It listens as well: simrx.c gives it what the radio's transmitter puts on the air, as samples around lo_hz. On the
// band's image frequency it decodes the radio's pictures with a receiver of its own, drops the picture it was sending
// and, 4 s after a whole one, sends that back in the same mode, with its own call in the top lines. The last picture it
// heard (NULL: none) and how many so far.
void simband_sstv_hear(const cpx *x, int n, double lo_hz);
const uint16_t *simband_sstv_heard(uint32_t *n);

// The detector's I and Q off as a real one's are: Q = A / gain sin(wt + phase) for I = A cos(wt), as rxdsp.c
// corrects it; 1, 0 for none (simband_init sets none).
void simband_set_iq(float gain, float phase_deg);
// A steady carrier at f_hz with the level dbm at the antenna, as from a signal generator; f_hz 0 for none.
void simband_set_carrier(uint32_t f_hz, float dbm);
// The bank whose low-pass and band-pass are in (osw_bank), -1 for none (simband_init sets none): the band's signals
// and noise lose what the bank's filters lose over the middle of its band (bands_rx_extra_db; beyond the bank's own
// range the value at its end), and reach the bank's full scale. The receiver's own noise, the bank's too, comes after
// the filters.
void simband_set_bank(int bank);
