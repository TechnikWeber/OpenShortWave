// SPDX-License-Identifier: MIT
#include "gui.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "bands.h"
#include "boards.h"
#include "gui_kit.h"
#include "hal.h"
#include "mem.h"
#include "rx.h"
#include "tx.h"
#include "util.h"
#include "vmem.h"
#include "wfall.h"

uint16_t gk_pool[GK_POOL_PX] __attribute__((aligned(8)));
uint8_t gk_state[GK_STATE_BYTES] __attribute__((aligned(8)));

static const gk_screen *const k_scr[SCR_COUNT] = {&scr_rx,   &scr_tx,  &scr_ft8, &scr_cw, &scr_test,
                                                  &scr_cal,  &scr_set, &scr_ana, &scr_ft4, &scr_sstv};

static struct {
    bool ready;
    lv_obj_t *scr;
    gk_scr cur, prev;   // prev: the screen before, for a screen's BACK
    int want;           // the screen to build at the next gui_poll, -1 none
    uint32_t t_upd, release_at;
    lv_obj_t *toast, *toast_l;
    uint32_t toast_until;
} G;

// ---------------------------------------------------------------- the radio, as the screens show it
int gk_band_now(void) {
    const osw_radio *r = gk_radio();
    return bands_find(r->region, r->vfo[r->cur]);
}

void gk_band_label(int i, char *buf, size_t n) {
    const osw_band *b = bands_get(i);
    if (!b) {
        snprintf(buf, n, "\xe2\x80\x93");   // en dash: between the bands
        return;
    }
    size_t k = strcspn(b->name, "m");   // "20m" -> "20 m"
    snprintf(buf, n, "%.*s m", (int)k, b->name);
}

bool gk_band_locked(int i) {
    const osw_band *b = bands_get(i);
    return b && (b->flags & BAND_F_CB) && !(g_app.set.tx11_enabled && hk_tx11_cut(&g_app.hk));
}

void gk_mode_text(osw_mode m, char *buf, size_t n) {
    gk_upper(buf, m == MODE_AM && g_rx.sam ? "sam" : mode_name(m), n);
}

void gk_upper(char *dst, const char *src, size_t n) {
    size_t i = 0;
    for (; src[i] && i + 1 < n; i++)
        dst[i] = (char)(src[i] >= 'a' && src[i] <= 'z' ? src[i] - 32 : src[i]);
    dst[i] = '\0';
}

void gk_width_text(int hz, char *buf, size_t n, bool unit_k) {
    if (hz >= 1000)
        snprintf(buf, n, unit_k ? "%d.%dk" : "%d.%d kHz", hz / 1000, hz / 100 % 10);
    else
        snprintf(buf, n, unit_k ? "%d" : "%d Hz", hz);
}

void gk_tx_reason(char *buf, size_t n, bool *ok) {
    hal_lock();
    txg g = g_app.txg;
    txg_reason r = g.state == TXS_RX ? txg_check(&g_app.txg, TXSRC_PTT, radio_tx_hz(gk_radio())) : TXR_OK;
    hal_unlock();
    *ok = r == TXR_OK && APP_TX_ENABLED;
    if (g.state != TXS_RX) {
        snprintf(buf, n, "transmitting (%s): %s", txg_source_name(g.src),
                 g.limit != TXL_NONE ? txg_limit_text(g.limit) : "the full power of the band");
    } else if (r == TXR_OK && !APP_TX_ENABLED) {
        snprintf(buf, n, "allowed by the protection; this firmware does not transmit");
    } else if (r == TXR_OK) {
        snprintf(buf, n, "ready to transmit%s%s", g.last != TXR_OK ? "; last: " : "",
                 g.last != TXR_OK ? txg_reason_text(g.last) : "");
    } else {
        snprintf(buf, n, "%s", txg_reason_text(r));
    }
}

// ---------------------------------------------------------------- the status line
void gk_status_build(lv_obj_t *scr, gk_status *s, bool tx) {
    s->bar = box(scr, 0, 0, W, 21, COL(K_PANEL), 0);
    lv_obj_set_style_border_side(s->bar, LV_BORDER_SIDE_BOTTOM, 0);
    outline(s->bar, tx ? COL(K_RED) : COL(K_BORDER), tx ? 2 : 1);
    s->left = flex_row(s->bar);
    lv_obj_set_pos(s->left, 5, 0);
    s->right = flex_row(s->bar);
    lv_obj_align(s->right, LV_ALIGN_TOP_RIGHT, -6, 0);
    s->volt = bar_text(s->right, &osw_font_sans_11, COL(K_DIM), 9);
    s->temp = bar_text(s->right, &osw_font_sans_11, COL(K_DIM), 9);
    s->pc = lv_obj_create(s->right);
    lv_obj_remove_style_all(s->pc);
    lv_obj_set_size(s->pc, LV_SIZE_CONTENT, 12);
    lv_obj_set_style_pad_left(s->pc, 3, 0);
    lv_obj_set_style_pad_right(s->pc, 3, 0);
    lv_obj_set_style_radius(s->pc, 3, 0);
    outline(s->pc, COL(K_CYAN), 1);
    lv_obj_set_style_margin_right(s->pc, 10, 0);
    lv_obj_set_clickable(s->pc, false);
    lv_obj_t *pc = label(s->pc, &osw_font_sans_bold_8, COL(K_CYAN));
    lv_label_set_text(pc, "PC");
    lv_obj_align(pc, LV_ALIGN_LEFT_MID, 0, 0);
    s->clock = bar_text(s->right, &osw_font_sans_bold_11, COL(K_TEXT), 3);
    lv_obj_t *utc = label(s->right, &osw_font_sans_8, COL(K_DIM));
    lv_label_set_text(utc, "UTC");
}

void gk_status_update(gk_status *s) {
    char t[32];
    const hk_t *h = &g_app.hk;
    if (h->ads) {
        snprintf(t, sizeof t, "%.1f V", (double)h->vin);
        set_text(s->volt, t);
        snprintf(t, sizeof t, "%d\xc2\xb0" "C", (int)lroundf(h->t_pa));
        set_text(s->temp, t);
        set_color(s->temp, h->t_pa >= 60.0f ? COL(K_AMBER) : COL(K_DIM));
        show(s->volt, true);
    } else {   // the bench: no sensors but the chip's own
        snprintf(t, sizeof t, "%d\xc2\xb0" "C", (int)lroundf(h->chip_c));
        set_text(s->temp, t);
        show(s->volt, false);
    }
    show(s->pc, hal_con_connected());
    int64_t ms;
    if (app_utc_ms(&ms)) {
        long sec = (long)((ms / 1000) % 86400);
        snprintf(t, sizeof t, "%02ld:%02ld:%02ld", sec / 3600, sec / 60 % 60, sec % 60);
        set_text(s->clock, t);
    } else {
        set_text(s->clock, "--:--:--");
    }
}

// ---------------------------------------------------------------- the soft keys
static void on_softkey(lv_event_t *e) {
    if (k_scr[G.cur]->key)
        k_scr[G.cur]->key(event_ud(e));
}

