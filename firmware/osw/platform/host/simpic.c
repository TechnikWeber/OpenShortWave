// The simulated SSTV station's pictures, see simpic.h.
// SPDX-License-Identifier: MIT
#include "simpic.h"

#include <math.h>
#include <string.h>

#include "sstv.h"

#define W SSTV_W
#define H SSTV_H
#define TOP 16

typedef struct {
    float r, g, b;   // 0 to 255
} rgb;

static uint16_t pack(rgb c) {
    int r = (int)(c.r * 31.0f / 255.0f + 0.5f), g = (int)(c.g * 63.0f / 255.0f + 0.5f);
    int b = (int)(c.b * 31.0f / 255.0f + 0.5f);
    r = r < 0 ? 0 : r > 31 ? 31 : r;
    g = g < 0 ? 0 : g > 63 ? 63 : g;
    b = b < 0 ? 0 : b > 31 ? 31 : b;
    return (uint16_t)(r << 11 | g << 5 | b);
}

static rgb mix(rgb a, rgb b, float t) {
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return (rgb){a.r + t * (b.r - a.r), a.g + t * (b.g - a.g), a.b + t * (b.b - a.b)};
}

static void dot(uint16_t *img, int x, int y, rgb c) {
    if (x >= 0 && x < W && y >= 0 && y < H)
        img[y * W + x] = pack(c);
}

static void bar(uint16_t *img, int x0, int y0, int x1, int y1, rgb c) {
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++)
            dot(img, x, y, c);
}

static void line(uint16_t *img, float x0, float y0, float x1, float y1, float w, rgb c) {
    int n = (int)(2.0f * hypotf(x1 - x0, y1 - y0)) + 1;
    for (int i = 0; i <= n; i++) {
        float t = (float)i / (float)n, x = x0 + t * (x1 - x0), y = y0 + t * (y1 - y0);
        for (float dy = -0.5f * w; dy < 0.5f * w; dy += 1.0f)
            for (float dx = -0.5f * w; dx < 0.5f * w; dx += 1.0f)
                dot(img, (int)floorf(x + dx + 0.5f), (int)floorf(y + dy + 0.5f), c);
    }
}

// ---------------------------------------------------------------- letters of 5 x 7 dots, a byte a row
static const struct {
    char c;
    uint8_t row[7];
} k_font[] = {
    {'0', {14, 17, 19, 21, 25, 17, 14}}, {'1', {4, 12, 4, 4, 4, 4, 14}}, {'2', {14, 17, 1, 2, 4, 8, 31}},
    {'3', {31, 2, 4, 2, 1, 17, 14}}, {'4', {2, 6, 10, 18, 31, 2, 2}}, {'5', {31, 16, 30, 1, 1, 17, 14}},
    {'6', {6, 8, 16, 30, 17, 17, 14}}, {'7', {31, 1, 2, 4, 8, 8, 8}}, {'8', {14, 17, 17, 14, 17, 17, 14}},
    {'9', {14, 17, 17, 15, 1, 2, 12}}, {'A', {14, 17, 17, 31, 17, 17, 17}}, {'B', {30, 17, 17, 30, 17, 17, 30}},
    {'C', {14, 17, 16, 16, 16, 17, 14}}, {'D', {28, 18, 17, 17, 17, 18, 28}}, {'E', {31, 16, 16, 30, 16, 16, 31}},
    {'F', {31, 16, 16, 30, 16, 16, 16}}, {'G', {14, 17, 16, 23, 17, 17, 15}}, {'H', {17, 17, 17, 31, 17, 17, 17}},
    {'I', {14, 4, 4, 4, 4, 4, 14}}, {'J', {7, 2, 2, 2, 2, 18, 12}}, {'K', {17, 18, 20, 24, 20, 18, 17}},
    {'L', {16, 16, 16, 16, 16, 16, 31}}, {'M', {17, 27, 21, 21, 17, 17, 17}}, {'N', {17, 17, 25, 21, 19, 17, 17}},
    {'O', {14, 17, 17, 17, 17, 17, 14}}, {'P', {30, 17, 17, 30, 16, 16, 16}}, {'Q', {14, 17, 17, 17, 21, 18, 13}},
    {'R', {30, 17, 17, 30, 20, 18, 17}}, {'S', {15, 16, 16, 14, 1, 1, 30}}, {'T', {31, 4, 4, 4, 4, 4, 4}},
    {'U', {17, 17, 17, 17, 17, 17, 14}}, {'V', {17, 17, 17, 17, 17, 10, 4}}, {'W', {17, 17, 17, 21, 21, 21, 10}},
    {'X', {17, 17, 10, 4, 10, 17, 17}}, {'Y', {17, 17, 17, 10, 4, 4, 4}}, {'Z', {31, 1, 2, 4, 8, 16, 31}},
    {'/', {0, 1, 2, 4, 8, 16, 0}}, {'-', {0, 0, 0, 31, 0, 0, 0}}, {'.', {0, 0, 0, 0, 0, 12, 12}},
};

