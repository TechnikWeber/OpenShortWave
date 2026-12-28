// SSTV (sstv.c): the table against another encoder's tones (pySSTV, sstv_ref.h), and those tones through the receiver;
// the sender's times; every mode sent and received again through a channel as narrow as a radio's, clean, and in noise
// with the dial 100 Hz off and the clocks 100 ppm apart; the start missed, the sender broken off, a gap in its sound;
// headers in noise, noise alone, a code of a mode that is not here. With OSW_WAV_DIR set, a transmission of every mode
// is written there as a WAV file, for the SSTV program on a PC.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "simpic.h"
#include "sstv.h"
#include "sstv_ref.h"
#include "test.h"
#include "util.h"

#define FS 15625.0f
#define AMP 0.25f
#define TWO_PI_F 6.2831853f
#define NT 95                // the channel: 300 to 2700 Hz
#define PX (SSTV_W * SSTV_H)

static uint16_t g_img[PX], g_out[PX];
static sstv_rx g_r;

static struct {
    float h[NT], x[2 * NT];
    int i;
    float ph, sigma, off;    // the tone's phase, the noise, the tuning error [Hz]
    uint32_t rng;
} C;

static float uni(void) {
    C.rng ^= C.rng << 13;
    C.rng ^= C.rng >> 17;
    C.rng ^= C.rng << 5;
    return ((float)(C.rng >> 8) + 0.5f) / 16777216.0f;
}

static void channel(float snr_db, float off_hz) {   // the noise in 2500 Hz; 99 dB: none
    float keep = C.h[NT / 2];
    uint32_t rng = C.rng ? C.rng : 2463534242u;
    if (keep == 0.0f)
        for (int k = 0; k < NT; k++) {
            float d = (float)(k - NT / 2), w = 0.54f + 0.46f * cosf(TWO_PI_F * d / (float)NT);
            float a = TWO_PI_F * 1200.0f / FS * d;
            C.h[k] = 4.0f * 1200.0f / FS * (k == NT / 2 ? 1.0f : sinf(a) / a) * w * cosf(TWO_PI_F * 1500.0f / FS * d);
        }
    memset(C.x, 0, sizeof C.x);
    C.i = 0;
    C.ph = 0.0f;
    C.rng = rng;
    C.off = off_hz;
    C.sigma = snr_db > 90.0f ? 0.0f : sqrtf(0.5f * AMP * AMP * (0.5f * FS / 2500.0f) * powf(10.0f, -0.1f * snr_db));
}

static void hear(float hz) {   // a sample of this tone (0: silence) to the receiver
    float x = 0.0f;
    if (hz > 0.0f) {
        C.ph += TWO_PI_F * (hz + C.off) / FS;
        C.ph -= C.ph > TWO_PI_F ? TWO_PI_F : 0.0f;
        x = AMP * sinf(C.ph);
    }
    if (C.sigma > 0.0f)
        x += C.sigma * sqrtf(-2.0f * logf(uni())) * cosf(TWO_PI_F * uni());
    C.i = C.i ? C.i - 1 : NT - 1;
    C.x[C.i] = C.x[C.i + NT] = x;
    float y = 0.0f;
    for (int k = 0; k < NT; k++)
        y += C.h[k] * C.x[C.i + k];
    sstv_rx_feed(&g_r, &y, 1);
}

static void quiet(float s) {
    for (int i = 0; i < (int)(s * FS); i++)
        hear(0.0f);
}

// ---------------------------------------------------------------- against pySSTV
static uint32_t part_ns(const sstv_part *p) {
    return p->what >= SSTV_G ? p->ns * SSTV_W : p->ns;
}

