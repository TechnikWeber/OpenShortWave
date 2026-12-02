// I2C write transfers as a precomputed waveform for one PIO state machine.
//
// Each step holds two bits: bit 0 = SDA pulled low, bit 1 = SCL pulled low
// (open drain: 1 = pin driven low, 0 = released, the pull-up makes it high).
// The PIO shifts one step per clock tick with "out pindirs, 2", so the timing of
// every bus edge is exact. One I2C bit takes 5 steps: SCL is low for 3 steps and
// high for 2, which meets Fast-mode (400 kHz) and Fast-mode Plus (1 MHz) timing.
// Steps are packed 16 to a 32-bit word, the first step in the lowest two bits.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#define WAVE_SDA_LOW 1u
#define WAVE_SCL_LOW 2u
#define WAVE_STEPS_PER_BIT 5u

typedef struct {
    uint32_t *words;
    uint32_t cap_words;
    uint32_t n_steps;
} wave_t;

void wave_init(wave_t *w, uint32_t *mem, uint32_t cap_words);

// Steps of one write transfer of nbytes bytes (address byte included):
// START, nbytes * 9 bits, STOP and the bus-free time after it.
uint32_t wave_xfer_steps(int nbytes);

// Step (from the start of the transfer) at which SCL falls after the ACK of the
// last byte. The slave has the whole transfer at that point.
uint32_t wave_commit_offset(int nbytes);

// Released bus up to step `step` (exclusive). -1 if it does not fit or step < n_steps.
int wave_idle_until(wave_t *w, uint32_t step);

// Append one write transfer. -1 if the buffer is full.
int wave_xfer(wave_t *w, const uint8_t *bytes, int nbytes);

// Fill the last word and append `pad_words` idle words. -1 if the buffer is full.
int wave_finish(wave_t *w, uint32_t pad_words);

// Number of words in use.
static inline uint32_t wave_words(const wave_t *w) {
    return (w->n_steps + 15u) / 16u;
}
