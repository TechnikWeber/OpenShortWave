// The application, see app.h.
// SPDX-License-Identifier: MIT
#include "app.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

#include "ana.h"
#include "beacon.h"
#include "ft8rx.h"
#include "ft8tx.h"
#include "board.h"
#include "cmds.h"
#include "hal.h"
#include "rx.h"
#include "pics.h"
#include "sstvcmd.h"
#include "sstvrx.h"
#include "sstvtx.h"
#include "tx.h"
#include "txcal.h"
#include "txfollow.h"
#include "mem.h"
#include "qlog.h"
#include "vmem.h"
#include "util.h"

osw_app g_app;

static const uint32_t k_steps[] = {10, 100, 1000, 10000};

static void con_write(void *ctx, const char *s, size_t n) {
    (void)ctx;
    hal_con_write(s, n);
}

static void cat_write(void *ctx, const char *s, size_t n) {
    (void)ctx;
    hal_cat_write(s, n);
}

static void on_line(void *ctx) {
    (void)ctx;
    hal_lock();
    txg_heartbeat(&g_app.txg);
    hal_unlock();
    tx_pc_alive();
}

static void on_key(void *ctx, key_ctrl c, key_action a, bool down) {
    (void)ctx;
    app_key_action(c, a, down);
}

// Asynchronous events: only between commands, so that they never land inside an answer.
static bool event_begin(const char *name) {
    if (!g_app.events || g_app.con.out.open)
        return false;
    out_event(&g_app.con.out, name);
    return true;
}

out_t *app_event_begin(const char *name) {
    return event_begin(name) ? &g_app.con.out : NULL;
}

static int fw_code(void) {
    int a = 0, b = 0, c = 0;
    sscanf(OSW_FW_VERSION, "%d.%d.%d", &a, &b, &c);
    return a * 10000 + b * 100 + c;
}

// ---------------------------------------------------------------- CAT hooks
static bool cat_tx(void *ctx, bool on) {
    (void)ctx;
    bool fw;
    txg_reason r = app_tx_request(TXSRC_CAT, on, &fw);
    return !on || (r == TXR_OK && !fw);
}

static bool cat_transmitting(void *ctx) {
    (void)ctx;
    hal_lock();
    bool t = txg_transmitting(&g_app.txg);
    hal_unlock();
    return t;
}

static int cat_power(void *ctx) {
    (void)ctx;
    osw_bank b = g_app.radio.rx_bank;
    return b >= 0 ? (g_app.set.max_pep_dw[b] + 5) / 10 : 0;
}

// ---------------------------------------------------------------- set-up
static void keys_from_settings(key_config *kc) {
    keys_default_config(kc);
    for (int c = 0; c < KEY_CTRL_COUNT; c++)
        for (int g = 0; g < KEY_G_COUNT; g++)
            kc->map[c][g] = g_app.set.key_map[c][g] < ACT_COUNT ? g_app.set.key_map[c][g] : ACT_NONE;
    if (g_app.set.key_long_ms >= 200 && g_app.set.key_long_ms <= 3000)
        kc->long_ms = g_app.set.key_long_ms;
    if (g_app.set.key_double_ms >= 100 && g_app.set.key_double_ms <= 1000)
        kc->double_ms = g_app.set.key_double_ms;
}

// The calibration from the flash, if it was measured on the board in use; another board's stays there unused.
static void load_cal(void) {
    g_app.cal_loaded = store_load_cal(&g_app.cal);
    osw_board_id b = g_app.cal.board != BOARD_NONE ? (osw_board_id)g_app.cal.board : BOARD_25W;
    g_app.cal_other = g_app.cal_loaded == STORE_LOADED && b != g_brd->id;
    if (g_app.cal_other) {
        cal_default(&g_app.cal);
        g_app.cal_loaded = STORE_DEFAULTS;
    }
}

// The tables that count (boards.h): those of the board ID as U203 gave it at the start; without one those of the
// settings, else of the 25 W board, which then only scale the displays: without an ID nothing transmits. Never while
// transmitting. True if they changed: the calibration is the board's as well (load_cal).
static bool use_board(void) {
    osw_board_id id = g_app.board_read != BOARD_NONE ? g_app.board_read : (osw_board_id)g_app.set.board;
    if (!board_get(id))
        id = BOARD_25W;
    if (id == g_brd->id)
        return false;
    hal_lock();
    bool rx = !txg_transmitting(&g_app.txg);
    if (rx)
        board_use(id);
    hal_unlock();
    return rx;
}

