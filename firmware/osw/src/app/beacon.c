// SPDX-License-Identifier: MIT
#include "beacon.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "bands.h"
#include "hal.h"
#include "tx.h"
#include "wspr.h"

#define SLOT_MS 120000u
#define LATE_MS 500u        // a slot whose second 1 passed longer ago than this is left out
#define AUDIO_LO 1420.0f    // the tones' middle: inside 1400 to 1600 Hz with the four tones
#define AUDIO_HI 1580.0f

static struct {
    bcn_state st;
    uint8_t sym[WSPR_SYMBOLS];   // core 1 reads them while the beacon sends
    int band;
    uint32_t dial_hz;
    float audio_hz;
    int dbm;
    int64_t slot_done;           // the last slot decided
    uint32_t seed;
    uint32_t sent, max, skipped, refused;
    uint32_t t_req;              // hal_ms of the request
    bool seen_on;                // the protection has taken the request
    const char *why;
} B;

static const char *g_stop_operator = "the operator transmitted";

void beacon_stop(const char *why) {
    if (B.st == BCN_SEND) {
        bool fw;
        app_tx_request(TXSRC_BEACON, false, &fw);
    }
    if (B.st != BCN_OFF) {
        B.st = BCN_OFF;
        B.why = why;
        out_t *o = app_event_begin("wspr");
        if (o) {
            out_str(o, "state", "off");
            out_str(o, "why", why ? why : "");
            out_uint(o, "sent", B.sent);
            out_end(o, 0);
        }
    }
}

static uint32_t mix(uint32_t x) {
    x ^= x >> 16;
    x *= 0x7FEB352Du;
    x ^= x >> 15;
    x *= 0x846CA68Bu;
    x ^= x >> 16;
    return x;
}

static bool pick(int64_t slot) {
    return mix((uint32_t)slot ^ B.seed) % 100u < (uint32_t)g_app.set.wspr_pct;
}

const char *beacon_start(int band, uint32_t n_max, float audio_hz) {
    const osw_settings *s = &g_app.set;
    osw_radio *r = &g_app.radio;
    if (B.st != BCN_OFF)
        return "the beacon runs already (wspr stop)";
    int64_t utc;
    if (!app_utc_ms(&utc))
        return "the clock is not set (time, or the PC sets it)";
    if (!s->callsign[0] || !strcmp(s->callsign, "N0CALL"))
        return "set your callsign first (set callsign)";
    wspr_err e = wspr_encode(s->callsign, s->locator, s->wspr_dbm, B.sym);
    if (e != WSPR_OK)
        return wspr_err_text(e);
    if (band < 0)
        band = bands_find(r->region, radio_rx_hz(r));
    const osw_band *b = bands_get(band);
    if (!b || !b->wspr_hz || b->tx_bank < 0)
        return "the beacon sends on 80, 40, 20 and 10 m: tune to one, or give band=";
    float limit = s->max_pep_dw[b->tx_bank] * 0.1f;
    if (wspr_dbm_w(s->wspr_dbm) > limit * 1.024f) {   // 0.1 dB of slack, as wspr_dbm_at_most
        static char m[80];
        snprintf(m, sizeof m, "wspr_dbm %u is above the band's limit of %.1f W: %d dBm at most", s->wspr_dbm,
                 (double)limit, wspr_dbm_at_most(limit));
        return m;
    }
    if (s->tx_timeout_s * 1000u < WSPR_LEN_MS + 5000u)
        return "tx_timeout is shorter than a WSPR transmission: 116 s at least";
    if (g_app.locked && (radio_tx_hz(r) != b->wspr_hz || r->mode != MODE_DIGU))
        return "the tuning is locked (lock off)";
    hal_lock();
    txg_reason why = txg_check(&g_app.txg, TXSRC_BEACON, b->wspr_hz + 1500u);
    hal_unlock();
    if (why != TXR_OK && why != TXR_BUSY && why != TXR_HOT)
        return txg_reason_text(why);
    // the band's WSPR dial in DIGU, transmitting there
    radio_set_split(r, false);
    radio_set_xit(r, false, 0);
    radio_set_mode(r, MODE_DIGU);
    radio_set_vfo(r, r->cur, b->wspr_hz);
    B.band = band;
    B.dial_hz = b->wspr_hz;
    B.seed = mix((uint32_t)hal_us() ^ (uint32_t)(utc / 1000));
    B.audio_hz = audio_hz > 0.0f ? audio_hz : AUDIO_LO + (float)(mix(B.seed + 1u) % 161u);
    B.dbm = s->wspr_dbm;
    B.max = n_max;
    B.sent = B.skipped = B.refused = 0;
    B.slot_done = -1;
    B.why = NULL;
    B.st = BCN_WAIT;
    return NULL;
}

