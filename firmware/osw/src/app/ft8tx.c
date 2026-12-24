// FT8 in the radio, transmitting, see ft8tx.h. The messages and their order are the FT8 protocol's (its standard
// messages as ft8_lib packs them); the sequence is written for this radio, no code of another program taken over.
// SPDX-License-Identifier: MIT
#include "ft8tx.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#include "app.h"
#include "bands.h"
#include "beacon.h"
#include "ft8/constants.h"
#include "ft8/encode.h"
#include "ft8/message.h"
#include "hal.h"
#include "qlog.h"
#include "tx.h"
#include "util.h"

#define LEAD_MS 100                  // the request this much before: the relays and the drive take some 10 ms

// FT8: symbol 0 0.5 s into the slot of 15 s, 79 symbols of 0.16 s (12.64 s), GFSK with BT 2, ramps of 20 ms. FT4:
// its first symbol, the ramp R, 0.452 s into the slot of 7.5 s (the first Costas array at 0.5 s), 105 symbols of
// 48 ms (5.04 s), BT 1, the amplitude rising over R and falling over the last R. A transmission begins at most
// late_ms into its slot, and waits for the decodes of the slot before up to 0.3 s before that.
typedef struct {
    int slot_ms, start_ms, msg_ms, late_ms;
    uint16_t nn, sps, ramp;   // symbols; samples a symbol and of each ramp at the transmitter's 15625 Hz
    float step_hz, bt;
    uint8_t log_mode;
} txp_def;
static const txp_def k_txp[2] = {
    {15000, 500, FT8_NN * 160, 2000, FT8_NN, 2500, 2500 / 8, 6.25f, 2.0f, QLOG_FT8},
    {7500, 452, FT4_NN * 48, 1000, FT4_NN, 750, 750, 20.833333f, 1.0f, QLOG_FT4},
};
#define TP (&k_txp[T.proto])
#define SLOT_MS (TP->slot_ms)
#define START_MS (TP->start_ms)
#define MSG_MS (TP->msg_ms)
#define LATE_MS (TP->late_ms)
#define WAIT_MS (TP->late_ms - 300)
#define NN_MAX (FT4_NN > FT8_NN ? FT4_NN : FT8_NN)
#define MAX_CQ 12
#define MAX_MSG 5
#define MAX_END 3

typedef enum { E_IDLE = 0, E_WAIT, E_SEND } engine;

typedef enum { X_NONE = 0, X_GRID, X_RPT, X_RRPT, X_RRR, X_RR73, X_73, X_OTHER } x_kind;

typedef struct {   // a decoded message, word by word
    bool cq;
    char to[14], de[14];   // a hashed callsign without its brackets
    char extra[8];
    x_kind kind;
    int rpt;
} parts;

static struct {
    ft8q_step step;
    engine st;
    int proto;                   // FT8RX_FT8, FT8RX_FT4: the decoder's when it began
    char their[12], grid[5];
    int report_sent, report_rcvd;
    char msg[FT8RX_TEXT];        // the next message, or the one on the air
    char air[FT8RX_TEXT];        // the one on the air
    uint8_t tones[NN_MAX];       // the next message's tones
    uint8_t air_tones[NN_MAX];   // the tones on the air: core 1 reads them
    int parity;
    int tries;
    bool again;                  // RR73, 73: the other station repeated its message, ours goes out once more
    bool logged;
    int64_t t_on;                // the QSO's first message [UTC ms]
    int64_t heard;               // the last slot whose decodes were looked at
    uint32_t dial_hz;
    osw_mode mode;
    float w;                     // the power of this transmission
    int64_t tx_slot;
    uint32_t t_req, t_end;       // hal_ms of the request, and of the message's end
    bool seen_on;
    uint32_t sent, qsos, refused;
    const char *why;
} T;

const char *ft8tx_step_name(ft8q_step s) {
    static const char *const n[FT8Q_COUNT] = {"idle", "cq", "call", "report", "rreport", "rr73", "73"};
    return (unsigned)s < FT8Q_COUNT ? n[s] : "?";
}