static void bars(const sstv_ref *f) {   // pySSTV's picture as RGB565
    static const uint8_t k[8][3] = {{230, 230, 230}, {210, 200, 40}, {50, 190, 200}, {40, 170, 50},
                                    {190, 60, 180}, {200, 40, 40}, {40, 50, 190}, {30, 30, 30}};
    for (int i = 0; i < PX; i++) {
        const uint8_t *c = k[i / SSTV_W < f->lines / 2 ? i % SSTV_W / 40 : 7 - i % SSTV_W / 40];
        g_img[i] = (uint16_t)((c[0] * 31 + 127) / 255 << 11 | (c[1] * 63 + 127) / 255 << 5 | (c[2] * 31 + 127) / 255);
    }
}

static void ref_table(const sstv_ref *f) {
    const sstv_mode *m = sstv_get(f->id);
    sstv_part p;
    int line, bad = 0;
    for (uint32_t i = 0; i < 13; i++)
        bad += !sstv_step(m, i, &p, &line) || p.hz * 10 != f->head[i].dhz || p.ns != f->head[i].ns || line != -1;
    CHECK(m->lines == f->lines && m->per == f->per && bad == 0,
          "%s: %d lines, the header as pySSTV sends it (%d differ)", m->name, m->lines, bad);
    // the pulses and the scans begin and the cycle ends at the same times; the tones in the middle of each bar
    bars(f);
    uint32_t t = 0, total = 0;
    for (int i = 0; i < f->n; i++)
        total += f->cycle[0][i].ns;
    int marks = 0, tones = 0;
    bad = 0;
    float far = 0.0f;
    for (int i = 0; i < m->n; t += part_ns(&m->part[i]), i++) {
        const sstv_part *q = &m->part[i];
        uint32_t u = 0;
        int k = 0;
        while (k < f->n && u + 20u < t)   // rounded to ns
            u += f->cycle[0][k++].ns;
        if (q->what == SSTV_TONE)
            continue;
        marks++;
        bad += k == f->n || u > t + 20u || (q->what == SSTV_PULSE && (f->cycle[0][k].dhz != 12000 ||
                                                                      f->cycle[0][k].ns != q->ns));
        if (q->what < SSTV_G || m->per == 2)   // Robot 36: pySSTV's brightness runs from 0 to 255
            continue;
        sstv_tx x;
        sstv_tx_init(&x, f->id, g_img, 64000);
        x.i = 13u + (m->lead_ns ? 1u : 0u) + (uint32_t)i;
        x.left_ns = 0;   // from the scan on
        x.p.what = SSTV_TONE;
        x.i--;
        for (int b = 0; b < 8; b++, tones++) {
            uint32_t n = (uint32_t)((40.0f * ((float)b + 0.5f)) * (float)q->ns / 64000.0f);
            sstv_tx y = x;
            float hz = 0.0f;
            for (uint32_t s = 0; s <= n; s++)
                hz = sstv_tx_hz(&y);
            float d = fabsf(hz - 0.1f * (float)f->cycle[0][k + b].dhz);
            far = d > far ? d : far;
        }
    }
    CHECK(bad == 0 && t == sstv_cycle_ns(m) && labs((long)t - (long)total) < 20,
          "%s: %d pulses and scans begin where pySSTV has them, a cycle of %.3f ms (%d differ)", m->name, marks,
          t * 1e-6, bad);
    if (m->per == 1)
        CHECK(tones == 24 && far < 14.0f, "%s: the tones of the bars within %.1f Hz (RGB565 rounds by 13)", m->name,
              (double)far);
}

static int off_by(uint16_t c, const uint8_t want[3]) {   // the largest difference of a colour
    int r = c >> 11, g = c >> 5 & 63, b = c & 31;
    int d[3] = {abs((r << 3 | r >> 2) - want[0]), abs((g << 2 | g >> 4) - want[1]), abs((b << 3 | b >> 2) - want[2])};
    return d[0] > d[1] ? (d[0] > d[2] ? d[0] : d[2]) : d[1] > d[2] ? d[1] : d[2];
}

