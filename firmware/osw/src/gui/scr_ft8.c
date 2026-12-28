// The FT8 screen (docs/ui/screen3.png): the slot of 15 s by the UTC clock, a waterfall of 0 to 3 kHz of the
// receiver's audio (one row a second, the newest at the top, a dotted line where a slot begins; while the radio
// transmits, its own signal), the list of the messages the decoder (ft8rx.h) found in the last slot with ours on top in
// red, the QSO under way, and the keys: CQ, REPLY (answer the first call to us, else the strongest CQ; during a QSO it
// stops it), AUTO (the automatic sequence, settings ft8_auto), TX Hz, the log and the menu. A tap on a message answers
// it (ft8tx.h), a tap on the waterfall sets the transmit frequency (settings ft8_hz). Showing it puts the radio on the
// band's FT8 frequency in DIGU and runs the decoder in the part of gk_pool the waterfall leaves free; its spectra make
// the waterfall. Leaving it ends FT8 transmitting. The menu's FT4 shows the same screen for FT4: the band's FT4
// frequency, slots of 7.5 s, the decoder and the transmitter in FT4.
// SPDX-License-Identifier: MIT
#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bands.h"
#include "ft8rx.h"
#include "ft8tx.h"
#include "gui_kit.h"
#include "hal.h"
#include "qlog.h"
#include "rx.h"
#include "tx.h"
#include "wfall.h"

#define WF_Y 24
#define WF_ROWS 58
#define HZ_PX 6.25f   // 3 kHz over 480 px: two of the decoder's bins a pixel
#define ROWS 8        // the list, as in the mockup
#define ROW_Y 108
#define ROW_H 18
#define ROW_TX (-1)   // the row of our own message
#define ROW_NONE (-2)

typedef struct {
    int proto;          // FT8RX_FT8, FT8RX_FT4
    int slot_ms;
    gk_status st;
    lv_obj_t *rx_p, *rx_l, *band, *dial, *slot;
    lv_obj_t *bar, *cv, *txm;
    alabel txm_l;
    gk_keys k;
    lv_obj_t *bg[ROWS], *c_utc[ROWS], *c_db[ROWS], *c_dt[ROWS], *c_hz[ROWS], *c_msg[ROWS], *note;
    lv_obj_t *q_dot, *q_who, *q_text;
    int8_t idx[ROWS];   // the decode a row shows, ROW_TX or ROW_NONE
    const char *why;    // the decoder did not start
    uint32_t seq;       // the decoder's spectra taken
    uint32_t slots;     // its slots shown
    float acc[W];       // power per pixel, summed over the spectra of this second
    int acc_n;
    bool tx_sec;        // the transmitter was on in this second
    int tx_shown;       // the pill: 1 TX, 0 RX
    int64_t sec;        // the second of the last row
    uint32_t t_row;     // hal_ms of the last row, while the clock is unknown
    char list_key[FT8RX_TEXT + 16];   // what the list shows: redrawn when it changes
    float rdb[W], rtmp[W];   // push_row's levels and their sorting
} ft8_screen;
GK_STATE(ft8_screen, F);
#define F (*F_)

// the decoder's memory: the screen's after the waterfall's pixels
#define DEC_BYTES (sizeof gk_pool - (size_t)W * WF_ROWS * 2u)
_Static_assert(W * WF_ROWS * 2 % 8 == 0 && DEC_BYTES >= FT8RX_MEM, "the FT8 decoder fits into gk_pool");

static uint16_t *wf_px(void) {
    return gk_pool;
}

static int tx_hz(void) {
    return g_app.set.ft8_hz;
}

static void set_bg(lv_obj_t *o, lv_color_t c) {   // only when it changes: a style set redraws the object
    if (!lv_color_eq(lv_obj_get_style_bg_color(o, 0), c))
        lv_obj_set_style_bg_color(o, c, 0);
}

static void set_tx_marker(void) {
    int x = (int)lroundf((float)tx_hz() / HZ_PX);
    lv_obj_set_x(F.txm, x - 4);
    al_move(&F.txm_l, x + 11);
}

static void on_wf(lv_event_t *e) {
    (void)e;
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    int hz = (int)lroundf((float)p.x * HZ_PX / 10.0f) * 10;
    g_app.set.ft8_hz = (uint16_t)(hz < 200 ? 200 : hz > 2900 ? 2900 : hz);
    set_tx_marker();
}

