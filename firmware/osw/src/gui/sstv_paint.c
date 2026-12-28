// The SSTV screen's painting view: the finger draws on the picture itself; on the right twelve colours, three widths and
// the eraser, UNDO, TEXT, KEEP and NEW. A text is typed on the keyboard of the CW screen, then it lies on the picture
// in a frame: the finger moves it, a colour or a width changes it, PUT makes it part of the picture. The painter itself
// is paint.c, what goes into the flash is scr_sstv.c.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "sstv_ui.h"

#define V S.u.pt
#define COL_Y 48                 // the colours: four in a row
#define COL_W 35
#define COL_H 27
#define WID_Y 142                // the widths and the eraser

static lv_color_t rgb(uint16_t c) {
    return lv_color_make((uint8_t)((c >> 11) * 255 / 31), (uint8_t)((c >> 5 & 63) * 255 / 63),
                         (uint8_t)((c & 31) * 255 / 31));
}

// ---------------------------------------------------------------- the finger
static bool blocked(void) {   // the picture must stay as it is until it is written
    return S.go != GO_NONE || pics_busy() || paint_busy(&S.p);
}

static void drawn(void) {
    int x0, y0, x1, y1;
    if (paint_area(&S.p, &x0, &y0, &x1, &y1))
        sstv_area(x0, y0, x1, y1);
}

static void down(int x, int y) {
    if (paint_down(&S.p, x, y, S.colour, S.width)) {
        g_pic.kept = -1;         // it is another one now
        return;
    }
    V.lift = true;
    if (paint_full(&S.p)) {
        S.go = GO_FULL;
        gk_toast("The list of the strokes is full: the painting is written down, then it goes on.");
    } else {
        gk_toast("The picture under the painting is gone: the eraser has nothing to bring back.");
    }
}

void sstv_paint_touch(int x, int y, int phase) {
    if (S.floats) {              // the finger moves the text, wherever it lies
        if (phase == 0 || !V.held) {
            V.gx = (int16_t)(x - S.tx);
            V.gy = (int16_t)(y - S.ty);
            V.held = true;
        }
        if (phase == 2) {
            V.held = false;
            return;
        }
        int w = paint_text_w(S.width, S.text), h = lv_font_get_line_height(paint_font(S.width));
        int nx = x - V.gx, ny = y - V.gy;
        nx = nx < 12 - w ? 12 - w : nx > SSTV_W - 12 ? SSTV_W - 12 : nx;   // some of it stays in the picture
        ny = ny < PAINT_HEAD - 4 ? PAINT_HEAD - 4 : ny > PIC_H - h / 2 ? PIC_H - h / 2 : ny;
        S.tx = (int16_t)nx;
        S.ty = (int16_t)ny;
        return;
    }
    if (phase == 0)
        V.lift = false;
    if (blocked()) {
        paint_up(&S.p);
        V.lift = true;
    }
    if (V.lift)
        return;
    bool in = x >= 0 && x < SSTV_W && y >= 0 && y < PIC_H;
    if (phase == 2 || !in) {     // a stroke that leaves the picture ends at its edge
        if (S.p.down) {
            if (!in)
                paint_move(&S.p, x, y);
            paint_up(&S.p);
        }
    } else if (S.p.down) {
        paint_move(&S.p, x, y);
        V.lift = paint_full(&S.p);
    } else {
        down(x, y);              // the finger comes, or comes back into the picture
    }
    drawn();
}

// ---------------------------------------------------------------- the text: its sheet
#define TX_N 40
static const char *const k_word[6] = {NULL, "CQ SSTV", "DE ", "595 ", "TNX ", "73"};   // the first one: the callsign

static void typed(void) {
    char t[PAINT_TEXT_MAX + 2];
    snprintf(t, sizeof t, "%.*s_", PAINT_TEXT_MAX, S.text);
    al_set(&V.typed, t);
}

static void add(const char *s) {
    size_t n = strlen(S.text), k = strlen(s);
    if (n + k > PAINT_TEXT_MAX)
        return;
    memcpy(&S.text[n], s, k + 1u);
}

