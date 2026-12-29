// The transmitter (milestone M2): the transmit chain (src/dsp/txdsp.h) on core 1 with its sources, the hand-over of
// the Si5351's bus to the phase path, the meters, the CW keyer, the PTT watchdog and the console group "tx".
//
// The protection (src/core/txguard.h) owns the sequence; this module follows its outputs:
//   RELAYS     core 0 switches CLK2 on and hands the Si5351's bus to the PIO; clk2_on then lets the protection go on
//   DRIVE      core 1 starts the chain with D = 0 (the bootstrap of the high side charges), PA_EN_N low
//   ON         the envelope follows the modulation, at most env_peak_v / V_IN, rising over 5 ms
//   RAMPDOWN   D = 0 at once (the PWM's words stop, the low side on); a fast check that tripped did that already
//   DRIVE_OFF  core 1 stops the PWM (both inputs of the half bridge low) and sends the last frame (the PLL back at
//              the carrier); core 0 takes the bus back once the PIO waits, writes PLL B whole and switches CLK2 off
// A release (PTT let go, CAT, tune, tx stop) fades the envelope out over 5 ms first, so the end does not click.
// While the bus is the PIO's, frequency changes wait (app.c) and the Si5351's status is not read.
//
// Sources: the microphone PTT (and a button with PTT) sends the microphone; CAT sends the PC's audio while the PC
// plays into the radio's sound card, otherwise the microphone; the data modes always the PC's audio (settings
// tx_audio: 0 so, 1 always the microphone, 2 always the PC). The key sends CW (straight key or iambic A/B keyer,
// settings keyer and cw_wpm; semi break-in with cw_hang): the first element starts the transmitter, and the RF
// follows the key as much later as the relays and the drive took, so no element is cut; the sidetone follows the key
// at once. PTT or CAT in CW hold the transmitter on and the key keys it. The tuning carrier, and the console's test
// transmissions (`tx tone`, `tx twotone`, `tx carrier`), which need `tx arm` and a console line at least every
// 1.5 s. A transmission keyed by the computer (CAT) ends when the computer has said nothing for a second: no CAT,
// no console line, no audio into the sound card (the PTT watchdog).
//
// CW from text (the CW screen's SEND, the controls' CW memories, the console's cw group): core 0 queues the text,
// core 1 keys it at the keyer's speed when the paddles rest, exactly as a key would (the transmitter starts with the
// first element and stays on through the hang). Letters, digits and . , ? ' ! / ( ) & : ; = + - _ " $ @; # is the
// callsign; <..> runs letters together as a prosign (<AR>, <SK>). A touch of the key or a paddle ends the text.
//
// The receiver rests while the transmitter is on (tx_active): the loudspeaker plays the sidetone only.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "console.h"
#include "gfsk.h"
#include "sstv.h"
#include "txdsp.h"
#include "txguard.h"

#define TX_LEAD 640u         // PWM words the chain stays ahead of the hardware: 1.66 ms
#define TX_FADE_MS 5         // the envelope's rise at the start and fall at a release
#define TX_HANG_MS 500       // CW: the transmitter stays on this long after the last element (settings cw_hang)
#define TX_PC_SILENT_MS 1000 // PTT watchdog
#define TX_CW_MEMS 4         // CW memories (settings cw_mem)
#define TX_CW_QUEUE 256      // characters of text waiting to be keyed

typedef enum { TXA_MIC = 0, TXA_USB, TXA_TONE, TXA_TWOTONE, TXA_VMEM, TXA_WSPR, TXA_DIGI, TXA_SSTV, TXA_COUNT } tx_audio;
typedef enum { TXK_STRAIGHT = 0, TXK_IAMBIC_A, TXK_IAMBIC_B, TXK_COUNT } tx_keyer;

typedef struct {   // the meters (core 1 writes them each millisecond)
    float fwd_w, ref_w, swr;   // forward and reflected power, SWR for the display (0: too little to tell)
    float pep_w;               // the largest forward power of the last 300 ms (of millisecond means)
    float d_peak;              // duty at full envelope now
    float venv_v;              // V_ENV as commanded, rms of the last millisecond
    float alc_db;              // the limiter's gain reduction, largest of the last 300 ms (0 = none)
    float audio_dbfs;          // the audio's peak at the chain's input, last 300 ms
    float mic_dbfs;            // the microphone's level (VOX's, above 300 Hz), receiving too [dBFS]
    float comp_db;             // the compressor's gain now
    bool vox;                  // VOX hears speech
    uint32_t frames, late, clamps, trips, starts;
    bool running;
    txd_kind kind;
} tx_meter;