void gk_keys_build(lv_obj_t *scr, gk_keys *k, int n, int y, const char *const *names) {
    memset(k, 0, sizeof *k);
    k->n = n;
    float kw = (float)(W - 4 - 4 * (n - 1)) / (float)n;
    for (int i = 0; i < n; i++) {
        int x0 = (int)lroundf(2.0f + (float)i * (kw + 4.0f)), w = (int)kw + 1;
        lv_obj_t *b = button(scr, x0, y, w, 45, on_softkey, i);
        // the children sit inside the border: one pixel less than in the mockup
        int cx = (int)(kw / 2.0f) - 1;
        al_init(&k->l[i], b, &osw_font_sans_bold_12, COL(K_TEXT), cx, 14, 'm', 'm', names[i]);
        al_init(&k->v[i], b, &osw_font_sans_10, COL(K_DIM), cx, 31, 'm', 'm', "");
        k->key[i] = b;
        k->style[i] = -1;
    }
}

void gk_keys_style(gk_keys *k, int i, int style) {
    if (k->style[i] == style)
        return;
    k->style[i] = (int8_t)style;
    lv_color_t bg = style == KEY_ON ? COL(K_ON_BG) : style == KEY_TX ? COL(K_TX_BG) : COL(K_PANEL2);
    lv_color_t bd = style == KEY_ON ? COL(K_CYAN) : style == KEY_TX ? COL(K_RED) : COL(K_BORDER);
    lv_color_t tc = style == KEY_ON ? COL(K_CYAN) : style == KEY_TX ? COL(K_TX_TEXT) : COL(K_DIM);
    lv_obj_set_style_bg_color(k->key[i], bg, 0);
    lv_obj_set_style_border_color(k->key[i], bd, 0);
    lv_obj_set_style_text_color(k->v[i].o, tc, 0);
}

// ---------------------------------------------------------------- the frequency
static gk_freq *g_freq_tapped;   // the frequency a tap goes to (one per screen)

// The place value of the digit at screen x, 0 if none.
static uint32_t digit_at(const gk_freq *f, int x) {
    const char *b = f->big.text, *s = f->small.text;
    int nmhz = (int)strcspn(b, ".");
    uint32_t place = 1;
    for (int i = 0; i < nmhz; i++)
        place *= 10;
    int x0 = f->big.x;
    for (int i = 0; b[i]; i++) {
        char pre[16];
        snprintf(pre, sizeof pre, "%.*s", i + 1, b);
        int x1 = f->big.x + text_w(f->big.f, pre);
        if (b[i] != '.') {
            place /= 10;   // 10 MHz, 1 MHz, then 100 kHz ...
            if (x >= x0 && x < x1)
                return i < nmhz ? place * 1000000u : place;
        } else {
            place = 1000000u;   // the kHz digits: 100 kHz, 10 kHz, 1 kHz
        }
        x0 = x1;
    }
    static const uint32_t hz[3] = {100, 10, 1};
    for (int i = 0, d = 0; s[i]; i++) {
        char pre[16];
        snprintf(pre, sizeof pre, "%.*s", i + 1, s);
        int x1 = f->small.x + text_w(f->small.f, pre);
        if (s[i] != '.') {
            if (x >= x0 && x < x1 && d < 3)
                return hz[d];
            d++;
        }
        x0 = x1;
    }
    return 0;
}

static void on_freq_tap(lv_event_t *e) {
    (void)e;
    if (!g_freq_tapped)
        return;
    if (g_freq_tapped->channel) {
        app_cb_toggle();
        return;
    }
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    uint32_t step = digit_at(g_freq_tapped, p.x);
    if (step)
        gk_radio()->step_hz = step > 1000000u ? 1000000u : step;
}

static void on_ch_tap(lv_event_t *e) {
    (void)e;
    app_cb_toggle();
}

#define FREQ_X 34

void gk_freq_build(lv_obj_t *scr, gk_freq *f, int y, bool large, bool info) {
    memset(f, 0, sizeof *f);
    f->y = y;
    f->ch_on = f->quiet = -1;
    lv_obj_t *vb = box(scr, 6, y - 30, 21, 18, COL(K_PANEL2), 4);
    outline(vb, COL(K_BORDER), 1);
    al_init(&f->vfo, scr, &osw_font_sans_bold_11, COL(K_CYAN), 16, y - 21, 'm', 'm', "A");
    alabel cap;
    al_init(&cap, scr, &osw_font_sans_7, COL(K_DIM), 16, y - 4, 'm', 'm', "VFO");
    f->cap = cap.o;
    al_init(&f->ch, scr, &osw_font_sans_bold_15, COL(K_CYAN), FREQ_X, y, 'l', 's', "CH");
    show(f->ch.o, false);
    al_init(&f->big, scr, large ? &osw_font_freq_44 : &osw_font_freq_34, COL(K_TEXT), FREQ_X, y, 'l', 's', "");
    al_init(&f->small, scr, large ? &osw_font_freq_26 : &osw_font_freq_20, COL(K_TEXT), FREQ_X, y, 'l', 's', "");
    f->ul = box(scr, 0, y + 3, 10, 2, COL(K_CYAN), 0);
    if (info)
        al_init(&f->info, scr, &osw_font_sans_10, COL(K_DIM), 34, y + 15, 'l', 's', "");
    f->hit = lv_obj_create(scr);   // over the digits: a tap makes the digit the tuning step
    lv_obj_remove_style_all(f->hit);
    lv_obj_set_pos(f->hit, 30, large ? y - 42 : y - 32);
    lv_obj_set_size(f->hit, 260, large ? 48 : 38);
    lv_obj_set_clickable(f->hit, true);
    lv_obj_add_event_cb(f->hit, on_freq_tap, LV_EVENT_CLICKED, NULL);
    f->chb = button(scr, 6, y - 9, 21, 18, on_ch_tap, 0);   // on 11 m, instead of the word under the VFO's box
    lv_obj_set_style_radius(f->chb, 4, 0);
    lv_obj_set_ext_click_area(f->chb, 8);
    al_init(&f->chb_l, f->chb, &osw_font_sans_bold_9, COL(K_DIM), 9, 8, 'm', 'm', "CH");
    show(f->chb, false);
    g_freq_tapped = f;
}

// 11 m: the box CH, and whether the knob rests (the underline of the step then grey).
static void freq_marks(gk_freq *f, bool cb, bool knob, bool quiet) {
    show(f->cap, !cb);
    show(f->chb, cb);
    if (f->ch_on != (int8_t)knob) {
        f->ch_on = (int8_t)knob;
        lv_obj_set_style_bg_color(f->chb, knob ? COL(K_ON_BG) : COL(K_PANEL2), 0);
        lv_obj_set_style_border_color(f->chb, knob ? COL(K_CYAN) : COL(K_BORDER), 0);
        set_color(f->chb_l.o, knob ? COL(K_CYAN) : COL(K_DIM));
    }
    if (f->quiet != (int8_t)quiet) {
        f->quiet = (int8_t)quiet;
        lv_obj_set_style_bg_color(f->ul, quiet ? COL(K_FAINT) : COL(K_CYAN), 0);
        set_color(f->ch.o, quiet ? COL(K_FAINT) : COL(K_CYAN));
    }
}

