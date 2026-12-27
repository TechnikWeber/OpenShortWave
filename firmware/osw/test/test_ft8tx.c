// FT8 and FT4 transmitting (ft8tx.c, gfsk.c, qlog.c). The GFSK tones of a message as the transmitter makes them,
// through the radio's decoder: the text, the audio frequency, DT and SNR, also of a message cut short by a late start;
// FT4 the same, and how weak it may be. The QSO log in flash: its rounds, a sector filled to its end and a restart, a
// record cut short, the list and ADIF. The radio on the simulated board with the receiver on the simulated 40 m: the
// refusals, a CQ 0.5 s into its slot with each tone at the RF, its power and its end 13.14 s into the slot; then two
// whole QSOs with Q1SIM, the simulator's answering station (simband.c): one from our CQ, one answering its CQ with a
// late start, both into the log. Then FT4 on the FT4 screen: its timing and tones, and the same two QSOs.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "ft8/constants.h"
#include "ft8/encode.h"
#include "ft8/message.h"
#include "ft8rx.h"
#include "ft8tx.h"
#include "gfsk.h"
#include "hal.h"
#include "qlog.h"
#include "rx.h"
#include "sim.h"
#include "simrx.h"
#include "test.h"
#include "tx.h"

#define FS 15625.0
#define NOISE 0.01
#define PI 3.14159265358979
#define DAY_MS 1797984000000LL   // 23 December 2026, 00:00 UTC

static uint8_t g_mem[FT8RX_MEM + 64] __attribute__((aligned(8)));

static char g_con[16384];
static size_t g_con_n;

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
}

static const char *run(const char *line) {
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, line);
    sim_run(5);
    return g_con;
}

static bool has(const char *s) {
    return strstr(g_con, s) != NULL;
}

static int64_t utc_now(void) {
    int64_t t;
    return app_utc_ms(&t) ? t : -1;
}

static bool until_decoded(int64_t slot) {   // runs until slot's decoding is done (at most 40 s)
    for (int i = 0; i < 40000; i++) {
        ft8rx_status s;
        ft8rx_get(&s);
        if (s.last_slot >= slot && !s.decoding)
            return s.last_slot == slot;
        sim_run(1);
    }
    return false;
}

static const ft8rx_msg *find(const char *text) {
    int n;
    const ft8rx_msg *m = ft8rx_msgs(&n, NULL);
    for (int i = 0; i < n; i++)
        if (!strcmp(m[i].text, text))
            return &m[i];
    return NULL;
}

// ---------------------------------------------------------------- the GFSK tones through the decoder
static struct {
    bool ft4;
    uint8_t tones[FT4_NN];
    float h[GFSK_H];
    double f0, amp, late, ph, frac;
    int64_t slot, t0_ms;
    uint64_t n;
    uint32_t rng;
} G;

static double gauss(void) {
    double u1, u2;
    do {
        G.rng ^= G.rng << 13;
        G.rng ^= G.rng >> 17;
        G.rng ^= G.rng << 5;
        u1 = (G.rng + 1.0) / 4294967297.0;
        G.rng ^= G.rng << 13;
        G.rng ^= G.rng >> 17;
        G.rng ^= G.rng << 5;
        u2 = (G.rng + 1.0) / 4294967297.0;
    } while (u1 <= 0.0);
    return sqrt(-2.0 * log(u1)) * cos(2.0 * PI * u2);
}

// core 1 of the simulation: noise and the message, sample by sample as tx.c makes it (TXA_DIGI), into the ring.
// FT8: symbol 0 0.5 s into the slot of 15 s, 2500 samples a symbol, ramps of 312; FT4: 0.452 s into 7.5 s, 750 and 750.
static void feed(void) {
    G.frac += FS / 1000.0;
    int n = (int)G.frac;
    G.frac -= n;
    const double slot_ms = G.ft4 ? 7500.0 : 15000.0, start = G.ft4 ? 452.0 : 500.0, step = G.ft4 ? 20.833333 : 6.25;
    const uint32_t nn = G.ft4 ? FT4_NN : FT8_NN, sps = G.ft4 ? 750u : 2500u, ramp = G.ft4 ? 750u : 2500u / 8u;
    const uint32_t len = nn * sps;
    for (int i = 0; i < n; i++, G.n++) {
        double ms = (double)G.t0_ms + (double)G.n * 1000.0 / FS;
        int64_t slot = (int64_t)floor(ms / slot_ms);
        int64_t k = (int64_t)floor((ms - (double)slot * slot_ms - start) * FS / 1000.0 + 1e-6);   // from symbol 0
        int64_t k0 = (int64_t)(G.late * FS);   // the first sample sent
        double x = NOISE * gauss();
        if (slot == G.slot && k >= k0 && k < (int64_t)len) {
            float t = gfsk_tone(G.h, G.tones, nn, sps, (uint32_t)k);
            G.ph += 2.0 * PI * (G.f0 + step * t) / FS;
            if (G.ph > 2.0 * PI)
                G.ph -= 2.0 * PI;
            x += G.amp * gfsk_ramp((uint32_t)(k - k0), len - 1u - (uint32_t)k, ramp) * cos(G.ph);
        }
        g_rx.audio[g_rx.audio_w & (RX_AUDIO_N - 1)] = (float)x;
        g_rx.audio_w++;
    }
}

