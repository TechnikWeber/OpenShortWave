// The operating state of the radio: two VFOs, mode, split, RIT and XIT, tuning step. The hardware layer
// watches `changed` and retunes the synthesizer, switches the receive bank and sets up the DSP.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "bands.h"

typedef enum {
    MODE_LSB = 0,
    MODE_USB,
    MODE_CW,     // upper sideband CW
    MODE_CWR,    // lower sideband CW
    MODE_AM,
    MODE_FM,
    MODE_DIGU,   // data on USB (FT8 over USB audio and the like)
    MODE_DIGL,
    MODE_COUNT
} osw_mode;

#define RADIO_CH_FREQ 0x01u
#define RADIO_CH_MODE 0x02u
#define RADIO_CH_BANK 0x04u
#define RADIO_CH_SPLIT 0x08u

typedef struct {
    uint32_t vfo[2];   // dial frequencies of VFO A and B [Hz]
    uint8_t cur;       // the VFO in use: 0 = A, 1 = B
    osw_mode mode;
    bool split;        // transmit on the other VFO
    bool rit_on, xit_on;
    int32_t rit_hz, xit_hz;
    uint32_t step_hz;
    int region;
    osw_bank rx_bank;
    uint32_t changed;  // RADIO_CH_* since the hardware layer last cleared it
} osw_radio;

void radio_init(osw_radio *r, uint32_t vfo_a, uint32_t vfo_b, osw_mode mode, int region);

uint32_t radio_rx_hz(const osw_radio *r);   // receive frequency: the VFO in use plus RIT
uint32_t radio_tx_hz(const osw_radio *r);   // transmit frequency: the other VFO in split, plus XIT

// Set a VFO; false (unchanged) if the frequency is outside the receive range.
bool radio_set_vfo(osw_radio *r, int v, uint32_t hz);
bool radio_tune(osw_radio *r, int32_t steps);   // the VFO in use by steps of step_hz, snapped to the step
void radio_set_mode(osw_radio *r, osw_mode m);
void radio_swap(osw_radio *r);                  // A/B
void radio_equalize(osw_radio *r);              // the other VFO = this one
void radio_set_split(osw_radio *r, bool on);
void radio_set_rit(osw_radio *r, bool on, int32_t hz);   // hz is kept within +-9999
void radio_set_xit(osw_radio *r, bool on, int32_t hz);

const char *mode_name(osw_mode m);
int mode_parse(const char *name);               // -1 if unknown
bool mode_is_usb(osw_mode m);                   // upper sideband (USB, CW, DIGU)
