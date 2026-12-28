// SSTV reception in the radio: the receiver's audio (15.625 kHz, before the volume) into the decoder of src/dsp/sstv.c.
// It runs while the SSTV screen is shown, which gives the picture's memory and the decoder's (gk_pool). A header starts
// a picture by itself; without one, the operator names the mode and starts by hand. Meanwhile noise reduction and the
// automatic notch are off and the SSB filter is at least 2.7 kHz wide (g_rx.sstv), and a turn of the dial is taken out
// of the tones at once, so tuning does not disturb a picture. The picture is g_pic (pics.h); one that came to its end,
// or half of its lines at least, is kept by itself (set sstv_keep). The console: sstvcmd.c.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "sstv.h"

typedef struct {
    bool on;               // the decoder runs
    uint8_t state;         // sstv_state
    int8_t id;             // the mode of the picture (sstv_id), -1: none yet
    bool by_hand;          // it was started without its header
    bool stopped;          // it ended by STOP, by a transmission or by another frequency
    uint16_t line, lines;  // drawn so far, of so many
    uint16_t left_s;       // until its end
    uint32_t pictures;     // begun since the screen is shown
    const char *other;     // a header came for a mode that is not here: its name, else NULL
    float off_hz;          // the signal lies so much too high in the audio
    float ppm;             // the sender's clock against ours
    float snr_db;
    int64_t utc_ms;        // when the picture began, -1: the clock was not set
    uint32_t dial_hz;      // and where
} sstvrx_status;

void sstvrx_init(void);
// NULL when it runs; img: SSTV_W x SSTV_H pixels, mem: sizeof(sstv_rx) bytes, 8-byte aligned, its own until
// sstvrx_stop
const char *sstvrx_start(uint16_t *img, void *mem, size_t len);
void sstvrx_stop(void);
void sstvrx_poll(void);        // core 0's loop (app_poll)
void sstvrx_get(sstvrx_status *s);
const char *sstvrx_hand(int id);   // start by hand in this mode; NULL, or why not
void sstvrx_end(void);         // end the picture under way; it stays as it is
const sstv_rx *sstvrx_dsp(void);   // the decoder, for the screen's spectrum; NULL while it does not run
const char *sstvrx_state_name(const sstvrx_status *s);
// The dial to the band's image centre of activity, in its sideband; NULL, or why not
const char *sstvrx_not_kept(void);   // why the last picture was not kept by itself, NULL
const char *sstvrx_tune(void);
