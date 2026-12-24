// FT8 and FT4 in the radio, transmitting (milestone M4, core 0): CQ, the answer to a station and the QSO that follows,
// message by message in the slots the other station leaves free, as the FT8 screen (FT4 the same) and the console's
// ft8 group start them. The decoder (ft8rx.h) must run: the FT8 and the FT4 screen run it, each in its protocol.
//
// The messages are the protocol's standard ones, packed and coded by ft8_lib:
//   CQ       CQ <me> <grid>          the call
//   CALL     <them> <me> <grid>      the answer to their CQ
//   REPORT   <them> <me> -12         how strong they are here (their SNR in 2500 Hz)
//   RREPORT  <them> <me> R-08        their report received, and ours
//   RR73     <them> <me> RR73        both reports received: the QSO is complete and goes into the log (qlog.h)
//   73       <them> <me> 73          the end, after their RR73
// With ft8_auto (the default) each message of theirs to us gets its answer in the next slot: a call to our CQ the
// report, a report R and ours, R and a report RR73, RR73 or RRR 73; a station that repeats itself, ours again. The
// operator may answer any message by hand too (ft8tx_reply: a tap on it), the only way without ft8_auto. A message
// goes out at most five times without an answer (CQ twelve: six minutes), RR73 and 73 once more only if the other
// station repeats its message; then the radio stops. Any refusal but a busy or hot transmitter, the operator's PTT,
// tuning away, the UTC clock lost or the decoder stopped (the FT8 screen left) stop it at once.
//
// A transmission begins 0.5 s into its slot of 15 s with the message's first symbol (tx_digi's t0_ms), so the others
// read a DT of 0. It needs the decodes of the slot before: on the PC they are in at 14.3 s, on the RP2350 later; the
// answer then goes out late, up to 2 s into its slot (the first symbols left out: FT8's code fills in a few), else a
// slot later. The decoder leaves out the slots the radio transmits in (ft8rx.c). FT4, when the decoder runs it: the
// same messages and sequence in slots of 7.5 s, its ramp symbol 0.452 s into the slot (the first Costas array at
// 0.5 s), late answers up to 1 s into the slot.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "console.h"
#include "ft8rx.h"

#define FT8TX_NO_RPT (-99)   // no report yet

typedef enum {
    FT8Q_IDLE = 0,   // nothing to send
    FT8Q_CQ,         // calling CQ
    FT8Q_CALL,       // their CQ answered: waiting for their report
    FT8Q_REPORT,     // our report sent: waiting for R and theirs
    FT8Q_RREPORT,    // R and ours sent: waiting for RR73
    FT8Q_RR73,       // RR73 sent, the QSO logged
    FT8Q_73,         // 73 sent, the QSO logged
    FT8Q_COUNT
} ft8q_step;

typedef struct {
    ft8q_step step;
    bool on_air;               // our message is on the air
    bool auto_seq;             // settings ft8_auto
    char their[12];            // the other station, "" calling CQ
    char grid[5];              // its locator, "" not known
    int report_sent, report_rcvd;   // [dB], FT8TX_NO_RPT: none yet
    char msg[FT8RX_TEXT];      // our message on the air, or the next one
    int parity;                // our slots: 0 even (0 and 30 s past the minute), 1 odd
    int tries, max;            // transmissions of this message so far, and the most
    int tx_hz;                 // the audio frequency of the lowest tone (settings ft8_hz)
    int symbol;                // on the air: the symbol (FT8 0..79, FT4 0..105), else -1
    int next_s;                // seconds to its next transmission, -1: none planned
    uint32_t sent, qsos;       // transmissions and QSOs logged since the radio started
    const char *why;           // why it stopped last, NULL: it did not
    int proto;                 // FT8RX_FT8, FT8RX_FT4: of the QSO, else the decoder's
} ft8tx_status;

void ft8tx_init(cons *con);    // the console group "ft8", the decoder's commands with it
void ft8tx_poll(void);         // each pass of core 0's loop, after ft8rx_poll
const char *ft8tx_cq(void);    // call CQ: NULL, or why not
// Answer a message the decoder found in that slot (its SNR the report we send): a CQ, or a message to our callsign.
const char *ft8tx_reply(const char *text, int snr, int64_t slot);
void ft8tx_stop(const char *why);   // a transmission fades out
bool ft8tx_busy(void);         // calling CQ or in a QSO
void ft8tx_get(ft8tx_status *s);
const char *ft8tx_step_name(ft8q_step s);
// The message our transmitter sends now, NULL when it sends none (the simulator's answering station listens), and
// its protocol (FT8RX_FT8, FT8RX_FT4).
const char *ft8tx_on_air(void);
int ft8tx_proto(void);
