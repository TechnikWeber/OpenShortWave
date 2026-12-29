// Settings and calibration, stored apart: a reset of the settings keeps the calibration. Each is a block with
// a header (magic, version, size, sequence number, CRC-32); two copies in two flash sectors, written in turn,
// so a power cut during a write leaves the older copy. New fields are only appended: a block written by an
// older firmware loads over the defaults, and the new fields keep their defaults.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "bands.h"
#include "boards.h"
#include "keys.h"

#define SET_MAGIC 0x5357534Fu   // "OSWS"
#define CAL_MAGIC 0x4C43534Fu   // "OSCL"
#define SET_VERSION 1
#define CAL_VERSION 1
#define SET_SLOT_SIZE 4096u     // one flash sector per copy
#define CAL_PD_N 16             // points of the stage's characteristic per band

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t size;   // bytes of the whole block as written
    uint32_t seq;    // higher is newer
    uint32_t crc;    // CRC-32 of the bytes after this field, up to size
} set_header;

#define OSW_MEMS 16

typedef struct {   // a memory channel
    uint32_t hz;   // 0: empty
    uint8_t mode;
    uint8_t pad[3];
} osw_memch;

typedef struct {
    set_header h;
    // operator
    char callsign[12];
    char locator[8];
    uint8_t language;    // 0 English, 1 German
    uint8_t region;      // ITU region 1..3
    uint8_t theme;       // 0 dark, 1 light
    uint8_t backlight;   // percent
    // transmitter
    uint8_t stages_fitted;                    // bit per bank, none until the first setup
    uint8_t tx11_enabled;
    uint16_t tx_timeout_s;
    uint16_t max_pep_dw[OSW_BANK_COUNT + 1];  // 0.1 W per bank, [OSW_BANK_COUNT] = 11 m
    uint16_t tune_dw;                         // tuning carrier, 0.1 W
    // controls
    uint8_t key_map[KEY_CTRL_COUNT][KEY_G_COUNT];
    uint16_t key_long_ms, key_double_ms;
    int8_t enc_dir;       // +1 or -1
    uint8_t enc_div;      // encoder transitions per detent
    uint8_t key_as_ptt;   // the key jack keys the voice modes (foot switch)
    uint8_t lcd;          // the display: turned, RGB, inverted (LCD_* in platform/rp2350/lcd.h); 0 for the MSP4021
    // radio
    uint32_t vfo_hz[2];
    uint8_t vfo;          // 0 = A, 1 = B
    uint8_t mode;
    uint8_t pad1[2];
    // transmitter (milestone M2)
    uint8_t keyer;        // 0 straight key, 1 iambic A, 2 iambic B (dit on the tip, dah on the ring)
    uint8_t cw_wpm;       // the keyer's speed, words per minute
    uint8_t tx_audio;     // 0 the PC's audio for CAT (while the PC plays) and the data modes, 1 always the
                          // microphone, 2 always the PC's audio
    uint8_t mic_gain_db;  // the microphone's gain before the limiter
    uint16_t cw_hang_ms;  // semi break-in: the transmitter stays on this long after the last element
    uint8_t sidetone;     // the sidetone, percent of the volume
    uint8_t pad2;
    char cw_mem[4][40];   // CW memories (tx.h: # is the callsign), not terminated when full
    // transmitter, version 1.0 (milestone M3)
    uint8_t monitor;      // the own signal from the tap in the headphones while transmitting, percent of the volume
                          // (0: off; CW keeps its sidetone)
    uint8_t comp_db;      // the speech compressor: quiet speech up to this many dB louder (0: off)
    int8_t eq_db[3];      // the transmit equaliser: shelf at 250 Hz, peak at 1.2 kHz, shelf at 2.5 kHz [dB]
    uint8_t vox;          // 1: speech at the microphone keys the transmitter (SSB, AM, FM)
    uint8_t vox_db;       // the microphone's level that keys it [dB below full scale]
    uint8_t anti_vox_db;  // the loudspeaker's own sound must not key it: the level rises with the receiver's audio
                          // to that audio's level minus this many dB (0: no anti-VOX)
    uint16_t vox_hang_ms; // the transmitter stays on this long after the speech
    osw_memch mem[OSW_MEMS];   // the memory channels (src/app/mem.h)
    uint8_t wspr_dbm;     // the WSPR beacon (src/app/beacon.h): the power it sends and reports [dBm, 0 to 60 ending
                          // in 0, 3 or 7]
    uint8_t wspr_pct;     // ... and the share of the two-minute slots it sends in [%]
    uint16_t ft8_dw;      // FT8 in the radio (src/app/ft8tx.h): its power [0.1 W] ...
    uint16_t ft8_hz;      // ... the audio frequency of its lowest tone above the dial [Hz] ...
    uint8_t ft8_auto;     // ... and 1: it answers the other station's messages by itself
    uint8_t usb_card;     // the sound card as the PC sees it (uac.h, UAC_CARD_*): 0 the firmware's default
    uint8_t board;        // the board this is (boards.h, osw_board_id); 0: not chosen yet, and nothing transmits
    uint8_t pad3[3];
    uint16_t sstv_dw;     // SSTV: its power [0.1 W], ...
    uint8_t sstv_mode;    // ... the mode it sends in (sstv.h, sstv_id), ...
    uint8_t sstv_keep;    // ... and 1: every picture received is kept
    uint8_t follow;       // 1: the calibration of the polar transmitter follows the antenna (src/app/txfollow.h)
    uint8_t cb_knob;      // on 11 m the knob steps through 1: the CB channels, 0: the frequency as everywhere
    uint8_t knob_quiet;   // 1: the knob does nothing while the display is touched, and just after (app.c)
} osw_settings;