static double amp_of(double snr_db) {   // SNR in 2500 Hz: A^2 / 2 over the noise in 2500 of the 7812.5 Hz
    return NOISE * sqrt(2.0 * 2500.0 / (FS / 2.0) * pow(10.0, snr_db / 10.0));
}

static void test_gfsk(void) {
    float h[GFSK_H];
    gfsk_table(2.0f, h);
    CHECK(NEAR(h[0], 0.5, 1e-6) && NEAR(h[16], 0.0296, 0.0005) && h[32] < 1e-4f && h[GFSK_H - 1] < 1e-9f,
          "h: 1/2 at the edge, %.4f an eighth in, %.6f a quarter in", (double)h[16], (double)h[32]);
    static const uint8_t t3[3] = {0, 7, 7};
    float mid0 = gfsk_tone(h, t3, 3, 2500u, 1250u), edge = gfsk_tone(h, t3, 3, 2500u, 2500u);
    float mid1 = gfsk_tone(h, t3, 3, 2500u, 3750u), q = gfsk_tone(h, t3, 3, 2500u, 2500u - 625u);
    CHECK(NEAR(mid0, 0.0, 1e-4) && NEAR(edge, 3.5, 1e-3) && NEAR(mid1, 7.0, 1e-4) && q < 0.01f,
          "tone 0 then 7: %.4f in the middle, %.4f at the edge, %.4f in the next, %.5f a quarter before", (double)mid0,
          (double)edge, (double)mid1, (double)q);
    float step = 0.0f;
    for (uint32_t k = 1; k < 7500u; k++) {
        float d = fabsf(gfsk_tone(h, t3, 3, 2500u, k) - gfsk_tone(h, t3, 3, 2500u, k - 1u));
        step = d > step ? d : step;
    }
    CHECK(step < 0.03f, "the frequency moves smoothly: %.4f tones a sample at most", (double)step);
    CHECK(gfsk_ramp(0, 9999, 312) == 0.0f && NEAR(gfsk_ramp(156, 9999, 312), 0.5, 1e-3) &&
              gfsk_ramp(312, 9999, 312) == 1.0f && gfsk_ramp(9999, 0, 312) == 0.0f,
          "the ramps: 20 ms of raised cosine at both ends");

    // a message as the transmitter makes it, at -12 dB, then cut short by a late start of 0.7 s
    static const char *const text = "Q1SIM Q2OSW R-08";
    ftx_message_t m;
    ftx_message_init(&m);
    CHECK(ftx_message_encode(&m, NULL, text) == FTX_MESSAGE_RC_OK, "%s encodes", text);
    ft8_encode(m.payload, G.tones);
    gfsk_table(2.0f, G.h);
    G.f0 = 1503.0;
    G.amp = amp_of(-12.0);
    int64_t slot = utc_now() / 15000 + 1;
    G.slot = slot;
    G.late = 0.0;
    CHECK(until_decoded(slot), "slot %lld decoded", (long long)slot);
    const ft8rx_msg *d = find(text);
    CHECK(d != NULL, "the GFSK message decoded");
    if (d)
        CHECK(NEAR(d->hz, 1503.0, 2.0) && abs(d->dt_cs) <= 6 && abs(d->snr_db + 12) <= 2,
              "at %.1f Hz, DT %+.2f s, %+d dB (sent: 1503 Hz, 0, -12 dB)", (double)d->hz, d->dt_cs / 100.0,
              d->snr_db);
    G.slot = slot + 2;
    G.late = 0.7;
    G.f0 = 803.0;
    CHECK(until_decoded(slot + 2), "slot %lld decoded", (long long)(slot + 2));
    d = find(text);
    CHECK(d != NULL, "begun 0.7 s late, the first 4 of 79 symbols lost: still decoded");
    if (d)
        CHECK(NEAR(d->hz, 803.0, 2.0) && abs(d->dt_cs) <= 6, "at %.1f Hz, DT %+.2f s, %+d dB", (double)d->hz,
              d->dt_cs / 100.0, d->snr_db);
    G.slot = -1;
}

// FT4: GFSK with BT 1 and ramps of a whole symbol, in slots of 7.5 s; started with the decoder in FT4
static int ft4_slot(int64_t slot, double snr_db, double f0, double late) {   // -1: not decoded, else its SNR
    G.slot = slot;
    G.amp = amp_of(snr_db);
    G.f0 = f0;
    G.late = late;
    for (int i = 0; i < 20000; i++) {
        ft8rx_status s;
        ft8rx_get(&s);
        if (s.last_slot >= slot && !s.decoding)
            break;
        sim_run(1);
    }
    const ft8rx_msg *d = find("Q1SIM Q2OSW R-08");
    return d ? d->snr_db : -99;
}

