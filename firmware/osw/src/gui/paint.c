// Painting an SSTV picture, see paint.h.
// SPDX-License-Identifier: MIT
#include "paint.h"

#include <math.h>
#include <string.h>

#include "app.h"
#include "fonts.h"
#include "pics.h"
#include "theme.h"

#define W SSTV_W
#define H SSTV_H

// The list: a stroke is OP_PEN or OP_ERASER, its colour and width, x (two bytes) and y of its first point, then the
// steps to the next ones (dx, dy) up to END; a text OP_TEXT, its colour and size, x, y (two bytes each), its length
// and its characters.
enum { OP_PEN = 1, OP_ERASER, OP_TEXT };
#define END (-128)
#define STROKE_HEAD 5u
#define TEXT_HEAD 7u

static const uint16_t k_colour[PAINT_COLOURS] = {
    RGB565_(255, 255, 255), RGB565_(150, 150, 150), RGB565_(0, 0, 0),    RGB565_(128, 76, 36),
    RGB565_(226, 24, 32),   RGB565_(255, 136, 0),   RGB565_(255, 228, 0), RGB565_(0, 168, 56),
    RGB565_(0, 200, 232),   RGB565_(24, 72, 232),   RGB565_(152, 48, 208), RGB565_(255, 136, 176)};
static const float k_r[PAINT_WIDTHS] = {1.5f, 3.5f, 8.0f};   // the brush: 3, 7 and 16 pixels wide

uint16_t paint_colour(int i) {
    return k_colour[i >= 0 && i < PAINT_COLOURS ? i : 0];
}

uint16_t paint_edge(uint16_t c) {
    int light = (c >> 11) * 2 * 3 + (c >> 5 & 63) * 6 + (c & 31) * 2;   // of 626
    return light > 250 ? 0 : 0xFFFFu;
}

const lv_font_t *paint_font(int size) {
    return size <= 0 ? &osw_font_sans_bold_17 : size == 1 ? &osw_font_pic_26 : &osw_font_pic_40;
}

// ---------------------------------------------------------------- what lies under the painting
static uint16_t card(int x, int y) {   // the test card: colour bars, grey steps, ramps, lines ever finer, a circle
    static const uint16_t bar[8] = {RGB565_(191, 191, 191), RGB565_(191, 191, 0), RGB565_(0, 191, 191),
                                    RGB565_(0, 191, 0),     RGB565_(191, 0, 191), RGB565_(191, 0, 0),
                                    RGB565_(0, 0, 191),     RGB565_(0, 0, 0)};
    static const uint8_t step[4] = {10, 5, 3, 2};   // pixels a line
    int d = (x - 160) * (x - 160) + (y - 134) * (y - 134);
    if (d >= 76 * 76 && d <= 79 * 79)
        return 0xFFFFu;
    if (y < 100)
        return bar[x / 40];
    if (y < 124) {
        int v = x / 20 * 17;
        return (uint16_t)RGB565_(v, v, v);
    }
    if (y < 172) {
        int v = x * 255 / (W - 1);
        return (uint16_t)(y < 140 ? RGB565_(v, 0, 0) : y < 156 ? RGB565_(0, v, 0) : RGB565_(0, 0, v));
    }
    if (y < 212)
        return x / step[x / 80] & 1 ? 0xFFFFu : 0;
    return RGB565_(96, 96, 96);
}

static void base(const paint *p, int x, int y, int n) {   // n pixels of it, from x, y on
    uint16_t *d = &p->img[y * W + x];
    if (p->on == PAINT_ON_PLACE) {
        memcpy(d, pics_pixels(p->place) + y * W + x, (size_t)n * sizeof *d);
        return;
    }
    for (int i = 0; i < n; i++)
        d[i] = p->on == PAINT_ON_CARD ? card(x + i, y) : p->colour;
}

bool paint_base_ok(const paint *p) {
    return p->on != PAINT_ON_PLACE || (pics_get(p->place) && pics_seq(p->place) == p->seq);
}