// ---------------------------------------------------------------- the messages
static const char *me(void) {   // the settings' callsign in capitals, as FT8 sends it
    static char c[sizeof g_app.set.callsign];
    size_t i = 0;
    for (; i + 1 < sizeof c && g_app.set.callsign[i]; i++)
        c[i] = (char)toupper((unsigned char)g_app.set.callsign[i]);
    c[i] = '\0';
    return c;
}

static bool is_grid(const char *g) {
    return strlen(g) == 4 && g[0] >= 'A' && g[0] <= 'R' && g[1] >= 'A' && g[1] <= 'R' && isdigit((unsigned char)g[2]) &&
           isdigit((unsigned char)g[3]) && strcmp(g, "RR73");
}

static void my_grid(char g[5]) {   // the settings' locator, its first four characters; "" when it is none
    for (int i = 0; i < 4; i++)
        g[i] = (char)toupper((unsigned char)g_app.set.locator[i]);
    g[4] = '\0';
    if (!is_grid(g))
        g[0] = '\0';
}

static bool same(const char *a, const char *b) {
    return a[0] && !strcmp(a, b);
}

static bool has_digit(const char *s) {
    for (; *s; s++)
        if (isdigit((unsigned char)*s))
            return true;
    return false;
}

static bool all_digits(const char *s) {
    if (!*s)
        return false;
    for (; *s; s++)
        if (!isdigit((unsigned char)*s))
            return false;
    return true;
}

static void strip(char *dst, const char *w, size_t n) {   // "<Q1ABCDE>" -> "Q1ABCDE"
    size_t len = strlen(w);
    if (len >= 2 && w[0] == '<' && w[len - 1] == '>') {
        w++;
        len -= 2;
    }
    if (len >= n)
        len = n - 1;
    memcpy(dst, w, len);
    dst[len] = '\0';
}

static bool parse(const char *text, parts *p) {
    char w[5][14];
    int n = 0;
    memset(p, 0, sizeof *p);
    for (const char *s = text; *s && n < 5;) {
        while (*s == ' ')
            s++;
        size_t k = 0;
        while (s[k] && s[k] != ' ')
            k++;
        if (!k)
            break;
        if (k >= sizeof w[0])
            return false;
        memcpy(w[n], s, k);
        w[n++][k] = '\0';
        s += k;
    }
    if (n < 2)
        return false;
    int i;
    if (!strcmp(w[0], "CQ")) {   // CQ <call> [grid], CQ DX <call> [grid], CQ 123 <call> [grid]
        p->cq = true;
        strcpy(p->to, "CQ");
        i = n >= 3 && (!has_digit(w[1]) || all_digits(w[1])) ? 2 : 1;
        strip(p->de, w[i++], sizeof p->de);
    } else {
        strip(p->to, w[0], sizeof p->to);
        strip(p->de, w[1], sizeof p->de);
        i = 2;
    }
    if (i >= n) {
        p->kind = X_NONE;
        return true;
    }
    const char *x = w[i];
    osw_strlcpy(p->extra, x, sizeof p->extra);
    if (!strcmp(x, "RRR"))
        p->kind = X_RRR;
    else if (!strcmp(x, "RR73"))
        p->kind = X_RR73;
    else if (!strcmp(x, "73"))
        p->kind = X_73;
    else if (is_grid(x))
        p->kind = X_GRID;
    else if ((x[0] == '+' || x[0] == '-') && isdigit((unsigned char)x[1]) && isdigit((unsigned char)x[2]) && !x[3])
        p->kind = X_RPT, p->rpt = atoi(x);
    else if (x[0] == 'R' && (x[1] == '+' || x[1] == '-') && isdigit((unsigned char)x[2]) &&
             isdigit((unsigned char)x[3]) && !x[4])
        p->kind = X_RRPT, p->rpt = atoi(x + 1);
    else
        p->kind = X_OTHER;
    return true;
}

static bool callsign_known(const char *c) {   // a hashed callsign not heard in full is "..."
    return c[0] && !strchr(c, '.') && strlen(c) <= 11;
}

