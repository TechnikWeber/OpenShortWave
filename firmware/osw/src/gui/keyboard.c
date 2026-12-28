// The letters of the on-screen keyboard, for the CW screen and for the texts in a painted picture (gui_kit.h).
// SPDX-License-Identifier: MIT
#include <math.h>

#include "gui_kit.h"

static const char *const k_rows[3] = {"QWERTYUIOP", "ASDFGHJKL\x08", "ZXCVBNM/?."};
static const char k_digits[] = "1234567890";

void gk_letters_type(gk_letters *k, int i) {
    if (i >= 0 && i < 30)
        k->type(i < 10 && k->digits ? k_digits[i] : k_rows[i / 10][i % 10]);
}

static void on_key(lv_event_t *e) {
    gk_letters_type((gk_letters *)lv_obj_get_user_data(lv_event_get_current_target_obj(e)), event_ud(e));
}

void gk_letters_123(gk_letters *k) {
    k->digits = !k->digits;
    for (int i = 0; i < 10; i++) {
        char s[2] = {k->digits ? k_digits[i] : k_rows[0][i], 0};
        lv_label_set_text(k->top[i], s);
    }
}

void gk_letters_build(lv_obj_t *parent, gk_letters *k, int y0, void (*type)(char c)) {
    memset(k, 0, sizeof *k);
    k->type = type;
    for (int i = 0; i < 30; i++) {
        lv_obj_t *b = button(parent, (int)lroundf(2.0f + (float)(i % 10) * 47.8f), y0 + i / 10 * 32, 46, 30, on_key, i);
        lv_obj_set_user_data(b, k);
        lv_obj_set_style_radius(b, 5, 0);
        lv_obj_t *l = label(b, &osw_font_sans_bold_13, COL(K_TEXT));
        char s[2] = {k_rows[i / 10][i % 10], 0};
        lv_label_set_text(l, s[0] == '\x08' ? "\xe2\x8c\xab" : s);
        lv_obj_center(l);
        if (i < 10)
            k->top[i] = l;
    }
}