static void show_list(void);

static void answer(const ft8rx_msg *m, int64_t slot) {
    char t[96];
    const char *why = ft8tx_reply(m->text, m->snr_db, slot);
    if (why) {
        snprintf(t, sizeof t, "Not answered: %s.", why);
    } else {
        ft8tx_status s;
        ft8tx_get(&s);
        snprintf(t, sizeof t, "Answering %s: %s", s.their, s.msg);
    }
    gk_toast(t);
    show_list();
}

static void on_row(lv_event_t *e) {
    int r = event_ud(e);
    if (r < 0 || r >= ROWS || F.idx[r] < 0)
        return;
    int n;
    int64_t slot;
    const ft8rx_msg *m = ft8rx_msgs(&n, &slot);
    if (F.idx[r] < n)
        answer(&m[F.idx[r]], slot);
}

static bool to_me(const char *text) {   // the message names the radio's callsign
    char me[sizeof g_app.set.callsign];
    size_t n = 0;
    for (; n + 1 < sizeof me && g_app.set.callsign[n]; n++)
        me[n] = (char)toupper((unsigned char)g_app.set.callsign[n]);
    me[n] = '\0';
    if (!n || !strcmp(me, "N0CALL"))
        return false;
    for (const char *p = strstr(text, me); p; p = strstr(p + 1, me))
        if ((p == text || p[-1] == ' ' || p[-1] == '<') && (p[n] == '\0' || p[n] == ' ' || p[n] == '>'))
            return true;
    return false;
}

static bool is_cq(const char *text) {
    return !strncmp(text, "CQ ", 3);
}

static void key(int i) {
    ft8tx_status s;
    ft8tx_get(&s);
    char t[120];
    switch (i) {
    case 0: {   // CQ: call, or stop calling
        if (s.step == FT8Q_CQ) {
            ft8tx_stop("CQ stopped");
            gk_toast("CQ stopped.");
            break;
        }
        const char *why = ft8tx_cq();
        if (why)
            snprintf(t, sizeof t, "No CQ: %s.", why);
        else
            snprintf(t, sizeof t, "Calling CQ.");
        gk_toast(t);
        break;
    }
    case 1: {   // REPLY: stop the QSO, or answer the first call to us, else the strongest CQ
        if (s.step > FT8Q_CQ) {
            ft8tx_stop("REPLY stopped the QSO");
            gk_toast("The QSO stopped.");
            break;
        }
        int n;
        int64_t slot;
        const ft8rx_msg *m = ft8rx_msgs(&n, &slot);
        int pick = -1;
        for (int j = 0; j < n && pick < 0; j++)
            if (to_me(m[j].text) && !is_cq(m[j].text))
                pick = j;
        for (int j = 0; j < n && pick < 0; j++)
            if (is_cq(m[j].text))
                pick = j;
        if (pick < 0)
            gk_toast("Nothing to answer in the last slot: no CQ, no call to you.");
        else
            answer(&m[pick], slot);
        break;
    }
    case 2:   // AUTO
        g_app.set.ft8_auto = !g_app.set.ft8_auto;
        gk_toast(g_app.set.ft8_auto ? "The radio answers the other station by itself."
                                    : "Tap each message of the other station to answer it.");
        break;
    case 3:
        gk_toast("Tap the waterfall where to transmit.");
        break;
    case 4: {   // LOG: the newest QSO
        qlog_rec r;
        if (qlog_get(0, &r)) {
            char call[13], grid[5];
            memcpy(call, r.call, sizeof r.call);
            call[sizeof r.call] = '\0';
            memcpy(grid, r.grid, sizeof r.grid);
            grid[sizeof r.grid] = '\0';
            snprintf(t, sizeof t, "%d QSOs, the last %s %s at %02u:%02u UTC; the console's qso adif gives them all.",
                     qlog_count(), call, grid, (unsigned)(r.t_on / 3600u % 24u), (unsigned)(r.t_on / 60u % 60u));
        } else {
            snprintf(t, sizeof t, "No QSO in the log yet.");
        }
        gk_toast(t);
        break;
    }
    case 5:
        gk_sheet_toggle(&gk_menu_sheet);
        break;
    default:
        break;
    }
}

// ---------------------------------------------------------------- the waterfall
static int cmp_float(const void *a, const void *b) {
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}

