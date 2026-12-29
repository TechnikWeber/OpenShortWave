// The transmit chain of the polar transmitter, the same on core 1 and on the PC (docs/02-polar-simulation.md, the
// method "S3": null-synchronous updates and the projection of the envelope):
//
//   audio at 15.625 kHz -> SSB: a complex bandpass of the passband (AM: carrier and audio; FM: the phase; CW and the
//   tuning carrier: a carrier shaped by the key) -> limiter with a look-ahead of 2 ms (ALC: never above full scale)
//   -> x5 to 78.125 kHz: the complex envelope z ->
//     phase:    updates of the Si5351's PLL B, every 25 PWM periods (64 us: 15.625 kS/s) or centred on the nulls of
//               the envelope (SSB); each sets the frequency that reaches the phase of z at the next update, in a frame
//               of 6 bytes for the PIO (sipio.h). Every update has its frame, so the PIO's time runs on with the
//               PWM's (AM and the carrier have none: the PLL stays at the carrier).
//     envelope: |z|, or z projected on the phase the Si5351 runs (piecewise linear between the updates), at
//               78.125 kHz -> linear to the PWM (384.6 kHz) -> duty (times d_peak) -> noise-shaped (first order)
//               to the 195 steps of the PWM, with 20 ns of dead time at each edge.
//
// Time: the air time A counts PWM periods (2.6 us, 390 cycles of 150 MHz) from the start. The PWM keeps the 384.6 kHz
// of the hardware design, whose harmonics leave 80 and 40 m free; against the audio's 15.625 kHz (150 MHz / 9600)
// that is 24.6 PWM periods a sample: 64 PWM periods are 13 samples of z exactly, so the chain counts in ticks, 13 a
// PWM period, 64 a sample of z, 320 a sample of audio. The RF of air time A leaves the stage at PWM period A + lag of
// the hardware (txd_lag(): the look-ahead of the scheduler, 72 periods at the uniform rate, and 24 more): the PWM word
// of period n carries the envelope of air time n + env_lead - lag (the converter's filter delays it by env_lead), and
// the frame of an update at A starts si_lat PIO cycles before period A + lag. PWM and PIO start together; every call
// takes one sample of audio and writes 24 or 25 PWM words, and a frame when there is one.
//
// The predistortion (txd_pd, from the self-calibration through the tap): the stage gives c(V) for a supply V (its
// output phasor for a unit drive; ideal c = V). The envelope asks for an output a, so the supply becomes the V with
// |c(V)| = a (AM-AM, the feedthrough's floor included), and the Si5351's phase at each update leaves out arg c(V) (AM-PM;
// the projection then counts it in), as sim/polar/polarsim.py Predistorter does. V and a count in V_ENV and amplitude
// of the rated power: d_rated is the duty of that V_ENV now (over V_IN), d_peak / d_rated the supply at full scale, and
// full scale is worth the output there, |c| of it: at a power below the calibration's too the largest envelope takes
// the whole supply, and is not clipped.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "fft.h"
#include "sipio.h"

#define TXD_FS 15625.0f
#define TXD_PWM_FS (150e6f / 390.0f)       // 384.615 kHz: phase-correct with TOP 194 (board.h ENV_PWM_TOP)
#define TXD_STEPS 195                      // levels of the PWM
#define TXD_TK_PWM 13                      // ticks a PWM period
#define TXD_TK_Z 64                        // ticks a sample of z
#define TXD_TK_BB 320                      // ticks a sample of audio
#define TXD_PWM_MAX 25                     // PWM words a call writes at most
#define TXD_DEAD 3                         // dead time at each edge [cycles of 6.7 ns]: 20 ns
#define TXD_Q_MAX 183                      // highest level: D = 0.94 (limits_tab.h, sup_d_max); the low side 120 ns on
#define TXD_PWM_OFF ((uint32_t)(TXD_STEPS + 1) << 16)   // both transistors off (receive)
#define TXD_PWM_ZERO 0u                    // D = 0: the low side on (V_ENV pulled down, the bootstrap charged)
#define TXD_SSB_MAX 255                    // taps of the sideband filter (odd)
#define TXD_SSB_HALF ((TXD_SSB_MAX + 1) / 2)   // kept: to the middle tap, the rest mirrors them
#define TXD_ALC_LA 32                      // look-ahead of the limiter: 2 ms
#define TXD_L1 5                           // 15.625 -> 78.125 kHz
#define TXD_IP 13                          // taps a phase of that interpolator
#define TXD_ZN 64                          // ring of z at 78.125 kHz
#define TXD_QN 8                           // ring of updates
#define TXD_EN 32                          // ring of the envelope at 78.125 kHz
#define TXD_MIN_INTERVAL 25                // a frame takes 289 PIO cycles: 24.1 PWM periods
#define TXD_PD_N 64                        // points of the predistortion's tables

