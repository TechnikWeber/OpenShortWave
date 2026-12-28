// The settings screen (MENU, Settings; gui screen settings): the settings of the console's set as a list, each with
// its value, and the help of the chosen one under it. A tap or the arrows choose a setting, − and + change it by its
// unit (as set does, at once), SAVE writes the settings to the flash (the memory channels with them), BACK goes back.
// The callsign and the locator are text: the console's set callsign and set locator change them.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "cmds.h"
#include "gui_kit.h"

#define LIST_Y 46
#define ROW_H 17
#define ROWS 11

typedef struct {
    gk_status st;
    gk_keys k;
    alabel stored;
    lv_obj_t *row[ROWS], *name[ROWS];
    alabel val[ROWS];
    lv_obj_t *help;
    int sel, top;     // the setting chosen, the first one shown
    bool changed;     // since the screen was opened or saved
    int shown_top;    // -1: not drawn yet
} set_screen;
GK_STATE(set_screen, E);
#define E (*E_)

static void draw(void) {
    int n = set_field_count();
    if (E.sel < E.top)
        E.top = E.sel;
    if (E.sel >= E.top + ROWS)
        E.top = E.sel - ROWS + 1;
    char t[48];
    for (int r = 0; r < ROWS; r++) {
        int i = E.top + r;
        bool on = i < n;
        show(E.row[r], on);
        if (!on)
            continue;
        bool sel = i == E.sel;
        lv_obj_set_style_bg_opa(E.row[r], sel ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        set_text(E.name[r], set_field_name(i));
        set_color(E.name[r], sel ? COL(K_CYAN) : COL(K_TEXT));
        set_field_text(i, t, sizeof t);
        al_set(&E.val[r], t);
        set_color(E.val[r].o, set_field_numeric(i) ? COL(K_TEXT) : COL(K_DIM));
    }
    char h[160];
    snprintf(h, sizeof h, "%s: %s%s", set_field_name(E.sel), set_field_help(E.sel),
             set_field_numeric(E.sel) ? "" : "  \xc2\xb7  the console's set changes it");
    set_text(E.help, h);
    al_set(&E.stored, E.changed ? "changed: SAVE keeps it" : g_app.set_loaded == STORE_LOADED ? "saved" : "defaults");
    set_color(E.stored.o, E.changed ? COL(K_AMBER) : COL(K_DIM));
    E.shown_top = E.top;
}

static void on_row(lv_event_t *e) {
    int i = E.top + event_ud(e);
    if (i < set_field_count()) {
        E.sel = i;
        draw();
    }
}

static void key(int i) {
    int n = set_field_count();
    switch (i) {
    case 0:
        E.sel = (E.sel + n - 1) % n;
        break;
    case 1:
        E.sel = (E.sel + 1) % n;
        break;
    case 2:
    case 3:
        if (set_field_step(E.sel, i == 2 ? -1 : 1))
            E.changed = true;
        else if (!set_field_numeric(E.sel))
            gk_toast("Text: the console's set changes it.");
        break;
    case 4: {
        const char *why = set_save_now();
        static char t[64];
        if (why) {
            snprintf(t, sizeof t, "Not saved: %s.", why);
        } else {
            E.changed = false;
            snprintf(t, sizeof t, "The settings are saved.");
        }
        gk_toast(t);
        break;
    }
    default:
        gk_show(gk_previous() == SCR_SET ? SCR_RX : gk_previous());
        return;
    }
    draw();
}

static void build(lv_obj_t *scr) {
    memset(&E, 0, sizeof E);
    E.shown_top = -1;
    gk_status_build(scr, &E.st, false);
    lv_obj_t *l;
    pill(E.st.left, COL(K_CYAN), &l);
    lv_label_set_text(l, "SETTINGS");
    l = bar_text(E.st.left, &osw_font_sans_11, COL(K_DIM), 9);
    lv_label_set_text(l, "as the console's set");
    al_fixed(scr, &osw_font_sans_bold_14, COL(K_TEXT), 10, 34, 'l', 'm', "Settings");
    al_init(&E.stored, scr, &osw_font_sans_10, COL(K_DIM), W - 10, 34, 'r', 'm', "");
    for (int r = 0; r < ROWS; r++) {
        int y = LIST_Y + r * ROW_H;
        E.row[r] = box(scr, 6, y, W - 12, ROW_H - 1, COL(K_ON_BG), 4);
        lv_obj_set_clickable(E.row[r], true);
        lv_obj_add_event_cb(E.row[r], on_row, LV_EVENT_CLICKED, (void *)(intptr_t)r);
        E.name[r] = label(E.row[r], &osw_font_sans_11, COL(K_TEXT));
        lv_obj_set_pos(E.name[r], 8, 1);
        lv_obj_set_clickable(E.name[r], false);   // the row takes the tap
        al_init(&E.val[r], E.row[r], &osw_font_sans_bold_11, COL(K_TEXT), W - 12 - 8, (ROW_H - 1) / 2, 'r', 'm', "");
        lv_obj_set_clickable(E.val[r].o, false);
    }
    E.help = label(scr, &osw_font_sans_10, COL(K_DIM));
    lv_obj_set_width(E.help, W - 20);
    lv_label_set_long_mode(E.help, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(E.help, 10, LIST_Y + ROWS * ROW_H + 4);
    static const char *const names[NKEYS] = {"\xe2\x96\xb2", "\xe2\x96\xbc", "\xe2\x88\x92", "+", "SAVE", "BACK"};
    gk_keys_build(scr, &E.k, NKEYS, KEYS_Y, names);
    static const char *const vals[NKEYS] = {"setting", "setting", "less", "more", "to flash", ""};
    for (int i = 0; i < NKEYS; i++)
        gk_keys_value(&E.k, i, vals[i]);
    gk_keys_style(&E.k, 4, KEY_ON);
    draw();
}

static void update(void) {
    char t[48];
    for (int r = 0; r < ROWS && E.top + r < set_field_count(); r++) {   // the console may change them too
        set_field_text(E.top + r, t, sizeof t);
        al_set(&E.val[r], t);
    }
    gk_status_update(&E.st);
}

static void status(out_t *o) {
    char t[48];
    set_field_text(E.sel, t, sizeof t);
    out_str(o, "setting", set_field_name(E.sel));
    out_str(o, "value", t);
    out_bool(o, "changed", E.changed);
}

const gk_screen scr_set = {"settings", build, update, key, status, NULL, NULL};
