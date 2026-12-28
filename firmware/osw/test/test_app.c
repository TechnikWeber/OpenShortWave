// The application on simulated devices: the console commands end to end, settings in flash, controls, CAT.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "hal.h"
#include "notices.h"
#include "sim.h"
#include "test.h"
#include "uac.h"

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

static bool has(const char *s) {
    return strstr(g_con, s) != NULL;
}

static void boot_as(osw_board_id id) {
    sim_reset(true);
    sim_set_board(id);
    sim_set_sinks(con_sink, cat_sink);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
}

static void boot(bool board) {
    if (board) {
        boot_as(BOARD_25W);
        return;
    }
    sim_reset(false);
    sim_set_sinks(con_sink, cat_sink);
    app_init(true);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
}

// Which board it is: the ID at U203, the setting, the tables in use and the calibration have to agree.
static void test_board(void) {
    // a new 5 W board: its tables by its ID, its powers, no transmission before the setting names it
    sim_erase_flash();
    boot_as(BOARD_5W);
    CHECK(g_brd->id == BOARD_5W && g_app.board_read == BOARD_5W && g_app.set.max_pep_dw[OSW_BANK_20] == 50 &&
              g_app.set.tune_dw == 10,
          "a new 5 W board: its tables and powers by its ID (%s, %u)", g_brd->name, g_app.set.max_pep_dw[OSW_BANK_20]);
    run("post");
    CHECK(has("\"check\":\"board\",\"result\":\"skip\"") && has("5 W by its ID: set board 5w") &&
              has("\"fail\":0"),
          "post: the board not chosen yet: %.900s", g_con);
    run("set stages 15");
    run("tx check f=14.2M");
    CHECK(has("\"allowed\":false") && has("which board"), "no board chosen: refused: %s", g_con);
    run("set board 25w");
    CHECK(has("\"board\":\"25w\"") && g_brd->id == BOARD_5W, "the wrong one chosen, the tables stay: %s", g_con);
    run("tx check f=14.2M");
    CHECK(has("\"allowed\":false") && has("does not match"), "the wrong board chosen: refused: %s", g_con);
    run("post");
    CHECK(has("5 W by its ID, but set board 25w") && g_app.post_fail == POST_BOARD, "post says it: %.900s", g_con);
    run("set board 7w");
    CHECK(has("\"ok\":false") && g_app.set.board == BOARD_25W, "no such board: %s", g_con);
    run("set board 5w");
    run("tx check f=14.2M");
    CHECK(has("\"allowed\":true"), "the right one: allowed: %s", g_con);
    run("post");
    CHECK(has("\"check\":\"board\",\"result\":\"pass\"") && g_app.post_fail == 0, "post passes: %.900s", g_con);
    run("info");
    CHECK(has("\"board\":\"5w\"") && has("\"board_read\":\"5w\"") && has("\"board_set\":\"5w\"") &&
              has("\"rated_w\":5"),
          "info: %.600s", g_con);
    // the powers of this board
    run("set pep20 5.5");
    CHECK(has("\"ok\":false") && has("0.0..5.0"), "above 5 W refused: %s", g_con);
    run("set tune 2.5");
    CHECK(has("\"ok\":false") && has("0.0..2.0"), "a tuning carrier above 2 W refused: %s", g_con);
    run("set pep20 2.5");
    run("cal xtal 1500");
    run("cal save");
    run("set save");
    CHECK(has("\"ok\":true"), "saved: %s", g_con);
    // its flash in a 25 W radio (a Pico moved from one board to the other): nothing of it counts there
    boot_as(BOARD_25W);
    CHECK(g_brd->id == BOARD_25W && g_app.set.board == BOARD_5W && g_app.post_fail == POST_BOARD,
          "the 25 W board with the 5 W radio's settings: the self-test fails (0x%04X)", g_app.post_fail);
    CHECK(g_app.cal_other && g_app.cal.xtal_ppb == 0, "the other board's calibration is not used");
    run("cal show");
    CHECK(has("of another board"), "cal show: %.300s", g_con);
    run("tx check f=14.2M");
    CHECK(has("\"allowed\":false") && has("does not match"), "no transmission: %s", g_con);
    run("set board 25w");
    CHECK(g_app.set.max_pep_dw[OSW_BANK_20] == 250 && g_app.set.stages_fitted == 15, "set board: its powers, the rest "
          "stays (%u)", g_app.set.max_pep_dw[OSW_BANK_20]);
    run("tx check f=14.2M");
    CHECK(has("\"allowed\":true"), "then it transmits: %s", g_con);
    // back on its own board
    boot_as(BOARD_5W);
    CHECK(g_app.post_fail == 0 && !g_app.cal_other && g_app.cal.xtal_ppb == 1500 &&
              g_app.set.max_pep_dw[OSW_BANK_20] == 25,
          "on its own board all of it is back (0x%04X, %ld ppb, %u)", g_app.post_fail, (long)g_app.cal.xtal_ppb,
          g_app.set.max_pep_dw[OSW_BANK_20]);
    // a board whose ID the firmware does not know
    boot_as(BOARD_NONE);
    CHECK(g_app.post_fail == POST_BOARD && g_app.board_read == BOARD_NONE,
          "an unknown ID: the self-test fails (0x%04X)", g_app.post_fail);
    run("tx check f=14.2M");
    CHECK(has("\"allowed\":false") && has("does not match"), "an unknown ID: no transmission: %s", g_con);
    sim_erase_flash();
}

