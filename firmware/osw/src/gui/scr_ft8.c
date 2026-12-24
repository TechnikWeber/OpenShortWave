// The FT8 screen (docs/ui/screen3.png): the slot of 15 s by the UTC clock, a waterfall of 0 to 3 kHz of the
// receiver's audio (one row a second, the newest at the top, a dotted line where a slot begins), the list of the
// messages the decoder (ft8rx.h) found in the last slot, the QSO under way, keys for CQ, reply, the automatic
// sequence, the transmit offset and the log. Showing it puts the radio on the band's FT8 frequency in DIGU and runs
// the decoder in the part of gk_pool the waterfall leaves free; its spectra make the waterfall. Transmitting (the
// keys but TX Hz, the QSO line) comes in a later step. A tap on the waterfall sets the transmit offset.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bands.h"
#include "ft8rx.h"
#include "gui_kit.h"
#include "hal.h"
#include "rx.h"
#include "wfall.h"

#define WF_Y 24
#define WF_ROWS 58
#define HZ_PX 6.25f   // 3 kHz over 480 px: two of the decoder's bins a pixel
#define ROWS 8        // the list of decodes, as in the mockup
#define ROW_Y 108
#define ROW_H 18

typedef struct {
    gk_status st;
    lv_obj_t *rx_l, *band, *dial, *slot;
    lv_obj_t *bar, *cv, *txm;
    alabel txm_l;
    gk_keys k;
    lv_obj_t *bg[ROWS], *c_utc[ROWS], *c_db[ROWS], *c_dt[ROWS], *c_hz[ROWS], *c_msg[ROWS], *note;
    const char *why;    // the decoder did not start
    uint32_t seq;       // the decoder's spectra taken
    uint32_t slots;     // its slots shown
    float acc[W];       // power per pixel, summed over the spectra of this second
    int acc_n;
    int64_t sec;        // the second of the last row
    uint32_t t_row;     // hal_ms of the last row, while the clock is unknown
    int tx_hz;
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

static void set_tx_marker(void) {
    int x = (int)lroundf((float)F.tx_hz / HZ_PX);
    lv_obj_set_x(F.txm, x - 4);
    al_move(&F.txm_l, x + 7);
}

static void on_wf(lv_event_t *e) {
    (void)e;
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    int hz = (int)lroundf((float)p.x * HZ_PX / 10.0f) * 10;
    F.tx_hz = hz < 200 ? 200 : hz > 2900 ? 2900 : hz;
    set_tx_marker();
}

static void key(int i) {
    switch (i) {
    case 3:
        gk_toast("Tap the waterfall where to transmit.");
        break;
    case 5:
        gk_sheet_toggle(&gk_menu_sheet);
        break;
    default:
        gk_toast("Transmitting FT8 (CQ, replies, the sequence, the log) comes in a later step.");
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
    if (slot_start)
        for (int x = 0; x < W; x += 3)
            px[x] = RGB565_(90, 100, 120);
    for (int x = 0; x < W; x++)
        F.acc[x] = 0.0f;
    F.acc_n = 0;
    lv_obj_invalidate(F.cv);
}

static void take_spectrum(void) {   // the decoder's newest spectrum, when it has one
    uint32_t seq;
    const float *p = ft8rx_power(&seq);
    if (!p || seq == F.seq)
        return;
    F.seq = seq;
    for (int x = 0; x < W; x++)   // the stronger of the two bins under each pixel
        F.acc[x] += p[2 * x] > p[2 * x + 1] ? p[2 * x] : p[2 * x + 1];
    F.acc_n++;
}

// ---------------------------------------------------------------- the decodes
static lv_obj_t *cell(lv_obj_t *scr, const lv_font_t *f, int x, int y, int w, lv_text_align_t align) {
    lv_obj_t *l = label(scr, f, COL(K_DIM));
    lv_obj_set_pos(l, x, y);
    lv_obj_set_width(l, w);
    lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_CLIP);
    lv_obj_set_style_text_align(l, align, 0);
    return l;
}

static bool to_me(const char *text) {   // the message names the radio's callsign
    const char *me = g_app.set.callsign;
    size_t n = strlen(me);
    if (!n || !strcmp(me, "N0CALL"))
        return false;
    for (const char *p = strstr(text, me); p; p = strstr(p + 1, me))
        if ((p == text || p[-1] == ' ' || p[-1] == '<') && (p[n] == '\0' || p[n] == ' ' || p[n] == '>'))
            return true;
    return false;
}

static void show_list(void) {
    int n;
    int64_t slot;
    const ft8rx_msg *m = ft8rx_msgs(&n, &slot);
    int sec = slot >= 0 ? (int)(slot * 15 % 86400) : 0;
    for (int i = 0; i < ROWS; i++) {
        bool on = i < n;
        show(F.bg[i], on && (!strncmp(m[i].text, "CQ ", 3) || to_me(m[i].text)));
        if (!on) {
            set_text(F.c_utc[i], "");
            set_text(F.c_db[i], "");
            set_text(F.c_dt[i], "");
            set_text(F.c_hz[i], "");
            set_text(F.c_msg[i], "");
            continue;
        }
        char t[24];
        bool cq = !strncmp(m[i].text, "CQ ", 3), me = to_me(m[i].text);
        snprintf(t, sizeof t, "%02d%02d%02d", sec / 3600, sec / 60 % 60, sec % 60);
        set_text(F.c_utc[i], t);
        snprintf(t, sizeof t, "%s%02d", m[i].snr_db < 0 ? "\xe2\x88\x92" : "+", abs(m[i].snr_db));
        set_text(F.c_db[i], t);
        snprintf(t, sizeof t, "%s%.1f", m[i].dt_cs < 0 ? "\xe2\x88\x92" : "", (double)abs(m[i].dt_cs) / 100.0);
        set_text(F.c_dt[i], t);
        snprintf(t, sizeof t, "%d", (int)lroundf(m[i].hz));
        set_text(F.c_hz[i], t);
        set_text(F.c_msg[i], m[i].text);
        set_color(F.c_msg[i], me ? COL(K_AMBER) : cq ? COL_(150, 240, 170) : COL(K_TEXT));
        lv_obj_set_style_bg_color(F.bg[i], me ? COL_(58, 40, 10) : COL_(14, 44, 26), 0);
    }
    show(F.note, n == 0);
}

// ---------------------------------------------------------------- the screen
static void build(lv_obj_t *scr) {
    memset(&F, 0, sizeof F);
    F.tx_hz = 1500;
    F.sec = -1;
    osw_radio *r = gk_radio();   // FT8: DIGU on the band's FT8 frequency
    if (r->mode != MODE_DIGU)
        radio_set_mode(r, MODE_DIGU);
    const osw_band *b = bands_get(gk_band_now());
    if (b && b->ft8_hz && !g_app.locked)
        radio_set_vfo(r, r->cur, b->ft8_hz);

    gk_status_build(scr, &F.st, false);
    pill(F.st.left, COL(K_GREEN), &F.rx_l);
    lv_label_set_text(F.rx_l, "RX");
    F.band = bar_text(F.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    lv_obj_t *m, *p = pill(F.st.left, COL(K_PURPLE), &m);
    (void)p;
    lv_label_set_text(m, "FT8");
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
    for (int i = 0; i < ROWS; i++) {   // the rows of the mockup: CQ on green, the own callsign on amber
        int y = ROW_Y + i * ROW_H, ty = y + 8 - lv_font_get_line_height(&osw_font_mono_10) / 2;
        F.bg[i] = box(scr, 2, y, W - 4, 17, COL_(14, 44, 26), 0);
        show(F.bg[i], false);
        F.c_utc[i] = cell(scr, &osw_font_mono_10, cols[0], ty, 50, LV_TEXT_ALIGN_LEFT);
        F.c_db[i] = cell(scr, &osw_font_mono_10, cols[1] - 8, ty, 30, LV_TEXT_ALIGN_RIGHT);
        F.c_dt[i] = cell(scr, &osw_font_mono_10, cols[2] - 10, ty, 30, LV_TEXT_ALIGN_RIGHT);
        F.c_hz[i] = cell(scr, &osw_font_mono_10, cols[3], ty, 30, LV_TEXT_ALIGN_RIGHT);
        F.c_msg[i] = cell(scr, &osw_font_mono_11, cols[4], y + 8 - lv_font_get_line_height(&osw_font_mono_11) / 2,
                          W - cols[4] - 6, LV_TEXT_ALIGN_LEFT);
    }
    F.note = label(scr, &osw_font_sans_10, COL(K_DIM));
    lv_obj_set_width(F.note, 400);
    lv_label_set_long_mode(F.note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(F.note, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(F.note, LV_ALIGN_TOP_MID, 0, 150);

    lv_obj_t *q = box(scr, 4, 252, W - 8, 19, COL(K_PANEL), 5);
    outline(q, COL(K_BORDER), 1);
    al_fixed(q, &osw_font_sans_bold_10, COL(K_FAINT), 8, 9, 'l', 'm', "\xe2\x97\x8f no QSO");
    al_fixed(q, &osw_font_sans_10, COL(K_DIM), 84, 9, 'l', 'm', "tap the waterfall to set the transmit offset");

    static const char *const names[NKEYS] = {"CQ", "REPLY", "AUTO", "TX Hz", "LOG", "MENU"};
    gk_keys_build(scr, &F.k, NKEYS, KEYS_Y, names);
    F.t_row = hal_ms();
    F.why = ft8rx_start(gk_pool + W * WF_ROWS, DEC_BYTES);
}

static void leave(void) {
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

    take_spectrum();
    ft8rx_status s;
    ft8rx_get(&s);
    if (s.slots != F.slots || !F.slots) {
        F.slots = s.slots;
        show_list();
    }
    int64_t ms;
    bool clock = app_utc_ms(&ms);
    if (F.why)
        snprintf(t, sizeof t, "%s", F.why);
    else if (!clock)
        snprintf(t, sizeof t, "No decoding without the UTC clock: the console's time sets it.");
    else if (!s.slots)
        snprintf(t, sizeof t, "Listening: a slot's decodes come 14 s into it.");
    else
        snprintf(t, sizeof t, "Nothing decoded in the last slot.");
    set_text(F.note, t);
    if (clock) {
        int64_t sec = ms / 1000;
        float in_slot = (float)(ms % 15000) / 1000.0f;
        snprintf(t, sizeof t, "slot %.1f / 15 s", (double)in_slot);
        set_text(F.slot, t);
        lv_obj_set_width(F.bar, (int)lroundf(in_slot / 15.0f * (float)W));
        if (sec != F.sec) {
            if (F.sec >= 0)
                push_row(sec % 15 == 0);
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

    snprintf(t, sizeof t, "%d", F.tx_hz);
    gk_keys_value(&F.k, 3, t);
    gk_keys_value(&F.k, 0, "call");
    gk_keys_value(&F.k, 1, "\xe2\x80\x93");
    gk_keys_value(&F.k, 2, "off");
    gk_keys_value(&F.k, 4, "0 QSOs");
    gk_keys_value(&F.k, 5, "\xe2\x89\xa1");
}

static void status(out_t *o) {
    ft8rx_status s;
    ft8rx_get(&s);
    out_int(o, "tx_hz", F.tx_hz);
    out_str(o, "slot", lv_label_get_text(F.slot));
    out_bool(o, "decoder", s.phase != FT8RX_OFF);
    out_uint(o, "slots", s.slots);
    out_int(o, "decodes", s.n);
    if (s.n)
        out_str(o, "top", lv_label_get_text(F.c_msg[0]));
    if (!lv_obj_is_hidden(F.note))
        out_str(o, "note", lv_label_get_text(F.note));
}

const gk_screen scr_ft8 = {"ft8", build, update, key, status, leave};
