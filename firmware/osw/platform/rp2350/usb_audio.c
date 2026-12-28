// The sound card on TinyUSB: the PC's requests (the one rate, the volume control of its speaker), its streams opened
// and closed, its packets to uac_tx_push, and the receiver's audio from uac_rx_pull into TinyUSB's FIFO. The rest,
// the rate converters and the loop that follows the PC's clock, is src/app/uac.c.
// SPDX-License-Identifier: MIT
#include "usb_audio.h"

#include "hardware/structs/usb.h"
#include "tusb.h"

#include "app.h"
#include "codec.h"
#include "hal.h"
#include "uac.h"

// pico-sdk 2.3.1 ships TinyUSB 0.18.0, and this file is written for it. A later one (SDK 2.3.2 plans 0.21) needs a
// look first: ep_free can go (0.19 fixed the fault), and 0.21 calls tud_audio_rx_done_isr instead of
// tud_audio_rx_done_pre_read_cb, so the PC's audio to the radio would stay silent, and the build would not say so.
#if TUSB_VERSION_MAJOR != 0 || TUSB_VERSION_MINOR != 18
#error "TinyUSB is not 0.18: see ep_free and tud_audio_rx_done_pre_read_cb in usb_audio.c (HISTORY.md, item y)"
#endif

#define VOL_MIN (-50 * 256)   // the PC's slider: -50 to 0 dB in steps of 1 dB (1/256 dB units)
#define VOL_RES 256

static int8_t g_mute[2];     // master and channel 1
static int16_t g_vol[2];
static bool g_mic_on;

static bool send(uint8_t rhport, audio_control_request_t const *req, void *data, uint16_t len) {
    return tud_audio_buffer_and_schedule_control_xfer(rhport, (tusb_control_request_t const *)req, data, len);
}

// ---------------------------------------------------------------- requests
static bool clock_get(uint8_t rhport, audio_control_request_t const *req) {
    if (req->bControlSelector == AUDIO_CS_CTRL_SAM_FREQ && req->bRequest == AUDIO_CS_REQ_CUR) {
        audio_control_cur_4_t cur = {(int32_t)tu_htole32(UAC_RATE)};
        return send(rhport, req, &cur, sizeof cur);
    }
    if (req->bControlSelector == AUDIO_CS_CTRL_SAM_FREQ && req->bRequest == AUDIO_CS_REQ_RANGE) {
        audio_control_range_4_n_t(1) range = {.wNumSubRanges = tu_htole16(1)};
        range.subrange[0].bMin = (int32_t)tu_htole32(UAC_RATE);
        range.subrange[0].bMax = (int32_t)tu_htole32(UAC_RATE);
        range.subrange[0].bRes = 0;
        return send(rhport, req, &range, sizeof range);
    }
    if (req->bControlSelector == AUDIO_CS_CTRL_CLK_VALID && req->bRequest == AUDIO_CS_REQ_CUR) {
        audio_control_cur_1_t valid = {.bCur = 1};
        return send(rhport, req, &valid, sizeof valid);
    }
    return false;
}

static bool clock_set(audio_control_request_t const *req, uint8_t const *buf) {
    if (req->bControlSelector == AUDIO_CS_CTRL_SAM_FREQ && req->bRequest == AUDIO_CS_REQ_CUR &&
        req->wLength == sizeof(audio_control_cur_4_t))
        return tu_unaligned_read32(buf) == UAC_RATE;   // the one rate there is
    return false;
}

static void apply_volume(void) {
    uac_tx_volume(g_mute[0] || g_mute[1], (int16_t)(g_vol[0] + g_vol[1]));
}

static bool fu_get(uint8_t rhport, audio_control_request_t const *req) {
    uint8_t ch = req->bChannelNumber;
    if (ch > 1)
        return false;
    if (req->bControlSelector == AUDIO_FU_CTRL_MUTE && req->bRequest == AUDIO_CS_REQ_CUR) {
        audio_control_cur_1_t m = {.bCur = g_mute[ch]};
        return send(rhport, req, &m, sizeof m);
    }
    if (req->bControlSelector == AUDIO_FU_CTRL_VOLUME && req->bRequest == AUDIO_CS_REQ_RANGE) {
        audio_control_range_2_n_t(1) r = {.wNumSubRanges = tu_htole16(1)};
        r.subrange[0].bMin = (int16_t)tu_htole16(VOL_MIN);
        r.subrange[0].bMax = 0;
        r.subrange[0].bRes = (int16_t)tu_htole16(VOL_RES);
        return send(rhport, req, &r, sizeof r);
    }
    if (req->bControlSelector == AUDIO_FU_CTRL_VOLUME && req->bRequest == AUDIO_CS_REQ_CUR) {
        audio_control_cur_2_t v = {.bCur = (int16_t)tu_htole16(g_vol[ch])};
        return send(rhport, req, &v, sizeof v);
    }
    return false;
}

