// The WSPR beacon (milestone M5, core 0): in a share of the two-minute slots it sends the station's callsign, the
// first four characters of its locator and its power in WSPR (src/core/wspr.h) on the band's WSPR frequency, from
// second 1 of the even minute for 110.6 s. The callsign and locator are the settings' (set callsign, set locator),
// set wspr_dbm the power it sends and reports, set wspr_pct the share of the slots. Each transmission is a request
// of TXSRC_BEACON, so the protection decides as for any other; the beacon needs UTC (time, from the PC) and stops on
// any refusal but a busy transmitter or a hot transistor, when the operator tunes away or takes over with the PTT.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "console.h"

typedef enum { BCN_OFF = 0, BCN_WAIT, BCN_SEND } bcn_state;

typedef struct {
    bcn_state state;
    const char *band;          // its name ("20m"), NULL when off
    uint32_t dial_hz;          // the WSPR dial
    float audio_hz;            // the middle of the four tones above it
    int dbm;
    int symbol;                // sending: the symbol on the air (tx_beacon_symbol)
    int32_t next_s;            // seconds to the next transmission (the next slot it picks), -1: no UTC, none in 12 h
    uint32_t sent, max;        // transmissions done, and the most (0: until stopped)
    const char *why;           // why it stopped or skipped a slot last, NULL for none
} bcn_status;

void beacon_init(cons *con);   // the console group "wspr"
void beacon_poll(void);        // each pass of core 0's loop
void beacon_get(bcn_status *s);
const char *beacon_start(int band, uint32_t n_max, float audio_hz);   // NULL when it runs, else why not
void beacon_stop(const char *why);
bool beacon_running(void);     // waiting for a slot or sending