void tx_init(cons *con);                 // after the settings are loaded; the console group "tx"
// core 1
void tx_feed(txg *g);                    // each ms under hal_lock, before txg_tick: the trips, FWD and REF
void tx_tick(txg *g, uint32_t now);      // each ms under hal_lock, after txg_tick: follow the protection, the jacks
bool tx_work(void);                      // between the ticks, before the receiver: fill the rings; true if it did
float tx_sidetone_next(void);            // the codec: the sidetone's next sample at 15.625 kHz, with the volume
bool tx_sidetone_mode(void);   // a keyed carrier (CW, the tuning carrier): the sidetone, not the monitor
// core 0
void tx_poll(const txg_out *out, txg_state st);   // the Si5351's bus, the requests of the jacks, the watchdog, the log
// The plan of a request (app_tx_request, after the synthesizer has the dial): the carrier and the power.
void tx_publish(uint32_t *f_hz, float *pep_w, txg_source src);
void tx_release(txg_source src);         // end a source's transmission: it fades out over 5 ms, then releases
// The WSPR beacon (beacon.c): its 162 symbols (the caller keeps them while it sends), the audio frequency of tone 0
// above the dial and the power, for its next request (TXSRC_BEACON); any other source's request forgets them.
void tx_beacon_set(const uint8_t *sym, float tone0_hz, float w);
int tx_beacon_symbol(void);              // the symbol on the air (0..161; 162 once all are out), -1 without the beacon
// FT8 and FT4 in the radio (ft8tx.c): the message of its next request (TXSRC_DIGI); any other source's request forgets
// it. GFSK (src/dsp/gfsk.h) with a continuous phase at TONE_AMP, rising over the first eighth of a symbol it sends and
// falling over the last of the message. Symbol 0 begins when hal_ms() reaches t0_ms: a transmission that starts later
// begins inside the message (what would have been on the air before is left out), one that starts earlier is silent
// until then, so the message keeps to the slot whatever the relays and the drive take.
typedef struct {
    const uint8_t *tones;      // the caller keeps them while it sends
    uint16_t n;                // symbols: 79 (FT8), 105 (FT4)
    uint16_t sps;              // samples a symbol at TXD_FS: 2500 (FT8, 0.16 s), 750 (FT4, 48 ms)
    float tone0_hz;            // the audio frequency of tone 0 above the dial
    float step_hz;             // from one tone to the next: 6.25 (FT8), 20.833 (FT4)
    float bt;                  // the Gaussian filter: 2 (FT8), 1 (FT4)
    uint32_t t0_ms;            // hal_ms when symbol 0 begins
    float w;                   // the power [W], below the band's limit
    uint16_t ramp;             // samples of the amplitude's rise and fall at both ends; 0: sps / 8
} tx_digi;
void tx_digi_set(const tx_digi *d);
int tx_digi_symbol(void);                // the symbol on the air (0..n-1, n once all are out), -1 without
// SSTV (sstvtx.c): the picture (SSTV_W x SSTV_H, RGB565), its mode and power for the next request (TXSRC_SSTV); any
// other source's request forgets them. The tones of src/dsp/sstv.h run on in phase at TONE_AMP. The picture must stay as
// it is until the transmitter is back in receive.
void tx_sstv_set(const uint16_t *img, int id, float w);
typedef struct {
    bool on;                   // it is on the air, or its fade is
    bool whole;                // the last one came to its end
    int16_t line;              // under way, -1: the header
    uint32_t ms;               // since its start
} tx_sstv_view;
void tx_sstv_get(tx_sstv_view *v);
// The analyser (ana.c): the power of its next tuning carrier, below the setting's (0: the setting's again); any
// other source's request forgets it.
void tx_tune_power(float w);
void tx_pc_alive(void);                  // the computer said something (CAT, a console line)
bool tx_clk2_ready(void);                // txg_meas.clk2_on
bool tx_bus_free(void);                  // core 0 may use the Si5351's bus (synth, the si commands)
// CW from text: the characters queued (0: none fitted), -1 when the mode is not CW or CW-R.
int tx_cw_send(const char *text);
int tx_cw_mem(int i);                    // settings cw_mem[i]
void tx_cw_abort(void);
int tx_cw_pending(char *buf, size_t n);  // the text not keyed yet (with the character being keyed first)
// either core
bool tx_active(void);                    // not in receive: the receiver rests
bool tx_sidetone(void);                  // CW: the key is down now
void tx_meter_get(tx_meter *m);
void tx_out_status(out_t *o);            // for the console's status

// The self-calibration's own test transmissions (txcal.c), core 0. tx_cal_start: a carrier or the two-tone (700 and
// 1900 Hz, each at half) at w watts PEP at most, with or without the band's predistortion; it needs tx arm, as the
// console's tests, and txcal keeps the heartbeat. tx_cal_set: the carrier's level 0..1 and the Si5351's latency
// [PIO cycles, -1: the plan's], live. tx_cal_reset once the transmitter is back in receive.
typedef struct {
    bool on;                   // the chain puts out RF, its rise done
    txg_state state;
    uint32_t f_hz;             // the carrier
    osw_bank bank;
    txd_kind kind;
    bool follow;               // the calibration follows the antenna in this transmission (txfollow.h)
    bool usb;                  // the two-tone's side
    float vtop;                // V_ENV at full scale now, of V_ENV for the rated power
    int si_lat;                // the latency the chain uses
    float fwd_w, venv_v;       // the meters (venv_v: as commanded)
    float vin, ipa, venv;      // the protection's measurements (ipa: the stage's current, at V_ENV)
} tx_cal_view;

txg_reason tx_cal_start(bool twotone, float w, bool pd);
void tx_cal_stop(void);
void tx_cal_set(float lvl, int si_lat);
void tx_cal_reset(void);
void tx_cal_get(tx_cal_view *v);
