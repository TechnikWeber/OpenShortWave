// The CW decoder (cwdec.c) on keyed tones of 600 Hz with noise, 15 dB over it in the decoder's 160 Hz: text at
// 20 WPM, then at 35 and at 12 WPM, comes out as keyed and the speed is learned; a slow station (8 WPM) and a fast
// one (40 WPM) from the start; noise alone writes next to nothing. Then on the simulated band: the CW station on
// 14.0105 MHz (28 WPM) in CW, its call in the decoder's text (rx cw). The same tones on a Python copy of the decoder
// gave the figures in cwdec.h.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "cwdec.h"
#include "morse.h"
#include "sim.h"
#include "simrx.h"
#include "test.h"

#define FS 15625.0f
#define AMP 0.1f

typedef struct {
    cwdec d;
    float ph, env, noise;
    uint32_t rng;
    float x[256];
    int n;
} keyer;

static float gauss(keyer *k) {   // Box-Muller on an LCG: noise of unit power
    k->rng = k->rng * 1664525u + 1013904223u;
    float u1 = ((float)(k->rng >> 8) + 1.0f) / 16777217.0f;
    k->rng = k->rng * 1664525u + 1013904223u;
    float u2 = (float)(k->rng >> 8) / 16777216.0f;
    return sqrtf(-2.0f * logf(u1)) * cosf(6.2831853f * u2);
}

// A keyer at 600 Hz with 5 ms edges; noise for a level snr_db over it in the decoder's block (0: none at all).
static void k_init(keyer *k, float snr_db, uint32_t seed) {
    memset(k, 0, sizeof *k);
    cwd_init(&k->d, FS, 600.0f);
    k->noise = snr_db > 0.0f ? AMP * sqrtf((float)CWD_BLOCK / (4.0f * powf(10.0f, snr_db / 10.0f))) : 0.0f;
    k->rng = seed;
}

static void emit(keyer *k, bool on, float units, float wpm, float amp) {
    int n = (int)(units * 1.2f / wpm * FS + 0.5f);
    const float ramp = 1.0f / (0.005f * FS);
    for (int i = 0; i < n; i++) {
        k->env = on ? fminf(1.0f, k->env + ramp) : fmaxf(0.0f, k->env - ramp);
        k->ph += 6.2831853f * 600.0f / FS;
        if (k->ph > 6.2831853f)
            k->ph -= 6.2831853f;
        k->x[k->n++] = amp * k->env * sinf(k->ph) + k->noise * gauss(k);
        if (k->n == 256) {
            cwd_feed(&k->d, k->x, k->n);
            k->n = 0;
        }
    }
}

static void quiet(keyer *k, float s) {
    emit(k, false, s / 0.06f, 20.0f, AMP);
}

static void key_text(keyer *k, const char *t, float wpm) {
    for (; *t; t++) {
        if (*t == ' ') {
            emit(k, false, 4.0f, wpm, AMP);   // with the 3 after the character: 7
            continue;
        }
        const char *c = morse_code(*t);
        for (int e = 0; c && c[e]; e++) {
            emit(k, true, c[e] == '-' ? 3.0f : 1.0f, wpm, AMP);
            emit(k, false, 1.0f, wpm, AMP);
        }
        emit(k, false, 2.0f, wpm, AMP);
    }
}

static const char *text(keyer *k) {
    static char t[CWD_TEXT + 1];
    cwd_text(&k->d, t, sizeof t);
    return t;
}

