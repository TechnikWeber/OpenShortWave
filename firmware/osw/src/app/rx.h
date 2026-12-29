// The receive chain on the codec's I/Q: the spectrum for the display (spectrum and waterfall), the S-meter
// measured in the passband of the filter, and the audio from the DSP of rxdsp.c (filters, AGC, SSB, CW, AM and FM)
// at 15.625 kHz. The ring holds the audio before the volume, as FT8 and the USB sound card want it; the loudspeaker
// takes it times rx_out_gain (volume, mute and the squelch). Noise blanker, noise reduction and notch are steps of
// rxdsp.c and anr.c; the squelch closes only the loudspeaker, so that FT8 and the PC keep hearing the band.
//
// The receive LO sits RX_IF_HZ above the dial, so that the signal heard stays clear of the DC offset and the
// 1/f noise of the detector at the LO itself. The image of the dial, RX_IF_HZ above the LO, is kept out by the I/Q
// correction of the band, which `rx iqcal` measures on a steady carrier (iqcal.h); the spectrum is corrected too.
//
// While transmitting, K901 hangs the receiver on the measurement tap, 79 to 90 dB below the antenna line (tap_db in
// boards.c): it hears the own transmitter there. The platform hands those samples to rx_iq_tx instead of rx_iq: they
// feed the measurement of g_tapm (the self-calibration, txcal.h), and run through the whole receiver only when
// something listens (rx_tx_listen: the monitor, an I/Q measurement, a calibration); its AGC, S-meter and squelch then
// get their state of before the transmission back once it ends.
//
// Threads: rx_iq runs where the samples arrive (core 1 on the board, the simulator's loop on the PC); the display
// reads the last spectrum line when `lines` has advanced, the audio output the ring after `audio_w`.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "console.h"
#include "iqcal.h"
#include "radio.h"
#include "rxdsp.h"
#include "spectrum.h"
#include "tapm.h"

typedef enum { AGC_OFF = 0, AGC_FAST, AGC_MID, AGC_SLOW, AGC_COUNT } rx_agc;
typedef enum { RX_IQC_IDLE, RX_IQC_RUN, RX_IQC_DONE, RX_IQC_LOST } rx_iqc_state;

#define RX_S9_DBM (-73.0f)       // S9 on HF; 6 dB per S unit below it
// The antenna level that reaches the codec's full scale in the middle of each bank's band, as designed [dBm]: the
// detector and its amplifiers (R403-R410 470 ohm and 47 k) behind the band-pass and the low-pass (sim/qsd/README.md)
#define RX_DBM_FS {-28.1f, -27.7f, -26.9f, -25.2f}
#define RX_IF_HZ 12000            // the receive LO above the dial [Hz]
#define RX_AGC_THR_DBM (-95.0f)   // the AGC's threshold: weaker peaks are not lifted further
#define RX_AUDIO_N 4096           // audio ring: 0.26 s at 15.625 kHz
#define RX_ZOOM_N 1024            // ring of the decimated I/Q: 65 ms
#define RX_IQC_MIN_HZ 1500        // the I/Q measurement's carrier: this far from the receive LO at least ...
#define RX_IQC_MAX_HZ 40000       // ... and at most (the codec's filter)
#define RX_AUDIO_FS RXD_FS
#define RX_SSTV_W 2700            // the filter's least width while the SSTV decoder runs [Hz]

typedef struct {
    spectrum_t spec;
    uint32_t spec_lo_hz;       // the receive LO of the last spectrum line
    float dbm_fs;              // the antenna level that reaches full scale [dBm]: rx_dbm_fs of the band and extra_db
    float extra_db;            // what the bank's filters lose at the receive frequency over the middle of its band
                               // [dB] (bands_rx_extra_db): up to 10.9 dB between the bands
    float s_dbm;               // S-meter: the power in the passband [dBm], quick up, slow down
    float s_peak;              // its peak, held for 1.5 s
    float pass_dbm;            // the passband's power in the last spectrum line [dBm], as measured (the scan)
    uint32_t t_peak;
    uint32_t lines;            // spectrum lines so far
    uint16_t width_hz[MODE_COUNT];   // filter width per mode
    rx_agc agc;
    uint8_t nr;                // noise reduction: 0 (off) to 3
    bool nb, anf;              // noise blanker, automatic notch
    bool sstv;                 // the SSTV decoder runs: no noise reduction and no notch, which would take its tones
                               // away, and SSB at least RX_SSTV_W wide, whatever is set
    bool sam;                  // AM through the synchronous detector
    uint8_t vol;               // volume 0..100: the audio x (vol / 100)^2
    bool mute;
    int16_t sql_dbm;           // squelch: the S-meter level that opens the loudspeaker [dBm]; 0: off
    bool sql_open;
    uint32_t t_sql, t_sql_ok;  // the squelch's last change, and when the level was last above it
    int16_t pitch_hz;          // CW: the tone of a signal on the dial
    rxdsp_t dsp;
    float audio[RX_AUDIO_N];   // the audio before the volume, a ring: sample i at i & (RX_AUDIO_N - 1)
    uint32_t audio_w;          // audio samples written so far
    float af_ms;               // its mean square over about 50 ms (VOX's anti-VOX)
    volatile bool hush;        // the loudspeaker silent: a voice memory is being recorded
    cpx zoom[RX_ZOOM_N];       // the decimated I/Q around the middle of the passband (rxd_set_tap)
    uint32_t zoom_w;
    iqcal_t iqc;               // the I/Q measurement: core 0 starts it, rx_iq runs it
    volatile uint8_t iqc_state;   // rx_iqc_state
    uint32_t iqc_lo, iqc_f;    // the receive LO it runs at, the carrier [Hz]
    int8_t iqc_bank;
    // while transmitting
    volatile uint8_t tx_listen;   // RX_LISTEN_*: who wants the whole receiver on the tap
    bool in_tx;                // the receiver ran on the tap: its state of before comes back at the end
    struct {
        float agc_peak, agc_gain, s_dbm, s_peak;
        int agc_hang;
        bool sql_open;
    } saved;
} rx_t;