static void on_letter(char c) {
    size_t n = strlen(S.text);
    char s[2] = {c, 0};
    if (c == '\x08' && n)
        S.text[n - 1u] = '\0';
    else if (c != '\x08')
        add(s);
    typed();
}

static int tx_count(void) {
    return TX_N;
}

static void tx_pick(int i) {     // 30 letters, 6 words, then 123, the space, CLEAR and OK
    if (i < 30) {
        gk_letters_type(&V.kb, i);
        return;
    }
    if (i < 36) {
        const char *w = k_word[i - 30];
        add(w ? w : g_app.set.callsign);
    } else if (i == 36) {
        gk_letters_123(&V.kb);
    } else if (i == 37) {
        add(" ");
    } else if (i == 38) {
        S.text[0] = '\0';
    } else {
        size_t n = strlen(S.text);
        while (n && S.text[n - 1u] == ' ')
            S.text[--n] = '\0';
        if (n && S.view == VIEW_PAINT) {
            S.floats = true;
            S.tx = (int16_t)((SSTV_W - paint_text_w(S.width, S.text)) / 2);
            S.ty = 110;
            if (S.colour < 0)
                S.colour = S.ink;
        }
        gk_sheet_close();
        return;
    }
    typed();
}

static void on_tx(lv_event_t *e) {
    gk_sheet_pick(event_ud(e));
}

static void tx_key(lv_obj_t *p, int x, int y, int w, int i, const char *t, bool strong) {
    lv_obj_t *b = button(p, x, y, w, 32, on_tx, i);
    lv_obj_t *l = label(b, &osw_font_sans_bold_12, strong ? COL(K_CYAN) : COL(K_TEXT));
    lv_label_set_text(l, t);
    lv_obj_center(l);
}

static int tx_build(lv_obj_t *p) {
    al_fixed(p, &osw_font_sans_bold_15, COL(K_TEXT), 16, 20, 'l', 'm', "Text");
    lv_obj_t *f = box(p, 66, 8, W - 82, 26, COL(K_BG), 5);
    outline(f, COL(K_BORDER), 1);
    al_init(&V.typed, f, &osw_font_sans_bold_12, COL(K_AMBER), 8, 12, 'l', 'm', "_");
    for (int i = 0; i < 6; i++)
        tx_key(p, 3 + i * 80, 41, 74, 30 + i, k_word[i] ? k_word[i] : g_app.set.callsign, false);
    gk_letters_build(p, &V.kb, 78, on_letter);
    tx_key(p, 3, 176, 74, 36, "123", false);
    tx_key(p, 83, 176, 194, 37, "SPACE", false);
    tx_key(p, 283, 176, 74, 38, "CLEAR", false);
    tx_key(p, 363, 176, 114, 39, "OK", true);
    typed();
    return 214;
}

static void tx_refresh(void) {
}

static const gk_sheet k_text = {"TEXT", tx_count, NULL, tx_pick, true, NULL, tx_build, tx_refresh};

// ---------------------------------------------------------------- the text on the picture
bool sstv_text_put(void) {
    if (blocked())
        return false;
    if (!paint_text(&S.p, S.tx, S.ty, S.colour, S.width, S.text)) {
        S.go = GO_FULL;
        return false;
    }
    S.floats = false;
    S.text[0] = '\0';
    g_pic.kept = -1;
    drawn();
    return true;
}

static void text_float(void) {   // its frame, as it is now
    if (V.text && (!S.floats || V.text_c != S.colour || V.text_w != S.width)) {
        lv_obj_delete(V.text);
        V.text = NULL;
    }
    if (!S.floats)
        return;
    if (!V.text) {
        const lv_font_t *f = paint_font(S.width);
        uint16_t c = paint_colour(S.colour);
        V.text = box(S.over, 0, 0, paint_text_w(S.width, S.text) + 6, lv_font_get_line_height(f) + 4,
                     rgb(paint_edge(c)), 2);
        lv_obj_set_style_bg_opa(V.text, LV_OPA_50, 0);
        outline(V.text, COL(K_AMBER), 1);
        lv_obj_t *l = label(V.text, f, rgb(c));
        lv_label_set_text(l, S.text);
        lv_obj_set_pos(l, 2, 1);   // inside the frame's line: 3 and 2 from its corner
        V.text_c = S.colour;
        V.text_w = S.width;
    }
    if (lv_obj_get_x(V.text) != S.tx - 3 || lv_obj_get_y(V.text) != S.ty - 2)
        lv_obj_set_pos(V.text, S.tx - 3, S.ty - 2);
}

