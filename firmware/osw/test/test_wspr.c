// WSPR: the encoder against the symbols of WSJT's wsprcode, and the beacon end to end on the simulated board (its
// refusals, the start at second 1 of the even minute, the frequency of each symbol at the RF, the power, the end
// after 162 symbols, the stop, the operator taking over and tuning away).
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "beacon.h"
#include "hal.h"
#include "sim.h"
#include "test.h"
#include "tx.h"
#include "wspr.h"

// wsprcode's channel symbols of "K1ABC FN42 37" (the reference message of the WSPR protocol's description; its source
// bytes are F7 0C 23 8B 0D 19 40)
static const uint8_t k_k1abc[WSPR_SYMBOLS] = {
    3, 3, 0, 0, 2, 0, 0, 0, 1, 0, 2, 0, 1, 3, 1, 2, 2, 2, 1, 0, 0, 3, 2, 3, 1, 3, 3, 2, 2, 0, 2, 0, 0, 0, 3, 2, 0,
    1, 2, 3, 2, 2, 0, 0, 2, 2, 3, 2, 1, 1, 0, 2, 3, 3, 2, 1, 0, 2, 2, 1, 3, 2, 1, 2, 2, 2, 0, 3, 3, 0, 3, 0, 3, 0,
    1, 2, 1, 0, 2, 1, 2, 0, 3, 2, 1, 3, 2, 0, 0, 3, 3, 2, 3, 0, 3, 2, 2, 0, 3, 0, 2, 0, 2, 0, 1, 0, 2, 3, 0, 2, 1,
    1, 1, 2, 3, 3, 0, 2, 3, 1, 2, 1, 2, 2, 2, 1, 3, 3, 2, 0, 0, 0, 0, 1, 0, 3, 2, 0, 1, 3, 2, 2, 2, 2, 2, 0, 2, 3,
    3, 2, 3, 2, 3, 3, 2, 0, 0, 3, 1, 2, 2, 2,
};

