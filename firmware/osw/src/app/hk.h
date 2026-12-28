// Housekeeping on core 0: the port expander U203 (relays, buttons, the 11 m jumper), the housekeeping ADC U204
// (PA current, input voltage, PA temperature, V_ENV) and the RP2350's own ADC (forward and reflected detector,
// microphone, chip temperature). It hands the transmit protection its slow readings (txg_meas).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "boards.h"
#include "settings.h"
#include "txguard.h"

typedef struct {
    // devices on the main bus
    bool tca, ads, codec, bridge;
    // port expander
    uint16_t relays;      // outputs as written
    uint16_t inputs;      // last read of both ports (inputs and the outputs read back)
    osw_board_id board;   // the board ID in them; BOARD_NONE without U203, or for an ID the firmware does not know
    uint32_t t_inputs;
    // housekeeping ADC: raw codes and physical values
    int16_t ads_raw[4];
    float ads_v[4];
    float ipa, vin, t_pa, venv;
    uint32_t t_ads[4];    // when each channel was last converted
    int ads_ch;           // channel being converted
    bool ads_on;          // the start of that conversion was acknowledged
    uint64_t ads_t0;      // when it was started [us]
    // RP2350 ADC
    float fwd_v, ref_v, mic_v, chip_c;
    // health
    uint32_t i2c_errors, polls;
} hk_t;

void hk_init(hk_t *h);
// Call often; reads the port expander every 10 ms and one ADS1115 channel every 2 ms.
void hk_poll(hk_t *h, const osw_cal *cal, uint32_t now_ms);
bool hk_set_relays(hk_t *h, uint16_t bits);   // only TCA_RELAYS bits
bool hk_pressed(const hk_t *h, uint16_t bit); // button input is low
bool hk_tx11_cut(const hk_t *h);
// Fill the slow readings of the transmit protection; valid only when every channel is fresh.
void hk_meas(const hk_t *h, txg_meas *m, bool si_locked, uint32_t now_ms);