static void text(uint16_t *img, int x, int y, int size, rgb c, const char *s) {   // size: pixels a dot
    for (; *s; s++, x += 6 * size)
        for (unsigned i = 0; i < sizeof k_font / sizeof k_font[0]; i++)
            if (k_font[i].c == *s)
                for (int r = 0; r < 7; r++)
                    for (int b = 0; b < 5; b++)
                        if (k_font[i].row[r] >> (4 - b) & 1)
                            bar(img, x + b * size, y + r * size, x + (b + 1) * size, y + (r + 1) * size, c);
}

// ---------------------------------------------------------------- the pictures
static const rgb k_white = {255, 255, 255}, k_black = {0, 0, 0};

static void card(uint16_t *img) {   // colour bars, grey steps, three ramps, lines ever finer, a circle
    static const rgb k_bar[8] = {{255, 255, 255}, {255, 255, 0}, {0, 255, 255}, {0, 255, 0},
                                 {255, 0, 255}, {255, 0, 0}, {0, 0, 255}, {0, 0, 0}};
    for (int y = TOP; y < H; y++)
        for (int x = 0; x < W; x++) {
            rgb c = {96, 96, 96};
            if (y < 100) {
                c = mix(k_black, k_bar[x / 40], 0.75f);
            } else if (y < 124) {
                float v = (float)(x / 20) * 17.0f;
                c = (rgb){v, v, v};
            } else if (y < 172) {
                float v = (float)x * 255.0f / (W - 1);
                c = y < 140 ? (rgb){v, 0, 0} : y < 156 ? (rgb){0, v, 0} : (rgb){0, 0, v};
            } else if (y < 212) {
                static const int step[4] = {10, 5, 3, 2};   // pixels a line
                c = x / step[x / 80] & 1 ? k_white : k_black;
            }
            dot(img, x, y, c);
        }
    for (int i = 0; i < 1440; i++) {
        float a = (float)i * 0.0043633f;
        for (int k = 0; k < 3; k++)
            dot(img, (int)(160.0f + (76.0f + (float)k) * cosf(a)), (int)(134.0f + (76.0f + (float)k) * sinf(a)),
                k_white);
    }
    text(img, 97, 215, 3, k_white, "SSTV 14");
}

static void sunset(uint16_t *img) {
    const rgb top = {28, 30, 92}, mid = {232, 104, 62}, low = {255, 208, 116}, sea = {16, 26, 58};
    for (int y = TOP; y < H; y++)
        for (int x = 0; x < W; x++) {
            float d = hypotf((float)x - 214.0f, (float)y - 132.0f);
            rgb c;
            if (y < 160) {
                float t = (float)(y - TOP) / 144.0f;
                c = t < 0.6f ? mix(top, mid, t / 0.6f) : mix(mid, low, (t - 0.6f) / 0.4f);
                c = d < 25.0f ? (rgb){255, 244, 200} : mix((rgb){255, 220, 150}, c, 0.45f + (d - 25.0f) / 70.0f);
            } else {   // the sun on the waves
                float t = (float)(y - 160) / 96.0f, w = 14.0f + 60.0f * t;
                float wave = sinf(0.9f * (float)y + 0.05f * (float)x + 2.0f * sinf(0.11f * (float)x + 0.5f * (float)y));
                float s = (1.0f - fabsf((float)x - 214.0f) / w) * (0.55f + 0.45f * wave);
                c = mix(mix((rgb){150, 74, 72}, sea, 0.35f + t), low, s);
            }
            dot(img, x, y, c);
        }
    for (int y = 0; y < 62; y++) {   // a sailing boat
        int w = y * 30 / 62;
        bar(img, 92 - w, 108 + y, 90, 109 + y, (rgb){244, 236, 226});
        bar(img, 95, 114 + y * 9 / 10, 95 + w * 2 / 3, 115 + y * 9 / 10, (rgb){226, 84, 70});
    }
    for (int y = 0; y < 14; y++)
        bar(img, 58 + y, 173 + y, 130 - y, 174 + y, (rgb){52, 28, 24});
}

