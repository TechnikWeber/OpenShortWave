// The memory channels and the scan (core 0).
//
// OSW_MEMS channels in the settings (set save keeps them), each a frequency and a mode. The scan steps through the
// channels that are set (mem scan), or through the band of the dial (mem scan band) in steps of the mode: 1 kHz in
// SSB and the data modes, 500 Hz in CW, 5 kHz in AM and 10 kHz in FM; on 11 m through the CB channels, where the knob
// does so too (set cb_knob). It measures each frequency for two spectrum lines after the tuning (about 130 ms) and
// stops on a signal: above the squelch when the squelch is set, else above S5 (-97 dBm in the passband). It goes on
// once the signal has been gone for 3 s. Tuning by hand, a transmission or mem stop ends it.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "console.h"

#define SCAN_S5_DBM -97.0f    // the stop's level without the squelch
#define SCAN_HOLD_MS 3000u    // it goes on this long after the signal has gone
#define SCAN_LINES 2          // spectrum lines measured at each frequency

typedef enum { SCAN_OFF = 0, SCAN_MEM, SCAN_BAND } scan_kind;

typedef struct {
    scan_kind kind;
    bool hold;          // stopped on a signal
    int ch;             // the channel (SCAN_MEM), -1 none
    uint32_t hz;        // the frequency it measures
    uint32_t steps;     // frequencies measured so far
} scan_view;

void mem_init(cons *con);   // the console group "mem"
void mem_poll(void);        // from app_poll

bool mem_used(int i);
bool mem_get(int i, uint32_t *hz, int *mode);
int mem_find(uint32_t hz, int mode);       // the channel with this frequency and mode, -1 none
const char *mem_store(int i);              // the dial's frequency and mode into channel i (0..OSW_MEMS-1)
const char *mem_recall(int i);
void mem_clear(int i);

const char *scan_start(scan_kind k);       // NULL: started; otherwise why not
void scan_stop(void);
void scan_get(scan_view *v);
