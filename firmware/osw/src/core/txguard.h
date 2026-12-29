// Transmit protection: every transmission, from the microphone, the key, CAT, the tuning carrier or a console
// test, passes this module. It owns the order of the transmit sequence and the limits of the stages, those of the board
// in use (boards.h; docs/01-architecture.md, section 4.6; sim/pa/README.md, the firmware limits of both boards):
//
//   on:  relays (BANDxx, PANxx, TR) and CLK2, read back, 5 ms, drive on (PA_EN_N low), 1.5 ms, then the envelope
//   off: envelope to 0 (D = 0), the drive only once V_ENV < 0.5 V, the relays 2 ms after the drive
//   trip: D = 0 at once (core 1 does that itself for REF), then the off sequence
//
// Heat: the junction estimate (paheat.h) is held at tj_max - 2 K by allowing each millisecond only the loss
// that keeps the estimate of the next millisecond there; with the model of heat25.py it cannot overshoot.
//
// Power: V_ENV is that of the power asked for into 50 ohm. From the same V_ENV an antenna of SWR 2 takes 0.6 to 1.9
// times that power, as its angle has it (sim/pa/antenna.py), and the stage itself may give more than computed. So
// V_ENV comes down by as much as FWD shows above its expectation (txg_match), and no more goes towards the antenna
// than was asked for. It never goes above the V_ENV for 50 ohm: an antenna that takes less gets less.
//
// The drive never stops while V_ENV is up: the RF choke drives its current into the drain of a transistor that stops
// switching (119-205 V from a 25 W carrier, and GaN has no avalanche; 88-283 V on the 5 W board, whose BS170 take
// 60 V). Relays and the Si5351 change only in receive. Nothing transmits before the settings name the board, and only
// while its ID and the tables in use say the same. 11 m transmits only with JP203 cut and the setting on, and only
// bands whose stage is fitted.
//
// Pure logic without hardware access: the hardware layer feeds readings in, calls txg_tick every millisecond
// and carries out txg_out. It runs on core 1; the readings of the housekeeping ADC come from core 0.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "bands.h"
#include "boards.h"
#include "coupler.h"
#include "paheat.h"

typedef enum {
    TXS_RX = 0,      // receive: relays of the receive bank, drive and envelope off
    TXS_RELAYS,      // relays switch to transmit; wait for their readback and 5 ms
    TXS_DRIVE,       // drive on; the envelope follows after 1.5 ms
    TXS_ON,          // transmitting
    TXS_RAMPDOWN,    // envelope at D = 0, drive still on, until V_ENV < 0.5 V
    TXS_DRIVE_OFF,   // drive off; the relays switch back after 2 ms
    TXS_STUCK,       // V_ENV did not fall: the drive stays on and nothing else is allowed
} txg_state;

typedef enum {
    TXSRC_NONE = 0,
    TXSRC_PTT,       // microphone PTT, or a button with PTT assigned
    TXSRC_KEY,       // CW key or keyer
    TXSRC_CAT,       // a program on the computer over CAT
    TXSRC_VOX,
    TXSRC_TUNE,      // tuning carrier
    TXSRC_TEST,      // console test commands: need "tx arm" and the heartbeat of the host
    TXSRC_DIGI,      // FT8 and FT4 in the radio
    TXSRC_BEACON,
    TXSRC_VMEM,      // a voice memory played (vmem.c)
    TXSRC_SSTV,      // an SSTV picture (sstvtx.c)
    TXSRC_COUNT
} txg_source;