static void compose(ft8q_step st, char *out, size_t n) {
    char g[5];
    my_grid(g);
    const char *sep = g[0] ? " " : "";
    switch (st) {
    case FT8Q_CQ:
        snprintf(out, n, "CQ %s%s%s", me(), sep, g);
        break;
    case FT8Q_CALL:
        snprintf(out, n, "%s %s%s%s", T.their, me(), sep, g);
        break;
    case FT8Q_REPORT:
        snprintf(out, n, "%s %s %+03d", T.their, me(), T.report_sent);
        break;
    case FT8Q_RREPORT:
        snprintf(out, n, "%s %s R%+03d", T.their, me(), T.report_sent);
        break;
    case FT8Q_RR73:
        snprintf(out, n, "%s %s RR73", T.their, me());
        break;
    case FT8Q_73:
        snprintf(out, n, "%s %s 73", T.their, me());
        break;
    default:
        out[0] = '\0';
        break;
    }
}

static bool encode(const char *text, uint8_t tones[NN_MAX]) {
    ftx_message_t m;
    ftx_message_init(&m);
    if (ftx_message_encode(&m, NULL, text) != FTX_MESSAGE_RC_OK)
        return false;
    if (T.proto == FT8RX_FT4)
        ft4_encode(m.payload, tones);
    else
        ft8_encode(m.payload, tones);
    return true;
}

// ---------------------------------------------------------------- the sequence
static int max_of(ft8q_step s) {
    return s == FT8Q_CQ ? MAX_CQ : s == FT8Q_RR73 || s == FT8Q_73 ? MAX_END : MAX_MSG;
}

static void event(const char *state) {
    out_t *o = app_event_begin("ft8tx");
    if (!o)
        return;
    out_str(o, "state", state);
    out_str(o, "step", ft8tx_step_name(T.step));
    if (T.their[0])
        out_str(o, "their", T.their);
    if (!strcmp(state, "sending"))
        out_str(o, "msg", T.air);
    if (!strcmp(state, "off"))
        out_str(o, "why", T.why ? T.why : "");
    out_end(o, 0);
}

void ft8tx_stop(const char *why) {
    if (T.st == E_SEND) {
        bool fw;
        app_tx_request(TXSRC_DIGI, false, &fw);
    }
    if (T.st != E_IDLE || T.step != FT8Q_IDLE) {
        T.st = E_IDLE;
        T.step = FT8Q_IDLE;
        T.why = why;
        event("off");
    }
}

static void finish(const char *why) {   // the sequence is over; a transmission under way ends as it would
    T.step = FT8Q_IDLE;
    T.why = why;
    if (T.st != E_SEND)
        T.st = E_IDLE;
    event("off");
}

static void go(ft8q_step st) {
    T.step = st;
    T.tries = 0;
    T.again = false;
    compose(st, T.msg, sizeof T.msg);
    if (!encode(T.msg, T.tones))
        ft8tx_stop("the message cannot be coded (the callsign or the locator)");
}

static void new_qso(const char *their) {
    osw_strlcpy(T.their, their, sizeof T.their);
    T.grid[0] = '\0';
    T.report_sent = T.report_rcvd = FT8TX_NO_RPT;
    T.logged = false;
    int64_t utc;
    T.t_on = app_utc_ms(&utc) ? utc : 0;
}

static float power_w(void) {
    const osw_band *b = bands_get(bands_find(g_app.radio.region, T.dial_hz));
    float w = g_app.set.ft8_dw * 0.1f;
    if (b && b->tx_bank >= 0) {
        float lim = g_app.set.max_pep_dw[(b->flags & BAND_F_CB) ? OSW_BANK_COUNT : b->tx_bank] * 0.1f;
        if (w > lim)
            w = lim;
    }
    return w;
}

static void log_qso(void) {
    if (T.logged)
        return;
    qlog_rec r;
    memset(&r, 0, sizeof r);
    r.mode = TP->log_mode;
    r.pwr_w = (uint8_t)lroundf(osw_clampf(power_w(), 0.0f, 255.0f));
    r.t_on = (uint32_t)(T.t_on / 1000);
    r.f_hz = T.dial_hz + g_app.set.ft8_hz;
    r.rst_sent = (int8_t)(T.report_sent != FT8TX_NO_RPT ? T.report_sent : QLOG_NO_RST);
    r.rst_rcvd = (int8_t)(T.report_rcvd != FT8TX_NO_RPT ? T.report_rcvd : QLOG_NO_RST);
    memcpy(r.grid, T.grid, strlen(T.grid) < 4 ? strlen(T.grid) : 4);
    memcpy(r.call, T.their, strlen(T.their) < sizeof r.call ? strlen(T.their) : sizeof r.call);
    T.logged = qlog_add(&r);
    if (T.logged) {
        T.qsos++;
        event("logged");
    }
}