typedef struct {
    set_header h;
    int32_t xtal_ppb;      // crystal of the Si5351: f = 25 MHz x (1 + ppb / 1e9)
    int32_t touch[6];      // raw to screen: x = (t0 rx + t1 ry + t2) / 65536, y = (t3 rx + t4 ry + t5) / 65536
    uint8_t touch_valid;
    uint8_t pad[3];
    float rx_iq_gain[OSW_BANK_COUNT];
    float rx_iq_phase[OSW_BANK_COUNT];
    float fwd_gain[OSW_BANK_COUNT];   // power reading per band, 1 = as coupler25.py computed
    float fwd_zero_v, ref_zero_v;     // detector offsets at the ADC
    float ads_gain[4], ads_offset[4];
    float smeter_offset_db;           // the receive level, all bands [dB] (a preamplifier, say) ...
    float venv_gain;
    float smeter_db[OSW_BANK_COUNT];  // ... and per band, from rx smcal: full scale at rx.h's RX_DBM_FS + both
    // the polar transmitter per band, from cal polar through the measurement tap (txcal.h)
    uint8_t pd_valid[OSW_BANK_COUNT];
    int16_t si_lat[OSW_BANK_COUNT];   // PIO cycles from a frame's START until the Si5351 takes it; 0: the default
    float pd_vtop[OSW_BANK_COUNT];    // the table's highest V_ENV, of V_ENV for the rated power
    float pd_mag[OSW_BANK_COUNT][CAL_PD_N];   // the stage's output |c| at V = vtop k / (CAL_PD_N - 1), of the
                                              // amplitude at the rated power: c(vtop) = vtop
    float pd_ph[OSW_BANK_COUNT][CAL_PD_N];    // its phase arg c [rad], 0 at vtop
    uint8_t rx_cal[OSW_BANK_COUNT];   // CAL_RX_*: the receiver's calibrations this band has had (the self-test's list)
    uint8_t board;                    // the board it was measured on (boards.h); 0: before the firmware knew more than
                                      // the 25 W board
} osw_cal;

#define CAL_RX_IQ 1u   // the I/Q balance: rx iqcal apply, rx iq, cal iqtap
#define CAL_RX_SM 2u   // the S-meter: rx smcal, cal smtap

void settings_default(osw_settings *s);   // with the powers of the board in use
void cal_default(osw_cal *c);

void settings_powers(osw_settings *s, const osw_board *b);   // the default powers of a board
void settings_fit(osw_settings *s, const osw_board *b);      // no power above what the board gives
bool settings_call(const osw_settings *s);                   // there is a callsign: set, and not N0CALL

// Fill in the header and the CRC of a block.
void set_seal(void *blob, uint32_t magic, uint16_t version, size_t size, uint32_t seq);

// Is a stored block valid (magic, size, CRC)? avail: bytes readable at blob.
bool set_valid(const void *blob, size_t avail, uint32_t magic);

// Load a stored block over dst, which holds the defaults: fields the stored version lacks keep them.
// false (dst unchanged) if the block is not valid.
bool set_load(void *dst, size_t dst_size, const void *stored, size_t avail, uint32_t magic);

// The newer valid one of two stored copies: 0 = a, 1 = b, -1 = neither.
int set_pick(const void *a, const void *b, size_t avail, uint32_t magic);

// The crystal frequency the calibration gives.
double cal_xtal_hz(const osw_cal *c);
