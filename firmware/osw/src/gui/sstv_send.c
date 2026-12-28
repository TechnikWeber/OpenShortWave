// The SSTV screen's sending view: the picture as it goes out, with a line where the transmission is; its mode, the time,
// the frequency, the power and the SWR, START and STOP, and why it does not start. What is sent and what follows it is
// in scr_sstv.c, the transmission in src/app/sstvtx.c.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>

#include "hal.h"
#include "sstv_ui.h"
#include "sstvtx.h"
#include "tx.h"

#define V S.u.send

static void on_start(lv_event_t *e) {
    (void)e;
    sstv_start();
}

static void build(void) {
    V.cur = box(S.over, 0, 0, SSTV_W, 1, COL(K_RED), 0);
    show(V.cur, false);
    al_init(&V.mode, S.right, &osw_font_sans_bold_15, COL(K_TEXT), RP_X, 34, 'l', 'm', "");
    al_init(&V.left, S.right, &osw_font_sans_bold_11, COL(K_CYAN), RP_X + RP_W, 35, 'r', 'm', "");
    al_init(&V.text, S.right, &osw_font_sans_10, COL(K_DIM), RP_X, 50, 'l', 'm', "");
    box(S.right, RP_X, 60, RP_W, 5, COL(K_PANEL2), 2);
    V.bar = box(S.right, RP_X, 60, 0, 5, COL(K_RED), 2);
    sstv_row(78, "on", &V.on);
    sstv_row(93, "power", &V.power);
    sstv_row(108, "SWR", &V.swr);
    V.b = button(S.right, RP_X, 120, RP_W, 36, on_start, 0);
    al_init(&V.start, V.b, &osw_font_sans_bold_13, COL(K_TEXT), RP_W / 2 - 1, 17, 'm', 'm', "");
    V.note = label(S.right, &osw_font_sans_10, COL(K_DIM));
    lv_obj_set_width(V.note, RP_W);
    lv_label_set_long_mode(V.note, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_pos(V.note, RP_X, 162);
    V.sm = box(S.right, 0, 200, W, KEYS_Y - 200, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(V.sm, LV_OPA_TRANSP, 0);
    gk_smeter_build(V.sm, RP_X, RP_X + RP_W - 1, 12);
    V.t0 = hal_ms();
    V.busy = -1;
    V.line = -2;
}

static void progress(const sstvtx_status *s) {
    int line = s->on ? s->line : -1;
    if (V.line == line)
        return;
    V.line = (int16_t)line;
    show(V.cur, line >= 0 && line < PIC_H);
    if (line >= 0 && line < PIC_H)
        lv_obj_set_y(V.cur, line);
    lv_obj_set_width(V.bar, line > 0 ? RP_W * line / s->lines : 0);
}

static void update(void) {
    char t[72];
    sstvtx_status s;
    sstvtx_get(&s);
    int id = s.busy ? s.id : g_app.set.sstv_mode;
    const sstv_mode *m = sstv_get(id);
    const osw_radio *r = gk_radio();
    unsigned left = s.busy ? s.left_s : m ? (unsigned)((sstv_ms(m) + 500u) / 1000u) : 0u;
    const char *why = s.busy || pics_busy() || S.go != GO_NONE ? NULL : sstvtx_check(id);

    al_set(&V.mode, m ? m->name : "SSTV");
    snprintf(t, sizeof t, "%u:%02u", left / 60u, left % 60u);
    al_set(&V.left, t);
    progress(&s);
    if (s.on && s.line < 0)
        snprintf(t, sizeof t, "on the air: the header");
    else if (s.on)
        snprintf(t, sizeof t, "on the air: line %d of %d", s.line + 1, s.lines);
    else if (s.busy)
        snprintf(t, sizeof t, "the relays");
    else if (pics_busy())
        snprintf(t, sizeof t, "writing it down: %d %%", pics_done_pct());
    else
        snprintf(t, sizeof t, "%s", why ? "not now" : "ready");
    al_set(&V.text, t);
    set_color(V.text.o, s.busy ? COL(K_RED) : why ? COL(K_AMBER) : COL(K_DIM));

    uint32_t f = radio_tx_hz(r);
    char mode[12];
    gk_mode_text(r->mode, mode, sizeof mode);
    snprintf(t, sizeof t, "%lu.%03lu %s", (unsigned long)(f / 1000000u), (unsigned long)(f / 1000u % 1000u), mode);
    al_set(&V.on, t);
    tx_meter mt;
    tx_meter_get(&mt);
    float w = s.on ? mt.fwd_w : sstvtx_w();
    snprintf(t, sizeof t, "%.*f W", w < 9.95f ? 1 : 0, (double)w);
    al_set(&V.power, t);
    snprintf(t, sizeof t, "%.1f", (double)mt.swr);
    al_set(&V.swr, s.on && mt.swr >= 1.0f ? t : "\xe2\x80\x93");

    if (V.busy != s.busy) {
        V.busy = s.busy;
        al_set(&V.start, s.busy ? "STOP" : "START");
        lv_obj_set_style_bg_color(V.b, s.busy ? COL(K_TX_BG) : COL(K_PANEL2), 0);
        outline(V.b, COL(K_RED), 1);
    }
    set_color(V.start.o, s.busy ? COL(K_TX_TEXT) : why ? COL(K_FAINT) : COL(K_TEXT));
    if (why)
        snprintf(t, sizeof t, "%s.", why);
    else if (s.busy)
        snprintf(t, sizeof t, "Then the radio receives again by itself.");
    else
        snprintf(t, sizeof t, "Listen first: is the frequency free?");
    set_text(V.note, t);
    set_color(V.note, why ? COL(K_AMBER) : COL(K_DIM));
    bool tx = tx_active();
    show(V.sm, !tx);
    if (!tx)
        gk_smeter_update();
}

static void status(out_t *o) {
    out_str(o, "mode", V.mode.text);
    out_str(o, "left", V.left.text);
    out_str(o, "text", V.text.text);
    out_str(o, "on", V.on.text);
    out_str(o, "power", V.power.text);
    out_str(o, "swr", V.swr.text);
    out_str(o, "button", V.start.text);
    out_str(o, "hint", lv_label_get_text(V.note));
}

const sstv_part_view sstv_v_send = {"send", build, update, status};