static bool fu_set(audio_control_request_t const *req, uint8_t const *buf) {
    uint8_t ch = req->bChannelNumber;
    if (ch > 1 || req->bRequest != AUDIO_CS_REQ_CUR)
        return false;
    if (req->bControlSelector == AUDIO_FU_CTRL_MUTE && req->wLength == 1) {
        g_mute[ch] = (int8_t)buf[0];
        apply_volume();
        return true;
    }
    if (req->bControlSelector == AUDIO_FU_CTRL_VOLUME && req->wLength == 2) {
        int16_t v = (int16_t)tu_unaligned_read16(buf);
        g_vol[ch] = v < VOL_MIN ? VOL_MIN : v > 0 ? 0 : v;
        apply_volume();
        return true;
    }
    return false;
}

bool tud_audio_get_req_entity_cb(uint8_t rhport, tusb_control_request_t const *p_request) {
    audio_control_request_t const *req = (audio_control_request_t const *)p_request;
    if (req->bEntityID == UAC_CLOCK)
        return clock_get(rhport, req);
    if (req->bEntityID == UAC_SPK_FU)
        return fu_get(rhport, req);
    return false;
}

bool tud_audio_set_req_entity_cb(uint8_t rhport, tusb_control_request_t const *p_request, uint8_t *buf) {
    (void)rhport;
    audio_control_request_t const *req = (audio_control_request_t const *)p_request;
    if (req->bEntityID == UAC_CLOCK)
        return clock_set(req, buf);
    if (req->bEntityID == UAC_SPK_FU)
        return fu_set(req, buf);
    return false;
}

// ---------------------------------------------------------------- streams
static void stream(uint8_t itf, bool on) {
    if (itf == ITF_AUDIO_SPK)
        uac_tx_start(on);
    if (itf == ITF_AUDIO_MIC) {
        g_mic_on = on;
        uac_rx_start(on);
    }
}

bool tud_audio_set_itf_cb(uint8_t rhport, tusb_control_request_t const *p_request) {   // every alternate, 0 too
    (void)rhport;
    stream(tu_u16_low(tu_le16toh(p_request->wIndex)), tu_u16_low(tu_le16toh(p_request->wValue)) != 0);
    return true;
}

// TinyUSB 0.18.0 (pico-sdk 2.3.1) leaves an isochronous endpoint's buffer as it was when the PC leaves the streaming
// alternate: a packet the PC never fetched stays marked available, and when the PC selects the alternate again, the
// first transfer finds it so and panics ("ep 85 was already available"; dcd_edpt_iso_activate does not clear it).
// Windows does that while it starts the sound card, and the bench Pico restarted every second or two. TinyUSB calls
// this before it arms the endpoint again, and the PC polls no endpoint of alternate 0: the buffer is free here.
// Known as pico-sdk issue 2236; TinyUSB 0.19.0 fixed it (pull request 2937): with a later TinyUSB this can go.
static void ep_free(uint8_t itf) {
    if (itf == ITF_AUDIO_MIC)
        usb_dpram->ep_buf_ctrl[UAC_EP_IN & 0x0Fu].in = 0;
    else if (itf == ITF_AUDIO_SPK)
        usb_dpram->ep_buf_ctrl[UAC_EP_OUT & 0x0Fu].out = 0;
}

bool tud_audio_set_itf_close_EP_cb(uint8_t rhport, tusb_control_request_t const *p_request) {
    (void)rhport;
    uint8_t itf = tu_u16_low(tu_le16toh(p_request->wIndex));
    ep_free(itf);
    stream(itf, false);
    return true;
}

// The PC's packet: read it at once, the FIFO only passes it on.
bool tud_audio_rx_done_pre_read_cb(uint8_t rhport, uint16_t n_bytes_received, uint8_t func_id, uint8_t ep_out,
                                   uint8_t cur_alt_setting) {
    (void)rhport;
    (void)func_id;
    (void)ep_out;
    (void)cur_alt_setting;
    int16_t buf[UAC_EP_SZ / 2];
    uint16_t n = tud_audio_read(buf, n_bytes_received < sizeof buf ? n_bytes_received : (uint16_t)sizeof buf);
    uac_tx_push(buf, (int)(n / 2));
    return true;
}

// ---------------------------------------------------------------- the USB interrupt (hal_rp2350.c, usb_worker)
void usb_audio_task(void) {
    uint64_t now = hal_us();
    bool live = codec_running();
    if (!live)
        uac_tx_drain(now);   // the bench: nobody on core 1 takes the PC's audio
    if (!g_mic_on || !tud_audio_mounted())
        return;
    tu_fifo_t *ff = tud_audio_get_ep_in_ff();
    int room = (int)(tu_fifo_remaining(ff) / 2);
    while (room > 0) {
        int16_t buf[64];
        int n = uac_rx_pull(buf, room < 64 ? room : 64, live, now);
        if (n <= 0)
            break;
        tud_audio_write(buf, (uint16_t)(2 * n));
        room -= n;
    }
}

void usb_audio_stop(void) {
    stream(ITF_AUDIO_MIC, false);
    stream(ITF_AUDIO_SPK, false);
}

void usb_audio_init(void) {
    uac_init(&g_app.con);
    apply_volume();
}