static void test_encode(void) {
    uint8_t s[WSPR_SYMBOLS];
    CHECK(wspr_encode("K1ABC", "FN42", 37, s) == WSPR_OK, "K1ABC FN42 37 encodes");
    int bad = 0, first = -1;
    for (int i = 0; i < WSPR_SYMBOLS; i++)
        if (s[i] != k_k1abc[i] && bad++ == 0)
            first = i;
    CHECK(bad == 0, "K1ABC FN42 37: %d of 162 symbols differ from wsprcode's, the first at %d", bad, first);
    uint8_t t[WSPR_SYMBOLS];
    CHECK(wspr_encode("k1abc", "fn42", 37, t) == WSPR_OK && !memcmp(s, t, sizeof s), "lower case: the same");
    CHECK(wspr_encode("K1ABC", "FN42QM", 37, t) == WSPR_OK && !memcmp(s, t, sizeof s),
          "a locator of six characters: its first four");
    CHECK(wspr_encode("K1ABC", "FN42", 33, t) == WSPR_OK && memcmp(s, t, sizeof s), "another power: other symbols");

    // the callsign packed with its digit third
    char c[7];
    CHECK(wspr_call6("K1ABC", c) && !strcmp(c, " K1ABC"), "K1ABC: '%s'", c);
    CHECK(wspr_call6("DL4PW", c) && !strcmp(c, "DL4PW "), "DL4PW: '%s'", c);
    CHECK(wspr_call6("2E0ABC", c) && !strcmp(c, "2E0ABC"), "2E0ABC: '%s'", c);
    CHECK(wspr_call6("g4jnt", c) && !strcmp(c, " G4JNT"), "g4jnt: '%s'", c);
    static const char *const bad_calls[] = {"", "K1", "K1ABCD", "ABCDEF", "DL4PWXY", "K1 AB", "N0CALL", "DL-4PW"};
    for (unsigned i = 0; i < sizeof bad_calls / sizeof bad_calls[0]; i++)
        CHECK(wspr_encode(bad_calls[i], "JO62", 37, t) == WSPR_BAD_CALL, "'%s': not a callsign WSPR packs",
              bad_calls[i]);
    CHECK(wspr_encode("DL4PW/P", "JO62", 37, t) == WSPR_COMPOUND_CALL, "DL4PW/P: the compound form, refused");
    CHECK(wspr_encode(NULL, "JO62", 37, t) == WSPR_BAD_CALL, "no callsign");

    // the locator, AA00 to RR99
    CHECK(wspr_encode("DL4PW", "JO62", 37, t) == WSPR_OK, "JO62");
    CHECK(wspr_encode("DL4PW", "RR99", 37, t) == WSPR_OK && wspr_encode("DL4PW", "AA00", 37, t) == WSPR_OK,
          "AA00 and RR99");
    static const char *const bad_locs[] = {"", "JO6", "JO62Q", "ZZ99", "SA00", "J062", "JOA2", "JO62QZ", "JO62Q1"};
    for (unsigned i = 0; i < sizeof bad_locs / sizeof bad_locs[0]; i++)
        CHECK(wspr_encode("DL4PW", bad_locs[i], 37, t) == WSPR_BAD_LOC, "'%s': not a locator", bad_locs[i]);

    // the power: 0 to 60 dBm ending in 0, 3 or 7
    int ok = 0;
    for (int d = -5; d <= 65; d++)
        ok += wspr_dbm_ok(d);
    CHECK(ok == 19 && wspr_dbm_ok(0) && wspr_dbm_ok(37) && wspr_dbm_ok(60) && !wspr_dbm_ok(35) && !wspr_dbm_ok(63),
          "19 powers WSPR reports (%d)", ok);
    CHECK(wspr_encode("DL4PW", "JO62", 35, t) == WSPR_BAD_DBM, "35 dBm: refused");
    CHECK(wspr_dbm_at_most(5.0f) == 37 && wspr_dbm_at_most(25.0f) == 43 && wspr_dbm_at_most(2.0f) == 33 &&
              wspr_dbm_at_most(1.0f) == 30 && wspr_dbm_at_most(0.001f) == 0 && wspr_dbm_at_most(0.0005f) == -1 &&
              wspr_dbm_at_most(5000.0f) == 60,
          "the powers at most: 5 W %d, 25 W %d, 2 W %d, 1 W %d", wspr_dbm_at_most(5.0f), wspr_dbm_at_most(25.0f),
          wspr_dbm_at_most(2.0f), wspr_dbm_at_most(1.0f));
    CHECK(NEAR(wspr_dbm_w(37), 5.012, 0.005) && NEAR(wspr_dbm_w(30), 1.0, 1e-4), "37 dBm %.3f W",
          (double)wspr_dbm_w(37));
}

// ---------------------------------------------------------------- the beacon on the simulated board
static char g_con[16384];
static size_t g_con_n;

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
}

