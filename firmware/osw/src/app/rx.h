// The receive chain on the codec's I/Q. Milestone M0: the spectrum for the display (spectrum and waterfall) and
// the S-meter, measured in the passband of the filter. The settings of the receive DSP (filter widths, AGC, noise
// reduction, noise blanker, notch) are kept here already, so that the display and the console show them; the
// demodulators, filters, AGC and noise reduction follow with milestone M1.
//
// Threads: rx_iq runs where the samples arrive (core 1 on the board, the simulator's loop on the PC); the display
// reads the last spectrum line when `lines` has advanced.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "console.h"
#include "radio.h"
#include "spectrum.h"

typedef enum { AGC_OFF = 0, AGC_FAST, AGC_MID, AGC_SLOW, AGC_COUNT } rx_agc;

#define RX_S9_DBM (-73.0f)   // S9 on HF; 6 dB per S unit below it

typedef struct {
    spectrum_t spec;
    uint32_t spec_lo_hz;       // the receive LO of the last spectrum line
    float dbm_fs;              // the antenna level that reaches full scale [dBm]; calibration (later: cal)
    float s_dbm;               // S-meter: the power in the passband [dBm], quick up, slow down
    float s_peak;              // its peak, held for 1.5 s
    uint32_t t_peak;
    uint32_t lines;            // spectrum lines so far
    uint16_t width_hz[MODE_COUNT];   // filter width per mode
    rx_agc agc;
    uint8_t nr;                // noise reduction: 0 (off) to 3
    bool nb, anf;              // noise blanker, automatic notch
} rx_t;

extern rx_t g_rx;

void rx_init(void);                                   // and the console group "rx"
void rx_iq(const cpx *iq, int n, uint32_t lo_hz);     // codec samples, the receive LO at lo_hz

// The passband of mode m with its filter width, from the receive frequency [Hz]; lo < hi.
void rx_passband(osw_mode m, int32_t *lo_hz, int32_t *hi_hz);

const char *rx_agc_name(rx_agc a);                   // "off", "fast", "mid", "slow"
void rx_s_text(float dbm, char *buf, size_t n);      // "S7", "S9+10"
