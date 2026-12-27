// The transmitter end to end on both simulated boards (platform/host: the PWM, the PIO's frames into the Si5351, the
// stage into an antenna, the detectors and the fast checks): the sequence and the hand-over of the Si5351's bus, the
// power, the trips, the PTT watchdog, the keyer and the test transmissions. The powers are those of the 25 W board, a
// fifth of them on the 5 W board (pw).
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "boards.h"
#include "hal.h"
#include "sim.h"
#include "test.h"
#include "tx.h"

static char g_con[32768];
static size_t g_con_n;
static char g_cat[256];
static size_t g_cat_n;
static char g_log[65536];   // everything since log_clear: the events come between the commands
static size_t g_log_n;

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
    if (g_log_n + n < sizeof g_log) {
        memcpy(g_log + g_log_n, s, n);
        g_log_n += n;
        g_log[g_log_n] = '\0';
    }
}

static void log_clear(void) {
    g_log_n = 0;
    g_log[0] = '\0';
}

static bool logged(const char *s) {
    return strstr(g_log, s) != NULL;
}

static void cat_sink(const char *s, size_t n) {
    if (g_cat_n + n < sizeof g_cat) {
        memcpy(g_cat + g_cat_n, s, n);
        g_cat_n += n;
        g_cat[g_cat_n] = '\0';
    }
}

static const char *run(const char *line) {
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, line);
    sim_run(5);
    return g_con;
}

static float pw(float w25) {   // a power of the 25 W board as this board's
    return w25 * board_rated_w() / 25.0f;
}

static void start(const char *cmd, float w25) {   // a test transmission of so much power
    char b[64];
    snprintf(b, sizeof b, "%s w=%g", cmd, (double)pw(w25));
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, b);
}