static void ref_heard(const sstv_ref *f) {   // 16 lines of the upper half and 16 of the lower half
    const sstv_mode *m = sstv_get(f->id);
    channel(99.0f, 0.0f);
    memset(g_out, 0, sizeof g_out);
    sstv_rx_init(&g_r, g_out);
    quiet(0.3f);
    double left = 0.0;   // of a sample
    for (int c = -1; c < 32 / f->per; c++) {
        const sstv_tone *t = c < 0 ? f->head : f->cycle[c >= 16 / f->per];
        for (int i = 0; i < (c < 0 ? 13 : f->n); i++)
            for (left += (double)t[i].ns / 64000.0; left >= 1.0; left -= 1.0)
                hear(0.1f * (float)t[i].dhz);
    }
    quiet(0.1f);
    int worst = 0, wl = 0, wb = 0;
    for (int l = 2; l < 30; l++)
        for (int b = 0; b < 8 && l != 15 && l != 16; b++) {
            int d = off_by(g_out[l * SSTV_W + 40 * b + 20], f->bar[l < 16 ? b : 7 - b]);
            if (d > worst) {
                worst = d;
                wl = l;
                wb = b;
            }
        }
    CHECK(g_r.state == SSTV_PICTURE && g_r.id == f->id && g_r.line >= 31 && worst <= 9,
          "pySSTV's %s received: %s, %d lines, the bars within %d of 255 (line %d, bar %d)", m->name,
          g_r.id >= 0 ? sstv_get(g_r.id)->name : "nothing", g_r.line, worst, wl, wb);
}

// ---------------------------------------------------------------- the sender alone
static void wav(int id) {   // 12 kHz, 16 bits
    const char *dir = getenv("OSW_WAV_DIR");
    if (!dir)
        return;
    char path[512];
    snprintf(path, sizeof path, "%s/sstv-%s.wav", dir, sstv_get(id)->key);
    FILE *f = fopen(path, "wb");
    CHECK(f != NULL, "%s", path);
    if (!f)
        return;
    uint32_t n = 12u * (sstv_ms(sstv_get(id)) + 1000u), v[11] = {0x46464952u, 36u + 2u * n, 0x45564157u, 0x20746d66u,
                                                                16u, 0x00010001u, 12000u, 24000u, 0x00100002u,
                                                                0x61746164u, 2u * n};
    fwrite(v, 4, 11, f);
    sstv_tx t;
    sstv_tx_init(&t, id, g_img, 83333);
    double ph = 0.0;
    for (uint32_t i = 0; i < n; i++) {
        t.dt_ns = i % 3 ? 83333u : 83334u;
        float hz = i < 6000u ? 0.0f : sstv_tx_hz(&t);
        ph = fmod(ph + 6.283185307179586 * (double)hz / 12000.0, 6.283185307179586);
        int16_t s = (int16_t)lround(hz > 0.0f ? 24000.0 * sin(ph) : 0.0);
        fwrite(&s, 2, 1, f);
    }
    fclose(f);
    printf("  %s\n", path);
}

static void sender(int id) {
    const sstv_mode *m = sstv_get(id);
    sstv_tx t;
    sstv_part p;
    int line;
    uint64_t ns = 0;
    for (uint32_t i = 0; sstv_step(m, i, &p, &line); i++)
        ns += part_ns(&p);
    sstv_tx_init(&t, id, g_img, 64000);
    uint32_t n = 0;
    float lo = 1e9f, hi = 0.0f;
    while (!t.end) {
        float hz = sstv_tx_hz(&t);
        if (t.end && hz == 0.0f)
            break;
        n++;
        lo = hz < lo ? hz : lo;
        hi = hz > hi ? hz : hi;
    }
    CHECK(llabs((long long)n * 64000 - (long long)ns) <= 64000 && labs((long)(ns / 1000000u) - (long)sstv_ms(m)) <= 1,
          "%s: %u samples, %.1f ms (%u ms by the table)", m->name, (unsigned)n, (double)ns * 1e-6,
          (unsigned)sstv_ms(m));
    CHECK(lo >= 1100.0f && hi <= 2300.0f, "%s: tones from %.0f to %.0f Hz", m->name, (double)lo, (double)hi);
    CHECK(sstv_tx_hz(&t) == 0.0f, "%s: silence after its end", m->name);
    wav(id);
}

