// The antenna analyser's screen (src/app/ana.h): the SWR over the band of the dial, drawn as the sweep runs, with
// the line of SWR 2 and the middle of its window (the antenna's resonance). SWEEP starts a sweep at 1 W (0.5 W on the
// 5 W board) and stops it; BAND picks the band; POINTS 21, 41 or 81 points. The vertical scale is the reflection, SWR 1
// at the bottom and 5 near the top, so the low SWR around the resonance has room.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ana.h"
#include "bands.h"
#include "gui_kit.h"

#define PLOT_Y 44
#define PLOT_H 189    // the canvas: gk_pool holds W x 189 pixels
#define X0 34         // the plot inside the canvas
#define X1 (W - 10)
#define Y0 (PLOT_H - 8)   // SWR 1
#define Y1 6              // reflection 0.75 (SWR 7)
#define G_TOP 0.75f

typedef struct {
    gk_status st;
    lv_obj_t *band, *state, *cv;
    alabel info, f_lo, f_mid, f_hi;
    gk_keys k;
    int npts;
    int drawn, drawn_state;   // what the canvas shows
    uint32_t drawn_from, drawn_to;
} ana_screen;
GK_STATE(ana_screen, A);
#define A (*A_)

static const char *watts(void) {   // the carrier of a sweep: "1", on the 5 W board "0.5"
    static char w[8];
    return board_watts(w, sizeof w, (int)lroundf(10.0f * g_brd->ana_w));
}

static int y_of(float swr) {
    float g = swr > 1.0f ? (swr - 1.0f) / (swr + 1.0f) : 0.0f;
    g = g > G_TOP ? G_TOP : g;
    return Y0 - (int)lroundf(g / G_TOP * (float)(Y0 - Y1));
}

static int x_of(uint32_t f, uint32_t from, uint32_t to) {
    if (to <= from)
        return X0;
    return X0 + (int)lroundf((float)(f - from) / (float)(to - from) * (float)(X1 - X0));
}

static void dot(int x, int y, uint16_t c) {
    if (x >= 0 && x < W && y >= 0 && y < PLOT_H)
        gk_pool[y * W + x] = c;
}

static void line(int x0, int y0, int x1, int y1, uint16_t c) {   // two pixels wide
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = y1 > y0 ? y0 - y1 : y1 - y0;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        dot(x0, y0, c);
        dot(x0, y0 + 1, c);
        if (x0 == x1 && y0 == y1)
            break;
        int e2 = 2 * e;
        if (e2 >= dy) {
            e += dy;
            x0 += sx;
        }
        if (e2 <= dx) {
            e += dx;
            y0 += sy;
        }
    }
}

static void grid(void) {
    for (int i = 0; i < W * PLOT_H; i++)
        gk_pool[i] = RGB565(K_BG);
    static const float swr[] = {1.0f, 1.5f, 2.0f, 3.0f, 5.0f};
    for (unsigned i = 0; i < sizeof swr / sizeof swr[0]; i++) {
        int y = y_of(swr[i]);
        uint16_t c = swr[i] == 2.0f ? RGB565(K_AMBER) : RGB565(K_FAINT);
        for (int x = X0; x <= X1; x += swr[i] == 2.0f ? 2 : 4)
            dot(x, y, c);
    }
    for (int k = 0; k <= 4; k++) {   // five lines across the band
        int x = X0 + k * (X1 - X0) / 4;
        for (int y = Y1; y <= Y0; y += 4)
            dot(x, y, RGB565(K_FAINT));
    }
}

static void draw(void) {
    ana_status s;
    ana_get(&s);
    int n;
    const ana_point *p = ana_points(&n);
    grid();
    int px = -1, py = 0;
    for (int i = 0; i < n; i++) {
        if (!(p[i].swr > 0.0f)) {
            px = -1;
            continue;
        }
        int x = x_of(p[i].f_hz, s.from_hz, s.to_hz), y = y_of(p[i].swr);
        if (px >= 0)
            line(px, py, x, y, RGB565(K_CYAN));
        for (int d = -1; d <= 1; d++)   // the point
            for (int e = -1; e <= 1; e++)
                dot(x + d, y + e, RGB565(K_CYAN));
        px = x;
        py = y;
    }
    if (s.lo2_hz && s.hi2_hz) {   // the middle of the window of SWR 2
        int x = x_of(s.lo2_hz + (s.hi2_hz - s.lo2_hz) / 2u, s.from_hz, s.to_hz);
        for (int y = Y1; y <= Y0; y++)
            dot(x, y, (y / 3) % 2 ? RGB565(K_GREEN) : RGB565(K_BG));
    }
    lv_obj_invalidate(A.cv);
    A.drawn = n;
    A.drawn_state = s.state;
    A.drawn_from = s.from_hz;
    A.drawn_to = s.to_hz;
}

