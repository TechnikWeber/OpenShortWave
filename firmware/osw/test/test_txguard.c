// Transmit protection: the sequence, the refusals, the stops and trips, and the limits, against a small model
// of the hardware. After every millisecond the invariants of docs/01-architecture.md 4.6 are checked: the
// drive never stops while V_ENV is up, relays switch only with the drive off and V_ENV down, and the envelope
// runs only with the drive on and the transmit relays read back. All of it on both boards.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <string.h>

#include "board.h"
#include "boards.h"
#include "coupler.h"
#include "test.h"
#include "txguard.h"
#include "util.h"

#define FIT_20_10 ((1u << OSW_BANK_20) | (1u << OSW_BANK_10))
#define FULL board_rated_w()                                // 25 W or 5 W
#define L20 (&g_brd->lim->band[OSW_BANK_20])                // 20 m of the board under test
#define V20 paheat_venv_rated(OSW_BANK_20, 14.074f)         // its V_ENV for full power

typedef struct {
    txg g;
    txg_meas m;
    uint32_t now;
    float venv;         // the envelope as the converter makes it
    bool stuck;         // V_ENV does not fall
    bool freeze_rb;     // the port expander does not answer the new outputs
    bool no_clk2;       // CLK2 does not come (the Si5351's bus is not handed over)
    bool rf_auto;       // feed FWD and REF of a matched load
    float ref_ratio;
    float takes;        // the antenna takes this times the amplitude 50 ohm would
    bool prev_drive;
    uint16_t prev_relays;
    int violations;
} env_t;

static void env_init(env_t *e, uint8_t fitted) {
    memset(e, 0, sizeof *e);
    txg_config c;
    txg_default_config(&c);
    c.stages_fitted = fitted;
    c.board = g_brd->id;
    txg_init(&e->g, &c);
    e->now = 1000;
    e->m.board = g_brd->id;
    e->m.vin = 13.8f;
    e->m.t_pa = 40.0f;
    e->m.si_locked = true;
    e->m.valid = true;
    e->m.t_ms = e->now;
    e->rf_auto = true;
    e->ref_ratio = 0.003f;
    e->takes = 1.0f;
    txg_set_rx_bank(&e->g, OSW_BANK_20);
    txg_tick(&e->g, &e->m, e->now);
    e->prev_relays = e->g.out.relays;
}

static void env_step(env_t *e) {
    const txg_out *o = &e->g.out;
    e->now++;
    float target = (o->env && o->drive) ? o->env_peak_v : 0.0f;
    if (!e->stuck || target > e->venv)
        e->venv += 0.5f * (target - e->venv);
    if (!e->freeze_rb)
        e->m.relays_rb = o->relays;
    e->m.clk2_on = o->clk2 && !e->no_clk2;
    const lim_band *lb = &g_brd->lim->band[e->g.bank >= 0 ? e->g.bank : 0];
    e->m.venv = e->venv;
    e->m.ipa = e->venv / lb->r_dc;
    e->m.t_ms = e->now;
    if (e->rf_auto) {
        float k = e->venv / paheat_venv_rated(e->g.bank >= 0 ? e->g.bank : OSW_BANK_80, e->g.f_hz * 1e-6f);
        float fwd = coupler_fwd_v(FULL * k * k * e->takes * e->takes);
        txg_match(&e->g, fwd, coupler_fwd_v(FULL * k * k));
        txg_rf(&e->g, fwd, e->ref_ratio * fwd, e->venv * e->venv);
    }
    txg_tick(&e->g, &e->m, e->now);
    // invariants
    if (e->prev_drive && !o->drive && e->venv >= 0.5f)
        e->violations++, printf("drive stopped with V_ENV %.2f V at %u\n", e->venv, e->now);
    if (o->relays != e->prev_relays && (e->prev_drive || o->drive || e->venv >= 0.5f))
        e->violations++, printf("relays switched under drive or V_ENV at %u\n", e->now);
    if (o->env && (!o->drive || e->m.relays_rb != o->relays || o->relays != bands_relays_tx(e->g.bank)))
        e->violations++, printf("envelope without drive or relays at %u\n", e->now);
    // the drive never without CLK2; CLK2 lost while on can only be answered: V_ENV down at once, then the drive
    bool stopping = e->g.state == TXS_RAMPDOWN || e->g.state == TXS_DRIVE_OFF;
    if (o->drive && (!o->clk2 || (!e->m.clk2_on && !stopping)))
        e->violations++, printf("drive without carrier at %u\n", e->now);
    e->prev_drive = o->drive;
    e->prev_relays = o->relays;
}

