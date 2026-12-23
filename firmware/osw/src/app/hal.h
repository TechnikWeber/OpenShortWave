// What the application needs from the hardware. platform/rp2350 implements it on the board (and on the bench
// Pico 2 with OSW_BENCH), platform/host with simulated devices for the tests and the simulator on the PC.
//
// Threads: core 0 runs app_poll (console, CAT, housekeeping, settings); core 1 runs app_fast_tick every
// millisecond (transmit protection, encoder). hal_lock/hal_unlock guard what both touch; they are short.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// ---------------------------------------------------------------- time
uint32_t hal_ms(void);
uint64_t hal_us(void);
void hal_delay_ms(uint32_t ms);   // core 0 only, keeps USB alive

// ---------------------------------------------------------------- Si5351 bus (its own pins)
bool hal_si_write(uint8_t reg, const uint8_t *data, int n);
bool hal_si_read(uint8_t reg, uint8_t *data, int n);
bool hal_si_probe(uint8_t addr);

// ---------------------------------------------------------------- main I2C bus (I2C1 on GP6/GP7)
bool hal_i2c_write(uint8_t addr, const uint8_t *data, int n);
bool hal_i2c_write_read(uint8_t addr, const uint8_t *w, int wn, uint8_t *r, int rn);
bool hal_i2c_probe(uint8_t addr);

// ---------------------------------------------------------------- analog and digital inputs
float hal_adc_v(int ch);       // RP2350 ADC, ADC_CH_MIC/FWD/REF, volts
float hal_chip_temp_c(void);   // the RP2350's own sensor
bool hal_ptt(void);            // microphone PTT pressed
bool hal_key(int n);           // key jack: 0 = tip (dit, straight key), 1 = ring (dah)
int32_t hal_enc_count(void);   // quadrature transitions of the encoder since boot, signed

// ---------------------------------------------------------------- transmitter outputs (core 1)
// The safe state: PA_EN_N high (drivers off), envelope half bridge off. Until milestone M2 the firmware
// never leaves it.
void hal_tx_safe(void);

// ---------------------------------------------------------------- storage: four flash sectors
#define HAL_SLOT_SET_A 0
#define HAL_SLOT_SET_B 1
#define HAL_SLOT_CAL_A 2
#define HAL_SLOT_CAL_B 3
#define HAL_SLOT_SIZE 4096u
const void *hal_slot(int slot);   // memory-mapped content
bool hal_slot_write(int slot, const void *data, size_t n);   // erase and program; core 1 is parked meanwhile

// ---------------------------------------------------------------- system
typedef struct {
    const char *platform;    // "rp2350", "rp2350-bench", "host"
    const char *board_id;    // unique id of the chip
    uint32_t sys_hz;
    uint32_t flash_used, store_offset, flash_size;
    bool watchdog_reset;
} hal_info;

void hal_get_info(hal_info *i);
uint32_t hal_core1_ticks(void);   // advances every millisecond while core 1 runs
void hal_reboot(bool bootsel);    // 100 ms later, so that the answer goes out first
void hal_lock(void);
void hal_unlock(void);

// Console (first USB serial port) and CAT (second); writing drops data when no program listens.
void hal_con_write(const char *s, size_t n);
void hal_cat_write(const char *s, size_t n);
bool hal_con_connected(void);

// RAM that a reset does not clear (event log and black box).
void *hal_noinit(size_t size);
