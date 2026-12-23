// The radio on the PC: hal.h with simulated devices (Si5351, TCA9555, ADS1115, codec, touch bridge, flash) and
// simulated time, for the tests and the console simulator osw_sim. Time advances only in sim_run and
// hal_delay_ms: every simulated millisecond runs core 1's tick and, in sim_run, app_poll.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef void (*sim_sink)(const char *s, size_t n);

void sim_reset(bool board);    // devices at power-on; board = false: only the Si5351 (the bench)
void sim_erase_flash(void);
void sim_run(uint32_t ms);
void sim_set_sinks(sim_sink con, sim_sink cat);
// Called in sim_run after app_poll, every simulated millisecond: the display.
void sim_set_idle(void (*fn)(void));
// Called every simulated millisecond, in sim_run and hal_delay_ms alike: core 1's work (the receiver's samples).
void sim_set_core1(void (*fn)(void));

// inputs
void sim_button(int ctrl, bool pressed);   // key_ctrl: 0 BTN1, 1 BTN2, 2 encoder push
void sim_turn(int transitions);            // encoder, 4 transitions per detent
void sim_set_vin(float v);
void sim_set_pa_temp(float c);
void sim_set_jp203_cut(bool cut);
void sim_set_si_status(uint8_t status);

// what the firmware did
uint8_t sim_si_reg(int reg);
uint16_t sim_tca_outputs(void);
int sim_reboots(void);
