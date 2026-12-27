// The boards the firmware runs on, and everything of its numbers that differs between them. The pins, the channels of
// U203 and U204, the dividers of VIN and V_ENV and the envelope's PWM are the same on all of them (board.h).
//
//   25 W board: OSW v0.3, a GaN stage per band
//   5 W board:  OSW v0.2 and its revisions, three BS170 for all bands
//
// Three inputs of U203 that no board uses for anything else tell them apart, the board ID: P00 on GND is the 25 W
// board; P00, P01 and P15 open (the TCA9555 pulls them up) is the 5 W board; anything else is neither. The wrong table
// is dangerous: both boards reach full power at a V_ENV of about 11 V, so that of the 5 W board would drive the 25 W
// board to 25 W and read a fifth of its current, and that of the 25 W board would allow the BS170 (60 V) mismatches
// they do not survive. So the protection transmits only when the ID, the board chosen in the settings and the table in
// use agree (txg_check).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#include "bands.h"
#include "limits_tab.h"

typedef enum {   // stored in the settings and in the calibration: append only
    BOARD_NONE = 0,
    BOARD_25W = 1,
    BOARD_5W = 2,
    BOARD_COUNT
} osw_board_id;

#define BOARD_PWR_N 6   // power steps of the transmit screen

typedef struct {
    osw_board_id id;
    const char *key;               // as the setting names it: 25w, 5w
    const char *name;              // for the display: "25 W"
    const lim_tab *lim;            // the limits of its stages, with the rated power
    // sensors
    float ipa_a_per_v;             // the PA's current at the INA180A1's output [A/V]
    float ipa_max_a;               // more than this is a fault: latched
    float tap_db[OSW_BANK_COUNT];  // the measurement tap below the antenna line per band, for the receiver and with
                                   // K901's leak [dB]: the receiver's level of the own transmitter (sim/qsd/README.md)
    // the SWR trip
    float ref_floor_v;             // a REF below this never trips: about 1 W into SWR 3 harms nothing [V]
    float tune_off_w;              // a tuning carrier up to this power does not trip on REF: safe into an open line
    float tune_relaxed_w;          // ... and up to this one only beyond every ratio of SWR 3
    // powers [W]
    float tune_max_w, test_max_w;  // the tuning carrier and the console's tests at most
    float ana_w, ana_min_w;        // the analyser's carrier and its least (its most is tune_off_w)
    // settings [0.1 W]
    uint16_t pep_dw, tune_dw, ft8_dw;   // the defaults
    uint8_t wspr_dbm;                   // ... of the WSPR beacon [dBm]
    uint16_t pwr_dw[BOARD_PWR_N];       // the power steps of the transmit screen
    uint16_t knob_dw;                   // a detent of the knob
} osw_board;

// The board whose numbers count now: the 25 W board until board_use says otherwise. Core 0 changes it, and only while
// nothing transmits (app.c, use_board).
extern const osw_board *g_brd;
void board_use(osw_board_id id);              // BOARD_NONE: no change
const osw_board *board_get(osw_board_id id);  // NULL for BOARD_NONE and unknown ones
osw_board_id board_by_key(const char *key);   // "25w", "5w", BOARD_NONE for anything else

// The board ID from the inputs of U203.
osw_board_id board_of_inputs(uint16_t inputs);

static inline float board_rated_w(void) {
    return g_brd->lim->p_rated_w;
}

// A power as the displays write it, in whole watts where it has no tenths: "25", "2.5" [0.1 W].
const char *board_watts(char *buf, int n, int dw);
