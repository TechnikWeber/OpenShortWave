// SPDX-License-Identifier: MIT
#include "wfall.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "board.h"
#include "fonts.h"
#include "gui_kit.h"
#include "theme.h"

#define XC (WF_W / 2)   // the tuning mark

// The pixels of the four canvases are in the memory of the screen that is shown (gk_pool): another screen uses it
// while it is up, and wf_create draws them anew when the receive screen is built again.
static uint16_t *const g_spec = gk_pool;
static uint16_t *const g_scale = gk_pool + WF_W * WF_SPEC_H;
static uint16_t *const g_wf = gk_pool + WF_W * (WF_SPEC_H + WF_SCALE_H);
static uint16_t *const g_plan = gk_pool + WF_W * (WF_SPEC_H + WF_SCALE_H + WF_WF_H);
_Static_assert(WF_W == W && WF_SPEC_H + WF_SCALE_H + WF_WF_H + WF_PLAN_H <= GK_POOL_PX / W,
               "the receive screen's canvases fit into gk_pool");
static uint16_t g_col[WF_WF_H];   // the waterfall's own pixels under the dotted centre line
static uint16_t g_lut[256];        // waterfall colours
static float g_trace[WF_W];        // the spectrum, dBm per pixel, smoothed
static float g_raw[WF_W];          // the same, not smoothed (the waterfall)
static lv_obj_t *o_spec, *o_scale, *o_wf, *o_plan, *l_top, *l_bottom, *l_info;
static wf_view V;
static const spectrum_t *g_s;      // the last spectrum and where it was measured
static uint32_t g_s_lo;
static float g_dbm_fs;
static float g_shift_rem;          // sub-pixel rest of the sideways moves
static int g_avg;
static bool g_have_line;
static uint32_t g_nlines;          // lines since the display was made

// ---------------------------------------------------------------- colours
static inline void unpack(uint16_t c, int *r, int *g, int *b) {
    *r = ((c >> 11) & 31) << 3 | ((c >> 13) & 7);
    *g = ((c >> 5) & 63) << 2 | ((c >> 9) & 3);
    *b = (c & 31) << 3 | ((c >> 2) & 7);
}

static inline uint16_t blend(int fr, int fg, int fb, uint16_t under, int a) {   // a: 0..255
    int r, g, b;
    unpack(under, &r, &g, &b);
    r += ((fr - r) * a + 127) / 255;
    g += ((fg - g) * a + 127) / 255;
    b += ((fb - b) * a + 127) / 255;
    return RGB565_(r, g, b);
}

static void make_lut(void) {
    // dark navy, blue, cyan, yellow, orange, white: the STOPS of tools/ui_mockup.py
    static const uint8_t stops[][4] = {{0, 2, 4, 12},       {40, 6, 18, 52},    {90, 10, 60, 140},
                                       {130, 0, 140, 200},  {170, 60, 210, 190}, {200, 200, 230, 90},
                                       {225, 255, 190, 40}, {245, 255, 90, 40}, {255, 255, 240, 230}};
    for (unsigned s = 0; s + 1 < sizeof stops / sizeof stops[0]; s++) {
        int i0 = stops[s][0], i1 = stops[s + 1][0];
        for (int i = i0; i <= i1; i++) {
            float t = (float)(i - i0) / (float)(i1 - i0 > 0 ? i1 - i0 : 1);
            int c[3];
            for (int k = 0; k < 3; k++)
                c[k] = (int)lroundf((float)stops[s][k + 1] + (float)(stops[s + 1][k + 1] - stops[s][k + 1]) * t);
            g_lut[i] = RGB565_(c[0], c[1], c[2]);
        }
    }
}

uint16_t wf_lut(int i) {
    if (!g_lut[255])
        make_lut();
    return g_lut[i < 0 ? 0 : i > 255 ? 255 : i];
}

uint16_t wf_blend(int r, int g, int b, uint16_t under, int a) {
    return blend(r, g, b, under, a);
}

// ---------------------------------------------------------------- levels
static int x_of(uint32_t f_hz) {   // screen x of a frequency, may be outside
    return XC + (int)lroundf((float)((int64_t)f_hz - (int64_t)V.centre_hz) / V.hz_px);
}

