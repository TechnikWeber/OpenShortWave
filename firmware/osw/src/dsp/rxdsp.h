// The receive chain from the codec's I/Q to audio, the same on core 1 and on the PC:
//
//   I/Q at 93.75 kHz -> DC removal and I/Q correction -> noise blanker -> mixer: the centre of the passband to 0 Hz
//   -> lowpass and decimation by 6 to 15.625 kHz -> channel filter: a lowpass of half the passband
//   -> AGC with a look-ahead of 4 ms -> demodulation -> noise reduction and notch (anr.c) -> audio at 15.625 kHz
//
// The noise blanker works on the whole band before any narrow filter, which would stretch a pulse: a sample whose
// power is 13 dB over the band's average (10 ms, the pulses left out) blanks itself, the 12 samples before it
// (a delay of 16 samples gives that look-ahead) and the 20 after: 0.35 ms per pulse.
//
// Demodulation: SSB shifts the passband back and takes the real part; CW the same with the tone (pitch) of a
// carrier on the dial; AM takes the envelope, FM the change of phase. AM with the synchronous detector (sam) locks a
// PLL to the carrier (30 Hz, damped 0.7; it follows the carrier up to 300 Hz from the dial) and takes the part in
// phase with it: when fading takes the carrier down more than the sidebands, the envelope folds over and distorts,
// the part in phase does not. The passband [lo, hi] is given from the
// receive frequency: USB 300..3000 Hz, LSB -3000..-300 Hz, CW -250..250 Hz around the signal heard.
//
// Levels: full scale is 1 at the input. With the AGC off and a gain of 0 dB, a complex tone of amplitude A gives
// an audio tone of amplitude A (SSB, CW); AM gives m A for a modulation depth m; FM gives 0.25 at 2.5 kHz deviation.
// The AGC holds the envelope at RXD_TARGET (-12 dBFS).
//
// Cost: direct FIR filters, the channel filter up to 511 taps; to be measured on the RP2350 in milestone M1
// (CMSIS-DSP or a fast convolution if it is too slow).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "anr.h"
#include "fft.h"

#define RXD_IN_FS 93750.0f
#define RXD_DEC 6
#define RXD_FS (RXD_IN_FS / RXD_DEC)   // 15625 Hz: filters, AGC, demodulators and audio
#define RXD_DEC_TAPS 133
#define RXD_CH_TAPS_MAX 511
#define RXD_AGC_DELAY 64                // the look-ahead of the AGC: 4.1 ms
#define RXD_TARGET 0.25f                // -12 dBFS
#define RXD_NB_D 16                     // the noise blanker's delay: its look-ahead

typedef enum { RXD_SSB, RXD_CW, RXD_AM, RXD_FM } rxd_kind;
typedef enum { RXD_AGC_OFF, RXD_AGC_FAST, RXD_AGC_MID, RXD_AGC_SLOW } rxd_agc;

typedef struct {
    rxd_kind kind;
    float lo_hz, hi_hz;    // the passband from the receive frequency [Hz]
    float pitch_hz;        // CW: the tone of a carrier on the dial [Hz]; negative for the other side (CWR)
    float offset_hz;       // the receive frequency from the LO, the codec's 0 Hz [Hz]
    float iq_gain;         // I/Q correction: Q is multiplied by iq_gain ...
    float iq_phase_deg;    // ... and turned back by the phase it leads I by [degrees]
    rxd_agc agc;
    float agc_max_db;      // the AGC's largest gain [dB]; weaker signals stay linear below the target
    float gain_db;         // the gain with the AGC off [dB]
    uint8_t nr;            // noise reduction 0 (off) to 3
    bool nb;               // noise blanker
    bool anf;              // automatic notch (not in CW)
    bool sam;              // AM: the synchronous detector
} rxd_config;