static void push_row(bool slot_start) {
    uint16_t *px = wf_px();
    memmove(px + W, px, sizeof(uint16_t) * W * (WF_ROWS - 1));
    if (F.tx_sec) {   // the receiver rested: our own signal, the eight tones at the transmit frequency
        float bw = F.proto == FT8RX_FT4 ? 4.0f * 20.833f : 8.0f * 6.25f;
        int x0 = (int)lroundf((float)tx_hz() / HZ_PX), x1 = (int)lroundf(((float)tx_hz() + bw) / HZ_PX);
        for (int x = 0; x < W; x++)
            px[x] = x >= x0 && x <= x1 ? wf_lut(235) : wf_lut(6);
    } else {
        float *db = F.rdb, *tmp = F.rtmp;
        for (int x = 0; x < W; x++) {
            float p = F.acc_n ? F.acc[x] / (float)F.acc_n : 0.0f;
            db[x] = 10.0f * log10f(p > 1e-20f ? p : 1e-20f);
            tmp[x] = db[x];
        }
        qsort(tmp, W, sizeof tmp[0], cmp_float);
        float nf = tmp[W * 3 / 10];   // the noise between the signals
        for (int x = 0; x < W; x++) {
            float v = (db[x] - nf + 6.0f) / 42.0f * 255.0f;
            px[x] = wf_lut(v < 0.0f ? 0 : v > 255.0f ? 255 : (int)v);
        }
    }
    if (slot_start)
        for (int x = 0; x < W; x += 3)
            px[x] = RGB565_(90, 100, 120);
    for (int x = 0; x < W; x++)
        F.acc[x] = 0.0f;
    F.acc_n = 0;
    F.tx_sec = false;
    lv_obj_invalidate(F.cv);
}

static void take_spectrum(void) {   // the decoder's newest spectrum, when it has one
    uint32_t seq;
    const float *p = ft8rx_power(&seq);
    if (!p || seq == F.seq)
        return;
    F.seq = seq;
    if (F.proto == FT8RX_FT4) {   // bins of 10.4 Hz: the one under each pixel
        const float k = HZ_PX / ft8rx_bin_hz();
        for (int x = 0; x < W; x++)
            F.acc[x] += p[(int)(((float)x + 0.5f) * k)];
    } else {
        for (int x = 0; x < W; x++)   // the stronger of the two bins under each pixel
            F.acc[x] += p[2 * x] > p[2 * x + 1] ? p[2 * x] : p[2 * x + 1];
    }
    F.acc_n++;
}

// ---------------------------------------------------------------- the list
static lv_obj_t *cell(lv_obj_t *scr, const lv_font_t *f, int x, int y, int w, lv_text_align_t align) {
    lv_obj_t *l = label(scr, f, COL(K_DIM));
    lv_obj_set_pos(l, x, y);
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_style_text_align(l, align, 0);
    return l;
}

static void hhmmss(int64_t slot, char *t, size_t n) {   // the slot's start, in whole seconds
    int sec = slot >= 0 ? (int)(slot * F.slot_ms / 1000 % 86400) : 0;
    snprintf(t, n, "%02d%02d%02d", sec / 3600, sec / 60 % 60, sec % 60);
}

static void row_clear(int i) {
    show(F.bg[i], false);
    set_text(F.c_utc[i], "");
    set_text(F.c_db[i], "");
    set_text(F.c_dt[i], "");
    set_text(F.c_hz[i], "");
    set_text(F.c_msg[i], "");
    F.idx[i] = ROW_NONE;
}

static void row_tx(int i, const ft8tx_status *s) {   // our message, red, at the slot of its transmission
    char t[16];
    int64_t utc, slot = -1;
    if (app_utc_ms(&utc))
        slot = s->on_air ? utc / F.slot_ms : (utc + (int64_t)(s->next_s > 0 ? s->next_s : 0) * 1000) / F.slot_ms;
    hhmmss(slot, t, sizeof t);
    set_text(F.c_utc[i], t);
    set_text(F.c_db[i], "TX");
    set_color(F.c_db[i], COL(K_RED));
    set_text(F.c_dt[i], "");
    snprintf(t, sizeof t, "%d", s->tx_hz);
    set_text(F.c_hz[i], t);
    set_text(F.c_msg[i], s->msg);
    set_color(F.c_msg[i], COL(K_TX_TEXT));
    set_bg(F.bg[i], COL_(58, 20, 18));
    show(F.bg[i], true);
    F.idx[i] = ROW_TX;
}