void app_apply_txg_config(void) {
    if (use_board())
        load_cal();
    settings_fit(&g_app.set, g_brd);
    txg_config c;
    txg_default_config(&c);
    c.board = (osw_board_id)g_app.set.board;
    c.stages_fitted = g_app.set.stages_fitted;
    c.tx11_enabled = g_app.set.tx11_enabled != 0;
    for (int i = 0; i <= OSW_BANK_COUNT; i++)
        c.max_pep_w[i] = g_app.set.max_pep_dw[i] * 0.1f;
    c.tune_max_w = g_app.set.tune_dw * 0.1f;
    if (g_app.set.tx_timeout_s)
        c.timeout_s = g_app.set.tx_timeout_s;
    c.region = g_app.set.region;
    if (g_app.test_cap_w > 0.0f)
        c.test_max_w = g_app.test_cap_w;
    hal_lock();
    g_app.txg.cfg = c;
    hal_unlock();
}

void app_set_board(osw_board_id id) {
    if (id == g_app.set.board)
        return;
    g_app.set.board = (uint8_t)id;
    if (board_get(id))
        settings_powers(&g_app.set, board_get(id));
    app_apply_txg_config();
}

void app_set_defaults(void) {
    settings_default(&g_app.set);
    if (use_board())
        load_cal();
    settings_powers(&g_app.set, g_brd);
    app_apply_txg_config();
    app_keys_reload();
}

void app_set_test_cap(float w) {
    txg_config d;
    txg_default_config(&d);
    g_app.test_cap_w = w > 0.0f ? w : 0.0f;
    hal_lock();
    g_app.txg.cfg.test_max_w = w > 0.0f ? w : d.test_max_w;
    hal_unlock();
}

// The synthesizer from its probe on, at the dial and with the calibrated crystal; without the 13.8 V only its plans.
static bool synth_start(void) {
    return synth_init(&g_app.synth, cal_xtal_hz(&g_app.cal), app_rx_lo_hz(), radio_tx_hz(&g_app.radio), g_app.supply);
}

bool app_set_xtal(void) {
    if (g_app.supply)
        return synth_set_xtal(&g_app.synth, cal_xtal_hz(&g_app.cal));
    synth_start();
    return true;
}

bool app_synth_restart(void) {
    return synth_start();
}

bool app_transmitting(void) {
    hal_lock();
    bool tx = txg_transmitting(&g_app.txg);
    hal_unlock();
    return tx;
}

const char *app_save_cal(void) {
    if (app_transmitting())   // a flash write parks core 1, and with it the protection's tick
        return "not while transmitting";
    g_app.cal.board = (uint8_t)g_brd->id;
    if (!store_save_cal(&g_app.cal))
        return "flash write failed";
    g_app.cal_loaded = STORE_LOADED;
    g_app.cal_other = false;
    return NULL;
}

uint32_t app_rx_lo_hz(void) {
    int64_t f = (int64_t)radio_rx_hz(&g_app.radio) + g_app.lo_offset_hz;
    return f > 0 ? (uint32_t)f : 0u;
}

// ---------------------------------------------------------------- the 13.8 V
// The PC's USB alone runs the Pico and U203, U204 and U1003 on its 3.3 V: the console, CAT, the settings and a new
// firmware need no more. The Si5351, the codec, the relays, the PA and the display live on the 13.8 V. VIN_SENSE says
// when they are there; then the firmware sets those devices up, each time anew, as they have forgotten what they were
// told, and when they go it stops them (hal_supply). Without U204 nobody can tell: the 13.8 V count as there, and
// the display helps to find the fault.
//
// Readings in a row, not a time: one that went wrong on the bus must not count for as long as a slow redraw takes.
#define VIN_ON_V 9.0f     // the board takes 9 to 16 V
#define VIN_ON_N 12u      // a reading comes every 8 ms: 0.1 s, for a plug that bounces and a supply that rises slowly
#define VIN_OFF_V 7.0f    // transmitting ends well above (txg_config.vin_min)
#define VIN_OFF_N 3u
#define VIN_USB_V 5.0f    // below: nothing is plugged in; above it, but too low: a fault

static void hk_round(void) {   // fresh readings: one round of every housekeeping channel
    uint32_t t0 = hal_ms();
    while (hal_ms() - t0 < 15) {
        hk_poll(&g_app.hk, &g_app.cal, hal_ms());
        hal_delay_ms(1);
    }
}

static void supply_set(bool on) {
    g_app.supply = on;
    if (!on) {
        hal_lock();
        txg_stop(&g_app.txg, TXR_VIN_LOW);
        hal_unlock();
    }
    synth_start();   // the receive LO before the codec listens
    if (on && !synth_locked(&g_app.synth))
        evlog_add(&g_app.nv->log, hal_ms(), EV_SI5351, g_app.synth.status, g_app.synth.present);
    hal_supply(on);
    g_app.hk.codec = on && hal_i2c_probe(I2C_ADDR_PCM3060);   // it answers once its clock runs
}

static void supply_log(void) {
    evlog_add(&g_app.nv->log, hal_ms(), EV_SUPPLY, g_app.supply, (int32_t)lroundf(1000.0f * g_app.hk.vin));
}

