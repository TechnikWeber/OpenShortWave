// WSPR (K1JT's Weak Signal Propagation Reporter), the beacon's message: a callsign, a locator of four characters and
// the power in dBm packed into 50 bits, coded with a convolutional code of constraint length 32 and rate 1/2,
// interleaved by bit reversal and laid over a sync vector: 162 symbols of 4-FSK, 1.4648 Hz apart, each 0.683 s long
// (110.6 s in all, from second 1 of an even minute). Written from the protocol's description, no code taken over;
// the tests check it against the symbols of WSJT's wsprcode for K1ABC FN42 37.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define WSPR_SYMBOLS 162
#define WSPR_SYM_NUM 8192u     // a symbol lasts 8192 / 12000 s, the tones lie 12000 / 8192 Hz apart
#define WSPR_SYM_DEN 12000u
#define WSPR_TONE_HZ (12000.0f / 8192.0f)
#define WSPR_START_MS 1000u    // a transmission starts 1 s into an even UTC minute
#define WSPR_LEN_MS 110592u    // and lasts 162 symbols

typedef enum {
    WSPR_OK = 0,
    WSPR_BAD_CALL,       // not a callsign of 3 to 6 characters with a digit as its second or third
    WSPR_COMPOUND_CALL,  // a prefix or suffix (/): WSPR's messages of type 2 and 3, not supported
    WSPR_BAD_LOC,        // not a locator of 4 (or 6) characters, AA00 to RR99
    WSPR_BAD_DBM,        // not 0 to 60 dBm ending in 0, 3 or 7
} wspr_err;

// The 162 channel symbols (0..3) of call, locator and power. The callsign may be lower case; a locator of six
// characters is sent with its first four.
wspr_err wspr_encode(const char *call, const char *loc, int dbm, uint8_t sym[WSPR_SYMBOLS]);
const char *wspr_err_text(wspr_err e);

// The callsign as WSPR packs it, six characters with the digit third (" K1ABC", "DL4PW "); false if it cannot be.
bool wspr_call6(const char *call, char out[7]);
bool wspr_dbm_ok(int dbm);
// The largest power WSPR can report that does not exceed w by more than 0.1 dB [dBm] (5 W: 37), -1 below 1 mW.
int wspr_dbm_at_most(float w);
float wspr_dbm_w(int dbm);   // the power of dbm [W]
