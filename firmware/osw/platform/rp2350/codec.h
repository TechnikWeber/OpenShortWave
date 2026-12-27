// The codec PCM3060 (U501) on the RP2350: its ADC samples the receiver's I and Q at 93.75 kHz, its DAC gives the
// audio to the headphone buffer and, without a plug, to the loudspeaker.
//
//   control  I2C1 at 0x46, write only
//   clocks   SCKI 24 MHz from GPOUT0 (GP21, hal_supply); the ADC is the I2S master (256 fs: BCK 6 MHz, LRCK
//            93.75 kHz), the DAC its slave on the same lines
//   data     one PIO state machine for both directions (i2s.pio); DMA fills a ring with the I/Q frames and plays a
//            ring of DAC frames, both without end (the RP2350's endless mode), in step with each other
//   core 1   codec_work hands the new frames to rx_iq and puts the new audio, interpolated by 6 (interp.c), into
//            the DAC ring 512 frames (5.5 ms) after the frames it came from
//
// The console group "codec": levels at the ADC, the load of core 1, I and Q swapped, a test tone.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>

void codec_init(void);   // core 0, once, after app_init: the PIO and the DMA channels (the bench has no codec)
bool codec_start(void);  // core 0, whenever the 13.8 V come: its set-up, the streams; false if it does not answer
void codec_stop(void);   // core 0, when they go
bool codec_work(void);   // core 1, between its ticks; true if there was work
bool codec_running(void);   // the codec clocks: the receiver's audio comes (otherwise the USB sound card goes by time)
void codec_quiet(void);  // the DAC ring to silence: before a reboot and a flash write (core 1 parked)
