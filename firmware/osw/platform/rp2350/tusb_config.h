// TinyUSB configuration: a composite device with two serial ports, the console and CAT, and a sound card (UAC2,
// 48 kHz, 16 bits, one channel each way: the receiver's audio to the PC, the PC's audio to the radio).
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
#define CFG_TUD_AUDIO 1

#define CFG_TUD_CDC_RX_BUFSIZE 512
#define CFG_TUD_CDC_TX_BUFSIZE 4096
#define CFG_TUD_CDC_EP_BUFSIZE 64

// ---- the sound card (usb_descriptors.c, usb_audio.c)
#define UAC_RATE 48000
#define UAC_EP_SZ ((UAC_RATE / 1000 + 1) * 2)   // 49 samples of 16 bits: 48 a millisecond, one more for the flow
#define UAC_DESC_LEN                                                                                         \
    (TUD_AUDIO_DESC_IAD_LEN + TUD_AUDIO_DESC_STD_AC_LEN + TUD_AUDIO_DESC_CS_AC_LEN + TUD_AUDIO_DESC_CLK_SRC_LEN + \
     TUD_AUDIO_DESC_INPUT_TERM_LEN + TUD_AUDIO_DESC_FEATURE_UNIT_ONE_CHANNEL_LEN + TUD_AUDIO_DESC_OUTPUT_TERM_LEN + \
     TUD_AUDIO_DESC_INPUT_TERM_LEN + TUD_AUDIO_DESC_OUTPUT_TERM_LEN + 2 * TUD_AUDIO_DESC_STD_AS_INT_LEN +         \
     2 * (TUD_AUDIO_DESC_STD_AS_INT_LEN + TUD_AUDIO_DESC_CS_AS_INT_LEN + TUD_AUDIO_DESC_TYPE_I_FORMAT_LEN +      \
          TUD_AUDIO_DESC_STD_AS_ISO_EP_LEN + TUD_AUDIO_DESC_CS_AS_ISO_EP_LEN))
#define CFG_TUD_AUDIO_FUNC_1_DESC_LEN UAC_DESC_LEN
#define CFG_TUD_AUDIO_FUNC_1_N_AS_INT 2
#define CFG_TUD_AUDIO_FUNC_1_CTRL_BUF_SZ 64
#define CFG_TUD_AUDIO_ENABLE_EP_IN 1                     // to the PC: TinyUSB's flow control sends 47, 48 or 49
#define CFG_TUD_AUDIO_FUNC_1_EP_IN_SZ_MAX UAC_EP_SZ       // samples a millisecond, holding its FIFO half full
#define CFG_TUD_AUDIO_FUNC_1_EP_IN_SW_BUF_SZ 1024        // 10.7 ms
#define CFG_TUD_AUDIO_ENABLE_EP_OUT 1                    // from the PC: read at once (usb_audio.c)
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SZ_MAX UAC_EP_SZ
#define CFG_TUD_AUDIO_FUNC_1_EP_OUT_SW_BUF_SZ (4 * UAC_EP_SZ)