static void run(env_t *e, int ms) {
    for (int i = 0; i < ms; i++)
        env_step(e);
}

static int run_until(env_t *e, txg_state s, int max_ms) {
    for (int i = 0; i < max_ms; i++) {
        if (e->g.state == s)
            return i;
        env_step(e);
    }
    return e->g.state == s ? max_ms : -1;
}

static void test_sequence(void) {
    env_t e;
    env_init(&e, FIT_20_10);
    CHECK(e.g.out.relays == TCA_BAND(OSW_BANK_20) && !e.g.out.drive && !e.g.out.clk2, "receive on bank 20");
    CHECK(txg_request(&e.g, TXSRC_PTT, 14074000, FULL) == TXR_OK, "PTT on 20 m accepted");
    CHECK(e.g.state == TXS_RELAYS && e.g.out.relays == bands_relays_tx(OSW_BANK_20) && e.g.out.clk2 &&
              !e.g.out.drive,
          "relays first, carrier enabled, drive off");
    uint32_t t0 = e.now;
    CHECK(txg_request(&e.g, TXSRC_CAT, 14074000, FULL) == TXR_BUSY, "second source refused while busy");
    int n = run_until(&e, TXS_DRIVE, 100);
    uint32_t t_drive = e.now;
    CHECK(n >= 6, "drive on at least 5 ms after the relays read back (%d ms)", n);
    run_until(&e, TXS_ON, 100);
    CHECK(e.now - t_drive >= 2, "envelope at least 1.5 ms after the drive (%u ms)", e.now - t_drive);
    CHECK(e.now - t0 < 20, "on the air within 20 ms (%u ms)", e.now - t0);
    run(&e, 20);
    CHECK(NEAR(e.g.out.env_peak_v, V20, 0.01) && e.g.limit == TXL_NONE,
          "%s asks %.2f V, no limit (%.2f, %s)", g_brd->name, V20, e.g.out.env_peak_v,
          txg_limit_text(e.g.limit));
    CHECK(e.g.swr < 1.3f && e.g.swr > 0.9f, "matched load seen (%.2f)", e.g.swr);
    txg_release(&e.g, TXSRC_CAT);
    run(&e, 2);
    CHECK(e.g.state == TXS_ON, "release by another source ignored");
    txg_release(&e.g, TXSRC_PTT);
    env_step(&e);
    CHECK(e.g.state == TXS_RAMPDOWN && !e.g.out.env && e.g.out.drive, "release: envelope off, drive on");
    run_until(&e, TXS_DRIVE_OFF, 100);
    CHECK(!e.g.out.drive && e.venv < 0.5f, "drive off only below 0.5 V");
    run_until(&e, TXS_RX, 100);
    CHECK(e.g.out.relays == TCA_BAND(OSW_BANK_20) && !e.g.out.clk2, "back to receive");
    CHECK(e.violations == 0, "no invariant violated (%d)", e.violations);

    // release while the relays still switch: the drive never runs
    CHECK(txg_request(&e.g, TXSRC_KEY, 14030000, FULL) == TXR_OK, "key on 20 m");
    env_step(&e);
    txg_release(&e.g, TXSRC_KEY);
    env_step(&e);
    CHECK(e.g.state == TXS_DRIVE_OFF && !e.g.out.drive, "short tap: no drive");
    run_until(&e, TXS_RX, 50);
    CHECK(e.violations == 0, "no invariant violated (%d)", e.violations);

    // split across banks: receive on 30 m (bank 20), transmit on 10 m
    txg_set_rx_bank(&e.g, OSW_BANK_20);
    CHECK(txg_request(&e.g, TXSRC_PTT, 28400000, FULL) == TXR_OK, "transmit on 10 m");
    CHECK(e.g.out.relays == bands_relays_tx(OSW_BANK_10), "relays of the transmit bank");
    run_until(&e, TXS_ON, 100);
    txg_release(&e.g, TXSRC_PTT);
    run_until(&e, TXS_RX, 100);
    CHECK(e.g.out.relays == TCA_BAND(OSW_BANK_20), "back to the receive bank");
    CHECK(e.violations == 0, "no invariant violated (%d)", e.violations);
}