// Their message to us (or a CQ answered by hand): our answer in the next slot.
static void advance(const parts *p, int snr, int64_t slot) {
    bool same_qso = T.step != FT8Q_IDLE && same(p->de, T.their);
    if (!same_qso)
        new_qso(p->de);
    if (p->kind == X_GRID)
        osw_strlcpy(T.grid, p->extra, sizeof T.grid);
    T.parity = (int)((slot + 1) & 1);
    int rs = osw_clampi(snr, -30, 30);
    switch (p->kind) {
    case X_NONE:
    case X_GRID:   // a call to our CQ, or to us: the report
        if (p->cq) {   // their CQ: our call
            T.report_sent = rs;
            if (!(same_qso && T.step == FT8Q_CALL))
                go(FT8Q_CALL);
        } else if (!(same_qso && T.step == FT8Q_REPORT)) {
            T.report_sent = rs;
            go(FT8Q_REPORT);
        }
        break;
    case X_RPT:   // their report: R and ours
        T.report_rcvd = p->rpt;
        if (T.report_sent == FT8TX_NO_RPT)
            T.report_sent = rs;
        if (!(same_qso && T.step == FT8Q_RREPORT))
            go(FT8Q_RREPORT);
        break;
    case X_RRPT:   // ours received, and theirs: RR73, the QSO complete
        T.report_rcvd = p->rpt;
        if (T.report_sent == FT8TX_NO_RPT)
            T.report_sent = rs;
        if (same_qso && T.step == FT8Q_RR73) {
            T.again = true;
        } else {
            go(FT8Q_RR73);
            log_qso();
        }
        break;
    case X_RRR:
    case X_RR73:   // both received: 73
        if (same_qso && T.step == FT8Q_73) {
            T.again = true;
        } else {
            go(FT8Q_73);
            if (T.report_sent != FT8TX_NO_RPT && T.report_rcvd != FT8TX_NO_RPT)
                log_qso();
        }
        break;
    case X_73:
        if (T.report_sent != FT8TX_NO_RPT && T.report_rcvd != FT8TX_NO_RPT)
            log_qso();
        finish(T.logged ? "the QSO is complete" : "they said 73");
        break;
    default:
        break;
    }
}

static void heard(int64_t slot) {   // the decodes of a slot are in
    if (T.step == FT8Q_IDLE || (int)(slot & 1) == T.parity || !g_app.set.ft8_auto)
        return;
    int n;
    int64_t s;
    const ft8rx_msg *m = ft8rx_msgs(&n, &s);
    if (s != slot)
        return;
    for (int i = 0; i < n; i++) {   // the strongest first
        parts p;
        if (!parse(m[i].text, &p) || p.cq || !same(p.to, me()) || same(p.de, me()) || !callsign_known(p.de))
            continue;
        if (T.step != FT8Q_CQ && !same(p.de, T.their))
            continue;   // another station calls during a QSO: the operator may answer it by hand
        advance(&p, m[i].snr_db, slot);
        return;
    }
}

// ---------------------------------------------------------------- starting
static const char *can_start(void) {
    osw_radio *r = &g_app.radio;
    int64_t utc;
    if (!ft8rx_running())
        return "the FT8 or the FT4 screen runs the decoder: show one first";
    if (!app_utc_ms(&utc))
        return "the clock is not set (time, or the PC sets it)";
    if (!me()[0] || !strcmp(me(), "N0CALL"))
        return "set your callsign first (set callsign)";
    if (beacon_running())
        return "the WSPR beacon runs (wspr stop)";
    if (r->mode != MODE_DIGU)
        return "FT8 and FT4 transmit in DIGU";
    if (g_app.set.tx_timeout_s * 1000u < (unsigned)(k_txp[ft8rx_proto()].msg_ms + LEAD_MS + 1000))
        return ft8rx_proto() == FT8RX_FT4 ? "tx_timeout is shorter than an FT4 transmission: 7 s at least"
                                          : "tx_timeout is shorter than an FT8 transmission: 14 s at least";
    hal_lock();
    txg_reason why = txg_check(&g_app.txg, TXSRC_DIGI, radio_tx_hz(r) + g_app.set.ft8_hz);
    hal_unlock();
    if (why != TXR_OK && why != TXR_BUSY && why != TXR_HOT)
        return txg_reason_text(why);
    return NULL;
}