static void cat_sink(const char *s, size_t n) {
    (void)s;
    (void)n;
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

static txg_state state(void) {
    return g_app.txg.state;
}

static bool wait_state(txg_state s, int max_ms) {
    for (int i = 0; i < max_ms && state() != s; i++)
        sim_run(1);
    return state() == s;
}

#define MIN2 120000
static void clock_before_slot(int slot, int ms_before) {   // UTC that many ms before second 0 of an even minute
    app_set_utc_ms((int64_t)(12 * 3600) * 1000 + (int64_t)slot * MIN2 - ms_before);
}

static uint32_t slot_ms(void) {
    int64_t t;
    return app_utc_ms(&t) ? (uint32_t)(t % MIN2) : 0xFFFFFFFFu;
}

static void test_beacon(void) {
    sim_reset(true);
    sim_set_sinks(con_sink, cat_sink);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    run("set board 25w");
    run("set stages 15");
    sim_set_antenna(1.0f);
    sim_set_drive_lost(false);
    sim_set_mic(0.0f, 0.0f);
    bcn_status b;

    // what it needs first
    run("wspr start");
    CHECK(has("clock is not set") && !has("waiting"), "without UTC: refused: %s", g_con);
    clock_before_slot(1, 60000);
    run("wspr start");
    CHECK(has("callsign first"), "with N0CALL: refused: %s", g_con);
    run("set callsign k1abc");
    run("wspr start");
    CHECK(has("locator must be"), "without a locator: refused: %s", g_con);
    run("set locator FN42");
    run("set wspr_dbm 35");
    CHECK(has("ending in 0, 3 or 7") && g_app.set.wspr_dbm == 37, "set wspr_dbm 35: refused: %s", g_con);
    run("set wspr_dbm 33");
    run("freq 18.1M");
    run("wspr start");
    CHECK(has("80, 40, 20 and 10 m"), "on 17 m: refused: %s", g_con);
    run("set pep20 1.5");
    run("wspr start band=20m");
    CHECK(has("above the band's limit") && has("30 dBm at most"), "33 dBm with 1.5 W on 20 m: refused: %s", g_con);
    run("set pep20 25");
    run("set tx_timeout 100");
    run("wspr start band=20m");
    CHECK(has("tx_timeout"), "a timeout of 100 s: refused: %s", g_con);
    run("set tx_timeout 180");
    run("wspr start band=20m hz=1700");
    CHECK(has("usage"), "an audio frequency outside 1420 to 1580 Hz: %s", g_con);
    beacon_get(&b);
    CHECK(b.state == BCN_OFF && g_app.radio.mode != MODE_DIGU, "nothing changed by the refusals");

    // started: on the WSPR dial of 20 m in DIGU, waiting for the next even minute
    run("set wspr_pct 100");
    clock_before_slot(1, 400);
    run("wspr start band=20m n=1 hz=1500");
    beacon_get(&b);
    CHECK(has("\"state\":\"waiting\"") && b.state == BCN_WAIT, "wspr start: waiting: %s", g_con);
    CHECK(radio_tx_hz(&g_app.radio) == 14095600u && g_app.radio.mode == MODE_DIGU, "tuned to 14.0956 MHz DIGU (%u)",
          (unsigned)radio_tx_hz(&g_app.radio));
    CHECK(b.dial_hz == 14095600u && NEAR(b.audio_hz, 1500.0f, 0.01f) && b.dbm == 33 && b.max == 1,
          "the status: dial %u, audio %.1f Hz, %d dBm", (unsigned)b.dial_hz, (double)b.audio_hz, b.dbm);
    CHECK(b.next_s == 2, "the next start in %d s", (int)b.next_s);

    // second 1 of the even minute: on, at the band's power for 33 dBm
    CHECK(wait_state(TXS_ON, 1600), "on within 1.6 s (%s, %s)", txg_state_name(state()),
          txg_reason_text(g_app.txg.last));
    uint32_t t_on = hal_ms(), at = slot_ms();
    CHECK(at >= 1000 && at <= 1150, "on %u ms into the even minute", (unsigned)at);
    CHECK(g_app.txg.src == TXSRC_BEACON, "the source: %s", txg_source_name(g_app.txg.src));

    // each symbol's tone at the RF: the mean frequency over 403 ms in its middle (31 x 13 ms: whole PWM periods)
    uint8_t sym[WSPR_SYMBOLS];
    wspr_encode("K1ABC", "FN42", 33, sym);
    double tone0 = 1500.0 - 1.5 * WSPR_TONE_HZ, worst = 0.0;
    int wrong = 0, first = -1;
    for (int k = 0; k < 15; k++) {
        for (int i = 0; i < 800 && tx_beacon_symbol() < k; i++)
            sim_run(1);
        sim_run(150);
        double c0 = sim_tx_cycles();
        sim_run(403);
        double f = sim_lo_hz() + (sim_tx_cycles() - c0) / 0.403;
        double want = g_app.synth.tx.f_hz + tone0 + sym[k] * WSPR_TONE_HZ;
        double e = fabs(f - want);
        worst = e > worst ? e : worst;
        if (e > 0.3 && wrong++ == 0)
            first = k;
        if (k == 0)
            sim_tx_clear();   // the power of the rest
    }
    CHECK(wrong == 0, "symbols 0 to 14 at the RF: %d off by more than 0.3 Hz (the first: %d), the worst %.3f Hz",
          wrong, first, worst);
    beacon_get(&b);
    CHECK(b.state == BCN_SEND && b.symbol >= 14 && b.symbol <= 16, "sending, symbol %d", b.symbol);

    // the end: 162 symbols, 110.6 s, then n=1 is done
    for (int i = 0; i < 105000 && state() != TXS_RX; i += 10)
        sim_run(10);
    uint32_t dur = hal_ms() - t_on;
    sim_tx_state s;
    sim_tx_get(&s);
    CHECK(state() == TXS_RX && dur >= 110400 && dur <= 111200, "off after %u ms (%s)", (unsigned)dur,
          txg_state_name(state()));
    CHECK(g_app.txg.last == TXR_OK, "a regular end (%s)", txg_reason_text(g_app.txg.last));
    CHECK(NEAR(s.pep_w, wspr_dbm_w(33), 0.35), "33 dBm are %.2f W: %.2f W at the stage", (double)wspr_dbm_w(33),
          (double)s.pep_w);
    sim_run(20);
    beacon_get(&b);
    CHECK(b.state == BCN_OFF && b.sent == 1 && b.why && !strcmp(b.why, "done"), "n=1: done after one (%s, %u sent)",
          b.why ? b.why : "-", (unsigned)b.sent);

    // wspr stop in the middle of a transmission: it fades out at once
    run("wspr start band=20m");
    clock_before_slot(3, 300);
    CHECK(wait_state(TXS_ON, 1500), "the next slot: on");
    sim_run(2000);
    beacon_get(&b);
    CHECK(b.state == BCN_SEND && NEAR(b.audio_hz, 1500.0f, 80.1f), "sending, at %.1f Hz", (double)b.audio_hz);
    run("wspr stop");
    CHECK(wait_state(TXS_RX, 100), "wspr stop: off within 100 ms (%s)", txg_state_name(state()));
    beacon_get(&b);
    CHECK(b.state == BCN_OFF && b.why && !strcmp(b.why, "wspr stop") && b.sent == 0, "stopped, none whole (%u)",
          (unsigned)b.sent);

    // the operator's PTT takes over, and the beacon stops
    run("wspr start band=20m");
    clock_before_slot(5, 300);
    CHECK(wait_state(TXS_ON, 1500), "on again");
    sim_run(1000);
    sim_set_ptt(true);
    bool ptt = false;
    for (int i = 0; i < 300 && !ptt; i++) {
        sim_run(1);
        ptt = g_app.txg.src == TXSRC_PTT;
    }
    sim_run(20);
    beacon_get(&b);
    CHECK(ptt, "the PTT's transmission follows (%s)", txg_source_name(g_app.txg.src));
    CHECK(b.state == BCN_OFF && b.why && strstr(b.why, "operator"), "the beacon stopped: %s", b.why ? b.why : "-");
    sim_set_ptt(false);
    CHECK(wait_state(TXS_RX, 300), "PTT released: off");

    // tuning away while it waits ends it
    run("wspr start band=20m");
    beacon_get(&b);
    CHECK(b.state == BCN_WAIT, "waiting again");
    run("freq 14.1M");
    sim_run(5);
    beacon_get(&b);
    CHECK(b.state == BCN_OFF && b.why && strstr(b.why, "dial"), "tuned away: off (%s)", b.why ? b.why : "-");
    run("wspr status");
    CHECK(has("\"state\":\"off\"") && has("\"callsign\":\"k1abc\""), "wspr status: %s", g_con);

    // a quarter of the slots: next_s names the slot the beacon picks; the slots before it pass, it sends in it
    run("set wspr_pct 25");
    clock_before_slot(10, 5000);
    run("wspr start band=20m");
    beacon_get(&b);
    int k = (b.next_s - 6) / 120;
    CHECK(b.state == BCN_WAIT && b.next_s >= 6 && (b.next_s - 6) % 120 == 0 && k < 360,
          "the next transmission in %d s: in slot 10 + %d", (int)b.next_s, k);
    if (k > 0) {
        clock_before_slot(10 + k - 1, 300);
        sim_run(1800);
        CHECK(state() == TXS_RX, "slot %d, not picked: no transmission (%s)", 10 + k - 1, txg_state_name(state()));
        beacon_get(&b);
        CHECK(b.next_s >= 119 && b.next_s <= 120, "then 120 s to the picked one (%d)", (int)b.next_s);
    }
    clock_before_slot(10 + k, 300);
    CHECK(wait_state(TXS_ON, 1500), "slot %d, picked: on", 10 + k);
    run("wspr stop");
    CHECK(wait_state(TXS_RX, 100), "off again");
}

void test_wspr(void) {
    test_encode();
    test_beacon();
}