static void test_refusals(void) {
    env_t e;
    env_init(&e, 0);
    CHECK(txg_request(&e.g, TXSRC_PTT, 14074000, FULL) == TXR_NOT_FITTED, "no stage fitted by default");
    env_init(&e, FIT_20_10);
    // the board: chosen, the one of the tables in use, and the one its ID says
    osw_board_id me = g_brd->id, other = me == BOARD_25W ? BOARD_5W : BOARD_25W;
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_OK, "the board chosen, its ID and the tables agree");
    e.g.cfg.board = BOARD_NONE;
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_NO_BOARD, "no board chosen in the settings");
    e.g.cfg.board = other;
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_WRONG_BOARD, "the other board chosen");
    e.m.board = other;
    run(&e, 1);
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_WRONG_BOARD, "the other board's ID too, but not the tables");
    e.g.cfg.board = me;
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_WRONG_BOARD, "the other board's ID");
    e.m.board = BOARD_NONE;
    run(&e, 1);
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_WRONG_BOARD, "an unknown ID");
    e.m.board = me;
    run(&e, 1);
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_OK, "the right ID again");
    CHECK(txg_check(&e.g, TXSRC_PTT, 3700000) == TXR_NOT_FITTED, "80 m not fitted");
    CHECK(txg_check(&e.g, TXSRC_PTT, 10136000) == TXR_RX_ONLY, "30 m receive only");
    CHECK(txg_check(&e.g, TXSRC_PTT, 13000000) == TXR_RX_ONLY, "outside the bands");
    CHECK(txg_check(&e.g, TXSRC_PTT, 27185000) == TXR_11M_JUMPER, "11 m with JP203 closed");
    e.m.tx11_cut = true;
    run(&e, 1);
    CHECK(txg_check(&e.g, TXSRC_PTT, 27185000) == TXR_11M_SETTING, "11 m without the setting");
    e.g.cfg.tx11_enabled = true;
    CHECK(txg_check(&e.g, TXSRC_PTT, 27185000) == TXR_OK, "11 m with both");
    e.g.cfg.max_pep_w[OSW_BANK_COUNT] = 0.0f;
    CHECK(txg_check(&e.g, TXSRC_PTT, 27185000) == TXR_NOT_ALLOWED, "11 m with no power allowed");
    CHECK(txg_check(&e.g, TXSRC_TEST, 14074000) == TXR_NOT_ARMED, "console test needs arming");
    txg_arm(&e.g, true);
    CHECK(txg_check(&e.g, TXSRC_TEST, 14074000) == TXR_OK, "armed console test");
    e.m.vin = 10.2f;
    run(&e, 1);
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_VIN_LOW, "supply below 10.5 V");
    e.m.vin = 16.4f;
    run(&e, 1);
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_VIN_HIGH, "supply above 16 V");
    e.m.vin = 13.8f;
    e.m.si_locked = false;
    run(&e, 1);
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_SI5351, "synthesizer unlocked");
    e.m.si_locked = true;
    e.m.valid = false;
    run(&e, 1);
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_NO_SENSORS, "no readings");
    e.m.valid = true;
    run(&e, 1);
    txg_tick(&e.g, NULL, e.now + 60);   // readings 60 ms old
    CHECK(txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_NO_SENSORS, "stale readings");
}