typedef enum {
    TXD_SSB = 0,   // lo_hz..hi_hz: USB 300..2700, LSB -2700..-300
    TXD_AM,        // carrier at half the peak amplitude, the audio to 3 kHz
    TXD_FM,        // the phase: fm_dev_hz at full scale
    TXD_CARRIER,   // CW and the tuning carrier: the key, with edges of edge_ms
} txd_kind;

typedef struct {
    txd_kind kind;
    float lo_hz, hi_hz;    // SSB passband from the carrier; AM and FM: hi_hz is the audio's bandwidth
    float am_depth;        // 0..1
    float fm_dev_hz;
    float edge_ms;         // CW: rise and fall (raised cosine)
    bool alc;              // the limiter (off: the audio as it comes, clipped at full scale)
    bool project;          // the envelope projected on the phase the Si5351 runs
    bool nullsync;         // updates centred on the envelope's nulls
    float null_thr;        // a null: the envelope below this, of full scale
    int interval;          // PWM periods between updates, >= TXD_MIN_INTERVAL
    int env_lead;          // PWM periods the envelope leads the phase: the converter's filter (10-12 us)
    int si_lat;            // PIO cycles from a frame's START to when the Si5351 takes it
} txd_config;

typedef struct {   // PLL B at the carrier (si5351.h)
    uint32_t p1, p2, p3;
    float k_hz;            // numerator steps (of P2) a hertz at the output: ms 128 c / f_xtal
} txd_si;

typedef struct {   // the stage's characteristic, inverted (txd_pd_build)
    bool on;
    float a_max;              // the largest output the table reaches [of the amplitude at the rated power]
    float v_of_a[TXD_PD_N];   // the supply for output a_max i / (N - 1) [of V_ENV for the rated power]
    float v_max;              // the highest supply of the phase table
    float th_of_v[TXD_PD_N];  // the stage's phase at the supply v_max i / (N - 1) [rad]
} txd_pd;

typedef struct {   // one sample of the record of what the stage gets (txd_record)
    uint16_t v;               // V_ENV asked for [1 / TXD_REF_V of V_ENV for the rated power]
    uint16_t th;              // the phase the Si5351 runs [1 / 65536 turn]
} txd_ref;
#define TXD_REF_V 32768.0f    // V_ENV up to twice that of the rated power

typedef struct {   // where the words go; the caller makes room for TXD_PWM_MAX PWM words and 2 frames each call
    uint32_t *pwm;         // CC of the PWM: the low side's level << 16 | the high side's (its output inverted)
    uint32_t pwm_mask;     // ring size - 1, a power of two
    uint32_t *pio;         // the PIO's words
    uint32_t pio_mask;
} txd_rings;

typedef struct {
    uint32_t t;            // air time [PWM periods]
    float ph;              // the phase the Si5351 runs at t [rad, -pi..pi]
    float f_hz;            // its frequency from t on, from the carrier
    int32_t df;            // the same in numerator steps
} txd_upd;

