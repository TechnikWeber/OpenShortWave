// Sending SSTV pictures: 320 x 256 pixels in memory as the tones of src/dsp/sstv.h, by a source of their own in the
// transmit chain (tx.c), through the transmit protection as every transmission, with the power sstv_w of the settings, on
// the transmit frequency and in the sideband of the dial. It needs the callsign, which stands in the picture's top 16
// lines (the SSTV screen puts it there, src/gui/scr_sstv.c), and a tx_timeout longer than the picture: Martin 1 takes
// 115 s. STOP, the PTT, a trip of the protection and leaving the SSTV screen end it early. The console: sstvcmd.c.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "sstv.h"

typedef struct {
    bool busy;             // from the request until the transmitter is back in receive: the picture stays as it is
    bool on;               // it is on the air
    int8_t id;             // its mode (sstv_id), -1: none yet
    int16_t line, lines;   // under way, -1: the header
    uint16_t left_s;       // until its end
    uint32_t sent;         // pictures sent to their end so far
    const char *why;       // why the last one ended early, NULL: it did not
} sstvtx_status;

void sstvtx_init(void);
const char *sstvtx_check(int id);          // NULL: a picture in this mode may be sent now; or why not
const char *sstvtx_start(const uint16_t *img, int id);   // NULL: it is on its way; or why not
void sstvtx_stop(const char *why);         // it fades out
void sstvtx_poll(void);                    // core 0's loop (app_poll)
bool sstvtx_busy(void);
void sstvtx_get(sstvtx_status *s);
float sstvtx_w(void);                      // the power on this band: sstv_w, or the band's limit