static void test_ft4(void) {
    static const char *const text = "Q1SIM Q2OSW R-08";
    ftx_message_t m;
    ftx_message_init(&m);
    ftx_message_encode(&m, NULL, text);
    ft4_encode(m.payload, G.tones);
    CHECK(G.tones[0] == 0 && G.tones[104] == 0 && G.tones[1] == 0 && G.tones[2] == 1 && G.tones[3] == 3 &&
              G.tones[4] == 2 && G.tones[34] == 1 && G.tones[67] == 2 && G.tones[100] == 3,
          "FT4: the ramp symbols and the Costas arrays at 1, 34, 67 and 100");
    gfsk_table(1.0f, G.h);
    CHECK(NEAR(G.h[32], 0.0296, 0.0005), "FT4: BT 1, %.4f a quarter symbol in", (double)G.h[32]);
    G.ft4 = true;
    int64_t slot = utc_now() / 7500 + 1;
    int snr = ft4_slot(slot, -12.0, 1503.0, 0.0);
    const ft8rx_msg *d = find(text);
    CHECK(snr > -99 && d, "FT4: the GFSK message decoded");
    if (d) {
        CHECK(NEAR(d->hz, 1503.0, 6.0) && abs(d->dt_cs) <= 3 && abs(d->snr_db + 12) <= 2,
              "FT4: at %.1f Hz, DT %+.2f s, %+d dB (sent: 1503 Hz, 0, -12 dB)", (double)d->hz, d->dt_cs / 100.0,
              d->snr_db);
        printf("  ft4 decoded: %.1f Hz, DT %+.2f s, %+d dB (sent 1503 Hz, 0 s, -12 dB)\n", (double)d->hz,
               d->dt_cs / 100.0, d->snr_db);
    }
    // begun 0.548 s late, 1 s into the slot (as ft8tx begins at the latest): R, the first Costas array and six data
    // symbols lost
    snr = ft4_slot(slot + 2, -10.0, 803.0, 0.548);
    d = find(text);
    CHECK(d != NULL, "FT4: begun 1 s into its slot, the first 12 of 105 symbols lost: still decoded");
    if (d) {
        CHECK(NEAR(d->hz, 803.0, 6.0) && abs(d->dt_cs) <= 3, "FT4: at %.1f Hz, DT %+.2f s, %+d dB", (double)d->hz,
              d->dt_cs / 100.0, d->snr_db);
        printf("  ft4 begun 1 s into the slot: %.1f Hz, DT %+.2f s, %+d dB (sent 803 Hz, -10 dB)\n", (double)d->hz,
               d->dt_cs / 100.0, d->snr_db);
    }
    // how weak: four slots each at -14, -15 and -16 dB, 400 Hz apart in frequency (the SNRs read at -14 dB printed)
    int got[3] = {0, 0, 0}, snr14[4];
    for (int j = 0; j < 3; j++)
        for (int r = 0; r < 4; r++) {
            int v = ft4_slot(slot + 4 + 2 * (4 * j + r), -14.0 - (double)j, 703.0 + 400.0 * r, 0.0);
            got[j] += v > -99;
            if (j == 0)
                snr14[r] = v;
        }
    printf("  ft4 decoded at -14, -15, -16 dB: %d, %d, %d of 4; read at -14 dB: %d %d %d %d dB\n", got[0], got[1],
           got[2], snr14[0], snr14[1], snr14[2], snr14[3]);
    CHECK(got[0] == 4, "FT4: decoded at -14 dB in %d of 4 slots", got[0]);
    G.slot = -1;
    G.ft4 = false;
}

// ---------------------------------------------------------------- the QSO log
static qlog_rec rec(int i) {
    qlog_rec r;
    memset(&r, 0, sizeof r);
    r.mode = QLOG_FT8;
    r.pwr_w = 10;
    r.t_on = (uint32_t)(DAY_MS / 1000) + 52327u + (uint32_t)i * 60u;   // 14:32:07 UTC, then a minute each
    r.f_hz = 7074000u + 1500u;
    r.rst_sent = -10;
    r.rst_rcvd = (int8_t)(i % 30 - 15);
    memcpy(r.grid, "JN48", 4);
    char c[13];
    snprintf(c, sizeof c, "Q%dA%c%c", i % 10, 'A' + i / 26 % 26, 'A' + i % 26);
    memcpy(r.call, c, strlen(c));
    return r;
}

static int add_n(int from, int n) {   // QSOs from .. from + n - 1, each written at once
    int ok = 0;
    for (int i = from; i < from + n; i++) {
        qlog_rec r = rec(i);
        ok += qlog_add(&r);
        qlog_poll();
    }
    return ok;
}

static int which(int i) {   // the QSO number of record i (0 the newest), -1 none
    qlog_rec r;
    if (!qlog_get(i, &r))
        return -1;
    return (int)((r.t_on - (uint32_t)(DAY_MS / 1000) - 52327u) / 60u);
}

