// SPDX-License-Identifier: MIT
#include "gui.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "bands.h"
#include "fonts.h"
#include "hal.h"
#include "rx.h"
#include "theme.h"
#include "wfall.h"

#define W 480
#define H 320
#define SPEC_Y 84
#define KEYS_Y 274
#define NKEYS 6
#define SM_X0 296   // the S-meter
#define SM_X1 474
#define SM_W (SM_X1 - SM_X0 + 1)
#define SM_H 10

// ---------------------------------------------------------------- labels placed as the mockup places text
typedef struct {
    lv_obj_t *o;
    const lv_font_t *f;
    int16_t x, y;   // the anchor
    char ha, va;    // l m r; t m s (top, middle, baseline)
    char text[64];
} alabel;

static int text_w(const lv_font_t *f, const char *s) {
    lv_point_t p;
    lv_text_get_size(&p, s, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return p.x;
}

static void al_place(alabel *a) {
    int w = text_w(a->f, a->text), lh = lv_font_get_line_height(a->f), asc = lh - a->f->base_line;
    int x = a->ha == 'm' ? a->x - w / 2 : a->ha == 'r' ? a->x - w : a->x;
    int y = a->va == 'm' ? a->y - lh / 2 : a->va == 's' ? a->y - asc : a->y;
    lv_obj_set_pos(a->o, x, y);
}

static void al_set(alabel *a, const char *s) {
    if (!strcmp(a->text, s))
        return;
    size_t n = strlen(s);
    n = n < sizeof a->text ? n : sizeof a->text - 1;
    memcpy(a->text, s, n);
    a->text[n] = '\0';
    lv_label_set_text(a->o, a->text);
    al_place(a);
}

static void al_move(alabel *a, int x) {
    if (a->x != x) {
        a->x = (int16_t)x;
        al_place(a);
    }
}

static lv_obj_t *label(lv_obj_t *parent, const lv_font_t *f, lv_color_t c) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_label_set_text(l, "");
    return l;
}

static void al_init(alabel *a, lv_obj_t *parent, const lv_font_t *f, lv_color_t c, int x, int y, char ha, char va,
                    const char *s) {
    memset(a, 0, sizeof *a);
    a->o = label(parent, f, c);
    a->f = f;
    a->x = (int16_t)x;
    a->y = (int16_t)y;
    a->ha = ha;
    a->va = va;
    a->text[0] = '\x01';   // differs from any text: the first al_set places the label
    al_set(a, s);
}

static void set_text(lv_obj_t *l, const char *s) {
    if (strcmp(lv_label_get_text(l), s))
        lv_label_set_text(l, s);
}

static void set_color(lv_obj_t *l, lv_color_t c) {
    if (!lv_color_eq(lv_obj_get_style_text_color(l, 0), c))
        lv_obj_set_style_text_color(l, c, 0);
}

static void show(lv_obj_t *o, bool on) {
    if (lv_obj_is_hidden(o) == on)
        lv_obj_set_hidden(o, !on);
}

static lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t bg, int radius) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_pos(o, x, y);
    lv_obj_set_size(o, w, h);
    lv_obj_set_style_bg_color(o, bg, 0);
    lv_obj_set_style_bg_opa(o, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(o, radius, 0);
    lv_obj_set_clickable(o, false);
    lv_obj_set_scrollable(o, false);
    return o;
}

static void outline(lv_obj_t *o, lv_color_t c, int w) {
    lv_obj_set_style_border_color(o, c, 0);
    lv_obj_set_style_border_width(o, w, 0);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
}

