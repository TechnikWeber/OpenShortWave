// The calibration of the polar transmitter follows the antenna (src/dsp/pdtrack.h has the method): while the radio
// transmits SSB, this module records short stretches of what the chain sends and of what the receiver hears of it at
// the measurement tap, learns from them what the stage does into this antenna, and gives the chain the predistortion
// that fits. Speech is enough, no tone and no pause; an antenna that has changed is learnt in about a second.
//
//   core 1   follow_start  the chain starts: the band's table into it, the one learnt or the calibration's
//            follow_send   after the chain's samples: begins a record if core 0 waits for one, takes a new table
//            follow_tap    the samples of the tap (rx_iq_tx) into the record
//   core 0   follow_poll   asks for a record and evaluates it, 0.2 ms a call
//
// Used are the SSB kinds of transmission (speech, the PC's audio and voice memories in USB, LSB and the data modes, and
// the console's two-tone) while the envelope varies; a steady tone, FT8 or a pause teach nothing and are left out. What
// is learnt stays in RAM, for each band. cal polar's calibration is where it starts from, and a new one replaces what
// was learnt. Without a calibration it starts from an ideal stage. No limit depends on it: at full scale the chain asks
// for the supply the protection allows and never for more, whatever the table says (txdsp.c).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "bands.h"
#include "console.h"
#include "txdsp.h"

typedef struct {   // for the console and the screens
    bool on;                  // the setting (set follow)
    bool learnt;              // the dial's band has a table learnt since the radio is on
    uint32_t used, dropped;   // stretches, in this band since it began
    float left_db;            // what the characteristic known leaves unexplained of the tap's signal, lately [dB]
    float late_us;            // the tap's delay against the transmission (the codec's filter)
    float turned_deg;         // the most the learnt phase lies off the calibration's, over the supply above a tenth
    float gain_pct;           // ... and the learnt gain off the calibration's [%]
} follow_view;

void follow_init(void);
// core 1, all from its main loop
void follow_start(txd_t *t, osw_bank b, bool pd, bool follow);   // pd: the band's calibration counts
void follow_send(txd_t *t, bool steady);         // steady: SSB at its full level, neither rising nor fading
void follow_tap(const cpx *iq, int n, uint32_t lo_hz, int behind);   // behind: samples the codec has after these
// core 0
bool follow_ready(osw_bank b);                   // this band's next transmission may follow (tx.c, make_plan)
void follow_poll(void);
void follow_forget(void);                        // back to the calibration, all bands
void follow_get(follow_view *v);                 // of the dial's band
int follow_cmd(out_t *o, int argc, char **argv); // the console's cal follow