static bool lo_right(void) {   // the simulated Si5351 runs the receive LO of the dial
    return fabs(sim_lo_hz() - (double)app_rx_lo_hz()) < 1.0;
}

// The PC's USB alone, then the 13.8 V: what only they feed is set up when they come and stopped when they go.
static void test_supply(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_vin(0.1f);
    sim_set_sinks(con_sink, cat_sink);
    app_init(false);
    sim_run(30);
    cons_exec(&g_app.con, "json on");
    CHECK(!g_app.supply && !g_app.synth.present && !g_app.hk.codec && !sim_codec_on() && g_app.post_fail == 0,
          "USB alone: the Si5351's hanging bus is not taken for an answer, no codec, no fault (0x%04X)",
          g_app.post_fail);
    run("post");
    CHECK(has("\"check\":\"si5351\",\"result\":\"skip\",\"detail\":\"waits for the 13.8 V\"") &&
              has("\"check\":\"codec\",\"result\":\"skip\"") && has("\"check\":\"supply\",\"result\":\"skip\"") &&
              has("USB alone") && has("\"check\":\"tca9555\",\"result\":\"pass\"") && has("\"fail\":0"),
          "USB alone, post: %.900s", g_con);
    run("info");
    CHECK(has("\"supply\":false") && has("\"board_read\":\"25w\""), "USB alone, info: %.600s", g_con);
    run("log show");
    CHECK(has("\"event\":\"supply\",\"a\":0") && !has("\"event\":\"si5351\""), "USB alone, log: %.400s", g_con);
    // the settings, the dial and CAT work; what belongs to the Si5351 says why it does not
    run("set board 25w");
    run("set stages 15");
    run("cal xtal 1500");
    CHECK(has("\"ok\":true"), "the crystal's calibration: %s", g_con);
    run("freq 7.1M");
    CHECK(has("\"rx_hz\":7100000") && g_app.synth.rx.ms == 26 && sim_si_reg(SI_REG_MS0 + 3) == 0,
          "tuned, only planned (%u): %s", g_app.synth.rx.ms, g_con);
    g_cat_n = 0;
    app_cat_input("FA;", 3);
    CHECK(!strcmp(g_cat, "FA00007100000;"), "CAT: %s", g_cat);
    static const char *const waits[] = {"si init", "si rx 7M", "si tx 7M", "si clk2 on", "si reg r=3",
                                        "i2c scan bus=si"};
    for (size_t i = 0; i < sizeof waits / sizeof waits[0]; i++) {
        run(waits[i]);
        CHECK(has("\"ok\":false") && has("waits for the 13.8 V"), "%s: %s", waits[i], g_con);
    }
    run("tx check f=7.1M");
    CHECK(has("\"allowed\":false") && has("supply voltage"), "USB alone: no transmission: %s", g_con);
    sim_run(500);
    CHECK(!g_app.supply && g_app.synth.errors == 0, "half a second later nothing has changed");

    // the plug: it bounces, then the 13.8 V stay
    sim_set_xtal_ppb(1500);
    run("events on");
    sim_set_vin(13.8f);
    sim_run(60);
    sim_set_vin(0.1f);
    sim_run(20);
    sim_set_vin(13.8f);
    sim_run(60);
    CHECK(!g_app.supply, "a plug that bounces: not yet");
    g_con_n = 0;
    sim_run(150);
    CHECK(g_app.supply && has("\"event\":\"supply\"") && has("\"on\":true"), "the 13.8 V are there: %.300s", g_con);
    CHECK(g_app.synth.present && synth_locked(&g_app.synth) && sim_si_reg(SI_REG_OE) == SI_OE_RX && lo_right(),
          "the Si5351 set up at the dial tuned meanwhile, with the calibrated crystal (%.1f Hz)", sim_lo_hz());
    CHECK(g_app.hk.codec && sim_codec_on() && g_app.post_fail == 0, "the codec's clock runs, the self-test passes "
          "(0x%04X)", g_app.post_fail);
    run("tx check f=7.1M");
    CHECK(has("\"allowed\":true"), "then it may transmit: %s", g_con);
    run("log show");
    CHECK(has("\"event\":\"supply\",\"a\":1") && !has("\"event\":\"si5351\""), "the log: %.600s", g_con);

    // a single reading that is wrong, a battery that sags: they stay on
    sim_set_vin(6.8f);
    sim_run(10);
    sim_set_vin(8.0f);
    sim_run(300);
    CHECK(g_app.supply && g_app.synth.present, "a short dip and 8 V: still on");
    run("post");
    CHECK(has("\"check\":\"supply\",\"result\":\"fail\"") && g_app.post_fail == POST_SUPPLY, "8 V are too low: %.900s",
          g_con);

    // unplugged; a supply that is too low does not start them; plugged in again
    g_con_n = 0;
    sim_set_vin(0.1f);
    sim_run(80);
    CHECK(!g_app.supply && !g_app.synth.present && !g_app.hk.codec && has("\"on\":false") && g_app.post_fail == 0,
          "unplugged: %.300s", g_con);
    run("freq 14.2M");
    sim_set_vin(8.5f);
    sim_run(300);
    CHECK(!g_app.supply, "8.5 V do not start them");
    run("post");
    CHECK(has("\"check\":\"supply\",\"result\":\"fail\",\"detail\":\"8.50 V\"") && has("waits for the 13.8 V"),
          "8.5 V: a fault: %.900s", g_con);
    sim_set_vin(12.0f);
    sim_run(250);
    CHECK(g_app.supply && g_app.synth.present && lo_right() && g_app.hk.codec && g_app.post_fail == 0,
          "plugged in again: all of it set up anew (%.1f Hz, 0x%04X)", sim_lo_hz(), g_app.post_fail);
    run("events off");

    // the bench's Si5351 runs on the Pico's 3.3 V
    sim_reset(false);
    sim_set_vin(0.0f);
    sim_set_sinks(con_sink, cat_sink);
    app_init(true);
    sim_run(300);
    CHECK(g_app.supply && g_app.synth.present && g_app.post_fail == 0, "the bench needs no 13.8 V (0x%04X)",
          g_app.post_fail);
    sim_erase_flash();
}