void gk_freq_update(gk_freq *f, const osw_radio *r) {
    uint32_t hz = r->vfo[r->cur];
    bool knob = app_cb_knob();   // on 11 m, and the knob steps through the channels
    int ch = knob ? cb_channel(hz) : 0;
    char big[16], small[16], pre[16];
    freq_marks(f, cb_range(hz), knob, app_knob_quiet());
    snprintf(big, sizeof big, "%lu.%03lu", (unsigned long)(hz / 1000000u), (unsigned long)(hz / 1000u % 1000u));
    snprintf(small, sizeof small, ".%03lu", (unsigned long)(hz % 1000u));
    if (ch) {
        memcpy(small, big, sizeof small);
        snprintf(big, sizeof big, "%d", ch);
    }
    f->channel = ch != 0;
    al_set(&f->vfo, r->cur ? "B" : "A");
    show(f->ch.o, ch != 0);
    al_move(&f->big, ch ? FREQ_X + text_w(f->ch.f, "CH") + 5 : FREQ_X);
    al_set(&f->big, big);
    al_move(&f->small, f->big.x + text_w(f->big.f, big) + (ch ? 14 : 0));
    al_set(&f->small, small);
    show(f->ul, !knob);
    if (knob)
        return;
    // the underline: the digit of the largest power of ten in the step
    uint32_t p = 1;
    while (p * 10 <= r->step_hz && p < 1000000u)
        p *= 10;
    int nmhz = (int)strcspn(big, "."), xs, wd;
    if (p >= 1000) {   // a digit of the big part
        int idx = p >= 1000000u ? nmhz - 1 : nmhz + (p == 100000u ? 1 : p == 10000u ? 2 : 3);
        snprintf(pre, sizeof pre, "%.*s", idx, big);
        xs = f->big.x + text_w(f->big.f, pre);
        wd = text_w(f->big.f, "0");
    } else {
        int idx = p == 100 ? 1 : p == 10 ? 2 : 3;
        snprintf(pre, sizeof pre, "%.*s", idx, small);
        xs = f->small.x + text_w(f->small.f, pre);
        wd = text_w(f->small.f, "0");
    }
    lv_obj_set_pos(f->ul, xs + 1, f->y + 3);
    lv_obj_set_width(f->ul, wd - 1);
}

// ---------------------------------------------------------------- transmitting
#define TX_HOLD_MS 1000u

void gk_pill_tx(lv_obj_t *text, int *shown) {
    bool tx = tx_active();
    if ((int)tx == *shown)
        return;
    *shown = tx;
    lv_obj_set_style_bg_color(lv_obj_get_parent(text), tx ? COL(K_RED) : COL(K_GREEN), 0);
    set_color(text, tx ? lv_color_white() : COL(K_DARK));
    set_text(text, tx ? "TX" : "RX");
}

bool gk_tx_meter(float *pep_w, float *swr) {
    static float pep, s;
    static uint32_t pep_t, s_t;
    bool tx = tx_active();
    tx_meter m;
    tx_meter_get(&m);
    uint32_t now = hal_ms();
    if (!tx) {
        pep = s = 0.0f;
    } else if (m.running) {
        float p = m.pep_w > m.fwd_w ? m.pep_w : m.fwd_w;
        if (p >= pep || now - pep_t > TX_HOLD_MS) {
            pep = p;
            pep_t = now;
        }
        if (m.fwd_w > g_brd->ana_min_w) {   // the coupler's diodes need so much to tell an SWR
            s = m.swr;
            s_t = now;
        } else if (now - s_t > TX_HOLD_MS) {
            s = 0.0f;
        }
    }
    *pep_w = pep;
    *swr = s;
    return tx;
}

// ---------------------------------------------------------------- the S-meter
#define SM_H 10
#define SM_WMAX 200
#define SM_SCALE 7

static struct {
    int x0, x1, y0;
    lv_obj_t *cv, *scale[SM_SCALE];
    alabel text, dbm;
    int shown, peak_shown;   // what the bar shows, in half dB; transmitting, its length in pixels
    bool tx;
} SM;
static uint16_t g_sbuf[SM_WMAX * SM_H];

static int sm_x(float v) {   // v: dB above S0 (S9 = 54 dB)
    const float s9x = (float)SM.x0 + (float)(SM.x1 - SM.x0) * 0.6f;
    float x = v <= 54.0f ? (float)SM.x0 + v / 54.0f * (s9x - (float)SM.x0)
                         : s9x + (v - 54.0f) / 40.0f * ((float)SM.x1 - s9x);
    return (int)lroundf(x);
}