static void hills(uint16_t *img) {
    static const struct {
        float y, a, f, p;
        rgb c;
    } k[3] = {{118, 26, 0.030f, 0.4f, {126, 146, 178}}, {150, 20, 0.045f, 2.1f, {82, 116, 112}},
              {194, 13, 0.027f, 4.4f, {52, 104, 48}}};
    for (int y = TOP; y < H; y++)
        for (int x = 0; x < W; x++) {
            rgb c = mix((rgb){62, 128, 214}, (rgb){206, 228, 244}, (float)(y - TOP) / 130.0f);
            float fx = (float)x;
            float cl = sinf(0.021f * fx + 1.0f) + 0.6f * sinf(0.057f * fx) - fabsf((float)y - 52.0f) / 11.0f;
            c = mix(c, k_white, cl * 0.8f);
            for (int i = 0; i < 3; i++) {
                float ridge = k[i].y - k[i].a * sinf(k[i].f * fx + k[i].p) -
                              0.35f * k[i].a * sinf(3.7f * k[i].f * fx + 1.3f * k[i].p);
                if ((float)y >= ridge) {
                    c = k[i].c;
                    if (i == 0 && (float)y < ridge + 9.0f && ridge < 116.0f)
                        c = (rgb){240, 244, 250};   // snow
                    c = mix(c, k_black, 0.0022f * ((float)y - ridge));
                }
            }
            dot(img, x, y, c);
        }
    const rgb steel = {60, 62, 70};
    line(img, 236, 60, 228, 214, 2, steel);   // a lattice tower with a beam
    line(img, 236, 60, 244, 214, 2, steel);
    for (int i = 0; i < 9; i++) {
        float y0 = 70.0f + 16.0f * (float)i, a = 0.052f * (y0 - 60.0f), b = 0.052f * (y0 - 44.0f);
        line(img, 236 - a, y0, 236 + b, y0 + 16.0f, 1, steel);
        line(img, 236 + a, y0, 236 - b, y0 + 16.0f, 1, steel);
    }
    line(img, 190, 58, 282, 58, 3, steel);
    static const int k_el[4][2] = {{192, 17}, {222, 15}, {250, 14}, {280, 13}};
    for (int i = 0; i < 4; i++)
        line(img, (float)(k_el[i][0] - k_el[i][1] / 3), (float)(58 - k_el[i][1]), (float)(k_el[i][0] + k_el[i][1] / 3),
             (float)(58 + k_el[i][1]), 2, (rgb){190, 40, 34});
    bar(img, 60, 184, 118, 222, (rgb){232, 222, 200});   // a hut
    for (int y = 0; y < 24; y++)
        bar(img, 89 - 36 * y / 24, 162 + y, 90 + 36 * y / 24, 163 + y, (rgb){160, 58, 40});
    bar(img, 70, 196, 84, 208, (rgb){250, 214, 96});
    bar(img, 95, 194, 109, 222, (rgb){104, 66, 40});
}

void simpic_head(uint16_t *img, const char *left, const char *right) {
    bar(img, 0, 0, W, TOP, (rgb){24, 32, 72});
    text(img, 6, 1, 2, (rgb){255, 220, 80}, left);
    text(img, W - 6 - 12 * (int)strlen(right), 1, 2, k_white, right);
}

void simpic_draw(int k, const char *call, uint16_t *img) {
    memset(img, 0, (size_t)W * H * sizeof *img);
    void (*const draw[SIMPIC_N])(uint16_t *) = {card, sunset, hills};
    draw[k % SIMPIC_N](img);
    simpic_head(img, call, "SIMULATOR");
}