static void mhz(char *t, size_t n, uint32_t f) {
    snprintf(t, n, "%lu.%03lu", (unsigned long)(f / 1000000u), (unsigned long)(f / 1000u % 1000u));
}

static void key(int i) {
    switch (i) {
    case 0:
        if (ana_running()) {
            ana_stop("SWEEP on the display");
        } else {
            const char *why = ana_start(-1, 0, 0, A.npts, 1.0f);
            if (why) {
                static char t[120];
                snprintf(t, sizeof t, "No sweep: %s.", why);
                gk_toast(t);
            }
        }
        break;
    case 1:
        if (!ana_running())
            gk_sheet_toggle(&gk_band_sheet);
        break;
    case 2:
        A.npts = A.npts == 21 ? 41 : A.npts == 41 ? 81 : 21;
        break;
    case 3:
        gk_sheet_toggle(&gk_menu_sheet);
        break;
    }
}

static void build(lv_obj_t *scr) {
    memset(&A, 0, sizeof A);
    A.npts = 41;
    A.drawn = -1;
    gk_status_build(scr, &A.st, false);
    lv_obj_t *m;
    pill(A.st.left, COL(K_CYAN), &m);
    lv_label_set_text(m, "SWR");
    A.band = bar_text(A.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    A.state = bar_text(A.st.left, &osw_font_sans_11, COL(K_DIM), 9);
    al_init(&A.info, scr, &osw_font_sans_11, COL(K_TEXT), 8, 33, 'l', 'm', "");

    grid();
    A.cv = lv_canvas_create(scr);
    lv_canvas_set_buffer(A.cv, gk_pool, W, PLOT_H, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(A.cv, 0, PLOT_Y);
    static const char *const swr_t[] = {"1.0", "1.5", "2", "3", "5"};
    static const float swr[] = {1.0f, 1.5f, 2.0f, 3.0f, 5.0f};
    for (int i = 0; i < 5; i++)
        al_fixed(scr, &osw_font_sans_9, swr[i] == 2.0f ? COL(K_AMBER) : COL(K_DIM), X0 - 5, PLOT_Y + y_of(swr[i]),
                 'r', 'm', swr_t[i]);
    al_init(&A.f_lo, scr, &osw_font_sans_9, COL(K_DIM), X0, PLOT_Y + PLOT_H + 7, 'l', 'm', "");
    al_init(&A.f_mid, scr, &osw_font_sans_9, COL(K_DIM), (X0 + X1) / 2, PLOT_Y + PLOT_H + 7, 'm', 'm', "");
    al_init(&A.f_hi, scr, &osw_font_sans_9, COL(K_DIM), X1, PLOT_Y + PLOT_H + 7, 'r', 'm', "");
    lv_obj_t *n = label(scr, &osw_font_sans_10, COL(K_DIM));
    lv_obj_set_width(n, W - 16);
    lv_label_set_long_mode(n, LV_LABEL_LONG_MODE_WRAP);
    lv_label_set_text_fmt(n, "%s W per point, safe into any antenna. PTT, the key or tuning end a sweep.", watts());
    lv_obj_set_pos(n, 8, 248);

    static const char *const names[4] = {"SWEEP", "BAND", "POINTS", "MENU"};
    gk_keys_build(scr, &A.k, 4, KEYS_Y, names);
}

static void update(void) {
    char t[120], a[16], b[16], c[16];
    ana_status s;
    ana_get(&s);
    gk_status_update(&A.st);
    int band = s.state == ANA_IDLE ? gk_band_now() : bands_find(gk_radio()->region, s.from_hz);
    char bl[16];
    gk_band_label(band, bl, sizeof bl);
    set_text(A.band, band >= 0 ? bl : "");
    static const char *const st[] = {"ready", "sweeping", "done", "stopped"};
    set_text(A.state, st[s.state]);

    int n;
    const ana_point *p = ana_points(&n);
    if (s.state == ANA_IDLE) {
        snprintf(t, sizeof t, "SWEEP measures the SWR over the band of the dial, %d points.", A.npts);
    } else if (s.state == ANA_RUN) {
        snprintf(t, sizeof t, "sweeping: %d of %d points", s.done, s.n);
    } else if (s.state == ANA_STOPPED) {
        snprintf(t, sizeof t, "stopped after %d points: %s", s.done, s.why ? s.why : "");
    } else if (s.best >= 0 && s.lo2_hz && s.hi2_hz) {
        mhz(a, sizeof a, s.lo2_hz);
        mhz(b, sizeof b, s.hi2_hz);
        mhz(c, sizeof c, s.lo2_hz + (s.hi2_hz - s.lo2_hz) / 2u);
        snprintf(t, sizeof t, "SWR below 2 from %s to %s MHz, the middle %s MHz", a, b, c);
    } else if (s.best >= 0) {   // no window with both edges in the sweep
        double sw = p[s.best].swr;
        mhz(a, sizeof a, s.lo2_hz);
        mhz(b, sizeof b, s.hi2_hz);
        mhz(c, sizeof c, p[s.best].f_hz);
        if (sw >= 2.0)
            snprintf(t, sizeof t, "SWR 2 or more over the whole sweep; the lowest %.1f at %s MHz", sw, c);
        else if (s.lo2_hz)
            snprintf(t, sizeof t, "SWR below 2 from %s MHz to the top; the lowest %.1f at %s MHz", a, sw, c);
        else if (s.hi2_hz)
            snprintf(t, sizeof t, "SWR below 2 up to %s MHz; the lowest %.1f at %s MHz", b, sw, c);
        else
            snprintf(t, sizeof t, "SWR below 2 over the whole sweep; the lowest %.1f at %s MHz", sw, c);
    } else {
        snprintf(t, sizeof t, "no reading: too little forward power");
    }
    al_set(&A.info, t);
    uint32_t lo = s.from_hz, hi = s.to_hz;
    const osw_band *bd = bands_get(band);
    if (s.state == ANA_IDLE && bd && bd->tx_bank >= 0) {   // the sweep SWEEP would make
        int reg = gk_radio()->region >= 1 && gk_radio()->region <= 3 ? gk_radio()->region - 1 : 0;
        lo = bd->lo_hz[reg] + ANA_EDGE_HZ;
        hi = bd->hi_hz[reg] - ANA_EDGE_HZ;
    }
    if (hi > lo) {
        mhz(t, sizeof t, lo);
        al_set(&A.f_lo, t);
        mhz(t, sizeof t, lo + (hi - lo) / 2u);
        al_set(&A.f_mid, t);
        mhz(t, sizeof t, hi);
        al_set(&A.f_hi, t);
    } else {
        al_set(&A.f_lo, "");
        al_set(&A.f_mid, "");
        al_set(&A.f_hi, "");
    }
    if (n != A.drawn || (int)s.state != A.drawn_state || s.from_hz != A.drawn_from || s.to_hz != A.drawn_to)
        draw();

    snprintf(t, sizeof t, "%s W", watts());
    gk_keys_value(&A.k, 0, s.state == ANA_RUN ? "stop" : t);
    gk_keys_style(&A.k, 0, s.state == ANA_RUN ? KEY_TX : KEY_PLAIN);
    gk_keys_value(&A.k, 1, band >= 0 ? bl : "\xe2\x80\x93");
    snprintf(t, sizeof t, "%d", A.npts);
    gk_keys_value(&A.k, 2, t);
    gk_keys_value(&A.k, 3, "\xe2\x89\xa1");
}

static void status(out_t *o) {
    out_int(o, "points", A.npts);
    out_str(o, "info", A.info.text);
}

static void leave(void) {
    ana_stop("the screen was left");
}

const gk_screen scr_ana = {"analyser", build, update, key, status, leave, NULL};
