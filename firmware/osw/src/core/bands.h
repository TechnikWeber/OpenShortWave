// Amateur bands, the filter banks of the board and the relays that select them.
//
// The board has four banks (docs/01-architecture.md, section 4.7): each a class E stage with its network, a
// low-pass and a receive band-pass, for 80, 40, 20 and 10 m. 11 m uses the 10 m bank and is locked for
// transmitting unless JP203 is cut and the settings allow it. The band-passes are broad (Q of about 2), so the
// receiver also hears between the bands through the nearest bank.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    OSW_BANK_NONE = -1,
    OSW_BANK_80 = 0,
    OSW_BANK_40 = 1,
    OSW_BANK_20 = 2,
    OSW_BANK_10 = 3,
    OSW_BANK_COUNT = 4,
} osw_bank;

#define BAND_F_CB 0x01   // 11 m: transmit only into a dummy load, JP203 cut and enabled in the settings

typedef struct {
    const char *name;
    uint32_t lo_hz[3], hi_hz[3];   // edges in ITU regions 1, 2 and 3
    int8_t tx_bank;                // bank that transmits here, OSW_BANK_NONE = receive only
    uint8_t flags;
    uint32_t ft8_hz, ft4_hz;       // dial frequencies of FT8 and FT4, 0 = none
    uint32_t cw_hz, ssb_hz;        // default dial frequencies
    bool usb;                      // sideband by convention
    uint32_t wspr_hz;              // dial frequency of WSPR (USB, the signals 1400 to 1600 Hz above), 0 = none
    uint32_t sstv_hz;              // image centre of activity (IARU Region 1, June 2021), dial frequency, 0 = none
} osw_band;

// Receive range of the board (point 24 of the firmware plan; sim/filters, rx_coverage): through its best bank the
// receiver loses at most 12.2 dB in the filters (at 2.5 MHz; 6.5 dB at 33 MHz), and they keep the detector's
// response at 3f at least 58 dB below the signal. Further down the 80 m filters fall off fast (19 dB at 2 MHz), and
// the response at 3f comes close (22 dB below the signal at 2 MHz).
#define OSW_RX_MIN_HZ 2500000u
#define OSW_RX_MAX_HZ 33000000u

int bands_count(void);
const osw_band *bands_get(int i);

// Index of the band that contains f in the region (1..3), or -1.
int bands_find(int region, uint32_t f_hz);

// Index of a band by name ("40m"), or -1.
int bands_by_name(const char *name);

// The CB channels on 11 m, 10 kHz apart and more: 1 to 40, and the German 41 to 80 below them. The band 11 m of the
// table begins at channel 1, and only a band's frequencies may transmit: on 41 to 80 the radio receives only.
#define CB_CHANNELS 80
uint32_t cb_channel_hz(int ch);      // 1..80; 0 for any other
int cb_channel(uint32_t f_hz);       // the channel on exactly this frequency, 0: none
int cb_nearest(uint32_t f_hz);       // the channel nearest to it
bool cb_range(uint32_t f_hz);        // from channel 41, the lowest, to channel 40: here the knob may step channels
// d channels on from f_hz, by their numbers and round from 80 to 1; between two channels the first step goes to the
// nearest one.
int cb_step(uint32_t f_hz, int d);
// As bands_find, and the band 11 m for the channels 41 to 80 as well: what the operator calls the band.
int bands_shown(int region, uint32_t f_hz);

// Bank whose filters receive f best: below 5.244 MHz 80 m, below 9.651 MHz 40 m, below 19.803 MHz 20 m, then 10 m.
osw_bank bands_rx_bank(uint32_t f_hz);

// How much more the filters of bank b lose at f than at the middle of its band, where the S-meter is calibrated [dB]:
// up to 10.9 dB between the bands (sim/filters, rx_extra; the table rxloss_tab.c), within 0.1 dB of the model. The
// S-meter and the spectrum add it back. 0 for OSW_BANK_NONE; outside the bank's own range the value at its end.
float bands_rx_extra_db(osw_bank b, uint32_t f_hz);

bool bands_rx_ok(uint32_t f_hz);

const char *bank_name(osw_bank b);

// TCA9555 outputs for receiving through rx_bank, or for transmitting through tx_bank.
uint16_t bands_relays_rx(osw_bank rx_bank);
uint16_t bands_relays_tx(osw_bank tx_bank);
