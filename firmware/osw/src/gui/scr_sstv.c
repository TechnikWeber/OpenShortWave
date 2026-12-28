// The SSTV screen: the picture at its full size on the left, 253 of its 256 lines between the status line and the keys,
// drawn line by line as it is received (sstvrx.h); on the right its mode, the line, the time that is left, how far the
// signal is off tune, the sender's clock, the signal over the noise, a spectrum of the tones around the sync pulse
// (1200 Hz), black (1500 Hz) and white (2300 Hz), the band's SSTV frequency, the start by hand and the S-meter. The
// picture and the decoder take gk_pool, so the decoder runs only while the screen is shown. In CW, AM or FM the screen
// changes to the band's sideband; the dial stays where it is.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bands.h"
#include "fft.h"
#include "gui_kit.h"
#include "hal.h"
#include "rx.h"
#include "sstvrx.h"
#include "tx.h"

#define PIC_Y 21
#define PIC_H (KEYS_Y - PIC_Y)   // the lines that are seen: the keys cover the last three
#define RP_X 326                 // the right side
#define RP_W 150
#define SP_Y 126                 // the spectrum
#define SP_H 30
#define SP_LOG2 8
#define SP_N (1 << SP_LOG2)      // 256 of 5208 samples a second: 20.3 Hz a bin
#define SP_HZ0 1050.0f           // its left edge
#define SP_HZ_PX (1400.0f / (float)RP_W)
#define SP_DB 36.0f              // from the bottom to a steady tone at the AGC's level

typedef struct {
    gk_status st;
    lv_obj_t *rx_p, *rx_l, *band, *dial, *side;
    lv_obj_t *cv, *cur, *hint;   // the picture, the line being drawn
    alabel mode, text, left, off, ppm, snr;
    lv_obj_t *bar;
    lv_obj_t *sp;
    alabel tune, hand;           // the texts of the two buttons
    gk_keys k;
    const char *why;             // the decoder did not start
    uint32_t pictures;           // what the picture's part of the screen shows
    uint16_t line;
    uint8_t state;
    int tx_shown;
    uint32_t t_sp, sp_m;         // the spectrum's last turn: when, and up to which sample
    float pw[SP_N / 2];          // its power per bin, averaged; the bins from SP_HZ0 on
    uint8_t px[RP_W * SP_H];     // opacity
} sstv_screen;
GK_STATE(sstv_screen, S);
#define S (*S_)

// gk_pool: the picture, then the decoder, then the spectrum's FFT
#define PIC_PX (SSTV_W * SSTV_H)
static sstv_rx *const g_dec = (sstv_rx *)(void *)(gk_pool + PIC_PX);
#define FFT_AT ((PIC_PX * 2 + sizeof(sstv_rx) + 7u) & ~7u)
_Static_assert(PIC_PX * 2 % 8 == 0 && FFT_AT + SP_N * sizeof(cpx) <= sizeof gk_pool,
               "the picture, the SSTV decoder and the FFT fit into gk_pool");

static cpx *fft_mem(void) {
    return (cpx *)(void *)((uint8_t *)gk_pool + FFT_AT);
}

static void lines_changed(int from, int to) {
    lv_area_t a;
    lv_obj_get_coords(S.cv, &a);
    a.y2 = a.y1 + to - 1;
    a.y1 += from;
    lv_obj_invalidate_area(S.cv, &a);
}

// ---------------------------------------------------------------- the start by hand
static int hand_count(void) {
    return SSTV_MODES;
}
static void hand_item(int i, char *buf, size_t n, bool *on) {
    snprintf(buf, n, "%s", sstv_get(i)->name);
    *on = false;
}
static void hand_pick(int i) {
    const char *why = sstvrx_hand(i);
    if (why) {
        char t[64];
        snprintf(t, sizeof t, "Not started: %s.", why);
        gk_toast(t);
    }
}
static const gk_sheet k_hand = {"BY HAND: THE MODE BEING SENT", hand_count, hand_item, hand_pick, false,
                                "For a picture whose start was missed. A wrong mode shows only noise: a line takes 0.45 s "
                                "in Martin 1, 0.43 s in Scottie 1, 0.15 s in Robot 36.", NULL, NULL};

