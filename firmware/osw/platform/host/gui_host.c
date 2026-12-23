// SPDX-License-Identifier: MIT
#include "gui_host.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "gui.h"
#include "hal.h"
#include "lvgl.h"

static uint16_t g_fb[GUI_W * GUI_H];
static uint16_t g_draw[GUI_W * 40];   // LVGL renders in bands of 40 rows
static lv_display_t *g_disp;
#define TQ_N 16
static struct {
    int x, y;   // what LVGL has read last
    bool down;
    // Touches LVGL has not read yet, oldest first: a click shorter than one reading, or several clicks between
    // two readings (a slow or hidden browser tab), still count, each of them. A move while held replaces the
    // place of the newest move instead of queueing.
    struct {
        int16_t x, y;
        bool down;
    } q[TQ_N];
    int n;
} g_t;
static uint32_t g_frames;

static void flush(lv_display_t *d, const lv_area_t *a, uint8_t *px) {
    const uint16_t *src = (const uint16_t *)px;
    int w = lv_area_get_width(a);
    for (int y = a->y1; y <= a->y2; y++) {
        memcpy(&g_fb[y * GUI_W + a->x1], src, (size_t)w * sizeof *src);
        src += w;
    }
    g_frames++;
    lv_display_flush_ready(d);
}