// ---------------------------------------------------------------- drawing
static void touched(paint *p, int x0, int y0, int x1, int y1) {
    if (p->x1 < p->x0) {
        p->x0 = (int16_t)x0, p->y0 = (int16_t)y0, p->x1 = (int16_t)x1, p->y1 = (int16_t)y1;
        return;
    }
    p->x0 = (int16_t)(x0 < p->x0 ? x0 : p->x0);
    p->y0 = (int16_t)(y0 < p->y0 ? y0 : p->y0);
    p->x1 = (int16_t)(x1 > p->x1 ? x1 : p->x1);
    p->y1 = (int16_t)(y1 > p->y1 ? y1 : p->y1);
}

bool paint_area(paint *p, int *x0, int *y0, int *x1, int *y1) {
    if (p->x1 < p->x0)
        return false;
    *x0 = p->x0, *y0 = p->y0, *x1 = p->x1, *y1 = p->y1;
    p->x0 = 0;
    p->x1 = -1;
    return true;
}

// The brush from a to b: every pixel at most r away from the line between them, row by row. In a row the two round
// ends and the straight part between them join, so their outermost points are enough.
static void brush(paint *p, float ax, float ay, float bx, float by) {
    const float r = p->r, dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy, rl = r * sqrtf(l2);
    const bool across = fabsf(dx) > 1e-3f, down = fabsf(dy) > 1e-3f;
    const float ix = across ? 1.0f / dx : 0.0f, iy = down ? 1.0f / dy : 0.0f;
    int y0 = (int)ceilf((ay < by ? ay : by) - r), y1 = (int)floorf((ay > by ? ay : by) + r);
    y0 = y0 < PAINT_HEAD ? PAINT_HEAD : y0;
    y1 = y1 > H - 1 ? H - 1 : y1;
    int left = W, right = -1;
    for (int y = y0; y <= y1; y++) {
        const float u = (float)y - ay, v = (float)y - by;
        float lo = 1e9f, hi = -1e9f;
        if (u * u <= r * r) {
            float h = sqrtf(r * r - u * u);
            lo = ax - h;
            hi = ax + h;
        }
        if (v * v <= r * r) {
            float h = sqrtf(r * r - v * v);
            lo = bx - h < lo ? bx - h : lo;
            hi = bx + h > hi ? bx + h : hi;
        }
        if (l2 > 0.01f) {   // between the ends: |cross| <= r l and 0 <= dot <= l^2
            float c0 = -1e9f, c1 = 1e9f;
            if (down) {
                float a = (u * dx - rl) * iy, b = (u * dx + rl) * iy;
                c0 = a < b ? a : b;
                c1 = a < b ? b : a;
            } else if (fabsf(u) > r) {
                c1 = -2e9f;
            }
            if (across) {
                float a = -u * dy * ix, b = (l2 - u * dy) * ix;
                float d0 = a < b ? a : b, d1 = a < b ? b : a;
                c0 = d0 > c0 ? d0 : c0;
                c1 = d1 < c1 ? d1 : c1;
            } else if (u * dy < 0.0f || u * dy > l2) {
                c1 = -2e9f;
            }
            if (c0 <= c1) {
                lo = ax + c0 < lo ? ax + c0 : lo;
                hi = ax + c1 > hi ? ax + c1 : hi;
            }
        }
        if (hi < lo)
            continue;
        int x0 = lo < 0.0f ? 0 : (int)ceilf(lo), x1 = hi > (float)(W - 1) ? W - 1 : (int)floorf(hi);
        if (x1 < x0)
            continue;
        if (p->erase) {
            base(p, x0, y, x1 - x0 + 1);
        } else {
            uint16_t *d = &p->img[y * W];
            for (int x = x0; x <= x1; x++)
                d[x] = p->c;
        }
        left = x0 < left ? x0 : left;
        right = x1 > right ? x1 : right;
    }
    if (right >= left)
        touched(p, left, y0, right, y1);
}

