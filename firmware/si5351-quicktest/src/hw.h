// Hardware layer of the quick test on the Raspberry Pi Pico 2 (RP2350).
//
//   GP2  SDA   Si5351 SDA (I2C1 for set-up, PIO waveform for fast updates)
//   GP3  SCL   Si5351 SCL
//   GP4  CLK0  Si5351 CLK0, sampled by a second PIO state machine (phase meter)
//
// PIO0 state machine 0 shifts the precomputed I2C waveform onto SDA/SCL;
// state machine 1 samples SCL and CLK0 at the system clock. Both start in the
// same clock cycle, so every captured sample has a known place in the schedule.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define PIN_SDA 2
#define PIN_SCL 3
#define PIN_CLK 4

void hw_init(void);
uint32_t hw_sys_hz(void);
void hw_led(bool on);

// I2C through the I2C1 peripheral at 100 kHz, for set-up and read-back.
int hw_i2c_write(uint8_t addr, uint8_t reg, const uint8_t *data, int n);   // 0 or -1
int hw_i2c_read(uint8_t addr, uint8_t reg, uint8_t *data, int n);          // 0 or -1
bool hw_i2c_probe(uint8_t addr);
void hw_bus_recover(void);   // nine SCL pulses and a STOP, then back to I2C1

typedef struct {
    const uint32_t *wave;      // I2C waveform, 16 steps per word (see i2c_wave.h)
    uint32_t wave_words;       // 0: no waveform
    uint32_t wave_clkdiv;      // PIO clock divider: one step per tick
    bool loop;                 // repeat the waveform until hw_wave_stop()
    uint32_t *cap;             // capture buffer
    uint32_t cap_words;        // 0: no capture
    uint32_t cap_skip_words;   // words discarded before the capture starts
    int cap_bits;              // 1: CLK0 only, 2: SCL and CLK0
    uint32_t cap_clkdiv;       // PIO clock divider of the sampler
} hw_run_t;

int hw_run_start(const hw_run_t *r);
int hw_capture_wait(uint32_t timeout_ms);   // 0 when done, -1 on timeout
int hw_wave_stop(uint32_t timeout_ms);      // finish the current pass, release the bus
