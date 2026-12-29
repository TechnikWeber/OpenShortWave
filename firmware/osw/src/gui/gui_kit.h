// Inside the display: the pieces the screens are made of (text placed as the mockup places it, boxes, pills, the
// status line, the soft keys, the frequency, the S-meter, sheets that slide in from below) and how a screen plugs
// into gui.c. Only the files of src/gui include it.
//
// One screen is built at a time (LVGL's memory is 64 kB): switching cleans the display and builds the next one.
// A switch asked for from inside an LVGL event (a key of a sheet, say) happens at the next gui_poll, as does the
// deletion of a closed sheet, so that no object goes while LVGL is still handling it.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "console.h"
#include "fonts.h"
#include "lvgl.h"
#include "radio.h"
#include "theme.h"

#define W 480
#define H 320
#define KEYS_Y 274
#define NKEYS 6

// ---------------------------------------------------------------- text placed by an anchor, as in the mockup
typedef struct {
    lv_obj_t *o;
    const lv_font_t *f;
    int16_t x, y;   // the anchor
    char ha, va;    // l m r; t m s (top, middle, baseline)
    char text[64];
} alabel;

static inline int text_w(const lv_font_t *f, const char *s) {
    lv_point_t p;
    lv_text_get_size(&p, s, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return p.x;
}

static inline void al_place(alabel *a) {
    int w = text_w(a->f, a->text), lh = lv_font_get_line_height(a->f), asc = lh - a->f->base_line;
    int x = a->ha == 'm' ? a->x - w / 2 : a->ha == 'r' ? a->x - w : a->x;
    int y = a->va == 'm' ? a->y - lh / 2 : a->va == 's' ? a->y - asc : a->y;
    lv_obj_set_pos(a->o, x, y);
}

static inline void al_set(alabel *a, const char *s) {
    if (!strcmp(a->text, s))
        return;
    size_t n = strlen(s);
    n = n < sizeof a->text ? n : sizeof a->text - 1;
    memcpy(a->text, s, n);
    a->text[n] = '\0';
    lv_label_set_text(a->o, a->text);
    al_place(a);
}

static inline void al_move(alabel *a, int x) {
    if (a->x != x) {
        a->x = (int16_t)x;
        al_place(a);
    }
}

static inline lv_obj_t *label(lv_obj_t *parent, const lv_font_t *f, lv_color_t c) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_style_text_font(l, f, 0);
    lv_obj_set_style_text_color(l, c, 0);
    lv_label_set_text(l, "");
    return l;
}

