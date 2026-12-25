// USB descriptors: two serial ports (CDC ACM), the console and CAT, and a sound card (USB Audio Class 2): the PC's
// microphone is the receiver's audio, its speaker the radio's transmit audio, both 48 kHz, 16 bits, one channel
// (usb_audio.c). Opening either port at 1200 baud restarts the Pico into its USB boot loader, as the web flasher and
// the pico-sdk expect.
//
// VID/PID: the Raspberry Pi vendor id with the pico-sdk's serial port id, until OSW has its own (Raspberry Pi gives
// product ids to open projects). The serial number starts with "OSW-", so the computer keeps this device apart from
// the quick-test firmware on the same Pico.
// SPDX-License-Identifier: MIT
#include <string.h>

#include "pico/bootrom.h"
#include "pico/unique_id.h"
#include "tusb.h"

#include "hal.h"
#include "uac.h"
#include "usb_audio.h"

#define USB_VID 0x2E8A
#define USB_PID 0x0009
#define USB_BCD 0x0200
#define USB_DEVICE_BCD 0x0101   // 1.01 with the sound card: the PC reads the new interfaces afresh

// The serial ports keep interfaces 0 and 2 (tools/osw.py finds the console by them); the sound card follows
// (usb_audio.h).
enum { ITF_CON = 0, ITF_CON_DATA, ITF_CAT, ITF_CAT_DATA };

#define EP_CON_NOTIF 0x81
#define EP_CON_OUT 0x02
#define EP_CON_IN 0x82
#define EP_CAT_NOTIF 0x83
#define EP_CAT_OUT 0x04
#define EP_CAT_IN 0x84
#define EP_AUDIO_OUT UAC_EP_OUT
#define EP_AUDIO_IN UAC_EP_IN

#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + 2 * TUD_CDC_DESC_LEN + UAC_DESC_LEN)

#define STR_AUDIO 6
#define STR_SPK 7
#define STR_MIC 8

#define AC_TOTAL                                                                                                 \
    (TUD_AUDIO_DESC_CLK_SRC_LEN + TUD_AUDIO_DESC_INPUT_TERM_LEN + TUD_AUDIO_DESC_FEATURE_UNIT_ONE_CHANNEL_LEN + \
     TUD_AUDIO_DESC_OUTPUT_TERM_LEN + TUD_AUDIO_DESC_INPUT_TERM_LEN + TUD_AUDIO_DESC_OUTPUT_TERM_LEN)
#define FU_CTRL \
    (AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_MUTE_POS | AUDIO_CTRL_RW << AUDIO_FEATURE_UNIT_CTRL_VOLUME_POS)
#define EP_ISO_ADAPTIVE (uint8_t)(TUSB_XFER_ISOCHRONOUS | TUSB_ISO_EP_ATT_ADAPTIVE | TUSB_ISO_EP_ATT_DATA)
#define EP_ISO_ASYNC (uint8_t)(TUSB_XFER_ISOCHRONOUS | TUSB_ISO_EP_ATT_ASYNCHRONOUS | TUSB_ISO_EP_ATT_DATA)

// The three cards (uac.h, UAC_CARD_*) differ in the function's category and the terminal types (USB Audio, Terminal
// Types 2.0), which decide whether the PC adds voice processing (Windows 11 does to a headset's microphone, NEXT.md z8).
#define TERM_LINE 0x0603       // external: a line connector
#define TERM_RADIO_RX 0x0710   // embedded function: a radio receiver ...
#define TERM_RADIO_TX 0x0711   // ... and a radio transmitter

