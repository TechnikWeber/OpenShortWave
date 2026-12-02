// I2C write transfers as a PIO waveform, see i2c_wave.h.
// SPDX-License-Identifier: MIT
#include "i2c_wave.h"

void wave_init(wave_t *w, uint32_t *mem, uint32_t cap_words) {
    w->words = mem;
    w->cap_words = cap_words;
    w->n_steps = 0;
}

uint32_t wave_xfer_steps(int nbytes) {
    return 3u + 45u * (uint32_t)nbytes + 8u;
}

uint32_t wave_commit_offset(int nbytes) {
    return 3u + 45u * (uint32_t)(nbytes - 1) + 44u;
}

static int put(wave_t *w, uint32_t st) {
    uint32_t i = w->n_steps;
    if ((i >> 4) >= w->cap_words)
        return -1;
    if ((i & 15u) == 0)
        w->words[i >> 4] = 0;
    w->words[i >> 4] |= (st & 3u) << ((i & 15u) * 2u);
    w->n_steps = i + 1;
    return 0;
}

int wave_idle_until(wave_t *w, uint32_t step) {
    if (step < w->n_steps)
        return -1;
    while (w->n_steps < step)
        if (put(w, 0))
            return -1;
    return 0;
}

// one bit: SDA set while SCL is low, SCL high for two steps, SCL low again
static int put_bit(wave_t *w, uint32_t sda) {
    int e = 0;
    e |= put(w, sda | WAVE_SCL_LOW);
    e |= put(w, sda | WAVE_SCL_LOW);
    e |= put(w, sda);
    e |= put(w, sda);
    e |= put(w, sda | WAVE_SCL_LOW);
    return e;
}

int wave_xfer(wave_t *w, const uint8_t *bytes, int nbytes) {
    int e = 0;
    // START: SDA falls while SCL is high, then SCL low before the first data bit
    e |= put(w, WAVE_SDA_LOW);
    e |= put(w, WAVE_SDA_LOW);
    e |= put(w, WAVE_SDA_LOW | WAVE_SCL_LOW);
    for (int i = 0; i < nbytes; i++) {
        for (int bit = 7; bit >= 0; bit--)
            e |= put_bit(w, ((bytes[i] >> bit) & 1u) ? 0u : WAVE_SDA_LOW);
        e |= put_bit(w, 0u);   // ACK slot: master releases SDA
    }
    // STOP: SDA low while SCL is low (SCL low for 3 steps in all), SCL high,
    // then SDA rises; bus free afterwards
    e |= put(w, WAVE_SDA_LOW | WAVE_SCL_LOW);
    e |= put(w, WAVE_SDA_LOW | WAVE_SCL_LOW);
    e |= put(w, WAVE_SDA_LOW);
    e |= put(w, WAVE_SDA_LOW);
    for (int i = 0; i < 4; i++)
        e |= put(w, 0u);
    return e ? -1 : 0;
}

int wave_finish(wave_t *w, uint32_t pad_words) {
    while (w->n_steps & 15u)
        if (put(w, 0))
            return -1;
    for (uint32_t i = 0; i < pad_words * 16u; i++)
        if (put(w, 0))
            return -1;
    return 0;
}