// The level at screen x [dBm]: the strongest bin whose centre falls into the pixel.
static float level(int x) {
    float bin = spec_bin_hz((float)CODEC_FS_HZ);
    float off = (float)((int64_t)V.centre_hz - (int64_t)g_s_lo) + (float)(x - XC) * V.hz_px;   // from the LO
    float a = (off - 0.5f * V.hz_px) / bin + SPEC_N / 2, b = (off + 0.5f * V.hz_px) / bin + SPEC_N / 2;
    int k0 = (int)ceilf(a), k1 = (int)ceilf(b) - 1;
    if (k1 < k0)
        k0 = k1 = (int)lroundf(0.5f * (a + b));
    if (k0 < 0)
        k0 = 0;
    if (k1 > SPEC_N - 1)
        k1 = SPEC_N - 1;
    if (k1 < k0)
        return -170.0f;   // outside what the codec delivers
    float m = g_s->pw[k0];
    for (int k = k0 + 1; k <= k1; k++)
        m = g_s->pw[k] > m ? g_s->pw[k] : m;
    return 10.0f * log10f(m) + g_dbm_fs;
}

static void levels(void) {
    for (int x = 0; x < WF_W; x++)
        g_raw[x] = level(x);
    for (int x = 0; x < WF_W; x++) {   // as the mockup: [0.25 0.5 0.25] in dB
        float l = g_raw[x > 0 ? x - 1 : 0], r = g_raw[x < WF_W - 1 ? x + 1 : WF_W - 1];
        g_trace[x] = 0.25f * l + 0.5f * g_raw[x] + 0.25f * r;
    }
}

