// The self-test screen (docs/ui/screen6.png): the checks the radio runs when it starts (the console's post), each
// with its reading, and the guided steps after assembly that need a hand or a dummy load. REPEAT runs the checks
// again. The guided steps come with milestones M1 and M2; until then they say what they will measure.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "gui_kit.h"
#include "hal.h"

#define LIST_Y 56
#define ROW_H 17
#define COL_W 236

static const struct {
    const char *check, *name;
} k_names[] = {
    {"si5351", "Si5351"},         {"tca9555", "I/O expander"},     {"relays", "Relays"},
    {"ads1115", "ADC"},           {"supply", "Supply"},            {"venv_off", "Envelope off"},
    {"pa_temp", "PA temperature"}, {"codec", "Codec"},              {"touch_bridge", "Touch bridge"},
    {"core1", "Core 1"},          {"flash_layout", "Flash"},       {"chip_temp", "Chip temperature"},
};

static const struct {
    const char *name, *state;
    bool need;   // needs the owner (amber), else waits for its milestone
} k_steps[] = {
    {"Display, touch, knob and buttons", "with the display driver (M1)", false},
    {"Receivers 80, 40, 20 and 10 m: noise floor", "with the codec driver (M1)", false},
    {"Transmitter, 1 W into a dummy load", "needs your OK (M2)", true},
    {"Frequency calibration", "needs a reference station", true},
};

static struct {
    gk_status st;
    gk_keys k;
    alabel count;
    lv_obj_t *bar;
    lv_obj_t *icon[APP_POST_MAX], *name[APP_POST_MAX];
    alabel val[APP_POST_MAX];
    int slots;   // the rows made for checks
    int shown;   // checks drawn: -1 none yet
    uint32_t runs;
} S;

static const char *nice(const char *check) {
    for (unsigned i = 0; i < sizeof k_names / sizeof k_names[0]; i++)
        if (!strcmp(k_names[i].check, check))
            return k_names[i].name;
    return check;
}

static void show_checks(void) {
    const app_post_item *it;
    int n = app_post_items(&it), pass = 0, fail = 0, skip = 0;
    for (int i = 0; i < S.slots; i++) {
        bool on = i < n;
        show(S.icon[i], on);
        show(S.name[i], on);
        show(S.val[i].o, on);
        if (!on)
            continue;
        int r = it[i].result;
        pass += r > 0;
        fail += r == 0;
        skip += r < 0;
        lv_label_set_text(S.icon[i], r > 0 ? "\xe2\x9c\x93" : r == 0 ? "\xe2\x9c\x97" : "\xe2\x80\x93");
        set_color(S.icon[i], r > 0 ? COL(K_GREEN) : r == 0 ? COL(K_RED) : COL(K_FAINT));
        lv_label_set_text(S.name[i], nice(it[i].name));
        set_color(S.name[i], r < 0 ? COL(K_DIM) : COL(K_TEXT));
        al_set(&S.val[i], r < 0 ? "not on this board" : it[i].detail);
        set_color(S.val[i].o, r > 0 ? COL(K_DIM) : r == 0 ? COL(K_RED) : COL(K_FAINT));
    }
    char t[64];
    snprintf(t, sizeof t, "%d passed  \xc2\xb7  %d failed  \xc2\xb7  %d skipped", pass, fail, skip);
    al_set(&S.count, t);
    int done = pass + fail;
    lv_obj_set_width(S.bar, done ? (W - 20) * pass / done : 0);
    lv_obj_set_style_bg_color(S.bar, fail ? COL(K_AMBER) : COL(K_GREEN), 0);
    S.shown = n;
}

static void key(int i) {
    switch (i) {
    case 0:
        gk_toast("The guided transmit test comes with transmitting (M2).");
        break;
    case 1:
        gk_toast("The guided steps come with milestones M1 and M2.");
        break;
    case 2:
        g_app.post_fail = app_post(NULL);
        S.runs++;
        show_checks();
        break;
    case 3:
        gk_toast("On the PC: the console's post gives the full report.");
        break;
    case 4:
        gk_toast("Calibrating: the console's cal commands; a screen for them comes with version 1.0.");
        break;
    default:
        gk_show(SCR_RX);
        break;
    }
}