// ---------------------------------------------------------------- through the channel
typedef struct {
    float snr_db, off_hz, ppm;
    float from_s, to_s;     // what is heard of the transmission (by hand from from_s on if it is not 0)
    float gap_at, gap_s;    // the sender stands still here
    float after_s;          // noise after it
} way;

static void send(int id, const way *w) {
    sstv_tx t;
    channel(w->snr_db, w->off_hz);
    memset(g_out, 0, sizeof g_out);
    sstv_rx_init(&g_r, g_out);
    quiet(0.25f);
    sstv_tx_init(&t, id, g_img, 64000);
    double dt = 64000.0 / (1.0 + 1e-6 * (double)w->ppm), left = 0.0;   // a sample of ours in the sender's time
    float s = 0.0f, to = w->to_s > 0.0f ? w->to_s : 1e9f;
    bool hand = w->from_s > 0.0f, gap = false;
    for (uint32_t i = 0; !t.end && s < to; i++, s = (float)i / FS) {
        if (w->gap_s > 0.0f && !gap && s >= w->gap_at) {
            quiet(w->gap_s);
            gap = true;
        }
        left += dt;
        t.dt_ns = (uint32_t)left;
        left -= t.dt_ns;
        float hz = sstv_tx_hz(&t);
        if (s < w->from_s)
            continue;
        if (hand) {
            sstv_rx_start(&g_r, id);
            hand = false;
        }
        hear(hz);
    }
    quiet(w->after_s > 0.0f ? w->after_s : 0.1f);
}

// The mean difference of the colours in lines a to b of what was received, the lines from + a to from + b of the picture
static float error(int a, int b, int from) {
    double e = 0.0;
    for (int i = a * SSTV_W; i < b * SSTV_W; i++) {
        uint16_t p = g_img[i + from * SSTV_W], q = g_out[i];
        e += abs((p >> 11) - (q >> 11)) * (255.0 / 31.0) + abs((p >> 5 & 63) - (q >> 5 & 63)) * (255.0 / 63.0) +
             abs((p & 31) - (q & 31)) * (255.0 / 31.0);
    }
    return (float)(e / (3.0 * (double)((b - a) * SSTV_W)));
}

static int found(int lines, int all) {   // by hand: which line of the picture the first one is
    float best = 1e9f;
    int f = 0;
    for (int from = 0; from + lines <= all; from++) {
        float e = error(lines / 4, lines / 4 + 12, from);
        if (e < best) {
            best = e;
            f = from;
        }
    }
    return f;
}

static void through(void) {
    static const float k_clean[SSTV_MODES] = {2, 3.5f, 2, 3, 4}, k_noisy[SSTV_MODES] = {10, 11, 10, 11, 15};
    printf("  the colours of the pictures received, off by so much of 255 on average:\n");
    for (int id = 0; id < SSTV_MODES; id++) {
        const sstv_mode *m = sstv_get(id);
        simpic_draw(2, "Q1TV", g_img);
        send(id, &(way){.snr_db = 99.0f});
        float e = error(0, m->lines, 0);
        CHECK(g_r.state == SSTV_DONE && g_r.id == id && g_r.line == m->lines && e < k_clean[id],
              "%s sent and received: %d lines, the colours off by %.2f of 255", m->name, g_r.line, (double)e);
        simpic_draw(1, "Q1TV", g_img);
        send(id, &(way){.snr_db = 10.0f, .off_hz = 100.0f, .ppm = 100.0f});
        float en = error(0, m->lines, 0);
        CHECK(g_r.state == SSTV_DONE && g_r.id == id && g_r.line == m->lines && en < k_noisy[id],
              "%s at 10 dB, 100 Hz off, clocks 100 ppm apart: %d lines, off by %.2f", m->name, g_r.line, (double)en);
        CHECK(fabsf(g_r.ppm - 100.0f) < 3.0f && fabsf(g_r.snr_db - 10.0f) < 2.0f, "%s: clocks %.1f ppm apart, %.1f dB",
              m->name, (double)g_r.ppm, (double)g_r.snr_db);
        printf("  %-9s clean %.1f; 10 dB, 100 Hz off, clocks 100 ppm apart %.1f (found %.1f ppm, %.1f dB)\n", m->name,
               (double)e, (double)en, (double)g_r.ppm, (double)g_r.snr_db);
    }
}

