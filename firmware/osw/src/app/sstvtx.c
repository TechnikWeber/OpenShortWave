// Sending SSTV pictures, see sstvtx.h.
// SPDX-License-Identifier: MIT
#include "sstvtx.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "bands.h"
#include "beacon.h"
#include "hal.h"
#include "pics.h"
#include "tx.h"

#define START_MS 500u     // the protection has taken the request by then
#define SPARE_MS 1000u    // the relays, the drive and the fade besides the picture itself

static struct {
    bool busy, seen;      // requested; ... and seen on its way
    bool whole;
    int8_t id;
    uint32_t t_req, sent;
    const char *why;      // of sstvtx_stop, then of the end
} T;

float sstvtx_w(void) {
    const osw_radio *r = &g_app.radio;
    const osw_band *b = bands_get(bands_find(r->region, radio_tx_hz(r)));
    float w = g_app.set.sstv_dw * 0.1f;
    if (b && b->tx_bank >= 0) {
        float lim = g_app.set.max_pep_dw[(b->flags & BAND_F_CB) ? OSW_BANK_COUNT : b->tx_bank] * 0.1f;
        w = w < lim ? w : lim;
    }
    return w;
}

const char *sstvtx_check(int id) {
    static char t[64];
    const osw_radio *r = &g_app.radio;
    const sstv_mode *m = sstv_get(id);
    if (!m)
        return "no such mode";
    if (T.busy)
        return "a picture is on the air already";
    if (r->mode != MODE_USB && r->mode != MODE_LSB && r->mode != MODE_DIGU && r->mode != MODE_DIGL)
        return "SSTV is sent in USB or LSB";
    if (!settings_call(&g_app.set))
        return "set your callsign first (set callsign)";
    if (beacon_running())
        return "the WSPR beacon runs (wspr stop)";
    uint32_t need = (sstv_ms(m) + SPARE_MS + 999u) / 1000u;
    if (g_app.set.tx_timeout_s < need) {
        snprintf(t, sizeof t, "tx_timeout is too short for %s: %u s at least", m->name, (unsigned)need);
        return t;
    }
    if (pics_busy())
        return "a picture is being written into the flash";
    hal_lock();
    txg_reason why = txg_check(&g_app.txg, TXSRC_SSTV, radio_tx_hz(r));
    hal_unlock();
    return why == TXR_OK ? NULL : txg_reason_text(why);
}

static void event(const char *state) {
    out_t *o = app_event_begin("sstv");
    if (!o)
        return;
    out_str(o, "state", state);
    out_str(o, "mode", sstv_get(T.id)->key);
    if (T.why)
        out_str(o, "why", T.why);
    out_end(o, 0);
}

const char *sstvtx_start(const uint16_t *img, int id) {
    const char *no = img ? sstvtx_check(id) : "there is no picture";
    if (no)
        return no;
    tx_sstv_set(img, id, sstvtx_w());
    bool fw;
    txg_reason why = app_tx_request(TXSRC_SSTV, true, &fw);
    if (why != TXR_OK || fw)
        return fw ? "this firmware does not transmit" : txg_reason_text(why);
    T.busy = true;
    T.seen = T.whole = false;
    T.id = (int8_t)id;
    T.t_req = hal_ms();
    T.why = NULL;
    event("sending");
    return NULL;
}

void sstvtx_stop(const char *why) {
    if (!T.busy)
        return;
    if (!T.why)
        T.why = why;
    bool fw;
    app_tx_request(TXSRC_SSTV, false, &fw);
}

void sstvtx_poll(void) {
    if (!T.busy)
        return;
    tx_sstv_view v;
    tx_sstv_get(&v);
    hal_lock();
    bool ours = g_app.txg.src == TXSRC_SSTV && g_app.txg.state != TXS_RX;
    txg_reason last = g_app.txg.last;
    hal_unlock();
    T.seen = T.seen || ours;
    T.whole = T.whole || (T.seen && v.whole);
    if (ours || (!T.seen && hal_ms() - T.t_req < START_MS))
        return;
    T.busy = false;
    if (T.whole) {
        T.sent++;
        T.why = NULL;
    } else if (last != TXR_OK) {
        T.why = txg_reason_text(last);
    } else if (!T.why) {
        T.why = "the operator took over";
    }
    event(T.whole ? "sent" : "ended early");
}

bool sstvtx_busy(void) {
    return T.busy;
}

void sstvtx_get(sstvtx_status *s) {
    const sstv_mode *m = sstv_get(T.id);
    tx_sstv_view v;
    tx_sstv_get(&v);
    memset(s, 0, sizeof *s);
    s->busy = T.busy;
    s->on = T.busy && v.on;
    s->id = T.id;
    s->line = s->on ? v.line : -1;
    s->sent = T.sent;
    s->why = T.why;
    if (m) {
        uint32_t ms = sstv_ms(m), at = s->on ? v.ms : 0u;
        s->lines = (int16_t)m->lines;
        s->left_s = (uint16_t)(at < ms ? (ms - at + 500u) / 1000u : 0u);
    }
}

void sstvtx_init(void) {
    memset(&T, 0, sizeof T);
    T.id = -1;
}