static void tones(void) {
    static keyer k;
    k_init(&k, 15.0f, 1u);
    quiet(&k, 0.5f);
    key_text(&k, "VVV CQ DE Q1ABC K ", 20.0f);
    CHECK(strstr(text(&k), "DE Q1ABC K") && NEAR(cwd_wpm(&k.d), 20.0, 2.0), "20 WPM: '%s' (%.1f WPM)", text(&k),
          (double)cwd_wpm(&k.d));
    key_text(&k, "TEST Q4GH TEST TEST ", 35.0f);
    CHECK(strstr(text(&k), "Q4GH TEST TEST") && NEAR(cwd_wpm(&k.d), 35.0, 4.0), "then 35 WPM: '%s' (%.1f WPM)",
          text(&k), (double)cwd_wpm(&k.d));
    key_text(&k, "CQ CQ DE Q5QRP K", 12.0f);
    float snr = cwd_snr_db(&k.d);
    quiet(&k, 1.0f);
    CHECK(strstr(text(&k), "DE Q5QRP K") && NEAR(cwd_wpm(&k.d), 12.0, 1.5), "then 12 WPM: '%s' (%.1f WPM)", text(&k),
          (double)cwd_wpm(&k.d));
    CHECK(snr > 12.0f, "the tone's SNR as the decoder has it: %.1f dB", (double)snr);

    k_init(&k, 15.0f, 2u);   // slow from the start: the decoder begins at 20 WPM
    quiet(&k, 0.5f);
    key_text(&k, "CQ DE Q2PP K", 8.0f);
    quiet(&k, 1.5f);
    CHECK(strstr(text(&k), "DE Q2PP K") && NEAR(cwd_wpm(&k.d), 8.0, 1.0), "8 WPM: '%s' (%.1f WPM)", text(&k),
          (double)cwd_wpm(&k.d));

    k_init(&k, 15.0f, 3u);
    quiet(&k, 0.5f);
    key_text(&k, "CQ TEST Q9ZZ Q9ZZ TEST", 40.0f);
    quiet(&k, 1.0f);
    CHECK(strstr(text(&k), "Q9ZZ Q9ZZ TEST") && NEAR(cwd_wpm(&k.d), 40.0, 5.0), "40 WPM: '%s' (%.1f WPM)",
          text(&k), (double)cwd_wpm(&k.d));

    k_init(&k, 15.0f, 4u);   // the same noise without a tone
    emit(&k, false, 10.0f / 0.06f, 20.0f, 0.0f);
    int n = 0;
    for (const char *c = text(&k); *c; c++)
        n += *c != ' ';
    CHECK(n <= 2 && cwd_snr_db(&k.d) < 10.0f, "noise alone, 10 s: '%s' (signal over noise %.1f dB)", text(&k),
          (double)cwd_snr_db(&k.d));

    k_init(&k, 15.0f, 6u);   // silence first, as from the receiver's filters still filling
    float zero[480] = {0};
    for (int i = 0; i < 10; i++)
        cwd_feed(&k.d, zero, 480);
    cwd_feed(&k.d, (float[]){1e-5f}, 1);   // and one block 100 dB below the noise
    for (int i = 1; i < CWD_BLOCK; i++)
        cwd_feed(&k.d, zero, 1);
    quiet(&k, 0.5f);
    key_text(&k, "CQ DE Q1ABC K Q1ABC K", 25.0f);
    quiet(&k, 1.0f);
    CHECK(strstr(text(&k), "Q1ABC K Q1ABC K"), "silence first: '%s'", text(&k));

    k_init(&k, 15.0f, 7u);   // a steady carrier on the pitch for 3 s: no characters, then the text
    quiet(&k, 0.5f);
    emit(&k, true, 3.0f / 0.06f, 20.0f, AMP);
    emit(&k, false, 0.5f / 0.06f, 20.0f, AMP);
    uint32_t w = k.d.w;
    key_text(&k, "CQ DE Q1ABC K", 25.0f);
    quiet(&k, 1.0f);
    CHECK(w == 0 && strstr(text(&k), "DE Q1ABC K"), "a carrier for 3 s: %lu characters, then '%s'", (unsigned long)w,
          text(&k));
}

// ---------------------------------------------------------------- on the simulated band
static char g_con[4096];
static size_t g_con_n;

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
}

static void cmd(const char *line, int ms) {
    sim_run((uint32_t)ms);
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, line);
}

static float num(const char *key) {
    const char *p = strstr(g_con, key);
    return p ? (float)atof(p + strlen(key)) : -1.0f;
}

static void band(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    simrx_start(false);
    cmd("mode cw", 0);
    cmd("freq 14.0105M", 0);
    int t = 0;
    while (t < 16000) {
        cmd("rx cw", 500);
        t += 500;
        if (strstr(g_con, "Q1ABC"))
            break;
    }
    float wpm = num("\"wpm\":"), snr = num("\"snr_db\":");
    CHECK(strstr(g_con, "Q1ABC") && NEAR(wpm, 28.0, 4.0) && snr > 15.0f,
          "rx cw: the call of the station on 14.0105 MHz after %d ms (%.1f WPM, %.1f dB): %s", t, (double)wpm,
          (double)snr, g_con);
    cmd("rx cw clear", 0);
    CHECK(strstr(g_con, "\"text\":\"\""), "rx cw clear: %s", g_con);
    cmd("mode usb", 0);
    cmd("rx cw", 3000);
    CHECK(strstr(g_con, "\"text\":\"\""), "rx cw: the decoder rests outside CW: %s", g_con);
    simrx_stop();
}

void test_cwdec(void) {
    tones();
    band();
}