static void on_hand(lv_event_t *e) {
    (void)e;
    if (S.state == SSTV_PICTURE || S.state == SSTV_FIND)
        sstvrx_end();
    else
        gk_sheet_open(&k_hand);
}

static void on_tune(lv_event_t *e) {
    (void)e;
    char t[80];
    const char *why = sstvrx_tune();
    if (why) {
        snprintf(t, sizeof t, "Not tuned: %s.", why);
        gk_toast(t);
    }
}

static void key(int i) {
    static const char *const later[NKEYS] = {"The receiver takes pictures by itself while this screen is shown.",
                                             "Not written yet: painting (NEXT.md, step 7).",
                                             "Not written yet: keeping pictures (NEXT.md, step 7).",
                                             "Not written yet: sending (NEXT.md, step 7).",
                                             "Not written yet: the mode of a picture that is sent (NEXT.md, step 7).",
                                             NULL};
    if (i == NKEYS - 1)
        gk_sheet_toggle(&gk_menu_sheet);
    else if (i >= 0 && i < NKEYS)
        gk_toast(later[i]);
}

// ---------------------------------------------------------------- the spectrum
static void spectrum(void) {   // ten times a second, from the decoder's samples: 1900 Hz + off_hz lies at 0 Hz
    const sstv_rx *d = sstvrx_dsp();
    uint32_t now = hal_ms();
    if (!d || now - S.t_sp < 100u || d->m - S.sp_m < SP_N / 2)
        return;
    S.t_sp = now;
    S.sp_m = d->m;
    cpx *z = fft_mem();
    for (uint32_t i = 0; i < SP_N; i++) {
        const int16_t *p = d->iq[(d->m - SP_N + i) & (SSTV_RING - 1)];
        float w = 0.5f - 0.5f * cosf(6.2831853f * ((float)i + 0.5f) / (float)SP_N);
        z[i] = (cpx){w * (float)p[0], w * (float)p[1]};
    }
    fft(z, SP_LOG2);
    const float bin = SSTV_FS / 3.0f / (float)SP_N;
    const float full = 0.25f * 16384.0f * 0.5f * (float)SP_N;   // a tone at the AGC's target (RXD_TARGET)
    int k0 = (int)floorf((SP_HZ0 - SSTV_LEAD - d->off_hz) / bin);
    for (int i = 0; i < SP_N / 2; i++) {
        cpx c = z[(k0 + i) & (SP_N - 1)];
        S.pw[i] += 0.35f * ((c.re * c.re + c.im * c.im) / (full * full) - S.pw[i]);
    }
    memset(S.px, 0, sizeof S.px);
    for (int x = 0; x < RP_W; x++) {
        float f = (SP_HZ0 + ((float)x + 0.5f) * SP_HZ_PX - SSTV_LEAD - d->off_hz) / bin - (float)k0;
        int i = (int)f;
        float p = S.pw[i] + (f - (float)i) * (S.pw[i + 1] - S.pw[i]);
        float h = (10.0f * log10f(p + 1e-9f) + SP_DB) / SP_DB * (float)SP_H;
        h = h < 1.0f ? 1.0f : h > (float)SP_H ? (float)SP_H : h;
        int n = (int)h;
        for (int y = SP_H - n; y < SP_H; y++)
            S.px[y * RP_W + x] = 170;
        if (n < SP_H)
            S.px[(SP_H - n - 1) * RP_W + x] = (uint8_t)(255.0f * (h - (float)n));   // its edge
    }
    lv_obj_invalidate(S.sp);
}