static void supply_poll(void) {
    const hk_t *h = &g_app.hk;
    if (g_app.bench || !h->ads || h->t_ads[ADS_CH_VIN] == g_app.t_vin)
        return;
    g_app.t_vin = h->t_ads[ADS_CH_VIN];
    bool there = h->vin >= (g_app.supply ? VIN_OFF_V : VIN_ON_V);
    if (there == g_app.supply) {
        g_app.n_vin = 0;
        return;
    }
    if (g_app.n_vin < VIN_ON_N)
        g_app.n_vin++;
    if (g_app.n_vin < (there ? VIN_ON_N : VIN_OFF_N) || (there && !tx_bus_free()))
        return;
    g_app.n_vin = 0;
    supply_set(there);
    supply_log();
    g_app.post_fail = app_post(NULL);
    if (event_begin("supply")) {
        out_bool(&g_app.con.out, "on", g_app.supply);
        out_float(&g_app.con.out, "vin_v", h->vin, 2);
        out_end(&g_app.con.out, 0);
    }
}

const char *app_no_samples(void) {
    return g_app.supply ? "the codec?" : "it waits for the 13.8 V";
}

void app_init(bool bench) {
    memset(&g_app, 0, sizeof g_app);
    g_app.bench = bench;
    g_app.t_boot = hal_ms();
    g_app.nv = hal_noinit(sizeof(app_noinit));
    evlog_init(&g_app.nv->log, true);
    bb_init(&g_app.nv->bb, true);
    hal_info hi;
    hal_get_info(&hi);
    evlog_add(&g_app.nv->log, hal_ms(), EV_BOOT, hi.watchdog_reset ? 1 : 0, fw_code());
    if (hi.watchdog_reset)
        evlog_add(&g_app.nv->log, hal_ms(), EV_WATCHDOG, 0, 0);

    // the board first, by its ID on U203 (hk_init moves no relay): the powers, the limits and the calibration are its
    g_app.set_loaded = store_load_settings(&g_app.set);
    hk_init(&g_app.hk);
    g_app.board_read = g_app.hk.board;
    use_board();
    load_cal();
    if (g_app.set_loaded != STORE_LOADED)
        settings_powers(&g_app.set, g_brd);
    evlog_add(&g_app.nv->log, hal_ms(), EV_SETTINGS, g_app.set_loaded == STORE_LOADED ? 0 : 1,
              g_app.cal_loaded == STORE_LOADED ? 0 : g_app.cal_other ? 2 : 1);

    // then the transmit protection: it holds the relays at receive
    txg_config tc;
    txg_default_config(&tc);
    txg_init(&g_app.txg, &tc);
    app_apply_txg_config();

    radio_init(&g_app.radio, g_app.set.vfo_hz[0], g_app.set.vfo_hz[1], (osw_mode)g_app.set.mode, g_app.set.region);
    if (g_app.set.vfo)
        radio_swap(&g_app.radio);
    txg_set_rx_bank(&g_app.txg, g_app.radio.rx_bank);

    g_app.lo_offset_hz = RX_IF_HZ;   // the signal heard clear of the detector's DC and 1/f noise
    hk_round();
    supply_set(bench || !g_app.hk.ads || g_app.hk.vin >= VIN_ON_V);
    if (!g_app.supply)
        supply_log();
    g_app.radio.changed = 0;

    key_config kc;
    keys_from_settings(&kc);
    keys_init(&g_app.keys, &kc, on_key, NULL);
    g_app.enc_used = hal_enc_count();

    cat_init(&g_app.cat, &g_app.radio, cat_write, NULL);
    g_app.cat.tx = cat_tx;
    g_app.cat.transmitting = cat_transmitting;
    g_app.cat.power_w = cat_power;

    cons_init(&g_app.con, con_write, NULL);
    cons_on_line(&g_app.con, on_line, NULL);
    cmds_register(&g_app.con);
    rx_init();
    follow_init();
    tx_init(&g_app.con);
    txcal_init();
    vmem_init(&g_app.con);
    mem_init(&g_app.con);
    beacon_init(&g_app.con);
    ana_init(&g_app.con);
    ft8rx_init();
    ft8tx_init(&g_app.con);
    pics_init();
    sstvrx_init();
    sstvtx_init();
    sstvcmd_init(&g_app.con);
    qlog_init(&g_app.con);

    g_app.post_fail = app_post(NULL);
}

bool app_utc_ms(int64_t *ms) {
    if (g_app.utc_ms0 == 0)
        return false;
    *ms = g_app.utc_ms0 + hal_ms();
    return true;
}

void app_set_utc_ms(int64_t ms) {
    g_app.utc_ms0 = ms - hal_ms();
    if (g_app.utc_ms0 == 0)
        g_app.utc_ms0 = 1;
}