// A stroke runs smoothly through the middles between its points, each point pulling the curve towards itself: the
// touch gives a few dozen points a second, and a quick stroke would show corners.
static void pen_start(paint *p, int x, int y) {
    p->x = (int16_t)x;
    p->y = (int16_t)y;
    p->mx = (float)x;
    p->my = (float)y;
    brush(p, p->mx, p->my, p->mx, p->my);
}

static void pen_to(paint *p, int x, int y) {
    const float cx = p->x, cy = p->y, ex = 0.5f * (cx + (float)x), ey = 0.5f * (cy + (float)y);
    float ax = p->mx, ay = p->my;
    int k = (int)((fabsf(cx - ax) + fabsf(cy - ay) + fabsf(ex - cx) + fabsf(ey - cy)) / 8.0f) + 1;
    k = k > 12 ? 12 : k;
    for (int i = 1; i <= k; i++) {
        float t = (float)i / (float)k, s = 1.0f - t;
        float bx = s * s * p->mx + 2.0f * s * t * cx + t * t * ex, by = s * s * p->my + 2.0f * s * t * cy + t * t * ey;
        brush(p, ax, ay, bx, by);
        ax = bx;
        ay = by;
    }
    p->mx = ex;
    p->my = ey;
    p->x = (int16_t)x;
    p->y = (int16_t)y;
}

static void pen_end(paint *p) {
    brush(p, p->mx, p->my, p->x, p->y);
}

static void pen_set(paint *p, int op, int cw) {
    p->erase = op == OP_ERASER;
    p->c = paint_colour(cw >> 4);
    p->r = k_r[(cw & 15) % PAINT_WIDTHS];
}

// ---------------------------------------------------------------- texts
static uint16_t blend(uint16_t c, uint16_t b, int a) {   // a of 15 parts c
    int r = ((c >> 11) * a + (b >> 11) * (15 - a) + 7) / 15;
    int g = ((c >> 5 & 63) * a + (b >> 5 & 63) * (15 - a) + 7) / 15;
    int l = ((c & 31) * a + (b & 31) * (15 - a) + 7) / 15;
    return (uint16_t)(r << 11 | g << 5 | l);
}

// The glyphs of s from x on, their baseline at y, in the lines y0 to y1; the fonts have 4 bits a pixel, packed.
static int glyphs(uint16_t *img, const lv_font_t *f, int x, int y, int y0, int y1, uint16_t c, const char *s) {
    for (; *s; s++) {
        lv_font_glyph_dsc_t g;
        memset(&g, 0, sizeof g);
        if (!lv_font_get_glyph_dsc(f, &g, (uint8_t)*s, 0))
            continue;
        const uint8_t *bm = img && g.box_w && g.box_h ? lv_font_get_glyph_static_bitmap(&g) : NULL;
        for (int k = 0; bm && k < g.box_w * g.box_h; k++) {
            int a = k & 1 ? bm[k / 2] & 15 : bm[k / 2] >> 4;
            int px = x + g.ofs_x + k % g.box_w, py = y - g.ofs_y - g.box_h + k / g.box_w;
            if (a && px >= 0 && px < W && py >= y0 && py <= y1)
                img[py * W + px] = blend(c, img[py * W + px], a);
        }
        x += g.adv_w;
    }
    return x;
}

int paint_text_w(int size, const char *s) {
    return glyphs(NULL, paint_font(size), 0, 0, 0, 0, 0, s);
}

static void text(paint *p, int x, int y, int cw, const char *s) {
    static const int8_t k_off[8][2] = {{-1, -1}, {0, -1}, {1, -1}, {-1, 0}, {1, 0}, {-1, 1}, {0, 1}, {1, 1}};
    int size = (cw & 15) % PAINT_WIDTHS, o = size + 1;
    o = o > 2 ? 2 : o;
    const lv_font_t *f = paint_font(size);
    uint16_t c = paint_colour(cw >> 4), edge = paint_edge(c);
    int base_y = y + f->line_height - f->base_line, w = paint_text_w(size, s);
    for (int k = 0; k < 8; k++)
        glyphs(p->img, f, x + o * k_off[k][0], base_y + o * k_off[k][1], PAINT_HEAD, H - 1, edge, s);
    glyphs(p->img, f, x, base_y, PAINT_HEAD, H - 1, c, s);
    int x0 = x - o - 2, y0 = y - o, x1 = x + w + o + 2, y1 = y + f->line_height + o;
    x0 = x0 < 0 ? 0 : x0;
    y0 = y0 < PAINT_HEAD ? PAINT_HEAD : y0;
    x1 = x1 > W - 1 ? W - 1 : x1;
    y1 = y1 > H - 1 ? H - 1 : y1;
    if (x0 <= x1 && y0 <= y1)
        touched(p, x0, y0, x1, y1);
}