#define RX_LISTEN_MONITOR 1u   // set monitor
#define RX_LISTEN_CAL 2u       // a calibration through the tap
#define RX_LISTEN_VIEW 4u      // the spectrum of the own signal (the transmit screen's monitor)

extern rx_t g_rx;
extern tapm_t g_tapm;          // measurements on the receiver's I/Q, in receive and through the tap

void rx_init(void);                                   // and the console group "rx"
// The CW decoder (cwdec.h) on the receiver's audio in CW and CW-R, while receiving: core 0 feeds it from the audio
// ring (app_poll); the screens and rx cw read its text.
void rx_cw_poll(void);
void rx_cw_text(char *buf, int n);   // the last n - 1 characters
uint32_t rx_cw_count(void);          // characters decoded so far
float rx_cw_wpm(void);
float rx_cw_snr_db(void);
bool rx_cw_tone(void);   // the decoder hears the tone now
void rx_iq(const cpx *iq, int n, uint32_t lo_hz);     // codec samples, the receive LO at lo_hz
// The same while transmitting: the measurement tap. behind: the samples the codec has already taken after these.
void rx_iq_tx(const cpx *iq, int n, uint32_t lo_hz, int behind);
bool rx_tx_listening(void);                           // the whole receiver runs on the tap now
float rx_monitor_gain(void);                          // the monitor's gain for the headphones (0: off)

// The passband of mode m with its filter width, from the receive frequency [Hz]; lo < hi.
void rx_passband(osw_mode m, int32_t *lo_hz, int32_t *hi_hz);

const char *rx_agc_name(rx_agc a);                   // "off", "fast", "mid", "slow"
void rx_s_text(float dbm, char *buf, size_t n);      // "S7", "S9+10"

// The filter widths offered for a mode, narrow to wide; and a step through them, dir > 0 wider: with wrap, after the
// widest comes the narrowest (the key action filter_next), without, the ends hold (the knob).
const uint16_t *rx_filter_widths(osw_mode m, int *n);
void rx_filter_step(int dir, bool wrap);
void rx_agc_next(void);
void rx_set_vol(int vol);   // 0..100
float rx_out_gain(void);    // for the loudspeaker: (vol / 100)^2, 0 when muted, ramped by the squelch (20 ms)
float rx_af_db(void);       // the receiver's audio at the loudspeaker, rms of about 50 ms [dB of full scale]
void rx_sql_next(void);     // the squelch's steps for the display: off, S1, S3, S5, S7, S9
#define RX_SQL_MIN (-140)
#define RX_SQL_MAX (-20)

// The I/Q measurement on a steady carrier at f_hz, RX_IQC_MIN_HZ to RX_IQC_MAX_HZ from the receive LO (false if
// not): core 0 starts it, rx_iq runs it on the next IQC_BLOCKS blocks; it is lost if the receive LO moves. The
// result comes with the image under the correction the band uses now.
bool rx_iqcal_start(uint32_t f_hz);
rx_iqc_state rx_iqcal_state(void);
bool rx_iqcal_result(iqcal_result *r);   // false unless done
// The antenna level that reaches full scale on a bank in the middle of its band [dBm]: as designed (RX_DBM_FS; 20 m
// for OSW_BANK_NONE), and with the calibration (rx smcal, cal smtap). Away from there the receiver adds
// bands_rx_extra_db (g_rx.dbm_fs).
float rx_design_dbm_fs(int bank);
float rx_dbm_fs(int bank);

// The strongest carrier RX_IQC_MIN_HZ to RX_IQC_MAX_HZ from the LO in the last spectrum line, 20 dB above the
// average there [Hz, dBFS]; false without one.
bool rx_strongest(uint32_t *f_hz, float *dbfs);

static inline float rx_audio_at(uint32_t i) {
    return g_rx.audio[i & (RX_AUDIO_N - 1)];
}