typedef struct {
    txd_config cfg;
    txd_si si;
    txd_rings ring;
    volatile float d_peak;     // duty at full envelope: V_ENV allowed now / V_IN (the protection, each ms)
    volatile float d_rated;    // duty of V_ENV for the rated power now (the predistortion's scale)
    volatile float lvl;        // the carrier's level, 0..1 (the self-calibration's steps; 1 from txd_start)
    volatile bool key;         // CW: key down
    txd_pd pd;                 // the predistortion (txd_set_table after txd_start)
    float pd_vpk, pd_apk;      // ... the supply at full scale, of that for the rated power, and the output there
    // modulator at 15.625 kHz
    float sb_re[TXD_SSB_HALF], sb_im[TXD_SSB_HALF];   // the complex bandpass (AM and FM: a lowpass), first half
    int sb_n;
    float u_buf[2 * TXD_SSB_MAX];
    int u_pos;
    float fm_ph, key_s;
    // limiter
    cpx alc_dl[TXD_ALC_LA];
    float alc_mag[TXD_ALC_LA];
    int alc_pos;
    float alc_g;
    // x5
    float ip_h[TXD_L1 * TXD_IP];
    cpx ip_buf[2 * TXD_IP];
    int ip_pos;
    // z at 78.125 kHz: sample j at air time 5 j
    cpx z[TXD_ZN];
    uint32_t zj;               // samples written
    // the updates: q[(qn - 1) & mask] is the newest
    txd_upd q[TXD_QN];
    uint32_t qn, qe;           // updates made; the oldest the envelope still needs
    int32_t df_min, df_max;    // the numerator's window (P1 above bit 8 must not change)
    // envelope
    uint32_t ej;               // the next envelope sample (at 78.125 kHz)
    float e_hist[TXD_EN];
    float e_last;              // the last one
    float ns_err;              // noise shaping
    uint32_t n_out;            // the next PWM period to write
    int acc;                   // ticks of audio not yet given to PWM words
    int32_t p_neg;             // the next PWM word's air time while it is before the start (< 0) [PWM periods]
    uint32_t p_j;              // otherwise its place: sample p_j of z and p_f ticks
    int p_f;
    // frames
    uint32_t pio_w;            // PIO words written
    uint32_t start_last;       // START of the last frame [PIO cycles]
    bool framed;
    int32_t df_sent;
    // the record of what is sent
    txd_ref *rec;
    int rec_n;                 // samples still to come (0: it is full, or there is none)
    // for the console
    uint32_t frames, clamps, late;
    float pk_e, pk_in, alc_gmin;
} txd_t;

void txd_default_config(txd_config *c);

// The plan of PLL B at the carrier: c from synth.h's si_clk (ms, a, b with c = SI_C_MAX) and the calibrated crystal.
void txd_si_from_plan(txd_si *s, uint32_t ms, uint32_t a, uint32_t b, uint32_t c, double xtal_hz);

// Start: everything empty, the PLL at the carrier, time 0 at the first PWM word and the first PIO cycle.
void txd_start(txd_t *t, const txd_config *c, const txd_si *si, const txd_rings *r);

// One sample of audio (full scale 1): 24 or 25 PWM words, and 0..2 frames. Returns the number of PIO words written.
int txd_push(txd_t *t, float u);

// The end: a last frame puts the PLL back at the carrier (if it is not there). Returns the PIO words written.
int txd_finish(txd_t *t);

// The PWM word of a duty, with the noise shaping of the stream (for tests and the tuning carrier).
uint32_t txd_pwm_word(float d, float *err);

// PWM periods from an air time to the hardware (the air time A leaves the stage at PWM period A + lag).
uint32_t txd_lag(const txd_t *t);

// Record the next n samples of z of an SSB transmission as they go to the stage (NULL: stop). Returns the number of the
// first: sample j has the air time 64 j / 13 PWM periods. rec_n counts down to 0.
uint32_t txd_record(txd_t *t, txd_ref *ref, int n);

// The registers 38..41 of PLL B for a numerator offset (for tests).
void txd_si_regs(const txd_si *s, int32_t df, uint8_t r[4]);

// The predistortion from a measured characteristic: n points at the supply vtop k / (n - 1) [of V_ENV for the rated
// power], the output's magnitude mag [of the amplitude there] and phase ph [rad]. Above vtop the stage counts as ideal
// (c(vtop) = vtop, as the calibration scales it). false (and pd off) if the table makes no sense.
bool txd_pd_build(txd_pd *pd, const float *mag, const float *ph, int n, float vtop);
// The same for the chain: after txd_start, or while it runs, between two calls of txd_push.
bool txd_set_table(txd_t *t, const float *mag, const float *ph, int n, float vtop);
float txd_pd_v(const txd_pd *pd, float a);     // the supply for output a
float txd_pd_a(const txd_pd *pd, float v);     // the output at supply v
float txd_pd_th(const txd_pd *pd, float v);    // the stage's phase at supply v