// The housekeeping ADC converts one channel after the other, and its register keeps the last result until the next one
// is there. A reading must not count for another channel: neither when the start of its conversion got no acknowledge,
// nor when the loop comes back before the conversion has ended.
static void test_hk_adc(void) {
    boot(true);
    static hk_t h;
    hk_init(&h);
    uint32_t rnd = 1, last[4] = {0}, errors = 0;
    int read[4] = {0}, wrong = 0;
    for (int i = 0; i < 6000; i++) {
        rnd = rnd * 1103515245u + 12345u;
        sim_advance_us(100u + (i % 4 ? 0u : (rnd >> 16) % 2500u));   // short rounds of the loop, at times a long one
        if (i >= 3000 && (rnd >> 20) % 16 == 0) {                    // and later a bus that loses a byte now and then
            sim_ads_nack(1);
            errors++;
        }
        hk_poll(&h, NULL, hal_ms());
        for (int ch = 0; ch < 4; ch++) {
            if (h.t_ads[ch] == last[ch])
                continue;
            last[ch] = h.t_ads[ch];
            read[ch]++;
            float want = ch == ADS_CH_IPA ? 0.05f : ch == ADS_CH_VIN ? 13.8f : ch == ADS_CH_TEMP ? 25.0f : 0.0f;
            float got = ch == ADS_CH_IPA ? h.ipa : ch == ADS_CH_VIN ? h.vin : ch == ADS_CH_TEMP ? h.t_pa : h.venv;
            wrong += fabsf(got - want) > 0.1f;
        }
    }
    CHECK(wrong == 0, "%d readings of the housekeeping ADC counted for the wrong channel", wrong);
    CHECK(read[0] > 150 && read[1] > 150 && read[2] > 150 && read[3] > 150 && h.i2c_errors > errors / 4,
          "readings %d %d %d %d, %u starts lost", read[0], read[1], read[2], read[3], (unsigned)h.i2c_errors);
}