static void begin(void) {   // the radio as FT8 transmits: no split, no XIT; a transmission under way ends
    osw_radio *r = &g_app.radio;
    if (T.st == E_SEND) {
        bool fw;
        app_tx_request(TXSRC_DIGI, false, &fw);
    }
    radio_set_split(r, false);
    radio_set_xit(r, false, 0);
    T.dial_hz = radio_tx_hz(r);
    T.mode = r->mode;
    T.proto = ft8rx_proto();
    T.why = NULL;
    T.st = E_WAIT;
    ft8rx_status s;
    ft8rx_get(&s);
    T.heard = s.last_slot;
}

const char *ft8tx_cq(void) {
    const char *why = can_start();
    if (why)
        return why;
    begin();
    new_qso("");
    int64_t utc;
    app_utc_ms(&utc);
    int64_t slot = utc / SLOT_MS;
    T.parity = (int)((utc % SLOT_MS <= WAIT_MS ? slot : slot + 1) & 1);   // this slot while it can begin in it
    go(FT8Q_CQ);
    return NULL;
}

const char *ft8tx_reply(const char *text, int snr, int64_t slot) {
    parts p;
    if (!text || !parse(text, &p))
        return "not a message to answer";
    if (same(p.de, me()))
        return "that is your own message";
    if (!callsign_known(p.de))
        return "their callsign is not known yet (a hashed one)";
    if (!p.cq && !same(p.to, me()))
        return "answer a CQ, or a message to your callsign";
    if (!p.cq && p.kind == X_73)
        return "nothing to answer: they said 73";
    const char *why = can_start();
    if (why)
        return why;
    bool keep = T.step != FT8Q_IDLE && same(p.de, T.their);
    engine was = T.st;
    begin();
    if (!keep)
        T.step = FT8Q_IDLE;   // a new QSO
    if (keep && was == E_SEND)
        T.st = E_WAIT;
    advance(&p, snr, slot);
    return T.step == FT8Q_IDLE && T.why ? T.why : NULL;
}

// ---------------------------------------------------------------- the transmissions
static void send(int64_t slot, int64_t utc) {
    memcpy(T.air_tones, T.tones, sizeof T.air_tones);
    memcpy(T.air, T.msg, sizeof T.air);
    int64_t t0 = slot * SLOT_MS + START_MS;
    uint32_t now = hal_ms();
    tx_digi d = {T.air_tones, TP->nn, TP->sps, (float)g_app.set.ft8_hz, TP->step_hz, TP->bt,
                 now + (uint32_t)(int32_t)(t0 - utc), power_w(), TP->ramp};
    T.w = d.w;
    tx_digi_set(&d);
    bool fw;
    txg_reason why = app_tx_request(TXSRC_DIGI, true, &fw);
    if (fw) {
        ft8tx_stop("this firmware does not transmit");
        return;
    }
    if (why == TXR_BUSY || why == TXR_HOT) {   // this slot is lost; it counts
        T.refused++;
        T.tries++;
        T.tx_slot = slot;
        T.why = txg_reason_text(why);
        return;
    }
    if (why != TXR_OK) {
        ft8tx_stop(txg_reason_text(why));
        return;
    }
    T.st = E_SEND;
    T.tx_slot = slot;
    T.t_req = now;
    T.t_end = now + (uint32_t)(int32_t)(t0 + MSG_MS - utc);
    T.seen_on = false;
    event("sending");
}

static void watch(void) {   // E_SEND: the protection's state
    hal_lock();
    bool ours = g_app.txg.src == TXSRC_DIGI && g_app.txg.state != TXS_RX;
    txg_reason last = g_app.txg.last;
    hal_unlock();
    uint32_t now = hal_ms();
    if (ours) {
        T.seen_on = true;
        return;
    }
    if (!T.seen_on && now - T.t_req < 500u)   // not begun yet
        return;
    if ((int32_t)(T.t_end - now) > 1000) {   // ended early: a trip, the operator
        T.st = E_WAIT;
        ft8tx_stop(last != TXR_OK ? txg_reason_text(last) : "the operator transmitted");
        return;
    }
    T.sent++;
    T.tries++;
    T.again = false;
    T.st = T.step == FT8Q_IDLE ? E_IDLE : E_WAIT;
}