static bool tuned_away(void) {
    const osw_radio *r = &g_app.radio;
    return radio_tx_hz(r) != B.dial_hz || r->mode != MODE_DIGU;
}

static void send(void) {
    tx_beacon_set(B.sym, B.audio_hz - 1.5f * WSPR_TONE_HZ, wspr_dbm_w(B.dbm));
    bool fw;
    txg_reason why = app_tx_request(TXSRC_BEACON, true, &fw);
    if (fw) {
        beacon_stop("this firmware does not transmit");
        return;
    }
    if (why == TXR_BUSY || why == TXR_HOT) {   // the next slot may do
        B.refused++;
        B.why = txg_reason_text(why);
        return;
    }
    if (why != TXR_OK) {
        beacon_stop(txg_reason_text(why));
        return;
    }
    B.st = BCN_SEND;
    B.t_req = hal_ms();
    B.seen_on = false;
}

void beacon_poll(void) {
    if (B.st == BCN_OFF)
        return;
    uint32_t now = hal_ms();
    if (tuned_away()) {   // the operator tuned: the beacon is over (a transmission fades out)
        beacon_stop("the dial or the mode changed");
        return;
    }
    if (B.st == BCN_SEND) {
        hal_lock();
        bool ours = g_app.txg.src == TXSRC_BEACON && g_app.txg.state != TXS_RX;
        txg_reason last = g_app.txg.last;
        hal_unlock();
        if (ours) {
            B.seen_on = true;
            return;
        }
        if (!B.seen_on && now - B.t_req < 500u)   // not begun yet
            return;
        if (now - B.t_req + 2000u < WSPR_LEN_MS) {   // ended early: a trip, the operator
            beacon_stop(last != TXR_OK ? txg_reason_text(last) : g_stop_operator);
            return;
        }
        B.sent++;
        B.st = BCN_WAIT;
        if (B.max && B.sent >= B.max)
            beacon_stop("done");
        return;
    }
    int64_t utc;
    if (!app_utc_ms(&utc)) {
        beacon_stop("the clock is not set");
        return;
    }
    int64_t slot = utc / SLOT_MS;
    uint32_t t = (uint32_t)(utc % SLOT_MS);
    if (slot == B.slot_done || t < WSPR_START_MS)
        return;
    B.slot_done = slot;
    if (t > WSPR_START_MS + LATE_MS)   // begun late (the start, a busy moment): the next one
        return;
    if (!pick(slot)) {
        B.skipped++;
        return;
    }
    send();
}

bool beacon_running(void) {
    return B.st != BCN_OFF;
}

void beacon_get(bcn_status *s) {
    memset(s, 0, sizeof *s);
    s->state = B.st;
    s->why = B.why;
    s->sent = B.sent;
    s->max = B.max;
    s->next_s = -1;
    if (B.st == BCN_OFF)
        return;
    const osw_band *b = bands_get(B.band);
    s->band = b ? b->name : NULL;
    s->dial_hz = B.dial_hz;
    s->audio_hz = B.audio_hz;
    s->dbm = B.dbm;
    s->symbol = B.st == BCN_SEND ? tx_beacon_symbol() : -1;
    int64_t utc;
    if (app_utc_ms(&utc)) {   // the next slot the beacon picks (pick() is a function of the slot): 12 h ahead at most
        int64_t slot = utc / SLOT_MS;
        if (utc % SLOT_MS >= (int64_t)WSPR_START_MS)
            slot++;   // this slot's decision is made
        for (int k = 0; k < 360; k++, slot++)
            if (pick(slot)) {
                s->next_s = (int32_t)((slot * (int64_t)SLOT_MS + WSPR_START_MS - utc + 999) / 1000);
                break;
            }
    }
}