static void test_qlog(void) {
    run("qso status");
    CHECK(qlog_count() == 0 && has("\"qsos\":0") && has("\"room\":1024"), "an empty log: %s", g_con);
    CHECK(add_n(0, 3) == 3 && qlog_count() == 3 && which(0) == 2 && which(2) == 0 && which(3) == -1,
          "three QSOs, the newest first (%d %d %d)", which(0), which(1), which(2));
    run("qso list n=2");
    CHECK(has("\"qsos\":3") && has("\"call\":\"Q2AAC\"") && has("\"call\":\"Q1AAB\"") && !has("Q0AAA") &&
              has("\"utc\":\"2026-12-23 14:34\"") && has("\"band\":\"40m\"") && has("\"sent\":-10") &&
              has("\"rcvd\":-13"),
          "qso list n=2: %s", g_con);
    run("set callsign q2osw");
    run("set locator FN42");
    run("qso adif");
    CHECK(has("<ADIF_VER:5>3.1.4") && has("<EOH>") && has("<CALL:5>Q0AAA <GRIDSQUARE:4>JN48 <MODE:3>FT8 ") &&
              has("<RST_SENT:3>-10 <RST_RCVD:3>-15 <QSO_DATE:8>20261223 <TIME_ON:6>143207 <BAND:3>40m "
                  "<FREQ:8>7.075500 <TX_PWR:2>10 <STATION_CALLSIGN:5>Q2OSW <MY_GRIDSQUARE:4>FN42 <EOR>"),
          "qso adif: %s", g_con);
    char *p = g_con;
    int eor = 0;
    while ((p = strstr(p, "<EOR>")) != NULL) {
        eor++;
        p += 5;
    }
    CHECK(eor == 3 && strstr(g_con, "Q0AAA") < strstr(g_con, "Q2AAC"), "three records, the oldest first (%d)", eor);
    qlog_init(NULL);   // a restart
    CHECK(qlog_count() == 3 && which(0) == 2, "after a restart: %d QSOs, the newest %d", qlog_count(), which(0));

    // full, then round: entering a sector of old ones erases those 128
    add_n(3, 1021);
    CHECK(qlog_count() == 1024 && which(0) == 1023 && which(1023) == 0, "1024 QSOs (%d, newest %d, oldest %d)",
          qlog_count(), which(0), which(1023));
    add_n(1024, 1);
    CHECK(qlog_count() == 897 && which(0) == 1024 && which(896) == 128 && which(897) == -1,
          "one more: the oldest 128 gone (%d, newest %d, oldest %d)", qlog_count(), which(0), which(896));
    // the second round fills its first sector to the end: no blank record is left after the newest
    add_n(1025, 127);
    CHECK(qlog_count() == 1024 && which(0) == 1151, "a sector filled to its end (%d, newest %d)", qlog_count(),
          which(0));
    qlog_init(NULL);
    CHECK(qlog_count() == 1024 && which(0) == 1151 && which(1) == 1150 && which(1023) == 128,
          "after a restart the same (%d, newest %d, oldest %d)", qlog_count(), which(0), which(1023));
    add_n(1152, 1);
    CHECK(qlog_count() == 897 && which(0) == 1152 && which(1) == 1151 && which(896) == 256,
          "and the next goes after it (%d, newest %d, then %d, oldest %d)", qlog_count(), which(0), which(1), which(896));

    // a record cut short by a power cut: its first 16 bytes written
    uint8_t page[HAL_QLOG_PAGE];
    memset(page, 0xFF, sizeof page);
    qlog_rec cut = rec(5000);
    cut.magic = 0x5351;
    memcpy(page + (129 % 8) * sizeof cut, &cut, 16);
    CHECK(hal_qlog_page((129 / 8) * HAL_QLOG_PAGE, page), "a record cut short at 129");
    qlog_init(NULL);
    run("qso status");
    CHECK(qlog_count() == 897 && which(0) == 1152 && has("\"broken\":1"), "after the restart: left out (%d): %s",
          qlog_count(), g_con);
    add_n(1153, 1);
    qlog_init(NULL);
    CHECK(qlog_count() == 898 && which(0) == 1153 && which(1) == 1152, "the next QSO after it (%d, newest %d, then %d)",
          qlog_count(), which(0), which(1));

    run("qso clear");
    CHECK(has("erases all 898") && qlog_count() == 898, "qso clear asks first: %s", g_con);
    run("qso clear yes");
    qlog_init(NULL);
    CHECK(qlog_count() == 0 && which(0) == -1, "qso clear yes: empty (%d)", qlog_count());
}

// ---------------------------------------------------------------- the radio on the simulated board
static txg_state state(void) {
    return g_app.txg.state;
}

static int slot_ms(void) {
    return (int)(utc_now() % 15000);
}

typedef struct {
    char tx[8][FT8RX_TEXT], rx[8][FT8RX_TEXT];   // our messages and Q1SIM's to us, in order
    int ntx, nrx;
    int64_t rx_slot;
} trace;

static void trace_step(trace *t) {
    ft8tx_status s;
    ft8tx_get(&s);
    if (s.on_air && (!t->ntx || strcmp(s.msg, t->tx[t->ntx - 1])) && t->ntx < 8)
        snprintf(t->tx[t->ntx++], sizeof t->tx[0], "%s", s.msg);
    ft8rx_status r;
    ft8rx_get(&r);
    if (r.last_slot != t->rx_slot && !r.decoding) {
        t->rx_slot = r.last_slot;
        int n;
        const ft8rx_msg *m = ft8rx_msgs(&n, NULL);
        for (int i = 0; i < n; i++)
            if (strstr(m[i].text, "Q1SIM") && t->nrx < 8)
                snprintf(t->rx[t->nrx++], sizeof t->rx[0], "%s", m[i].text);
    }
}

static void trace_print(const trace *t, const char *what) {
    printf("  %s: sent", what);
    for (int i = 0; i < t->ntx; i++)
        printf("%s \"%s\"", i ? "," : "", t->tx[i]);
    printf("; heard");
    for (int i = 0; i < t->nrx; i++)
        printf("%s \"%s\"", i ? "," : "", t->rx[i]);
    printf("\n");
}

static bool tx_is(const trace *t, int i, const char *prefix) {
    return i < t->ntx && !strncmp(t->tx[i], prefix, strlen(prefix));
}

static bool rx_is(const trace *t, int i, const char *text) {
    return i < t->nrx && !strcmp(t->rx[i], text);
}

