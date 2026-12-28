// The SSTV screen's kept pictures: the grid of the eight places and the painting under way, each at 100 x 80 pixels
// straight from the flash, and one of them at its full size with its date, frequency and mode, its mark and DELETE.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "hal.h"
#include "sstv_ui.h"

#define TH_W 100                 // a thumbnail: 80/256 of the picture
#define TH_H 80
#define SEQ_MEMORY 0xFFFFFFFFu   // the cell shows the painting in memory

// ---------------------------------------------------------------- the grid
#define V S.u.pics

static void on_cell(lv_event_t *e) {
    int k = event_ud(e);
    if (k == PICS_DRAFT) {
        if (S.painting || sstv_drafted())
            sstv_paint_on(PAINT_ON_PLACE, PICS_DRAFT);
    } else if (pics_get(k)) {
        S.place = (int8_t)k;
        sstv_show(VIEW_ONE);
    }
}

static void on_keep(lv_event_t *e) {
    (void)e;
    sstv_keep();
}

static void on_itself(lv_event_t *e) {
    (void)e;
    g_app.set.sstv_keep = !g_app.set.sstv_keep;
}

static void cell(int k, uint32_t seq, int mark) {   // drawn anew
    lv_obj_t *c = V.cell[k];
    lv_obj_clean(c);
    char t[24];
    if (seq) {
        lv_obj_t *cv = lv_canvas_create(c);
        const uint16_t *px = seq == SEQ_MEMORY ? gk_pool : pics_pixels(k);
        lv_canvas_set_buffer(cv, (void *)(uintptr_t)px, SSTV_W, SSTV_H, LV_COLOR_FORMAT_RGB565);
        lv_image_set_antialias(cv, false);
        lv_image_set_pivot(cv, 0, 0);
        lv_image_set_scale(cv, 256 * TH_W / SSTV_W);
        lv_obj_set_pos(cv, 0, 0);
    }
    snprintf(t, sizeof t, "%d", k + 1);
    if (k == PICS_DRAFT) {
        if (seq)
            box(c, 0, TH_H - 16, TH_W, 16, COL(K_BG), 0);
        al_fixed(c, &osw_font_sans_10, seq ? COL(K_TEXT) : COL(K_FAINT), TH_W / 2, seq ? TH_H - 8 : TH_H / 2, 'm', 'm',
                 seq ? "my painting" : "no painting");
    } else if (mark == 2) {
        al_fixed(c, &osw_font_sans_10, COL(K_AMBER), TH_W / 2, TH_H / 2, 'm', 'm', "being written");
    } else if (seq) {   // its number in the corner, amber with a mark
        box(c, 0, 0, 16, 15, COL(K_BG), 0);
        al_fixed(c, &osw_font_sans_bold_10, mark ? COL(K_AMBER) : COL(K_TEXT), 8, 7, 'm', 'm', t);
    } else {
        al_fixed(c, &osw_font_sans_bold_15, COL(K_FAINT), TH_W / 2, TH_H / 2, 'm', 'm', t);
    }
}

static void grid_build(void) {
    for (int k = 0; k < HAL_PICS_N; k++) {
        V.cell[k] = box(S.over, 5 + k % 3 * 105, 3 + k / 3 * 83, TH_W, TH_H, COL(K_PANEL), 0);
        lv_obj_set_clickable(V.cell[k], true);
        lv_obj_add_event_cb(V.cell[k], on_cell, LV_EVENT_CLICKED, (void *)(intptr_t)k);
        V.mark[k] = -1;
    }
    al_fixed(S.right, &osw_font_sans_bold_15, COL(K_TEXT), RP_X, 34, 'l', 'm', "PICTURES");
    al_init(&V.count, S.right, &osw_font_sans_bold_11, COL(K_CYAN), RP_X + RP_W, 35, 'r', 'm', "");
    al_fixed(S.right, &osw_font_sans_10, COL(K_DIM), RP_X, 52, 'l', 'm', "tap one to see it whole");
    box(S.right, RP_X, 68, RP_W, 1, COL(K_BORDER), 0);
    al_fixed(S.right, &osw_font_sans_10, COL(K_DIM), RP_X, 82, 'l', 'm', "in the memory now");
    al_init(&V.what, S.right, &osw_font_sans_bold_11, COL(K_TEXT), RP_X, 99, 'l', 'm', "");
    al_init(&V.state, S.right, &osw_font_sans_10, COL(K_DIM), RP_X, 115, 'l', 'm', "");
    sstv_button(RP_X, 126, RP_W, on_keep, 0, &V.keep, "KEEP IT");
    box(S.right, RP_X, 170, RP_W, 1, COL(K_BORDER), 0);
    al_fixed(S.right, &osw_font_sans_10, COL(K_DIM), RP_X, 184, 'l', 'm', "every received picture is");
    V.itself = sstv_button(RP_X, 194, RP_W, on_itself, 0, &V.by_itself, "");
    V.itself_on = -1;
    al_fixed(S.right, &osw_font_sans_9, COL(K_DIM), RP_X, 236, 'l', 'm', "Without room, the oldest one");
    al_fixed(S.right, &osw_font_sans_9, COL(K_DIM), RP_X, 249, 'l', 'm', "without a mark goes.");
}