static bool tuned_away(void) {
    const osw_radio *r = &g_app.radio;
    return radio_tx_hz(r) != T.dial_hz || r->mode != T.mode;
}

void ft8tx_poll(void) {
    if (T.st == E_IDLE)
        return;
    int64_t utc;
    if (!app_utc_ms(&utc)) {
        ft8tx_stop("the clock is not set");
        return;
    }
    if (!ft8rx_running()) {
        ft8tx_stop("the FT8 or FT4 screen was left");
        return;
    }
    if (ft8rx_proto() != T.proto) {
        ft8tx_stop("the decoder changed between FT8 and FT4");
        return;
    }
    if (tuned_away()) {
        ft8tx_stop("the dial or the mode changed");
        return;
    }
    if (T.st == E_SEND) {
        watch();
        if (T.st != E_WAIT)
            return;
    }
    ft8rx_status rs;
    ft8rx_get(&rs);
    if (rs.last_slot != T.heard) {
        T.heard = rs.last_slot;
        heard(rs.last_slot);
        if (T.st == E_IDLE)
            return;
    }
    if (T.step == FT8Q_IDLE) {
        T.st = E_IDLE;
        return;
    }
    // our next slot: this one while it can still begin in it
    int64_t slot = utc / SLOT_MS, at = utc - slot * SLOT_MS;
    int64_t s = (int)(slot & 1) == T.parity ? slot : slot + 1;
    if (s == slot && at > LATE_MS)
        s += 2;
    if (s == T.tx_slot || utc < s * SLOT_MS + START_MS - LEAD_MS)
        return;
    if (rs.decoding && rs.last_slot < s - 1 && utc < s * SLOT_MS + WAIT_MS)
        return;   // the decodes of the slot before are coming
    if ((T.step == FT8Q_RR73 || T.step == FT8Q_73) && T.tries > 0 && !T.again) {
        finish("the QSO is complete");
        return;
    }
    if (T.tries >= max_of(T.step)) {
        ft8tx_stop(T.step == FT8Q_CQ ? "no answer to the CQ" : "no answer");
        return;
    }
    send(s, utc);
}

bool ft8tx_busy(void) {
    return T.st != E_IDLE;
}

int ft8tx_proto(void) {
    return T.proto;
}

const char *ft8tx_on_air(void) {
    if (T.st != E_SEND)
        return NULL;
    hal_lock();
    bool on = g_app.txg.src == TXSRC_DIGI && g_app.txg.state != TXS_RX;
    hal_unlock();
    return on ? T.air : NULL;
}

void ft8tx_get(ft8tx_status *s) {
    memset(s, 0, sizeof *s);
    s->step = T.step;
    s->on_air = ft8tx_on_air() != NULL;
    s->auto_seq = g_app.set.ft8_auto != 0;
    snprintf(s->their, sizeof s->their, "%s", T.their);
    snprintf(s->grid, sizeof s->grid, "%s", T.grid);
    s->report_sent = T.report_sent;
    s->report_rcvd = T.report_rcvd;
    snprintf(s->msg, sizeof s->msg, "%s", s->on_air ? T.air : T.step != FT8Q_IDLE ? T.msg : T.air);
    s->parity = T.parity;
    s->tries = T.tries;
    s->max = max_of(T.step);
    s->tx_hz = g_app.set.ft8_hz;
    s->symbol = s->on_air ? tx_digi_symbol() : -1;
    s->next_s = -1;
    int64_t utc;
    if (T.st == E_WAIT && T.step != FT8Q_IDLE && app_utc_ms(&utc)) {   // as ft8tx_poll picks the slot
        int64_t slot = utc / SLOT_MS, n = (int)(slot & 1) == T.parity ? slot : slot + 1;
        if (n == slot && (utc - slot * SLOT_MS > LATE_MS || n == T.tx_slot))
            n += 2;
        int64_t d = n * SLOT_MS + START_MS - utc;
        s->next_s = d > 0 ? (int)((d + 999) / 1000) : 0;
    }
    s->sent = T.sent;
    s->qsos = T.qsos;
    s->why = T.why;
    s->proto = T.step != FT8Q_IDLE || T.st != E_IDLE ? T.proto : ft8rx_proto();
}