static void line(const char *s) {   // a line as the PC sends it: the heartbeat and the PTT watchdog see it
    char b[96];
    int n = snprintf(b, sizeof b, "%s\n", s);
    app_con_input(b, (size_t)n);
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

static void boot(osw_board_id id) {
    sim_reset(true);
    sim_set_board(id);
    sim_set_sinks(con_sink, cat_sink);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    run(id == BOARD_5W ? "set board 5w" : "set board 25w");
    run("set stages 15");
    sim_set_antenna(1.0f);
    sim_set_drive_lost(false);
    sim_set_mic(0.0f, 0.0f);
}

// PLL B as the synthesizer planned it: the frames of a transmission leave it so.
static bool pll_b_at_carrier(void) {
    uint8_t r[8];
    si_pll_regs(&g_app.synth.tx, r);
    for (int i = 0; i < 8; i++)
        if (sim_si_reg(SI_REG_PLLB + i) != r[i])
            return false;
    return true;
}

static void test_tone(void) {
    sim_tx_state s;
    run("tx tone");
    CHECK(has("not armed") && state() == TXS_RX, "a test without tx arm: refused: %s", g_con);
    run("tx arm on");
    run("events on");
    log_clear();
    start("tx tone hz=1000", 5);
    sim_run(5);
    CHECK(has("\"started\":true"), "tx tone: %s", g_con);
    CHECK(wait_state(TXS_ON, 60), "on within 60 ms (%s)", txg_state_name(state()));
    sim_tx_get(&s);
    CHECK(s.bus_pio && s.drive && g_app.synth.clk2_on, "the PIO has the bus, CLK2 on, the drive on");
    sim_tx_clear();
    for (int i = 0; i < 8; i++) {   // 2 s with the heartbeat
        sim_run(250);
        line("tx status");
    }
    sim_tx_get(&s);
    tx_meter m;
    tx_meter_get(&m);
    CHECK(state() == TXS_ON && s.running, "still on after 2 s with the heartbeat (%s, %s)", txg_state_name(state()),
          txg_reason_text(g_app.txg.last));
    CHECK(NEAR(s.pep_w, pw(5), pw(0.6f)), "a tone at %.0f W: %.2f W at the stage", pw(5), s.pep_w);
    CHECK(NEAR(m.fwd_w, pw(5), pw(0.8f)), "the meter reads %.2f W", m.fwd_w);
    CHECK(s.pio_frames > 2000 && s.pio_stalls == 0, "the phase path: %u frames, %u stalls", s.pio_frames,
          s.pio_stalls);
    CHECK(m.late == 0 && m.clamps == 0 && m.trips == 0, "no late envelope (%u), no clamps (%u), no trips (%u)",
          m.late, m.clamps, m.trips);
    // a frequency change waits for the end; the settings are not written meanwhile
    uint32_t f0 = (uint32_t)g_app.synth.tx.f_hz;
    run("freq 14.1M");
    CHECK((uint32_t)g_app.synth.tx.f_hz == f0, "the synthesizer keeps the carrier while transmitting");
    run("set save");
    CHECK(has("not while transmitting"), "no flash write while transmitting: %s", g_con);
    line("tx stop");
    CHECK(wait_state(TXS_RX, 100), "tx stop: back to receive (%s)", txg_state_name(state()));
    sim_run(60);
    sim_tx_get(&s);
    CHECK(!s.running && !s.drive && !s.bus_pio && !g_app.synth.clk2_on, "the bus back, CLK2 off, the drive off");
    CHECK((uint32_t)g_app.synth.tx.f_hz == 14100000u, "the new frequency after the transmission (%.0f)",
          g_app.synth.tx.f_hz);
    CHECK(pll_b_at_carrier(), "PLL B whole and at the carrier");
    CHECK(logged("\"event\":\"tx_start\"") && logged("\"event\":\"tx_end\""), "start and end events");

    // the heartbeat: no console line for 1.5 s ends a test
    start("tx twotone", 5);
    CHECK(wait_state(TXS_ON, 60), "two tones on");
    sim_tx_clear();
    sim_run(1000);
    sim_tx_get(&s);
    CHECK(s.pep_w > pw(1.5f) && s.pep_w < pw(3.2f), "two tones of %.0f W PEP: a millisecond's mean %.2f W", pw(5),
          s.pep_w);
    sim_run(1000);
    CHECK(state() == TXS_RX && g_app.txg.last == TXR_HEARTBEAT, "without the heartbeat: off (%s)",
          txg_reason_text(g_app.txg.last));
    run("events off");
}

static void test_trips(void) {
    sim_tx_state s;
    run("tx arm on");
    // an open line: REF trips at once
    sim_set_antenna(99.0f);
    run("events on");
    log_clear();
    start("tx carrier", 5);
    CHECK(wait_state(TXS_RX, 300), "open line: off again");
    CHECK(g_app.txg.last == TXR_SWR, "tripped on REF (%s)", txg_reason_text(g_app.txg.last));
    sim_tx_get(&s);
    CHECK(s.pep_w < pw(5), "before the carrier was up (%.2f W)", s.pep_w);
    CHECK(logged("\"event\":\"tx_trip\""), "the trip's event");
    sim_set_antenna(1.0f);
    run("tx clear");

    // a lost drive: FWD stays away while V_ENV rises (rule 36)
    sim_set_drive_lost(true);
    sim_tx_clear();
    start("tx carrier", 5);
    CHECK(wait_state(TXS_RX, 300), "lost drive: off again");
    sim_tx_get(&s);
    CHECK(g_app.txg.last == TXR_FWD_LOW, "tripped on the missing forward power (%s)", txg_reason_text(g_app.txg.last));
    CHECK(s.q_max < 50, "before V_ENV was up: level %u of the 69 of the carrier", s.q_max);
    sim_set_drive_lost(false);
    run("tx clear");

    // core 1 falls behind: the envelope stops at once
    start("tx tone", 5);
    CHECK(wait_state(TXS_ON, 60), "a tone on");
    sim_run(100);
    sim_stall_core1(10);
    CHECK(wait_state(TXS_RX, 300), "late: off");
    CHECK(g_app.txg.last == TXR_DSP_LATE, "the reason: %s", txg_reason_text(g_app.txg.last));
    run("tx clear");
    run("events off");
}

// The 13.8 V go while it transmits (the plug): off at once; when they are back it transmits again.
static void test_unplugged(void) {
    sim_tx_state s;
    run("tx arm on");
    start("tx tone", 5);
    CHECK(wait_state(TXS_ON, 60), "a tone on");
    sim_run(100);
    sim_set_vin(0.1f);
    CHECK(wait_state(TXS_RX, 100), "unplugged: off (%s)", txg_state_name(state()));
    // the fast checks miss the forward power before a reading of VIN shows why
    CHECK(g_app.txg.last == TXR_FWD_LOW || g_app.txg.last == TXR_VIN_LOW, "the reason: %s",
          txg_reason_text(g_app.txg.last));
    sim_run(200);
    sim_tx_get(&s);
    CHECK(!g_app.supply && !s.running && !s.drive && !s.bus_pio && tx_bus_free(), "the drive off, the bus given back");
    CHECK((sim_tca_outputs() & (TCA_TR | TCA_PAN(OSW_BANK_20))) == 0, "the relays at receive (0x%04X)",
          sim_tca_outputs());
    sim_set_vin(13.8f);
    sim_run(300);
    CHECK(g_app.supply && pll_b_at_carrier() && sim_si_reg(SI_REG_OE) == SI_OE_RX, "plugged in: the Si5351 set up, "
          "CLK2 off");
    run("tx clear");
    start("tx tone", 5);
    CHECK(wait_state(TXS_ON, 60), "it transmits again (%s)", txg_reason_text(g_app.txg.last));
    sim_tx_clear();
    sim_run(300);
    sim_tx_get(&s);
    CHECK(NEAR(s.pep_w, pw(5), pw(0.6f)), "with its power: %.2f W", s.pep_w);
    line("tx stop");
    CHECK(wait_state(TXS_RX, 100), "tx stop: back to receive");
    sim_run(60);
}

static void test_cat_ptt(void) {
    sim_tx_state s;
    // CAT keys with the microphone (the PC does not play); the PTT watchdog ends it when the PC goes silent
    sim_set_mic(1000.0f, 0.3f);
    g_cat_n = 0;
    app_cat_input("TX;", 3);
    CHECK(wait_state(TXS_ON, 80), "CAT TX: on (%s)", txg_reason_text(g_app.txg.last));
    for (int i = 0; i < 6; i++) {   // the PC asks for the frequency every 300 ms: it stays on
        sim_run(300);
        app_cat_input("FA;", 3);
    }
    CHECK(state() == TXS_ON, "the PC talks: still on (%s)", txg_reason_text(g_app.txg.last));
    sim_run(1300);
    CHECK(state() == TXS_RX && g_app.txg.last == TXR_PC_SILENT, "the PC silent for a second: off (%s)",
          txg_reason_text(g_app.txg.last));

    // the microphone's PTT: the band's power from the microphone
    sim_tx_clear();
    sim_set_ptt(true);
    CHECK(wait_state(TXS_ON, 80), "PTT: on (%s)", txg_reason_text(g_app.txg.last));
    sim_run(500);
    sim_tx_get(&s);
    tx_meter m;
    tx_meter_get(&m);
    CHECK(s.pep_w > pw(18) && s.pep_w < pw(26), "a tone of 0.3 at 10 dB: %.1f W of the %.0f W", s.pep_w, pw(25));
    CHECK(m.audio_dbfs > -2.0f && m.audio_dbfs < 0.5f, "the audio's peak %.1f dBFS", m.audio_dbfs);
    sim_set_ptt(false);
    CHECK(wait_state(TXS_RX, 100), "PTT let go: off");
    CHECK(g_app.txg.last == TXR_OK, "a normal end (%s)", txg_reason_text(g_app.txg.last));
    sim_set_mic(0.0f, 0.0f);
}

// A CAT packet sets a frequency on another band and keys at once: the new dividers reset both PLLs, and the
// transmitter waits until the Si5351 reports them locked again (on the bench Pico's module some milliseconds);
// a PLL that does not lock refuses the transmission
static void test_relock(void) {
    sim_set_mic(1000.0f, 0.3f);
    sim_set_si_lock_ms(8);
    uint32_t resets = g_app.synth.resets, t0 = hal_ms();
    g_cat_n = 0;
    g_cat[0] = '\0';
    app_cat_input("FA00028074000;TX;", 17);
    uint32_t waited = hal_ms() - t0;
    CHECK(g_app.synth.resets == resets + 2 && !strcmp(g_cat, ""), "10 m and TX at once: both PLLs reset, TX taken "
          "(%u resets, \"%s\", %s)", g_app.synth.resets - resets, g_cat, txg_reason_text(g_app.txg.last));
    CHECK(waited >= 16 && waited <= 20 && synth_locked(&g_app.synth),
          "the request waited for both PLLs to lock (%u ms for 2 x 8 ms)", waited);
    CHECK(wait_state(TXS_ON, 80), "then on, on 10 m (%s)", txg_reason_text(g_app.txg.last));
    app_cat_input("RX;", 3);
    CHECK(wait_state(TXS_RX, 300), "RX;: off (%s)", txg_reason_text(g_app.txg.last));
    sim_run(60);
    CHECK(tx_bus_free(), "the bus back");
    sim_set_si_lock_ms(-1);   // PLLs that never lock
    g_cat_n = 0;
    g_cat[0] = '\0';
    t0 = hal_ms();
    app_cat_input("FA00014100000;TX;", 17);
    waited = hal_ms() - t0;
    CHECK(!strcmp(g_cat, "?;") && state() == TXS_RX && !synth_locked(&g_app.synth),
          "PLLs that do not lock: TX refused (\"%s\", %s)", g_cat, txg_state_name(state()));
    CHECK(waited >= 60 && waited <= 64, "after waiting 30 ms for each (%u ms)", waited);
    sim_set_si_lock_ms(0);
    sim_run(200);   // the next poll of the status
    CHECK(synth_locked(&g_app.synth) && (uint32_t)g_app.synth.tx.f_hz == 14100000u, "locked again, at 14.1 MHz");
    sim_set_mic(0.0f, 0.0f);
}

static void test_cw(void) {
    // a straight key: 100 ms down; the RF follows later by the relays' time, the whole element
    run("mode cw");
    run("set keyer 0");
    sim_set_key(0, true);
    int on = 0, first = -1;
    float pk = 0.0f;
    for (int t = 0; t < 1000; t++) {
        if (t == 100)
            sim_set_key(0, false);
        sim_run(1);
        sim_tx_state s;
        sim_tx_get(&s);
        if (s.fwd_w > pw(12.5f)) {
            on++;
            if (first < 0)
                first = t;
        }
        pk = s.fwd_w > pk ? s.fwd_w : pk;
        if (t == 300)
            CHECK(state() == TXS_ON, "the hang keeps it on (%s)", txg_state_name(state()));
    }
    CHECK(pk > pw(22), "a carrier of %.0f W (%.1f W)", pw(25), pk);
    CHECK(on >= 92 && on <= 104, "the element whole: %d ms above half power", on);
    CHECK(first > 5 && first < 60, "the RF %d ms after the key", first);
    CHECK(state() == TXS_RX, "after the hang: receive (%s)", txg_state_name(state()));

    // iambic B: both paddles squeezed give dit, dah; both let go during the dah: B sends one more dit
    run("set keyer 2");
    run("set wpm 30");   // a dit of 40 ms
    int edges = 0;
    bool was = false;
    sim_set_key(1, true);
    sim_set_key(0, true);
    for (int t = 0; t < 1500; t++) {
        if (t == 150) {   // during the dah (82..202 ms)
            sim_set_key(0, false);
            sim_set_key(1, false);
        }
        sim_run(1);
        bool k = tx_sidetone();
        if (k && !was)
            edges++;
        was = k;
    }
    CHECK(edges == 3, "iambic B: dit, dah and one more dit (%d elements)", edges);
    run("mode usb");
}

// The sidetone over ms milliseconds: the number of elements, the first two elements' lengths and the gap between
// them, and the time from the first element's start to the last one's end.
typedef struct {
    int n, on0, gap0, on1, span;
} keying;

static keying watch_key(int ms) {
    keying k = {0, 0, 0, 0, 0};
    bool was = false;
    int first = -1, last = -1;
    for (int t = 0; t < ms; t++) {
        sim_run(1);
        bool on = tx_sidetone();
        if (on) {
            if (!was)
                k.n++;
            if (k.n == 1)
                k.on0++;
            if (k.n == 2)
                k.on1++;
            if (first < 0)
                first = t;
            last = t;
        } else if (k.n == 1) {
            k.gap0++;
        }
        was = on;
    }
    k.span = first >= 0 ? last - first + 1 : 0;
    if (k.n < 2)
        k.gap0 = 0;
    return k;
}

static void test_cw_text(void) {
    run("mode usb");
    run("cw send E");
    CHECK(has("cw and cwr"), "cw send outside CW: refused: %s", g_con);
    run("mode cw");
    run("set keyer 2");
    run("set wpm 20");   // a dit of 60 ms
    sim_run(30);         // core 1 gets the speed with the plan, every 20 ms
    g_con_n = 0;
    cons_exec(&g_app.con, "cw send ee");
    CHECK(has("\"queued\":2"), "cw send: %s", g_con);
    keying k = watch_key(600);
    CHECK(k.n == 2 && k.on0 == 60 && k.gap0 == 180 && k.on1 == 60, "E E: %d elements, %d on, %d off, %d on", k.n,
          k.on0, k.gap0, k.on1);
    CHECK(state() == TXS_ON && g_app.txg.src == TXSRC_KEY, "the text keys the transmitter (%s)",
          txg_state_name(state()));
    CHECK(wait_state(TXS_RX, 1000), "after the hang: receive");

    // a prosign: the letters run together, 13 dits
    cons_exec(&g_app.con, "cw send <AR>");
    k = watch_key(1200);
    CHECK(k.n == 5 && k.span == 13 * 60, "<AR>: %d elements over %d ms", k.n, k.span);
    CHECK(wait_state(TXS_RX, 1000), "receive");

    // a paddle ends the text
    cons_exec(&g_app.con, "cw send TEST TEST TEST");
    sim_run(200);
    char p[64];
    CHECK(tx_cw_pending(p, sizeof p) > 10, "the text waits: %s", p);
    sim_set_key(0, true);
    sim_run(10);
    sim_set_key(0, false);
    CHECK(tx_cw_pending(p, sizeof p) == 0, "the paddle ended it (%s)", p);
    CHECK(wait_state(TXS_RX, 1500), "receive");

    // the memories, with the callsign
    run("set callsign DL1ABC");
    run("cw mem 1");
    CHECK(has("CQ CQ CQ DE # # # K"), "memory 1: %s", g_con);
    run("cw mem 4 qrl? de #");
    CHECK(has("QRL? DE #"), "memory 4 set: %s", g_con);
    run("cw play 1");
    CHECK(has("\"queued\":35") && has("DL1ABC DL1ABC"), "memory 1 queued with the callsign: %s", g_con);
    run("cw stop");
    sim_run(2);
    CHECK(tx_cw_pending(p, sizeof p) == 0, "cw stop (%s)", p);
    CHECK(wait_state(TXS_RX, 1500), "receive");
    run("mode usb");
}

static void test_tune(void) {
    sim_tx_state s;
    run("keys inject btn2 long");   // tune
    CHECK(wait_state(TXS_ON, 80), "tune: on (%s)", txg_reason_text(g_app.txg.last));
    sim_tx_clear();
    sim_run(300);
    sim_tx_get(&s);
    CHECK(NEAR(s.pep_w, pw(5), pw(0.6f)) && g_app.txg.src == TXSRC_TUNE, "the tuning carrier at %.0f W (%.2f)",
          pw(5), s.pep_w);
    run("keys inject btn2 long");
    CHECK(wait_state(TXS_RX, 100), "tune again: off");
}

static void test_board(osw_board_id id) {
    sim_erase_flash();
    boot(id);
    CHECK(g_app.post_fail == 0, "POST passes (0x%04X)", g_app.post_fail);
    test_tone();
    test_trips();
    test_unplugged();
    test_cat_ptt();
    test_relock();
    test_cw();
    test_cw_text();
    test_tune();
    run("tx status");
    CHECK(has("\"fault\":\"none\"") && has("\"state\":\"rx\""), "at the end: %.300s", g_con);
}

void test_tx(void) {
    for (int id = BOARD_COUNT - 1; id > BOARD_NONE; id--) {   // the 25 W board last: it stays
        int f0 = t_fails;
        test_board((osw_board_id)id);
        CHECK(t_fails == f0, "these failed on the %s board", g_brd->name);
    }
}
