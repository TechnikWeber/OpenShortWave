// Settings and calibration blocks, see settings.h.
// SPDX-License-Identifier: MIT
#include "settings.h"

#include <stddef.h>
#include <string.h>

#include "si5351.h"
#include "util.h"
#include "wspr.h"

#define HDR_CRC_END (offsetof(set_header, crc) + sizeof(uint32_t))

void settings_default(osw_settings *s) {
    memset(s, 0, sizeof *s);
    osw_strlcpy(s->callsign, "N0CALL", sizeof s->callsign);
    s->language = 0;
    s->region = 1;
    s->theme = 0;
    s->backlight = 80;
    s->stages_fitted = 0;
    s->tx11_enabled = 0;
    s->tx_timeout_s = 180;
    settings_powers(s, g_brd);
    key_config kc;
    keys_default_config(&kc);
    memcpy(s->key_map, kc.map, sizeof s->key_map);
    s->key_long_ms = kc.long_ms;
    s->key_double_ms = kc.double_ms;
    s->enc_dir = 1;
    s->enc_div = 4;
    s->key_as_ptt = 0;
    s->vfo_hz[0] = 14074000;
    s->vfo_hz[1] = 7074000;
    s->vfo = 0;
    s->mode = 1;   // USB, as FT8 on 20 m
    s->keyer = 0;
    s->cw_wpm = 20;
    s->tx_audio = 0;
    s->mic_gain_db = 10;
    s->cw_hang_ms = 500;
    s->sidetone = 30;
    osw_strlcpy(s->cw_mem[0], "CQ CQ CQ DE # # # K", sizeof s->cw_mem[0]);
    osw_strlcpy(s->cw_mem[1], "UR RST 599 599 BK", sizeof s->cw_mem[1]);
    osw_strlcpy(s->cw_mem[2], "TU 73 DE # <SK>", sizeof s->cw_mem[2]);
    osw_strlcpy(s->cw_mem[3], "QRL?", sizeof s->cw_mem[3]);
    s->monitor = 0;
    s->comp_db = 0;
    s->vox = 0;
    s->vox_db = 30;
    s->anti_vox_db = 10;
    s->vox_hang_ms = 700;
    s->wspr_pct = 20;
    s->ft8_hz = 1500;
    s->ft8_auto = 1;
    s->sstv_mode = 0;   // Martin 1
    s->sstv_keep = 1;
    s->follow = 1;
    s->cb_knob = 1;
    s->knob_quiet = 1;
}

void settings_powers(osw_settings *s, const osw_board *b) {
    for (int i = 0; i <= OSW_BANK_COUNT; i++)
        s->max_pep_dw[i] = b->pep_dw;
    s->tune_dw = b->tune_dw;
    s->ft8_dw = b->ft8_dw;
    s->sstv_dw = b->sstv_dw;
    s->wspr_dbm = b->wspr_dbm;
}

static void at_most(uint16_t *dw, float w) {
    uint16_t top = (uint16_t)(10.0f * w + 0.5f);
    if (*dw > top)
        *dw = top;
}

void settings_fit(osw_settings *s, const osw_board *b) {
    float rated = b->lim->p_rated_w;
    for (int i = 0; i <= OSW_BANK_COUNT; i++)
        at_most(&s->max_pep_dw[i], rated);
    at_most(&s->tune_dw, b->tune_max_w);
    at_most(&s->ft8_dw, rated);
    at_most(&s->sstv_dw, rated);
    int dbm = wspr_dbm_at_most(rated);
    if (s->wspr_dbm > dbm)
        s->wspr_dbm = (uint8_t)dbm;
}

void cal_default(osw_cal *c) {
    memset(c, 0, sizeof *c);
    c->xtal_ppb = 0;
    c->touch_valid = 0;
    for (int i = 0; i < OSW_BANK_COUNT; i++) {
        c->rx_iq_gain[i] = 1.0f;
        c->rx_iq_phase[i] = 0.0f;
        c->fwd_gain[i] = 1.0f;
    }
    for (int i = 0; i < 4; i++) {
        c->ads_gain[i] = 1.0f;
        c->ads_offset[i] = 0.0f;
    }
    c->venv_gain = 1.0f;
}

static uint32_t block_crc(const void *blob, size_t size) {
    const uint8_t *p = blob;
    return osw_crc32(0, p + HDR_CRC_END, size - HDR_CRC_END);
}

void set_seal(void *blob, uint32_t magic, uint16_t version, size_t size, uint32_t seq) {
    set_header *h = blob;
    h->magic = magic;
    h->version = version;
    h->size = (uint16_t)size;
    h->seq = seq;
    h->crc = block_crc(blob, size);
}

bool set_valid(const void *blob, size_t avail, uint32_t magic) {
    if (!blob || avail < sizeof(set_header))
        return false;
    set_header h;
    memcpy(&h, blob, sizeof h);
    if (h.magic != magic || h.size < sizeof(set_header) || h.size > avail)
        return false;
    return block_crc(blob, h.size) == h.crc;
}

bool set_load(void *dst, size_t dst_size, const void *stored, size_t avail, uint32_t magic) {
    if (!set_valid(stored, avail, magic))
        return false;
    set_header h;
    memcpy(&h, stored, sizeof h);
    size_t n = h.size < dst_size ? h.size : dst_size;
    memcpy(dst, stored, n);
    // the header now describes the stored block; make it describe dst
    set_header *d = dst;
    d->size = (uint16_t)dst_size;
    return true;
}

int set_pick(const void *a, const void *b, size_t avail, uint32_t magic) {
    bool va = set_valid(a, avail, magic), vb = set_valid(b, avail, magic);
    if (!va && !vb)
        return -1;
    if (va != vb)
        return va ? 0 : 1;
    set_header ha, hb;
    memcpy(&ha, a, sizeof ha);
    memcpy(&hb, b, sizeof hb);
    return (int32_t)(hb.seq - ha.seq) > 0 ? 1 : 0;   // wraps safely
}

double cal_xtal_hz(const osw_cal *c) {
    return SI_XTAL_HZ * (1.0 + c->xtal_ppb * 1e-9);
}

bool settings_call(const osw_settings *s) {
    return s->callsign[0] && strcmp(s->callsign, "N0CALL");
}