// ---------------------------------------------------------------- console
static void out_tx(out_t *o) {
    ft8tx_status s;
    ft8tx_get(&s);
    out_obj(o, "tx");
    out_str(o, "mode", s.proto == FT8RX_FT4 ? "FT4" : "FT8");
    out_str(o, "step", ft8tx_step_name(s.step));
    if (s.their[0])
        out_str(o, "their", s.their);
    if (s.grid[0])
        out_str(o, "grid", s.grid);
    if (s.report_sent != FT8TX_NO_RPT)
        out_int(o, "report_sent", s.report_sent);
    if (s.report_rcvd != FT8TX_NO_RPT)
        out_int(o, "report_rcvd", s.report_rcvd);
    if (s.msg[0])
        out_str(o, "msg", s.msg);
    out_bool(o, "on_air", s.on_air);
    if (s.on_air)
        out_int(o, "symbol", s.symbol);
    if (s.step != FT8Q_IDLE) {
        out_str(o, "slots", s.parity ? "odd" : "even");
        out_int(o, "tries", s.tries);
        out_int(o, "max", s.max);
        out_int(o, "next_s", s.next_s);
    }
    out_int(o, "tx_hz", s.tx_hz);
    out_bool(o, "auto", s.auto_seq);
    out_float(o, "w", (double)(g_app.set.ft8_dw * 0.1f), 1);
    out_uint(o, "sent", s.sent);
    out_uint(o, "qsos", s.qsos);
    out_uint(o, "refused", T.refused);
    if (s.why)
        out_str(o, "why", s.why);
    out_close(o);
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    ft8rx_out_status(o);
    out_tx(o);
    return 0;
}

static int c_decodes(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    ft8rx_out_decodes(o);
    return 0;
}

static int c_cq(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    const char *why = ft8tx_cq();
    if (why) {
        out_errorf(o, "ft8 cq: %s", why);
        return 1;
    }
    out_tx(o);
    return 0;
}

static int c_reply(out_t *o, int argc, char **argv) {
    if (argc < 2) {
        out_errorf(o, "usage: ft8 reply <callsign>   (its message in the last slot's decodes)");
        return -1;
    }
    int n;
    int64_t slot;
    const ft8rx_msg *m = ft8rx_msgs(&n, &slot);
    for (int i = 0; i < n; i++) {
        parts p;
        if (parse(m[i].text, &p) && !strcasecmp(p.de, argv[1]) && (p.cq || same(p.to, me()))) {
            const char *why = ft8tx_reply(m[i].text, m[i].snr_db, slot);
            if (why) {
                out_errorf(o, "ft8 reply: %s", why);
                return 1;
            }
            out_tx(o);
            return 0;
        }
    }
    out_errorf(o, "ft8 reply: no CQ of %s, and no message of theirs to you, in the last slot", argv[1]);
    return 1;
}

static int c_stop(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    ft8tx_stop("ft8 stop");
    out_tx(o);
    return 0;
}

static const cons_cmd k_ft8[] = {
    {"status", "", "the decoder (the slot's block, the slots decoded, blocks lost) and the transmitter", c_status},
    {"decodes", "", "the messages of the last slot: SNR, DT, audio frequency, text", c_decodes},
    {"cq", "", "call CQ (set callsign, locator, ft8_w, ft8_hz, ft8_auto)", c_cq},
    {"reply", "<callsign>", "answer its CQ, or its message to you, of the last slot", c_reply},
    {"stop", "", "stop transmitting (a transmission fades out)", c_stop},
};
static const cons_group g_ft8 = {"ft8", "FT8 in the radio: the FT8 screen's decoder, CQ and the QSO", k_ft8,
                                 (int)(sizeof k_ft8 / sizeof k_ft8[0])};

void ft8tx_init(cons *con) {
    memset(&T, 0, sizeof T);
    T.heard = T.tx_slot = -1;
    T.report_sent = T.report_rcvd = FT8TX_NO_RPT;
    if (con)
        cons_add(con, &g_ft8);
}