void app_keys_reload(void) {
    key_config kc;
    keys_from_settings(&kc);
    keys_release_all(&g_app.keys);
    g_app.keys.cfg = kc;
}

// ---------------------------------------------------------------- running
const char *app_knob_name(int k) {
    static const char *const names[KNOB_COUNT] = {"frequency", "volume", "filter", "rit", "power"};
    return k >= 0 && k < KNOB_COUNT ? names[k] : "?";
}

void app_knob_turn(int d, uint32_t now, bool accel) {
    osw_radio *r = &g_app.radio;
    switch (g_app.knob) {
    case KNOB_VOL:   // 2 per detent: from 0 to 100 in 50 detents
        rx_set_vol(g_rx.vol + 2 * d);
        break;
    case KNOB_FILTER:
        rx_filter_step(d, false);
        break;
    case KNOB_RIT:   // the lock holds it as it holds the frequency
        if (!g_app.locked)
            radio_set_rit(r, true, r->rit_hz + 10 * d);
        break;
    case KNOB_POWER:   // the band's power, 1 W a detent (0.5 W on the 5 W board); a transmission follows at once
        app_power_step(d);
        break;
    default:
        if (g_app.locked)
            break;
        if (app_cb_knob())
            radio_set_vfo(r, r->cur, cb_channel_hz(cb_step(r->vfo[r->cur], d)));
        else
            radio_tune(r, accel ? keys_accel_apply(&g_app.accel, d, now, 10) : d);
        break;
    }
}

bool app_cb_knob(void) {
    return g_app.set.cb_knob && cb_range(g_app.radio.vfo[g_app.radio.cur]);
}

void app_cb_toggle(void) {
    g_app.set.cb_knob = !g_app.set.cb_knob;
}

// ---------------------------------------------------------------- the knob rests while the display is touched
#define TOUCH_QUIET_MS 500u
#define TOUCH_STUCK_MS 10000u

void app_touch(bool down) {
    uint32_t now = hal_ms();
    if (down) {
        if (!g_app.touched)
            g_app.t_touch0 = now;
        g_app.t_touch = now;
        g_app.touch_seen = true;
    }
    g_app.touched = down;
}

bool app_knob_quiet(void) {
    uint32_t now = hal_ms();
    return g_app.set.knob_quiet && g_app.touch_seen && now - g_app.t_touch < TOUCH_QUIET_MS &&
           now - g_app.t_touch0 < TOUCH_STUCK_MS;
}

bool app_knob_ignored(void) {
    return g_app.t_ignored && hal_ms() - g_app.t_ignored < 1000u;
}

static void ignored(uint32_t now) {
    g_app.t_ignored = now ? now : 1u;
}

// The knob's push, without one that began while the display was touched.
static bool enc_push(uint32_t now) {
    bool down = hk_pressed(&g_app.hk, TCA_ENC_SW_N);
    if (!down) {
        g_app.enc_mute = false;
    } else if (!g_app.keys.s[KEY_ENC].raw && !g_app.enc_mute && app_knob_quiet() && !app_transmitting()) {
        g_app.enc_mute = true;
        ignored(now);
    }
    return down && !g_app.enc_mute;
}

static void encoder(uint32_t now) {
    int div = g_app.set.enc_div ? g_app.set.enc_div : 4;
    int32_t c = hal_enc_count();
    int32_t d = (c - g_app.enc_used) / div;
    if (!d)
        return;
    g_app.enc_used += d * div;
    if (app_knob_quiet()) {
        ignored(now);
        return;
    }
    app_knob_turn((int)d * (g_app.set.enc_dir < 0 ? -1 : 1), now, true);
}

void app_event_radio(void) {
    if (!event_begin("radio"))
        return;
    out_t *o = &g_app.con.out;
    out_uint(o, "rx_hz", radio_rx_hz(&g_app.radio));
    out_uint(o, "tx_hz", radio_tx_hz(&g_app.radio));
    out_str(o, "mode", mode_name(g_app.radio.mode));
    out_str(o, "vfo", g_app.radio.cur ? "b" : "a");
    out_bool(o, "split", g_app.radio.split);
    out_int(o, "channel", cb_channel(g_app.radio.vfo[g_app.radio.cur]));
    out_str(o, "bank", bank_name(g_app.radio.rx_bank));
    out_end(o, 0);
}

