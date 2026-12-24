// The transmitter end to end on the simulated board (platform/host: the PWM, the PIO's frames into the Si5351, the
// stage into an antenna, the detectors and the fast checks): the sequence and the hand-over of the Si5351's bus, the
// power, the trips, the PTT watchdog, the keyer and the test transmissions.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "sim.h"
#include "test.h"
#include "tx.h"

static char g_con[32768];
static size_t g_con_n;
static char g_cat[256];
static size_t g_cat_n;

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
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

static void boot(void) {
    sim_reset(true);
    sim_set_sinks(con_sink, cat_sink);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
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
    g_con_n = 0;
    run("tx tone hz=1000 w=5");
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
    CHECK(NEAR(s.pep_w, 5.0f, 0.6f), "a tone at 5 W: %.2f W at the stage", s.pep_w);
    CHECK(NEAR(m.fwd_w, 5.0f, 0.8f), "the meter reads %.2f W", m.fwd_w);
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
    CHECK(has("\"event\":\"tx_start\"") && has("\"event\":\"tx_end\""), "start and end events: %.300s", g_con);

    // the heartbeat: no console line for 1.5 s ends a test
    run("tx twotone w=5");
    CHECK(wait_state(TXS_ON, 60), "two tones on");
    sim_tx_clear();
    sim_run(1000);
    sim_tx_get(&s);
    CHECK(s.pep_w > 1.5f && s.pep_w < 3.2f, "two tones of 5 W PEP: a millisecond's mean %.2f W", s.pep_w);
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
    g_con_n = 0;
    cons_exec(&g_app.con, "tx carrier w=5");
    CHECK(wait_state(TXS_RX, 300), "open line: off again");
    CHECK(g_app.txg.last == TXR_SWR, "tripped on REF (%s)", txg_reason_text(g_app.txg.last));
    sim_tx_get(&s);
    CHECK(s.pep_w < 5.0f, "before the carrier was up (%.2f W)", s.pep_w);
    CHECK(has("\"event\":\"tx_trip\""), "the trip's event: %.400s", g_con);
    sim_set_antenna(1.0f);
    run("tx clear");

    // a lost drive: FWD stays away while V_ENV rises (rule 36)
    sim_set_drive_lost(true);
    sim_tx_clear();
    cons_exec(&g_app.con, "tx carrier w=5");
    CHECK(wait_state(TXS_RX, 300), "lost drive: off again");
    sim_tx_get(&s);
    CHECK(g_app.txg.last == TXR_FWD_LOW, "tripped on the missing forward power (%s)", txg_reason_text(g_app.txg.last));
    CHECK(s.q_max < 50, "before V_ENV was up: level %u of the 69 of 5 W", s.q_max);
    sim_set_drive_lost(false);
    run("tx clear");

    // core 1 falls behind: the envelope stops at once
    cons_exec(&g_app.con, "tx tone w=5");
    CHECK(wait_state(TXS_ON, 60), "a tone on");
    sim_run(100);
    sim_stall_core1(10);
    CHECK(wait_state(TXS_RX, 300), "late: off");
    CHECK(g_app.txg.last == TXR_DSP_LATE, "the reason: %s", txg_reason_text(g_app.txg.last));
    run("tx clear");
    run("events off");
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
    CHECK(s.pep_w > 18.0f && s.pep_w < 26.0f, "a tone of 0.3 at 10 dB: %.1f W of the 25 W", s.pep_w);
    CHECK(m.audio_dbfs > -2.0f && m.audio_dbfs < 0.5f, "the audio's peak %.1f dBFS", m.audio_dbfs);
    sim_set_ptt(false);
    CHECK(wait_state(TXS_RX, 100), "PTT let go: off");
    CHECK(g_app.txg.last == TXR_OK, "a normal end (%s)", txg_reason_text(g_app.txg.last));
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
        if (s.fwd_w > 12.5f) {
            on++;
            if (first < 0)
                first = t;
        }
        pk = s.fwd_w > pk ? s.fwd_w : pk;
        if (t == 300)
            CHECK(state() == TXS_ON, "the hang keeps it on (%s)", txg_state_name(state()));
    }
    CHECK(pk > 22.0f, "a 25 W carrier (%.1f W)", pk);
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

static void test_tune(void) {
    sim_tx_state s;
    run("keys inject btn2 long");   // tune
    CHECK(wait_state(TXS_ON, 80), "tune: on (%s)", txg_reason_text(g_app.txg.last));
    sim_tx_clear();
    sim_run(300);
    sim_tx_get(&s);
    CHECK(NEAR(s.pep_w, 5.0f, 0.6f) && g_app.txg.src == TXSRC_TUNE, "the tuning carrier at 5 W (%.2f)", s.pep_w);
    run("keys inject btn2 long");
    CHECK(wait_state(TXS_RX, 100), "tune again: off");
}

void test_tx(void) {
    sim_erase_flash();
    boot();
    CHECK(g_app.post_fail == 0, "POST passes (0x%04X)", g_app.post_fail);
    test_tone();
    test_trips();
    test_cat_ptt();
    test_cw();
    test_tune();
    run("tx status");
    CHECK(has("\"fault\":\"none\"") && has("\"state\":\"rx\""), "at the end: %.300s", g_con);
}
