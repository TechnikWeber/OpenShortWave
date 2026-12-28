// The SSTV screen: the picture at its full size on the left, 253 of its 256 lines between the status line and the keys;
// the right side and what lies over the picture belong to the view. This file has the frame, what follows what (a
// painting that leaves the memory goes into the flash first), and the receiving view: the picture drawn line by line as
// it is received (sstvrx.h), its mode, the line, the time that is left, how far the signal is off tune, the sender's
// clock, the signal over the noise, a spectrum of the tones around the sync pulse (1200 Hz), black (1500 Hz) and white
// (2300 Hz), the band's SSTV frequency, the start by hand and the S-meter. Painting is in sstv_paint.c, the kept
// pictures are in sstv_pics.c, sending in sstv_send.c.
//
// The picture and the decoder take gk_pool, so the decoder runs only while the screen is shown and nothing is being
// painted. In CW, AM or FM the screen changes to the band's sideband; the dial stays where it is.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bands.h"
#include "fft.h"
#include "hal.h"
#include "rx.h"
#include "sstv_ui.h"
#include "sstvrx.h"
#include "sstvtx.h"
#include "tx.h"
#include "util.h"

#define V S.u.rx                 // the receiving view
#define SP_Y 126                 // its spectrum: 256 of 5208 samples a second, 20.3 Hz a bin
#define SP_HZ0 1050.0f           // the left edge
#define SP_HZ_PX (1400.0f / (float)RP_W)
#define SP_DB 36.0f              // from the bottom to a steady tone at the AGC's level

static sstv_rx *const g_dec = (sstv_rx *)(void *)(gk_pool + PIC_PX);
#define FFT_AT ((PIC_PX * 2 + sizeof(sstv_rx) + 7u) & ~7u)
_Static_assert(PIC_PX * 2 % 8 == 0 && FFT_AT + SP_N * sizeof(cpx) <= sizeof gk_pool,
               "the picture, the SSTV decoder and the FFT fit into gk_pool");

static cpx *fft_mem(void) {
    return (cpx *)(void *)((uint8_t *)gk_pool + FFT_AT);
}

// ---------------------------------------------------------------- pieces for the views
void sstv_area(int x0, int y0, int x1, int y1) {
    lv_area_t a;
    lv_obj_get_coords(S.cv, &a);
    a.x2 = a.x1 + x1;
    a.y2 = a.y1 + y1;
    a.x1 += x0;
    a.y1 += y0;
    lv_obj_invalidate_area(S.cv, &a);
}

void sstv_canvas(const uint16_t *px) {
    if (px)   // LVGL only reads it; it may lie in the flash
        lv_canvas_set_buffer(S.cv, (void *)(uintptr_t)px, SSTV_W, SSTV_H, LV_COLOR_FORMAT_RGB565);
    show(S.cv, px != NULL);
}

void sstv_row(int y, const char *name, alabel *v) {
    al_fixed(S.right, &osw_font_sans_10, COL(K_DIM), RP_X, y, 'l', 'm', name);
    al_init(v, S.right, &osw_font_sans_bold_10, COL(K_TEXT), RP_X + RP_W, y, 'r', 'm', "");
}

lv_obj_t *sstv_button(int x, int y, int w, lv_event_cb_t cb, int ud, alabel *l, const char *text) {
    lv_obj_t *b = button(S.right, x, y, w, 30, cb, ud);
    al_init(l, b, &osw_font_sans_bold_11, COL(K_TEXT), w / 2 - 1, 14, 'm', 'm', text);
    return b;
}