static void apply_radio(void) {
    osw_radio *r = &g_app.radio;
    uint32_t ch = r->changed;
    if (!ch)
        return;
    if ((ch & (RADIO_CH_FREQ | RADIO_CH_BANK | RADIO_CH_SPLIT)) && !tx_bus_free())
        return;   // the Si5351's bus is the transmitter's: after the transmission
    r->changed = 0;
    if (ch & (RADIO_CH_FREQ | RADIO_CH_BANK | RADIO_CH_SPLIT)) {
        if (g_app.synth.present) {
            synth_set_rx(&g_app.synth, app_rx_lo_hz());
            synth_set_tx(&g_app.synth, radio_tx_hz(r));   // PLL B follows, so a transmission needs no reset
        } else if (!g_app.supply) {
            synth_start();   // the plans only
        }
        hal_lock();
        txg_set_rx_bank(&g_app.txg, r->rx_bank);
        hal_unlock();
    }
    g_app.set.vfo_hz[0] = r->vfo[0];
    g_app.set.vfo_hz[1] = r->vfo[1];
    g_app.set.vfo = r->cur;
    g_app.set.mode = (uint8_t)r->mode;
    app_event_radio();
}

void app_poll(void) {
    uint32_t now = hal_ms();
    hal_mark(0, MARK_C0_HK);
    hk_poll(&g_app.hk, &g_app.cal, now);
    supply_poll();
    hal_mark(0, MARK_C0_SYNTH);
    if (g_app.synth.present && now - g_app.t_si >= 100 && tx_bus_free()) {
        uint8_t before = g_app.synth.sticky;
        synth_poll_status(&g_app.synth);
        if (g_app.synth.sticky != before)
            evlog_add(&g_app.nv->log, now, EV_SI5351, g_app.synth.sticky, g_app.synth.status);
        g_app.t_si = now;
    }
    txg_meas m;
    hk_meas(&g_app.hk, &m, synth_locked(&g_app.synth), now);
    m.clk2_on = tx_clk2_ready();
    hal_mark(0, MARK_C0_LOCK);
    hal_lock();
    g_app.meas = m;
    txg_out out = g_app.txg.out;
    txg_state st = g_app.txg.state;
    hal_unlock();
    hal_mark(0, MARK_C0_RELAYS);
    if (g_app.hk.tca && out.relays != g_app.hk.relays)
        hk_set_relays(&g_app.hk, out.relays);
    hal_mark(0, MARK_C0_TX);
    tx_poll(&out, st);
    hal_mark(0, MARK_C0_TXCAL);
    txcal_poll();
    hal_mark(0, MARK_C0_FOLLOW);
    follow_poll();
    hal_mark(0, MARK_C0_VMEM);
    vmem_poll();
    hal_mark(0, MARK_C0_MEM);
    mem_poll();
    hal_mark(0, MARK_C0_BEACON);
    beacon_poll();
    hal_mark(0, MARK_C0_ANA);
    ana_poll();
    hal_mark(0, MARK_C0_FT8);
    ft8rx_poll();
    ft8tx_poll();
    qlog_poll();
    hal_mark(0, MARK_C0_SSTV);
    sstvrx_poll();
    sstvtx_poll();
    pics_poll();
    hal_mark(0, MARK_C0_CW);
    rx_cw_poll();
    hal_mark(0, MARK_C0_KEYS);
    if (g_app.hk.tca && g_app.hk.t_inputs != g_app.t_keys) {   // a new read of the buttons
        g_app.t_keys = g_app.hk.t_inputs;
        keys_sample(&g_app.keys, KEY_BTN1, hk_pressed(&g_app.hk, TCA_BTN1_N), now);
        keys_sample(&g_app.keys, KEY_BTN2, hk_pressed(&g_app.hk, TCA_BTN2_N), now);
        keys_sample(&g_app.keys, KEY_ENC, enc_push(now), now);
    }
    keys_tick(&g_app.keys, now);
    hal_mark(0, MARK_C0_ENC);
    encoder(now);
    hal_mark(0, MARK_C0_RADIO);
    apply_radio();
}

void app_fast_tick(void) {
    uint32_t now = hal_ms();
    hal_mark(1, MARK_C1_LOCK);
    hal_lock();
    hal_mark(1, MARK_C1_FEED);
    tx_feed(&g_app.txg);   // what the fast checks found, FWD and REF of the last millisecond
    hal_mark(1, MARK_C1_GUARD);
    txg_tick(&g_app.txg, &g_app.meas, now);
    hal_mark(1, MARK_C1_TX);
    tx_tick(&g_app.txg, now);   // the chain, the drive and the jacks follow
    hal_unlock();
}

void app_con_input(const char *s, size_t n) {
    cons_input(&g_app.con, s, n);
    apply_radio();
}

void app_cat_input(const char *s, size_t n) {
    tx_pc_alive();
    cat_input(&g_app.cat, s, n);
    apply_radio();
}