typedef enum {
    TXR_OK = 0,
    TXR_BUSY,          // transmitting already, or the last transmission is still ending
    TXR_RX_ONLY,       // outside the bands the board transmits on
    TXR_11M_JUMPER,    // 11 m: JP203 closed
    TXR_11M_SETTING,   // 11 m: not enabled in the settings
    TXR_NOT_FITTED,    // the stage of this band is not fitted (settings)
    TXR_NOT_ALLOWED,   // no power allowed on this band (settings)
    TXR_VIN_LOW,
    TXR_VIN_HIGH,
    TXR_HOT,           // junction estimate too high
    TXR_NO_SENSORS,    // no fresh readings of the housekeeping ADC
    TXR_NOT_ARMED,     // console test without "tx arm"
    TXR_FAULT,         // a fault is latched
    TXR_TIMEOUT,       // longest transmission reached
    TXR_HEARTBEAT,     // console test: the host went silent
    TXR_SWR,           // REF/FWD trip
    TXR_FWD_LOW,       // forward power far below what V_ENV gives into 50 ohm
    TXR_IPA_HIGH,      // PA current too high
    TXR_RELAY,         // relay readback wrong
    TXR_VENV_STUCK,    // V_ENV did not fall below 0.5 V
    TXR_SI5351,        // synthesizer not locked, or CLK2 did not come
    TXR_REPEATED,      // three trips within 10 s
    TXR_DSP_LATE,      // the transmit chain fell behind the PWM or the phase path
    TXR_PC_SILENT,     // a transmission keyed by the computer: no word from it for a second (PTT watchdog)
    TXR_NO_BOARD,      // the settings do not name the board
    TXR_WRONG_BOARD,   // they name another one than its ID, or than the tables in use
    TXR_COUNT
} txg_reason;

typedef enum {   // what holds V_ENV back
    TXL_NONE = 0,    // nothing: the requested power
    TXL_SETTING,     // the limit of the band in the settings
    TXL_SOURCE,      // the source caps it (tuning carrier, console test)
    TXL_SUPPLY,      // the input voltage
    TXL_HEAT,        // the junction estimate
    TXL_SWR,         // the drain at this SWR
    TXL_COUNT
} txg_limit;

typedef struct {
    osw_board_id board;                     // the board the settings name; BOARD_NONE until the first setup says so
    uint8_t stages_fitted;                  // bit per bank; none until the first setup says so
    bool tx11_enabled;                      // 11 m enabled (JP203 must be cut as well)
    float max_pep_w[OSW_BANK_COUNT + 1];    // per bank, [OSW_BANK_COUNT] = 11 m; 0 = no transmit
    float tune_max_w;                       // tuning carrier
    float test_max_w;                       // console tests
    uint16_t timeout_s;                     // longest transmission
    uint16_t test_timeout_s;                // longest console test
    uint16_t heartbeat_ms;                  // console test stops without a heartbeat for this long
    float vin_min, vin_max;                 // V
    float ipa_max;                          // A
    float tj_max;                           // the estimate is held here
    int region;                             // ITU region of the band edges
} txg_config;

typedef struct {   // slow readings: housekeeping ADC, port expander, synthesizer (core 0)
    uint32_t t_ms;         // when taken
    float vin, ipa, t_pa, venv;
    uint16_t relays_rb;    // TCA9555 outputs read back
    osw_board_id board;    // the board ID on its inputs
    bool tx11_cut;         // TX11_EN reads high
    bool si_locked;        // PLL B locked
    bool clk2_on;          // CLK2 runs and the phase path has the Si5351's bus
    bool valid;
} txg_meas;

typedef struct {   // what the hardware layer carries out
    uint16_t relays;       // TCA9555 outputs: BANDxx, PANxx, TR
    bool clk2;             // Si5351 CLK2 enabled
    bool drive;            // PA_EN_N low
    bool env;              // the envelope may follow the modulation; otherwise D = 0
    float env_peak_v;      // highest V_ENV now
    cpl_trip_level trip_level;
} txg_out;

