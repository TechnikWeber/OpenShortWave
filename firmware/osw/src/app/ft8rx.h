// FT8 and FT4 reception in the radio, with the protocols of ft8_lib (lib/ft8_lib). The receiver's audio (15.625 kHz,
// before the volume) is resampled to 6.4 kHz, where two symbols of 0.16 s are 2048 samples: the FFT of src/dsp then
// gives bins of 3.125 Hz, two a tone, as ft8_lib's waterfall wants them (FT4: 10.67 kHz, two symbols of 48 ms in 1024
// samples, bins of 10.4 Hz, two a tone of its 20.8 Hz; slots of 7.5 s, the search 6.58 s into them). Every 0.16 s, in step with the UTC slots of 15 s,
// one complex FFT takes the last two symbols (frame B) and those of 80 ms before (frame A): two time steps a symbol,
// so that every signal has a step whose spectrum its symbol fills (with one step a symbol, a signal whose symbols
// fall between the steps shows two symbols in every spectrum, and is lost however strong it is). The waterfall keeps
// 200 to 3000 Hz in 4 bits a bin: the level against the spectrum's noise, in steps of 2 dB where weak signals are
// decided, wider above, up to 49 dB over it (with 8 bits it would need 167 kB; they would gain about 0.1 dB, the PC
// tests' study ft8wf). At 14.24 s into the slot the search
// (ft8_lib's, on these values) looks for the Costas arrays, a few milliseconds a call of ft8rx_poll, and the
// candidates are decoded one after the other by ft8_lib, while the next slot begins (its first blocks overwrite only
// blocks the decoding no longer needs).
//
// The memory comes from the caller: the FT8 screen gives the part of gk_pool that its waterfall leaves free
// (FT8RX_MEM, about 125 kB). ft8_lib's LDPC decoder would put 4.4 kB on core 0's stack of 4 kB: bp_decode here keeps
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
#define FT8RX_F_MAX 3000       // DIGU passes 100 to 3100 Hz
#define FT8RX_WF_BINS (FT8RX_F_MAX * 4 / 25 + 1 - FT8RX_F_MIN * 4 / 25)   // bins of 6.25 Hz, the tones
#define FT8RX_ROW_BYTES ((FT8RX_WF_BINS + 1) / 2)   // a row of the waterfall: two bins a byte
#define FT8RX_BLOCKS 93        // blocks of a slot: 15 s over 0.16 s
#define FT8RX_DECODE_AT 89     // blocks in when the search begins (14.24 s)
#define FT8RX_CAND 120         // candidates a slot at most
#define FT8RX_MSGS 40          // messages a slot at most
#define FT8RX_HASHES 128       // callsigns kept for the hashed ones of nonstandard messages
#define FT8RX_TEXT 36          // a message's text with its end (ft8_lib: 35)
#define FT8RX_RING 4096        // the 6.4 kHz samples kept (0.64 s)
#define FT8RX_RS_TAPS 64       // the resampler: taps, and phases between two input samples
#define FT8RX_RS_PHASES 16
#define FT8RX_FT8 0            // the protocols of ft8rx_start
#define FT8RX_FT4 1

typedef struct {
    char text[FT8RX_TEXT];   // "CQ Q1ABC JO62"
    float hz;                // the lowest tone above the dial [Hz]
    int16_t dt_cs;           // the start against 0.5 s into the slot [10 ms]
    int8_t snr_db;           // in 2500 Hz, as WSJT-X gives it
    uint8_t score;           // the candidate's sync score, at most 255
} ft8rx_msg;

// the memory ft8rx_start needs: the waterfall (blocks x two time steps x two sub-bins), the ring, the FFT, the
// resampler, bp_decode's messages (also the scratch of the spectra and the search), a candidate's symbols, the
// candidates, the messages, the callsigns, and what aligning the parts may take
#define FT8RX_MEM                                                                                                    \
    ((size_t)FT8RX_BLOCKS * 4u * FT8RX_ROW_BYTES + 2u * FT8RX_RING + 8u * FT8RX_NFFT +                                \
     4u * (FT8RX_RS_PHASES + 1u) * FT8RX_RS_TAPS + 4u * (174u * 3u + 83u * 7u) + 8u * 79u + 8u * FT8RX_CAND +       \
     2u * sizeof(ft8rx_msg) * FT8RX_MSGS + 6u * FT8RX_MSGS + 16u * FT8RX_HASHES + 8u * 16u)

typedef enum { FT8RX_OFF = 0, FT8RX_WAIT, FT8RX_COLLECT } ft8rx_phase;

typedef struct {
    ft8rx_phase phase;   // WAIT: no clock, or the slot began before the start
    bool decoding;       // the last slot is being searched or its candidates decoded
    int64_t slot;        // the slot under way (UTC / 15 s)
    int blocks;          // its blocks so far
    int cands, tried;    // the decoded slot's candidates, and how many are done
    int64_t last_slot;   // the slot of ft8rx_msgs (-1: none yet)
    int n;               // its messages
    uint32_t slots;      // slots decoded since the start: changes when ft8rx_msgs does
    uint32_t spectra;    // spectra since the start
    uint32_t late;       // blocks lost: the loop came too late for the audio
    uint32_t skipped;    // candidates the next slot had overwritten before their turn
    uint32_t tx_slots;   // slots left out: the radio transmitted in them (the receiver rests), the list stays
    uint8_t proto;       // FT8RX_FT8, FT8RX_FT4
} ft8rx_status;

void ft8rx_init(void);
// NULL when it runs (proto: FT8RX_FT8, FT8RX_FT4); the memory is its own until ft8rx_stop
const char *ft8rx_start(void *mem, size_t len, int proto);
void ft8rx_stop(void);
#ifdef FT8RX_WF8
// the PC's tests, while the decoder is stopped: the waterfall with 8 bits a bin (0.5 dB steps, as ft8_lib keeps it)
// instead of 4; it needs FT8RX_WF8_MORE bytes more than FT8RX_MEM
void ft8rx_test_wf8(bool on);
#define FT8RX_WF8_MORE ((size_t)FT8RX_BLOCKS * 4u * (FT8RX_WF_BINS - FT8RX_ROW_BYTES))
#endif
bool ft8rx_running(void);
int ft8rx_proto(void);          // the protocol of the last ft8rx_start
const char *ft8rx_name(void);   // "FT8", "FT4"
int ft8rx_slot_ms(void);        // 15000, 7500
void ft8rx_poll(void);   // core 0's loop (app_poll): the audio, the spectra, the decoding
void ft8rx_get(ft8rx_status *s);
const ft8rx_msg *ft8rx_msgs(int *n, int64_t *slot);   // the last decoded slot's messages, strongest first
// The spectrum of the last block (frame B): the power of the bins of ft8rx_bin_hz from 0 Hz (FT8: FT8RX_BINS of
// FT8RX_BIN_HZ; FT4: 513 of 10.4 Hz), a tone at the receiver's full scale 1.0; `seq` counts the spectra. NULL before
// the first.
const float *ft8rx_power(uint32_t *seq);
float ft8rx_bin_hz(void);
// For the console group "ft8" (ft8tx.c): the decoder's status, and the last slot's messages.
void ft8rx_out_status(out_t *o);
void ft8rx_out_decodes(out_t *o);