void test_app(void) {
    test_board();
    test_supply();
    test_hk_adc();
    boot(true);
    CHECK(g_app.post_fail == 0, "POST passes on the simulated board (0x%04X)", g_app.post_fail);
    CHECK(g_app.set_loaded == STORE_DEFAULTS, "erased flash: default settings");
    // the board registers five console groups more than the simulator: usb, codec, lcd, touch and gui
    CHECK(g_app.con.ngroups + 5 <= CONS_GROUPS_MAX, "console groups: %d here and five more on the board, of %d",
          g_app.con.ngroups, CONS_GROUPS_MAX);
    CHECK(sim_tca_outputs() == TCA_BAND(OSW_BANK_20), "the receive relay of 20 m (0x%04X)", sim_tca_outputs());

    run("info");
    CHECK(has("\"platform\":\"host\"") && has("\"ok\":true"), "info: %s", g_con);
    // the third-party notices, built in from THIRD_PARTY_NOTICES.txt
    CHECK(strncmp(osw_notices, "OpenShortWave: third-party notices\n", 35) == 0 && !strchr(osw_notices, '\r') &&
              strstr(osw_notices, "Raspberry Pi (Trading) Ltd.") && strstr(osw_notices, "LVGL Kft") &&
              strstr(osw_notices, "Matthew Conte") && strstr(osw_notices, "SIL OPEN FONT LICENSE Version 1.1") &&
              strstr(osw_notices, "Bitstream Vera") && strstr(osw_notices, "Sun Microsystems"),
          "the notices are built in (%zu bytes)", strlen(osw_notices));
    run("licences");
    CHECK(has("\"notices\":\"OpenShortWave: third-party notices\\n") && has("\"ok\":true"), "licences: %.200s",
          g_con);
    run("post");
    CHECK(has("\"check\":\"si5351\",\"result\":\"pass\"") && has("\"fail\":0"), "post: %.300s", g_con);

    // tuning: a new band changes the output divider and the receive relay
    uint8_t ms0_before = sim_si_reg(SI_REG_MS0 + 3);   // P1[15:8]
    run("freq 7.1M");
    CHECK(has("\"rx_hz\":7100000") && has("\"bank\":\"40m\""), "freq: %s", g_con);
    CHECK(g_app.synth.rx.ms == 26 && sim_si_reg(SI_REG_MS0 + 3) != ms0_before, "MultiSynth 0 for 40 m (%u)",
          g_app.synth.rx.ms);
    CHECK(sim_tca_outputs() == TCA_BAND(OSW_BANK_40), "receive relay of 40 m (0x%04X)", sim_tca_outputs());
    CHECK(NEAR(g_app.synth.rx.f_hz, 4 * (7.1e6 + g_app.lo_offset_hz), 0.5), "CLK0 = 4 x (7.1 MHz + the IF) (%.2f)",
          g_app.synth.rx.f_hz);
    run("freq 99M");
    CHECK(has("\"ok\":false") && has("outside the receive range"), "out of range: %s", g_con);
    run("band 15m");
    CHECK(has("\"rx_hz\":21") && has("\"mode\":\"usb\""), "band 15m: %s", g_con);
    run("band down");
    CHECK(has("\"band\":\"17m\""), "band down: %s", g_con);
    run("mode lsb");
    run("band 80m");
    CHECK(has("\"mode\":\"lsb\"") && g_app.synth.rx.ms == 50, "80 m: LSB, MultiSynth 50 (%u)", g_app.synth.rx.ms);
    run("step 1000");
    uint32_t f0 = g_app.radio.vfo[0];
    sim_turn(8);   // two detents
    sim_run(5);
    CHECK(g_app.radio.vfo[0] == f0 + 2000, "two detents of 1 kHz (%u -> %u)", f0, g_app.radio.vfo[0]);
    run("lock on");
    sim_turn(8);
    sim_run(5);
    CHECK(g_app.radio.vfo[0] == f0 + 2000, "locked: no tuning");
    run("lock off");
    run("vfo b");
    CHECK(has("\"vfo\":\"b\"") && has("\"rx_hz\":7074000"), "vfo b: %s", g_con);
    run("vfo a");
    run("split on");
    CHECK(has("\"split\":true") && has("\"tx_hz\":7074000"), "split: %s", g_con);
    run("split off");
    run("rit -500");
    CHECK(has("\"rit_hz\":-500") && radio_rx_hz(&g_app.radio) == g_app.radio.vfo[0] - 500, "rit: %s", g_con);
    run("rit off");

    // synthesizer
    run("si status");
    CHECK(has("\"locked\":true") && has("\"clk0\":{") && has("\"on\":false"), "si status: %.200s", g_con);
    run("si clk2 on");
    CHECK(sim_si_reg(SI_REG_OE) == SI_OE_RXTX, "CLK2 on for the bench");
    run("si clk2 off");
    CHECK(sim_si_reg(SI_REG_OE) == SI_OE_RX, "CLK2 off");
    run("si reg r=3");
    CHECK(has("\"value\":254"), "register read: %s", g_con);
    sim_set_si_status(0x21);   // PLL A lost lock
    run("si status");
    CHECK(has("\"locked\":false") && has("LOL_A"), "loss of lock seen: %.200s", g_con);
    sim_set_si_status(0x01);

    // sensors, buses, relays
    run("hk read");
    CHECK(has("\"vin_v\":13.8") && has("\"pa_c\":25.0") && has("\"jp203_cut\":false"), "hk: %.300s", g_con);
    run("i2c scan");
    CHECK(has("\"found\":[32,40,70,72]"), "scan: %s", g_con);
    run("i2c scan bus=si");
    CHECK(has("\"found\":[96]"), "scan si: %s", g_con);
    run("i2c write a=0x20 r=2 d=255");
    CHECK(has("\"ok\":false"), "raw writes to the relays refused");
    run("relay test");
    CHECK(has("\"ok\":true}") && !has("\"ok\":false"), "relay test: %.200s", g_con);

    // controls: the defaults, then PTT on a button
    run("events on");
    g_con_n = 0;
    sim_button(KEY_BTN2, true);
    sim_run(800);
    sim_button(KEY_BTN2, false);
    sim_run(50);
    CHECK(strstr(g_con, "\"action\":\"tune\"") && strstr(g_con, "\"event\":\"tx_refused\""),
          "long press of BTN2: tune, refused: %.300s", g_con);
    CHECK(strstr(g_con, "which board"), "reason, a new radio: %.300s", g_con);
    run("keys map btn2 short ptt_hold");
    CHECK(has("momentary"), "PTT on a button: %s", g_con);
    g_con_n = 0;
    sim_button(KEY_BTN2, true);
    sim_run(100);
    CHECK(strstr(g_con, "\"action\":\"ptt_hold\",\"down\":true"), "PTT pressed: %.300s", g_con);
    sim_button(KEY_BTN2, false);
    sim_run(100);
    CHECK(strstr(g_con, "\"down\":false"), "PTT released: %.300s", g_con);
    run("keys inject btn1 long");
    CHECK(has("\"action\":\"mode_sheet\""), "inject: %.200s", g_con);
    run("events off");

    // transmit protection: refusals until set up, then allowed (test_tx.c transmits)
    run("tx check f=14.2M");
    CHECK(has("\"allowed\":false") && has("which board"), "the board not chosen: %s", g_con);
    run("set board 25w");
    run("tx check f=14.2M");
    CHECK(has("\"allowed\":false") && has("not fitted"), "not fitted: %s", g_con);
    run("set stages 15");
    run("tx check f=14.2M");
    CHECK(has("\"allowed\":true"), "allowed by the protection: %s", g_con);
    run("tx check f=27.185M");
    CHECK(has("\"allowed\":false") && has("JP203"), "11 m with JP203 closed: %s", g_con);
    run("tx check f=10.1M");
    CHECK(has("\"allowed\":false"), "30 m: receive only: %s", g_con);
    sim_set_vin(9.5f);
    sim_run(20);
    run("tx check f=14.2M");
    CHECK(has("\"allowed\":false") && has("supply voltage"), "low supply: %s", g_con);
    sim_set_vin(13.8f);
    sim_run(20);

    // settings in flash survive a restart; the calibration is kept apart
    run("set callsign DL0OSW");
    run("set pep20 12.5");
    CHECK(has("\"pep20\":12.5"), "power limit: %s", g_con);
    run("set pep20 30");
    CHECK(has("\"ok\":false"), "above 25 W refused");
    run("set save");
    CHECK(has("\"slot\":0") && has("\"ok\":true"), "saved: %s", g_con);
    run("cal xtal 1500");
    run("cal save");
    CHECK(has("\"slot\":2"), "calibration saved: %s", g_con);
    run("set save");
    CHECK(has("\"slot\":1"), "the next save takes the other copy: %s", g_con);
    boot(true);
    CHECK(g_app.set_loaded == STORE_LOADED && !strcmp(g_app.set.callsign, "DL0OSW") && g_app.set.stages_fitted == 15 &&
              g_app.set.max_pep_dw[OSW_BANK_20] == 125 && g_app.set.board == BOARD_25W,
          "settings back after a restart");
    CHECK(g_app.cal.xtal_ppb == 1500 && NEAR(g_app.synth.xtal_hz, 25e6 * (1 + 1.5e-6), 0.01), "calibration back");
    CHECK(g_app.keys.cfg.map[KEY_BTN2][KEY_G_SHORT] == ACT_PTT_HOLD, "PTT assignment back");
    run("set defaults");
    CHECK(!strcmp(g_app.set.callsign, "N0CALL") && g_app.cal.xtal_ppb == 1500 && g_app.set.board == BOARD_NONE,
          "defaults keep the calibration; the board is to be chosen again");

    // CAT on the second port
    g_cat_n = 0;
    app_cat_input("FA00014074000;FA;", 17);
    CHECK(!strcmp(g_cat, "FA00014074000;") && g_app.radio.vfo[0] == 14074000, "CAT: %s", g_cat);
    sim_run(5);
    CHECK(g_app.synth.rx.ms == 14, "CAT retunes the synthesizer (%u)", g_app.synth.rx.ms);
    run("cat send ID;");
    CHECK(has("\"reply\":\"ID020;\""), "cat send: %s", g_con);
    g_cat_n = 0;
    app_cat_input("TX;", 3);
    CHECK(!strcmp(g_cat, "?;"), "CAT TX refused: the defaults have no stage fitted: %s", g_cat);

    // the sound card as the PC sees it (the RP2350 adds the console group usb with TinyUSB)
    uac_init(&g_app.con);
    uint32_t rc = sim_usb_reconnects();
    run("usb card");
    CHECK(uac_card() == UAC_CARD_LINE && has("\"card\":\"line\"") && has("\"setting\":\"default\"") &&
              sim_usb_reconnects() == rc,
          "usb card: line in and out by default: %.200s", g_con);
    run("usb card headset");
    CHECK(has("\"card\":\"headset\"") && g_app.set.usb_card == UAC_CARD_HEADSET && sim_usb_reconnects() == rc + 1,
          "usb card headset: the PC enumerates the radio anew: %.200s", g_con);
    run("usb card headset");
    CHECK(sim_usb_reconnects() == rc + 1, "usb card: the same card again, no new enumeration");
    run("usb card line");
    CHECK(has("\"card\":\"line\"") && g_app.set.usb_card == UAC_CARD_LINE && sim_usb_reconnects() == rc + 2,
          "usb card line: %.200s", g_con);
    run("usb card default");
    CHECK(g_app.set.usb_card == UAC_CARD_DEFAULT && uac_card() == UAC_CARD_LINE && sim_usb_reconnects() == rc + 2,
          "usb card default: line, the same card, no new enumeration: %.200s", g_con);
    run("usb card radio");
    CHECK(has("\"ok\":false") && sim_usb_reconnects() == rc + 2, "usb card: radio is no card (Windows hides it): %.200s",
          g_con);

    // log and reboot
    run("log show");
    CHECK(has("\"event\":\"boot\"") && has("\"event\":\"refused\""), "log: %.300s", g_con);
    run("reboot bootsel");
    CHECK(sim_reboots() == 1 && has("\"reboot\":\"bootsel\""), "reboot after the answer");

    // the bench: only the Si5351
    boot(false);
    CHECK(g_app.post_fail == 0, "POST on the bench (0x%04X)", g_app.post_fail);
    run("post");
    CHECK(has("\"check\":\"tca9555\",\"result\":\"skip\""), "board devices skipped: %.300s", g_con);
    run("status");
    CHECK(has("\"ok\":true") && !has("vin_v"), "status without housekeeping: %.300s", g_con);
    run("tx check");
    CHECK(has("\"allowed\":false"), "no transmit without sensors: %s", g_con);
    run("relay test");
    CHECK(has("\"ok\":false") && has("no TCA9555"), "no relays on the bench");

    // text mode reads well
    cons_exec(&g_app.con, "json off");
    run("si status");
    CHECK(has("locked: yes") && has("clk0:\n  f_hz: "), "text: %.200s", g_con);
}
