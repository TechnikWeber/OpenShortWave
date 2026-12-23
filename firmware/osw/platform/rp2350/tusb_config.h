// TinyUSB configuration: a composite device with two serial ports, the console and CAT. USB audio (UAC2,
// 48 kHz) joins them with milestone M1.
// SPDX-License-Identifier: MIT
#pragma once

#ifndef CFG_TUSB_MCU
#error CFG_TUSB_MCU must be defined (the pico-sdk defines it)
#endif

#define CFG_TUSB_RHPORT0_MODE OPT_MODE_DEVICE

#ifndef CFG_TUSB_OS
#define CFG_TUSB_OS OPT_OS_PICO
#endif

#define CFG_TUD_ENDPOINT0_SIZE 64

#define CFG_TUD_CDC 2
#define CFG_TUD_MSC 0
#define CFG_TUD_HID 0
#define CFG_TUD_MIDI 0
#define CFG_TUD_VENDOR 0

#define CFG_TUD_CDC_RX_BUFSIZE 512
#define CFG_TUD_CDC_TX_BUFSIZE 4096
#define CFG_TUD_CDC_EP_BUFSIZE 64