// ---------------------------------------------------------------- transmit requests
txg_reason app_tx_request(txg_source src, bool on, bool *fw) {
    *fw = false;
    if (on && src != TXSRC_TUNE)   // the operator transmits: the analyser's sweep ends, the radio as it was
        ana_stop("the operator transmitted");
    if (!on) {
        tx_release(src);   // it fades out, then the protection runs the off sequence
        return TXR_OK;
    }
    apply_radio();   // the synthesizer at the dial first (a CAT packet may set the frequency and key at once)
    uint32_t f;
    float pep;
    tx_publish(&f, &pep, src);   // the plan core 1 starts with: PLL B as the Si5351 has it
    hal_lock();   // while the last transmission still hands the bus back: busy
    txg_reason r = tx_bus_free() ? txg_check(&g_app.txg, src, f) : TXR_BUSY;
    hal_unlock();
    if (r == TXR_OK && !synth_locked(&g_app.synth))
        r = TXR_SI5351;   // a new band above reset the PLLs, and they did not lock: the guard's reading is older
    if (r == TXR_OK && !APP_TX_ENABLED)
        *fw = true;
    if (r != TXR_OK || *fw) {
        g_app.tx_refused++;
        evlog_add(&g_app.nv->log, hal_ms(), EV_REFUSED, (uint16_t)(*fw ? TXR_COUNT : r), (int32_t)(f / 100));
        if (event_begin("tx_refused")) {
            out_str(&g_app.con.out, "source", txg_source_name(src));
            out_str(&g_app.con.out, "reason", *fw ? "this firmware does not transmit" : txg_reason_text(r));
            out_end(&g_app.con.out, 0);
        }
        return r;
    }
    hal_lock();
    r = txg_request(&g_app.txg, src, f, pep);
    hal_unlock();
    return r;
}

// ---------------------------------------------------------------- controls
static bool tune_active(void) {
    hal_lock();
    bool on = g_app.txg.src == TXSRC_TUNE && txg_transmitting(&g_app.txg);
    hal_unlock();
    return on;
}

void app_key_action(key_ctrl c, key_action a, bool down) {
    bool fw;
    if (event_begin("key")) {
        out_str(&g_app.con.out, "control", key_ctrl_name(c));
        out_str(&g_app.con.out, "action", key_action_name(a));
        out_bool(&g_app.con.out, "down", down);
        out_end(&g_app.con.out, 0);
    }
    osw_radio *r = &g_app.radio;
    switch (a) {
    case ACT_PTT_HOLD:
        app_tx_request(TXSRC_PTT, down, &fw);
        break;
    case ACT_PTT_TOGGLE:
        g_app.ptt_toggled = !g_app.ptt_toggled;
        if (app_tx_request(TXSRC_PTT, g_app.ptt_toggled, &fw) != TXR_OK || fw)
            g_app.ptt_toggled = false;
        break;
    case ACT_TUNE:
        if (ana_running())
            ana_stop("the operator pressed TUNE");
        else
            app_tx_request(TXSRC_TUNE, !tune_active(), &fw);
        break;
    case ACT_CW_MEM1:
    case ACT_CW_MEM2:
    case ACT_CW_MEM3:
    case ACT_CW_MEM4:
        if (down && tx_cw_mem((int)(a - ACT_CW_MEM1)) < 0 && g_app.ui_action)
            g_app.ui_action(a);   // not in CW: the display says so
        break;
    case ACT_VOICE_MEM1:
    case ACT_VOICE_MEM2:   // play it, or stop what plays
        if (!down)
            break;
        if (vmem_busy())
            vmem_stop();
        else if (vmem_play((int)(a - ACT_VOICE_MEM1), 0) && g_app.ui_action)
            g_app.ui_action(a);   // the display says why not
        break;
    case ACT_BAND_UP:
        app_band_step(1);
        break;
    case ACT_BAND_DOWN:
        app_band_step(-1);
        break;
    case ACT_MODE_NEXT:
        radio_set_mode(r, (osw_mode)((r->mode + 1) % MODE_COUNT));
        break;
    case ACT_STEP: {   // on 11 m the channels are one of the steps, after the largest
        int n = (int)(sizeof k_steps / sizeof k_steps[0]), i = 0;
        if (app_cb_knob()) {
            app_cb_toggle();
            r->step_hz = k_steps[0];
            break;
        }
        while (i < n && k_steps[i] != r->step_hz)
            i++;
        if (i == n - 1 && cb_range(r->vfo[r->cur]))
            app_cb_toggle();
        else
            r->step_hz = k_steps[(i + 1) % n];
        break;
    }
    case ACT_VFO_AB:
        radio_swap(r);
        break;
    case ACT_A_EQ_B:
        radio_equalize(r);
        break;
    case ACT_SPLIT:
        radio_set_split(r, !r->split);
        break;
    case ACT_RIT:
        radio_set_rit(r, !r->rit_on, r->rit_hz);
        break;
    case ACT_LOCK:
        g_app.locked = !g_app.locked;
        break;
    case ACT_FILTER_NEXT:
        rx_filter_step(1, true);
        break;
    case ACT_KNOB_FN:
        g_app.knob = (uint8_t)((g_app.knob + 1) % KNOB_COUNT);
        break;
    case ACT_AGC_NEXT:
        rx_agc_next();
        break;
    case ACT_NR:
        g_rx.nr = g_rx.nr ? 0 : 2;
        break;
    case ACT_NB:
        g_rx.nb = !g_rx.nb;
        break;
    case ACT_NOTCH:
        g_rx.anf = !g_rx.anf;
        break;
    case ACT_MUTE:
        g_rx.mute = !g_rx.mute;
        break;
    default:   // menus, sheets, memories: the display's, when there is one
        if (g_app.ui_action && down)
            g_app.ui_action(a);
        break;
    }
    apply_radio();
}

