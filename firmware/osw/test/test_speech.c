// The transmitter's speech processing (speech.c): the equaliser against its design, the compressor's gains, VOX's
// detector; and VOX on the simulated board: speech keys the transmitter, its silence ends it after the hang, the
// receiver's audio holds it back (anti-VOX), a refused request is asked once a burst, CW has none of it.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "rx.h"
#include "sim.h"
#include "simrx.h"
#include "speech.h"
#include "test.h"
#include "tx.h"
#include "txdsp.h"

#define FS 15625.0f

static char g_con[8192];
static size_t g_con_n;

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
}

static void cmd(const char *line, int ms) {
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, line);
    sim_run((uint32_t)ms);
}

// The peak of a tone of hz at amplitude a through fn, after settle seconds, over 0.1 s.
static float tone_out(float (*fn)(float, void *), void *ctx, float hz, float a, float settle) {
    int n0 = (int)(settle * FS), n1 = n0 + (int)(0.1f * FS);
    float pk = 0.0f;
    for (int i = 0; i < n1; i++) {
        float y = fn(a * sinf(6.2831853f * hz * (float)i / FS), ctx);
        if (i >= n0)
            pk = fabsf(y) > pk ? fabsf(y) : pk;
    }
    return pk;
}

typedef struct {
    sp_eq e;
    sp_eq_state s;
} eq_ctx;

static float eq_fn(float x, void *c) {
    eq_ctx *q = c;
    return sp_eq_run(&q->e, &q->s, x);
}

static float comp_fn(float x, void *c) {
    return sp_comp_run(c, x);
}

static void test_eq(void) {
    static const int8_t none[3] = {0, 0, 0}, low[3] = {6, 0, 0}, mid[3] = {0, 6, 0}, high[3] = {0, 0, -6};
    sp_eq e;
    sp_eq_design(&e, none, FS);
    CHECK(e.n == 0, "the equaliser at 0 dB: no section to run (%d)", e.n);
    sp_eq_design(&e, low, FS);
    float g50 = sp_eq_gain_db(&e, 50.0f, FS), g4k = sp_eq_gain_db(&e, 4000.0f, FS);
    CHECK(e.n == 1 && NEAR(g50, 6.0, 0.3) && NEAR(g4k, 0.0, 0.3), "the shelf at 250 Hz, +6 dB: %.2f dB at 50 Hz, %.2f at "
          "4 kHz", g50, g4k);
    sp_eq_design(&e, mid, FS);
    float g12 = sp_eq_gain_db(&e, 1200.0f, FS), g200 = sp_eq_gain_db(&e, 200.0f, FS);
    CHECK(NEAR(g12, 6.0, 0.05) && g200 < 1.5f, "the peak at 1.2 kHz, +6 dB: %.2f dB there, %.2f at 200 Hz", g12, g200);
    sp_eq_design(&e, high, FS);
    float g6k = sp_eq_gain_db(&e, 6000.0f, FS), g500 = sp_eq_gain_db(&e, 500.0f, FS);
    CHECK(NEAR(g6k, -6.0, 0.4) && NEAR(g500, 0.0, 0.3), "the shelf at 2.5 kHz, -6 dB: %.2f dB at 6 kHz, %.2f at 500 Hz",
          g6k, g500);
    // the sections run as designed: a tone through the peak
    eq_ctx q;
    memset(&q, 0, sizeof q);
    sp_eq_design(&q.e, mid, FS);
    float pk = tone_out(eq_fn, &q, 1200.0f, 0.1f, 0.2f);
    CHECK(NEAR(pk, 0.1995, 0.004), "a tone of 0.1 at 1.2 kHz through the peak: %.4f (0.1995)", pk);
}

static void test_comp(void) {
    sp_comp c;
    sp_comp_init(&c, 0);
    CHECK(sp_comp_run(&c, 0.3f) == 0.3f, "the compressor off passes the speech");
    sp_comp_init(&c, 20);
    float quiet = tone_out(comp_fn, &c, 1000.0f, 0.05f, 0.5f);   // -26 dBFS: the full 20 dB lift it to the target
    CHECK(NEAR(quiet, 0.5, 0.05), "20 dB: a quiet tone of 0.05 comes out at %.3f (0.5)", quiet);
    sp_comp_init(&c, 20);
    float loud = tone_out(comp_fn, &c, 1000.0f, 0.5f, 0.5f);
    CHECK(NEAR(loud, 0.5, 0.03), "20 dB: a loud tone of 0.5 stays at %.3f", loud);
    sp_comp_init(&c, 20);
    float noise = tone_out(comp_fn, &c, 1000.0f, 0.001f, 0.5f);   // -60 dBFS: the room between the words
    CHECK(noise < 0.002f, "20 dB: the pauses' noise of 0.001 rises to %.4f only (less than 6 dB)", noise);
    sp_comp_init(&c, 10);
    float mid = tone_out(comp_fn, &c, 1000.0f, 0.05f, 0.5f);
    CHECK(NEAR(mid, 0.05 * 3.162, 0.01), "10 dB: the tone of 0.05 comes out at %.3f (0.158)", mid);
}

static void test_vox_level(void) {
    sp_vox v;
    memset(&v, 0, sizeof v);
    for (int i = 0; i < (int)(0.2f * FS); i++)
        sp_vox_feed(&v, 0.1f * sinf(6.2831853f * 1000.0f * (float)i / FS));
    float speech = sp_vox_db(&v);
    memset(&v, 0, sizeof v);
    for (int i = 0; i < (int)(0.2f * FS); i++)
        sp_vox_feed(&v, 0.1f * sinf(6.2831853f * 50.0f * (float)i / FS));
    float hum = sp_vox_db(&v);
    CHECK(NEAR(speech, -20.9, 0.5) && hum < -30.0f, "VOX's level: a tone of 0.1 at 1 kHz %.1f dBFS, hum of 0.1 at 50 Hz "
          "%.1f dBFS", speech, hum);
}

