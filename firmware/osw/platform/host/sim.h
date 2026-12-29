// The radio on the PC: hal.h with simulated devices (Si5351, TCA9555, ADS1115, codec, touch bridge, flash) and
// simulated time, for the tests and the console simulator osw_sim. Time advances only in sim_run and
// hal_delay_ms: every simulated millisecond runs core 1's tick and, in sim_run, app_poll.
//
// It is the 25 W board or, with sim_set_board, the 5 W board: its ID at U203, its stages, sensors and measurement tap.
//
// The transmitter's hardware as well: the PWM takes its words at 384.6 kHz and the PIO its frames by their delays
// (the frames' registers land in the simulated Si5351), the stage of the bank whose network relay is in gives the
// power of V_ENV into the antenna (sim_set_antenna), FWD follows the coupler's table of its voltage over the power
// and REF the middle of the tables' REF/FWD ranges for the antenna's SWR at that FWD (coupler_ref_ratio_typ), the
// detectors pass an RC of 50 us, and the fast checks run on every pair of FWD and REF every 8 us, as on the RP2350.
// V_ENV and the PA current reach the ADS1115.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "boards.h"
#include "fft.h"

typedef void (*sim_sink)(const char *s, size_t n);

void sim_reset(bool board);    // devices at power-on, the 25 W board; board = false: only the Si5351 (the bench)
void sim_set_board(osw_board_id id);   // after sim_reset: this board; BOARD_NONE: the 25 W board with an unknown ID
void sim_erase_flash(void);
void sim_run(uint32_t ms);
void sim_set_sinks(sim_sink con, sim_sink cat);
// Called in sim_run after app_poll, every simulated millisecond: the display.
void sim_set_idle(void (*fn)(void));
// Called every simulated millisecond, in sim_run and hal_delay_ms alike: core 1's work (the receiver's samples).
void sim_set_core1(void (*fn)(void));

// inputs
void sim_button(int ctrl, bool pressed);   // key_ctrl: 0 BTN1, 1 BTN2, 2 encoder push
void sim_turn(int transitions);            // encoder, 4 transitions per detent
// The 13.8 V. Below about 6.5 V the regulators give up, as with the PC's USB alone: the Si5351 forgets its registers
// and its unpowered pull-ups hold its bus low, so that every address seems to answer and every byte read is 0; the
// codec is gone. The Pico, U203, U204 and U1003 live on.
void sim_set_vin(float v);
float sim_vin(void);
bool sim_codec_on(void);                   // the codec has its supply and its clock (hal_supply): there are samples
void sim_set_pa_temp(float c);
void sim_ads_nack(int n);          // the next n starts of a conversion of the housekeeping ADC get no acknowledge
void sim_advance_us(uint32_t us);  // the clock goes on by less than a millisecond (hal_us), a full one with its tick
void sim_set_jp203_cut(bool cut);
bool sim_jp203_cut(void);
void sim_set_si_status(uint8_t status);
void sim_set_si_lock_ms(int ms);   // a reset PLL shows LOL so long (-1: for ever; 0: locks at once, the default)

void sim_set_ptt(bool on);                 // the microphone's PTT
void sim_set_key(int n, bool on);          // the key jack: 0 tip (dit), 1 ring (dah)
void sim_set_antenna(float swr);           // the load: 1 matched; 99 an open or shorted line
void sim_set_antenna_deg(float swr, float deg);   // ... with the angle of its reflection (sim_set_pa_real)
// A resonant antenna instead: SWR 1 at f0, 2 where q (f/f0 - f0/f) is 0.707 (a dipole: q about 10 to 15)
void sim_set_antenna_res(double f0_hz, double q);
float sim_antenna_swr(double f_hz);         // the load's SWR at f
double sim_antenna_res(double *q);          // the resonance of sim_set_antenna_res (and its q), 0: a fixed SWR
void sim_set_drive_lost(bool lost);        // the stage does not switch: no forward power
typedef enum { SIM_STAGE_OK = 0, SIM_STAGE_SHORT, SIM_STAGE_NETWORK } sim_stage;
void sim_set_stage(sim_stage s);           // a transistor shorted from drain to source; a network that is open
#define SIM_MIC_VOICE (-1.0f)              // as hz: somebody speaks instead of the tone
void sim_set_mic(float hz, float amp);     // a tone at the microphone (amp: of the ADC's full scale)
void sim_stall_core1(uint32_t ms);         // core 1 fills the transmitter's rings not for this long

// The real hardware, against which the firmware calibrates itself; the defaults are what the chain assumes, an ideal
// stage and an exact crystal (sim_reset sets them). The stage: y = u (g(v) e^(j theta(v)) + feedthrough) with v the
// supply over that of the rated power, g(v) = v (1 + amam (1 - v)), theta(v) = ampm exp(-v / v0)
// (sim/polar/polarsim.py).
void sim_set_tx_timing(float env_periods, int si_cycles);   // the converter's delay, the Si5351's take after START
void sim_set_pa(float amam, float ampm_deg, float ampm_v0, float ft_db, float ft_deg);
// The computed stage instead (sim/pa/antenna.py, simpa.h), into the antenna there is up to SWR 2, behind the
// converter's filter, and the codec's delay of the tap.
void sim_set_pa_real(bool on);
void sim_set_xtal_ppb(double ppb);         // the Si5351's crystal is this far off
typedef struct {
    float env_true;
    int si_true;
    float amam, ampm_deg, ampm_v0, ft_db, ft_deg;
    bool real;
    double xtal_ppb;
} sim_model;
void sim_get_model(sim_model *m);
double sim_lo_hz(void);                    // the receive LO as the Si5351 runs it (CLK0 / 4) [Hz]
// The cycles CLK2 ran ahead of the receive LO while the transmitter ran, since sim_reset: their change over a time
// is the mean frequency of the RF then, less the LO.
double sim_tx_cycles(void);
bool sim_tr(void);                         // K901 transmits: the receiver hangs on the measurement tap
int sim_band_bank(void);                   // the bank whose low-pass and band-pass relays are in, -1 for none
// hal_lock used where the RP2350 could not take it (taken again by its holder, or held by core 0 when core 1's
// tick comes): how often since the start, and the last case.
uint32_t sim_lock_errors(const char **last);
uint32_t sim_usb_reconnects(void);   // the calls of hal_usb_reconnect (usb card)
int sim_tap_take(cpx *out, int max);       // the tap's samples at the codec's rate since the last call

typedef struct {
    bool running, drive, env_off, bus_pio;
    uint32_t pwm_taken, pio_frames, pio_stalls;
    float venv_v, fwd_w, ref_w;   // the last millisecond: V_ENV, forward and reflected power
    float pep_w;                  // the largest forward power of a millisecond since sim_tx_clear
    float top_w;                  // ... and of any PWM period, as the stage puts it out
    uint32_t q_max;               // the largest high-side level since sim_tx_clear
} sim_tx_state;
void sim_tx_get(sim_tx_state *s);
void sim_tx_clear(void);

// what the firmware did
uint8_t sim_si_reg(int reg);
uint16_t sim_tca_outputs(void);
int sim_reboots(void);