void gk_smeter_build(lv_obj_t *scr, int x0, int x1, int y0) {
    static const struct {
        int v;
        const char *t;
    } sc[SM_SCALE] = {{6, "1"}, {18, "3"}, {30, "5"}, {42, "7"}, {54, "9"}, {74, "+20"}, {94, "+40"}};
    memset(&SM, 0, sizeof SM);
    SM.x0 = x0;
    SM.x1 = x1 - x0 + 1 > SM_WMAX ? x0 + SM_WMAX - 1 : x1;
    SM.y0 = y0;
    for (int i = 0; i < SM_SCALE; i++)
        if (sc[i].v != 74 || SM.x1 - SM.x0 >= 160) {   // a narrow meter has no room for +20
            alabel a;
            al_init(&a, scr, &osw_font_sans_bold_9, sc[i].v > 54 ? COL(K_AMBER) : COL(K_DIM),
                    sc[i].v < 94 ? sm_x((float)sc[i].v) : SM.x1, y0 + 4, sc[i].v < 94 ? 'm' : 'r', 'm', sc[i].t);
            SM.scale[i] = a.o;
        }
    SM.cv = lv_canvas_create(scr);
    lv_canvas_set_buffer(SM.cv, g_sbuf, SM.x1 - SM.x0 + 1, SM_H, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(SM.cv, SM.x0, y0 + 12);
    al_init(&SM.text, scr, &osw_font_sans_bold_15, COL(K_TEXT), SM.x0, y0 + 36, 'l', 's', "S0");
    al_init(&SM.dbm, scr, &osw_font_sans_11, COL(K_DIM), SM.x1, y0 + 36, 'r', 's', "");
    SM.shown = SM.peak_shown = -100000;
}

static void draw_smeter(int s2, int pk2) {   // in half dB above S0
    const int w = SM.x1 - SM.x0 + 1;
    const uint16_t bg = RGB565(K_PANEL2);
    for (int i = 0; i < w * SM_H; i++)
        g_sbuf[i] = bg;
    const float s9x = (float)SM.x0 + (float)(SM.x1 - SM.x0) * 0.6f, s = (float)s2 * 0.5f;
    for (int x = SM.x0; x < SM.x1 - 2; x += 4) {
        float v = (float)x <= s9x ? (float)(x - SM.x0) / (s9x - (float)SM.x0) * 54.0f
                                  : 54.0f + ((float)x - s9x) / ((float)SM.x1 - s9x) * 40.0f;
        if (v > s)
            break;
        uint16_t c = v <= 54.0f ? RGB565(K_CYAN) : v < 80.0f ? RGB565(K_AMBER) : RGB565(K_RED);
        for (int y = 1; y <= 8; y++)
            for (int k = 0; k < 3; k++)
                g_sbuf[y * w + x - SM.x0 + k] = c;
    }
    float pk = (float)pk2 * 0.5f;
    int px = sm_x(pk > 94.0f ? 94.0f : pk < 0.0f ? 0.0f : pk) - SM.x0;
    if (px >= w)
        px = w - 1;
    for (int y = 0; y < SM_H; y++)
        g_sbuf[y * w + px] = RGB565(K_TEXT);
    lv_obj_invalidate(SM.cv);
}

static void draw_power(int n) {   // a bar of n pixels
    const int w = SM.x1 - SM.x0 + 1;
    for (int i = 0; i < w * SM_H; i++)
        g_sbuf[i] = RGB565(K_PANEL2);
    for (int x = 0; x < n && x < w - 3; x += 4)
        for (int y = 1; y <= 8; y++)
            for (int k = 0; k < 3; k++)
                g_sbuf[y * w + x + k] = RGB565(K_RED);
    lv_obj_invalidate(SM.cv);
}

void gk_smeter_update(void) {
    const float s0 = RX_S9_DBM - 54.0f;
    float pep, swr;
    bool tx = gk_tx_meter(&pep, &swr);
    if (tx != SM.tx) {
        SM.tx = tx;
        SM.shown = SM.peak_shown = -100000;
        for (int i = 0; i < SM_SCALE; i++)   // the S-units are no watts
            if (SM.scale[i])
                show(SM.scale[i], !tx);
    }
    if (tx) {
        char t[24];
        int n = (int)lroundf(osw_clampf(pep / board_rated_w(), 0.0f, 1.0f) * (float)(SM.x1 - SM.x0));
        if (n != SM.shown) {
            SM.shown = n;
            draw_power(n);
        }
        snprintf(t, sizeof t, "%.1f W", (double)pep);
        al_set(&SM.text, t);
        snprintf(t, sizeof t, "SWR %.1f", (double)swr);
        al_set(&SM.dbm, swr >= 1.0f ? t : "SWR \xe2\x80\x93");
        return;
    }
    int s2 = (int)lroundf((g_rx.s_dbm - s0) * 2.0f), pk2 = (int)lroundf((g_rx.s_peak - s0) * 2.0f);
    s2 = s2 < 0 ? 0 : s2;
    pk2 = pk2 < 0 ? 0 : pk2;
    if (s2 != SM.shown || pk2 != SM.peak_shown) {
        SM.shown = s2;
        SM.peak_shown = pk2;
        draw_smeter(s2, pk2);
        char t[24];
        rx_s_text(g_rx.s_dbm, t, sizeof t);
        al_set(&SM.text, t);
        snprintf(t, sizeof t, "\xe2\x88\x92%d dBm", (int)lroundf(-g_rx.s_dbm));
        al_set(&SM.dbm, g_rx.s_dbm < 0.0f ? t : "0 dBm");
    }
}

const char *gk_smeter_text(void) {
    return SM.text.text;
}

// ---------------------------------------------------------------- a note for a moment
void gk_toast(const char *text) {
    if (!G.ready)
        return;
    if (!G.toast) {   // over every screen, and over the sheets
        G.toast = box(lv_layer_top(), 20, 222, W - 40, 44, COL(K_PANEL2), 8);
        outline(G.toast, COL(K_AMBER), 1);
        G.toast_l = label(G.toast, &osw_font_sans_bold_10, COL(K_AMBER));
        lv_obj_set_width(G.toast_l, W - 64);
        lv_label_set_long_mode(G.toast_l, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_style_text_align(G.toast_l, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_center(G.toast_l);
    }
    set_text(G.toast_l, text);
    show(G.toast, true);
    lv_obj_move_foreground(G.toast);
    G.toast_until = hal_ms() + 2500u;
    if (G.toast_until == 0)
        G.toast_until = 1;
}

// ---------------------------------------------------------------- sheets that slide in from below
#define SHEET_MAX 18

static struct {
    const gk_sheet *d;
    lv_obj_t *back, *panel;
    lv_obj_t *dead;   // a closed sheet, deleted at the next gui_poll
    lv_obj_t *btn[SHEET_MAX], *lab[SHEET_MAX];
    int8_t on[SHEET_MAX];   // what each button shows: -1 not yet
    int n;
} SH;

void gk_sheet_close(void) {
    if (SH.back) {
        lv_obj_set_hidden(SH.back, true);   // gone at once; deleted later, outside its own events
        if (SH.dead)
            lv_obj_delete(SH.dead);
        SH.dead = SH.back;
        SH.back = SH.panel = NULL;
    }
    SH.d = NULL;
    SH.n = 0;
}

static void sheet_drop(void) {   // the screen goes, and its sheet with it
    SH.back = SH.panel = SH.dead = NULL;
    SH.d = NULL;
    SH.n = 0;
}

static void sheet_refresh(void) {
    if (SH.d->refresh) {
        SH.d->refresh();
        return;
    }
    for (int i = 0; i < SH.n; i++) {
        char t[24];
        bool on = false;
        SH.d->item(i, t, sizeof t, &on);
        set_text(SH.lab[i], t);
        if (SH.on[i] != (int8_t)on) {
            SH.on[i] = (int8_t)on;
            lv_obj_set_style_bg_color(SH.btn[i], on ? COL(K_ON_BG) : COL(K_PANEL2), 0);
            lv_obj_set_style_border_color(SH.btn[i], on ? COL(K_CYAN) : COL(K_BORDER), 0);
            lv_obj_set_style_text_color(SH.lab[i], on ? COL(K_CYAN) : COL(K_TEXT), 0);
        }
    }
}

void gk_sheet_pick(int i) {
    const gk_sheet *d = SH.d;
    if (!d || i < 0 || i >= SH.n)
        return;
    if (d->pick)
        d->pick(i);
    if (SH.d != d)   // the pick closed it, or opened another
        return;
    if (d->stay)
        sheet_refresh();
    else
        gk_sheet_close();
}

static void on_sheet_btn(lv_event_t *e) {
    gk_sheet_pick(event_ud(e));
}

static void on_backdrop(lv_event_t *e) {
    if (lv_event_get_target(e) == lv_event_get_current_target(e))
        gk_sheet_close();
}

static void anim_y(void *o, int32_t v) {
    lv_obj_set_y((lv_obj_t *)o, v);
}

void gk_sheet_open(const gk_sheet *d) {
    gk_sheet_close();
    SH.d = d;
    SH.n = d->count ? d->count() : 0;
    if (!d->build && SH.n > SHEET_MAX)
        SH.n = SHEET_MAX;
    SH.back = box(G.scr, 0, 0, W, H, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(SH.back, LV_OPA_50, 0);
    lv_obj_set_clickable(SH.back, true);
    lv_obj_add_event_cb(SH.back, on_backdrop, LV_EVENT_CLICKED, NULL);
    SH.panel = box(SH.back, 0, H, W, 40, COL(K_PANEL), 12);   // the rounded bottom stays below the screen
    outline(SH.panel, COL(K_BORDER), 1);
    lv_obj_set_clickable(SH.panel, true);   // taps on the sheet stay on it
    int h;
    if (d->build) {
        h = d->build(SH.panel);
    } else {
        int rows = (SH.n + 5) / 6;
        h = 34 + rows * 44 + (d->note ? 36 : 0) + 4;
        lv_obj_t *t = label(SH.panel, &osw_font_sans_bold_12, COL(K_DIM));
        lv_label_set_text(t, d->title);
        lv_obj_set_pos(t, 11, 8);
        for (int i = 0; i < SH.n; i++) {
            lv_obj_t *b = button(SH.panel, 5 + (i % 6) * 78, 31 + (i / 6) * 44, 74, 38, on_sheet_btn, i);
            SH.btn[i] = b;
            SH.on[i] = -1;
            SH.lab[i] = label(b, &osw_font_sans_bold_12, COL(K_TEXT));
            lv_obj_set_style_text_align(SH.lab[i], LV_TEXT_ALIGN_CENTER, 0);   // two lines too
            lv_obj_center(SH.lab[i]);
        }
        if (d->note) {
            lv_obj_t *n = label(SH.panel, &osw_font_sans_10, COL(K_DIM));
            lv_obj_set_width(n, W - 24);
            lv_label_set_long_mode(n, LV_LABEL_LONG_MODE_WRAP);
            lv_label_set_text(n, d->note);
            lv_obj_set_pos(n, 11, 31 + rows * 44 + 2);
        }
    }
    lv_obj_set_height(SH.panel, h + 12);
    sheet_refresh();
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, SH.panel);
    lv_anim_set_values(&a, H, H - h);
    lv_anim_set_duration(&a, 180);
    lv_anim_set_exec_cb(&a, anim_y);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

void gk_sheet_toggle(const gk_sheet *d) {
    if (SH.d == d)
        gk_sheet_close();
    else
        gk_sheet_open(d);
}

const gk_sheet *gk_sheet_now(void) {
    return SH.d;
}

// ---------------------------------------------------------------- the band sheet: a tile per band
#define BT_COLS 4
#define BT_W 107
#define BT_H 46
#define BT_TOP 34
#define SWL_DEFAULT_HZ 7235000u   // 41 m broadcast

static struct {
    lv_obj_t *tile[SHEET_MAX];
    alabel name[SHEET_MAX], freq[SHEET_MAX], state[SHEET_MAX];
    int8_t on[SHEET_MAX];
    uint32_t swl_hz;   // the last frequency outside the amateur bands
} BT;

static int bt_count(void) {
    return bands_count() + 1;   // and SWL
}

static void bt_state(int i, char *buf, size_t n, lv_color_t *c) {
    const osw_band *b = bands_get(i);
    if (!b) {   // SWL
        snprintf(buf, n, "receive 2.5\xe2\x80\x93" "33 MHz");
        *c = COL(K_DIM);
        return;
    }
    if (b->tx_bank < 0) {
        snprintf(buf, n, "receive only");
        *c = COL(K_DIM);
    } else if (gk_band_locked(i)) {
        snprintf(buf, n, "TX locked (JP203)");
        *c = COL(K_AMBER);
    } else if (!(g_app.set.stages_fitted & (1u << b->tx_bank))) {
        snprintf(buf, n, "RX \xc2\xb7 no PA stage");
        *c = COL(K_DIM);
    } else {
        int k = (b->flags & BAND_F_CB) ? OSW_BANK_COUNT : b->tx_bank;
        char w[8];
        snprintf(buf, n, "TX %s W", board_watts(w, sizeof w, g_app.set.max_pep_dw[k]));
        *c = COL(K_GREEN);
    }
}

// Where a tap on tile i goes: the dial now if it is in that band, else the band's usual frequency for the mode.
static void bt_freq(int i, char *buf, size_t n) {
    const osw_radio *r = gk_radio();
    const osw_band *b = bands_get(i);
    uint32_t f;
    const char *m;
    char mu[8];
    if (!b) {
        f = BT.swl_hz;
        m = "AM";
    } else if (i == gk_band_now()) {
        f = r->vfo[r->cur];
        gk_mode_text(r->mode, mu, sizeof mu);
        m = mu;
    } else {
        bool cw = r->mode == MODE_CW || r->mode == MODE_CWR, dig = r->mode == MODE_DIGU || r->mode == MODE_DIGL;
        int reg = (r->region >= 1 && r->region <= 3) ? r->region - 1 : 0;
        f = cw && b->cw_hz ? b->cw_hz : dig && b->ft8_hz ? b->ft8_hz : b->ssb_hz ? b->ssb_hz : b->lo_hz[reg];
        gk_upper(mu, mode_name(app_band_mode(i)), sizeof mu);
        m = mu;
    }
    int ch = b && (b->flags & BAND_F_CB) && g_app.set.cb_knob ? cb_channel(f) : 0;
    if (ch)
        snprintf(buf, n, "CH %d  %s", ch, m);
    else
        snprintf(buf, n, "%lu.%03lu  %s", (unsigned long)(f / 1000000u), (unsigned long)(f / 1000u % 1000u), m);
}

static void bt_pick(int i) {
    osw_radio *r = gk_radio();
    if (g_app.locked) {
        gk_toast("The tuning is locked.");
        return;
    }
    if (i < bands_count()) {
        app_band_select(i);
    } else if (radio_set_vfo(r, r->cur, BT.swl_hz)) {
        radio_set_mode(r, MODE_AM);
    }
}

static void on_tile(lv_event_t *e) {
    gk_sheet_pick(event_ud(e));
}

static void bt_refresh(void) {
    int now = gk_band_now();
    const osw_radio *r = gk_radio();
    if (now < 0 && bands_rx_ok(r->vfo[r->cur]))
        BT.swl_hz = r->vfo[r->cur];
    for (int i = 0; i < SH.n; i++) {
        char t[32];
        lv_color_t c;
        bt_freq(i, t, sizeof t);
        al_set(&BT.freq[i], t);
        bt_state(i, t, sizeof t, &c);
        al_set(&BT.state[i], t);
        set_color(BT.state[i].o, c);
        bool on = i < bands_count() ? i == now : now < 0;
        if (BT.on[i] != (int8_t)on) {
            BT.on[i] = (int8_t)on;
            lv_obj_set_style_bg_color(BT.tile[i], on ? COL(K_ON_BG) : COL(K_PANEL2), 0);
            outline(BT.tile[i], on ? COL(K_CYAN) : COL(K_BORDER), on ? 2 : 1);
            set_color(BT.name[i].o, on ? COL(K_CYAN) : COL(K_TEXT));
        }
    }
}

static void on_bt_key(lv_event_t *e) {
    switch (event_ud(e)) {
    case 0:
        gk_sheet_open(&gk_mem_sheet);
        break;
    case 1:
        gk_sheet_close();
        gk_scan_toggle();
        break;
    case 2:
        gk_sheet_open(&gk_keypad_sheet);
        break;
    default:
        gk_sheet_close();
        break;
    }
}

static int bt_build(lv_obj_t *p) {
    if (!BT.swl_hz)
        BT.swl_hz = SWL_DEFAULT_HZ;
    lv_obj_t *grip = box(p, W / 2 - 18, 5, 36, 3, COL(K_FAINT), 2);
    (void)grip;
    al_fixed(p, &osw_font_sans_bold_15, COL(K_TEXT), 16, 20, 'l', 'm', "Band");
    al_fixed(p, &osw_font_sans_9, COL(K_DIM), W - 16, 20, 'r', 'm', "tap to switch  \xc2\xb7  ENTER: any frequency");
    for (int i = 0; i < SH.n; i++) {
        int cx = i % BT_COLS, cy = i / BT_COLS;
        lv_obj_t *t = button(p, 15 + cx * (BT_W + 7), BT_TOP + cy * (BT_H + 6), BT_W, BT_H, on_tile, i);
        lv_obj_set_style_radius(t, 8, 0);
        BT.tile[i] = t;
        BT.on[i] = -1;
        char nm[16];
        if (i < bands_count())
            gk_band_label(i, nm, sizeof nm);
        else
            snprintf(nm, sizeof nm, "SWL");
        al_init(&BT.name[i], t, &osw_font_sans_bold_15, COL(K_TEXT), 9, 11, 'l', 'm', nm);
        al_init(&BT.freq[i], t, &osw_font_sans_bold_11, COL(K_TEXT), 9, 26, 'l', 'm', "");
        al_init(&BT.state[i], t, &osw_font_sans_9, COL(K_DIM), 9, 37, 'l', 'm', "");
    }
    int rows = (SH.n + BT_COLS - 1) / BT_COLS, ky = BT_TOP + rows * (BT_H + 6) + 2;
    static const char *const names[4] = {"MEMORY", "SCAN", "ENTER", "CLOSE"};
    static const char *const vals[4] = {"channels", "to a signal", "frequency", ""};
    float kw = (float)(W - 4 - 12) / 4.0f;
    for (int i = 0; i < 4; i++) {
        lv_obj_t *b = button(p, (int)lroundf(2.0f + (float)i * (kw + 4.0f)), ky, (int)kw + 1, 45, on_bt_key, i);
        int cx = (int)(kw / 2.0f) - 1;
        al_fixed(b, &osw_font_sans_bold_12, COL(K_TEXT), cx, 14, 'm', 'm', names[i]);
        al_fixed(b, &osw_font_sans_10, COL(K_DIM), cx, 31, 'm', 'm', vals[i]);
    }
    return ky + 45 + 3;
}

const gk_sheet gk_band_sheet = {"BAND", bt_count, NULL, bt_pick, false, NULL, bt_build, bt_refresh};

// ---------------------------------------------------------------- the memory channels and the scan
static bool g_mem_store;   // the next channel picked takes the dial

void gk_scan_toggle(void) {
    scan_view v;
    scan_get(&v);
    if (v.kind != SCAN_OFF) {
        scan_stop();
        gk_toast("The scan is over.");
        return;
    }
    bool any = false;
    for (int i = 0; i < OSW_MEMS; i++)
        any = any || mem_used(i);
    const char *why = scan_start(any ? SCAN_MEM : SCAN_BAND);
    static char t[96];
    if (why)
        snprintf(t, sizeof t, "No scan: %s.", why);
    else
        snprintf(t, sizeof t, "%s; it stops on a signal, the knob ends it.",
                 any ? "Scanning the memory channels" : "Scanning the band (no channel is set)");
    gk_toast(t);
}

static int memsh_count(void) {
    return 2 + OSW_MEMS;
}
static void memsh_item(int i, char *buf, size_t n, bool *on) {
    const osw_radio *r = gk_radio();
    if (i < 2) {
        scan_view v;
        scan_get(&v);
        snprintf(buf, n, "%s", i ? "scan" : "store");
        *on = i ? v.kind == SCAN_MEM : g_mem_store;
        return;
    }
    uint32_t hz;
    int m;
    if (mem_get(i - 2, &hz, &m)) {
        char mn[8];
        gk_upper(mn, mode_name((osw_mode)m), sizeof mn);
        snprintf(buf, n, "%lu.%04lu\n%s", (unsigned long)(hz / 1000000u), (unsigned long)(hz / 100u % 10000u), mn);
        *on = hz == r->vfo[r->cur] && m == (int)r->mode;
    } else {
        snprintf(buf, n, "%d\n\xe2\x80\x93", i - 1);
        *on = false;
    }
}
static void memsh_pick(int i) {
    static char t[80];
    if (i == 0) {
        g_mem_store = !g_mem_store;
        return;
    }
    if (i == 1) {
        scan_view v;
        scan_get(&v);
        if (v.kind == SCAN_MEM) {
            scan_stop();
        } else {
            const char *why = scan_start(SCAN_MEM);
            if (why) {
                snprintf(t, sizeof t, "No scan: %s.", why);
                gk_toast(t);
            }
        }
        return;
    }
    if (g_mem_store) {
        g_mem_store = false;
        mem_store(i - 2);
        snprintf(t, sizeof t, "Channel %d holds the dial now (SAVE in the settings keeps it).", i - 1);
        gk_toast(t);
        return;
    }
    const char *why = mem_recall(i - 2);
    if (why) {
        snprintf(t, sizeof t, "Channel %d: %s.", i - 1, why);
        gk_toast(t);
    }
}
const gk_sheet gk_mem_sheet = {"MEMORY", memsh_count, memsh_item, memsh_pick, true,
                               "A channel tunes to it; STORE, then a channel, puts the dial into it. SCAN goes "
                               "through the channels and stops on a signal (the squelch, else S5).",
                               NULL, NULL};

// ---------------------------------------------------------------- ENTER: a frequency by its digits
static struct {
    char s[12];
    alabel text;
} KP;

#define KP_N 16
static const char *const k_kp[KP_N] = {"1", "2", "3", "4",   "5",   "\xe2\x8c\xab", "6",     "7",
                                       "8", "9", "0", ".",   "kHz", "MHz",          "Clear", "Cancel"};

static int kp_count(void) {
    return KP_N;
}

static void kp_show(void) {
    char t[24];
    snprintf(t, sizeof t, "%s", KP.s[0] ? KP.s : "0");
    al_set(&KP.text, t);
}

static void kp_enter(double mult) {
    double v = 0.0;
    if (KP.s[0])
        sscanf(KP.s, "%lf", &v);
    double hz = v * mult;
    osw_radio *r = gk_radio();
    if (!(hz >= OSW_RX_MIN_HZ && hz <= OSW_RX_MAX_HZ)) {
        gk_toast("The receiver covers 2.5 to 33 MHz.");
        return;
    }
    if (g_app.locked) {
        gk_toast("The tuning is locked.");
        return;
    }
    radio_set_vfo(r, r->cur, (uint32_t)lround(hz));
    KP.s[0] = '\0';
    gk_sheet_close();
}

static void kp_pick(int i) {
    size_t n = strlen(KP.s);
    if (i <= 4 || (i >= 6 && i <= 10)) {   // a digit
        if (n + 1 < sizeof KP.s)
            KP.s[n] = k_kp[i][0], KP.s[n + 1] = '\0';
    } else if (i == 5) {
        if (n)
            KP.s[n - 1] = '\0';
    } else if (i == 11) {
        if (!strchr(KP.s, '.') && n + 1 < sizeof KP.s)
            KP.s[n] = '.', KP.s[n + 1] = '\0';
    } else if (i == 12) {
        kp_enter(1e3);
        return;
    } else if (i == 13) {
        kp_enter(1e6);
        return;
    } else if (i == 14) {
        KP.s[0] = '\0';
    } else {
        KP.s[0] = '\0';
        gk_sheet_close();
        return;
    }
    kp_show();
}

static void on_kp(lv_event_t *e) {
    gk_sheet_pick(event_ud(e));
}

static int kp_build(lv_obj_t *p) {
    al_fixed(p, &osw_font_sans_bold_15, COL(K_TEXT), 16, 20, 'l', 'm', "Frequency");
    lv_obj_t *f = box(p, 150, 8, W - 166, 26, COL(K_BG), 5);
    outline(f, COL(K_BORDER), 1);
    al_init(&KP.text, f, &osw_font_sans_bold_15, COL(K_AMBER), W - 166 - 10, 12, 'r', 'm', "0");
    KP.s[0] = '\0';
    for (int i = 0; i < KP_N; i++) {
        lv_obj_t *b = button(p, 5 + (i % 6) * 78, 42 + (i / 6) * 44, 74, 38, on_kp, i);
        lv_obj_t *l = label(b, &osw_font_sans_bold_13, i >= 12 ? COL(K_CYAN) : COL(K_TEXT));
        lv_label_set_text(l, k_kp[i]);
        lv_obj_center(l);
    }
    al_fixed(p, &osw_font_sans_9, COL(K_DIM), 5 + 4 * 78 + 4, 42 + 2 * 44 + 19, 'l', 'm',
             "the digits, then kHz or MHz");
    kp_show();
    return 42 + 3 * 44 + 16;
}

static void kp_refresh(void) {
}

const gk_sheet gk_keypad_sheet = {"FREQUENCY", kp_count, NULL, kp_pick, true, NULL, kp_build, kp_refresh};

// ---------------------------------------------------------------- MENU: the screens
static const struct {
    const char *name;
    int scr;   // gk_scr, or -1: a note, -2 the band sheet, -3 the keypad, -4 the WSPR beacon
    const char *note;
} k_menu[] = {
    {"Receive", SCR_RX, NULL},
    {"Transmit", SCR_TX, NULL},
    {"FT8", SCR_FT8, NULL},
    {"FT4", SCR_FT4, NULL},
    {"CW", SCR_CW, NULL},
    {"Self-test", SCR_TEST, NULL},
    {"Band", -2, NULL},
    {"Frequency", -3, NULL},
    {"Settings", SCR_SET, NULL},
    {"Touch", SCR_CAL, NULL},
    {"Analyser", SCR_ANA, NULL},
    {"WSPR", -4, NULL},
    {"SSTV", SCR_SSTV, NULL},
};

static int menu_count(void) {
    return (int)(sizeof k_menu / sizeof k_menu[0]);
}

static void menu_item(int i, char *buf, size_t n, bool *on) {
    snprintf(buf, n, "%s", k_menu[i].name);
    *on = k_menu[i].scr == (int)G.cur;
}

static void menu_pick(int i) {
    if (k_menu[i].scr >= 0) {
        gk_show((gk_scr)k_menu[i].scr);
    } else if (k_menu[i].scr == -2) {
        gk_sheet_open(&gk_band_sheet);
    } else if (k_menu[i].scr == -3) {
        gk_sheet_open(&gk_keypad_sheet);
    } else if (k_menu[i].scr == -4) {
        gk_sheet_open(&gk_wspr_sheet);
    } else {
        gk_toast(k_menu[i].note);
    }
}

const gk_sheet gk_menu_sheet = {"MENU", menu_count, menu_item, menu_pick, false, NULL, NULL, NULL};

// ---------------------------------------------------------------- screens
void gk_show(gk_scr s) {
    if ((unsigned)s < SCR_COUNT)
        G.want = (int)s;
}

gk_scr gk_current(void) {
    return G.cur;
}

gk_scr gk_previous(void) {
    return G.prev;
}

static void build_screen(gk_scr s) {
    if (G.ready && k_scr[G.cur]->leave)
        k_scr[G.cur]->leave();
    sheet_drop();
    g_freq_tapped = NULL;
    lv_obj_clean(G.scr);
    if (G.ready && s != G.cur)
        G.prev = G.cur;
    G.cur = s;
    k_scr[s]->build(G.scr);
    k_scr[s]->update();
}

// The controls' actions that belong to the display (app.c hands them over).
static void ui_action(key_action a) {
    if (!G.ready)
        return;
    switch (a) {
    case ACT_MENU:
        gk_sheet_toggle(&gk_menu_sheet);
        break;
    case ACT_BAND_SHEET:
        gk_sheet_toggle(&gk_band_sheet);
        break;
    case ACT_MODE_SHEET:
        gk_sheet_toggle(&gk_mode_sheet);
        break;
    case ACT_FREQ_ENTRY:
        gk_sheet_toggle(&gk_keypad_sheet);
        break;
    case ACT_MEMORY:
        gk_sheet_toggle(&gk_mem_sheet);
        break;
    case ACT_SCAN:
        gk_scan_toggle();
        break;
    case ACT_CW_MEM1:
    case ACT_CW_MEM2:
    case ACT_CW_MEM3:
    case ACT_CW_MEM4:
        gk_toast("The CW memories are sent in CW and CW-R.");
        break;
    case ACT_VOICE_MEM1:
    case ACT_VOICE_MEM2: {
        int i = (int)(a - ACT_VOICE_MEM1);
        static char msg[64];
        if (vmem_len_s(i) <= 0.0f)
            snprintf(msg, sizeof msg, "Voice memory %d is empty.", i + 1);
        else
            snprintf(msg, sizeof msg, "Voice memories play in SSB, AM and FM.");
        gk_toast(msg);
        break;
    }
    case ACT_SCREENSHOT: {   // to the PC as an event: the picture (the board) or the file written (the simulator)
        lv_refr_now(NULL);
        out_t *o = app_event_begin("shot");
        const char *why = gui_plat_shot(o, NULL, false);
        if (o) {
            if (why)
                out_str(o, "error", why);
            out_end(o, 0);
        }
        gk_toast(why ? why : "Screenshot taken.");
        break;
    }
    default:
        break;
    }
}

// ---------------------------------------------------------------- console
static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: %s", u);
    return -1;
}

static void out_gui(out_t *o) {
    out_str(o, "screen", k_scr[G.cur]->name);
    out_str(o, "sheet", SH.d ? SH.d->title : "none");
    out_uint(o, "frames", gui_plat_frames());
    lv_mem_monitor_t m;
    lv_mem_monitor(&m);
    out_uint(o, "lv_mem_used", m.total_size - m.free_size);   // LVGL's own heap (LV_MEM_SIZE): objects, styles, texts
    out_uint(o, "lv_mem_max", m.max_used);
    out_uint(o, "lv_mem_size", m.total_size);
    if (k_scr[G.cur]->status)
        k_scr[G.cur]->status(o);
    if (G.toast && !lv_obj_is_hidden(G.toast))
        out_str(o, "note", lv_label_get_text(G.toast_l));
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_gui(o);
    return 0;
}

static int c_screen(out_t *o, int argc, char **argv) {
    if (argc > 1) {
        int s;
        for (s = 0; s < SCR_COUNT; s++)
            if (!strcmp(argv[1], k_scr[s]->name))
                break;
        if (s == SCR_COUNT)
            return usage(o, "gui screen receive|transmit|ft8|ft4|cw|selftest|touchcal|settings|analyser|sstv");
        gk_show((gk_scr)s);
        out_str(o, "next", k_scr[s]->name);
    }
    out_gui(o);
    return 0;
}

static bool point(int argc, char **argv, long *x, long *y) {
    return arg_long(argc, argv, "x", x) && arg_long(argc, argv, "y", y) && *x >= 0 && *x < W && *y >= 0 && *y < H;
}

static int c_tap(out_t *o, int argc, char **argv) {
    long x, y;
    if (!point(argc, argv, &x, &y))
        return usage(o, "gui tap x=<0-479> y=<0-319>");
    gui_plat_touch((int)x, (int)y, true);
    G.release_at = hal_ms() + 100u;   // gui_poll lets go
    if (G.release_at == 0)
        G.release_at = 1;
    out_gui(o);
    return 0;
}

static int c_touch(out_t *o, int argc, char **argv) {
    long x, y;
    if (arg_flag(argc, argv, "up")) {
        gui_plat_touch(0, 0, false);
    } else {
        if (!point(argc, argv, &x, &y))
            return usage(o, "gui touch x=<0-479> y=<0-319> | gui touch up");
        gui_plat_touch((int)x, (int)y, true);
    }
    out_gui(o);
    return 0;
}

static int c_key(out_t *o, int argc, char **argv) {
    long k;
    if (argc < 2 || !parse_long(argv[1], &k) || k < 1 || k > NKEYS)
        return usage(o, "gui key <1-6>   the soft keys of the screen, from the left");
    if (k_scr[G.cur]->key)
        k_scr[G.cur]->key((int)k - 1);
    out_gui(o);
    return 0;
}

static int c_pick(out_t *o, int argc, char **argv) {
    long i;
    if (!SH.d)
        return usage(o, "gui pick <n>   (no sheet is open: gui key <1-6> first)");
    if (argc < 2 || !parse_long(argv[1], &i) || i < 1 || i > SH.n)
        return usage(o, "gui pick <n>   an item of the open sheet, from 1");
    gk_sheet_pick((int)i - 1);
    out_gui(o);
    return 0;
}

static int c_close(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    gk_sheet_close();
    out_gui(o);
    return 0;
}

static int c_shot(out_t *o, int argc, char **argv) {
    bool stream = arg_flag(argc, argv, "stream");
    lv_refr_now(NULL);   // the screen as it is now
    const char *why = gui_plat_shot(o, arg_kv(argc, argv, "file"), stream);
    if (why) {
        out_errorf(o, "no screenshot: %s", why);
        return -1;
    }
    return 0;
}

// ---------------------------------------------------------------- screenshots over the console
void gui_shot_begin(out_t *o) {
    out_int(o, "w", W);
    out_int(o, "h", H);
    out_str(o, "format", "rgb565le");
    out_arr(o, "bands");
}

void gui_shot_band(out_t *o, int x, int y, int w, int h, const uint16_t *px) {
    out_obj(o, NULL);
    out_int(o, "x", x);
    out_int(o, "y", y);
    out_int(o, "w", w);
    out_int(o, "h", h);
    out_str_open(o, "px");
    size_t n = (size_t)w * (size_t)h;
    uint8_t b[96];   // 48 pixels: a multiple of 3 bytes, so the parts join into one base64 text
    char t[128];
    for (size_t i = 0; i < n; i += 48) {
        size_t m = n - i < 48 ? n - i : 48;
        for (size_t j = 0; j < m; j++) {
            b[2 * j] = (uint8_t)(px[i + j] & 0xff);
            b[2 * j + 1] = (uint8_t)(px[i + j] >> 8);
        }
        out_str_part(o, t, osw_b64(b, 2 * m, t));
    }
    out_str_close(o);
    out_close(o);
}

void gui_shot_end(out_t *o) {
    out_close(o);
}

static const cons_cmd k_gui[] = {
    {"status", "", "screen, open sheet, frames", c_status},
    {"screen", "[receive|transmit|ft8|ft4|cw|selftest|touchcal|settings|analyser|sstv]", "show a screen", c_screen},
    {"tap", "x=<x> y=<y>", "touch and let go, as a finger would", c_tap},
    {"touch", "x=<x> y=<y> | up", "hold a touch there, or let go", c_touch},
    {"key", "<1-6>", "a soft key of the screen, from the left", c_key},
    {"pick", "<n>", "an item of the open sheet", c_pick},
    {"close", "", "close the sheet", c_close},
    {"shot", "[file=<name>] [stream]", "screenshot: the board sends it (tools/osw.py shot), the simulator writes a PNG",
     c_shot},
};
static const cons_group g_gui = {"gui", "the display: screens, touch, keys, screenshots", k_gui,
                                 (int)(sizeof k_gui / sizeof k_gui[0])};

// ---------------------------------------------------------------- setup and loop
void gui_init(void) {
    memset(&G, 0, sizeof G);
    memset(&SH, 0, sizeof SH);
    G.want = -1;
    G.scr = lv_screen_active();
    lv_obj_clean(G.scr);   // when the screens are built again
    lv_obj_clean(lv_layer_top());
    lv_obj_remove_style_all(G.scr);
    lv_obj_set_style_bg_color(G.scr, COL(K_BG), 0);
    lv_obj_set_style_bg_opa(G.scr, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(G.scr, COL(K_TEXT), 0);
    lv_obj_set_style_text_font(G.scr, &osw_font_sans_11, 0);
    lv_obj_set_scrollable(G.scr, false);
    cons_add(&g_app.con, &g_gui);
    g_app.ui_action = ui_action;
    g_app.ui_sstv_send = sstv_ui_send;
    build_screen(SCR_RX);
    G.ready = true;
}

void gui_poll(void) {
    if (!G.ready)
        return;
    uint32_t now = hal_ms();
    if (SH.dead) {   // a sheet closed in its own event
        lv_obj_delete(SH.dead);
        SH.dead = NULL;
    }
    if (G.want >= 0 && (!k_scr[G.cur]->ready || k_scr[G.cur]->ready())) {
        gk_scr s = (gk_scr)G.want;
        G.want = -1;
        build_screen(s);
    }
    if (G.release_at && (int32_t)(now - G.release_at) >= 0) {
        gui_plat_touch(0, 0, false);
        G.release_at = 0;
    }
    if (G.toast_until && (int32_t)(now - G.toast_until) >= 0) {
        show(G.toast, false);
        G.toast_until = 0;
    }
    lv_indev_t *touch = lv_indev_get_next(NULL);
    app_touch(touch && lv_indev_get_state(touch) == LV_INDEV_STATE_PRESSED);   // the knob rests meanwhile
    if (now - G.t_upd >= 20u) {
        G.t_upd = now;
        k_scr[G.cur]->update();
        if (SH.d)
            sheet_refresh();
    }
    lv_timer_handler();
}