void paint_head(uint16_t *img, const char *call, const char *loc) {
    const lv_font_t *f = &osw_font_sans_bold_17;
    for (int i = 0; i < W * PAINT_HEAD; i++)
        img[i] = RGB565_(24, 32, 80);
    glyphs(img, f, 6, 14, 0, PAINT_HEAD - 1, RGB565_(255, 220, 80), call);
    glyphs(img, f, W - 6 - glyphs(NULL, f, 0, 0, 0, 0, 0, loc), 14, 0, PAINT_HEAD - 1, 0xFFFFu, loc);
}

// ---------------------------------------------------------------- the list
static void header(const paint *p) {   // the operator's own, whatever the picture had there
    const osw_settings *s = &g_app.set;
    bool call = s->callsign[0] && strcmp(s->callsign, "N0CALL");
    paint_head(p->img, call ? s->callsign : "", call ? s->locator : "");
}

static uint32_t op_len(const paint *p, uint32_t at) {
    if (p->op[at] == OP_TEXT)
        return TEXT_HEAD + p->op[at + 6u];
    uint32_t k = at + STROKE_HEAD;
    while (k < p->n && (int8_t)p->op[k] != END)
        k += 2u;
    return k + 1u - at;
}

static int s16(const uint8_t *b) {
    return (int16_t)(b[0] | b[1] << 8);
}

static void draw_base(paint *p) {
    for (int y = 0; y < H; y++)
        base(p, 0, y, W);
    header(p);
    touched(p, 0, 0, W - 1, H - 1);
}

void paint_poll(paint *p, int points) {
    while (p->busy && points > 0) {
        const uint8_t *b = &p->op[p->at];
        if (p->inside && (int8_t)b[0] == END) {
            pen_end(p);
            p->inside = false;
            p->at++;
        } else if (p->inside) {
            pen_to(p, p->x + (int8_t)b[0], p->y + (int8_t)b[1]);
            p->at += 2u;
            points--;
        } else if (p->at >= p->n) {
            p->busy = false;
        } else if (b[0] == OP_TEXT) {
            char s[PAINT_TEXT_MAX + 1];
            uint32_t n = b[6] < PAINT_TEXT_MAX ? b[6] : PAINT_TEXT_MAX;
            memcpy(s, &b[TEXT_HEAD], n);
            s[n] = '\0';
            text(p, s16(&b[2]), s16(&b[4]), b[1], s);
            p->at += TEXT_HEAD + b[6];
            points -= 50;
        } else {
            pen_set(p, b[0], b[1]);
            pen_start(p, s16(&b[2]), b[4]);
            p->inside = true;
            p->at += STROKE_HEAD;
            points--;
        }
    }
}

bool paint_busy(const paint *p) {
    return p->busy;
}

void paint_begin(paint *p, uint16_t *img, void *mem, size_t len, paint_on on, int arg) {
    memset(p, 0, sizeof *p);
    p->img = img;
    p->op = (uint8_t *)mem;
    p->max = (uint32_t)len;
    p->on = (uint8_t)on;
    p->x1 = -1;
    p->place = -1;
    if (on == PAINT_ON_PLACE) {
        p->place = (int8_t)arg;
        p->seq = pics_seq(arg);
    } else {
        p->colour = (uint16_t)arg;
    }
    draw_base(p);
}