int app_power_index(void) {
    const osw_band *b = bands_get(bands_find(g_app.radio.region, radio_tx_hz(&g_app.radio)));
    if (!b || b->tx_bank < 0)
        return -1;
    return (b->flags & BAND_F_CB) ? OSW_BANK_COUNT : b->tx_bank;
}

void app_power_step(int d) {
    int i = app_power_index();
    if (i < 0)
        return;
    int v = osw_clampi(g_app.set.max_pep_dw[i] + g_brd->knob_dw * d, 0, (int)lroundf(10.0f * board_rated_w()));
    g_app.set.max_pep_dw[i] = (uint16_t)v;
    app_apply_txg_config();
    hal_lock();
    if (txg_transmitting(&g_app.txg))
        g_app.txg.pep_w = v * 0.1f;
    hal_unlock();
}

bool app_band_step(int dir) {
    osw_radio *r = &g_app.radio;
    int n = bands_count(), reg = (r->region >= 1 && r->region <= 3) ? r->region - 1 : 0;
    uint32_t f = r->vfo[r->cur];
    int i = bands_shown(r->region, f), next = -1;
    if (i >= 0) {
        next = (i + (dir > 0 ? 1 : n - 1)) % n;
    } else if (dir > 0) {   // between bands: the next one above, or the lowest
        for (int k = 0; k < n && next < 0; k++)
            if (bands_get(k)->lo_hz[reg] > f)
                next = k;
        if (next < 0)
            next = 0;
    } else {
        for (int k = n - 1; k >= 0 && next < 0; k--)
            if (bands_get(k)->hi_hz[reg] < f)
                next = k;
        if (next < 0)
            next = n - 1;
    }
    return app_band_select(next);
}

osw_mode app_band_mode(int band) {
    const osw_radio *r = &g_app.radio;
    const osw_band *b = bands_get(band);
    bool cb = b && (b->flags & BAND_F_CB) && g_app.set.cb_knob;
    bool ssb = r->mode == MODE_LSB || r->mode == MODE_USB;
    if (!cb && app_cb_knob() && (r->mode == MODE_FM || r->mode == MODE_AM))
        ssb = true;
    if (!b || !ssb)
        return r->mode;
    return cb ? MODE_FM : b->usb ? MODE_USB : MODE_LSB;
}

bool app_band_select(int band) {
    osw_radio *r = &g_app.radio;
    int reg = (r->region >= 1 && r->region <= 3) ? r->region - 1 : 0;
    const osw_band *b = bands_get(band);
    if (!b)
        return false;
    uint32_t nf = b->ssb_hz;
    if ((r->mode == MODE_CW || r->mode == MODE_CWR) && b->cw_hz)
        nf = b->cw_hz;
    if ((r->mode == MODE_DIGU || r->mode == MODE_DIGL) && b->ft8_hz)
        nf = b->ft8_hz;
    if (!nf)
        nf = b->lo_hz[reg];
    osw_mode m = app_band_mode(band);   // it depends on the band before
    if (!radio_set_vfo(r, r->cur, nf))
        return false;
    if (m != r->mode)
        radio_set_mode(r, m);
    return true;
}

// ---------------------------------------------------------------- power-on self-test
// The detail text of a check. The format is a literal at every call, so the compiler checks its arguments (an
// unsigned printed with %X from a double gave nonsense on the RP2350 while the PC happened to print 0).
__attribute__((format(printf, 3, 4))) static const char *detail(char *buf, size_t n, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, n, fmt, ap);
    va_end(ap);
    return buf;
}

// One line of the self-test: result 1 pass, 0 fail, -1 skip.
static app_post_item g_post[APP_POST_MAX];   // the results of the last self-test, for the display
static int g_post_n;

int app_post_items(const app_post_item **items) {
    *items = g_post;
    return g_post_n;
}

static void post_item(out_t *o, const char *name, int result, const char *text) {
    if (g_post_n < APP_POST_MAX) {
        app_post_item *p = &g_post[g_post_n++];
        p->name = name;
        p->result = (int8_t)result;
        snprintf(p->detail, sizeof p->detail, "%s", text ? text : "");
    }
    if (!o)
        return;
    out_obj(o, NULL);
    out_str(o, "check", name);
    out_str(o, "result", result > 0 ? "pass" : result < 0 ? "skip" : "fail");
    if (text && text[0])
        out_str(o, "detail", text);
    out_close(o);
}