static bool run_until_idle(trace *t, int max_ms) {
    for (int i = 0; i < max_ms; i += 10) {
        ft8tx_status s;
        ft8tx_get(&s);
        if (s.step == FT8Q_IDLE && !ft8tx_busy())
            return true;
        sim_run(10);
        trace_step(t);
    }
    return false;
}

static void test_onboard(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    run("set board 25w");
    run("set stages 15");
    sim_set_antenna(1.0f);
    sim_set_drive_lost(false);
    sim_set_mic(0.0f, 0.0f);
    simrx_start(false);
    run("freq 7.074M");
    run("mode digu");

    // what it needs first
    run("ft8 cq");
    CHECK(has("FT4 screen runs the decoder"), "without the decoder: refused: %s", g_con);
    app_set_utc_ms(DAY_MS + 52320000LL - 21000);   // 14:31:39 UTC
    CHECK(ft8rx_start(g_mem, sizeof g_mem, FT8RX_FT8) == NULL, "the decoder starts");
    run("ft8 cq");
    CHECK(has("callsign first"), "with N0CALL: refused: %s", g_con);
    run("set callsign Q2OSW");
    run("set locator FN42");
    run("mode usb");
    run("ft8 cq");
    CHECK(has("transmit in DIGU"), "in USB: refused: %s", g_con);
    run("mode digu");
    run("set tx_timeout 10");
    run("ft8 cq");
    CHECK(has("tx_timeout"), "a timeout of 10 s: refused: %s", g_con);
    run("set tx_timeout 180");
    run("ft8 reply Q9XYZ");
    CHECK(has("no CQ of Q9XYZ"), "ft8 reply to nobody heard: %s", g_con);
    CHECK(state() == TXS_RX && !ft8tx_busy(), "nothing sent by the refusals");

    // CQ, 1 s before an even slot: in that slot, symbol 0 at 0.5 s, each tone at the RF
    sim_run(20000 - 5);   // to 14:31:59
    int64_t e0 = utc_now() / 15000 + 1;
    run("ft8 cq");
    CHECK(has("\"step\":\"cq\"") && has("\"msg\":\"CQ Q2OSW FN42\"") && has("\"slots\":\"even\"") &&
              has("\"next_s\":2"),
          "ft8 cq: %s", g_con);
    trace t1 = {.rx_slot = -1};
    for (int i = 0; i < 1600 && state() != TXS_ON; i++) {
        sim_run(1);
        trace_step(&t1);
    }
    int at = slot_ms();
    CHECK(state() == TXS_ON && utc_now() / 15000 == e0 && at >= 400 && at <= 500, "on %d ms into the slot (%s)", at,
          txg_state_name(state()));
    CHECK(g_app.txg.src == TXSRC_DIGI, "the source: %s", txg_source_name(g_app.txg.src));
    uint8_t tones[FT8_NN];
    ftx_message_t m;
    ftx_message_init(&m);
    ftx_message_encode(&m, NULL, "CQ Q2OSW FN42");
    ft8_encode(m.payload, tones);
    double worst = 0.0, err8[12];
    int wrong = 0, first = -1;
    for (int k = 0; k < 12; k++) {   // the mean frequency over 78 ms (30000 PWM periods) in each symbol's middle
        for (int i = 0; i < 400 && slot_ms() < 500 + 160 * k + 41; i++)
            sim_run(1);
        double c0 = sim_tx_cycles();
        sim_run(78);
        double f = sim_lo_hz() + (sim_tx_cycles() - c0) / 0.078;
        double want = g_app.synth.tx.f_hz + 1500.0 + 6.25 * tones[k];
        double e = fabs(f - want);
        err8[k] = f - want;
        worst = e > worst ? e : worst;
        if (e > 0.5 && wrong++ == 0)
            first = k;
        if (k == 0)
            sim_tx_clear();
    }
    CHECK(wrong == 0, "symbols 0 to 11 at the RF: %d off by more than 0.5 Hz (the first: %d), the worst %.3f Hz", wrong,
          first, worst);
    printf("  ft8 tones at the RF (tone: Hz off):");
    for (int k = 0; k < 12; k++)
        printf(" %d:%+.2f", tones[k], err8[k]);
    printf("\n");
    for (int i = 0; i < 6000 && slot_ms() < 6900; i++)
        sim_run(1);
    run("ft8 status");
    int sym = tx_digi_symbol();
    CHECK(has("\"on_air\":true") && sym >= 39 && sym <= 40, "6.9 s into the slot: symbol %d: %s", sym, g_con);
    for (int i = 0; i < 8000 && state() != TXS_RX; i++)
        sim_run(1);
    at = slot_ms();
    sim_tx_state ts;
    sim_tx_get(&ts);
    CHECK(state() == TXS_RX && at >= 13135 && at <= 13250 && g_app.txg.last == TXR_OK,
          "off %d ms into the slot (%s, %s)", at, txg_state_name(state()), txg_reason_text(g_app.txg.last));
    CHECK(NEAR(ts.pep_w, 10.0, 1.0), "ft8_w 10 W: %.2f W at the stage", (double)ts.pep_w);

    // Q1SIM answers our CQ: report, R and report, RR73 (logged), its 73
    CHECK(run_until_idle(&t1, 6 * 15000), "the QSO ends within six slots");
    trace_print(&t1, "ft8 QSO from our CQ");
    ft8tx_status s;
    ft8tx_get(&s);
    CHECK(t1.ntx == 3 && tx_is(&t1, 0, "CQ Q2OSW FN42") && tx_is(&t1, 1, "Q1SIM Q2OSW ") &&
              tx_is(&t1, 2, "Q1SIM Q2OSW RR73"),
          "we sent CQ, the report and RR73 (%d messages)", t1.ntx);
    CHECK(t1.nrx == 3 && rx_is(&t1, 0, "Q2OSW Q1SIM JN48") && rx_is(&t1, 1, "Q2OSW Q1SIM R-07") &&
              rx_is(&t1, 2, "Q2OSW Q1SIM 73"),
          "and heard its call, its R and report, its 73 (%d messages)", t1.nrx);
    CHECK(s.why && !strcmp(s.why, "the QSO is complete") && s.qsos == 1, "the QSO is complete (%s, %u logged)",
          s.why ? s.why : "-", (unsigned)s.qsos);
    int sent1 = s.report_sent;
    char want1[24];
    snprintf(want1, sizeof want1, "Q1SIM Q2OSW %+03d", sent1);
    CHECK(tx_is(&t1, 1, want1) && sent1 >= -6 && sent1 <= 10, "our report: %+d dB", sent1);
    sim_run(50);
    qlog_rec r;
    CHECK(qlog_count() == 1 && qlog_get(0, &r) && !memcmp(r.call, "Q1SIM", 6) && !memcmp(r.grid, "JN48", 4) &&
              r.rst_sent == sent1 && r.rst_rcvd == -7 && r.f_hz == 7075500u && r.pwr_w == 10,
          "in the log: %.12s %.4s, %+d / %+d dB, %u Hz, %u W", r.call, r.grid, r.rst_sent, r.rst_rcvd,
          (unsigned)r.f_hz, (unsigned)r.pwr_w);

    // its CQ two slots later, answered by hand 1 s into our slot: a late start, cut short at its beginning
    int64_t c = e0 + 8;
    CHECK(utc_now() / 15000 < c, "before Q1SIM's next CQ");
    for (int i = 0; i < 60000 && utc_now() / 15000 < c; i++)
        sim_run(1);
    CHECK(until_decoded(c) && find("CQ Q1SIM JN48") != NULL, "its CQ in slot e0 + 8 decoded");
    for (int i = 0; i < 3000 && utc_now() < (c + 1) * 15000 + 1000; i++)
        sim_run(1);
    run("ft8 reply Q1SIM");
    CHECK(has("\"step\":\"call\"") && has("\"msg\":\"Q1SIM Q2OSW FN42\"") && has("\"slots\":\"odd\""),
          "ft8 reply Q1SIM: %s", g_con);
    trace t2 = {.rx_slot = -1};
    snprintf(t2.rx[0], sizeof t2.rx[0], "CQ Q1SIM JN48");
    t2.nrx = 1;
    t2.rx_slot = c;
    for (int i = 0; i < 200 && state() != TXS_ON; i++) {
        sim_run(1);
        trace_step(&t2);
    }
    at = slot_ms();
    sym = tx_digi_symbol();
    CHECK(state() == TXS_ON && at >= 1000 && at <= 1100 && sym >= 3 && sym <= 4,
          "on %d ms into the slot, at symbol %d", at, sym);
    for (int i = 0; i < 14000 && state() != TXS_RX; i++)
        sim_run(1);
    at = slot_ms();
    CHECK(at >= 13135 && at <= 13250, "off %d ms into the slot, as without the late start", at);
    CHECK(run_until_idle(&t2, 7 * 15000), "the QSO ends");
    trace_print(&t2, "ft8 QSO answering a CQ");
    ft8tx_get(&s);
    CHECK(t2.ntx == 3 && tx_is(&t2, 0, "Q1SIM Q2OSW FN42") && tx_is(&t2, 1, "Q1SIM Q2OSW R") &&
              tx_is(&t2, 2, "Q1SIM Q2OSW 73"),
          "we sent our call, R and the report, 73 (%d messages)", t2.ntx);
    CHECK(t2.nrx == 3 && rx_is(&t2, 1, "Q2OSW Q1SIM -07") && rx_is(&t2, 2, "Q2OSW Q1SIM RR73"),
          "and heard its report and RR73 (%d messages)", t2.nrx);
    CHECK(s.why && !strcmp(s.why, "the QSO is complete") && s.qsos == 2, "complete (%s, %u logged)",
          s.why ? s.why : "-", (unsigned)s.qsos);
    run("qso list");
    CHECK(qlog_count() == 2 && has("\"call\":\"Q1SIM\",\"grid\":\"JN48\",\"mode\":\"FT8\",\"band\":\"40m\"") &&
              has("\"rcvd\":-7"),
          "two QSOs in the log: %s", g_con);
    run("qso adif");
    CHECK(has("<CALL:5>Q1SIM <GRIDSQUARE:4>JN48 <MODE:3>FT8 ") && has("<STATION_CALLSIGN:5>Q2OSW <MY_GRIDSQUARE:4>FN42"),
          "qso adif: %s", g_con);

    // leaving: tuning away ends CQ
    run("ft8 cq");
    run("freq 7.075M");
    sim_run(20);
    ft8tx_get(&s);
    CHECK(s.step == FT8Q_IDLE && s.why && strstr(s.why, "dial"), "tuned away: off (%s)", s.why ? s.why : "-");
    ft8rx_stop();
    simrx_stop();
}