// ---------------------------------------------------------------- the view
static void on_colour(lv_event_t *e) {
    S.colour = S.ink = (int8_t)event_ud(e);
}

static void on_width(lv_event_t *e) {
    int i = event_ud(e);
    if (i < PAINT_WIDTHS)
        S.width = (int8_t)i;
    else if (!S.floats)
        S.colour = S.colour < 0 ? S.ink : -1;
}

static void on_button(lv_event_t *e) {
    switch (event_ud(e)) {
    case 0:   // UNDO, or PUT
        if (S.floats) {
            sstv_text_put();
        } else if (S.go == GO_NONE && !pics_busy()) {   // also while the last one is still being drawn
            if (paint_undo(&S.p)) {
                g_pic.kept = -1;
                if (!S.p.count && S.mine < 0)
                    S.p.changed = false;   // as it began
            } else {
                gk_toast(paint_base_ok(&S.p) ? "There is nothing to undo."
                                             : "The picture under the painting is gone: no UNDO any more.");
            }
        }
        break;
    case 1:   // TEXT, or DROP
        if (S.floats)
            S.floats = false;
        else
            gk_sheet_open(&k_text);
        break;
    case 2:
        sstv_keep();
        break;
    default:
        sstv_paint_sheet();
        break;
    }
}

static void on_what(char *t, size_t n) {   // what it lies on
    const paint *p = &S.p;
    const pics_info *d = pics_get(PICS_DRAFT);
    if (p->on == PAINT_ON_CARD)
        snprintf(t, n, "on the test card");
    else if (p->on == PAINT_ON_COLOUR)
        snprintf(t, n, "%s", p->colour == 0xFFFF ? "on white" : p->colour ? "on a colour" : "on black");
    else if (p->place != PICS_DRAFT)
        snprintf(t, n, "on picture %d", p->place + 1);
    else
        snprintf(t, n, "%s", d && d->kind == PICS_RX ? "on the received one" : "going on");
}

static void build(void) {
    char t[32];
    al_fixed(S.right, &osw_font_sans_bold_15, COL(K_TEXT), RP_X, 34, 'l', 'm', "PAINT");
    on_what(t, sizeof t);
    al_init(&V.on, S.right, &osw_font_sans_10, COL(K_DIM), RP_X + RP_W, 35, 'r', 'm', t);
    for (int i = 0; i < PAINT_COLOURS; i++) {
        lv_obj_t *b = button(S.right, RP_X + i % 4 * (COL_W + 3), COL_Y + i / 4 * (COL_H + 3), COL_W, COL_H, on_colour,
                             i);
        lv_obj_set_style_bg_color(b, rgb(paint_colour(i)), 0);
        lv_obj_set_style_bg_color(b, rgb(paint_colour(i)), LV_STATE_PRESSED);
        lv_obj_set_style_radius(b, 5, 0);
        lv_obj_set_style_outline_color(b, COL(K_TEXT), 0);
        lv_obj_set_style_outline_opa(b, LV_OPA_COVER, 0);
        lv_obj_set_style_outline_pad(b, 1, 0);
        V.colour[i] = b;
    }
    for (int i = 0; i <= PAINT_WIDTHS; i++) {
        lv_obj_t *b = button(S.right, RP_X + i * (COL_W + 3), WID_Y, COL_W, 30, on_width, i);
        V.width[i] = b;
        if (i == PAINT_WIDTHS) {   // the eraser
            box(b, 9, 10, 8, 9, COL_(255, 136, 176), 2);
            box(b, 15, 10, 10, 9, lv_color_white(), 2);
            break;
        }
        int d = i ? i * 9 - 2 : 3;   // 3, 7 and 16 pixels, as the brush
        V.dot[i] = box(b, (COL_W - d) / 2 - 1, (30 - d) / 2 - 1, d, d, lv_color_white(), d);
    }
    V.colour_on = V.width_on = -100;
    static const char *const names[4] = {"UNDO", "TEXT", "KEEP", "NEW"};
    for (int i = 0; i < 4; i++)
        sstv_button(RP_X + i % 2 * 78, 178 + i / 2 * 34, 72, on_button, i, &V.b[i], names[i]);
    for (int i = 0; i < 2; i++)
        al_init(&V.note[i], S.right, &osw_font_sans_10, COL(K_DIM), RP_X, 252 + i * 13, 'l', 'm', "");
}