static void test_stops(void) {
    env_t e;
    env_init(&e, FIT_20_10);
    // console test: heartbeat and its own time limit
    txg_arm(&e.g, true);
    CHECK(txg_request(&e.g, TXSRC_TEST, 14074000, FULL) == TXR_OK, "console test");
    run_until(&e, TXS_ON, 50);
    CHECK(e.g.out.env_peak_v < 5.2f && e.g.limit == TXL_SOURCE, "console test capped at %.0f W (%.2f V)",
          g_brd->test_max_w, e.g.out.env_peak_v);
    run(&e, 1400);
    CHECK(e.g.state == TXS_ON, "still on within the heartbeat");
    run(&e, 200);
    CHECK(e.g.state != TXS_ON && e.g.last == TXR_HEARTBEAT, "heartbeat lost stops it");
    run_until(&e, TXS_RX, 100);
    CHECK(txg_request(&e.g, TXSRC_TEST, 14074000, g_brd->test_max_w) == TXR_OK, "again");
    for (int i = 0; i < 31000 && e.g.state != TXS_RAMPDOWN; i++) {
        if (i % 500 == 0)
            txg_heartbeat(&e.g);
        env_step(&e);
    }
    CHECK(e.g.last == TXR_TIMEOUT, "console test stops after 30 s (%s)", txg_reason_text(e.g.last));
    run_until(&e, TXS_RX, 100);

    // trips: one is forgiven at the next press, three in 10 s latch
    for (int k = 0; k < 3; k++) {
        CHECK(txg_request(&e.g, TXSRC_PTT, 14074000, FULL) == TXR_OK, "PTT %d", k);
        run_until(&e, TXS_ON, 50);
        txg_trip(&e.g, TXR_SWR);
        CHECK(e.g.state == TXS_RAMPDOWN && !e.g.out.env && e.g.out.drive, "trip: envelope off, drive on");
        run_until(&e, TXS_RX, 100);
        CHECK(e.g.last == TXR_SWR || e.g.last == TXR_REPEATED, "trip reason kept");
    }
    CHECK(e.g.fault == TXR_REPEATED, "three trips latch");
    CHECK(txg_request(&e.g, TXSRC_PTT, 14074000, FULL) == TXR_FAULT, "latched fault refuses");
    txg_clear_fault(&e.g);
    CHECK(txg_request(&e.g, TXSRC_PTT, 14074000, FULL) == TXR_OK, "cleared");
    run_until(&e, TXS_ON, 50);

    // forward power missing (lost drive, shorted transistor, open relay)
    e.rf_auto = false;
    for (int i = 0; i < 5 && e.g.state == TXS_ON; i++) {
        txg_rf(&e.g, 0.05f, 0.0f, 100.0f);
        txg_tick(&e.g, &e.m, ++e.now);
    }
    CHECK(e.g.last == TXR_FWD_LOW && e.g.state == TXS_RAMPDOWN, "forward power missing trips (%s)",
          txg_reason_text(e.g.last));
    e.rf_auto = true;
    run_until(&e, TXS_RX, 100);
    CHECK(e.violations == 0, "no invariant violated (%d)", e.violations);

    // relays do not read back
    env_init(&e, FIT_20_10);
    e.freeze_rb = true;
    CHECK(txg_request(&e.g, TXSRC_PTT, 14074000, FULL) == TXR_OK, "PTT");
    run(&e, 60);
    CHECK(e.g.fault == TXR_RELAY && !e.g.out.drive, "relay readback wrong: latched, drive never on");
    e.freeze_rb = false;
    run_until(&e, TXS_RX, 50);
    CHECK(e.violations == 0, "no invariant violated (%d)", e.violations);

    // CLK2 does not come (the phase path did not get the Si5351's bus): no drive, no fault
    env_init(&e, FIT_20_10);
    e.no_clk2 = true;
    CHECK(txg_request(&e.g, TXSRC_PTT, 14074000, FULL) == TXR_OK, "PTT");
    run(&e, 30);
    CHECK(e.g.state == TXS_RELAYS && !e.g.out.drive, "waits for CLK2 with the drive off");
    run_until(&e, TXS_RX, 60);
    CHECK(e.g.state == TXS_RX && e.g.last == TXR_SI5351 && e.g.fault == TXR_OK && e.violations == 0,
          "no CLK2 within 50 ms: back to receive (%s), nothing latched", txg_reason_text(e.g.last));
    e.no_clk2 = false;
    // CLK2 lost while transmitting: the off sequence
    CHECK(txg_request(&e.g, TXSRC_PTT, 14074000, FULL) == TXR_OK, "PTT");
    run_until(&e, TXS_ON, 50);
    e.no_clk2 = true;
    run_until(&e, TXS_RX, 80);
    CHECK(e.g.last == TXR_SI5351 && e.violations == 0, "CLK2 lost: off (%s), no invariant violated (%d)",
          txg_reason_text(e.g.last), e.violations);
    e.no_clk2 = false;
    // a stop for a reason that is no fault (the PTT watchdog)
    CHECK(txg_request(&e.g, TXSRC_CAT, 14074000, FULL) == TXR_OK, "CAT");
    run_until(&e, TXS_ON, 50);
    txg_stop(&e.g, TXR_PC_SILENT);
    run_until(&e, TXS_RX, 80);
    CHECK(e.g.last == TXR_PC_SILENT && e.g.fault == TXR_OK && e.violations == 0, "stopped: %s, nothing latched",
          txg_reason_text(e.g.last));

    // V_ENV does not fall: the drive stays on for good
    env_init(&e, FIT_20_10);
    CHECK(txg_request(&e.g, TXSRC_PTT, 14074000, FULL) == TXR_OK, "PTT");
    run_until(&e, TXS_ON, 50);
    run(&e, 20);
    e.stuck = true;
    txg_release(&e.g, TXSRC_PTT);
    run(&e, 100);
    CHECK(e.g.state == TXS_STUCK && e.g.out.drive && e.g.fault == TXR_VENV_STUCK, "stuck: drive stays on");
    txg_clear_fault(&e.g);
    CHECK(e.g.fault == TXR_VENV_STUCK && txg_check(&e.g, TXSRC_PTT, 14074000) == TXR_FAULT, "stuck stays");
    CHECK(e.violations == 0, "no invariant violated (%d)", e.violations);

    // a supply that sags below 10.5 V for longer than 100 ms
    env_init(&e, FIT_20_10);
    txg_request(&e.g, TXSRC_PTT, 14074000, FULL);
    run_until(&e, TXS_ON, 50);
    e.m.vin = 10.3f;
    run(&e, 50);
    CHECK(e.g.state == TXS_ON, "a short sag is tolerated");
    run(&e, 80);
    CHECK(e.g.last == TXR_VIN_LOW && e.g.state != TXS_ON, "a long sag stops (%s)", txg_reason_text(e.g.last));
    e.m.vin = 13.8f;
    run_until(&e, TXS_RX, 100);
    CHECK(e.violations == 0, "no invariant violated (%d)", e.violations);
}