void sstv_time(char *buf, size_t n, int64_t utc_ms) {
    static const char k_mon[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    if (utc_ms <= 0) {
        snprintf(buf, n, "\xe2\x80\x93");
        return;
    }
    uint32_t s = (uint32_t)(utc_ms / 1000);
    int y, m, d;
    osw_date(s, &y, &m, &d);
    snprintf(buf, n, "%d %.3s %02u:%02u", d, &k_mon[3 * (m - 1)], (unsigned)(s / 3600u % 24u), (unsigned)(s / 60u % 60u));
}

static void toast(const char *what, const char *why) {
    char t[112];
    snprintf(t, sizeof t, "%s: %s.", what, why);
    gk_toast(t);
}

// ---------------------------------------------------------------- the memory: the decoder's, or a painting's
bool sstv_drafted(void) {
    const pics_info *d = pics_get(PICS_DRAFT);
    return d && d->kind == PICS_PAINTED;   // else what a painting began on: a received picture that was in no place
}

bool sstv_kept(void) {
    return g_pic.kept >= 0 && g_pic.kept < PICS_N;
}

static bool unsaved(void) {   // there is a painting that lies in none of the eight places
    return S.painting ? !sstv_kept() && (S.p.changed || sstv_drafted()) : sstv_drafted();
}

static void receive(void) {
    memset(gk_pool, 0, (size_t)PIC_PX * 2u);
    S.painting = S.floats = false;
    S.why = sstvrx_start(gk_pool, g_dec, sizeof *g_dec);
}

static void draft_drop(void) {
    if (pics_get(PICS_DRAFT))
        pics_delete(PICS_DRAFT);
}

// A picture into the flash, over several calls: 0: under way, 1: it is there, -1: the flash did not take it.
static int store(int place, const uint16_t *img, const pics_info *i) {
    if (!S.storing) {
        S.waits = pics_save(place, img, i);   // the radio transmits, say: the next call tries again
        S.storing = !S.waits;
        return 0;
    }
    if (pics_busy())
        return 0;
    S.storing = false;
    return pics_error() ? -1 : 1;
}

// The painting leaves the memory: what lies in no place goes into the draft. True once it has gone.
static bool put_away(void) {
    if (S.p.changed && !sstv_kept()) {
        int r = store(PICS_DRAFT, g_pic.img, &g_pic.i);
        if (!r)
            return false;
        if (r < 0 && ++S.fails < 2)
            return false;
        if (r < 0)
            toast("The painting is lost", pics_error());
    } else if (sstv_kept() || !sstv_drafted()) {
        draft_drop();             // an older state of it, or what it began on
    }
    S.painting = false;
    return true;
}

// The painting, or the one in the draft, into a place: 0: under way, 1: it is there, -1: not (and says why).
static int keep(void) {
    if (S.go_place < 0) {
        bool again = S.painting && S.mine >= 0 && pics_seq(S.mine) == S.mine_seq && !pics_marked(S.mine);
        if (S.go == GO_PAINT && S.on == PAINT_ON_PLACE)
            g_pic.base = (int8_t)S.arg;   // the next painting wants this picture
        S.go_place = (int8_t)(again ? S.mine : pics_room());
        if (S.go_place < 0 || (S.go == GO_PAINT && S.on == PAINT_ON_PLACE && S.go_place == S.arg)) {
            gk_toast("There is no room: the other places are marked. PICTURES shows them.");
            return -1;
        }
    }
    int r = S.painting ? store(S.go_place, g_pic.img, &g_pic.i)
                       : store(S.go_place, pics_pixels(PICS_DRAFT), pics_get(PICS_DRAFT));
    if (r < 0)
        toast("Not kept", pics_error());
    if (r <= 0)
        return r;
    if (!S.painting) {
        draft_drop();
        return 1;
    }
    S.mine = S.go_place;
    S.mine_seq = pics_seq(S.mine);
    S.p.changed = false;
    if (!paint_base_ok(&S.p)) {   // it took the last free place, that of the picture it lies on
        paint_rebase(&S.p, S.mine);
        g_pic.base = S.mine;
    }
    return 1;
}

static void view(sstv_view v);

static void begin(void) {   // a painting on S.on, S.arg
    bool place = S.on == PAINT_ON_PLACE, draft = place && S.arg == PICS_DRAFT;
    const pics_info *d = pics_get(PICS_DRAFT);
    pics_info i = {.utc_ms = -1, .kind = PICS_PAINTED, .mode = (int8_t)g_app.set.sstv_mode, .lines = SSTV_H};
    if (draft && d && d->kind == PICS_PAINTED)
        i.utc_ms = d->utc_ms;
    else
        app_utc_ms(&i.utc_ms);
    if (!draft)
        draft_drop();
    pics_none(gk_pool);
    g_pic.i = i;
    g_pic.base = (int8_t)(place && !draft ? S.arg : -1);
    paint_begin(&S.p, gk_pool, PIC_REST, PIC_REST_BYTES, (paint_on)S.on, S.arg);
    S.painting = true;
    S.floats = false;
    S.mine = -1;
    view((sstv_view)S.after);
}

// What is under way, a step at every update. S.go ends as GO_NONE.
static void go_on(void) {
    if (S.go == GO_NONE || (pics_busy() && !S.storing))   // a received picture is being kept by itself
        return;
    if (S.painting) {
        paint_up(&S.p);
        if (paint_busy(&S.p))
            return;
    }
    int r;
    switch (S.go) {
    case GO_RX:
    case GO_BACK:   // after a picture was sent: one may be looking at others meanwhile
    case GO_LEAVE:
        if (S.painting && !put_away())
            return;
        if (S.go == GO_LEAVE)
            break;
        receive();
        if (S.go == GO_RX || S.view == VIEW_SEND)
            view(VIEW_RX);
        break;
    case GO_SEND: {
        paint_header(&S.p);
        const char *why = sstvtx_start(gk_pool, g_app.set.sstv_mode);
        if (why)
            toast("Not sent", why);
        break;
    }
    case GO_KEEP:
        if (!keep())
            return;
        break;
    case GO_FULL:   // the list of strokes: the painting goes on from what it is now
        r = store(PICS_DRAFT, g_pic.img, &g_pic.i);
        if (!r)
            return;
        if (r < 0) {
            toast("No more strokes", pics_error());
            break;
        }
        paint_rebase(&S.p, PICS_DRAFT);
        S.p.changed = false;
        g_pic.base = -1;
        break;
    case GO_PAINT:
        if (S.first == FIRST_KEEP) {
            r = keep();
            if (!r)
                return;
            if (r < 0)
                break;
        } else if (S.first == FIRST_DROP) {
            S.p.changed = false;
            draft_drop();
        }
        S.first = FIRST_NONE;
        sstvrx_stop();
        if (S.on == ON_MEMORY && sstv_kept()) {
            S.on = PAINT_ON_PLACE;
            S.arg = (uint16_t)g_pic.kept;
        } else if (S.on == ON_MEMORY) {   // the eraser and UNDO need it
            r = store(PICS_DRAFT, g_pic.img, &g_pic.i);
            if (!r)
                return;
            if (r < 0) {
                toast("It cannot be painted on", pics_error());
                receive();
                break;
            }
            S.on = PAINT_ON_PLACE;
            S.arg = PICS_DRAFT;
        }
        begin();
        if (S.at_once) {
            S.go = GO_SEND;
            return;
        }
        break;
    default:
        break;
    }
    S.go = GO_NONE;
    S.at_once = false;
    S.waits = NULL;
}

static void go(int what) {
    if (S.go == GO_NONE) {
        S.go = (uint8_t)what;
        S.go_place = -1;
        S.fails = 0;
    }
}

// ---------------------------------------------------------------- sending
static const char k_stop[] = "stopped";

static bool on_air(void) {
    if (sstvtx_busy())
        gk_toast("The picture is on the air: STOP ends it.");
    return sstvtx_busy();
}

void sstv_start(void) {
    if (sstvtx_busy()) {
        sstvtx_stop(k_stop);
        return;
    }
    const char *why = pics_busy() ? NULL : sstvtx_check(g_app.set.sstv_mode);   // busy: it starts right afterwards
    if (why)
        toast("Not sent", why);
    else
        go(GO_SEND);
}

static void followed(void) {   // the end of a transmission: after a whole picture the radio receives again
    sstvtx_status s;
    sstvtx_get(&s);
    if (S.sending && !s.busy) {
        if (s.sent != S.sent) {
            gk_toast("The picture is out. The radio waits for the answer.");
            S.back = GO_BACK;
        } else if (s.why == k_stop) {
            gk_toast("Stopped.");
        } else if (s.why) {
            toast("The picture ended early", s.why);
        }
    }
    S.sending = s.busy;
    S.sent = s.sent;
    if (S.back && !s.busy && S.go == GO_NONE) {
        if (S.painting)
            go(S.back);
        S.back = GO_NONE;
    }
}

static void put_down(int what) {   // GO_RX, GO_LEAVE: the painting goes, with the text that lies on it
    if (S.floats && S.go == GO_NONE)
        sstv_text_put();
    go(what);
}

void sstv_keep(void) {
    if (!S.painting) {
        const char *why = pics_keep();
        if (why)
            toast("Not kept", why);
        return;
    }
    if (S.floats && !sstv_text_put())
        return;
    if (sstv_kept())
        gk_toast("It is kept already.");
    else
        go(GO_KEEP);
}

// ---------------------------------------------------------------- sheets: a new painting
static int first_count(void) {
    return 3;
}
static void first_item(int i, char *buf, size_t n, bool *on) {
    static const char *const k[] = {"Keep it", "Drop it", "Back"};
    snprintf(buf, n, "%s", k[i]);
    *on = false;
}
static bool receiving(void) {
    const sstv_rx *d = sstvrx_dsp();
    if (!d || d->state != SSTV_PICTURE)
        return false;
    gk_toast("A picture is being received: STOP in the RECEIVE view ends it.");
    return true;
}
static void first_pick(int i) {
    if (i > 1 || receiving())
        return;
    go(GO_PAINT);
    S.first = i ? FIRST_DROP : FIRST_KEEP;
}
static const gk_sheet k_first = {"YOUR PAINTING IS IN NO PLACE YET", first_count, first_item, first_pick, false,
                                 "There is one painting under way at a time. \"Keep it\" puts it among the pictures "
                                 "first, which takes about three seconds.", NULL, NULL};

static void take(int on, int arg, sstv_view after) {   // a picture into the memory, to paint on it or to send it
    bool draft = on == PAINT_ON_PLACE && arg == PICS_DRAFT;
    if (on_air())
        return;
    if (draft && S.painting) {
        sstv_show(after);
        return;
    }
    if (S.go != GO_NONE || receiving())
        return;
    S.on = (uint8_t)on;
    S.arg = (uint16_t)arg;
    S.after = (uint8_t)after;
    S.first = FIRST_NONE;
    if (unsaved() && !draft)
        gk_sheet_open(&k_first);
    else
        go(GO_PAINT);
}

void sstv_paint_on(int on, int arg) {
    take(on, arg, VIEW_PAINT);
}

enum { ON_RECEIVED, ON_MINE, ON_WHITE, ON_BLACK, ON_COLOUR, ON_CARD };

static int list(bool send, uint8_t *l) {   // what there is to paint on, or to send
    int n = 0;
    if (!S.painting && g_pic.i.kind == PICS_RX && g_pic.i.lines)
        l[n++] = ON_RECEIVED;
    if ((send || S.view != VIEW_PAINT) && (S.painting || sstv_drafted()))
        l[n++] = ON_MINE;
    for (int k = send ? ON_CARD : ON_WHITE; k <= ON_CARD; k++)
        l[n++] = (uint8_t)k;
    return n;
}
static void item(bool send, int i, char *buf, size_t n, bool *on) {
    static const char *const k[] = {"received\npicture", "my\npainting", "white", "black", "brush\ncolour",
                                    "test\ncard"};
    uint8_t l[8];
    snprintf(buf, n, "%s", i < list(send, l) ? k[l[i]] : "");
    *on = false;
}
static void pick(bool send, int i) {
    uint8_t l[8];
    sstv_view after = send ? VIEW_SEND : VIEW_PAINT;
    if (i >= list(send, l))
        return;
    switch (l[i]) {
    case ON_RECEIVED:
        take(ON_MEMORY, 0, after);
        break;
    case ON_MINE:
        take(PAINT_ON_PLACE, PICS_DRAFT, after);
        break;
    case ON_CARD:
        take(PAINT_ON_CARD, 0, after);
        break;
    default:
        take(PAINT_ON_COLOUR, l[i] == ON_WHITE ? 0xFFFF : l[i] == ON_BLACK ? 0 : paint_colour(S.ink), after);
        break;
    }
}
static int on_count(void) {
    uint8_t l[8];
    return list(false, l);
}
static void on_item(int i, char *buf, size_t n, bool *on) {
    item(false, i, buf, n, on);
}
static void on_pick(int i) {
    pick(false, i);
}
static const gk_sheet k_on = {"PAINT ON ...", on_count, on_item, on_pick, false,
                              "A kept picture: PICTURES, tap it, then PAINT.", NULL, NULL};
static int send_count(void) {
    uint8_t l[8];
    return list(true, l);
}
static void send_item(int i, char *buf, size_t n, bool *on) {
    item(true, i, buf, n, on);
}
static void send_pick(int i) {
    pick(true, i);
}
static const gk_sheet k_send = {"SEND ...", send_count, send_item, send_pick, false,
                                "A kept picture: PICTURES, tap it, then SEND. A new one: PAINT, then SEND.", NULL, NULL};

static void send_key(void) {
    if (sstvtx_busy()) {
        sstv_start();   // STOP, from every view
    } else if (S.view == VIEW_SEND) {
        if (hal_ms() - S.u.send.t0 >= SSTV_TWICE_MS)
            sstv_start();
    } else if (S.view == VIEW_ONE) {
        take(PAINT_ON_PLACE, S.place, VIEW_SEND);
    } else if (S.painting) {
        if (!S.floats || sstv_text_put())
            sstv_show(VIEW_SEND);
    } else {
        gk_sheet_toggle(&k_send);
    }
}

const char *sstv_ui_send(int place) {   // the console's sstv tx (app.h)
    const sstv_rx *d = sstvrx_dsp();
    if (gk_current() != SCR_SSTV)
        return "the SSTV screen is not shown";
    const char *why = sstvtx_check(g_app.set.sstv_mode);
    if (why)
        return why;
    if (S.go != GO_NONE)
        return "a picture is on its way into the flash";
    if (d && d->state == SSTV_PICTURE)
        return "a picture is being received (sstv rx stop ends it)";
    if (S.painting && (place < 0 || place == PICS_DRAFT)) {
        if (S.floats && !sstv_text_put())
            return "the painting is full";
        sstv_show(VIEW_SEND);
        go(GO_SEND);
        return NULL;
    }
    if (place < 0 && (g_pic.i.kind != PICS_RX || !g_pic.i.lines))
        return "there is no picture in memory";
    if (place >= 0 && !pics_get(place))
        return "no picture there";
    if (place != PICS_DRAFT && unsaved())
        return "the painting is in no place yet (sstv keep)";
    S.on = place < 0 ? ON_MEMORY : PAINT_ON_PLACE;
    S.arg = (uint16_t)(place < 0 ? 0 : place);
    S.after = VIEW_SEND;
    S.first = FIRST_NONE;
    S.at_once = true;
    go(GO_PAINT);
    return NULL;
}

void sstv_paint_sheet(void) {
    gk_sheet_toggle(&k_on);
}

// ---------------------------------------------------------------- sheets: the mode of a picture that is sent
static int mode_count(void) {
    return SSTV_MODES;
}
static void mode_item(int i, char *buf, size_t n, bool *on) {
    const sstv_mode *m = sstv_get(i);
    unsigned s = (unsigned)((sstv_ms(m) + 500u) / 1000u);
    snprintf(buf, n, "%s\n%u:%02u min", m->name, s / 60u, s % 60u);
    *on = i == g_app.set.sstv_mode;
}
static void mode_pick(int i) {
    g_app.set.sstv_mode = (uint8_t)i;
    if (S.painting)
        g_pic.i.mode = (int8_t)i;
}
static const gk_sheet k_mode = {"THE MODE OF A PICTURE THAT IS SENT", mode_count, mode_item, mode_pick, false,
                                "Martin 1 is usual in Europe, Scottie 1 in America. Robot 36 is quick, but it sends only "
                                "the upper 240 lines, and coarser colours. A received picture names its mode itself.",
                                NULL, NULL};

// ---------------------------------------------------------------- receiving: the start by hand, the band's frequency
static int hand_count(void) {
    return SSTV_MODES;
}
static void hand_item(int i, char *buf, size_t n, bool *on) {
    snprintf(buf, n, "%s", sstv_get(i)->name);
    *on = false;
}
static void hand_pick(int i) {
    const char *why = sstvrx_hand(i);
    if (why)
        toast("Not started", why);
}
static const gk_sheet k_hand = {"BY HAND: THE MODE BEING SENT", hand_count, hand_item, hand_pick, false,
                                "For a picture whose start was missed. A wrong mode shows only noise: a line takes "
                                "0.45 s in Martin 1, 0.43 s in Scottie 1, 0.15 s in Robot 36.", NULL, NULL};

static void on_hand(lv_event_t *e) {
    (void)e;
    if (V.state == SSTV_PICTURE || V.state == SSTV_FIND)
        sstvrx_end();
    else
        gk_sheet_open(&k_hand);
}

static void on_tune(lv_event_t *e) {
    (void)e;
    const char *why = sstvrx_tune();
    if (why)
        toast("Not tuned", why);
}

// ---------------------------------------------------------------- receiving: the spectrum
static void spectrum(void) {   // ten times a second, from the decoder's samples: 1900 Hz + off_hz lies at 0 Hz
    const sstv_rx *d = sstvrx_dsp();
    uint32_t now = hal_ms();
    if (!d || now - V.t_sp < 100u || d->m - V.sp_m < SP_N / 2)
        return;
    V.t_sp = now;
    V.sp_m = d->m;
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
        V.pw[i] += 0.35f * ((c.re * c.re + c.im * c.im) / (full * full) - V.pw[i]);
    }
    memset(V.px, 0, sizeof V.px);
    for (int x = 0; x < RP_W; x++) {
        float f = (SP_HZ0 + ((float)x + 0.5f) * SP_HZ_PX - SSTV_LEAD - d->off_hz) / bin - (float)k0;
        int i = (int)f;
        float p = V.pw[i] + (f - (float)i) * (V.pw[i + 1] - V.pw[i]);
        float h = (10.0f * log10f(p + 1e-9f) + SP_DB) / SP_DB * (float)SP_H;
        h = h < 1.0f ? 1.0f : h > (float)SP_H ? (float)SP_H : h;
        int n = (int)h;
        for (int y = SP_H - n; y < SP_H; y++)
            V.px[y * RP_W + x] = 170;
        if (n < SP_H)
            V.px[(SP_H - n - 1) * RP_W + x] = (uint8_t)(255.0f * (h - (float)n));   // its edge
    }
    lv_obj_invalidate(V.sp);
}