static void grid_cells(void) {
    int n = 0;
    for (int k = 0; k < HAL_PICS_N; k++) {
        uint32_t seq = pics_seq(k);
        int mark = k < PICS_N && pics_marked(k);
        n += k < PICS_N && seq;
        if (k == PICS_DRAFT)
            seq = S.painting ? SEQ_MEMORY : sstv_drafted() ? seq : 0;
        else if (pics_writing(k))
            mark = 2;
        if (V.seq[k] == seq && V.mark[k] == mark)
            continue;
        cell(k, seq, mark);
        V.seq[k] = seq;
        V.mark[k] = (int8_t)mark;
    }
    char t[24];
    snprintf(t, sizeof t, "%d of %d", n, PICS_N);
    al_set(&V.count, t);
}

static void grid_update(void) {
    char t[64], tm[24];
    uint32_t now = hal_ms();
    if (now - V.t >= 100u || V.mark[0] < 0) {
        V.t = now;
        grid_cells();
    }
    const pics_info *i = &g_pic.i;
    const sstv_mode *m = sstv_get(i->mode);
    sstv_time(tm, sizeof tm, i->utc_ms);
    bool any = i->kind != PICS_NONE;
    if (S.painting)
        snprintf(t, sizeof t, "my painting");
    else if (any)
        snprintf(t, sizeof t, "%s", m ? m->name : "a picture");
    else
        snprintf(t, sizeof t, "no picture");
    al_set(&V.what, t);
    bool coming = !S.painting && any && i->lines == 0;   // its lines are counted when it ends
    if (pics_busy())
        snprintf(t, sizeof t, "writing it down: %d %%", pics_done_pct());
    else if (coming)
        snprintf(t, sizeof t, "being received");
    else if (sstv_kept())
        snprintf(t, sizeof t, "in place %d", g_pic.kept + 1);
    else
        snprintf(t, sizeof t, "%s", any ? "in no place" : "");
    al_set(&V.state, t);
    set_color(V.keep.o, any && !coming && !sstv_kept() && !pics_busy() ? COL(K_TEXT) : COL(K_FAINT));
    bool on = g_app.set.sstv_keep;
    al_set(&V.by_itself, on ? "KEPT BY ITSELF" : "KEPT BY HAND");
    if (V.itself_on != (int8_t)on) {
        V.itself_on = (int8_t)on;
        lv_obj_set_style_bg_color(V.itself, on ? COL(K_ON_BG) : COL(K_PANEL2), 0);
        outline(V.itself, on ? COL(K_CYAN) : COL(K_BORDER), 1);
        set_color(V.by_itself.o, on ? COL(K_CYAN) : COL(K_TEXT));
    }
}

static void grid_status(out_t *o) {
    out_str(o, "count", V.count.text);
    out_str(o, "what", V.what.text);
    out_str(o, "text", V.state.text);
    out_str(o, "received", V.by_itself.text);
}

const sstv_part_view sstv_v_pics = {"pictures", grid_build, grid_update, grid_status};
#undef V

// ---------------------------------------------------------------- one of them
#define V S.u.one

static void on_mark(lv_event_t *e) {
    (void)e;
    const char *why = pics_mark(S.place, !pics_marked(S.place));
    if (why) {
        char t[80];
        snprintf(t, sizeof t, "Not changed: %s.", why);
        gk_toast(t);
    }
}