static void test_limits(void) {
    env_t e;
    env_init(&e, FIT_20_10);
    e.g.cfg.max_pep_w[OSW_BANK_20] = 0.4f * FULL;
    txg_request(&e.g, TXSRC_PTT, 14074000, FULL);
    run_until(&e, TXS_ON, 50);
    run(&e, 5);
    CHECK(NEAR(e.g.out.env_peak_v, V20 * sqrtf(0.4f), 0.01) && e.g.limit == TXL_SETTING,
          "band limit %.0f W: %.2f V (%s)", 0.4f * FULL, e.g.out.env_peak_v, txg_limit_text(e.g.limit));
    txg_release(&e.g, TXSRC_PTT);
    run_until(&e, TXS_RX, 100);

    e.g.cfg.max_pep_w[OSW_BANK_20] = FULL;
    e.m.vin = 11.0f;
    run(&e, 1);
    txg_request(&e.g, TXSRC_PTT, 14074000, FULL);
    run_until(&e, TXS_ON, 50);
    run(&e, 20);
    // 11 V as VIN_SENSE reads them, behind the fuse and the reverse-polarity part: only the converter's own losses
    // come off
    const lim_tab *l = g_brd->lim;
    float want = l->sup_d_max * 11.0f - e.m.ipa * l->sup_r_series;
    CHECK(e.g.limit == TXL_SUPPLY && NEAR(e.g.out.env_peak_v, want, 0.01) && want < 10.4f,
          "11 V supply limits V_ENV to %.2f V (%.2f)", e.g.out.env_peak_v, want);
    txg_release(&e.g, TXSRC_PTT);
    run_until(&e, TXS_RX, 100);
    e.m.vin = 13.8f;

    // an open line: V_ENV down to the drain limit of SWR 30 (the fast trip is core 1's)
    txg_request(&e.g, TXSRC_PTT, 14074000, FULL);
    run_until(&e, TXS_ON, 50);
    e.ref_ratio = 0.9f;
    run(&e, 1);
    CHECK(e.g.swr == 30.0f && e.g.limit == TXL_SWR &&
              NEAR(e.g.out.env_peak_v, L20->v_env_drain[LIM_NSWR - 1], 0.01),
          "open line: V_ENV at the drain limit (%.2f V, %s)", e.g.out.env_peak_v, txg_limit_text(e.g.limit));
    float vmax = 0.0f;
    for (int i = 0; i < 3000; i++) {   // the GaN transistor is hot within milliseconds, the BS170 within a second
        env_step(&e);
        vmax = osw_maxf(vmax, e.g.out.env_peak_v);
    }
    CHECK(vmax <= L20->v_env_drain[LIM_NSWR - 1] + 1e-3f && e.g.limit == TXL_HEAT,
          "then the heat takes it further back (%.2f V, %s)", e.g.out.env_peak_v, txg_limit_text(e.g.limit));
    txg_release(&e.g, TXSRC_PTT);
    run_until(&e, TXS_RX, 100);
    e.ref_ratio = 0.003f;

    // heat: a hot sensor and a long carrier into a bad load; the estimate is held at tj_max
    env_init(&e, FIT_20_10);
    e.m.t_pa = 95.0f;
    e.ref_ratio = 0.3f;   // SWR 2 to 3 at full power
    e.g.cfg.timeout_s = 600;
    txg_request(&e.g, TXSRC_PTT, 14000000, FULL);
    run_until(&e, TXS_ON, 50);
    float tj_max = 0.0f;
    bool limited = false;
    for (int i = 0; i < 20000; i++) {
        env_step(&e);
        if (e.g.tj > tj_max)
            tj_max = e.g.tj;
        if (e.g.limit == TXL_HEAT)
            limited = true;
    }
    CHECK(limited, "the heat regulator takes V_ENV back");
    CHECK(tj_max < e.g.cfg.tj_max + 1.0f, "estimate held below %.0f C (max %.1f)", e.g.cfg.tj_max, tj_max);
    CHECK(e.g.tj > e.g.cfg.tj_max - 6.0f, "and close to it, not far below (%.1f)", e.g.tj);
    CHECK(e.g.state == TXS_ON, "still transmitting, with less power");
    txg_release(&e.g, TXSRC_PTT);
    run_until(&e, TXS_RX, 100);
    CHECK(txg_check(&e.g, TXSRC_PTT, 14000000) == TXR_HOT || e.g.tj <= e.g.cfg.tj_max - 5.0f,
          "a hot transistor refuses a new transmission");
    CHECK(e.violations == 0, "no invariant violated (%d)", e.violations);

    // trip levels of the tuning carrier
    env_init(&e, FIT_20_10);
    txg_request(&e.g, TXSRC_TUNE, 14100000, g_brd->ana_w);
    CHECK(e.g.out.trip_level == CPL_TRIP_OFF, "the analyser's %.1f W: no REF trip", g_brd->ana_w);
    txg_release(&e.g, TXSRC_TUNE);
    run_until(&e, TXS_RX, 50);
    txg_request(&e.g, TXSRC_TUNE, 14100000, 0.1f * g_brd->tune_dw);
    CHECK(e.g.out.trip_level == CPL_TRIP_RELAXED, "tuning at %.1f W: relaxed", 0.1f * g_brd->tune_dw);
    txg_release(&e.g, TXSRC_TUNE);
    run_until(&e, TXS_RX, 50);
    txg_request(&e.g, TXSRC_PTT, 14100000, 0.1f * g_brd->tune_dw);
    CHECK(e.g.out.trip_level == CPL_TRIP_NORMAL, "voice: normal");
    txg_release(&e.g, TXSRC_PTT);
    run_until(&e, TXS_RX, 50);
}