typedef struct {
    rxd_config cfg;
    bool have_cfg;
    float dc_i, dc_q;
    float qa, qb;                      // Q' = qa Q + qb I
    cpx nco, nco_rot;                  // the mixer
    int nco_n;
    float dec_h[RXD_DEC_TAPS];
    cpx dec_buf[2 * RXD_DEC_TAPS];
    int dec_pos, dec_ph;
    float ch_h[RXD_CH_TAPS_MAX];
    int ch_n;
    cpx ch_buf[2 * RXD_CH_TAPS_MAX];
    int ch_pos;
    cpx agc_dl[RXD_AGC_DELAY];
    int agc_pos;
    float agc_peak, agc_gain, agc_att, agc_dec;
    float agc_lowest;                  // the envelope below which the gain stays at its largest
    float man_gain;                    // the gain with the AGC off
    int agc_hang, agc_hang_n;
    cpx bfo, bfo_rot;                  // back from 0 Hz to the passband, or to the tone of CW
    int bfo_n;
    cpx fm_prev;
    float am_dc;                       // the carrier of AM
    cpx sam_nco;                       // the synchronous detector's PLL: its oscillator e^(j phase) ...
    float sam_w;                       // ... and its frequency [rad a sample]
    float sam_q2, sam_p2;              // the average power in quadrature with the carrier, and of all
    float hp_x, hp_y;                  // DC blocker of the audio
    cpx nb_dl[RXD_NB_D];               // the noise blanker: its delay line ...
    int nb_pos;
    float nb_avg;                      // ... the band's average power ...
    uint32_t nb_n, nb_from, nb_to;     // ... the samples in, and the ones to blank
    uint32_t nb_pulses;
    anr_t anr;                         // noise reduction and notch
    cpx *tap;                          // the decimated I/Q, centred on the passband, before the channel filter
    uint32_t *tap_w;
    uint32_t tap_mask;
} rxdsp_t;

void rxd_init(rxdsp_t *d);

// Take a configuration; filters are designed again only when the passband changed.
void rxd_set(rxdsp_t *d, const rxd_config *c);

// Process n codec samples; returns the number of audio samples written (n / 6, give or take one).
// Also hand over the decimated I/Q (15.625 kHz, the middle of the passband at 0 Hz, before the channel filter):
// sample i to ring[i & (n - 1)], n a power of two, *w counting them. For a zoomed spectrum.
void rxd_set_tap(rxdsp_t *d, cpx *ring, int n, uint32_t *w);

int rxd_process(rxdsp_t *d, const cpx *in, int n, float *audio);

// The AGC's gain now [dB] (with the AGC off: the fixed gain).
float rxd_gain_db(const rxdsp_t *d);
float rxd_sam_lock(const rxdsp_t *d);   // 0 to 1: above 0.5 the synchronous detector is locked
float rxd_sam_hz(const rxdsp_t *d);     // the carrier from the dial, as its PLL has it [Hz]

// Pulses the noise blanker has blanked so far.
static inline uint32_t rxd_nb_pulses(const rxdsp_t *d) {
    return d->nb_pulses;
}

// Lowpass by the window method with a Kaiser window: n taps (odd), cutoff fc/fs (-6 dB), DC gain 1.
void rxd_lowpass(float *h, int n, double fc_norm, double atten_db);
// The same in single precision, half the taps (they are symmetric): a fraction of a millisecond, where the double
// arithmetic takes milliseconds on core 1 (it has no double unit). The channel filter of a new width; the taps
// differ from rxd_lowpass's by less than 1e-6.
void rxd_lowpass_f(float *h, int n, double fc_norm, double atten_db);

// Taps a Kaiser lowpass needs for an attenuation and a transition (both as fractions of fs); odd.
int rxd_kaiser_taps(double atten_db, double transition_norm);

// The Kaiser window for an attenuation [dB] at r = -1..1 across it (1 in the middle, 0 at and beyond the ends).
double rxd_kaiser_win(double r, double atten_db);

// The I/Q correction's coefficients: Q' = qa Q + qb I (iq_gain and iq_phase_deg of rxd_config).
void rxd_iq_coeffs(float gain, float phase_deg, float *qa, float *qb);