static void on_delete(lv_event_t *e) {
    (void)e;
    if (S.painting && S.p.on == PAINT_ON_PLACE && S.p.place == S.place) {
        gk_toast("Your painting lies on this picture.");
        return;
    }
    if (!V.sure_ms) {
        V.sure_ms = hal_ms() + 3000u;
        V.sure_ms += V.sure_ms == 0;
        return;
    }
    V.sure_ms = 0;
    const char *why = pics_delete(S.place);
    if (why) {
        char t[80];
        snprintf(t, sizeof t, "Not deleted: %s.", why);
        gk_toast(t);
    }
}

static void on_step(lv_event_t *e) {   // to the next one, or the one before
    int d = event_ud(e), k = S.place;
    do
        k = (k + d + PICS_N) % PICS_N;
    while (k != S.place && !pics_get(k));
    S.place = (int8_t)k;
    sstv_show(VIEW_ONE);
}

static void one_build(void) {
    char t[32];
    const pics_info *i = pics_get(S.place);
    V.seq = pics_seq(S.place);
    V.marked = V.sure = -1;
    snprintf(t, sizeof t, "PICTURE %d", S.place + 1);
    al_fixed(S.right, &osw_font_sans_bold_15, COL(K_TEXT), RP_X, 34, 'l', 'm', t);
    al_init(&V.mark, S.right, &osw_font_sans_bold_10, COL(K_AMBER), RP_X + RP_W, 35, 'r', 'm', "");
    if (i) {
        static const char *const k_kind[] = {"", "received", "painted", "from the PC"};
        const sstv_mode *m = sstv_get(i->mode);
        alabel a;
        sstv_time(t, sizeof t, i->utc_ms);
        sstv_row(58, i->kind < 4 ? k_kind[i->kind] : "", &a);
        al_set(&a, t);
        sstv_row(74, "mode", &a);
        al_set(&a, m ? m->name : "\xe2\x80\x93");
        if (i->kind == PICS_RX) {
            snprintf(t, sizeof t, "%lu.%03lu MHz", (unsigned long)(i->dial_hz / 1000000u),
                     (unsigned long)(i->dial_hz / 1000u % 1000u));
            sstv_row(90, "on", &a);
            al_set(&a, t);
            snprintf(t, sizeof t, "%d dB", i->snr_db);
            sstv_row(106, "signal", &a);
            al_set(&a, t);
            snprintf(t, sizeof t, "%d of %d", i->lines, m ? m->lines : SSTV_H);
            sstv_row(122, "lines", &a);
            al_set(&a, t);
        }
    }
    sstv_button(RP_X, 142, 72, on_mark, 0, &V.b[0], "");
    sstv_button(RP_X + 78, 142, 72, on_delete, 0, &V.b[1], "");
    alabel a;
    sstv_button(RP_X, 178, 72, on_step, -1, &a, "\xe2\x97\x82");
    sstv_button(RP_X + 78, 178, 72, on_step, 1, &a, "\xe2\x96\xb8");
    al_fixed(S.right, &osw_font_sans_9, COL(K_DIM), RP_X, 224, 'l', 'm', "PAINT paints on a copy of it.");
    al_fixed(S.right, &osw_font_sans_9, COL(K_DIM), RP_X, 237, 'l', 'm', "A marked one is never");
    al_fixed(S.right, &osw_font_sans_9, COL(K_DIM), RP_X, 250, 'l', 'm', "overwritten by itself.");
}

static void one_update(void) {
    if (pics_seq(S.place) != V.seq || !V.seq) {   // deleted, or another one took its place
        sstv_show(VIEW_PICS);
        return;
    }
    if (V.sure_ms && (int32_t)(hal_ms() - V.sure_ms) >= 0)
        V.sure_ms = 0;
    int marked = pics_marked(S.place), sure = V.sure_ms != 0;
    if (V.marked != marked) {
        V.marked = (int8_t)marked;
        al_set(&V.mark, marked ? "marked" : "");
        al_set(&V.b[0], marked ? "UNMARK" : "MARK");
    }
    if (V.sure != sure) {
        V.sure = (int8_t)sure;
        al_set(&V.b[1], sure ? "SURE?" : "DELETE");
        set_color(V.b[1].o, sure ? COL(K_RED) : COL(K_TEXT));
    }
}

static void one_status(out_t *o) {
    out_int(o, "n", S.place + 1);
    out_bool(o, "marked", V.marked == 1);
    out_str(o, "delete", V.b[1].text);
}

const sstv_part_view sstv_v_one = {"picture", one_build, one_update, one_status};
