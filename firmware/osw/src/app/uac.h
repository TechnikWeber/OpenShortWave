// The USB sound card without the USB stack (platform/rp2350/usb_audio.c has TinyUSB): the radio's audio for the PC
// and the PC's audio for the radio, at 48 kHz, 16 bits, one channel each way.
//
// Radio -> PC: uac_rx_pull (core 0, as often as it likes) takes the receiver's audio (before the volume, as WSJT-X
// wants it) from its ring (rx.h) since the last call and gives it at 48 kHz (resamp.h). The PC takes it as it comes:
// TinyUSB sends 47, 48 or 49 samples a millisecond, as its FIFO fills. Without the codec (the bench build) the
// samples come by the clock: silence, or the test tone (usb tone).
//
// PC -> radio: uac_tx_push (core 0, each packet of the PC) converts the PC's samples to 15.625 kHz into a ring that
// core 1 empties with uac_tx_take, one sample for each sample of the receiver's audio: the transmitter takes them,
// the loudspeaker with `usb monitor on`. The PC's clock is not the radio's: the ring's fill trims the
// converter (rs_down_trim) by a slow PI loop (about 10 s), holding 16 ms in it. Without the codec, uac_tx_drain
// empties it by the clock.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "console.h"

#define UAC_FS 48000              // the rate on USB
#define UAC_RING 1024             // the PC's audio at 15.625 kHz: 65 ms (METER_N: usb status measures it all)
#define UAC_TARGET 256            // the fill the loop holds: 16 ms
#define UAC_SKIP 1024             // more of the receiver's audio waiting than this (65 ms, after a stall): skip it

void uac_init(cons *con);         // and the console group "usb"

// ---- radio -> PC, core 0
void uac_rx_start(bool on);       // the PC opened (on) or closed the stream
// Up to max samples for the PC. live: the codec runs (the receiver's ring fills); otherwise by now_us.
int uac_rx_pull(int16_t *out, int max, bool live, uint64_t now_us);

// ---- PC -> radio
void uac_tx_start(bool on);                       // core 0: the PC opened or closed its stream
void uac_tx_push(const int16_t *in, int n);       // core 0: one packet of the PC
void uac_tx_volume(bool mute, int16_t vol_db256); // core 0: the PC's volume control (1/256 dB)
bool uac_tx_take(float *v);                       // core 1: the next sample at 15.625 kHz (false: none)
void uac_tx_drain(uint64_t now_us);               // core 0 without the codec: take them by the clock
bool uac_monitor(void);                           // the PC's audio to the loudspeaker (usb monitor on)
void uac_set_tone(float hz);                      // a test tone to the PC instead of the receiver (0: off)

// How the PC sees the sound card (settings usb_card; `usb card` switches, and the PC enumerates the radio anew).
// Windows 11 hangs its voice processing on a headset's microphone, and its noise suppression takes a steady tone away
// within half a second (NEXT.md, z8): FT8 is steady tones. The descriptors give each card its function's category and
// terminal types (platform/rp2350/usb_descriptors.c) and the serial number its own end, so the PC keeps them apart.
enum {
    UAC_CARD_DEFAULT = 0,   // the firmware's: UAC_CARD_FIRMWARE
    UAC_CARD_HEADSET,       // a headset: its microphone and its speaker
    UAC_CARD_LINE,          // line in and line out
    UAC_CARD_RADIO,         // USB audio's radio receiver and radio transmitter
    UAC_CARD_COUNT
};
#define UAC_CARD_FIRMWARE UAC_CARD_HEADSET   // until the bench Pico has compared them
int uac_card(void);                          // the card the settings ask for, the default resolved

// The state for usb status and the self-test.
typedef struct {
    bool rx_on, tx_on, tx_running, monitor;
    float tone_hz;
    uint32_t rx_sent, rx_skips;        // samples sent to the PC, skips after a stall
    float rx_peak;                     // the largest sample sent in the last second (1 = full scale)
    uint32_t tx_got, tx_over, tx_under;   // samples from the PC (48 kHz), dropped when full, missing when empty
    int fill;                          // the ring now [samples at 15.625 kHz]
    float ppm;                         // the trim: the PC's clock against the radio's [ppm]
    bool pc_mute;
    float pc_db;                       // the PC's volume control [dB]
} uac_state;

void uac_get(uac_state *s, uint64_t now_us);
uint32_t uac_tx_got(void);        // samples from the PC so far (the PTT watchdog)