static lv_obj_t *flex_row(lv_obj_t *parent) {
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, LV_SIZE_CONTENT, 21);
    lv_obj_set_layout(o, LV_LAYOUT_FLEX);
    lv_obj_set_flex_flow(o, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(o, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_clickable(o, false);
    lv_obj_set_scrollable(o, false);
    return o;
}

// ---------------------------------------------------------------- the screen
static struct {
    bool ready;
    lv_obj_t *scr;
    lv_obj_t *bar, *left, *right;
    lv_obj_t *rx_pill, *rx_l, *band, *mode_pill, *mode_l, *filt, *agc, *nr, *nb;
    lv_obj_t *volt, *temp, *pc, *clock;
    lv_obj_t *f_hit, *step_ul;
    alabel vfo, f_big, f_small, info;
    lv_obj_t *s_cv;
    alabel s_text, s_dbm;
    int s_shown, s_peak_shown;   // what the bar shows, in half dB
    lv_obj_t *key[NKEYS];
    alabel key_l[NKEYS], key_v[NKEYS];
    int key_on[NKEYS];
    int drag_x0;
    uint32_t drag_f0;
    bool dragging;
    uint32_t t_upd, release_at;
} G;

static uint16_t g_sbuf[SM_W * SM_H];

static lv_obj_t *pill(lv_obj_t *parent, lv_color_t bg, lv_obj_t **text) {
    lv_obj_t *p = lv_obj_create(parent);
    lv_obj_remove_style_all(p);
    lv_obj_set_size(p, LV_SIZE_CONTENT, 16);
    lv_obj_set_style_bg_color(p, bg, 0);
    lv_obj_set_style_bg_opa(p, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(p, 8, 0);
    lv_obj_set_style_pad_left(p, 6, 0);
    lv_obj_set_style_pad_right(p, 6, 0);
    lv_obj_set_style_margin_right(p, 7, 0);
    lv_obj_set_clickable(p, false);
    lv_obj_set_scrollable(p, false);
    *text = label(p, &osw_font_sans_bold_10, COL(K_DARK));
    lv_obj_align(*text, LV_ALIGN_LEFT_MID, 0, 0);
    return p;
}

static lv_obj_t *bar_text(lv_obj_t *parent, const lv_font_t *f, lv_color_t c, int margin) {
    lv_obj_t *l = label(parent, f, c);
    lv_obj_set_style_margin_right(l, margin, 0);
    return l;
}

static void build_status(void) {
    G.bar = box(G.scr, 0, 0, W, 21, COL(K_PANEL), 0);
    lv_obj_set_style_border_side(G.bar, LV_BORDER_SIDE_BOTTOM, 0);
    outline(G.bar, COL(K_BORDER), 1);
    G.left = flex_row(G.bar);
    lv_obj_set_pos(G.left, 5, 0);
    G.rx_pill = pill(G.left, COL(K_GREEN), &G.rx_l);
    G.band = bar_text(G.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    G.mode_pill = pill(G.left, COL(K_CYAN), &G.mode_l);
    G.filt = bar_text(G.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    G.agc = bar_text(G.left, &osw_font_sans_11, COL(K_DIM), 9);
    G.nr = bar_text(G.left, &osw_font_sans_11, COL(K_DIM), 9);
    G.nb = bar_text(G.left, &osw_font_sans_11, COL(K_FAINT), 9);
    G.right = flex_row(G.bar);
    lv_obj_align(G.right, LV_ALIGN_TOP_RIGHT, -6, 0);
    G.volt = bar_text(G.right, &osw_font_sans_11, COL(K_DIM), 9);
    G.temp = bar_text(G.right, &osw_font_sans_11, COL(K_DIM), 9);
    G.pc = lv_obj_create(G.right);
    lv_obj_remove_style_all(G.pc);
    lv_obj_set_size(G.pc, LV_SIZE_CONTENT, 12);
    lv_obj_set_style_pad_left(G.pc, 3, 0);
    lv_obj_set_style_pad_right(G.pc, 3, 0);
    lv_obj_set_style_radius(G.pc, 3, 0);
    outline(G.pc, COL(K_CYAN), 1);
    lv_obj_set_style_margin_right(G.pc, 10, 0);
    lv_obj_set_clickable(G.pc, false);
    lv_obj_t *pc = label(G.pc, &osw_font_sans_bold_8, COL(K_CYAN));
    lv_label_set_text(pc, "PC");
    lv_obj_align(pc, LV_ALIGN_LEFT_MID, 0, 0);
    G.clock = bar_text(G.right, &osw_font_sans_bold_11, COL(K_TEXT), 3);
    lv_obj_t *utc = label(G.right, &osw_font_sans_8, COL(K_DIM));
    lv_label_set_text(utc, "UTC");
}

static void on_freq_tap(lv_event_t *e);
static void on_spectrum(lv_event_t *e);
static void on_key(lv_event_t *e);

static void build_freq(void) {
    lv_obj_t *vb = box(G.scr, 6, 34, 21, 18, COL(K_PANEL2), 4);
    outline(vb, COL(K_BORDER), 1);
    al_init(&G.vfo, G.scr, &osw_font_sans_bold_11, COL(K_CYAN), 16, 43, 'm', 'm', "A");
    alabel t;
    al_init(&t, G.scr, &osw_font_sans_7, COL(K_DIM), 16, 60, 'm', 'm', "VFO");
    al_init(&G.f_big, G.scr, &osw_font_freq_44, COL(K_TEXT), 34, 64, 'l', 's', "");
    al_init(&G.f_small, G.scr, &osw_font_freq_26, COL(K_TEXT), 34, 64, 'l', 's', "");
    G.step_ul = box(G.scr, 0, 67, 10, 2, COL(K_CYAN), 0);
    al_init(&G.info, G.scr, &osw_font_sans_10, COL(K_DIM), 34, 79, 'l', 's', "");
    G.f_hit = lv_obj_create(G.scr);   // over the digits: a tap makes the digit the tuning step
    lv_obj_remove_style_all(G.f_hit);
    lv_obj_set_pos(G.f_hit, 30, 22);
    lv_obj_set_size(G.f_hit, 260, 48);
    lv_obj_set_clickable(G.f_hit, true);
    lv_obj_add_event_cb(G.f_hit, on_freq_tap, LV_EVENT_CLICKED, NULL);
}

static int sm_x(float v) {   // v: dB above S0 (S9 = 54 dB)
    const float s9x = SM_X0 + (SM_X1 - SM_X0) * 0.6f;
    float x = v <= 54.0f ? SM_X0 + v / 54.0f * (s9x - SM_X0) : s9x + (v - 54.0f) / 40.0f * (SM_X1 - s9x);
    return (int)lroundf(x);
}

static void build_smeter(void) {
    static const struct {
        int v;
        const char *t;
    } sc[] = {{6, "1"}, {18, "3"}, {30, "5"}, {42, "7"}, {54, "9"}, {74, "+20"}, {94, "+40"}};
    for (unsigned i = 0; i < sizeof sc / sizeof sc[0]; i++) {
        alabel t;
        al_init(&t, G.scr, &osw_font_sans_bold_9, sc[i].v > 54 ? COL(K_AMBER) : COL(K_DIM),
                sc[i].v < 94 ? sm_x((float)sc[i].v) : SM_X1, 30, sc[i].v < 94 ? 'm' : 'r', 'm', sc[i].t);
    }
    G.s_cv = lv_canvas_create(G.scr);
    lv_canvas_set_buffer(G.s_cv, g_sbuf, SM_W, SM_H, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(G.s_cv, SM_X0, 38);
    al_init(&G.s_text, G.scr, &osw_font_sans_bold_15, COL(K_TEXT), SM_X0, 62, 'l', 's', "S0");
    al_init(&G.s_dbm, G.scr, &osw_font_sans_11, COL(K_DIM), SM_X1, 62, 'r', 's', "");
    G.s_shown = G.s_peak_shown = -100000;
}

static void build_keys(void) {
    static const char *const names[NKEYS] = {"BAND", "MODE", "FILTER", "DSP", "TX", "MENU"};
    for (int i = 0; i < NKEYS; i++) {
        lv_obj_t *k = box(G.scr, 2 + i * 80, KEYS_Y, 77, 45, COL(K_PANEL2), 7);
        outline(k, COL(K_BORDER), 1);
        lv_obj_set_style_bg_color(k, COL(K_PRESSED), LV_STATE_PRESSED);
        lv_obj_set_clickable(k, true);
        lv_obj_add_event_cb(k, on_key, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        // the children sit inside the border: one pixel less than in the mockup
        al_init(&G.key_l[i], k, &osw_font_sans_bold_12, COL(K_TEXT), 37, 14, 'm', 'm', names[i]);
        al_init(&G.key_v[i], k, &osw_font_sans_10, COL(K_DIM), 37, 31, 'm', 'm', "");
        G.key[i] = k;
        G.key_on[i] = -1;
    }
}

// ---------------------------------------------------------------- sheets that slide in from below
typedef struct {
    const char *title;
    int (*count)(void);
    void (*item)(int i, char *buf, size_t n, bool *on);   // the label of item i, and whether it is selected
    void (*pick)(int i);
    bool stay;              // stays open after a pick (toggles)
    const char *note;
} sheet_def;

#define SHEET_MAX 12

static struct {
    const sheet_def *d;
    lv_obj_t *back, *panel;
    lv_obj_t *btn[SHEET_MAX], *lab[SHEET_MAX];
    int8_t on[SHEET_MAX];   // what each button shows: -1 not yet
    int n;
} SH;

static void sheet_close(void) {
    if (SH.back) {
        lv_obj_delete_async(SH.back);
        SH.back = SH.panel = NULL;
    }
    SH.d = NULL;
    SH.n = 0;
}

static void sheet_refresh(void) {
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

static void sheet_pick(int i) {
    const sheet_def *d = SH.d;
    if (!d || i < 0 || i >= SH.n)
        return;
    if (d->pick)
        d->pick(i);
    if (d->stay)
        sheet_refresh();
    else
        sheet_close();
}

static void on_sheet_btn(lv_event_t *e) {
    sheet_pick((int)(intptr_t)lv_event_get_user_data(e));
}

static void on_backdrop(lv_event_t *e) {
    (void)e;
    sheet_close();
}

static void anim_y(void *o, int32_t v) {
    lv_obj_set_y((lv_obj_t *)o, v);
}

static void sheet_open(const sheet_def *d) {
    sheet_close();
    SH.d = d;
    SH.n = d->count ? d->count() : 0;
    if (SH.n > SHEET_MAX)
        SH.n = SHEET_MAX;
    int rows = (SH.n + 5) / 6, h = 34 + rows * 44 + (d->note ? 36 : 0) + 4;
    SH.back = box(G.scr, 0, 0, W, H, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(SH.back, LV_OPA_50, 0);
    lv_obj_set_clickable(SH.back, true);
    lv_obj_add_event_cb(SH.back, on_backdrop, LV_EVENT_CLICKED, NULL);
    SH.panel = box(SH.back, 0, H, W, h + 12, COL(K_PANEL), 12);   // the rounded bottom stays below the screen
    outline(SH.panel, COL(K_BORDER), 1);
    lv_obj_set_clickable(SH.panel, true);              // taps on the sheet stay on it
    lv_obj_t *t = label(SH.panel, &osw_font_sans_bold_12, COL(K_DIM));
    lv_label_set_text(t, d->title);
    lv_obj_set_pos(t, 11, 8);
    for (int i = 0; i < SH.n; i++) {
        lv_obj_t *b = box(SH.panel, 5 + (i % 6) * 78, 31 + (i / 6) * 44, 74, 38, COL(K_PANEL2), 7);
        outline(b, COL(K_BORDER), 1);
        lv_obj_set_style_bg_color(b, COL(K_PRESSED), LV_STATE_PRESSED);
        lv_obj_set_clickable(b, true);
        lv_obj_add_event_cb(b, on_sheet_btn, LV_EVENT_CLICKED, (void *)(intptr_t)i);
        SH.btn[i] = b;
        SH.on[i] = -1;
        SH.lab[i] = label(b, &osw_font_sans_bold_12, COL(K_TEXT));
        lv_obj_center(SH.lab[i]);
    }
    if (d->note) {
        lv_obj_t *n = label(SH.panel, &osw_font_sans_10, COL(K_DIM));
        lv_obj_set_width(n, W - 24);
        lv_label_set_long_mode(n, LV_LABEL_LONG_MODE_WRAP);
        lv_label_set_text(n, d->note);
        lv_obj_set_pos(n, 11, 31 + rows * 44 + 2);
    }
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

static osw_radio *radio(void) {
    return &g_app.radio;
}

static int band_now(void) {
    return bands_find(radio()->region, radio()->vfo[radio()->cur]);
}

static void band_label(int i, char *buf, size_t n) {
    const osw_band *b = bands_get(i);
    if (!b) {
        snprintf(buf, n, "\xe2\x80\x93");   // en dash: between the bands
        return;
    }
    size_t k = strcspn(b->name, "m");   // "20m" -> "20 m"
    snprintf(buf, n, "%.*s m", (int)k, b->name);
}

static void upper(char *dst, const char *src, size_t n) {
    size_t i = 0;
    for (; src[i] && i + 1 < n; i++)
        dst[i] = (char)(src[i] >= 'a' && src[i] <= 'z' ? src[i] - 32 : src[i]);
    dst[i] = '\0';
}

static void width_text(int hz, char *buf, size_t n, bool unit_k) {
    if (hz >= 1000)
        snprintf(buf, n, unit_k ? "%d.%dk" : "%d.%d kHz", hz / 1000, hz / 100 % 10);
    else
        snprintf(buf, n, unit_k ? "%d" : "%d Hz", hz);
}

// BAND
static int band_count(void) {
    return bands_count();
}
static void band_item(int i, char *buf, size_t n, bool *on) {
    band_label(i, buf, n);
    *on = i == band_now();
}
static void band_pick(int i) {
    if (!g_app.locked)
        app_band_select(i);
}
static const sheet_def k_band = {"BAND", band_count, band_item, band_pick, false, NULL};

// MODE
static int mode_count(void) {
    return MODE_COUNT;
}
static void mode_item(int i, char *buf, size_t n, bool *on) {
    upper(buf, mode_name((osw_mode)i), n);
    *on = radio()->mode == (osw_mode)i;
}
static void mode_pick(int i) {
    radio_set_mode(radio(), (osw_mode)i);
}
static const sheet_def k_mode = {"MODE", mode_count, mode_item, mode_pick, false, NULL};

// FILTER: the widths of the mode in use
static const uint16_t *filter_widths(int *n) {
    return rx_filter_widths(radio()->mode, n);
}
static int filter_count(void) {
    int n;
    filter_widths(&n);
    return n;
}
static void filter_item(int i, char *buf, size_t n, bool *on) {
    int k;
    const uint16_t *w = filter_widths(&k);
    width_text(w[i], buf, n, false);
    *on = g_rx.width_hz[radio()->mode] == w[i];
}
static void filter_pick(int i) {
    int k;
    g_rx.width_hz[radio()->mode] = filter_widths(&k)[i];
}
static const sheet_def k_filter = {"FILTER", filter_count, filter_item, filter_pick, false, NULL};

// DSP: toggles; the processing itself comes with milestone M1
static int dsp_count(void) {
    return 4;
}
static void dsp_item(int i, char *buf, size_t n, bool *on) {
    switch (i) {
    case 0:
        if (g_rx.nr)
            snprintf(buf, n, "NR %d", g_rx.nr);
        else
            snprintf(buf, n, "NR off");
        *on = g_rx.nr > 0;
        break;
    case 1:
        snprintf(buf, n, "NB");
        *on = g_rx.nb;
        break;
    case 2:
        snprintf(buf, n, "Notch");
        *on = g_rx.anf;
        break;
    default:
        snprintf(buf, n, "AGC %s", rx_agc_name(g_rx.agc));
        *on = g_rx.agc != AGC_OFF;
        break;
    }
}
static void dsp_pick(int i) {
    if (i == 0)
        g_rx.nr = (uint8_t)((g_rx.nr + 1) % 4);
    else if (i == 1)
        g_rx.nb = !g_rx.nb;
    else if (i == 2)
        g_rx.anf = !g_rx.anf;
    else
        g_rx.agc = (rx_agc)((g_rx.agc + 1) % AGC_COUNT);
}
static const sheet_def k_dsp = {"DSP", dsp_count, dsp_item, dsp_pick, true,
                                "The AGC works; noise reduction, noise blanker and notch follow. Their settings are "
                                "kept already."};

// TX and MENU: what comes later
static const sheet_def k_tx = {"TX", NULL, NULL, NULL, false,
                               "Transmitting comes with milestone M2. The protection runs already: the console "
                               "command tx check tells why a transmission would be refused."};
static int menu_count(void) {
    return 6;
}
static void menu_item(int i, char *buf, size_t n, bool *on) {
    static const char *const k[6] = {"FT8", "CW", "Bands", "Self-test", "Settings", "Touch"};
    snprintf(buf, n, "%s", k[i]);
    *on = false;
}
static const sheet_def k_menu = {"MENU", menu_count, menu_item, NULL, true,
                                 "The other screens follow: the self-test, settings and touch calibration with "
                                 "milestone M1, FT8 and CW with M4."};

static const sheet_def *const k_sheets[NKEYS] = {&k_band, &k_mode, &k_filter, &k_dsp, &k_tx, &k_menu};

static void on_key(lv_event_t *e) {
    int i = (int)(intptr_t)lv_event_get_user_data(e);
    if (SH.d == k_sheets[i])
        sheet_close();
    else
        sheet_open(k_sheets[i]);
}

// ---------------------------------------------------------------- tuning by touch
static void tune_to(int64_t f, int64_t round_hz) {
    osw_radio *r = radio();
    if (g_app.locked || f <= 0)
        return;
    f = (f + round_hz / 2) / round_hz * round_hz;
    radio_set_vfo(r, r->cur, (uint32_t)f);
}

static void on_spectrum(lv_event_t *e) {
    lv_event_code_t c = lv_event_get_code(e);
    if (c != LV_EVENT_PRESSED && c != LV_EVENT_PRESSING && c != LV_EVENT_CLICKED)
        return;
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    osw_radio *r = radio();
    if (c == LV_EVENT_PRESSED) {
        G.drag_x0 = p.x;
        G.drag_f0 = r->vfo[r->cur];
        G.dragging = false;
    } else if (c == LV_EVENT_PRESSING) {
        int dx = p.x - G.drag_x0;
        if (!G.dragging && (dx > 6 || dx < -6))
            G.dragging = true;
        if (G.dragging)   // the spectrum moves with the finger
            tune_to((int64_t)G.drag_f0 - (int64_t)lroundf((float)dx * wf_view_get()->hz_px), 10);
    } else if (c == LV_EVENT_CLICKED && !G.dragging) {
        tune_to((int64_t)r->vfo[r->cur] + wf_offset_hz(p.x), 100);
    }
}

// The place value of the digit at screen x, 0 if none.
static uint32_t digit_at(int x) {
    const char *b = G.f_big.text, *s = G.f_small.text;
    int nmhz = (int)strcspn(b, ".");
    uint32_t place = 1;
    for (int i = 0; i < nmhz; i++)
        place *= 10;
    int x0 = G.f_big.x;
    for (int i = 0; b[i]; i++) {
        char pre[16];
        snprintf(pre, sizeof pre, "%.*s", i + 1, b);
        int x1 = G.f_big.x + text_w(G.f_big.f, pre);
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
        int x1 = G.f_small.x + text_w(G.f_small.f, pre);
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
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    uint32_t step = digit_at(p.x);
    if (step)
        radio()->step_hz = step > 1000000u ? 1000000u : step;
}

// ---------------------------------------------------------------- following the radio
static void update_status(void) {
    char t[32];
    osw_radio *r = radio();
    set_text(G.rx_l, "RX");
    int b = band_now();
    band_label(b, t, sizeof t);
    set_text(G.band, b >= 0 ? t : "");
    upper(t, mode_name(r->mode), sizeof t);
    set_text(G.mode_l, t);
    width_text(g_rx.width_hz[r->mode], t, sizeof t, true);
    set_text(G.filt, t);
    snprintf(t, sizeof t, "AGC %c", g_rx.agc == AGC_OFF ? '-' : rx_agc_name(g_rx.agc)[0] - 32);
    set_text(G.agc, g_rx.agc == AGC_OFF ? "AGC off" : t);
    set_color(G.agc, g_rx.agc == AGC_OFF ? COL(K_FAINT) : COL(K_DIM));
    snprintf(t, sizeof t, "NR %d", g_rx.nr);
    set_text(G.nr, g_rx.nr ? t : "NR");
    set_color(G.nr, g_rx.nr ? COL(K_DIM) : COL(K_FAINT));
    set_text(G.nb, "NB");
    set_color(G.nb, g_rx.nb ? COL(K_DIM) : COL(K_FAINT));

    const hk_t *h = &g_app.hk;
    if (h->ads) {
        snprintf(t, sizeof t, "%.1f V", (double)h->vin);
        set_text(G.volt, t);
        snprintf(t, sizeof t, "%d\xc2\xb0" "C", (int)lroundf(h->t_pa));
        set_text(G.temp, t);
        show(G.volt, true);
    } else {   // the bench: no sensors but the chip's own
        snprintf(t, sizeof t, "%d\xc2\xb0" "C", (int)lroundf(h->chip_c));
        set_text(G.temp, t);
        show(G.volt, false);
    }
    show(G.pc, hal_con_connected());
    int64_t ms;
    if (app_utc_ms(&ms)) {
        long s = (long)((ms / 1000) % 86400);
        snprintf(t, sizeof t, "%02ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60);
        set_text(G.clock, t);
    } else {
        set_text(G.clock, "--:--:--");
    }
}

static void step_text(uint32_t hz, char *buf, size_t n) {
    if (hz >= 1000 && hz % 1000 == 0)
        snprintf(buf, n, "%lu kHz", (unsigned long)(hz / 1000));
    else
        snprintf(buf, n, "%lu Hz", (unsigned long)hz);
}

static void update_freq(void) {
    osw_radio *r = radio();
    uint32_t f = r->vfo[r->cur];
    char big[16], small[8], t[96], st[16];
    snprintf(big, sizeof big, "%lu.%03lu", (unsigned long)(f / 1000000u), (unsigned long)(f / 1000u % 1000u));
    snprintf(small, sizeof small, ".%03lu", (unsigned long)(f % 1000u));
    al_set(&G.vfo, r->cur ? "B" : "A");
    al_set(&G.f_big, big);
    al_move(&G.f_small, G.f_big.x + text_w(G.f_big.f, big));
    al_set(&G.f_small, small);
    // the underline: the digit of the largest power of ten in the step
    uint32_t p = 1;
    while (p * 10 <= r->step_hz && p < 1000000u)
        p *= 10;
    int nmhz = (int)strcspn(big, "."), xs, wd;
    char pre[16];
    if (p >= 1000) {   // a digit of the big part
        int idx = p >= 1000000u ? nmhz - 1 : nmhz + (p == 100000u ? 1 : p == 10000u ? 2 : 3);
        snprintf(pre, sizeof pre, "%.*s", idx, big);
        xs = G.f_big.x + text_w(G.f_big.f, pre);
        wd = text_w(G.f_big.f, "0");
    } else {
        int idx = p == 100 ? 1 : p == 10 ? 2 : 3;
        snprintf(pre, sizeof pre, "%.*s", idx, small);
        xs = G.f_small.x + text_w(G.f_small.f, pre);
        wd = text_w(G.f_small.f, "0");
    }
    lv_obj_set_pos(G.step_ul, xs + 1, 67);
    lv_obj_set_width(G.step_ul, wd - 1);
    step_text(r->step_hz, st, sizeof st);
    char rit[24];
    if (r->rit_on)
        snprintf(rit, sizeof rit, "RIT %+.2f", r->rit_hz / 1000.0);
    else
        snprintf(rit, sizeof rit, "RIT off");
    switch (g_app.knob) {   // the knob does something else than tuning: say so where the step is
    case KNOB_VOL:
        snprintf(t, sizeof t, "%s   \xc2\xb7   knob: volume %d%s", rit, g_rx.vol, g_rx.mute ? " (muted)" : "");
        break;
    case KNOB_FILTER:
        width_text(g_rx.width_hz[r->mode], st, sizeof st, false);
        snprintf(t, sizeof t, "%s   \xc2\xb7   knob: filter %s", rit, st);
        break;
    case KNOB_RIT:
        snprintf(t, sizeof t, "knob: %s   \xc2\xb7   step %s", rit, st);
        break;
    default:
        snprintf(t, sizeof t, "%s   \xc2\xb7   step %s   \xc2\xb7   split %s", rit, st, r->split ? "on" : "off");
        break;
    }
    al_set(&G.info, t);
}

static void draw_smeter(int s2, int pk2) {   // in half dB above S0
    const uint16_t bg = RGB565(K_PANEL2);
    for (int i = 0; i < SM_W * SM_H; i++)
        g_sbuf[i] = bg;
    const float s9x = SM_X0 + (SM_X1 - SM_X0) * 0.6f, s = (float)s2 * 0.5f;
    for (int x = SM_X0; x < SM_X1 - 2; x += 4) {
        float v = x <= s9x ? (float)(x - SM_X0) / (s9x - SM_X0) * 54.0f : 54.0f + ((float)x - s9x) / (SM_X1 - s9x) * 40.0f;
        if (v > s)
            break;
        uint16_t c = v <= 54.0f ? RGB565(K_CYAN) : v < 80.0f ? RGB565(K_AMBER) : RGB565(K_RED);
        for (int y = 1; y <= 8; y++)
            for (int k = 0; k < 3; k++)
                g_sbuf[y * SM_W + x - SM_X0 + k] = c;
    }
    float pk = (float)pk2 * 0.5f;
    int px = sm_x(pk > 94.0f ? 94.0f : pk < 0.0f ? 0.0f : pk) - SM_X0;
    if (px >= SM_W)
        px = SM_W - 1;
    for (int y = 0; y < SM_H; y++)
        g_sbuf[y * SM_W + px] = RGB565(K_TEXT);
    lv_obj_invalidate(G.s_cv);
}

static void update_smeter(void) {
    const float s0 = RX_S9_DBM - 54.0f;
    int s2 = (int)lroundf((g_rx.s_dbm - s0) * 2.0f), pk2 = (int)lroundf((g_rx.s_peak - s0) * 2.0f);
    s2 = s2 < 0 ? 0 : s2;
    pk2 = pk2 < 0 ? 0 : pk2;
    if (s2 != G.s_shown || pk2 != G.s_peak_shown) {
        G.s_shown = s2;
        G.s_peak_shown = pk2;
        draw_smeter(s2, pk2);
        char t[24];
        rx_s_text(g_rx.s_dbm, t, sizeof t);
        al_set(&G.s_text, t);
        snprintf(t, sizeof t, "\xe2\x88\x92%d dBm", (int)lroundf(-g_rx.s_dbm));
        al_set(&G.s_dbm, g_rx.s_dbm < 0.0f ? t : "0 dBm");
    }
}

static void key_style(int i, bool on) {
    if (G.key_on[i] == (int)on)
        return;
    G.key_on[i] = on;
    lv_obj_set_style_bg_color(G.key[i], on ? COL(K_ON_BG) : COL(K_PANEL2), 0);
    lv_obj_set_style_border_color(G.key[i], on ? COL(K_CYAN) : COL(K_BORDER), 0);
    lv_obj_set_style_text_color(G.key_v[i].o, on ? COL(K_CYAN) : COL(K_DIM), 0);
}

static void update_keys(void) {
    char t[32];
    osw_radio *r = radio();
    int b = band_now();
    band_label(b, t, sizeof t);
    al_set(&G.key_v[0], t);
    upper(t, mode_name(r->mode), sizeof t);
    al_set(&G.key_v[1], t);
    width_text(g_rx.width_hz[r->mode], t, sizeof t, false);
    al_set(&G.key_v[2], t);
    t[0] = '\0';
    if (g_rx.nr)
        strcat(t, "NR");
    if (g_rx.nb)
        strcat(t, t[0] ? " \xc2\xb7 NB" : "NB");
    if (g_rx.anf)
        strcat(t, t[0] ? " \xc2\xb7 notch" : "notch");
    al_set(&G.key_v[3], t[0] ? t : "off");
    key_style(3, t[0] != '\0');
    const osw_band *ob = bands_get(b);
    if (ob && ob->tx_bank >= 0) {
        int k = (ob->flags & BAND_F_CB) ? OSW_BANK_COUNT : ob->tx_bank;
        snprintf(t, sizeof t, "%d W", (g_app.set.max_pep_dw[k] + 5) / 10);
        al_set(&G.key_v[4], t);
    } else {
        al_set(&G.key_v[4], "RX only");
    }
    al_set(&G.key_v[5], "\xe2\x89\xa1");   // U+2261
}

static void update(void) {
    osw_radio *r = radio();
    int32_t lo, hi;
    rx_passband(r->mode, &lo, &hi);
    wf_update(&g_rx.spec, g_rx.spec_lo_hz, g_rx.lines, g_rx.dbm_fs, radio_rx_hz(r), lo, hi, g_rx.spec.avg);
    update_status();
    update_freq();
    update_smeter();
    update_keys();
    if (SH.d && SH.n)
        sheet_refresh();
}

// ---------------------------------------------------------------- console
static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: %s", u);
    return -1;
}

static void out_gui(out_t *o) {
    out_str(o, "screen", "receive");
    out_str(o, "sheet", SH.d ? SH.d->title : "none");
    out_uint(o, "frames", gui_plat_frames());
    char f[sizeof G.f_big.text + sizeof G.f_small.text];
    snprintf(f, sizeof f, "%s%s", G.f_big.text, G.f_small.text);
    out_str(o, "frequency", f);
    out_str(o, "s_meter", G.s_text.text);
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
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
        return usage(o, "gui key <1-6>   BAND MODE FILTER DSP TX MENU");
    if (SH.d == k_sheets[k - 1])
        sheet_close();
    else
        sheet_open(k_sheets[k - 1]);
    out_gui(o);
    return 0;
}

static int c_pick(out_t *o, int argc, char **argv) {
    long i;
    if (!SH.d)
        return usage(o, "gui pick <n>   (no sheet is open: gui key <1-6> first)");
    if (argc < 2 || !parse_long(argv[1], &i) || i < 1 || i > SH.n)
        return usage(o, "gui pick <n>   an item of the open sheet, from 1");
    sheet_pick((int)i - 1);
    out_gui(o);
    return 0;
}

static int c_close(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    sheet_close();
    out_gui(o);
    return 0;
}

static int c_shot(out_t *o, int argc, char **argv) {
    const char *f = arg_kv(argc, argv, "file");
    f = f ? f : "osw-screen.png";
    lv_refr_now(NULL);   // the screen as it is now
    if (!gui_plat_shot(f)) {
        out_errorf(o, "no screenshot (%s)", f);
        return -1;
    }
    out_str(o, "file", f);
    return 0;
}

static const cons_cmd k_gui[] = {
    {"status", "", "screen, open sheet, frames", c_status},
    {"tap", "x=<x> y=<y>", "touch and let go, as a finger would", c_tap},
    {"touch", "x=<x> y=<y> | up", "hold a touch there, or let go", c_touch},
    {"key", "<1-6>", "the keys at the bottom: BAND MODE FILTER DSP TX MENU", c_key},
    {"pick", "<n>", "an item of the open sheet", c_pick},
    {"close", "", "close the sheet", c_close},
    {"shot", "[file=<name>]", "screenshot (the simulator: a PNG file)", c_shot},
};
static const cons_group g_gui = {"gui", "the display: touch, keys, screenshots", k_gui,
                                 (int)(sizeof k_gui / sizeof k_gui[0])};

// ---------------------------------------------------------------- setup and loop
void gui_init(void) {
    memset(&G, 0, sizeof G);
    memset(&SH, 0, sizeof SH);
    G.scr = lv_screen_active();
    lv_obj_clean(G.scr);   // when the screens are built again
    lv_obj_remove_style_all(G.scr);
    lv_obj_set_style_bg_color(G.scr, COL(K_BG), 0);
    lv_obj_set_style_bg_opa(G.scr, LV_OPA_COVER, 0);
    lv_obj_set_style_text_color(G.scr, COL(K_TEXT), 0);
    lv_obj_set_style_text_font(G.scr, &osw_font_sans_11, 0);
    lv_obj_set_scrollable(G.scr, false);
    build_status();
    build_freq();
    build_smeter();
    wf_create(G.scr, SPEC_Y);
    lv_obj_add_event_cb(wf_spectrum_obj(), on_spectrum, LV_EVENT_ALL, NULL);
    lv_obj_add_event_cb(wf_waterfall_obj(), on_spectrum, LV_EVENT_ALL, NULL);
    build_keys();
    cons_add(&g_app.con, &g_gui);
    G.ready = true;
    update();
}

void gui_poll(void) {
    if (!G.ready)
        return;
    uint32_t now = hal_ms();
    if (G.release_at && (int32_t)(now - G.release_at) >= 0) {
        gui_plat_touch(0, 0, false);
        G.release_at = 0;
    }
    if (now - G.t_upd >= 20u) {
        G.t_upd = now;
        update();
    }
    lv_timer_handler();
}
