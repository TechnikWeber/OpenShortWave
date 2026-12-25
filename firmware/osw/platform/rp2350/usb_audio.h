// The sound card's interfaces and entities, for the descriptors (usb_descriptors.c) and the requests (usb_audio.c).
// SPDX-License-Identifier: MIT
#pragma once

#define ITF_AUDIO 4       // audio control
#define ITF_AUDIO_SPK 5   // the PC's speaker: the radio's transmit audio
#define ITF_AUDIO_MIC 6   // the PC's microphone: the receiver's audio
#define ITF_TOTAL 7

#define UAC_EP_OUT 0x05   // the speaker's isochronous endpoint ...
#define UAC_EP_IN 0x85    // ... and the microphone's

#define UAC_CLOCK 0x04
#define UAC_SPK_IT 0x01   // the PC's audio comes in over USB ...
#define UAC_SPK_FU 0x02   // ... through the PC's volume control ...
#define UAC_SPK_OT 0x03   // ... to the transmitter
#define UAC_MIC_IT 0x11   // the receiver ...
#define UAC_MIC_OT 0x13   // ... goes out over USB

void usb_audio_init(void);   // after app_init: the console group "usb"
void usb_audio_task(void);   // the USB interrupt, before each tud_task: the receiver's audio into TinyUSB's FIFO
void usb_audio_stop(void);   // off the bus (usb card): neither stream runs any more
void usb_desc_card_reset(void);   // usb_descriptors.c: the next enumeration takes the card anew (uac_card)
