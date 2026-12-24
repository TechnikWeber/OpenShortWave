// The QSO log (milestone M4, core 0): the QSOs FT8 in the radio completes (ft8tx.c), in 32 kB of flash above the
// settings (hal_qlog), 32 bytes each in the order they came: 1024 QSOs, and when it is full the oldest 128 go to make
// room. A QSO is written once the transmitter is back in receive (a write parks core 1 for about a millisecond), and
// survives a power cut; a record cut short by one is left out. The console group "qso" ("log" is the event log's):
// list (the newest first), adif (for a logbook program on the PC), clear.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "console.h"
#include "hal.h"

#define QLOG_N (int)(HAL_QLOG_SIZE / sizeof(qlog_rec))
#define QLOG_NO_RST (-128)   // no report

enum { QLOG_FT8 = 0, QLOG_FT4 };

typedef struct {
    uint16_t magic;              // written, and the parity of the log's round; 0xFFFF: free
    uint8_t mode;                // QLOG_FT8, QLOG_FT4
    uint8_t pwr_w;               // the power sent [W]
    uint32_t t_on;               // the QSO's first message [UTC, s since 1970]
    uint32_t f_hz;               // the transmit frequency: the dial and the audio frequency
    int8_t rst_sent, rst_rcvd;   // the reports [dB], QLOG_NO_RST: none
    char grid[4];                // their locator, not terminated; zeros when not known
    char call[12];               // their callsign, zero-padded
    uint16_t crc;                // the CRC-32 of the bytes before it, its low half
} qlog_rec;
_Static_assert(sizeof(qlog_rec) == 32, "a QSO in 32 bytes");

void qlog_init(cons *con);       // reads the log; the console group "qso"
void qlog_poll(void);            // each pass of core 0's loop: writes a QSO that waits for the receiver
bool qlog_add(const qlog_rec *r);   // false: too many wait already (a QSO a minute is FT8's pace)
int qlog_count(void);            // the QSOs in the log, those waiting included
bool qlog_get(int i, qlog_rec *r);  // 0 the newest; false past the oldest
bool qlog_clear(void);           // false while the transmitter runs
