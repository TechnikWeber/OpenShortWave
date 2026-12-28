// The guided touch calibration (MENU: Touch, CALIB. on the self-test screen, gui screen touchcal): four crosses near
// the corners, one after the other. The panel's mean raw reading of each tap and the place of its cross give the map
// by least squares (src/core/touchcal.c). A good map holds at once, so a tap shows where it lands; SAVE writes it
// with the calibration, REPEAT starts again, BACK goes back to the screen before. Leaving without SAVE, by BACK or
// by the menu, keeps the calibration as it was. The knob and the buttons work as everywhere (the knob's long push:
// the menu), so a panel that does not work cannot lock the radio.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui.h"
#include "gui_kit.h"
#include "touchcal.h"

#define NPTS 4
#define ARM 14          // the arms of the cross [px]
#define GOOD_PX 8.0f    // all taps within this of their crosses: calibrated

static const int16_t k_pts[NPTS][2] = {{40, 40}, {W - 40, 40}, {W - 40, H - 40}, {40, H - 40}};

typedef struct {
    gk_status st;
    gk_keys k;
    lv_obj_t *catcher;          // takes the taps everywhere but on the keys
    lv_obj_t *h, *v, *ring;     // the cross
    lv_obj_t *done[NPTS];       // a dot on each cross tapped
    lv_obj_t *dot;              // after the fit: where a tap lands
    alabel title, hint;
    int i;                      // the cross to tap; NPTS when all are tapped
    touchcal_pt p[NPTS];
    int32_t old[6];             // the calibration before, for BACK
    uint8_t old_valid;
    bool fitted, good, saved;
    float err;
} touchcal_screen;
GK_STATE(touchcal_screen, C);
#define C (*C_)

static lv_obj_t *dot(lv_obj_t *scr, lv_color_t c) {
    lv_obj_t *d = box(scr, 0, 0, 7, 7, c, 4);
    show(d, false);
    return d;
}

static void place_cross(int i) {
    int x = k_pts[i][0], y = k_pts[i][1];
    lv_obj_set_pos(C.h, x - ARM, y);
    lv_obj_set_pos(C.v, x, y - ARM);
    lv_obj_set_pos(C.ring, x - 5, y - 5);
    char t[64];
    snprintf(t, sizeof t, "point %d of %d  \xc2\xb7  the knob's long push opens the menu", i + 1, NPTS);
    al_set(&C.hint, t);
}

static void show_cross(bool on) {
    show(C.h, on);
    show(C.v, on);
    show(C.ring, on);
}

static void start(void) {
    C.i = 0;
    C.fitted = C.good = C.saved = false;
    for (int i = 0; i < NPTS; i++)
        show(C.done[i], false);
    show(C.dot, false);
    for (int i = 0; i < C.k.n; i++)
        show(C.k.key[i], false);
    lv_obj_set_height(C.catcher, H);
    set_color(C.title.o, COL(K_TEXT));
    al_set(&C.title, "Tap the centre of the cross");
    show_cross(true);
    place_cross(0);
}

static void finish(void) {
    show_cross(false);
    int32_t t[6];
    C.fitted = touchcal_fit(C.p, NPTS, t, &C.err);
    C.good = C.fitted && C.err <= GOOD_PX;
    char s[64];
    if (C.good) {
        memcpy(g_app.cal.touch, t, sizeof t);
        g_app.cal.touch_valid = 1;
        snprintf(s, sizeof s, "Calibrated: the taps lie within %.1f px of the crosses", (double)C.err);
        set_color(C.title.o, COL(K_GREEN));
        al_set(&C.title, s);
        al_set(&C.hint, "Tap anywhere: a dot shows where it lands. SAVE keeps it.");
    } else {
        if (C.fitted)
            snprintf(s, sizeof s, "Not accurate: a tap lies %.0f px from its cross", (double)C.err);
        else
            snprintf(s, sizeof s, "The panel did not follow the taps");
        set_color(C.title.o, COL(K_AMBER));
        al_set(&C.title, s);
        al_set(&C.hint, "REPEAT, and tap the centres of the crosses");
    }
    for (int i = 0; i < C.k.n; i++)
        show(C.k.key[i], true);
    lv_obj_set_height(C.catcher, KEYS_Y);
}