static void disturbed(void) {
    simpic_draw(2, "Q1TV", g_img);
    static const int k[3] = {SSTV_M2, SSTV_S2, SSTV_R36};
    static const float k_max[3] = {13.0f, 12.0f, 14.5f};
    for (int i = 0; i < 3; i++) {
        const sstv_mode *m = sstv_get(k[i]);
        float far = k_max[i], w[3];
        // by hand, 12.3 s after its start (Robot 36: in an odd line), 80 Hz off; the sender's end is found
        send(k[i], &(way){.snr_db = 15.0f, .off_hz = -80.0f, .ppm = -50.0f, .from_s = 12.3f, .after_s = 14.0f});
        int most = m->lines - (int)(11.4f * 1e9f * m->per / (float)sstv_cycle_ns(m)), n = g_r.line - 1;
        int from = n > 60 ? found(n, m->lines) : 0;
        float e = n > 60 ? error(2, n - 2, from) : 99.0f;
        CHECK(g_r.state == SSTV_LOST && g_r.by_hand && g_r.line > most - 12 && g_r.line <= most + 2 && e < far,
              "%s by hand after 12.3 s: %d of the last %d lines, from line %d on, off by %.2f, then its end", m->name,
              g_r.line, most, from, (double)e);
        w[0] = e;
        // broken off after 20 s: over 10 s later the receiver ends the picture, and the noise below it goes
        send(k[i], &(way){.snr_db = 15.0f, .to_s = 20.0f, .after_s = 15.0f});
        most = (int)(19.09f * 1e9f * m->per / (float)sstv_cycle_ns(m)) + 1;
        e = w[1] = error(0, most - 2, 0);
        int black = 0;
        for (int p = (most + 6) * SSTV_W; p < PX; p++)
            black += g_out[p] == 0;
        CHECK(g_r.state == SSTV_LOST && g_r.line >= most - 1 && g_r.line <= most + 6 && e < far &&
                  black == PX - (most + 6) * SSTV_W,
              "%s broken off in line %d: %d kept, off by %.2f, black below", m->name, most, g_r.line, (double)e);
        // the sender's sound stands still for 25 ms after 10 s: a few lines later the picture goes on
        send(k[i], &(way){.snr_db = 15.0f, .gap_at = 10.0f, .gap_s = 0.025f});
        int at = (int)(9.09f * 1e9f * m->per / (float)sstv_cycle_ns(m));
        e = w[2] = error(at + 14, m->lines, 0);
        CHECK(g_r.state == SSTV_DONE && g_r.line == m->lines && e < far,
              "%s with a gap of 25 ms in line %d: 14 lines later off by %.2f", m->name, at, (double)e);
        printf("  %-9s at 15 dB: by hand %.1f, broken off %.1f, after a gap %.1f\n", m->name, (double)w[0],
               (double)w[1], (double)w[2]);
    }
}