// The top of 10 m: the 25 W board goes above 11 V for full power there, as far as the supply, the drain and the heat
// let it; the 5 W board stays at 11 V.
static void test_top(void) {
    env_t e;
    env_init(&e, FIT_20_10);
    bool big = g_brd->id == BOARD_25W;
    static const struct { uint32_t f; float v; } at[] = {{28000000, 11.0f}, {29000000, 11.78f}, {29690000, 12.59f}};
    for (int i = 0; i < 3; i++) {
        float want = big ? at[i].v : 11.0f;
        CHECK(txg_request(&e.g, TXSRC_PTT, at[i].f, FULL) == TXR_OK, "PTT on %.2f MHz", at[i].f * 1e-6);
        run_until(&e, TXS_ON, 50);
        run(&e, 50);
        CHECK(e.g.state == TXS_ON && e.g.limit == TXL_NONE && NEAR(e.g.out.env_peak_v, want, 0.01),
              "%s board, %.2f MHz: %.2f V for full power (%.2f, %s)", g_brd->name, at[i].f * 1e-6, want,
              e.g.out.env_peak_v, txg_limit_text(e.g.limit));
        CHECK(NEAR(e.g.fwd_v, txg_fwd_expected_v(&e.g, e.venv), 0.01), "FWD as full power there");
        txg_release(&e.g, TXSRC_PTT);
        run_until(&e, TXS_RX, 100);
    }
    // 12 V behind the fuse: the converter ends below the ceiling, and that is the limit
    e.m.vin = 12.0f;
    run(&e, 1);
    txg_request(&e.g, TXSRC_PTT, 29690000, FULL);
    run_until(&e, TXS_ON, 50);
    run(&e, 20);
    const lim_tab *l = g_brd->lim;
    float vs = l->sup_d_max * 12.0f - e.m.ipa * l->sup_r_series;
    CHECK(big ? e.g.limit == TXL_SUPPLY && NEAR(e.g.out.env_peak_v, vs, 0.01) : NEAR(e.g.out.env_peak_v, 11.0, 0.01),
          "%s board from 12 V: %.2f V (%s)", g_brd->name, e.g.out.env_peak_v, txg_limit_text(e.g.limit));
    e.m.vin = 13.8f;
    // an open line there: down to the drain's limit, as on every band
    e.ref_ratio = 0.9f;
    run(&e, 1);
    CHECK(e.g.out.env_peak_v <= l->band[OSW_BANK_10].v_env_drain[LIM_NSWR - 1] + 1e-3f,
          "%s board, open line at 29.69 MHz: %.2f V", g_brd->name, e.g.out.env_peak_v);
    txg_release(&e.g, TXSRC_PTT);
    run_until(&e, TXS_RX, 100);
    CHECK(e.violations == 0, "no invariant violated (%d)", e.violations);
}