// ---------------------------------------------------------------- VOX on the board
static void boot(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    simrx_start(false);
    cmd("set stages 15", 0);
    sim_set_antenna(1.0f);
    sim_set_drive_lost(false);
    sim_set_mic(0.0f, 0.0f);
}

static bool on_air(void) {
    return g_app.txg.state == TXS_ON;
}

static void test_vox(void) {
    boot();
    cmd("mode usb", 0);
    cmd("freq 14.2M", 100);
    cmd("set vox 1", 0);
    cmd("set vox_level 30", 0);   // -30 dBFS keys
    cmd("set anti_vox 0", 50);
    sim_set_mic(1000.0f, 0.01f);   // -40 dBFS: under it
    sim_run(300);
    tx_meter m;
    tx_meter_get(&m);
    CHECK(g_app.txg.state == TXS_RX && NEAR(m.mic_dbfs, -40.9, 1.0) && !m.vox,
          "VOX: the microphone at %.1f dBFS, under -30: receive (%s)", m.mic_dbfs, txg_state_name(g_app.txg.state));
    sim_set_mic(1000.0f, 0.1f);   // -20 dBFS: speech
    int t = 0;
    while (t < 100 && !on_air()) {
        sim_run(1);
        t++;
    }
    CHECK(on_air() && g_app.txg.src == TXSRC_VOX, "VOX: speech at -20 dBFS keys the transmitter after %d ms (%s)", t,
          txg_source_name(g_app.txg.src));
    sim_run(500);
    tx_meter_get(&m);
    CHECK(on_air() && m.vox && m.audio_dbfs > -12.0f, "VOX: on while the speech goes on, the chain hears it (%.1f dBFS)",
          m.audio_dbfs);
    sim_set_mic(0.0f, 0.0f);
    sim_run(500);
    CHECK(on_air(), "VOX: still on 500 ms after the speech (the hang of 700 ms)");
    t = 500;
    while (t < 1500 && g_app.txg.state != TXS_RX) {
        sim_run(1);
        t++;
    }
    CHECK(g_app.txg.state == TXS_RX && t > 700 && t < 900, "VOX: back to receive %d ms after the speech", t);

    // anti-VOX: the receiver's audio at the loudspeaker holds the speech of the same level back
    cmd("sim carrier 14.2015M dbm=-60", 0);
    cmd("rx vol 100", 0);
    cmd("rx mute off", 0);
    cmd("set anti_vox 40", 500);   // keys only above the receiver's audio itself
    float af = rx_af_db();
    sim_set_mic(1000.0f, 0.05f);   // -26 dBFS
    sim_run(300);
    CHECK(g_app.txg.state == TXS_RX && af > -20.0f, "anti-VOX: the loudspeaker at %.1f dBFS holds back speech at -26 "
          "dBFS (%s)", af, txg_state_name(g_app.txg.state));
    cmd("set anti_vox 0", 0);
    t = 0;
    while (t < 100 && !on_air()) {
        sim_run(1);
        t++;
    }
    CHECK(on_air(), "anti-VOX off: the same speech keys (%d ms)", t);
    sim_set_mic(0.0f, 0.0f);
    sim_run(1200);
    cmd("sim carrier off", 0);

    // a band without a transmitter: one refusal a burst of speech, not one a millisecond
    cmd("freq 10.12M", 100);
    uint32_t r0 = g_app.tx_refused;
    sim_set_mic(1000.0f, 0.1f);
    sim_run(600);
    CHECK(g_app.txg.state == TXS_RX && g_app.tx_refused == r0 + 1, "VOX on 30 m (receive only): %u refusal(s)",
          g_app.tx_refused - r0);
    sim_set_mic(0.0f, 0.0f);
    sim_run(800);
    sim_set_mic(1000.0f, 0.1f);
    sim_run(100);
    CHECK(g_app.tx_refused == r0 + 2, "the next burst asks once more: %u refusals", g_app.tx_refused - r0);
    sim_set_mic(0.0f, 0.0f);

    // CW: the key, not the microphone
    cmd("freq 14.05M", 0);
    cmd("mode cw", 100);
    sim_set_mic(1000.0f, 0.1f);
    sim_run(300);
    CHECK(g_app.txg.state == TXS_RX, "VOX in CW: nothing (%s)", txg_state_name(g_app.txg.state));
    sim_set_mic(0.0f, 0.0f);
    cmd("set vox 0", 0);
}

// The compressor in the chain: a quiet microphone with 20 dB comes out as loud as a loud one without.
static void test_comp_chain(void) {
    boot();
    cmd("mode usb", 0);
    cmd("freq 14.2M", 100);
    cmd("set mic_gain 0", 0);
    cmd("set comp 20", 0);
    sim_set_mic(1000.0f, 0.05f);
    sim_set_ptt(true);
    sim_run(400);
    tx_meter m;
    tx_meter_get(&m);
    CHECK(g_app.txg.state == TXS_ON && NEAR(m.comp_db, 20.0, 1.0) && m.audio_dbfs > -8.0f,
          "the compressor in the chain: %.1f dB of gain, the audio at %.1f dBFS from a microphone at -26 dBFS",
          m.comp_db, m.audio_dbfs);
    sim_set_ptt(false);
    sim_run(200);
    sim_set_mic(0.0f, 0.0f);
    cmd("set comp 0", 0);
}

void test_speech(void) {
    test_eq();
    test_comp();
    test_vox_level();
    test_vox();
    test_comp_chain();
}