static void build(lv_obj_t *scr) {
    memset(&S, 0, sizeof S);
    S.shown = -1;
    gk_status_build(scr, &S.st, false);
    lv_obj_t *l;
    pill(S.st.left, COL(K_AMBER), &l);
    lv_label_set_text(l, "SERVICE");
    l = bar_text(S.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    lv_label_set_text(l, "self-test");
    l = bar_text(S.st.left, &osw_font_sans_11, COL(K_DIM), 9);
    lv_label_set_text(l, "firmware " OSW_FW_VERSION);

    al_fixed(scr, &osw_font_sans_bold_14, COL(K_TEXT), 10, 34, 'l', 'm', "Self-test");
    al_init(&S.count, scr, &osw_font_sans_10, COL(K_DIM), W - 10, 34, 'r', 'm', "");
    box(scr, 10, 45, W - 20, 4, COL(K_PANEL2), 2);
    S.bar = box(scr, 10, 45, 0, 4, COL(K_GREEN), 2);

    for (int i = 0; i < APP_POST_MAX; i++) {   // two columns
        int x = 4 + (i % 2) * (COL_W + 4), y = LIST_Y + (i / 2) * ROW_H;
        if (y + ROW_H > 168)
            break;
        S.slots = i + 1;
        S.icon[i] = label(scr, &osw_font_sans_bold_12, COL(K_GREEN));
        lv_obj_set_pos(S.icon[i], x + 4, y);
        S.name[i] = label(scr, &osw_font_sans_11, COL(K_TEXT));
        lv_obj_set_pos(S.name[i], x + 20, y + 1);
        al_init(&S.val[i], scr, &osw_font_sans_10, COL(K_DIM), x + COL_W - 6, y + 8, 'r', 'm', "");
    }
    al_fixed(scr, &osw_font_sans_bold_10, COL(K_DIM), 10, 176, 'l', 'm', "After assembly, guided");
    box(scr, 10, 184, W - 20, 1, COL(K_PANEL2), 0);
    for (unsigned i = 0; i < sizeof k_steps / sizeof k_steps[0]; i++) {
        int y = 188 + (int)i * ROW_H;
        al_fixed(scr, &osw_font_sans_bold_12, k_steps[i].need ? COL(K_AMBER) : COL(K_FAINT), 14, y + 8, 'm', 'm',
                 k_steps[i].need ? "!" : "\xe2\x80\x93");
        al_fixed(scr, &osw_font_sans_11, COL(K_DIM), 28, y + 8, 'l', 'm', k_steps[i].name);
        al_fixed(scr, &osw_font_sans_10, k_steps[i].need ? COL(K_AMBER) : COL(K_FAINT), W - 10, y + 8, 'r', 'm',
                 k_steps[i].state);
    }
    lv_obj_t *h = box(scr, 4, 259, W - 8, 12, COL(K_WARN_BG), 4);
    l = label(h, &osw_font_sans_bold_9, COL(K_WARN_TEXT));   // longer than an alabel holds
    lv_label_set_text(l, "REPEAT runs the checks again  \xc2\xb7  the console's post writes them for the PC");
    lv_obj_center(l);
    static const char *const names[NKEYS] = {"START", "SKIP", "REPEAT", "REPORT", "CALIB.", "BACK"};
    gk_keys_build(scr, &S.k, NKEYS, KEYS_Y, names);
    static const char *const vals[NKEYS] = {"TX test", "step", "checks", "\xe2\x86\x92 PC", "menu", ""};
    for (int i = 0; i < NKEYS; i++)
        gk_keys_value(&S.k, i, vals[i]);
    gk_keys_style(&S.k, 0, KEY_ON);
}

static void update(void) {
    const app_post_item *it;
    int n = app_post_items(&it);
    if (n != S.shown)
        show_checks();
    gk_status_update(&S.st);
}

static void status(out_t *o) {
    const app_post_item *it;
    int n = app_post_items(&it), fail = 0;
    for (int i = 0; i < n; i++)
        fail += it[i].result == 0;
    out_int(o, "checks", n);
    out_int(o, "failed", fail);
    out_uint(o, "runs", S.runs);
}

const gk_screen scr_test = {"selftest", build, update, key, status, NULL};