static uint32_t post_check(out_t *o, const char *name, int result, uint32_t bit, const char *text) {
    post_item(o, name, result, text);
    if (result == 0) {
        if (!o)
            evlog_add(&g_app.nv->log, hal_ms(), EV_POST, (uint16_t)bit, 0);
        return bit;
    }
    return 0;
}

// The board ID against the board the settings name: a radio that has not been told yet is no fault.
static uint32_t post_board(out_t *o) {
    char d[48];
    const hk_t *h = &g_app.hk;
    if (!h->tca)
        return post_check(o, "board", -1, 0, NULL);
    const osw_board *id = board_get(h->board), *set = board_get((osw_board_id)g_app.set.board);
    if (!id)
        return post_check(o, "board", 0, POST_BOARD, detail(d, sizeof d, "unknown ID 0x%04X",
                                                            (unsigned)(h->inputs & TCA_ID)));
    if (!set)
        return post_check(o, "board", -1, 0, detail(d, sizeof d, "%s by its ID: set board %s", id->name, id->key));
    if (id != set || id != g_brd)
        return post_check(o, "board", 0, POST_BOARD, detail(d, sizeof d, "%s by its ID, but set board %s", id->name,
                                                            set->key));
    return post_check(o, "board", 1, 0, id->name);
}

uint32_t app_post(out_t *o) {
    uint32_t fail = 0;
    hal_info hi;
    hal_get_info(&hi);
    hk_round();
    hk_t *h = &g_app.hk;
    bool board = !g_app.bench, off = !g_app.supply;   // off, the PC's USB alone: what needs the 13.8 V is no fault
    static const char waits[] = "waits for the 13.8 V";
    g_post_n = 0;
    if (o)
        out_arr(o, "checks");

    char d[48];
    bool si = g_app.synth.present && synth_poll_status(&g_app.synth) && synth_locked(&g_app.synth);
    fail |= post_check(o, "si5351", off ? -1 : si ? 1 : 0, POST_SI5351,
                       off ? waits : detail(d, sizeof d, "status 0x%02X", (unsigned)g_app.synth.status));

    fail |= post_check(o, "tca9555", board ? (h->tca ? 1 : 0) : -1, POST_TCA9555, NULL);
    fail |= post_board(o);
    fail |= post_check(o, "relays", h->tca ? ((h->inputs & TCA_RELAYS) == h->relays ? 1 : 0) : -1, POST_RELAYS,
                       detail(d, sizeof d, "read back 0x%04X", (unsigned)(h->inputs & TCA_RELAYS)));
    fail |= post_check(o, "ads1115", board ? (h->ads ? 1 : 0) : -1, POST_ADS1115, NULL);
    bool usb = off && h->vin < VIN_USB_V;
    fail |= post_check(o, "supply", h->ads && !usb ? (h->vin >= VIN_ON_V && h->vin <= 17.0f ? 1 : 0) : -1, POST_SUPPLY,
                       detail(d, sizeof d, "%.2f V%s", (double)h->vin, usb ? ", the PC's USB alone" : ""));
    fail |= post_check(o, "venv_off", h->ads ? (h->venv < 0.5f ? 1 : 0) : -1, POST_SUPPLY,
                       detail(d, sizeof d, "%.2f V", (double)h->venv));
    fail |= post_check(o, "pa_temp", h->ads ? (h->t_pa > -20.0f && h->t_pa < 90.0f ? 1 : 0) : -1, POST_TEMP,
                       detail(d, sizeof d, "%.1f C", (double)h->t_pa));
    fail |= post_check(o, "codec", board && !off ? (h->codec ? 1 : 0) : -1, POST_CODEC, off ? waits : NULL);
    fail |= post_check(o, "touch_bridge", board ? (h->bridge ? 1 : 0) : -1, POST_BRIDGE, NULL);

    uint32_t c0 = hal_core1_ticks();
    hal_delay_ms(5);
    uint32_t dc = hal_core1_ticks() - c0;
    fail |= post_check(o, "core1", dc >= 3 ? 1 : 0, POST_CORE1, detail(d, sizeof d, "%lu ticks in 5 ms", (unsigned long)dc));
    fail |= post_check(o, "flash_layout", hi.flash_used <= hi.data_offset ? 1 : 0, POST_FLASH,
                       detail(d, sizeof d, "%lu kB used", (unsigned long)(hi.flash_used / 1024u)));
    float tc = hal_chip_temp_c();
    fail |= post_check(o, "chip_temp", tc > -20.0f && tc < 90.0f ? 1 : 0, POST_TEMP,
                       detail(d, sizeof d, "%.1f C", (double)tc));
    if (o) {
        out_close(o);
        out_hex(o, "fail", fail, 4);
    }
    return fail;
}