typedef struct {
    txg_config cfg;
    txg_state state;
    txg_source src;
    txg_reason fault;      // latched fault that needs txg_clear_fault, TXR_OK if none
    txg_reason last;       // last refusal or stop, for the display
    txg_limit limit;       // what holds V_ENV back now
    txg_out out;
    txg_meas meas;
    osw_bank rx_bank, bank;
    bool cb;               // transmitting on 11 m
    uint32_t f_hz;
    float pep_w;           // requested peak envelope power
    uint32_t now, t_state, t_start, t_rb, t_hb, t_vin_low;
    bool started, rb_ok, release, armed;
    uint8_t fwd_low_n;
    uint32_t trips[3];     // times of the last three trips
    paheat heat;
    float tj;              // junction estimate
    float p_allow;         // loss that keeps the junction estimate at its limit one tick ahead [W]
    float swr;             // worst SWR the coupler allows, held and decaying
    float venv_ms;         // mean V_ENV^2 of the last millisecond
    float fwd_v, ref_v;    // mean FWD and REF of the last millisecond
    // the forward power held at the power asked for
    bool hold;             // off: V_ENV as the table has it (the self-calibration, the analyser)
    float over;            // V_ENV is divided by this: 1, or what the antenna takes more than 50 ohm [amplitude]
    float over_m, over_w;  // that as measured, a mean, and the weight in it
    bool over_move;        // V_ENV is on its way there
    osw_bank over_bank;    // measured on this band
    uint32_t over_f;       // and at this frequency
} txg;

void txg_default_config(txg_config *c);   // of the board in use
void txg_init(txg *g, const txg_config *cfg);

// Receive bank (the relays follow at once in receive, after the transmission otherwise).
void txg_set_rx_bank(txg *g, osw_bank b);

// Would a request be accepted now? TXR_OK or the reason it would not.
txg_reason txg_check(const txg *g, txg_source src, uint32_t f_hz);

// Ask to transmit on f with a peak envelope power; TXR_OK when the sequence starts.
txg_reason txg_request(txg *g, txg_source src, uint32_t f_hz, float pep_w);

// End of the transmission from this source (the off sequence runs in txg_tick).
void txg_release(txg *g, txg_source src);

// End it for a reason that is no fault (the PTT watchdog, a source that ran out): the off sequence, and the reason
// for the display.
void txg_stop(txg *g, txg_reason why);

void txg_arm(txg *g, bool on);   // console tests
void txg_heartbeat(txg *g);      // the host is alive

// A fast check (core 1) has already set D = 0: run the off sequence and remember why.
void txg_trip(txg *g, txg_reason why);

// Means of the last millisecond from core 1: FWD and REF at the ADC [V], V_ENV^2 as commanded [V^2].
void txg_rf(txg *g, float fwd_v, float ref_v, float venv_ms);

// FWD and what the V_ENV commanded gives into 50 ohm at the ADC [V], the means of the last millisecond (txf_means).
void txg_match(txg *g, float fwd_v, float exp_v);

// Hold the forward power in this transmission (from its request on it is) or leave V_ENV as the table has it.
void txg_hold(txg *g, bool on);

// Run the sequence; call every millisecond. m may be NULL when there is no new reading.
void txg_tick(txg *g, const txg_meas *m, uint32_t now_ms);

void txg_clear_fault(txg *g);

bool txg_transmitting(const txg *g);   // any state but receive
bool txg_relays_free(const txg *g);    // relays and Si5351 may change

// FWD at the ADC that V_ENV gives into 50 ohm on the transmit bank.
float txg_fwd_expected_v(const txg *g, float venv);

const char *txg_state_name(txg_state s);
const char *txg_source_name(txg_source s);
const char *txg_reason_text(txg_reason r);
const char *txg_limit_text(txg_limit l);

// Per-sample REF check for core 1: trip when the REF code exceeds ref_max of the FWD code's bucket.
#define TXG_FWD_BUCKETS 64
#define TXG_FWD_SHIFT 6   // 12-bit codes in 64 buckets
typedef struct {
    uint16_t ref_max[TXG_FWD_BUCKETS];
} txg_fast;

void txg_fast_build(txg_fast *f, cpl_trip_level level);

static inline bool txg_fast_trip(const txg_fast *f, uint16_t fwd_code, uint16_t ref_code) {
    return ref_code > f->ref_max[(fwd_code >> TXG_FWD_SHIFT) & (TXG_FWD_BUCKETS - 1)];
}