static void mark(int hz, const char *t, lv_color_t c) {
    int x = RP_X + (int)lroundf(((float)hz - SP_HZ0) / SP_HZ_PX);
    box(S.right, x, SP_Y, 1, SP_H + 2, c, 0);
    al_fixed(S.right, &osw_font_sans_8, c, x, SP_Y + SP_H + 7, 'm', 'm', t);
}

// ---------------------------------------------------------------- receiving: the view
static void rx_build(void) {
    V.cur = box(S.over, 0, 0, SSTV_W, 1, COL(K_CYAN), 0);
    show(V.cur, false);
    V.hint = label(S.over, &osw_font_sans_11, COL(K_DIM));
    lv_obj_set_width(V.hint, SSTV_W - 40);
    lv_label_set_long_mode(V.hint, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(V.hint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_center(V.hint);

    al_init(&V.mode, S.right, &osw_font_sans_bold_15, COL(K_TEXT), RP_X, 34, 'l', 'm', "");
    al_init(&V.left, S.right, &osw_font_sans_bold_11, COL(K_CYAN), RP_X + RP_W, 35, 'r', 'm', "");
    al_init(&V.text, S.right, &osw_font_sans_10, COL(K_DIM), RP_X, 50, 'l', 'm', "");
    box(S.right, RP_X, 60, RP_W, 5, COL(K_PANEL2), 2);
    V.bar = box(S.right, RP_X, 60, 0, 5, COL(K_CYAN), 2);
    sstv_row(78, "off tune", &V.off);
    sstv_row(93, "their clock", &V.ppm);
    sstv_row(108, "signal", &V.snr);
    box(S.right, RP_X, SP_Y, RP_W, SP_H, COL(K_PANEL), 0);
    mark(1200, "1200", COL(K_AMBER));
    mark(1500, "1500", COL(K_FAINT));
    mark(2300, "2300", COL(K_FAINT));
    V.sp = lv_canvas_create(S.right);
    lv_canvas_set_buffer(V.sp, V.px, RP_W, SP_H, LV_COLOR_FORMAT_A8);
    lv_obj_set_style_image_recolor(V.sp, COL(K_CYAN), 0);
    lv_obj_set_style_image_recolor_opa(V.sp, LV_OPA_COVER, 0);
    lv_obj_set_pos(V.sp, RP_X, SP_Y);
    sstv_button(RP_X, 171, 72, on_tune, 0, &V.tune, "");
    sstv_button(RP_X + 78, 171, 72, on_hand, 0, &V.hand, "");
    gk_smeter_build(S.right, RP_X, RP_X + RP_W - 1, 212);
}

static void picture(const sstvrx_status *s) {   // what changed of it
    if (s->pictures != V.pictures || s->state != V.state) {   // it begins black; what came from noise at its end goes
        V.pictures = s->pictures;
        V.state = s->state;
        V.line = s->line;
        sstv_area(0, 0, SSTV_W - 1, SSTV_H - 1);
    } else if (s->line != V.line) {
        sstv_area(0, V.line < s->line ? V.line : 0, SSTV_W - 1, s->line - 1);
        V.line = s->line;
    }
    bool now = s->state == SSTV_PICTURE && s->line < PIC_H;
    if (now && lv_obj_get_y(V.cur) != s->line)
        lv_obj_set_y(V.cur, s->line);
    show(V.cur, now);
}

static void hint(const sstvrx_status *s) {
    char t[256], f[80] = "";
    const osw_band *b = bands_get(gk_band_now());
    if (b && b->sstv_hz)
        snprintf(f, sizeof f, "\n\nOn this band SSTV stations meet on %lu.%03lu MHz.",
                 (unsigned long)(b->sstv_hz / 1000000u), (unsigned long)(b->sstv_hz / 1000u % 1000u));
    if (S.why)
        snprintf(t, sizeof t, "%s", S.why);
    else if (s->state == SSTV_FIND)
        snprintf(t, sizeof t, "Looking for the lines: they are found after a few sync pulses.");
    else
        snprintf(t, sizeof t, "Waiting for a picture: it begins by itself with its header.\n\nIs one being sent already? "
                 "BY HAND draws it from the middle.%s", f);
    set_text(V.hint, t);
    show(V.hint, !s->pictures);
}

static void rx_update(void) {
    char t[72];
    sstvrx_status s;
    sstvrx_get(&s);
    picture(&s);
    hint(&s);
    bool now = s.state == SSTV_PICTURE, any = s.pictures > 0;
    al_set(&V.mode, s.id >= 0 ? sstv_get(s.id)->name : "SSTV");
    set_color(V.mode.o, now ? COL(K_CYAN) : any ? COL(K_TEXT) : COL(K_FAINT));
    if (now)
        snprintf(t, sizeof t, "line %d of %d%s", s.line, s.lines, s.by_hand ? ", by hand" : "");
    else if (pics_busy())
        snprintf(t, sizeof t, "keeping it: %d %%", pics_done_pct());
    else if (s.other)
        snprintf(t, sizeof t, "%s came: not in this radio", s.other);
    else if (any && s.state != SSTV_FIND && s.line < s.lines)
        snprintf(t, sizeof t, "%s in line %d", sstvrx_state_name(&s), s.line);
    else
        snprintf(t, sizeof t, "%s", sstvrx_state_name(&s));
    if (!now && any && sstv_kept()) {
        size_t n = strlen(t);
        snprintf(t + n, sizeof t - n, ", in place %d", g_pic.kept + 1);
    }
    al_set(&V.text, t);
    if (now)
        snprintf(t, sizeof t, "%d:%02d", s.left_s / 60, s.left_s % 60);
    al_set(&V.left, now ? t : "");
    int w = any && s.lines ? RP_W * s.line / s.lines : 0;
    if (lv_obj_get_width(V.bar) != w)
        lv_obj_set_width(V.bar, w);
    int off = (int)lroundf(s.off_hz), ppm = (int)lroundf(s.ppm);
    snprintf(t, sizeof t, "%s%d Hz", off < 0 ? "\xe2\x88\x92" : off ? "+" : "", abs(off));
    al_set(&V.off, now ? t : "\xe2\x80\x93");
    snprintf(t, sizeof t, "%s%d ppm", ppm < 0 ? "\xe2\x88\x92" : ppm ? "+" : "", abs(ppm));
    al_set(&V.ppm, any && s.line > 8 ? t : "\xe2\x80\x93");
    snprintf(t, sizeof t, "%d dB", (int)lroundf(s.snr_db));
    al_set(&V.snr, now || s.state == SSTV_DONE ? t : "\xe2\x80\x93");   // a broken-off one ended in noise
    spectrum();
    gk_smeter_update();

    const osw_radio *r = gk_radio();
    const osw_band *bd = bands_get(gk_band_now());
    if (bd && bd->sstv_hz)
        snprintf(t, sizeof t, "%lu.%03lu", (unsigned long)(bd->sstv_hz / 1000000u),
                 (unsigned long)(bd->sstv_hz / 1000u % 1000u));
    else
        snprintf(t, sizeof t, "\xe2\x80\x93");
    al_set(&V.tune, t);
    bool there = bd && bd->sstv_hz == r->vfo[r->cur] && (r->mode == (bd->usb ? MODE_USB : MODE_LSB));
    set_color(V.tune.o, there ? COL(K_CYAN) : COL(K_TEXT));
    al_set(&V.hand, now || s.state == SSTV_FIND ? "STOP" : "BY HAND");
}

static void rx_status(out_t *o) {
    sstvrx_status s;
    sstvrx_get(&s);
    out_str(o, "state", sstvrx_state_name(&s));
    out_str(o, "mode", V.mode.text);
    out_str(o, "text", V.text.text);
    out_int(o, "line", s.line);
    out_str(o, "left", V.left.text);
    out_str(o, "off", V.off.text);
    out_str(o, "signal", V.snr.text);
    out_str(o, "tune", V.tune.text);
    out_str(o, "hand", V.hand.text);
    if (!lv_obj_is_hidden(V.hint))
        out_str(o, "hint", lv_label_get_text(V.hint));
}

static const sstv_part_view k_rx = {"receive", rx_build, rx_update, rx_status};
static const sstv_part_view *const k_view[] = {&k_rx, &sstv_v_paint, &sstv_v_pics, &sstv_v_one, &sstv_v_send};

// ---------------------------------------------------------------- the frame
static void view(sstv_view v) {
    if (S.view == VIEW_PAINT)
        gk_sheet_close();   // the keyboard of its texts
    lv_obj_clean(S.over);
    lv_obj_clean(S.right);
    memset(&S.u, 0, sizeof S.u);
    S.view = (uint8_t)v;
    S.want = -1;
    sstv_canvas(v == VIEW_PICS ? NULL : v == VIEW_ONE ? pics_pixels(S.place) : gk_pool);
    k_view[v]->build();
}

void sstv_show(sstv_view v) {
    S.want = (int8_t)v;
}

static void on_area(lv_event_t *e) {
    lv_event_code_t c = lv_event_get_code(e);
    lv_point_t p;
    if (S.view != VIEW_PAINT)
        return;
    lv_indev_get_point(lv_indev_active(), &p);
    sstv_paint_touch(p.x, p.y - PIC_Y, c == LV_EVENT_PRESSED ? 0 : c == LV_EVENT_PRESSING ? 1 : 2);
}

static void build(lv_obj_t *scr) {
    memset(&S, 0, sizeof S);
    S.tx_shown = -1;
    S.mine = -1;
    S.colour = S.ink = 4;   // red
    S.width = 1;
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

    S.area = box(scr, 0, PIC_Y, SSTV_W, PIC_H, lv_color_black(), 0);   // clips the last lines
    lv_obj_set_clickable(S.area, true);
    static const lv_event_code_t k_ev[] = {LV_EVENT_PRESSED, LV_EVENT_PRESSING, LV_EVENT_RELEASED, LV_EVENT_PRESS_LOST};
    for (unsigned i = 0; i < sizeof k_ev / sizeof k_ev[0]; i++)
        lv_obj_add_event_cb(S.area, on_area, k_ev[i], NULL);
    S.cv = lv_canvas_create(S.area);
    lv_obj_set_pos(S.cv, 0, 0);
    S.over = box(S.area, 0, 0, SSTV_W, PIC_H, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(S.over, LV_OPA_TRANSP, 0);
    box(scr, SSTV_W, PIC_Y, 1, PIC_H, COL(K_BORDER), 0);
    S.right = box(scr, 0, 0, W, KEYS_Y, lv_color_black(), 0);   // so its pieces lie at the screen's coordinates
    lv_obj_set_style_bg_opa(S.right, LV_OPA_TRANSP, 0);

    static const char *const names[NKEYS] = {"RECEIVE", "PAINT", "PICTURES", "SEND", "MODE", "MENU"};
    gk_keys_build(scr, &S.k, NKEYS, KEYS_Y, names);
    gk_keys_value(&S.k, 5, "\xe2\x89\xa1");
    receive();
    view(VIEW_RX);
}

static bool ready(void) {   // another screen is wanted, and the memory is its own: a painting goes into the draft first
    if (sstvtx_busy()) {
        sstvtx_stop("another screen was opened");
        return false;
    }
    if (S.painting)
        put_down(GO_LEAVE);
    if (S.waits || (pics_busy() && tx_active()))
        gk_toast("The picture is not in the flash yet: the screen changes after the transmission.");
    return !S.painting && S.go == GO_NONE && !pics_busy();
}

static void leave(void) {
    sstvrx_stop();
    pics_none(NULL);
}

static void key(int i) {
    switch (i) {
    case 0:
        if (sstvtx_busy()) {
            sstvtx_stop(k_stop);
            S.back = GO_RX;
        } else if (S.painting) {
            put_down(GO_RX);
        } else if (S.view != VIEW_RX) {
            sstv_show(VIEW_RX);
        } else {
            gk_toast("The receiver takes pictures by itself while this screen is shown.");
        }
        break;
    case 1:
        if (S.view == VIEW_ONE)
            sstv_paint_on(PAINT_ON_PLACE, S.place);
        else if (on_air())
            break;
        else if ((S.view == VIEW_PICS || S.view == VIEW_SEND) && S.painting)
            sstv_show(VIEW_PAINT);
        else
            sstv_paint_sheet();
        break;
    case 2:
        sstv_show(VIEW_PICS);
        break;
    case 3:
        send_key();
        break;
    case 4:
        gk_sheet_toggle(&k_mode);
        break;
    default:
        gk_sheet_toggle(&gk_menu_sheet);
        break;
    }
}

static void frame(void) {   // the status line
    char t[32];
    const osw_radio *r = gk_radio();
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
}

static void key_texts(void) {
    char t[24];
    sstvrx_status s;
    sstvrx_get(&s);
    if (S.painting)
        snprintf(t, sizeof t, "stopped");
    else if (s.state == SSTV_PICTURE)
        snprintf(t, sizeof t, "%d / %d", s.line, s.lines);
    else
        snprintf(t, sizeof t, "%s", s.state == SSTV_FIND ? "by hand" : "waiting");
    gk_keys_value(&S.k, 0, t);
    gk_keys_value(&S.k, 1, S.painting || sstv_drafted() ? "under way" : "\xe2\x80\x93");
    int n = 0;
    for (int k = 0; k < PICS_N; k++)
        n += pics_get(k) != NULL;
    snprintf(t, sizeof t, "%d of %d", n, PICS_N);
    gk_keys_value(&S.k, 2, t);
    sstvtx_status tx;
    sstvtx_get(&tx);
    if (tx.busy)
        snprintf(t, sizeof t, "stop %d:%02d", tx.left_s / 60, tx.left_s % 60);
    else if (S.view == VIEW_SEND)
        snprintf(t, sizeof t, "start");
    else
        snprintf(t, sizeof t, "%.*f W", sstvtx_w() < 9.95f ? 1 : 0, (double)sstvtx_w());
    gk_keys_value(&S.k, 3, t);
    gk_keys_value(&S.k, 4, sstv_get(g_app.set.sstv_mode) ? sstv_get(g_app.set.sstv_mode)->name : "\xe2\x80\x93");
    gk_keys_style(&S.k, 0, S.view == VIEW_RX ? KEY_ON : KEY_PLAIN);
    gk_keys_style(&S.k, 1, S.view == VIEW_PAINT ? KEY_ON : KEY_PLAIN);
    gk_keys_style(&S.k, 2, S.view == VIEW_PICS || S.view == VIEW_ONE ? KEY_ON : KEY_PLAIN);
    gk_keys_style(&S.k, 3, tx.busy ? KEY_TX : S.view == VIEW_SEND ? KEY_ON : KEY_PLAIN);
}

static void update(void) {
    frame();
    if (S.painting) {   // after an undo it is drawn again, a stretch at a time, and shown once it is whole
        int x0, y0, x1, y1;
        paint_poll(&S.p, 100);
        if (!paint_busy(&S.p) && paint_area(&S.p, &x0, &y0, &x1, &y1))
            sstv_area(x0, y0, x1, y1);
    }
    go_on();
    followed();
    if (S.want >= 0)
        view((sstv_view)S.want);
    k_view[S.view]->update();
    key_texts();
}

static void status(out_t *o) {
    out_str(o, "view", k_view[S.view]->name);
    k_view[S.view]->status(o);
}

const gk_screen scr_sstv = {"sstv", build, update, key, status, leave, ready};