static void row_msg(int i, const ft8rx_msg *m, int k, int64_t slot, const char *their) {
    char t[24];
    bool cq = is_cq(m->text), me = to_me(m->text);
    bool qso = their[0] && strstr(m->text, their);
    hhmmss(slot, t, sizeof t);
    set_text(F.c_utc[i], t);
    snprintf(t, sizeof t, "%s%02d", m->snr_db < 0 ? "\xe2\x88\x92" : "+", abs(m->snr_db));
    set_text(F.c_db[i], t);
    set_color(F.c_db[i], COL(K_DIM));
    snprintf(t, sizeof t, "%s%.1f", m->dt_cs < 0 ? "\xe2\x88\x92" : "", (double)abs(m->dt_cs) / 100.0);
    set_text(F.c_dt[i], t);
    snprintf(t, sizeof t, "%d", (int)lroundf(m->hz));
    set_text(F.c_hz[i], t);
    set_text(F.c_msg[i], m->text);
    set_color(F.c_msg[i], me ? COL(K_AMBER) : cq ? COL_(150, 240, 170) : COL(K_TEXT));
    set_bg(F.bg[i], me ? COL_(58, 40, 10) : qso ? COL_(16, 58, 34) : COL_(14, 44, 26));
    show(F.bg[i], me || cq || qso);
    F.idx[i] = (int8_t)k;
}

static int rank(const char *text, const char *their) {   // calls to us first, then the QSO's station, CQs, the rest
    return to_me(text) ? 0 : their[0] && strstr(text, their) ? 1 : is_cq(text) ? 2 : 3;
}

static void show_list(void) {
    int n;
    int64_t slot;
    const ft8rx_msg *m = ft8rx_msgs(&n, &slot);
    ft8tx_status s;
    ft8tx_get(&s);
    int r = 0;
    if (s.step != FT8Q_IDLE && s.msg[0])
        row_tx(r++, &s);
    for (int pass = 0; pass < 4 && r < ROWS; pass++)   // the strongest first within each rank
        for (int k = 0; k < n && r < ROWS; k++)
            if (rank(m[k].text, s.their) == pass)
                row_msg(r++, &m[k], k, slot, s.their);
    while (r < ROWS)
        row_clear(r++);
    show(F.note, n == 0 && s.step == FT8Q_IDLE);
}

// ---------------------------------------------------------------- the QSO line
static void show_qso(const ft8tx_status *s) {
    static const char *const wait[FT8Q_COUNT] = {
        "", "", "waiting for their report", "waiting for R and their report", "waiting for RR73",
        "the QSO is logged", "the QSO is logged"};
    char who[24], t[120];
    set_color(F.q_dot, s->on_air ? COL(K_RED) : s->step != FT8Q_IDLE ? COL(K_GREEN) : COL(K_FAINT));
    if (s->step == FT8Q_IDLE) {
        snprintf(who, sizeof who, "%s", "no QSO");
        if (s->why)
            snprintf(t, sizeof t, "stopped: %s", s->why);
        else
            snprintf(t, sizeof t, "tap a CQ to answer it, or call CQ; a tap on the waterfall sets TX Hz");
    } else if (s->step == FT8Q_CQ) {
        snprintf(who, sizeof who, "%s", "CQ");
        if (s->on_air)
            snprintf(t, sizeof t, "on the air: %s   \xc2\xb7   %d of %d", s->msg, s->tries + 1, s->max);
        else
            snprintf(t, sizeof t, "calling CQ   \xc2\xb7   next in %d s   \xc2\xb7   %d of %d sent", s->next_s, s->tries,
                     s->max);
    } else {
        snprintf(who, sizeof who, "QSO %s", s->their);
        snprintf(t, sizeof t, "%s  %s   \xc2\xb7   %s   \xc2\xb7   auto sequence %s", s->on_air ? "sending" : "sent",
                 s->msg, wait[s->step], s->auto_seq ? "on" : "off");
    }
    set_text(F.q_who, who);
    set_color(F.q_who, s->step != FT8Q_IDLE ? COL(K_GREEN) : COL(K_FAINT));
    lv_obj_set_x(F.q_text, 14 + text_w(&osw_font_sans_bold_10, who) + 12);
    set_text(F.q_text, t);
}