static void headers(void) {
    int right = 0, n = 25;
    float df = 0.0f;
    for (int i = 0; i < n; i++) {
        int id = i % SSTV_MODES;
        channel(1.0f, (uni() - 0.5f) * 400.0f);
        sstv_rx_init(&g_r, g_out);
        quiet(0.2f + 0.1f * uni());
        sstv_tx t;
        sstv_tx_init(&t, id, g_img, 64000);
        for (int k = 0; k < (int)(1.0f * FS); k++)
            hear(sstv_tx_hz(&t));
        right += g_r.state == SSTV_PICTURE && g_r.id == id;
        df = osw_maxf(df, fabsf(g_r.off_hz - C.off));
    }
    CHECK(right == n && df < 4.0f, "headers at 1 dB, up to 200 Hz off: %d of %d found, the tuning within %.1f Hz",
          right, n, (double)df);
    channel(0.0f, 0.0f);
    sstv_rx_init(&g_r, g_out);
    quiet(120.0f);
    CHECK(g_r.pictures == 0 && g_r.other == -1, "two minutes of noise: %u pictures", (unsigned)g_r.pictures);
    // PD 120's code, 95: named, no picture
    channel(20.0f, 0.0f);
    sstv_rx_init(&g_r, g_out);
    quiet(0.2f);
    static const uint16_t k_pd[13] = {1900, 1200, 1900, 1200, 1100, 1100, 1100, 1100, 1100, 1300, 1100, 1300, 1200};
    for (int i = 0; i < 13; i++)
        for (int k = 0; k < (int)(FS * (i == 1 ? 0.01f : i < 3 ? 0.3f : 0.03f)); k++)
            hear(k_pd[i]);
    for (int k = 0; k < 3000; k++)
        hear(1500.0f);
    CHECK(g_r.state == SSTV_LISTEN && g_r.other == 95 && g_r.pictures == 0, "the code of PD 120: %d, no picture",
          g_r.other);
}

void test_sstv(void) {
    for (unsigned i = 0; i < OSW_COUNT(k_sstv_ref); i++) {
        ref_table(&k_sstv_ref[i]);
        ref_heard(&k_sstv_ref[i]);
    }
    CHECK(sstv_by_key("robot36") == SSTV_R36 && sstv_by_key("pd120") == -1 && sstv_by_vis(95) == -1 &&
              sstv_get(SSTV_MODES) == NULL, "names and codes");
    simpic_draw(0, "Q1TV", g_img);
    for (int id = 0; id < SSTV_MODES; id++)
        sender(id);
    through();
    disturbed();
    headers();
    printf("  the receiver's memory: %u bytes\n", (unsigned)sizeof(sstv_rx));
}

// On demand (osw_tests sstvsnr): the pictures' error and the headers found against the level, for the README's table
void test_sstvsnr(void) {
    static const float k[] = {99.0f, 20.0f, 15.0f, 10.0f, 7.0f, 5.0f, 3.0f, 0.0f};
    printf("  the colours off by so much of 255 on average (the mountains), against the SNR in 2500 Hz:\n  dB       ");
    for (unsigned i = 0; i < OSW_COUNT(k); i++)
        printf(k[i] > 90.0f ? "  clean" : "%7.0f", (double)k[i]);
    simpic_draw(2, "Q1TV", g_img);
    for (int id = 0; id < SSTV_MODES; id++) {
        printf("\n  %-9s", sstv_get(id)->name);
        for (unsigned i = 0; i < OSW_COUNT(k); i++) {
            send(id, &(way){.snr_db = k[i], .off_hz = 30.0f, .ppm = 40.0f});
            printf("%7.1f", g_r.line == sstv_get(id)->lines ? (double)error(0, g_r.line, 0) : -1.0);
        }
    }
    printf("\n  headers found, up to 200 Hz off, 200 each:\n");
    for (int db = 2; db >= -6; db--) {
        int right = 0;
        for (int i = 0; i < 200; i++) {
            int id = i % SSTV_MODES;
            channel((float)db, (uni() - 0.5f) * 400.0f);
            sstv_rx_init(&g_r, g_out);
            quiet(0.2f + 0.1f * uni());
            sstv_tx t;
            sstv_tx_init(&t, id, g_img, 64000);
            for (int n = 0; n < (int)(1.0f * FS); n++)
                hear(sstv_tx_hz(&t));
            right += g_r.state == SSTV_PICTURE && g_r.id == id;
        }
        printf("  %3d dB: %d\n", db, right);
        CHECK(db < -2 || right > 194, "%d dB: %d of 200 headers", db, right);
    }
}