// ---------------------------------------------------------------- FT4 on the simulated board
static int slot4_ms(void) {
    return (int)(utc_now() % 7500);
}

static void test_onboard_ft4(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    run("set board 25w");
    run("set stages 15");
    sim_set_antenna(1.0f);
    sim_set_drive_lost(false);
    sim_set_mic(0.0f, 0.0f);
    simrx_start(false);
    run("set callsign Q2OSW");
    run("set locator FN42");
    run("set tx_timeout 10");   // too short for FT8, enough for FT4
    run("freq 7.0475M");
    run("mode digu");
    app_set_utc_ms(DAY_MS + 54000000LL - 9000);   // 14:59:51 UTC
    CHECK(ft8rx_start(g_mem, sizeof g_mem, FT8RX_FT4) == NULL, "FT4: the decoder starts");

    // CQ 1 s before an even slot: symbol 0 (R) 0.452 s into it, each tone at the RF
    for (int i = 0; i < 9000 && utc_now() < DAY_MS + 54000000LL - 1000; i++)
        sim_run(1);
    int64_t e0 = utc_now() / 7500 + 1;
    run("ft8 cq");
    CHECK(has("\"mode\":\"FT4\"") && has("\"step\":\"cq\"") && has("\"msg\":\"CQ Q2OSW FN42\"") &&
              has("\"slots\":\"even\"") && has("\"next_s\":2"),
          "FT4: ft8 cq with tx_timeout 10: %s", g_con);
    trace t1 = {.rx_slot = -1};
    for (int i = 0; i < 1600 && state() != TXS_ON; i++) {
        sim_run(1);
        trace_step(&t1);
    }
    int at = slot4_ms();
    CHECK(state() == TXS_ON && utc_now() / 7500 == e0 && at >= 352 && at <= 452, "FT4: on %d ms into the slot (%s)",
          at, txg_state_name(state()));
    uint8_t tones[FT4_NN];
    ftx_message_t m;
    ftx_message_init(&m);
    ftx_message_encode(&m, NULL, "CQ Q2OSW FN42");
    ft4_encode(m.payload, tones);
    double worst = 0.0, err[12];
    int wrong = 0, first = -1;
    // the mean frequency over 13 ms in each symbol's steady middle: the RF comes some 8 ms after the audio (the
    // sideband filter's 6 ms, the limiter's look-ahead of 2 ms), the window 16 to 29 ms into the symbol at the RF.
    // 13 ms are 5000 PWM periods: the cycles count in whole periods, and against the receive LO, some 11 kHz away, a
    // window that is no whole number of periods (20 ms: 7692.3) reads up to 1.4 Hz off
    for (int k = 0; k < 12; k++) {
        for (int i = 0; i < 400 && slot4_ms() < 452 + 48 * k + 24; i++)
            sim_run(1);
        double c0 = sim_tx_cycles();
        sim_run(13);
        double f = sim_lo_hz() + (sim_tx_cycles() - c0) / 0.013;
        double want = g_app.synth.tx.f_hz + 1500.0 + 20.833333 * tones[k];
        double e = fabs(f - want);
        err[k] = f - want;
        worst = e > worst ? e : worst;
        if (e > 0.5 && wrong++ == 0)
            first = k;
        if (k == 0)
            sim_tx_clear();
    }
    CHECK(wrong == 0, "FT4: symbols 0 to 11 at the RF: %d off by more than 0.5 Hz (the first: %d), the worst %.3f Hz",
          wrong, first, worst);
    printf("  ft4 tones at the RF (tone: Hz off):");
    for (int k = 0; k < 12; k++)
        printf(" %d:%+.2f", tones[k], err[k]);
    printf("\n");
    for (int i = 0; i < 3000 && slot4_ms() < 3000; i++)
        sim_run(1);
    int sym = tx_digi_symbol();
    CHECK(sym >= 53 && sym <= 54, "FT4: 3 s into the slot: symbol %d", sym);
    for (int i = 0; i < 4000 && state() != TXS_RX; i++)
        sim_run(1);
    at = slot4_ms();
    sim_tx_state ts;
    sim_tx_get(&ts);
    CHECK(state() == TXS_RX && at >= 5487 && at <= 5602 && g_app.txg.last == TXR_OK,
          "FT4: off %d ms into the slot (%s, %s)", at, txg_state_name(state()), txg_reason_text(g_app.txg.last));
    CHECK(NEAR(ts.pep_w, 10.0, 1.0), "FT4: ft8_w 10 W: %.2f W at the stage", (double)ts.pep_w);

    // Q1SIM answers our CQ in FT4
    CHECK(run_until_idle(&t1, 6 * 7500), "FT4: the QSO ends within six slots");
    trace_print(&t1, "ft4 QSO from our CQ");
    ft8tx_status s;
    ft8tx_get(&s);
    CHECK(t1.ntx == 3 && tx_is(&t1, 0, "CQ Q2OSW FN42") && tx_is(&t1, 1, "Q1SIM Q2OSW ") &&
              tx_is(&t1, 2, "Q1SIM Q2OSW RR73"),
          "FT4: we sent CQ, the report and RR73 (%d messages)", t1.ntx);
    CHECK(t1.nrx == 3 && rx_is(&t1, 0, "Q2OSW Q1SIM JN48") && rx_is(&t1, 1, "Q2OSW Q1SIM R-07") &&
              rx_is(&t1, 2, "Q2OSW Q1SIM 73"),
          "FT4: and heard its call, its R and report, its 73 (%d messages)", t1.nrx);
    CHECK(s.why && !strcmp(s.why, "the QSO is complete") && s.qsos == 1, "FT4: the QSO is complete (%s, %u logged)",
          s.why ? s.why : "-", (unsigned)s.qsos);
    CHECK(s.report_sent >= -8 && s.report_sent <= 10, "FT4: our report: %+d dB", s.report_sent);

    // its CQ two slots later, answered by hand 0.75 s into our slot: a late start, cut short at its beginning
    int64_t c = e0 + 8;
    CHECK(utc_now() / 7500 < c, "FT4: before Q1SIM's next CQ");
    for (int i = 0; i < 30000 && utc_now() / 7500 < c; i++)
        sim_run(1);
    CHECK(until_decoded(c) && find("CQ Q1SIM JN48") != NULL, "FT4: its CQ in slot e0 + 8 decoded");
    for (int i = 0; i < 2000 && utc_now() < (c + 1) * 7500 + 750; i++)
        sim_run(1);
    run("ft8 reply Q1SIM");
    CHECK(has("\"step\":\"call\"") && has("\"msg\":\"Q1SIM Q2OSW FN42\"") && has("\"slots\":\"odd\""),
          "FT4: ft8 reply Q1SIM: %s", g_con);
    trace t2 = {.rx_slot = -1};
    snprintf(t2.rx[0], sizeof t2.rx[0], "CQ Q1SIM JN48");
    t2.nrx = 1;
    t2.rx_slot = c;
    for (int i = 0; i < 200 && state() != TXS_ON; i++) {
        sim_run(1);
        trace_step(&t2);
    }
    at = slot4_ms();
    sym = tx_digi_symbol();
    CHECK(state() == TXS_ON && at >= 750 && at <= 850 && sym >= 6 && sym <= 8, "FT4: on %d ms into the slot, at symbol %d",
          at, sym);
    for (int i = 0; i < 6000 && state() != TXS_RX; i++)
        sim_run(1);
    at = slot4_ms();
    CHECK(at >= 5487 && at <= 5602, "FT4: off %d ms into the slot, as without the late start", at);
    CHECK(run_until_idle(&t2, 7 * 7500), "FT4: the QSO ends");
    trace_print(&t2, "ft4 QSO answering a CQ");
    ft8tx_get(&s);
    CHECK(t2.ntx == 3 && tx_is(&t2, 0, "Q1SIM Q2OSW FN42") && tx_is(&t2, 1, "Q1SIM Q2OSW R") &&
              tx_is(&t2, 2, "Q1SIM Q2OSW 73"),
          "FT4: we sent our call, R and the report, 73 (%d messages)", t2.ntx);
    CHECK(t2.nrx == 3 && rx_is(&t2, 1, "Q2OSW Q1SIM -07") && rx_is(&t2, 2, "Q2OSW Q1SIM RR73"),
          "FT4: and heard its report and RR73 (%d messages)", t2.nrx);
    CHECK(s.why && !strcmp(s.why, "the QSO is complete") && s.qsos == 2, "FT4: complete (%s, %u logged)",
          s.why ? s.why : "-", (unsigned)s.qsos);
    sim_run(50);
    run("qso list");
    CHECK(qlog_count() == 2 && has("\"call\":\"Q1SIM\",\"grid\":\"JN48\",\"mode\":\"FT4\",\"band\":\"40m\""),
          "FT4: two QSOs in the log: %s", g_con);
    qlog_rec r;
    CHECK(qlog_get(0, &r) && r.mode == QLOG_FT4 && r.f_hz == 7049000u, "FT4: in the log: mode %d, %u Hz", r.mode,
          (unsigned)r.f_hz);
    run("qso adif");
    CHECK(has("<CALL:5>Q1SIM <GRIDSQUARE:4>JN48 <MODE:4>MFSK <SUBMODE:3>FT4 "), "FT4: qso adif: %s", g_con);

    // leaving the FT4 decoder for FT8 ends a CQ
    run("ft8 cq");
    ft8rx_stop();
    CHECK(ft8rx_start(g_mem, sizeof g_mem, FT8RX_FT8) == NULL, "FT8 again");
    sim_run(20);
    ft8tx_get(&s);
    CHECK(s.step == FT8Q_IDLE && s.why && strstr(s.why, "FT8 and FT4"), "FT4 to FT8: off (%s)", s.why ? s.why : "-");
    ft8rx_stop();
    simrx_stop();
}

void test_ft8tx(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(10);
    cons_exec(&g_app.con, "json on");
    memset(&G, 0, sizeof G);
    G.rng = 777u;
    G.slot = -1;
    G.t0_ms = DAY_MS + 43200000LL - 2000;   // 11:59:58 UTC
    app_set_utc_ms(G.t0_ms);
    CHECK(ft8rx_start(g_mem, sizeof g_mem, FT8RX_FT8) == NULL, "the decoder starts");
    sim_set_core1(feed);
    test_gfsk();
    ft8rx_stop();
    CHECK(ft8rx_start(g_mem, sizeof g_mem, FT8RX_FT4) == NULL && ft8rx_proto() == FT8RX_FT4 &&
              ft8rx_slot_ms() == 7500,
          "the decoder starts in FT4");
    test_ft4();
    sim_set_core1(NULL);
    ft8rx_stop();
    test_qlog();
    test_onboard();
    sim_set_core1(NULL);
    test_onboard_ft4();
}