// ---------------------------------------------------------------- console
static void out_status(out_t *o) {
    static const char *const st[] = {"off", "waiting", "sending"};
    bcn_status s;
    beacon_get(&s);
    const osw_settings *set = &g_app.set;
    char call[7] = "";
    if (!wspr_call6(set->callsign, call))
        call[0] = '\0';
    out_str(o, "state", st[s.state]);
    out_str(o, "callsign", set->callsign);
    char loc[5];
    memcpy(loc, set->locator, 4);
    loc[4] = '\0';
    out_str(o, "locator", loc);
    out_uint(o, "dbm", s.state != BCN_OFF ? (unsigned)s.dbm : set->wspr_dbm);
    out_float(o, "w", wspr_dbm_w(s.state != BCN_OFF ? s.dbm : set->wspr_dbm), 3);
    out_uint(o, "pct", set->wspr_pct);
    if (s.state != BCN_OFF) {
        out_str(o, "band", s.band ? s.band : "?");
        out_uint(o, "dial_hz", s.dial_hz);
        out_float(o, "audio_hz", s.audio_hz, 1);
        out_uint(o, "f_hz", (uint32_t)lroundf((float)s.dial_hz + s.audio_hz));
        if (s.state == BCN_SEND)
            out_int(o, "symbol", s.symbol);
        else
            out_int(o, "next_s", s.next_s);
    }
    out_uint(o, "sent", s.sent);
    if (s.max)
        out_uint(o, "max", s.max);
    out_uint(o, "skipped", B.skipped);
    out_uint(o, "refused", B.refused);
    if (s.why)
        out_str(o, "why", s.why);
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_status(o);
    return 0;
}

static int c_start(out_t *o, int argc, char **argv) {
    static const char u[] = "usage: wspr start [band=<name>] [n=<transmissions>] [hz=<1420-1580>]";
    long n = 0;
    double hz = 0.0;
    int band = -1;
    const char *bs = arg_kv(argc, argv, "band");
    if (bs && (band = bands_by_name(bs)) < 0) {
        out_errorf(o, "%s", u);
        return -1;
    }
    if ((arg_kv(argc, argv, "n") && (!arg_long(argc, argv, "n", &n) || n < 1 || n > 100000)) ||
        (arg_kv(argc, argv, "hz") && (!arg_double(argc, argv, "hz", &hz) || hz < AUDIO_LO || hz > AUDIO_HI))) {
        out_errorf(o, "%s", u);
        return -1;
    }
    const char *why = beacon_start(band, (uint32_t)n, (float)hz);
    if (why) {
        out_errorf(o, "wspr start: %s", why);
        return 1;
    }
    out_status(o);
    return 0;
}

static int c_stop(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    beacon_stop("wspr stop");
    out_status(o);
    return 0;
}

static const cons_cmd k_wspr[] = {
    {"status", "", "the beacon: its message, frequency, the next slot, what it sent", c_status},
    {"start", "[band=<name>] [n=<count>] [hz=<1420-1580>]", "send WSPR in wspr_pct of the even minutes", c_start},
    {"stop", "", "stop the beacon (a transmission fades out)", c_stop},
};
static const cons_group g_wspr = {"wspr", "the WSPR beacon (set callsign, locator, wspr_dbm, wspr_pct)", k_wspr,
                                  (int)(sizeof k_wspr / sizeof k_wspr[0])};

void beacon_init(cons *con) {
    memset(&B, 0, sizeof B);
    B.slot_done = -1;
    if (con)
        cons_add(con, &g_wspr);
}