static inline void al_init(alabel *a, lv_obj_t *parent, const lv_font_t *f, lv_color_t c, int x, int y, char ha,
                           char va, const char *s) {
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

// A label that is never changed again.
static inline void al_fixed(lv_obj_t *parent, const lv_font_t *f, lv_color_t c, int x, int y, char ha, char va,
                            const char *s) {
    alabel a;
    al_init(&a, parent, f, c, x, y, ha, va, s);
}

static inline void set_text(lv_obj_t *l, const char *s) {
    if (strcmp(lv_label_get_text(l), s))
        lv_label_set_text(l, s);
}

static inline void set_color(lv_obj_t *l, lv_color_t c) {
    if (!lv_color_eq(lv_obj_get_style_text_color(l, 0), c))
        lv_obj_set_style_text_color(l, c, 0);
}

static inline void show(lv_obj_t *o, bool on) {
    if (lv_obj_is_hidden(o) == on)
        lv_obj_set_hidden(o, !on);
}

static inline lv_obj_t *box(lv_obj_t *parent, int x, int y, int w, int h, lv_color_t bg, int radius) {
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

static inline void outline(lv_obj_t *o, lv_color_t c, int w) {
    lv_obj_set_style_border_color(o, c, 0);
    lv_obj_set_style_border_width(o, w, 0);
    lv_obj_set_style_border_opa(o, LV_OPA_COVER, 0);
}

// A button: a box with a border that darkens while pressed and calls cb with ud when tapped.
static inline lv_obj_t *button(lv_obj_t *parent, int x, int y, int w, int h, lv_event_cb_t cb, int ud) {
    lv_obj_t *b = box(parent, x, y, w, h, COL(K_PANEL2), 7);
    outline(b, COL(K_BORDER), 1);
    lv_obj_set_style_bg_color(b, COL(K_PRESSED), LV_STATE_PRESSED);
    lv_obj_set_clickable(b, true);
    lv_obj_add_event_cb(b, cb, LV_EVENT_CLICKED, (void *)(intptr_t)ud);
    return b;
}

static inline int event_ud(lv_event_t *e) {
    return (int)(intptr_t)lv_event_get_user_data(e);
}

static inline lv_obj_t *flex_row(lv_obj_t *parent) {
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

// A pill of the status line (RX, the mode): its text in *text.
static inline lv_obj_t *pill(lv_obj_t *parent, lv_color_t bg, lv_obj_t **text) {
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

static inline lv_obj_t *bar_text(lv_obj_t *parent, const lv_font_t *f, lv_color_t c, int margin) {
    lv_obj_t *l = label(parent, f, c);
    lv_obj_set_style_margin_right(l, margin, 0);
    return l;
}

// ---------------------------------------------------------------- the status line
typedef struct {
    lv_obj_t *bar, *left, *right;
    lv_obj_t *volt, *temp, *pc, *clock;
} gk_status;

// The bar with its right half (supply, temperature, PC, the UTC clock); the screen fills `left`. tx: the red line
// under it of the transmit screen.
void gk_status_build(lv_obj_t *scr, gk_status *s, bool tx);
void gk_status_update(gk_status *s);

// ---------------------------------------------------------------- the soft keys
typedef struct {
    int n;
    lv_obj_t *key[NKEYS];
    alabel l[NKEYS], v[NKEYS];
    int8_t style[NKEYS];
} gk_keys;

enum { KEY_PLAIN, KEY_ON, KEY_TX };

// n keys of equal width at y; a tap calls the screen's key(i).
void gk_keys_build(lv_obj_t *scr, gk_keys *k, int n, int y, const char *const *names);
void gk_keys_style(gk_keys *k, int i, int style);
static inline void gk_keys_value(gk_keys *k, int i, const char *v) {
    al_set(&k->v[i], v);
}

// ---------------------------------------------------------------- the frequency
typedef struct {
    alabel vfo, big, small, info, ch;
    lv_obj_t *ul, *hit, *cap, *chb;
    alabel chb_l;
    int y;                  // the baseline
    int8_t ch_on, quiet;    // how the box CH and the underline are drawn, -1: not yet
    bool channel;           // the channel stands there instead of the frequency
} gk_freq;

// The VFO box, the digits (large: 44/26 px as on the receive screen, else 34/20 px), the underlined step digit
// and the info line under it. A tap on a digit makes it the tuning step. On 11 m, while the knob steps through the CB
// channels, the channel stands there large and its frequency after it; a tap on it goes to the frequency, one on the
// box CH beside it back to the channels.
void gk_freq_build(lv_obj_t *scr, gk_freq *f, int y_base, bool large, bool info);
void gk_freq_update(gk_freq *f, const osw_radio *r);

// ---------------------------------------------------------------- transmitting
// The pill RX of the status line, by its text: a red TX while the radio transmits. *shown: -1 at first.
void gk_pill_tx(lv_obj_t *text, int *shown);
// The peak envelope power and the SWR (0: too little power to tell), each held for a second, as speech has gaps; false
// and both 0 while receiving.
bool gk_tx_meter(float *pep_w, float *swr);

// ---------------------------------------------------------------- the S-meter
// x0..x1 wide, the scale at y0; one at a time (its canvas buffer is shared). While the radio transmits it shows the
// power, its bar to the rated one, and the SWR.
void gk_smeter_build(lv_obj_t *scr, int x0, int x1, int y0);
void gk_smeter_update(void);
const char *gk_smeter_text(void);   // "S7", or "24.8 W", as shown

// ---------------------------------------------------------------- sheets that slide in from below
typedef struct gk_sheet {
    const char *title;                                    // also its name on the console (gui status)
    int (*count)(void);                                   // items to pick (gui pick)
    void (*item)(int i, char *buf, size_t n, bool *on);   // a grid of buttons: the label of item i, selected?
    void (*pick)(int i);
    bool stay;                                            // stays open after a pick (toggles)
    const char *note;
    // A sheet of its own design instead of the grid: build fills the panel and returns its height; refresh
    // follows the radio while it is open.
    int (*build)(lv_obj_t *panel);
    void (*refresh)(void);
} gk_sheet;

void gk_sheet_open(const gk_sheet *d);
void gk_sheet_close(void);
void gk_sheet_toggle(const gk_sheet *d);   // open it, or close it when it is the one open
void gk_sheet_pick(int i);                 // as a tap on item i (also from inside the sheet's own events)
const gk_sheet *gk_sheet_now(void);

extern const gk_sheet gk_band_sheet, gk_menu_sheet, gk_keypad_sheet;
extern const gk_sheet gk_mem_sheet;   // the memory channels
extern const gk_sheet gk_wspr_sheet;  // the WSPR beacon (sh_wspr.c)
void gk_scan_toggle(void);            // the channels' scan if one is set, else the band's; or end it
extern const gk_sheet gk_mode_sheet;   // scr_rx.c

// A note in the middle of the screen for 2.5 s (what a key will do once it exists, say).
void gk_toast(const char *text);

// ---------------------------------------------------------------- the keyboard's letters (keyboard.c)
typedef struct {
    void (*type)(char c);   // gets each character, 8 for the backspace
    lv_obj_t *top[10];      // the labels of the top row: letters, or digits
    bool digits;
} gk_letters;

// Three rows of ten keys across the parent, 32 px apart, from y0 on; k lies in the screen's state.
void gk_letters_build(lv_obj_t *parent, gk_letters *k, int y0, void (*type)(char c));
void gk_letters_type(gk_letters *k, int i);   // as a tap on key i, 0 to 29
void gk_letters_123(gk_letters *k);           // the top row: digits, or letters again

// ---------------------------------------------------------------- screens
typedef enum {
    SCR_RX, SCR_TX, SCR_FT8, SCR_CW, SCR_TEST, SCR_CAL, SCR_SET, SCR_ANA, SCR_FT4, SCR_SSTV, SCR_COUNT
} gk_scr;

typedef struct {
    const char *name;               // on the console: gui screen <name>
    void (*build)(lv_obj_t *scr);   // on a clean display
    void (*update)(void);           // every 20 ms while shown
    void (*key)(int i);             // soft key i (taps and gui key)
    void (*status)(out_t *o);       // more for gui status, may be NULL
    void (*leave)(void);            // before the next screen is built, may be NULL
    bool (*ready)(void);            // may the next one be built? Asked at every gui_poll until it may; NULL: at once
} gk_screen;

extern const gk_screen scr_rx, scr_tx, scr_ft8, scr_cw, scr_test, scr_cal, scr_set, scr_ana, scr_ft4, scr_sstv;

void gk_show(gk_scr s);   // at the next gui_poll
gk_scr gk_previous(void);   // the screen shown before this one
gk_scr gk_current(void);
const char *sstv_ui_send(int place);   // scr_sstv.c, for the console's sstv tx (app.h, ui_sstv_send)

// ---------------------------------------------------------------- the radio, as the screens show it
static inline osw_radio *gk_radio(void) {
    return &g_app.radio;
}
int gk_band_now(void);                                  // the band of the dial, -1 between the bands
void gk_band_label(int i, char *buf, size_t n);         // "20 m", or an en dash
bool gk_band_locked(int i);                             // 11 m, while JP203 or the setting tx11 keeps it silent
void gk_upper(char *dst, const char *src, size_t n);
void gk_mode_text(osw_mode m, char *buf, size_t n);   // the mode in capitals; AM through the synchronous detector: SAM
void gk_width_text(int hz, char *buf, size_t n, bool unit_k);   // "2.7 kHz", or "2.7k"
void gk_tx_reason(char *buf, size_t n, bool *ok);       // why a transmission on the dial would be refused now

// The memory of the screen that is shown. There is one screen at a time, and a change builds the new one from nothing,
// so they all share it: the receive screen its spectrum, scale, waterfall and band plan (wfall.c, 189 rows), the
// others their canvases and FFTs. 8-byte aligned, for the FFTs' complex numbers.
#define GK_POOL_PX (W * 189)
extern uint16_t gk_pool[GK_POOL_PX];

// The state of the screen that is shown (its labels, its sums), for the same reason in one memory for all: each
// screen's build clears it. A screen declares its state with GK_STATE(type, name) and uses it as name.
#if UINTPTR_MAX > 0xFFFFFFFFu
#define GK_STATE_BYTES 20480u   // the PC tests on 64 bits: pointers, and with them the states, are larger
#else
#define GK_STATE_BYTES 11264u
#endif
extern uint8_t gk_state[GK_STATE_BYTES];
#define GK_STATE(type, name)                                                                              \
    _Static_assert(sizeof(type) <= GK_STATE_BYTES, #type " does not fit the screens' memory (gk_state)"); \
    static type *const name##_ = (type *)(void *)gk_state
