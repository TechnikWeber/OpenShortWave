// FT8 reception in the radio, with the protocol of ft8_lib (lib/ft8_lib). The receiver's audio (15.625 kHz, before
// the volume) is resampled to 6.4 kHz, where two symbols of 0.16 s are 2048 samples: the FFT of src/dsp then gives
// bins of 3.125 Hz, two a tone, as ft8_lib's waterfall wants them. Every 0.16 s, in step with the UTC slots of 15 s,
// one complex FFT takes the last two symbols (frame B) and those of 80 ms before (frame A); each bin of 200 to
// 2800 Hz keeps the larger of the two in the slot's waterfall. That needs no more memory than one spectrum a symbol
// and loses less to a signal whose symbols fall between the steps (the tests compare it with one spectrum a symbol
// and with two, which needs twice the waterfall). At 14.24 s into the slot ft8_lib searches the waterfall for the
// Costas arrays, and the candidates are decoded one after the other, a few milliseconds a call of ft8rx_poll, while
// the next slot begins (its first blocks overwrite only blocks the decoding no longer needs).
//
// The memory comes from the caller: the FT8 screen gives the part of gk_pool that its waterfall leaves free
// (FT8RX_MEM, about 121 kB). ft8_lib's LDPC decoder would put 4.4 kB on core 0's stack of 4 kB: bp_decode here keeps
// them in that memory instead (lib/ft8_lib/README.md).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "console.h"

#define FT8RX_FS 6400          // the decoder's sample rate [Hz]
#define FT8RX_BLOCK 1024       // samples a symbol (0.16 s)
#define FT8RX_NFFT 2048        // a spectrum: two symbols
#define FT8RX_BINS 1025        // ft8rx_power's bins, 0 to 3200 Hz
#define FT8RX_BIN_HZ 3.125f
#define FT8RX_F_MIN 200        // the waterfall's range [Hz]
#define FT8RX_F_MAX 2800
#define FT8RX_WF_BINS (FT8RX_F_MAX * 4 / 25 + 1 - FT8RX_F_MIN * 4 / 25)   // bins of 6.25 Hz, the tones
#define FT8RX_BLOCKS 93        // blocks of a slot: 15 s over 0.16 s
#define FT8RX_DECODE_AT 89     // blocks in when the search begins (14.24 s)
#define FT8RX_CAND 120         // candidates a slot at most
#define FT8RX_MSGS 40          // messages a slot at most
#define FT8RX_HASHES 128       // callsigns kept for the hashed ones of nonstandard messages
#define FT8RX_TEXT 36          // a message's text with its end (ft8_lib: 35)
#define FT8RX_RING 4096        // the 6.4 kHz samples kept (0.64 s)
#define FT8RX_RS_TAPS 64       // the resampler: taps, and phases between two input samples
#define FT8RX_RS_PHASES 32

typedef struct {
    char text[FT8RX_TEXT];   // "CQ Q1ABC JO62"
    float hz;                // the lowest tone above the dial [Hz]
    int16_t dt_cs;           // the start against 0.5 s into the slot [10 ms]
    int8_t snr_db;           // in 2500 Hz, as WSJT-X gives it
    uint8_t score;           // the candidate's sync score, at most 255
} ft8rx_msg;

// the memory ft8rx_start needs, with `osr` spectra a symbol in the waterfall (2: only the tests)
#define FT8RX_MEM_OSR(osr)                                                                                           \
    ((size_t)FT8RX_BLOCKS * (osr) * 2u * FT8RX_WF_BINS + 2u * FT8RX_RING + 8u * FT8RX_NFFT +                        \
     4u * (FT8RX_RS_PHASES + 1u) * FT8RX_RS_TAPS + 4u * (174u * 3u + 83u * 7u) + 96u + 8u * FT8RX_CAND +            \
     2u * sizeof(ft8rx_msg) * FT8RX_MSGS + 6u * FT8RX_MSGS + 16u * FT8RX_HASHES + 8u * 16u)
#define FT8RX_MEM FT8RX_MEM_OSR(1)

typedef enum { FT8RX_OFF = 0, FT8RX_WAIT, FT8RX_COLLECT } ft8rx_phase;

typedef struct {
    ft8rx_phase phase;   // WAIT: no clock, or the slot began before the start
    bool decoding;       // the last slot's candidates are being decoded
    int64_t slot;        // the slot under way (UTC / 15 s)
    int blocks;          // its blocks so far
    int cands, tried;    // the decoded slot's candidates, and how many are done
    int64_t last_slot;   // the slot of ft8rx_msgs (-1: none yet)
    int n;               // its messages
    uint32_t slots;      // slots decoded since the start: changes when ft8rx_msgs does
    uint32_t spectra;    // spectra since the start
    uint32_t late;       // blocks lost: the loop came too late for the audio
    uint32_t skipped;    // candidates the next slot had overwritten before their turn
} ft8rx_status;

void ft8rx_init(cons *con);   // the console group `ft8`
const char *ft8rx_start(void *mem, size_t len);   // NULL when it runs; the memory is its own until ft8rx_stop
void ft8rx_stop(void);
bool ft8rx_running(void);
void ft8rx_poll(void);   // core 0's loop (app_poll): the audio, the spectra, the decoding
void ft8rx_get(ft8rx_status *s);
const ft8rx_msg *ft8rx_msgs(int *n, int64_t *slot);   // the last decoded slot's messages, strongest first
// The spectrum of the last block (frame B): the power of the bins of FT8RX_BIN_HZ from 0 Hz (FT8RX_BINS), a tone at
// the receiver's full scale 1.0; `seq` counts the spectra. NULL before the first.
const float *ft8rx_power(uint32_t *seq);

// For the tests: how the waterfall is made from the next ft8rx_start on. MAX (the default): the larger of frames A
// and B; ONE: frame B alone; TWO: both, as two time steps a symbol (FT8RX_MEM_OSR(2)).
typedef enum { FT8RX_V_MAX = 0, FT8RX_V_ONE, FT8RX_V_TWO } ft8rx_variant;
void ft8rx_set_variant(ft8rx_variant v);