void paint_rebase(paint *p, int place) {
    p->on = PAINT_ON_PLACE;
    p->place = (int8_t)place;
    p->seq = pics_seq(place);
    p->n = p->count = p->at = 0;
    p->full = p->busy = p->inside = false;
}

static int clip(int v, int lo, int hi) {
    return v < lo ? lo : v > hi ? hi : v;
}

bool paint_down(paint *p, int x, int y, int colour, int width) {
    paint_up(p);
    if (p->busy || (colour < 0 && !paint_base_ok(p)))
        return false;
    if (p->n + STROKE_HEAD + 64u > p->max) {
        p->full = true;
        return false;
    }
    x = clip(x, 0, W - 1);
    y = clip(y, 0, H - 1);
    uint8_t *b = &p->op[p->n];
    b[0] = colour < 0 ? OP_ERASER : OP_PEN;
    b[1] = (uint8_t)((colour < 0 ? 0 : colour) << 4 | width);
    b[2] = (uint8_t)x;
    b[3] = (uint8_t)(x >> 8);
    b[4] = (uint8_t)y;
    p->n += STROKE_HEAD;
    p->down = true;
    p->changed = true;
    pen_set(p, b[0], b[1]);
    pen_start(p, x, y);
    return true;
}

void paint_move(paint *p, int x, int y) {
    if (!p->down)
        return;
    x = clip(x, 0, W - 1);
    y = clip(y, 0, H - 1);
    int dx = x - p->x, dy = y - p->y;
    if (dx * dx + dy * dy < 4)   // the touch trembles
        return;
    int k = 1;                   // a step is at most 127 pixels
    while (dx / k > 127 || dx / k < -127 || dy / k > 127 || dy / k < -127)
        k++;
    int x0 = p->x, y0 = p->y;
    for (int i = 1; i <= k; i++) {
        if (p->n + 3u > p->max) {   // no room for this step and the end
            p->full = true;
            paint_up(p);
            return;
        }
        int nx = x0 + dx * i / k, ny = y0 + dy * i / k;
        p->op[p->n++] = (uint8_t)(int8_t)(nx - p->x);
        p->op[p->n++] = (uint8_t)(int8_t)(ny - p->y);
        pen_to(p, nx, ny);
    }
}

void paint_up(paint *p) {
    if (!p->down)
        return;
    p->down = false;
    p->op[p->n++] = (uint8_t)(int8_t)END;
    p->count++;
    pen_end(p);
}

bool paint_text(paint *p, int x, int y, int colour, int size, const char *s) {
    paint_up(p);
    if (p->busy)
        return false;
    size_t n = strlen(s);
    n = n < PAINT_TEXT_MAX ? n : PAINT_TEXT_MAX;
    if (p->n + TEXT_HEAD + n > p->max) {
        p->full = true;
        return false;
    }
    uint8_t *b = &p->op[p->n];
    b[0] = OP_TEXT;
    b[1] = (uint8_t)((colour < 0 ? 0 : colour) << 4 | size);
    b[2] = (uint8_t)x;
    b[3] = (uint8_t)(x >> 8);
    b[4] = (uint8_t)y;
    b[5] = (uint8_t)(y >> 8);
    b[6] = (uint8_t)n;
    memcpy(&b[TEXT_HEAD], s, n);
    p->n += (uint32_t)(TEXT_HEAD + n);
    p->count++;
    p->changed = true;
    char t[PAINT_TEXT_MAX + 1];
    memcpy(t, s, n);
    t[n] = '\0';
    text(p, x, y, b[1], t);
    return true;
}

bool paint_undo(paint *p) {
    paint_up(p);
    if (!p->n || !paint_base_ok(p))
        return false;
    uint32_t at = 0, last = 0;
    while (at < p->n) {
        last = at;
        at += op_len(p, at);
    }
    p->n = last;
    p->count--;
    p->full = false;
    p->changed = true;
    p->at = 0;
    p->inside = false;
    p->busy = true;
    draw_base(p);
    return true;
}

bool paint_full(const paint *p) {
    return p->full;
}

int paint_used_pct(const paint *p) {
    return (int)(p->n * 100u / p->max);
}
