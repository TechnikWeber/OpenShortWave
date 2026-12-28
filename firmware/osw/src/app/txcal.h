// The calibrations that run as a sequence on core 0 (app_poll calls txcal_poll), from the console's group cal or from
// the screens:
//
//   cal polar   the polar transmitter through the measurement tap: the stage's characteristic and the Si5351's latency
//   cal freq    the crystal against a carrier of known frequency (a standard-frequency or broadcast station)
//   cal hold    a carrier for the meters, up to 60 s; meanwhile cal pwr <W> (a wattmeter's reading: the power reading)
//               and cal venv [<V>] (a multimeter's reading of V_ENV: its measurement; without, against the command)
//   cal vin     the input voltage against a multimeter;  cal ipa  the zero of the current sensor (receive)
//   cal smtap   the S-meter through the tap (no signal generator: the tap is a known attenuator)
//   cal iqtap   the receiver's I/Q balance on the own carrier through the tap
//   cal stage   the first power on a band's stage, with V_ENV at 1.9 V at most (0.6 to 0.8 W, on the 5 W board 0.15 W):
//               a short, an open joint or a driver that does not work shows, and nothing breaks; the heat sink may
//               still be missing
//   cal sweep   a band's stage and filters: power and efficiency across the band (the check of the windings, the
//               helper for tuning a class E stage)
//
// The powers are shares of the board's rated power (boards.h): cal hold 40 %, cal sweep 20 %, cal smtap 8 %, cal iqtap
// 4 %, that is 10, 5, 2 and 1 W on the 25 W board and 2, 1, 0.4 and 0.2 W on the 5 W board.
//
// cal polar, the heart of it. While transmitting, K901 hangs the receiver on the tap, 78 to 90 dB below the antenna
// line: the radio hears its own transmitter, and measures its stage itself (docs/02, the self-calibration).
//   1. A two-tone with the calibration as it is: the distortion before.
//   2. A carrier whose level steps from 0 to full in CAL_PD_N steps, each between two steps at full: the stage's output
//      c(V), magnitude and phase, over its supply. The steps at full are the reference: the drift of the phase between
//      the transmitter's clock and the receiver's (the codec's crystal) drops out, as does a drift of the level.
//   3. A two-tone through that characteristic inverted (txdsp's predistortion), the Si5351's latency swept: the
//      distortion grows with the square of the latency's error, the centre of the fitted curve is the latency.
//   4. The distortion after. The band keeps the new calibration if it is not worse (cal save then keeps it in flash).
// The steps run at the band's power (w= less): the stage is measured where it works. About three seconds of
// transmitting into a dummy load; tx arm first, as for every test transmission. The routine gives the heartbeat itself.
//
// Each routine reports its end as the event "cal" and in cal status; cal stop ends it (and the transmission).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>

#include "console.h"

// the powers without w=, as shares of the board's rated power; cal polar's is the band's
#define TXCAL_W_HOLD 0.4f
#define TXCAL_W_SWEEP 0.2f
#define TXCAL_W_SMTAP 0.08f
#define TXCAL_W_IQTAP 0.04f

typedef enum { TXCAL_IDLE = 0, TXCAL_RUN, TXCAL_DONE, TXCAL_FAIL } txcal_state;

typedef struct {   // for the screens
    txcal_state state;
    const char *name;     // the routine
    const char *step;     // what it does now
    int percent;
    const char *why;      // the failure, or ""
    bool hold;            // cal hold's carrier is on
} txcal_view;

void txcal_init(void);
void txcal_poll(void);
void txcal_get(txcal_view *v);
void txcal_stop(void);

// The screens' way in (the guided self-test): cal polar, iqtap or smtap at their usual power, or cal freq on a carrier
// of f_hz with apply, started as the console would start them. The screen's confirmation stands for tx arm, which
// goes back to what it was at the routine's end. NULL, or why not.
const char *txcal_start(const char *name, double f_hz);

// The commands of the console's group cal (cmds.c).
int txcal_cmd_polar(out_t *o, int argc, char **argv);
int txcal_cmd_freq(out_t *o, int argc, char **argv);
int txcal_cmd_hold(out_t *o, int argc, char **argv);
int txcal_cmd_pwr(out_t *o, int argc, char **argv);
int txcal_cmd_venv(out_t *o, int argc, char **argv);
int txcal_cmd_vin(out_t *o, int argc, char **argv);
int txcal_cmd_ipa(out_t *o, int argc, char **argv);
int txcal_cmd_smtap(out_t *o, int argc, char **argv);
int txcal_cmd_iqtap(out_t *o, int argc, char **argv);
int txcal_cmd_sweep(out_t *o, int argc, char **argv);
int txcal_cmd_stage(out_t *o, int argc, char **argv);
int txcal_cmd_status(out_t *o, int argc, char **argv);
int txcal_cmd_stop(out_t *o, int argc, char **argv);