static void touch_read(lv_indev_t *i, lv_indev_data_t *d) {
    (void)i;
    if (g_t.n) {
        g_t.x = g_t.q[0].x;
        g_t.y = g_t.q[0].y;
        g_t.down = g_t.q[0].down;
        g_t.n--;
        memmove(&g_t.q[0], &g_t.q[1], sizeof g_t.q[0] * (size_t)g_t.n);
        d->continue_reading = g_t.n > 0;   // LVGL reads the next one at once
    }
    d->point.x = g_t.x;
    d->point.y = g_t.y;
    d->state = g_t.down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void gui_plat_touch(int x, int y, bool down) {
    bool last_down = g_t.n ? g_t.q[g_t.n - 1].down : g_t.down;
    if (down) {
        x = x < 0 ? 0 : x >= GUI_W ? GUI_W - 1 : x;
        y = y < 0 ? 0 : y >= GUI_H ? GUI_H - 1 : y;
    } else {   // letting go keeps the place of the touch
        x = g_t.n ? g_t.q[g_t.n - 1].x : g_t.x;
        y = g_t.n ? g_t.q[g_t.n - 1].y : g_t.y;
        if (!last_down)
            return;
    }
    bool prev_down = g_t.n >= 2 ? g_t.q[g_t.n - 2].down : g_t.down;
    if (down && last_down && prev_down && g_t.n) {   // a move while held: the press itself stays
        g_t.q[g_t.n - 1].x = (int16_t)x;
        g_t.q[g_t.n - 1].y = (int16_t)y;
        return;
    }
    if (g_t.n == TQ_N) {   // LVGL does not read at all: keep the newest
        g_t.n--;
        memmove(&g_t.q[0], &g_t.q[1], sizeof g_t.q[0] * (size_t)g_t.n);
    }
    g_t.q[g_t.n].x = (int16_t)x;
    g_t.q[g_t.n].y = (int16_t)y;
    g_t.q[g_t.n].down = down;
    g_t.n++;
}

uint32_t gui_plat_frames(void) {
    return g_frames;
}

// The panel of the simulator, for the touch calibration: raw X runs down the screen from 3900, raw Y across it from
// 300, as a panel mounted turned would read.
bool gui_plat_touch_raw(int *rx, int *ry) {
    *rx = 3900 - g_t.y * 3500 / (GUI_H - 1);
    *ry = 300 + g_t.x * 3400 / (GUI_W - 1);
    return true;
}

const char *gui_plat_shot(out_t *o, const char *file, bool stream) {
    if (stream) {   // as the board sends it, from the frame buffer in bands of 20 rows
        if (!o)
            return "a stream needs an answer to go into";
        gui_shot_begin(o);
        for (int y = 0; y < GUI_H; y += 20)
            gui_shot_band(o, 0, y, GUI_W, GUI_H - y < 20 ? GUI_H - y : 20, gui_host_fb() + y * GUI_W);
        gui_shot_end(o);
        return NULL;
    }
    const char *f = file ? file : "osw-screen.png";
    if (!gui_host_png(f))
        return "the PNG file could not be written";
    if (o)
        out_str(o, "file", f);
    return NULL;
}

void gui_host_init(void) {
    lv_init();
    lv_tick_set_cb(hal_ms);
    g_disp = lv_display_create(GUI_W, GUI_H);
    lv_display_set_color_format(g_disp, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(g_disp, g_draw, NULL, sizeof g_draw, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(g_disp, flush);
    lv_indev_t *t = lv_indev_create();
    lv_indev_set_type(t, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(t, touch_read);
    gui_init();
}

const uint16_t *gui_host_fb(void) {
    return g_fb;
}

void gui_host_rgba(uint8_t *out) {
    for (int i = 0; i < GUI_W * GUI_H; i++) {
        uint16_t c = g_fb[i];
        int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
        out[4 * i + 0] = (uint8_t)(r << 3 | r >> 2);
        out[4 * i + 1] = (uint8_t)(g << 2 | g >> 4);
        out[4 * i + 2] = (uint8_t)(b << 3 | b >> 2);
        out[4 * i + 3] = 255;
    }
}

// ---------------------------------------------------------------- PNG, uncompressed (stored deflate blocks)
static uint32_t g_crc[256];

static uint32_t crc(uint32_t c, const uint8_t *p, size_t n) {
    if (!g_crc[1])
        for (uint32_t i = 0; i < 256; i++) {
            uint32_t v = i;
            for (int k = 0; k < 8; k++)
                v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1;
            g_crc[i] = v;
        }
    c = ~c;
    while (n--)
        c = g_crc[(c ^ *p++) & 0xFF] ^ (c >> 8);
    return ~c;
}

static void be32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v >> 24);
    p[1] = (uint8_t)(v >> 16);
    p[2] = (uint8_t)(v >> 8);
    p[3] = (uint8_t)v;
}

static bool chunk(FILE *f, const char *type, const uint8_t *data, uint32_t n) {
    uint8_t h[8];
    be32(h, n);
    memcpy(h + 4, type, 4);
    uint32_t c = crc(crc(0, h + 4, 4), data, n);
    uint8_t t[4];
    be32(t, c);
    return fwrite(h, 1, 8, f) == 8 && (n == 0 || fwrite(data, 1, n, f) == n) && fwrite(t, 1, 4, f) == 4;
}

bool gui_host_png(const char *path) {
    const size_t row = 1 + GUI_W * 3, raw = row * GUI_H, nblk = (raw + 65534) / 65535;
    const size_t zn = 2 + raw + 5 * nblk + 4;
    uint8_t *z = malloc(zn), *img = malloc(raw);
    if (!z || !img) {
        free(z);
        free(img);
        return false;
    }
    for (int y = 0; y < GUI_H; y++) {
        uint8_t *p = img + (size_t)y * row;
        *p++ = 0;   // no filter
        for (int x = 0; x < GUI_W; x++) {
            uint16_t c = g_fb[y * GUI_W + x];
            int r = (c >> 11) & 31, g = (c >> 5) & 63, b = c & 31;
            *p++ = (uint8_t)(r << 3 | r >> 2);
            *p++ = (uint8_t)(g << 2 | g >> 4);
            *p++ = (uint8_t)(b << 3 | b >> 2);
        }
    }
    size_t o = 0;
    z[o++] = 0x78;
    z[o++] = 0x01;
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < raw; i++) {
        a = (a + img[i]) % 65521u;
        b = (b + a) % 65521u;
    }
    for (size_t done = 0; done < raw;) {
        size_t n = raw - done > 65535 ? 65535 : raw - done;
        z[o++] = done + n == raw;   // the last block
        z[o++] = (uint8_t)n;
        z[o++] = (uint8_t)(n >> 8);
        z[o++] = (uint8_t)~n;
        z[o++] = (uint8_t)(~n >> 8);
        memcpy(z + o, img + done, n);
        o += n;
        done += n;
    }
    be32(z + o, (b << 16) | a);
    o += 4;
    uint8_t ihdr[13];
    be32(ihdr, GUI_W);
    be32(ihdr + 4, GUI_H);
    ihdr[8] = 8;    // bits per channel
    ihdr[9] = 2;    // RGB
    ihdr[10] = ihdr[11] = ihdr[12] = 0;
    static const uint8_t sig[8] = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n'};
    FILE *f = fopen(path, "wb");
    bool ok = f && fwrite(sig, 1, 8, f) == 8 && chunk(f, "IHDR", ihdr, 13) && chunk(f, "IDAT", z, (uint32_t)o) &&
              chunk(f, "IEND", NULL, 0);
    if (f)
        ok = fclose(f) == 0 && ok;
    free(z);
    free(img);
    return ok;
}