static void notes(void) {
    char t[64] = "";
    if (S.waits)
        snprintf(t, sizeof t, "waits: %s", S.waits);
    else if (pics_busy())
        snprintf(t, sizeof t, "writing it down: %d %%", pics_done_pct());
    else if (S.floats)
        snprintf(t, sizeof t, "the finger moves the text");
    else if (sstv_kept())
        snprintf(t, sizeof t, "kept in place %d", g_pic.kept + 1);
    else
        snprintf(t, sizeof t, "%s", S.p.changed || sstv_drafted() ? "not in a place yet" : "");
    al_set(&V.note[0], t);
    set_color(V.note[0].o, S.waits || pics_busy() ? COL(K_AMBER) : COL(K_DIM));
    bool call = g_app.set.callsign[0] && strcmp(g_app.set.callsign, "N0CALL");
    al_set(&V.note[1], !call                                ? "no callsign: set callsign"
                       : g_app.set.sstv_mode == SSTV_R36 ? "Robot 36: 240 lines are sent"
                                                         : "");
}

static void update(void) {
    char t[32];
    on_what(t, sizeof t);
    al_set(&V.on, t);
    if (V.colour_on != S.colour) {
        V.colour_on = S.colour;
        for (int i = 0; i < PAINT_COLOURS; i++)   // a white ring with a gap: seen around every colour
            lv_obj_set_style_outline_width(V.colour[i], i == S.colour ? 2 : 0, 0);
        for (int i = 0; i < PAINT_WIDTHS; i++)
            lv_obj_set_style_bg_color(V.dot[i], rgb(paint_colour(S.ink)), 0);
        V.width_on = -100;
    }
    if (V.width_on != S.width) {
        V.width_on = S.width;
        for (int i = 0; i <= PAINT_WIDTHS; i++) {
            bool on = i == S.width || (i == PAINT_WIDTHS && S.colour < 0);
            outline(V.width[i], on ? COL(K_CYAN) : COL(K_BORDER), on ? 2 : 1);
        }
    }
    text_float();
    al_set(&V.b[0], S.floats ? "PUT" : "UNDO");
    al_set(&V.b[1], S.floats ? "DROP" : "TEXT");
    set_color(V.b[0].o, S.floats ? COL(K_CYAN) : S.p.n ? COL(K_TEXT) : COL(K_FAINT));
    set_color(V.b[2].o, sstv_kept() ? COL(K_FAINT) : COL(K_TEXT));
    notes();
}

static void status(out_t *o) {
    out_str(o, "on", V.on.text);
    out_int(o, "colour", S.colour);
    out_int(o, "width", S.width);
    out_uint(o, "strokes", S.p.count);
    out_int(o, "list_pct", paint_used_pct(&S.p));
    out_bool(o, "changed", S.p.changed);
    out_int(o, "kept_in", sstv_kept() ? g_pic.kept + 1 : 0);
    out_str(o, "note", V.note[0].text);
    if (S.floats || gk_sheet_now() == &k_text) {
        out_str(o, "typed", S.text);
        out_bool(o, "floats", S.floats);
        out_int(o, "x", S.tx);
        out_int(o, "y", S.ty);
    }
}

const sstv_part_view sstv_v_paint = {"paint", build, update, status};