static void on_tap(lv_event_t *e) {
    (void)e;
    if (C.i < NPTS) {
        int rx, ry;
        if (!gui_plat_touch_raw(&rx, &ry)) {
            al_set(&C.hint, "The panel gave no reading for this tap: tap the cross again");
            return;
        }
        // the crosses lie 1500 raw counts apart or more: a finger that bounced, not the next cross
        if (C.i > 0 && abs(rx - C.p[C.i - 1].rx) + abs(ry - C.p[C.i - 1].ry) < 400) {
            al_set(&C.hint, "That was the cross before: tap the new one");
            return;
        }
        C.p[C.i] = (touchcal_pt){rx, ry, k_pts[C.i][0], k_pts[C.i][1]};
        lv_obj_set_pos(C.done[C.i], k_pts[C.i][0] - 3, k_pts[C.i][1] - 3);
        show(C.done[C.i], true);
        if (++C.i < NPTS)
            place_cross(C.i);
        else
            finish();
        return;
    }
    if (!C.good)
        return;
    lv_point_t pt;   // with the new map: where the tap lands
    lv_indev_get_point(lv_indev_active(), &pt);
    lv_obj_set_pos(C.dot, pt.x - 3, pt.y - 3);
    show(C.dot, true);
    char s[64];
    snprintf(s, sizeof s, "the tap lands at %d, %d", (int)pt.x, (int)pt.y);
    al_set(&C.hint, s);
}

static void key(int i) {
    switch (i) {
    case 0: {
        if (!C.good) {
            gk_toast("Nothing to keep yet: REPEAT, and tap the four crosses.");
            break;
        }
        const char *why = app_save_cal();
        if (why) {
            gk_toast(why);
            break;
        }
        C.saved = true;
        al_set(&C.hint, "Saved with the calibration.");
        break;
    }
    case 1:
        start();
        break;
    default: {
        gk_scr p = gk_previous();
        gk_show(p == SCR_CAL ? SCR_RX : p);   // leave() puts the old calibration back
        break;
    }
    }
}

static void leave(void) {
    if (!C.saved) {
        memcpy(g_app.cal.touch, C.old, sizeof C.old);
        g_app.cal.touch_valid = C.old_valid;
    }
}

static void build(lv_obj_t *scr) {
    memset(&C, 0, sizeof C);
    memcpy(C.old, g_app.cal.touch, sizeof C.old);
    C.old_valid = g_app.cal.touch_valid;

    C.catcher = box(scr, 0, 0, W, H, COL(K_BG), 0);   // first, so the rest lies above it
    lv_obj_set_clickable(C.catcher, true);
    lv_obj_add_event_cb(C.catcher, on_tap, LV_EVENT_RELEASED, NULL);

    gk_status_build(scr, &C.st, false);
    lv_obj_t *l;
    pill(C.st.left, COL(K_AMBER), &l);
    lv_label_set_text(l, "SERVICE");
    l = bar_text(C.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    lv_label_set_text(l, "touch calibration");

    al_init(&C.title, scr, &osw_font_sans_bold_14, COL(K_TEXT), W / 2, 146, 'm', 'm', "");
    al_init(&C.hint, scr, &osw_font_sans_11, COL(K_DIM), W / 2, 170, 'm', 'm', "");
    for (int i = 0; i < NPTS; i++)
        C.done[i] = dot(scr, COL(K_FAINT));
    C.dot = dot(scr, COL(K_CYAN));
    C.h = box(scr, 0, 0, 2 * ARM + 1, 1, COL(K_AMBER), 0);
    C.v = box(scr, 0, 0, 1, 2 * ARM + 1, COL(K_AMBER), 0);
    C.ring = box(scr, 0, 0, 11, 11, COL(K_BG), 6);
    lv_obj_set_style_bg_opa(C.ring, LV_OPA_TRANSP, 0);
    outline(C.ring, COL(K_AMBER), 1);

    static const char *const names[3] = {"SAVE", "REPEAT", "BACK"};
    gk_keys_build(scr, &C.k, 3, KEYS_Y, names);
    gk_keys_value(&C.k, 0, "to flash");
    gk_keys_value(&C.k, 1, "4 crosses");
    gk_keys_value(&C.k, 2, "as it was");
    gk_keys_style(&C.k, 0, KEY_ON);
    start();
}

static void update(void) {
    gk_status_update(&C.st);
}

static void status(out_t *o) {
    out_int(o, "point", C.i);
    out_bool(o, "fitted", C.fitted);
    out_bool(o, "good", C.good);
    out_float(o, "err_px", C.err, 1);
    out_bool(o, "saved", C.saved);
}

const gk_screen scr_cal = {"touchcal", build, update, key, status, leave, NULL};