// The noise floor: the 20th percentile of the line, followed slowly; the levels move in 5 dB steps.
static bool follow_floor(void) {
    static uint16_t hist[150];
    memset(hist, 0, sizeof hist);
    int n = 0;
    for (int x = 0; x < WF_W; x++) {
        if (g_raw[x] < -169.0f)
            continue;
        int b = (int)floorf(g_raw[x] + 170.0f);
        hist[b < 0 ? 0 : b > 149 ? 149 : b]++;
        n++;
    }
    if (n < WF_W / 4)
        return false;
    int want = n / 5, sum = 0, b = 0;
    while (b < 149 && sum + hist[b] < want)
        sum += hist[b++];
    float est = (float)b - 170.0f + 0.5f;
    V.floor_dbm = ++g_nlines < 2 ? est : V.floor_dbm + 0.1f * (est - V.floor_dbm);
    if (fabsf(V.floor_dbm - (float)V.base) > 4.0f) {
        V.base = 5 * (int)lroundf(V.floor_dbm / 5.0f);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------- drawing
// The trace's height in column x of the spectrum, for the scale lo to hi dBm over the rows 0 to y1. Computed where it
// is needed, three times a column: an array of them took 1.9 kB of core 0's 4 kB stack (tools/stack_usage.py).
static float trace_y(int x, float lo, float hi, float y1) {
    float v = g_trace[x] < lo ? lo : g_trace[x] > hi ? hi : g_trace[x];
    return y1 - (v - lo) / (hi - lo) * y1;
}

static void draw_spectrum(void) {
    const float lo = (float)(V.base - 10), hi = (float)(V.base + 62), y1 = (float)(WF_SPEC_H - 1);
    const uint16_t bg = RGB565(K_BG), faint = RGB565(K_FAINT), amber = RGB565(K_AMBER);
    for (int i = 0; i < WF_W * WF_SPEC_H; i++)
        g_spec[i] = bg;
    for (int g = (int)ceilf(lo / 10.0f) * 10; (float)g < hi; g += 10) {   // grid: 10 dB
        int y = (int)lroundf(y1 - ((float)g - lo) / (hi - lo) * y1);
        for (int x = 0; x < WF_W; x += 4)
            g_spec[y * WF_W + x] = faint;
    }
    uint32_t f0 = V.centre_hz - (uint32_t)(XC * V.hz_px);
    for (uint32_t f = (f0 / 5000u + 1u) * 5000u; x_of(f) < WF_W; f += 5000u) {   // and 5 kHz
        int x = x_of(f);
        if (x >= 0)
            for (int y = 0; y < WF_SPEC_H; y += 4)
                g_spec[y * WF_W + x] = faint;
    }
    if (g_have_line) {
        for (int x = 0; x < WF_W; x++)   // the fill: cyan, fading downwards
            for (int y = (int)ceilf(trace_y(x, lo, hi, y1)); y < WF_SPEC_H; y++)
                g_spec[y * WF_W + x] = blend(K_CYAN, g_spec[y * WF_W + x], 150 - 125 * y / (WF_SPEC_H - 1));
        for (int x = 0; x < WF_W; x++) {   // the line: in each column halfway to its neighbours
            int c = (int)lroundf(trace_y(x, lo, hi, y1));
            int l = x > 0 ? (int)lroundf(trace_y(x - 1, lo, hi, y1)) : c;
            int r = x < WF_W - 1 ? (int)lroundf(trace_y(x + 1, lo, hi, y1)) : c;
            int ml = (l + c) / 2, mr = (c + r) / 2;
            int a = c < ml ? (c < mr ? c : mr) : (ml < mr ? ml : mr);
            int b = c > ml ? (c > mr ? c : mr) : (ml > mr ? ml : mr);
            for (int y = a; y <= b; y++)
                g_spec[y * WF_W + x] = RGB565(K_CYAN);
        }
    }
    int xa = XC + (int)lroundf((float)V.pass_lo / V.hz_px), xb = XC + (int)lroundf((float)V.pass_hi / V.hz_px);
    for (int x = xa < 0 ? 0 : xa; x <= xb && x < WF_W; x++)   // the passband
        for (int y = 0; y < WF_SPEC_H; y++)
            g_spec[y * WF_W + x] = blend(K_CYAN, g_spec[y * WF_W + x], x == xa || x == xb ? 120 : 38);
    for (int y = 0; y < WF_SPEC_H; y++)   // the tuning mark
        g_spec[y * WF_W + XC] = amber;
    static const int8_t tri[6] = {4, 3, 2, 2, 1, 0};
    for (int y = 0; y < 6; y++)
        for (int x = XC - tri[y]; x <= XC + tri[y]; x++)
            g_spec[y * WF_W + x] = amber;
    lv_obj_invalidate(o_spec);
}

static void canvas_text(lv_layer_t *layer, const char *s, const lv_font_t *f, lv_color_t c, int x_mid, int y_mid) {
    lv_draw_label_dsc_t d;
    lv_draw_label_dsc_init(&d);
    d.text = s;
    d.text_local = 1;   // copied: the text may go before the layer is drawn
    d.font = f;
    d.color = c;
    d.align = LV_TEXT_ALIGN_CENTER;
    int h = lv_font_get_line_height(f);
    lv_area_t a = {x_mid - 40, y_mid - h / 2, x_mid + 40, y_mid - h / 2 + h - 1};
    lv_draw_label(layer, &d, &a);
}

static void draw_scale(void) {
    const uint16_t panel = RGB565(K_PANEL), faint = RGB565(K_FAINT);
    for (int i = 0; i < WF_W * WF_SCALE_H; i++)
        g_scale[i] = panel;
    uint32_t f0 = V.centre_hz - (uint32_t)(XC * V.hz_px);
    for (uint32_t f = (f0 / 1000u + 1u) * 1000u; x_of(f) < WF_W; f += 1000u) {   // ticks every kHz
        int x = x_of(f);
        if (x >= 0)
            for (int y = 0; y < 3; y++)
                g_scale[y * WF_W + x] = faint;
    }
    lv_layer_t layer;
    lv_canvas_init_layer(o_scale, &layer);
    for (uint32_t f = (f0 / 10000u) * 10000u; x_of(f) < WF_W + 40; f += 10000u) {   // labels every 10 kHz
        int x = x_of(f);
        if (x < -40)
            continue;
        char t[16];
        snprintf(t, sizeof t, "%lu.%03lu", (unsigned long)(f / 1000000u), (unsigned long)(f / 1000u % 1000u));
        bool at = x == XC;
        const lv_font_t *font = at ? &osw_font_sans_bold_9 : &osw_font_sans_9;
        lv_point_t sz;
        lv_text_get_size(&sz, t, font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (x - sz.x / 2 < 1 || x + (sz.x + 1) / 2 > WF_W - 1)   // only whole labels
            continue;
        canvas_text(&layer, t, font, at ? COL(K_AMBER) : COL(K_DIM), x, 7);
    }
    lv_canvas_finish_layer(o_scale, &layer);
}

// IARU region 1 band plan, simplified: CW, narrow (digital), all modes, beacons.
static void draw_plan(void) {
    static const struct {
        uint32_t lo, hi;
        uint8_t kind;
    } k[] = {
        {3500000, 3570000, 0},   {3570000, 3600000, 1},   {3600000, 3800000, 2},   {5351500, 5354000, 0},
        {5354000, 5366500, 2},   {7000000, 7040000, 0},   {7040000, 7060000, 1},   {7060000, 7200000, 2},
        {10100000, 10130000, 0}, {10130000, 10150000, 1}, {14000000, 14070000, 0}, {14070000, 14099000, 1},
        {14099000, 14101000, 3}, {14101000, 14350000, 2}, {18068000, 18095000, 0}, {18095000, 18109000, 1},
        {18109000, 18111000, 3}, {18111000, 18168000, 2}, {21000000, 21070000, 0}, {21070000, 21149000, 1},
        {21149000, 21151000, 3}, {21151000, 21450000, 2}, {24890000, 24915000, 0}, {24915000, 24929000, 1},
        {24929000, 24931000, 3}, {24931000, 24990000, 2}, {26965000, 27405000, 2}, {28000000, 28070000, 0},
        {28070000, 28190000, 1}, {28190000, 28225000, 3}, {28225000, 29700000, 2},
    };
    static const uint16_t col[4] = {RGB565_(108, 84, 170), RGB565_(170, 120, 30), RGB565_(36, 120, 70),
                                    RGB565_(160, 60, 60)};
    for (int x = 0; x < WF_W; x++) {
        uint32_t f = (uint32_t)((int64_t)V.centre_hz + (int64_t)lroundf((float)(x - XC) * V.hz_px));
        uint16_t c = RGB565(K_BG);
        for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++)
            if (f >= k[i].lo && f < k[i].hi)
                c = col[k[i].kind];
        for (int y = 0; y < WF_PLAN_H; y++)
            g_plan[y * WF_W + x] = c;
    }
    lv_obj_invalidate(o_plan);
}

static void centre_restore(void) {
    for (int y = 0; y < WF_WF_H; y++)
        g_wf[y * WF_W + XC] = g_col[y];
}

static void centre_dots(void) {   // the dotted tuning line over the waterfall
    for (int y = 0; y < WF_WF_H; y++) {
        g_col[y] = g_wf[y * WF_W + XC];
        if (y % 3 == 0)
            g_wf[y * WF_W + XC] = blend(K_AMBER, g_col[y], 150);
    }
}

// The rows move sideways by the tuning, so that the stations stay where they were.
static void wf_shift(int32_t df) {
    float d = (float)df / V.hz_px + g_shift_rem;
    int s = (int)lroundf(d);
    g_shift_rem = d - (float)s;
    if (s == 0)
        return;
    centre_restore();
    const uint16_t none = g_lut[0];
    for (int y = 0; y < WF_WF_H; y++) {
        uint16_t *row = &g_wf[y * WF_W];
        if (s >= WF_W || s <= -WF_W) {
            for (int x = 0; x < WF_W; x++)
                row[x] = none;
        } else if (s > 0) {
            memmove(row, row + s, (size_t)(WF_W - s) * sizeof *row);
            for (int x = WF_W - s; x < WF_W; x++)
                row[x] = none;
        } else {
            memmove(row - s, row, (size_t)(WF_W + s) * sizeof *row);
            for (int x = 0; x < -s; x++)
                row[x] = none;
        }
    }
    centre_dots();
    lv_obj_invalidate(o_wf);
}

static void wf_row(void) {
    centre_restore();
    memmove(&g_wf[WF_W], &g_wf[0], (size_t)(WF_WF_H - 1) * WF_W * sizeof g_wf[0]);
    const float lo = (float)(V.base - 6), hi = (float)(V.base + 54);
    for (int x = 0; x < WF_W; x++) {
        float v = (g_raw[x] - lo) / (hi - lo) * 255.0f;
        g_wf[x] = g_lut[v < 0.0f ? 0 : v > 255.0f ? 255 : (int)v];
    }
    centre_dots();
    lv_obj_invalidate(o_wf);
}

static void labels(void) {
    char t[32];
    int top = (int)floorf((float)(V.base + 62) / 10.0f) * 10;   // the highest grid line
    if (top == V.base + 62)
        top -= 10;
    snprintf(t, sizeof t, "\xe2\x88\x92%d", -top);   // U+2212, the minus of the mockup
    lv_label_set_text(l_top, top < 0 ? t : "0");
    snprintf(t, sizeof t, "\xe2\x88\x92%d dBm", -(V.base - 10));
    lv_label_set_text(l_bottom, t);
    snprintf(t, sizeof t, "%d kHz  \xc2\xb7  avg %d", (int)lroundf(V.hz_px * WF_W / 1000.0f), g_avg);
    lv_label_set_text(l_info, t);
}

static lv_obj_t *canvas(lv_obj_t *parent, uint16_t *buf, int h, int y) {
    lv_obj_t *c = lv_canvas_create(parent);
    lv_canvas_set_buffer(c, buf, WF_W, h, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(c, 0, y);
    return c;
}

static lv_obj_t *overlay(lv_obj_t *parent, int x, int y_mid, lv_align_t align) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_remove_style_all(l);
    lv_obj_set_style_text_font(l, &osw_font_sans_8, 0);
    lv_obj_set_style_text_color(l, COL(K_FAINT), 0);
    lv_obj_align(l, align, x, y_mid - lv_font_get_line_height(&osw_font_sans_8) / 2);
    return l;
}

void wf_create(lv_obj_t *parent, int y) {
    memset(&V, 0, sizeof V);
    V.hz_px = 100.0f;
    V.base = -120;
    V.floor_dbm = -120.0f;
    g_have_line = false;
    g_nlines = 0;
    g_avg = 3;
    make_lut();
    for (int i = 0; i < WF_W * WF_WF_H; i++)
        g_wf[i] = g_lut[0];
    for (int i = 0; i < WF_W * WF_SPEC_H; i++)   // until the first wf_update draws them
        g_spec[i] = RGB565(K_BG);
    for (int i = 0; i < WF_W * WF_SCALE_H; i++)
        g_scale[i] = RGB565(K_PANEL);
    for (int i = 0; i < WF_W * WF_PLAN_H; i++)
        g_plan[i] = RGB565(K_BG);
    for (int i = 0; i < WF_WF_H; i++)
        g_col[i] = g_lut[0];
    o_spec = canvas(parent, g_spec, WF_SPEC_H, y);
    o_scale = canvas(parent, g_scale, WF_SCALE_H, y + WF_SPEC_H);
    o_wf = canvas(parent, g_wf, WF_WF_H, y + WF_SPEC_H + WF_SCALE_H);
    o_plan = canvas(parent, g_plan, WF_PLAN_H, y + WF_SPEC_H + WF_SCALE_H + WF_WF_H);
    lv_obj_set_clickable(o_spec, true);
    lv_obj_set_clickable(o_wf, true);
    l_top = overlay(parent, 6, y + 5, LV_ALIGN_TOP_LEFT);
    l_bottom = overlay(parent, 6, y + 59, LV_ALIGN_TOP_LEFT);
    l_info = overlay(parent, -6, y + 5, LV_ALIGN_TOP_RIGHT);
    centre_dots();
}

void wf_update(const spectrum_t *s, uint32_t s_lo_hz, uint32_t s_lines, float dbm_fs, uint32_t centre_hz,
               int32_t pass_lo, int32_t pass_hi, int avg) {
    bool first = V.centre_hz == 0, moved = centre_hz != V.centre_hz;
    bool pass = pass_lo != V.pass_lo || pass_hi != V.pass_hi;
    bool line = s && s_lines != V.lines;
    if (moved && !first)
        wf_shift((int32_t)((int64_t)centre_hz - (int64_t)V.centre_hz));
    V.centre_hz = centre_hz;
    V.pass_lo = pass_lo;
    V.pass_hi = pass_hi;
    if (s) {
        g_s = s;
        g_s_lo = s_lo_hz;
        g_dbm_fs = dbm_fs;
    }
    bool relabel = first || avg != g_avg;
    g_avg = avg;
    if (line) {
        V.lines = s_lines;
        g_have_line = true;
        levels();
        relabel |= follow_floor();
        wf_row();
    } else if (moved && g_have_line) {
        levels();   // the last line, seen from the new frequency
    }
    if (line || moved || pass || first)
        draw_spectrum();
    if (moved || first) {
        draw_scale();
        draw_plan();
    }
    if (relabel)
        labels();
}

const wf_view *wf_view_get(void) {
    return &V;
}

int32_t wf_offset_hz(int x) {
    return (int32_t)lroundf((float)(x - XC) * V.hz_px);
}

lv_obj_t *wf_spectrum_obj(void) {
    return o_spec;
}

lv_obj_t *wf_waterfall_obj(void) {
    return o_wf;
}