// After TinyUSB's example cdc_uac2 (MIT), one channel and one format each way: func the function's category, rx the
// terminal type of the receiver's audio (to the PC), tx that of the transmit audio (from the PC).
#define UAC_DESCRIPTOR(func, rx, tx)                                                                              \
    TUD_AUDIO_DESC_IAD(ITF_AUDIO, 3, 0x00),                                                                       \
    TUD_AUDIO_DESC_STD_AC(ITF_AUDIO, 0x00, STR_AUDIO),                                                            \
    TUD_AUDIO_DESC_CS_AC(0x0200, func, AC_TOTAL, AUDIO_CS_AS_INTERFACE_CTRL_LATENCY_POS),                        \
    TUD_AUDIO_DESC_CLK_SRC(UAC_CLOCK, 3, 7, 0x00, 0x00),   /* internal, programmable; one rate */               \
    TUD_AUDIO_DESC_INPUT_TERM(UAC_SPK_IT, AUDIO_TERM_TYPE_USB_STREAMING, 0x00, UAC_CLOCK, 1,                       \
                              AUDIO_CHANNEL_CONFIG_NON_PREDEFINED, 0x00, 0, 0x00),                               \
    TUD_AUDIO_DESC_FEATURE_UNIT_ONE_CHANNEL(UAC_SPK_FU, UAC_SPK_IT, FU_CTRL, FU_CTRL, 0x00),                      \
    TUD_AUDIO_DESC_OUTPUT_TERM(UAC_SPK_OT, tx, 0x00, UAC_SPK_FU, UAC_CLOCK,                                       \
                               0x0000, 0x00),                                                                     \
    TUD_AUDIO_DESC_INPUT_TERM(UAC_MIC_IT, rx, 0x00, UAC_CLOCK, 1,                                                  \
                              AUDIO_CHANNEL_CONFIG_NON_PREDEFINED, 0x00, 0, 0x00),                               \
    TUD_AUDIO_DESC_OUTPUT_TERM(UAC_MIC_OT, AUDIO_TERM_TYPE_USB_STREAMING, 0x00, UAC_MIC_IT, UAC_CLOCK, 0x0000,    \
                               0x00),                                                                             \
    /* the speaker: alternate 0 without bandwidth, 1 streaming (adaptive: the PC's clock leads) */               \
    TUD_AUDIO_DESC_STD_AS_INT(ITF_AUDIO_SPK, 0x00, 0x00, STR_SPK),                                                \
    TUD_AUDIO_DESC_STD_AS_INT(ITF_AUDIO_SPK, 0x01, 0x01, STR_SPK),                                                \
    TUD_AUDIO_DESC_CS_AS_INT(UAC_SPK_IT, AUDIO_CTRL_NONE, AUDIO_FORMAT_TYPE_I, AUDIO_DATA_FORMAT_TYPE_I_PCM, 1,   \
                             AUDIO_CHANNEL_CONFIG_NON_PREDEFINED, 0x00),                                          \
    TUD_AUDIO_DESC_TYPE_I_FORMAT(2, 16),                                                                          \
    TUD_AUDIO_DESC_STD_AS_ISO_EP(EP_AUDIO_OUT, EP_ISO_ADAPTIVE, UAC_EP_SZ, 0x01),                                  \
    TUD_AUDIO_DESC_CS_AS_ISO_EP(AUDIO_CS_AS_ISO_DATA_EP_ATT_NON_MAX_PACKETS_OK, AUDIO_CTRL_NONE,                  \
                                AUDIO_CS_AS_ISO_DATA_EP_LOCK_DELAY_UNIT_MILLISEC, 0x0001),                        \
    /* the microphone: alternate 0 without bandwidth, 1 streaming (asynchronous: the radio's clock leads) */     \
    TUD_AUDIO_DESC_STD_AS_INT(ITF_AUDIO_MIC, 0x00, 0x00, STR_MIC),                                                \
    TUD_AUDIO_DESC_STD_AS_INT(ITF_AUDIO_MIC, 0x01, 0x01, STR_MIC),                                                \
    TUD_AUDIO_DESC_CS_AS_INT(UAC_MIC_OT, AUDIO_CTRL_NONE, AUDIO_FORMAT_TYPE_I, AUDIO_DATA_FORMAT_TYPE_I_PCM, 1,   \
                             AUDIO_CHANNEL_CONFIG_NON_PREDEFINED, 0x00),                                          \
    TUD_AUDIO_DESC_TYPE_I_FORMAT(2, 16),                                                                          \
    TUD_AUDIO_DESC_STD_AS_ISO_EP(EP_AUDIO_IN, EP_ISO_ASYNC, UAC_EP_SZ, 0x01),                                      \
    TUD_AUDIO_DESC_CS_AS_ISO_EP(AUDIO_CS_AS_ISO_DATA_EP_ATT_NON_MAX_PACKETS_OK, AUDIO_CTRL_NONE,                  \
                                AUDIO_CS_AS_ISO_DATA_EP_LOCK_DELAY_UNIT_UNDEFINED, 0x0000)

