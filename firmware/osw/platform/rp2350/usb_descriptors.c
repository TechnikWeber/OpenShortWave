// USB descriptors: two serial ports (CDC ACM), the console and CAT. Opening either port at 1200 baud restarts
// the Pico into its USB boot loader, as the web flasher and the pico-sdk expect.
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

#define USB_VID 0x2E8A
#define USB_PID 0x0009
#define USB_BCD 0x0200

enum { ITF_CON = 0, ITF_CON_DATA, ITF_CAT, ITF_CAT_DATA, ITF_TOTAL };

#define EP_CON_NOTIF 0x81
#define EP_CON_OUT 0x02
#define EP_CON_IN 0x82
#define EP_CAT_NOTIF 0x83
#define EP_CAT_OUT 0x04
#define EP_CAT_IN 0x84

#define CONFIG_TOTAL_LEN (TUD_CONFIG_DESC_LEN + 2 * TUD_CDC_DESC_LEN)

static const tusb_desc_device_t k_device = {
    .bLength = sizeof(tusb_desc_device_t),
    .bDescriptorType = TUSB_DESC_DEVICE,
    .bcdUSB = USB_BCD,
    .bDeviceClass = TUSB_CLASS_MISC,   // interface association: two functions
    .bDeviceSubClass = MISC_SUBCLASS_COMMON,
    .bDeviceProtocol = MISC_PROTOCOL_IAD,
    .bMaxPacketSize0 = CFG_TUD_ENDPOINT0_SIZE,
    .idVendor = USB_VID,
    .idProduct = USB_PID,
    .bcdDevice = 0x0100,
    .iManufacturer = 1,
    .iProduct = 2,
    .iSerialNumber = 3,
    .bNumConfigurations = 1,
};

static const uint8_t k_config[] = {
    TUD_CONFIG_DESCRIPTOR(1, ITF_TOTAL, 0, CONFIG_TOTAL_LEN, 0x00, 100),
    TUD_CDC_DESCRIPTOR(ITF_CON, 4, EP_CON_NOTIF, 8, EP_CON_OUT, EP_CON_IN, 64),
    TUD_CDC_DESCRIPTOR(ITF_CAT, 5, EP_CAT_NOTIF, 8, EP_CAT_OUT, EP_CAT_IN, 64),
};

uint8_t const *tud_descriptor_device_cb(void) {
    return (uint8_t const *)&k_device;
}

uint8_t const *tud_descriptor_configuration_cb(uint8_t index) {
    (void)index;
    return k_config;
}

uint16_t const *tud_descriptor_string_cb(uint8_t index, uint16_t langid) {
    (void)langid;
    static uint16_t desc[40];
    static char serial[4 + 2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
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
    case 3:
        if (!serial[0]) {
            memcpy(serial, "OSW-", 4);
            pico_get_unique_board_id_string(serial + 4, sizeof serial - 4);
        }
        s = serial;
        break;
    case 4: s = "OSW console"; break;
    case 5: s = "OSW CAT"; break;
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