// ---------------------------------------------------------------- the screen
static void build_proto(lv_obj_t *scr, int proto) {
    memset(&F, 0, sizeof F);
    F.proto = proto;
    F.slot_ms = proto == FT8RX_FT4 ? 7500 : 15000;
    F.sec = -1;
    F.tx_shown = -1;
    osw_radio *r = gk_radio();   // DIGU on the band's FT8 or FT4 frequency
    if (r->mode != MODE_DIGU)
        radio_set_mode(r, MODE_DIGU);
    const osw_band *b = bands_get(gk_band_now());
    uint32_t dial = b ? (proto == FT8RX_FT4 ? b->ft4_hz : b->ft8_hz) : 0;
    if (dial && !g_app.locked)
        radio_set_vfo(r, r->cur, dial);

    gk_status_build(scr, &F.st, false);
    F.rx_p = pill(F.st.left, COL(K_GREEN), &F.rx_l);
    lv_label_set_text(F.rx_l, "RX");
    F.band = bar_text(F.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    lv_obj_t *m;
    pill(F.st.left, COL(K_PURPLE), &m);
    lv_label_set_text(m, proto == FT8RX_FT4 ? "FT4" : "FT8");
    F.dial = bar_text(F.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    F.slot = bar_text(F.st.left, &osw_font_sans_11, COL(K_DIM), 9);
    F.bar = box(scr, 0, 21, 0, 2, COL(K_PURPLE), 0);

    uint16_t *px = wf_px();
    for (int i = 0; i < W * WF_ROWS; i++)
        px[i] = wf_lut(0);
    F.cv = lv_canvas_create(scr);
    lv_canvas_set_buffer(F.cv, px, W, WF_ROWS, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(F.cv, 0, WF_Y);
    lv_obj_set_clickable(F.cv, true);
    lv_obj_add_event_cb(F.cv, on_wf, LV_EVENT_CLICKED, NULL);
    F.txm = box(scr, 0, WF_Y, 9, WF_ROWS, COL(K_RED), 0);
    lv_obj_set_style_bg_opa(F.txm, LV_OPA_TRANSP, 0);
    outline(F.txm, COL(K_RED), 1);
    al_init(&F.txm_l, scr, &osw_font_sans_bold_8, COL(K_RED), 0, WF_Y + 6, 'l', 'm', "TX");
    set_tx_marker();

    box(scr, 0, WF_Y + WF_ROWS, W, 13, COL(K_PANEL), 0);   // the scale
    for (int hz = 100; hz < 3000; hz += 100) {
        int x = (int)lroundf((float)hz / HZ_PX);
        bool major = hz % 500 == 0;
        box(scr, x, WF_Y + WF_ROWS, 1, major ? 3 : 2, major ? COL(K_DIM) : COL(K_FAINT), 0);
        if (major) {
            char t[8];
            snprintf(t, sizeof t, "%d", hz);
            al_fixed(scr, &osw_font_sans_8, COL(K_DIM), x, WF_Y + WF_ROWS + 8, 'm', 'm', t);
        }
    }

    static const int cols[5] = {8, 64, 96, 128, 168};
    static const char *const heads[5] = {"UTC", "dB", "DT", "Hz", "Message"};
    for (int i = 0; i < 5; i++)
        al_fixed(scr, &osw_font_sans_bold_9, COL(K_FAINT), cols[i], 98, 'l', 'm', heads[i]);
    for (int i = 0; i < ROWS; i++) {   // the rows of the mockup: CQ on green, the own callsign on amber, ours red
        int y = ROW_Y + i * ROW_H, ty = y + 8 - lv_font_get_line_height(&osw_font_mono_10) / 2;
        F.bg[i] = box(scr, 2, y, W - 4, 17, COL_(14, 44, 26), 0);
        show(F.bg[i], false);
        F.c_utc[i] = cell(scr, &osw_font_mono_10, cols[0], ty, 50, LV_TEXT_ALIGN_LEFT);
        F.c_db[i] = cell(scr, &osw_font_mono_10, cols[1] - 8, ty, 30, LV_TEXT_ALIGN_RIGHT);
        F.c_dt[i] = cell(scr, &osw_font_mono_10, cols[2] - 10, ty, 30, LV_TEXT_ALIGN_RIGHT);
        F.c_hz[i] = cell(scr, &osw_font_mono_10, cols[3], ty, 30, LV_TEXT_ALIGN_RIGHT);
        F.c_msg[i] = cell(scr, &osw_font_mono_11, cols[4], y + 8 - lv_font_get_line_height(&osw_font_mono_11) / 2,
                          W - cols[4] - 6, LV_TEXT_ALIGN_LEFT);
        lv_obj_t *hit = box(scr, 2, y, W - 4, 17, COL(K_PANEL), 0);   // the row's touch area, over its cells
        lv_obj_set_style_bg_opa(hit, LV_OPA_TRANSP, 0);
        lv_obj_set_clickable(hit, true);
        lv_obj_add_event_cb(hit, on_row, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        F.idx[i] = ROW_NONE;
    }
    F.note = label(scr, &osw_font_sans_10, COL(K_DIM));
    lv_obj_set_width(F.note, 400);
    lv_label_set_long_mode(F.note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(F.note, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(F.note, LV_ALIGN_TOP_MID, 0, 150);

    lv_obj_t *q = box(scr, 4, 252, W - 8, 19, COL(K_PANEL), 5);
    outline(q, COL(K_BORDER), 1);
    F.q_dot = label(q, &osw_font_sans_bold_10, COL(K_FAINT));
    lv_label_set_text(F.q_dot, "\xe2\x97\x8f");
    lv_obj_align(F.q_dot, LV_ALIGN_LEFT_MID, 4, 0);
    F.q_who = label(q, &osw_font_sans_bold_10, COL(K_FAINT));
    lv_obj_align(F.q_who, LV_ALIGN_LEFT_MID, 14, 0);
    F.q_text = label(q, &osw_font_sans_10, COL(K_DIM));
    lv_obj_set_width(F.q_text, W - 8 - 120);
    lv_label_set_long_mode(F.q_text, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_align(F.q_text, LV_ALIGN_LEFT_MID, 84, 0);

    static const char *const names[NKEYS] = {"CQ", "REPLY", "AUTO", "TX Hz", "LOG", "MENU"};
    gk_keys_build(scr, &F.k, NKEYS, KEYS_Y, names);
    F.t_row = hal_ms();
    F.why = ft8rx_start(gk_pool + W * WF_ROWS, DEC_BYTES, proto);
}

static void build(lv_obj_t *scr) {
    build_proto(scr, FT8RX_FT8);
}

static void build_ft4(lv_obj_t *scr) {
    build_proto(scr, FT8RX_FT4);
}

static void leave(void) {
    ft8tx_stop(F.proto == FT8RX_FT4 ? "the FT4 screen was left" : "the FT8 screen was left");
    ft8rx_stop();
}

static void update(void) {
    char t[72];
    osw_radio *r = gk_radio();
    int b = gk_band_now();
    gk_band_label(b, t, sizeof t);
    set_text(F.band, b >= 0 ? t : "");
    uint32_t f = r->vfo[r->cur];
    snprintf(t, sizeof t, "%lu.%03lu", (unsigned long)(f / 1000000u), (unsigned long)(f / 1000u % 1000u));
    set_text(F.dial, t);
    gk_status_update(&F.st);
    bool tx = tx_active();
    if ((int)tx != F.tx_shown) {
        F.tx_shown = tx;
        lv_obj_set_style_bg_color(F.rx_p, tx ? COL(K_RED) : COL(K_GREEN), 0);
        set_color(F.rx_l, tx ? lv_color_white() : COL(K_DARK));
        set_text(F.rx_l, tx ? "TX" : "RX");
    }
    F.tx_sec = F.tx_sec || tx;

    take_spectrum();
    ft8rx_status s;
    ft8rx_get(&s);
    ft8tx_status q;
    ft8tx_get(&q);
    char lk[sizeof F.list_key];   // the list changes with the slot decoded and with our message
    snprintf(lk, sizeof lk, "%lu %d %s", (unsigned long)s.slots, (int)q.step, q.step != FT8Q_IDLE ? q.msg : "");
    if (strcmp(lk, F.list_key) || !F.slots) {
        snprintf(F.list_key, sizeof F.list_key, "%s", lk);
        F.slots = s.slots;
        show_list();
    }
    if (F.idx[0] == ROW_TX)   // its time: the slot it goes out in
        row_tx(0, &q);
    show_qso(&q);
    int64_t ms;
    bool clock = app_utc_ms(&ms);
    if (F.why)
        snprintf(t, sizeof t, "%s", F.why);
    else if (!clock)
        snprintf(t, sizeof t, "No decoding without the UTC clock: the console's time sets it.");
    else if (!s.slots)
        snprintf(t, sizeof t, "Listening: a slot's decodes come %s s into it.", F.proto == FT8RX_FT4 ? "6.6" : "14");
    else
        snprintf(t, sizeof t, "Nothing decoded in the last slot.");
    set_text(F.note, t);
    if (clock) {
        int64_t sec = ms / 1000;
        float in_slot = (float)(ms % F.slot_ms) / 1000.0f, len = (float)F.slot_ms / 1000.0f;
        snprintf(t, sizeof t, "slot %.1f / %s s", (double)in_slot, F.proto == FT8RX_FT4 ? "7.5" : "15");
        set_text(F.slot, t);
        lv_obj_set_width(F.bar, (int)lroundf(in_slot / len * (float)W));
        set_bg(F.bar, tx ? COL(K_RED) : COL(K_PURPLE));
        if (sec != F.sec) {
            if (F.sec >= 0)
                push_row(sec * 1000 % F.slot_ms < 1000);   // a slot began in this second
            F.sec = sec;
        }
    } else {
        set_text(F.slot, "no clock: the console's time sets it");
        lv_obj_set_width(F.bar, 0);
        uint32_t now = hal_ms();
        if (now - F.t_row >= 1000u) {
            F.t_row = now;
            push_row(false);
        }
    }

    set_tx_marker();
    snprintf(t, sizeof t, "%d", tx_hz());
    gk_keys_value(&F.k, 3, t);
    gk_keys_value(&F.k, 0, q.step == FT8Q_CQ ? "on" : "call");
    gk_keys_style(&F.k, 0, q.step == FT8Q_CQ ? (q.on_air ? KEY_TX : KEY_ON) : KEY_PLAIN);
    gk_keys_value(&F.k, 1, q.step > FT8Q_CQ ? q.their : "\xe2\x80\x93");
    gk_keys_style(&F.k, 1, q.step > FT8Q_CQ ? (q.on_air ? KEY_TX : KEY_ON) : KEY_PLAIN);
    gk_keys_value(&F.k, 2, q.auto_seq ? "on" : "off");
    gk_keys_style(&F.k, 2, q.auto_seq ? KEY_ON : KEY_PLAIN);
    snprintf(t, sizeof t, "%d QSO%s", qlog_count(), qlog_count() == 1 ? "" : "s");
    gk_keys_value(&F.k, 4, t);
    gk_keys_value(&F.k, 5, "\xe2\x89\xa1");
}

static void status(out_t *o) {
    ft8rx_status s;
    ft8rx_get(&s);
    ft8tx_status q;
    ft8tx_get(&q);
    out_str(o, "mode", F.proto == FT8RX_FT4 ? "FT4" : "FT8");
    out_int(o, "tx_hz", tx_hz());
    out_str(o, "slot", lv_label_get_text(F.slot));
    out_str(o, "pill", lv_label_get_text(F.rx_l));
    out_bool(o, "decoder", s.phase != FT8RX_OFF);
    out_uint(o, "slots", s.slots);
    out_int(o, "decodes", s.n);
    int first = F.idx[0] == ROW_TX ? 1 : 0;   // the first decode shown
    if (F.idx[first] >= 0)
        out_str(o, "top", lv_label_get_text(F.c_msg[first]));
    if (F.idx[0] == ROW_TX)
        out_str(o, "tx_row", lv_label_get_text(F.c_msg[0]));
    out_str(o, "qso", ft8tx_step_name(q.step));
    out_str(o, "qso_line", lv_label_get_text(F.q_text));
    out_str(o, "key_reply", F.k.v[1].text);
    out_str(o, "key_log", F.k.v[4].text);
    if (!lv_obj_is_hidden(F.note))
        out_str(o, "hint", lv_label_get_text(F.note));   // "note" is the toast's
}

const gk_screen scr_ft8 = {"ft8", build, update, key, status, leave, NULL};
const gk_screen scr_ft4 = {"ft4", build_ft4, update, key, status, leave, NULL};