// An antenna that takes more than 50 ohm would, or less: the forward power held at the power asked for.
static void on_air(env_t *e, uint32_t f_hz, float w) {
    CHECK(txg_request(&e->g, TXSRC_PTT, f_hz, w) == TXR_OK, "%s: %.3f MHz accepted", g_brd->name, f_hz * 1e-6);
    run_until(e, TXS_ON, 50);
}

static void off_air(env_t *e) {
    txg_release(&e->g, TXSRC_PTT);
    run_until(e, TXS_RX, 100);
}

static void test_held(void) {
    env_t e;
    txg *g = &e.g;
    env_init(&e, FIT_20_10);
    // one that takes 1.3 times the amplitude, 1.69 times the power
    e.takes = 1.3f;
    on_air(&e, 14074000, FULL);
    float v = 0.0f, fall = 0.0f;
    CHECK(g->over == 1.0f, "%s: the first transmission begins with the V_ENV for 50 ohm (%.3f)", g_brd->name, g->over);
    for (int i = 0; i < 20; i++) {
        float was = g->over;
        env_step(&e);
        fall = osw_maxf(fall, 1.0f - was / g->over);
        v = g->out.env_peak_v;
    }
    CHECK(NEAR(v, V20 / 1.3, 0.02) && fall < 0.041f, "%s: V_ENV down to %.2f V, by %.1f %% a millisecond at most",
          g_brd->name, v, 100.0f * fall);
    CHECK(NEAR(coupler_power_w(g->fwd_v), FULL, 0.04 * FULL) && g->limit == TXL_NONE && g->over > 1.0f,
          "%s: %.2f W towards the antenna, no limit (%s)", g_brd->name, coupler_power_w(g->fwd_v),
          txg_limit_text(g->limit));
    int moves = 0;
    for (int i = 0; i < 400; i++) {   // readings that wobble by 1.5 %, and quiet milliseconds
        e.takes = 1.3f * (1.0f + 0.015f * (float)(i % 3 - 1));
        env_step(&e);
        moves += g->out.env_peak_v != v;
        v = g->out.env_peak_v;
    }
    CHECK(moves == 0, "%s: V_ENV rests (%d moves)", g_brd->name, moves);
    // the next one begins with it, up to 1 % away; further away and on another band as if nothing were known
    off_air(&e);
    e.takes = 1.3f;
    on_air(&e, 14200000, FULL);
    CHECK(NEAR(g->over, 1.3, 0.02) && g->out.env_peak_v < V20 / 1.27f, "%s: 14.200 MHz begins with V_ENV over %.3f",
          g_brd->name, g->over);
    off_air(&e);
    on_air(&e, 14349000, FULL);
    CHECK(g->over == 1.0f, "%s: 14.349 MHz begins with V_ENV over %.3f", g_brd->name, g->over);
    run(&e, 20);
    off_air(&e);
    on_air(&e, 28500000, FULL);
    CHECK(g->over == 1.0f, "%s: 10 m begins with V_ENV over %.3f", g_brd->name, g->over);
    off_air(&e);

    // one that takes less gets no more V_ENV than 50 ohm
    e.takes = 0.75f;
    on_air(&e, 14074000, FULL);
    float top = 0.0f;
    for (int i = 0; i < 300; i++) {
        env_step(&e);
        top = osw_maxf(top, g->out.env_peak_v);
    }
    CHECK(top <= V20 * 1.0001f && NEAR(g->out.env_peak_v, V20, 1e-4), "%s: an antenna that takes less: %.3f V at most, "
          "%.3f V for 50 ohm", g_brd->name, top, V20);
    // and another one all at once: known after a millisecond
    e.takes = 1.3f;
    run(&e, 12);
    CHECK(NEAR(g->out.env_peak_v, V20 / 1.3, 0.02), "%s: another antenna: %.2f V within 12 ms", g_brd->name,
          g->out.env_peak_v);
    e.takes = 1.0f;
    run(&e, 100);
    CHECK(NEAR(g->out.env_peak_v, V20, 0.02), "%s: 50 ohm again: %.2f V within 100 ms", g_brd->name, g->out.env_peak_v);
    off_air(&e);

    // the other limits stay what they are: V_ENV is the least of all
    const lim_tab *l = g_brd->lim;
    e.takes = 1.3f;
    e.ref_ratio = 0.9f;
    on_air(&e, 14074000, FULL);
    run(&e, 30);
    float drain = l->band[OSW_BANK_20].v_env_drain[LIM_NSWR - 1];
    CHECK(g->out.env_peak_v <= osw_minf(drain, V20 / 1.27f), "%s: into an open line %.2f V, the drain allows %.2f V",
          g_brd->name, g->out.env_peak_v, drain);
    e.ref_ratio = 0.003f;
    off_air(&e);

    // too little power to measure, and a transmission that is not to be held (the self-calibration)
    g->over = 1.0f;
    float w = 0.04f * FULL;   // 1 W, and 0.2 W
    on_air(&e, 14074000, w);
    run(&e, 50);
    CHECK(NEAR(g->out.env_peak_v, V20 * sqrtf(0.04f), 1e-3) && g->over_w == 0.0f, "%s: %.1f W: %.2f V, not measured",
          g_brd->name, w, g->out.env_peak_v);
    off_air(&e);
    on_air(&e, 14074000, FULL);
    run(&e, 20);
    off_air(&e);
    on_air(&e, 14074000, FULL);
    txg_hold(g, false);
    float over = g->over;
    e.takes = 1.1f;
    run(&e, 50);
    CHECK(NEAR(g->out.env_peak_v, V20, 1e-4) && over > 1.27f && g->over == over, "%s: not to be held: %.2f V, and "
          "nothing learnt (%.3f)", g_brd->name, g->out.env_peak_v, g->over);
    off_air(&e);
    e.takes = over;
    on_air(&e, 14074000, FULL);
    run(&e, 5);
    CHECK(g->hold && NEAR(g->out.env_peak_v, V20 / over, 1e-3), "%s: the next one is: %.2f V", g_brd->name,
          g->out.env_peak_v);
    off_air(&e);

    // the SWR trip in the first loud millisecond: the next transmission begins with what it saw
    g->over = 1.0f;
    e.takes = 1.35f;
    on_air(&e, 14074000, FULL);
    for (int i = 0; i < 50 && g->over_w == 0.0f; i++)
        env_step(&e);
    txg_trip(g, TXR_SWR);
    run_until(&e, TXS_RX, 100);
    on_air(&e, 14074000, FULL);
    CHECK(NEAR(g->over, 1.35, 0.01) && g->out.env_peak_v <= V20 / 1.33f, "%s: after a trip: V_ENV over %.3f, %.2f V",
          g_brd->name, g->over, g->out.env_peak_v);
    off_air(&e);
    CHECK(e.violations == 0, "no invariant violated (%d)", e.violations);
}