static const tusb_desc_device_t k_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = USB_BCD,
    .bDeviceClass = TUSB_CLASS_MISC,   // interface association: three functions
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = USB_VID,
    .idProduct = USB_PID,
    .bcdDevice = USB_DEVICE_BCD,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1,
};

#define CONFIG(func, rx, tx)                                                    \
    TUD_CONFIG_DESCRIPTOR(1, ITF_TOTAL, 0, CONFIG_TOTAL_LEN, 0x00, 100),        \
    TUD_CDC_DESCRIPTOR(ITF_CON, 4, EP_CON_NOTIF, 8, EP_CON_OUT, EP_CON_IN, 64), \
    TUD_CDC_DESCRIPTOR(ITF_CAT, 5, EP_CAT_NOTIF, 8, EP_CAT_OUT, EP_CAT_IN, 64), \
    UAC_DESCRIPTOR(func, rx, tx)

static const uint8_t k_config_headset[] = {
    CONFIG(AUDIO_FUNC_HEADSET, AUDIO_TERM_TYPE_IN_GENERIC_MIC, AUDIO_TERM_TYPE_OUT_GENERIC_SPEAKER)};
static const uint8_t k_config_line[] = {CONFIG(AUDIO_FUNC_IO_BOX, TERM_LINE, TERM_LINE)};
static const uint8_t k_config_radio[] = {CONFIG(AUDIO_FUNC_IO_BOX, TERM_RADIO_RX, TERM_RADIO_TX)};
_Static_assert(sizeof k_config_headset == CONFIG_TOTAL_LEN && sizeof k_config_line == CONFIG_TOTAL_LEN &&
                   sizeof k_config_radio == CONFIG_TOTAL_LEN,
               "the configuration's length");
static const uint8_t *const k_config[UAC_CARD_COUNT] = {NULL, k_config_headset, k_config_line, k_config_radio};
static const char *const k_serial_end[UAC_CARD_COUNT] = {"", "", "-L", "-R"};   // the PC keeps each card apart

static int g_card;   // this connection's card: taken at its first descriptor, anew after usb_desc_card_reset

static int card(void) {
    if (!g_card)
        g_card = uac_card();
    return g_card;
}

void usb_desc_card_reset(void) {
    g_card = 0;
}

uint8_t const *tud_descriptor_device_cb(void) {
    return (uint8_t const *)&k_device;
}

uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return k_config[card()];
}

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    static uint16_t desc[40];
    static char serial[4 + 2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 2 + 1];
    const char *s;
    int n;
    switch (index) {
    case 0:
        desc[1] = 0x0409;   // English
        n = 1;
        desc[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * n + 2));
        return desc;
    case 1: s = "OpenShortWave"; break;
#ifdef OSW_BENCH
    case 2: s = "OSW transceiver (bench)"; break;
#else
    case 2: s = "OSW transceiver"; break;
#endif
    case 3:   // "OSW-" and the board's id, and the card's end
        memcpy(serial, "OSW-", 4);
        pico_get_unique_board_id_string(serial + 4, sizeof serial - 4 - 2);
        strcat(serial, k_serial_end[card()]);
        s = serial;
        break;
    case 4: s = "OSW console"; break;
    case 5: s = "OSW CAT"; break;
    case STR_AUDIO: s = "OSW audio"; break;
    case STR_SPK: s = "OSW transmit audio"; break;
    case STR_MIC: s = "OSW receive audio"; break;
    default: return NULL;
    }
    n = (int)strlen(s);
    if (n > 39)
        n = 39;
    for (int i = 0; i < n; i++)
        desc[1 + i] = (uint8_t)s[i];
    desc[0] = (uint16_t)((TUSB_DESC_STRING << 8) | (2 * n + 2));
    return desc;
}

// 1200 baud on either port: restart into the boot loader (the web flasher and picotool use it).
void tud_cdc_line_coding_cb(uint8_t itf, cdc_line_coding_t const *coding) {
    (void)itf;
    if (coding->bit_rate == 1200) {
        hal_tx_safe();
        reset_usb_boot(0, 0);
    }
}