static void mark(lv_obj_t *scr, int hz, const char *t, lv_color_t c) {
    int x = RP_X + (int)lroundf(((float)hz - SP_HZ0) / SP_HZ_PX);
    box(scr, x, SP_Y, 1, SP_H + 2, c, 0);
    al_fixed(scr, &osw_font_sans_8, c, x, SP_Y + SP_H + 7, 'm', 'm', t);
}

// ---------------------------------------------------------------- the screen
static void row(lv_obj_t *scr, int y, const char *name, alabel *v) {
    al_fixed(scr, &osw_font_sans_10, COL(K_DIM), RP_X, y, 'l', 'm', name);
    al_init(v, scr, &osw_font_sans_bold_10, COL(K_TEXT), RP_X + RP_W, y, 'r', 'm', "");
}

static void small_button(lv_obj_t *scr, int x, int w, lv_event_cb_t cb, alabel *l) {
    lv_obj_t *b = button(scr, x, 171, w, 30, cb, 0);
    al_init(l, b, &osw_font_sans_bold_11, COL(K_TEXT), w / 2 - 1, 14, 'm', 'm', "");
}

static void build(lv_obj_t *scr) {
    memset(&S, 0, sizeof S);
    S.tx_shown = -1;
    osw_radio *r = gk_radio();
    if (r->mode != MODE_USB && r->mode != MODE_LSB && r->mode != MODE_DIGU && r->mode != MODE_DIGL) {
        const osw_band *b = bands_get(gk_band_now());
        radio_set_mode(r, (b ? b->usb : r->vfo[r->cur] >= 10000000u) ? MODE_USB : MODE_LSB);
    }

    gk_status_build(scr, &S.st, false);
    S.rx_p = pill(S.st.left, COL(K_GREEN), &S.rx_l);
    lv_label_set_text(S.rx_l, "RX");
    S.band = bar_text(S.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    lv_obj_t *m;
    pill(S.st.left, COL(K_PURPLE), &m);
    lv_label_set_text(m, "SSTV");
    S.dial = bar_text(S.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    S.side = bar_text(S.st.left, &osw_font_sans_11, COL(K_DIM), 9);

    memset(gk_pool, 0, (size_t)PIC_PX * 2u);
    lv_obj_t *area = box(scr, 0, PIC_Y, SSTV_W, PIC_H, lv_color_black(), 0);   // clips the last lines
    S.cv = lv_canvas_create(area);
    lv_canvas_set_buffer(S.cv, gk_pool, SSTV_W, SSTV_H, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(S.cv, 0, 0);
    S.cur = box(area, 0, 0, SSTV_W, 1, COL(K_CYAN), 0);
    show(S.cur, false);
    S.hint = label(area, &osw_font_sans_11, COL(K_DIM));
    lv_obj_set_width(S.hint, SSTV_W - 40);
    lv_label_set_long_mode(S.hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(S.hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(S.hint);

    box(scr, SSTV_W, PIC_Y, 1, PIC_H, COL(K_BORDER), 0);
    al_init(&S.mode, scr, &osw_font_sans_bold_15, COL(K_TEXT), RP_X, 34, 'l', 'm', "");
    al_init(&S.left, scr, &osw_font_sans_bold_11, COL(K_CYAN), RP_X + RP_W, 35, 'r', 'm', "");
    al_init(&S.text, scr, &osw_font_sans_10, COL(K_DIM), RP_X, 50, 'l', 'm', "");
    box(scr, RP_X, 60, RP_W, 5, COL(K_PANEL2), 2);
    S.bar = box(scr, RP_X, 60, 0, 5, COL(K_CYAN), 2);
    row(scr, 78, "off tune", &S.off);
    row(scr, 93, "their clock", &S.ppm);
    row(scr, 108, "signal", &S.snr);
    box(scr, RP_X, SP_Y, RP_W, SP_H, COL(K_PANEL), 0);
    mark(scr, 1200, "1200", COL(K_AMBER));
    mark(scr, 1500, "1500", COL(K_FAINT));
    mark(scr, 2300, "2300", COL(K_FAINT));
    S.sp = lv_canvas_create(scr);
    lv_canvas_set_buffer(S.sp, S.px, RP_W, SP_H, LV_COLOR_FORMAT_A8);
    lv_obj_set_style_image_recolor(S.sp, COL(K_CYAN), 0);
    lv_obj_set_style_image_recolor_opa(S.sp, LV_OPA_COVER, 0);
    lv_obj_set_pos(S.sp, RP_X, SP_Y);
    small_button(scr, RP_X, 72, on_tune, &S.tune);
    small_button(scr, RP_X + 78, 72, on_hand, &S.hand);
    gk_smeter_build(scr, RP_X, RP_X + RP_W - 1, 212);

    static const char *const names[NKEYS] = {"RECEIVE", "PAINT", "PICTURES", "SEND", "MODE", "MENU"};
    gk_keys_build(scr, &S.k, NKEYS, KEYS_Y, names);
    gk_keys_value(&S.k, 5, "\xe2\x89\xa1");
    S.why = sstvrx_start(gk_pool, g_dec, sizeof *g_dec);
}

static void leave(void) {
    sstvrx_stop();
}

static void picture(const sstvrx_status *s) {   // what changed of it
    if (s->pictures != S.pictures || s->state != S.state) {   // it begins black; what came from noise at its end goes
        S.pictures = s->pictures;
        S.state = s->state;
        S.line = s->line;
        lines_changed(0, SSTV_H);
    } else if (s->line != S.line) {
        lines_changed(S.line < s->line ? S.line : 0, s->line);
        S.line = s->line;
    }
    bool now = s->state == SSTV_PICTURE && s->line < PIC_H;
    if (now && lv_obj_get_y(S.cur) != s->line)
        lv_obj_set_y(S.cur, s->line);
    show(S.cur, now);
}

static void hint(const sstvrx_status *s) {
    char t[256], f[80] = "";
    const osw_band *b = bands_get(gk_band_now());
    if (b && b->sstv_hz)
        snprintf(f, sizeof f, "\n\nOn this band SSTV stations meet on %lu.%03lu MHz.", (unsigned long)(b->sstv_hz / 1000000u),
                 (unsigned long)(b->sstv_hz / 1000u % 1000u));
    if (S.why)
        snprintf(t, sizeof t, "%s", S.why);
    else if (s->state == SSTV_FIND)
        snprintf(t, sizeof t, "Looking for the lines: they are found after a few sync pulses.");
    else
        snprintf(t, sizeof t, "Waiting for a picture: it begins by itself with its header.\n\nIs one being sent already? "
                 "BY HAND draws it from the middle.%s", f);
    set_text(S.hint, t);
    show(S.hint, !s->pictures);
}

static void update(void) {
    char t[72];
    osw_radio *r = gk_radio();
    int b = gk_band_now();
    gk_band_label(b, t, sizeof t);
    set_text(S.band, b >= 0 ? t : "");
    uint32_t f = r->vfo[r->cur];
    snprintf(t, sizeof t, "%lu.%03lu.%lu", (unsigned long)(f / 1000000u), (unsigned long)(f / 1000u % 1000u),
             (unsigned long)(f / 100u % 10u));
    set_text(S.dial, t);
    gk_mode_text(r->mode, t, sizeof t);
    set_text(S.side, t);
    gk_status_update(&S.st);
    bool tx = tx_active();
    if ((int)tx != S.tx_shown) {
        S.tx_shown = tx;
        lv_obj_set_style_bg_color(S.rx_p, tx ? COL(K_RED) : COL(K_GREEN), 0);
        set_color(S.rx_l, tx ? lv_color_white() : COL(K_DARK));
        set_text(S.rx_l, tx ? "TX" : "RX");
    }

    sstvrx_status s;
    sstvrx_get(&s);
    picture(&s);
    hint(&s);
    bool now = s.state == SSTV_PICTURE, any = s.pictures > 0;
    al_set(&S.mode, s.id >= 0 ? sstv_get(s.id)->name : "SSTV");
    set_color(S.mode.o, now ? COL(K_CYAN) : any ? COL(K_TEXT) : COL(K_FAINT));
    if (now)
        snprintf(t, sizeof t, "line %d of %d%s", s.line, s.lines, s.by_hand ? ", by hand" : "");
    else if (s.other)
        snprintf(t, sizeof t, "%s came: not in this radio", s.other);
    else if (any && s.state != SSTV_FIND && s.line < s.lines)
        snprintf(t, sizeof t, "%s in line %d", sstvrx_state_name(&s), s.line);
    else
        snprintf(t, sizeof t, "%s", sstvrx_state_name(&s));
    al_set(&S.text, t);
    if (now)
        snprintf(t, sizeof t, "%d:%02d", s.left_s / 60, s.left_s % 60);
    al_set(&S.left, now ? t : "");
    int w = any && s.lines ? RP_W * s.line / s.lines : 0;
    if (lv_obj_get_width(S.bar) != w)
        lv_obj_set_width(S.bar, w);
    int off = (int)lroundf(s.off_hz), ppm = (int)lroundf(s.ppm);
    snprintf(t, sizeof t, "%s%d Hz", off < 0 ? "\xe2\x88\x92" : off ? "+" : "", abs(off));
    al_set(&S.off, now ? t : "\xe2\x80\x93");
    snprintf(t, sizeof t, "%s%d ppm", ppm < 0 ? "\xe2\x88\x92" : ppm ? "+" : "", abs(ppm));
    al_set(&S.ppm, any && s.line > 8 ? t : "\xe2\x80\x93");
    snprintf(t, sizeof t, "%d dB", (int)lroundf(s.snr_db));
    al_set(&S.snr, now || s.state == SSTV_DONE ? t : "\xe2\x80\x93");   // a broken-off one ended in noise
    spectrum();
    gk_smeter_update();

    const osw_band *bd = bands_get(b);
    if (bd && bd->sstv_hz)
        snprintf(t, sizeof t, "%lu.%03lu", (unsigned long)(bd->sstv_hz / 1000000u),
                 (unsigned long)(bd->sstv_hz / 1000u % 1000u));
    else
        snprintf(t, sizeof t, "\xe2\x80\x93");
    al_set(&S.tune, t);
    bool there = bd && bd->sstv_hz == f && (r->mode == (bd->usb ? MODE_USB : MODE_LSB));
    set_color(S.tune.o, there ? COL(K_CYAN) : COL(K_TEXT));
    al_set(&S.hand, now || s.state == SSTV_FIND ? "STOP" : "BY HAND");
    gk_keys_style(&S.k, 0, KEY_ON);
    if (now)
        snprintf(t, sizeof t, "%d / %d", s.line, s.lines);
    else
        snprintf(t, sizeof t, "%s", s.state == SSTV_FIND ? "by hand" : "waiting");
    gk_keys_value(&S.k, 0, t);
}

static void status(out_t *o) {
    sstvrx_status s;
    sstvrx_get(&s);
    out_str(o, "state", sstvrx_state_name(&s));
    out_str(o, "mode", S.mode.text);
    out_str(o, "text", S.text.text);
    out_int(o, "line", s.line);
    out_str(o, "left", S.left.text);
    out_str(o, "off", S.off.text);
    out_str(o, "signal", S.snr.text);
    out_str(o, "tune", S.tune.text);
    out_str(o, "hand", S.hand.text);
    if (!lv_obj_is_hidden(S.hint))
        out_str(o, "hint", lv_label_get_text(S.hint));
}

const gk_screen scr_sstv = {"sstv", build, update, key, status, leave};