static void test_fast(void) {
    txg_fast f;
    txg_fast_build(&f, CPL_TRIP_NORMAL);
    const float vpc = ADC_VREF / ADC_CODES, floor_v = g_brd->ref_floor_v;
    const float r = g_brd->lim->cls_thr23[2], r3 = g_brd->lim->cls_max[2][3];   // 0.38 and 0.54; 0.31 and 0.46
    uint16_t fwd = (uint16_t)(coupler_fwd_v(FULL) / vpc);
    CHECK(!txg_fast_trip(&f, fwd, (uint16_t)(0.94f * r * fwd)), "full power, ratio %.2f: runs", 0.94f * r);
    CHECK(txg_fast_trip(&f, fwd, (uint16_t)(1.04f * r * fwd)), "full power, ratio %.2f: trips", 1.04f * r);
    CHECK(txg_fast_trip(&f, fwd, fwd), "full power into an open line: trips");
    CHECK(!txg_fast_trip(&f, 0, (uint16_t)(0.9f * floor_v / vpc)) &&
              txg_fast_trip(&f, 0, (uint16_t)(1.2f * floor_v / vpc)),
          "floor of %.2f V at no forward power", floor_v);
    txg_fast_build(&f, CPL_TRIP_RELAXED);
    CHECK(!txg_fast_trip(&f, fwd, (uint16_t)(0.9f * r3 * fwd)) && txg_fast_trip(&f, fwd, (uint16_t)(1.1f * r3 * fwd)),
          "relaxed: SWR 3 runs, an open line trips");
    txg_fast_build(&f, CPL_TRIP_OFF);
    CHECK(!txg_fast_trip(&f, fwd, 4095), "off: never");
}

void test_txguard(void) {
    for (int id = BOARD_COUNT - 1; id > BOARD_NONE; id--) {   // the 25 W board last: it stays
        board_use((osw_board_id)id);
        int f0 = t_fails;
        test_sequence();
        test_refusals();
        test_stops();
        test_limits();
        test_top();
        test_held();
        test_fast();
        CHECK(t_fails == f0, "these failed on the %s board", g_brd->name);
    }
    CHECK(!strcmp(txg_state_name(TXS_ON), "on") && !strcmp(txg_source_name(TXSRC_TUNE), "tune"), "names");
    for (int r = 0; r < TXR_COUNT; r++)
        CHECK(txg_reason_text((txg_reason)r)[0] != '?', "text of reason %d", r);
}
