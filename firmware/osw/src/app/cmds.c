// The console commands, see cmds.h.
// SPDX-License-Identifier: MIT
#include "cmds.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "boards.h"
#include "hal.h"
#include "notices.h"
#include "sstv.h"
#include "tx.h"
#include "txcal.h"
#include "txfollow.h"
#include "wspr.h"


#define ARG(i) ((i) < argc ? argv[i] : NULL)

static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: %s", u);
    return -1;
}

// ---------------------------------------------------------------- shared output blocks
static void out_radio(out_t *o) {
    osw_radio *r = &g_app.radio;
    out_uint(o, "rx_hz", radio_rx_hz(r));
    out_uint(o, "tx_hz", radio_tx_hz(r));
    out_uint(o, "vfo_a_hz", r->vfo[0]);
    out_uint(o, "vfo_b_hz", r->vfo[1]);
    out_str(o, "vfo", r->cur ? "b" : "a");
    out_str(o, "mode", mode_name(r->mode));
    out_bool(o, "split", r->split);
    out_int(o, "rit_hz", r->rit_on ? r->rit_hz : 0);
    out_uint(o, "step_hz", r->step_hz);
    out_int(o, "channel", cb_channel(r->vfo[r->cur]));   // of CB on 11 m, else 0
    out_str(o, "bank", bank_name(r->rx_bank));
    int b = bands_find(r->region, radio_tx_hz(r));
    out_str(o, "band", b >= 0 ? bands_get(b)->name : "none");
    out_bool(o, "locked", g_app.locked);
}

static void out_clk(out_t *o, const char *key, const si_clk *c, bool on) {
    out_obj(o, key);
    out_float(o, "f_hz", c->f_hz, 3);
    out_uint(o, "ms", c->ms);
    out_uint(o, "a", c->a);
    out_uint(o, "b", c->b);
    out_float(o, "vco_mhz", c->vco_hz * 1e-6, 4);
    out_float(o, "step_hz", si_clk_step_hz(c), 3);
    out_bool(o, "on", on);
    out_close(o);
}

static void out_tx(out_t *o) {
    tx_out_status(o);
}

static const char *board_name(int id) {   // as set board names it
    const osw_board *b = board_get((osw_board_id)id);
    return b ? b->key : "none";
}

// ---------------------------------------------------------------- top level
static const char *mark_name(uint8_t m) {
    static const char *const c0[] = {"?", "usb", "usb_poll", "app", "gui", "service"};
    static const char *const a0[] = {"hk", "synth", "lock", "relays", "tx", "txcal", "vmem", "mem", "cw", "keys",
                                     "encoder", "radio", "beacon", "ana", "ft8", "sstv"};
    static const char *const c1[] = {"tick", "lock", "feed", "guard", "tx", "plat", "work", "idle"};
    if (m < sizeof c0 / sizeof c0[0])
        return c0[m];
    if (m >= MARK_C0_HK && m < MARK_C0_HK + sizeof a0 / sizeof a0[0])
        return a0[m - MARK_C0_HK];
    if (m >= MARK_C1_TICK && m < MARK_C1_TICK + sizeof c1 / sizeof c1[0])
        return c1[m - MARK_C1_TICK];
    return "?";
}

static int c_info(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    hal_info hi;
    hal_get_info(&hi);
    out_str(o, "firmware", OSW_FW_VERSION);
#ifdef OSW_GIT
    out_str(o, "git", OSW_GIT);
#endif
    out_str(o, "built", __DATE__ " " __TIME__);
    out_str(o, "platform", hi.platform);
    out_bool(o, "bench", g_app.bench);
    out_str(o, "board_id", hi.board_id);
    out_str(o, "board", g_brd->key);   // whose tables count; it transmits if the next two agree with it (boards.h)
    out_str(o, "board_read", board_name(g_app.hk.board));
    out_str(o, "board_set", board_name(g_app.set.board));
    out_float(o, "rated_w", board_rated_w(), 0);
    out_bool(o, "supply", g_app.supply);   // the 13.8 V are there; else the PC's USB alone runs the Pico
    out_uint(o, "sys_hz", hi.sys_hz);
    out_float(o, "uptime_s", (hal_ms() - g_app.t_boot) * 1e-3, 1);
    out_str(o, "reset", hi.watchdog_reset ? "watchdog" : "power-on or reset");
    out_uint(o, "core1_ticks", hal_core1_ticks());
    out_uint(o, "stack_free", hal_stack_free());
    out_uint(o, "core1_stack_free", hal_core1_stack_free());
    out_uint(o, "flash_used", hi.flash_used);
    out_hex(o, "data_offset", hi.data_offset, 6);
    out_hex(o, "store_offset", hi.store_offset, 6);
    out_uint(o, "flash_size", hi.flash_size);
    out_str(o, "settings", g_app.set_loaded == STORE_LOADED ? "loaded" : "defaults");
    out_str(o, "calibration", g_app.cal_loaded == STORE_LOADED ? "loaded" : "defaults");
    out_hex(o, "post_fail", g_app.post_fail, 4);
    out_bool(o, "transmit", APP_TX_ENABLED);
    if (hi.last_valid || hi.stop) {   // the steps the cores were in when the last reset came (hal_mark), and what
        out_obj(o, "before_reset");    // stopped a core (a panic, a fault, a hang)
        if (hi.last_valid) {
            out_str(o, "core0", mark_name(hi.last_at[0]));
            out_uint(o, "core0_ms", hi.last_ms);
            out_str(o, "core1", mark_name(hi.last_at[1]));
            out_uint(o, "core1_ticks", hi.last_ticks);
        }
        if (hi.stop) {
            static const char *const kind[] = {"", "panic", "fault", "hang"};
            char pc[48] = "";
            size_t n = 0;
            for (int i = 0; i < hi.stop_n && i < 4 && n < sizeof pc; i++)
                n += (size_t)snprintf(pc + n, sizeof pc - n, "%s%08X", i ? " " : "", (unsigned)hi.stop_pc[i]);
            out_str(o, "stop", hi.stop <= HAL_STOP_HANG ? kind[hi.stop] : "?");
            out_uint(o, "stop_core", hi.stop_core);
            out_str(o, "pc", pc);   // the addresses: the symbols of the build in the CI's log name them
            out_hex(o, "lr", hi.stop_lr, 8);
            out_hex(o, "arg", hi.stop_arg, 8);
            if (hi.stop_text)
                out_str(o, "text", hi.stop_text);
        }
        out_close(o);
    }
    return 0;
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_obj(o, "radio");
    out_radio(o);
    out_close(o);
    out_obj(o, "si5351");
    out_bool(o, "present", g_app.synth.present);
    out_bool(o, "locked", synth_locked(&g_app.synth));
    out_close(o);
    out_obj(o, "tx");
    out_tx(o);
    out_close(o);
    hk_t *h = &g_app.hk;
    out_obj(o, "sensors");
    if (h->ads) {
        out_float(o, "vin_v", h->vin, 2);
        out_float(o, "ipa_a", h->ipa, 3);
        out_float(o, "pa_c", h->t_pa, 1);
        out_float(o, "venv_v", h->venv, 2);
    }
    out_float(o, "chip_c", h->chip_c, 1);
    out_close(o);
    out_hex(o, "post_fail", g_app.post_fail, 4);
    return 0;
}

static int c_post(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    g_app.post_fail = app_post(o);
    return 0;
}

static int c_reboot(out_t *o, int argc, char **argv) {
    bool boot = arg_flag(argc, argv, "bootsel");
    out_str(o, "reboot", boot ? "bootsel" : "firmware");
    hal_reboot(boot);   // once this answer has gone out
    return 0;
}

static int c_freq(out_t *o, int argc, char **argv) {
    osw_radio *r = &g_app.radio;
    const char *v = arg_kv(argc, argv, "vfo");
    int which = v ? (v[0] == 'b' || v[0] == 'B') : r->cur;
    if (argc > 1 && strchr(argv[1], '=') == NULL) {
        double hz;
        if (!parse_freq(argv[1], &hz))
            return usage(o, "freq [<f>] [vfo=a|b]   e.g. freq 14.074M");
        if (!radio_set_vfo(r, which, (uint32_t)(hz + 0.5))) {
            out_errorf(o, "outside the receive range %.1f-%.1f MHz", OSW_RX_MIN_HZ * 1e-6, OSW_RX_MAX_HZ * 1e-6);
            return -1;
        }
    }
    out_radio(o);
    return 0;
}

static int c_channel(out_t *o, int argc, char **argv) {
    osw_radio *r = &g_app.radio;
    if (argc > 1) {
        long ch;
        if (!parse_long(argv[1], &ch) || !cb_channel_hz((int)ch))
            return usage(o, "channel [<1-80>]   a CB channel on 11 m; the knob steps through them there (set cb_knob)");
        radio_set_vfo(r, r->cur, cb_channel_hz((int)ch));
    }
    out_radio(o);
    return 0;
}

static int c_mode(out_t *o, int argc, char **argv) {
    if (argc > 1) {
        int m = mode_parse(argv[1]);
        if (m < 0)
            return usage(o, "mode lsb|usb|cw|cwr|am|fm|digu|digl");
        radio_set_mode(&g_app.radio, (osw_mode)m);
    }
    out_str(o, "mode", mode_name(g_app.radio.mode));
    return 0;
}

static int c_band(out_t *o, int argc, char **argv) {
    osw_radio *r = &g_app.radio;
    if (argc > 1) {
        if (!strcmp(argv[1], "up") || !strcmp(argv[1], "down")) {
            app_band_step(argv[1][0] == 'u' ? 1 : -1);
        } else {
            int i = bands_by_name(argv[1]);
            if (i < 0)
                return usage(o, "band up|down|<name>   e.g. band 40m");
            const osw_band *b = bands_get(i);
            radio_set_vfo(r, r->cur, b->ssb_hz ? b->ssb_hz : b->lo_hz[0]);
            if (r->mode == MODE_LSB || r->mode == MODE_USB)
                radio_set_mode(r, b->usb ? MODE_USB : MODE_LSB);
        }
    }
    if (argc <= 1) {
        out_arr(o, "bands");
        for (int i = 0; i < bands_count(); i++)
            out_str(o, NULL, bands_get(i)->name);
        out_close(o);
    }
    out_radio(o);
    return 0;
}

static int c_vfo(out_t *o, int argc, char **argv) {
    osw_radio *r = &g_app.radio;
    const char *a = ARG(1);
    if (a) {
        if (!strcmp(a, "a") || !strcmp(a, "b")) {
            if ((a[0] == 'b') != (r->cur == 1))
                radio_swap(r);
        } else if (!strcmp(a, "swap")) {
            radio_swap(r);
        } else if (!strcmp(a, "equal")) {
            radio_equalize(r);
        } else {
            return usage(o, "vfo [a|b|swap|equal]");
        }
    }
    out_radio(o);
    return 0;
}

static int c_split(out_t *o, int argc, char **argv) {
    bool on;
    if (argc > 1) {
        if (!parse_onoff(argv[1], &on))
            return usage(o, "split on|off");
        radio_set_split(&g_app.radio, on);
    }
    out_radio(o);
    return 0;
}

static int c_step(out_t *o, int argc, char **argv) {
    if (argc > 1) {
        double hz;
        if (!parse_freq(argv[1], &hz) || hz < 1 || hz > 1e6)
            return usage(o, "step <hz>   1 Hz to 1 MHz");
        g_app.radio.step_hz = (uint32_t)hz;
    }
    out_uint(o, "step_hz", g_app.radio.step_hz);
    return 0;
}

static int c_rit(out_t *o, int argc, char **argv) {
    osw_radio *r = &g_app.radio;
    if (argc > 1) {
        long hz;
        if (!strcmp(argv[1], "off"))
            radio_set_rit(r, false, r->rit_hz);
        else if (parse_long(argv[1], &hz))
            radio_set_rit(r, true, (int32_t)hz);
        else
            return usage(o, "rit <hz>|off   within +-9999 Hz");
    }
    out_bool(o, "rit", r->rit_on);
    out_int(o, "rit_hz", r->rit_hz);
    out_uint(o, "rx_hz", radio_rx_hz(r));
    return 0;
}

static int c_events(out_t *o, int argc, char **argv) {
    bool on;
    if (argc > 1) {
        if (!parse_onoff(argv[1], &on))
            return usage(o, "events on|off");
        g_app.events = on;
    }
    out_bool(o, "events", g_app.events);
    return 0;
}

static int c_lock(out_t *o, int argc, char **argv) {
    bool on;
    if (argc > 1) {
        if (!parse_onoff(argv[1], &on))
            return usage(o, "lock on|off");
        g_app.locked = on;
    }
    out_bool(o, "locked", g_app.locked);
    return 0;
}

// UTC: seconds since 1970 (the PC sends them) or a time of day (hh:mm or hh:mm:ss, the date then unknown).
static int c_time(out_t *o, int argc, char **argv) {
    if (argc > 1) {
        int h, m, s = 0;
        double unix_s;
        if (strchr(argv[1], ':')) {
            if (sscanf(argv[1], "%d:%d:%d", &h, &m, &s) < 2 || h < 0 || h > 23 || m < 0 || m > 59 || s < 0 ||
                s > 59)
                return usage(o, "time <unix seconds>|hh:mm[:ss]   UTC");
            app_set_utc_ms(((int64_t)h * 3600 + m * 60 + s) * 1000);
        } else if (parse_double(argv[1], &unix_s) && unix_s >= 0 && unix_s < 1e10) {
            app_set_utc_ms((int64_t)(unix_s * 1000.0));
        } else {
            return usage(o, "time <unix seconds>|hh:mm[:ss]   UTC");
        }
    }
    int64_t ms;
    bool set = app_utc_ms(&ms);
    out_bool(o, "set", set);
    if (set) {
        long sod = (long)((ms / 1000) % 86400);
        char t[12];
        snprintf(t, sizeof t, "%02ld:%02ld:%02ld", sod / 3600, sod / 60 % 60, sod % 60);
        out_str(o, "utc", t);
        out_float(o, "unix_s", (double)ms / 1000.0, 3);
    }
    return 0;
}

static int c_licences(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_text(o, "notices", osw_notices);
    return 0;
}

static const cons_cmd k_top[] = {
    {"info", "", "firmware, chip, uptime, storage", c_info},
    {"licences", "", "the licences of the libraries and fonts in the firmware", c_licences},
    {"status", "", "radio, synthesizer, transmitter and sensors at a glance", c_status},
    {"post", "", "run the power-on self-test again", c_post},
    {"reboot", "[bootsel]", "restart, or restart into the USB boot loader", c_reboot},
    {"freq", "[<f>] [vfo=a|b]", "dial frequency, e.g. freq 7.074M", c_freq},
    {"channel", "[<1-80>]", "the CB channel on 11 m, or tune to one", c_channel},
    {"mode", "[<mode>]", "lsb usb cw cwr am fm digu digl", c_mode},
    {"band", "[up|down|<name>]", "change band or list the bands", c_band},
    {"vfo", "[a|b|swap|equal]", "VFO A/B", c_vfo},
    {"split", "[on|off]", "transmit on the other VFO", c_split},
    {"step", "[<hz>]", "tuning step of the encoder", c_step},
    {"rit", "[<hz>|off]", "receive offset", c_rit},
    {"lock", "[on|off]", "lock the tuning", c_lock},
    {"events", "[on|off]", "report controls, tuning and refusals as they happen", c_events},
    {"time", "[<unix s>|hh:mm[:ss]]", "UTC for the clock and FT8; the PC sets it", c_time},
};
static const cons_group g_top = {NULL, NULL, k_top, (int)(sizeof k_top / sizeof k_top[0])};

// ---------------------------------------------------------------- si: synthesizer
static int cmd_si_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    synth_t *s = &g_app.synth;
    char buf[48];
    out_bool(o, "present", s->present);
    if (s->present)
        synth_poll_status(s);
    out_hex(o, "status", s->status, 2);
    out_str(o, "status_text", si_status_text(s->status, buf, sizeof buf));
    out_hex(o, "sticky", s->sticky, 2);
    out_str(o, "sticky_text", si_status_text(s->sticky, buf, sizeof buf));
    out_bool(o, "locked", synth_locked(s));
    out_float(o, "xtal_hz", s->xtal_hz, 1);
    out_float(o, "rx_lo_hz", synth_rx_lo_hz(s), 2);
    out_int(o, "lo_offset_hz", g_app.lo_offset_hz);
    out_clk(o, "clk0", &s->rx, true);
    out_clk(o, "clk2", &s->tx, s->clk2_on);
    out_uint(o, "writes", s->writes);
    out_uint(o, "errors", s->errors);
    out_uint(o, "pll_resets", s->resets);
    s->sticky = 0;   // shown once
    return 0;
}

static bool si_waits(out_t *o) {
    if (!g_app.supply)
        out_errorf(o, "the Si5351 waits for the 13.8 V: the PC's USB alone does not run it");
    return !g_app.supply;
}

static int cmd_si_init(out_t *o, int argc, char **argv) {
    if (si_waits(o))
        return -1;
    app_synth_restart();
    if (!g_app.synth.ok)
        out_errorf(o, g_app.synth.present ? "the Si5351 did not take the set-up" : "no Si5351 on its bus");
    return cmd_si_status(o, argc, argv);
}

static int cmd_si_rx(out_t *o, int argc, char **argv) {
    double hz;
    if (argc < 2 || !parse_freq(argv[1], &hz))
        return usage(o, "si rx <f>   receive LO, CLK0 runs at 4 x f");
    if (si_waits(o))
        return -1;
    if (!synth_set_rx(&g_app.synth, hz)) {
        out_errorf(o, "no plan or bus error");
        return -1;
    }
    out_clk(o, "clk0", &g_app.synth.rx, true);
    return 0;
}

static int cmd_si_tx(out_t *o, int argc, char **argv) {
    double hz;
    if (argc < 2 || !parse_freq(argv[1], &hz))
        return usage(o, "si tx <f>   plan CLK2 (it stays off)");
    if (si_waits(o))
        return -1;
    if (!synth_set_tx(&g_app.synth, hz)) {
        out_errorf(o, "no plan or bus error");
        return -1;
    }
    out_clk(o, "clk2", &g_app.synth.tx, g_app.synth.clk2_on);
    return 0;
}

static int cmd_si_clk2(out_t *o, int argc, char **argv) {
    bool on;
    if (argc < 2 || !parse_onoff(argv[1], &on))
        return usage(o, "si clk2 on|off   carrier output for bench measurements; the drivers stay off");
    if (si_waits(o))
        return -1;
    hal_lock();
    bool rx = !txg_transmitting(&g_app.txg);
    hal_unlock();
    if (!rx) {
        out_errorf(o, "the transmit protection owns CLK2 now");
        return -1;
    }
    if (!synth_clk2(&g_app.synth, on)) {
        out_errorf(o, "bus error");
        return -1;
    }
    out_bool(o, "clk2", on);
    return 0;
}

static int cmd_si_reg(out_t *o, int argc, char **argv) {
    long r, v;
    if (!arg_long(argc, argv, "r", &r) || r < 0 || r > 255)
        return usage(o, "si reg r=<n> [v=<n>]");
    if (si_waits(o))
        return -1;
    uint8_t b;
    if (arg_long(argc, argv, "v", &v)) {
        if (v < 0 || v > 255)
            return usage(o, "si reg r=<n> [v=<n>]");
        b = (uint8_t)v;
        if (!hal_si_write((uint8_t)r, &b, 1)) {
            out_errorf(o, "bus error");
            return -1;
        }
    }
    if (!hal_si_read((uint8_t)r, &b, 1)) {
        out_errorf(o, "bus error");
        return -1;
    }
    out_uint(o, "reg", (unsigned)r);
    out_hex(o, "value", b, 2);
    return 0;
}

static int cmd_si_offset(out_t *o, int argc, char **argv) {
    long hz;
    if (argc > 1) {
        if (!parse_long(argv[1], &hz) || hz < -50000 || hz > 50000)
            return usage(o, "si offset <hz>   receive LO above the dial, -50000..50000");
        g_app.lo_offset_hz = (int32_t)hz;
        if (g_app.supply)
            synth_set_rx(&g_app.synth, app_rx_lo_hz());
        else
            app_synth_restart();   // the plans only
    }
    out_int(o, "lo_offset_hz", g_app.lo_offset_hz);
    out_float(o, "rx_lo_hz", synth_rx_lo_hz(&g_app.synth), 2);
    return 0;
}

static const cons_cmd k_si[] = {
    {"status", "", "status, lock, plans of CLK0 and CLK2", cmd_si_status},
    {"init", "", "set the Si5351 up again", cmd_si_init},
    {"rx", "<f>", "receive LO (CLK0 = 4 x f)", cmd_si_rx},
    {"tx", "<f>", "plan the carrier on CLK2", cmd_si_tx},
    {"clk2", "on|off", "carrier output on or off (receive only)", cmd_si_clk2},
    {"reg", "r=<n> [v=<n>]", "read or write a register", cmd_si_reg},
    {"offset", "[<hz>]", "receive LO offset from the dial", cmd_si_offset},
};
static const cons_group g_si = {"si", "Si5351 synthesizer", k_si, (int)(sizeof k_si / sizeof k_si[0])};

// ---------------------------------------------------------------- hk: sensors
static int cmd_hk_read(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    hk_t *h = &g_app.hk;
    out_obj(o, "devices");
    out_bool(o, "tca9555", h->tca);
    out_bool(o, "ads1115", h->ads);
    out_bool(o, "pcm3060", h->codec);
    out_bool(o, "sc18is606", h->bridge);
    out_close(o);
    if (h->ads) {
        out_float(o, "vin_v", h->vin, 3);
        out_float(o, "ipa_a", h->ipa, 3);
        out_float(o, "pa_c", h->t_pa, 1);
        out_float(o, "venv_v", h->venv, 3);
        out_arr(o, "ads_raw");
        for (int i = 0; i < 4; i++)
            out_int(o, NULL, h->ads_raw[i]);
        out_close(o);
    }
    out_float(o, "fwd_v", h->fwd_v, 4);
    out_float(o, "ref_v", h->ref_v, 4);
    out_float(o, "mic_v", h->mic_v, 4);
    out_float(o, "chip_c", h->chip_c, 1);
    out_bool(o, "ptt", hal_ptt());
    out_bool(o, "key_tip", hal_key(0));
    out_bool(o, "key_ring", hal_key(1));
    if (h->tca) {
        out_hex(o, "tca_inputs", h->inputs, 4);
        out_bool(o, "btn1", hk_pressed(h, TCA_BTN1_N));
        out_bool(o, "btn2", hk_pressed(h, TCA_BTN2_N));
        out_bool(o, "enc_push", hk_pressed(h, TCA_ENC_SW_N));
        out_bool(o, "jp203_cut", hk_tx11_cut(h));
    }
    out_int(o, "encoder", hal_enc_count());
    out_uint(o, "i2c_errors", h->i2c_errors);
    return 0;
}

static const cons_cmd k_hk[] = {
    {"read", "", "all sensors, inputs and devices", cmd_hk_read},
};
static const cons_group g_hk = {"hk", "housekeeping sensors", k_hk, (int)(sizeof k_hk / sizeof k_hk[0])};

// ---------------------------------------------------------------- i2c
static int cmd_i2c_scan(out_t *o, int argc, char **argv) {
    const char *bus = arg_kv(argc, argv, "bus");
    bool si = bus && !strcmp(bus, "si");
    if (si && si_waits(o))   // its bus hangs low: every address would seem to answer
        return -1;
    out_str(o, "bus", si ? "si" : "main");
    out_arr(o, "found");
    for (int a = 0x08; a < 0x78; a++)
        if (si ? hal_si_probe((uint8_t)a) : hal_i2c_probe((uint8_t)a))
            out_hex(o, NULL, (unsigned long)a, 2);
    out_close(o);
    return 0;
}

static int cmd_i2c_read(out_t *o, int argc, char **argv) {
    long a, r, n = 1;
    if (!arg_long(argc, argv, "a", &a) || !arg_long(argc, argv, "r", &r) || a < 0 || a > 127 || r < 0 || r > 255)
        return usage(o, "i2c read a=<addr> r=<reg> [n=<count>]");
    arg_long(argc, argv, "n", &n);
    if (n < 1 || n > 32)
        return usage(o, "i2c read: n=1..32");
    uint8_t reg = (uint8_t)r, d[32];
    if (!hal_i2c_write_read((uint8_t)a, &reg, 1, d, (int)n)) {
        out_errorf(o, "no answer from 0x%02lX", a);
        return -1;
    }
    out_arr(o, "data");
    for (int i = 0; i < n; i++)
        out_hex(o, NULL, d[i], 2);
    out_close(o);
    return 0;
}

static int cmd_i2c_write(out_t *o, int argc, char **argv) {
    long a, r;
    const char *ds = arg_kv(argc, argv, "d");
    if (!arg_long(argc, argv, "a", &a) || !arg_long(argc, argv, "r", &r) || !ds || a < 0 || a > 127 || r < 0 ||
        r > 255)
        return usage(o, "i2c write a=<addr> r=<reg> d=<b>[,<b>...]");
    if (a == I2C_ADDR_TCA9555) {
        out_errorf(o, "the relays belong to the transmit protection; use relay");
        return -1;
    }
    uint8_t d[33];
    int n = 0;
    d[n++] = (uint8_t)r;
    char buf[CONS_LINE_MAX];
    snprintf(buf, sizeof buf, "%s", ds);
    for (char *t = strtok(buf, ","); t && n < 33; t = strtok(NULL, ",")) {
        long v;
        if (!parse_long(t, &v) || v < 0 || v > 255)
            return usage(o, "i2c write: bytes 0..255");
        d[n++] = (uint8_t)v;
    }
    if (!hal_i2c_write((uint8_t)a, d, n)) {
        out_errorf(o, "no answer from 0x%02lX", a);
        return -1;
    }
    out_int(o, "written", n - 1);
    return 0;
}

static const cons_cmd k_i2c[] = {
    {"scan", "[bus=main|si]", "addresses that answer", cmd_i2c_scan},
    {"read", "a=<addr> r=<reg> [n=<count>]", "read registers on the main bus", cmd_i2c_read},
    {"write", "a=<addr> r=<reg> d=<b>[,<b>...]", "write registers on the main bus", cmd_i2c_write},
};
static const cons_group g_i2c = {"i2c", "I2C buses", k_i2c, (int)(sizeof k_i2c / sizeof k_i2c[0])};

// ---------------------------------------------------------------- relay
static void out_relays(out_t *o) {
    hk_t *h = &g_app.hk;
    out_bool(o, "present", h->tca);
    out_hex(o, "set", h->relays, 4);
    out_hex(o, "read_back", h->inputs & TCA_RELAYS, 4);
    out_arr(o, "on");
    for (int b = 0; b < OSW_BANK_COUNT; b++) {
        char n[16];
        if (h->relays & TCA_BAND(b)) {
            snprintf(n, sizeof n, "band%s", bank_name((osw_bank)b));
            out_str(o, NULL, n);
        }
        if (h->relays & TCA_PAN(b)) {
            snprintf(n, sizeof n, "pan%s", bank_name((osw_bank)b));
            out_str(o, NULL, n);
        }
    }
    if (h->relays & TCA_TR)
        out_str(o, NULL, "tr");
    out_close(o);
}

static int cmd_relay_show(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_relays(o);
    return 0;
}

// Click every relay once, with readback: the first check of the relay bank after assembly. Receive only.
static int cmd_relay_test(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    hk_t *h = &g_app.hk;
    if (!h->tca) {
        out_errorf(o, "no TCA9555");
        return -1;
    }
    hal_lock();
    bool rx = !txg_transmitting(&g_app.txg);
    uint16_t rest = g_app.txg.out.relays;
    hal_unlock();
    if (!rx) {
        out_errorf(o, "not while transmitting");
        return -1;
    }
    static const struct {
        const char *name;
        uint16_t bit;
    } k[] = {{"band80", TCA_BAND(0)}, {"band40", TCA_BAND(1)}, {"band20", TCA_BAND(2)}, {"band10", TCA_BAND(3)},
             {"pan80", TCA_PAN(0)},   {"pan40", TCA_PAN(1)},   {"pan20", TCA_PAN(2)},   {"pan10", TCA_PAN(3)},
             {"tr", TCA_TR}};
    int bad = 0;
    out_arr(o, "relays");
    for (unsigned i = 0; i < sizeof k / sizeof k[0]; i++) {
        bool ok = hk_set_relays(h, k[i].bit);
        hal_delay_ms(150);
        ok = ok && (h->inputs & TCA_RELAYS) == k[i].bit;
        hk_set_relays(h, 0);
        hal_delay_ms(100);
        ok = ok && (h->inputs & TCA_RELAYS) == 0;
        out_obj(o, NULL);
        out_str(o, "relay", k[i].name);
        out_bool(o, "ok", ok);
        out_close(o);
        bad += !ok;
    }
    out_close(o);
    hk_set_relays(h, rest);
    if (bad)
        out_errorf(o, "%d relay line(s) did not read back", bad);
    return bad ? -1 : 0;
}

static const cons_cmd k_relay[] = {
    {"show", "", "relay outputs and their readback", cmd_relay_show},
    {"test", "", "click each relay once with readback (receive only)", cmd_relay_test},
};
static const cons_group g_relay = {"relay", "band, network and T/R relays", k_relay,
                                   (int)(sizeof k_relay / sizeof k_relay[0])};

// ---------------------------------------------------------------- keys
static int cmd_keys_show(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_obj(o, "map");
    for (int c = 0; c < KEY_CTRL_COUNT; c++) {
        out_obj(o, key_ctrl_name((key_ctrl)c));
        for (int g = 0; g < KEY_G_COUNT; g++)
            out_str(o, key_gesture_name((key_gesture)g), key_action_name((key_action)g_app.keys.cfg.map[c][g]));
        out_close(o);
    }
    out_close(o);
    out_uint(o, "long_ms", g_app.keys.cfg.long_ms);
    out_uint(o, "double_ms", g_app.keys.cfg.double_ms);
    out_obj(o, "pressed");
    for (int c = 0; c < KEY_CTRL_COUNT; c++)
        out_bool(o, key_ctrl_name((key_ctrl)c), g_app.keys.s[c].stable);
    out_close(o);
    out_int(o, "encoder", hal_enc_count());
    out_str(o, "knob", app_cb_knob() && g_app.knob == KNOB_FREQ ? "channel" : app_knob_name(g_app.knob));
    out_bool(o, "quiet", app_knob_quiet());   // the display is touched: the knob does nothing
    return 0;
}

static int cmd_keys_map(out_t *o, int argc, char **argv) {
    int c = argc > 1 ? key_ctrl_parse(argv[1]) : -1;
    int g = argc > 2 ? key_gesture_parse(argv[2]) : -1;
    int a = argc > 3 ? key_action_parse(argv[3]) : -1;
    if (c < 0 || g < 0 || a < 0)
        return usage(o, "keys map btn1|btn2|enc short|long|double <action>   (keys actions lists them)");
    g_app.set.key_map[c][g] = (uint8_t)a;
    app_keys_reload();
    out_str(o, "control", key_ctrl_name((key_ctrl)c));
    out_str(o, "gesture", key_gesture_name((key_gesture)g));
    out_str(o, "action", key_action_name((key_action)a));
    if (a == ACT_PTT_HOLD && g == KEY_G_SHORT)
        out_str(o, "note", "momentary: transmits while held, no long or double press");
    out_str(o, "save", "set save keeps it");
    return 0;
}

static int cmd_keys_actions(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_arr(o, "actions");
    for (int a = 0; a < ACT_COUNT; a++)
        out_str(o, NULL, key_action_name((key_action)a));
    out_close(o);
    return 0;
}

static int cmd_keys_inject(out_t *o, int argc, char **argv) {
    int c = argc > 1 ? key_ctrl_parse(argv[1]) : -1;
    int g = argc > 2 ? key_gesture_parse(argv[2]) : -1;
    if (c < 0 || g < 0)
        return usage(o, "keys inject btn1|btn2|enc short|long|double");
    key_action a = (key_action)g_app.keys.cfg.map[c][g];
    app_key_action((key_ctrl)c, a, true);
    if (a == ACT_PTT_HOLD)
        app_key_action((key_ctrl)c, a, false);
    out_str(o, "action", key_action_name(a));
    out_obj(o, "radio");
    out_radio(o);
    out_close(o);
    return 0;
}

static int cmd_keys_turn(out_t *o, int argc, char **argv) {
    long n;
    if (argc < 2 || !parse_long(argv[1], &n) || n < -1000 || n > 1000)
        return usage(o, "keys turn <detents>   turn the knob as the encoder would, without acceleration");
    app_knob_turn((int)n, 0, false);
    out_str(o, "knob", app_knob_name(g_app.knob));
    out_radio(o);
    return 0;
}

static int cmd_keys_defaults(out_t *o, int argc, char **argv) {
    key_config kc;
    keys_default_config(&kc);
    memcpy(g_app.set.key_map, kc.map, sizeof kc.map);
    g_app.set.key_long_ms = kc.long_ms;
    g_app.set.key_double_ms = kc.double_ms;
    app_keys_reload();
    return cmd_keys_show(o, argc, argv);
}

static const cons_cmd k_keys[] = {
    {"show", "", "assignments and states of the controls", cmd_keys_show},
    {"map", "<control> <gesture> <action>", "assign an action, e.g. keys map btn2 short ptt_hold", cmd_keys_map},
    {"actions", "", "the actions a control can have", cmd_keys_actions},
    {"inject", "<control> <gesture>", "act as if the control had been used", cmd_keys_inject},
    {"turn", "<detents>", "turn the knob as the encoder would (keys show: what it does)", cmd_keys_turn},
    {"defaults", "", "the default assignments", cmd_keys_defaults},
};
static const cons_group g_keys = {"keys", "buttons and encoder", k_keys, (int)(sizeof k_keys / sizeof k_keys[0])};

// ---------------------------------------------------------------- set: settings
typedef enum { F_STR, F_U8, F_S8, F_U16, F_DW, F_BOARD } field_type;

typedef struct {
    const char *name;
    field_type type;
    size_t off;
    int size;          // F_STR: buffer size
    long min, max;     // F_DW: in 0.1 W, or MAX_RATED, MAX_TUNE
    const char *help;
} field;

#define MAX_RATED (-1)   // the board's rated power
#define MAX_TUNE (-2)    // the board's highest tuning carrier
#define MAX_WSPR (-3)    // the most WSPR can report up to the rated power [dBm]

#define FLD(n, t, m, sz, lo, hi, h) {n, t, offsetof(osw_settings, m), sz, lo, hi, h}
static const field k_fields[] = {
    FLD("callsign", F_STR, callsign, 12, 0, 0, "callsign"),
    FLD("locator", F_STR, locator, 8, 0, 0, "Maidenhead locator"),
    FLD("language", F_U8, language, 0, 0, 1, "0 English, 1 German"),
    FLD("region", F_U8, region, 0, 1, 3, "ITU region of the band edges"),
    FLD("board", F_BOARD, board, 0, 0, BOARD_COUNT - 1, "the board: 25w or 5w, with its powers; none: receive only"),
    FLD("theme", F_U8, theme, 0, 0, 1, "0 dark, 1 light"),
    FLD("backlight", F_U8, backlight, 0, 5, 100, "percent"),
    FLD("stages", F_U8, stages_fitted, 0, 0, 15, "fitted PA stages: bit 0 80 m, 1 40 m, 2 20 m, 3 10/11 m"),
    FLD("tx11", F_U8, tx11_enabled, 0, 0, 1, "11 m transmit allowed (JP203 cut as well)"),
    FLD("tx_timeout", F_U16, tx_timeout_s, 0, 10, 600, "longest transmission, s"),
    FLD("pep80", F_DW, max_pep_dw[0], 0, 0, MAX_RATED, "power limit 80 m, W"),
    FLD("pep40", F_DW, max_pep_dw[1], 0, 0, MAX_RATED, "power limit 40 m, W"),
    FLD("pep20", F_DW, max_pep_dw[2], 0, 0, MAX_RATED, "power limit 20 m, W"),
    FLD("pep10", F_DW, max_pep_dw[3], 0, 0, MAX_RATED, "power limit 10 m, W"),
    FLD("pep11", F_DW, max_pep_dw[4], 0, 0, MAX_RATED, "power limit 11 m, W"),
    FLD("tune", F_DW, tune_dw, 0, 0, MAX_TUNE, "tuning carrier, W"),
    FLD("key_long", F_U16, key_long_ms, 0, 200, 3000, "long press, ms"),
    FLD("key_double", F_U16, key_double_ms, 0, 100, 1000, "double press window, ms"),
    FLD("enc_dir", F_S8, enc_dir, 0, -1, 1, "encoder direction, 1 or -1"),
    FLD("enc_div", F_U8, enc_div, 0, 1, 8, "encoder transitions per detent"),
    FLD("key_as_ptt", F_U8, key_as_ptt, 0, 0, 1, "the key jack keys the voice modes (foot switch)"),
    FLD("keyer", F_U8, keyer, 0, 0, 2, "0 straight key, 1 iambic A, 2 iambic B"),
    FLD("wpm", F_U8, cw_wpm, 0, 5, 50, "keyer speed, words per minute"),
    FLD("tx_audio", F_U8, tx_audio, 0, 0, 2, "0 the PC's audio for CAT and data modes, 1 microphone, 2 the PC's"),
    FLD("usb_card", F_U8, usb_card, 0, 0, 2, "the sound card: 0 default (line), 1 headset, 2 line (usb card: at once)"),
    FLD("mic_gain", F_U8, mic_gain_db, 0, 0, 40, "microphone gain, dB"),
    FLD("cw_hang", F_U16, cw_hang_ms, 0, 50, 3000, "semi break-in: on after the last element, ms"),
    FLD("sidetone", F_U8, sidetone, 0, 0, 100, "sidetone, percent of the volume"),
    FLD("monitor", F_U8, monitor, 0, 0, 100, "the own signal from the tap while transmitting, percent of the volume"),
    FLD("comp", F_U8, comp_db, 0, 0, 20, "speech compressor: quiet speech up to this many dB louder, 0 off"),
    FLD("eq_low", F_S8, eq_db[0], 0, -12, 12, "transmit equaliser, 250 Hz shelf, dB"),
    FLD("eq_mid", F_S8, eq_db[1], 0, -12, 12, "transmit equaliser, 1.2 kHz peak, dB"),
    FLD("eq_high", F_S8, eq_db[2], 0, -12, 12, "transmit equaliser, 2.5 kHz shelf, dB"),
    FLD("vox", F_U8, vox, 0, 0, 1, "speech at the microphone keys the transmitter"),
    FLD("vox_level", F_U8, vox_db, 0, 5, 60, "VOX: the microphone's level that keys, dB below full scale"),
    FLD("anti_vox", F_U8, anti_vox_db, 0, 0, 40, "VOX: margin above the receiver's audio, dB (0 off)"),
    FLD("vox_hang", F_U16, vox_hang_ms, 0, 100, 3000, "VOX: on after the speech, ms"),
    FLD("ft8_w", F_DW, ft8_dw, 0, 1, MAX_RATED, "FT8: its power, W (the band's limit caps it)"),
    FLD("ft8_hz", F_U16, ft8_hz, 0, 200, 2950, "FT8: the audio frequency of its lowest tone, Hz"),
    FLD("ft8_auto", F_U8, ft8_auto, 0, 0, 1, "FT8: 1 answers the other station's messages by itself"),
    FLD("sstv_w", F_DW, sstv_dw, 0, 1, MAX_RATED, "SSTV: its power, W (the band's limit caps it)"),
    FLD("sstv_mode", F_U8, sstv_mode, 0, 0, SSTV_MODES - 1, "SSTV: sent in 0 Martin 1, 1 Martin 2, 2 Scottie 1, 3 Scottie "
        "2, 4 Robot 36"),
    FLD("sstv_keep", F_U8, sstv_keep, 0, 0, 1, "SSTV: 1 keeps every picture received (the oldest without a mark goes)"),
    FLD("follow", F_U8, follow, 0, 0, 1, "1: the transmitter's calibration follows the antenna while you speak"),
    FLD("cb_knob", F_U8, cb_knob, 0, 0, 1, "on 11 m the knob steps through 1: the CB channels 1-80, 0: the frequency"),
    FLD("knob_quiet", F_U8, knob_quiet, 0, 0, 1, "1: the knob rests while the display is touched, and just after"),
    FLD("wspr_dbm", F_U8, wspr_dbm, 0, 0, MAX_WSPR, "WSPR beacon: its power, dBm ending in 0, 3 or 7 (37: 5 W)"),
    FLD("wspr_pct", F_U8, wspr_pct, 0, 1, 100, "WSPR beacon: per cent of the two-minute slots it sends in"),
};
#define NFIELDS ((int)(sizeof k_fields / sizeof k_fields[0]))

static long field_max(const field *f) {
    if (f->max == MAX_RATED)
        return lroundf(10.0f * board_rated_w());
    if (f->max == MAX_TUNE)
        return lroundf(10.0f * g_brd->tune_max_w);
    if (f->max == MAX_WSPR)
        return wspr_dbm_at_most(board_rated_w());
    return f->max;
}

static void out_field(out_t *o, const field *f) {
    const uint8_t *p = (const uint8_t *)&g_app.set + f->off;
    switch (f->type) {
    case F_STR: {
        char s[16];
        memcpy(s, p, (size_t)f->size);
        s[f->size - 1] = '\0';
        out_str(o, f->name, s);
        break;
    }
    case F_BOARD: out_str(o, f->name, board_name(*p)); break;
    case F_U8: out_uint(o, f->name, *p); break;
    case F_S8: out_int(o, f->name, *(const int8_t *)p); break;
    case F_U16: {
        uint16_t v;
        memcpy(&v, p, 2);
        out_uint(o, f->name, v);
        break;
    }
    case F_DW: {
        uint16_t v;
        memcpy(&v, p, 2);
        out_float(o, f->name, v * 0.1, 1);
        break;
    }
    }
}

static void apply_fields(void) {   // what a changed setting acts on
    app_apply_txg_config();
    app_keys_reload();
    g_app.radio.region = g_app.set.region;
}

int set_field_count(void) {
    return NFIELDS;
}

const char *set_field_name(int i) {
    return i >= 0 && i < NFIELDS ? k_fields[i].name : "";
}

const char *set_field_help(int i) {
    return i >= 0 && i < NFIELDS ? k_fields[i].help : "";
}

bool set_field_numeric(int i) {
    return i >= 0 && i < NFIELDS && k_fields[i].type != F_STR;
}

static long field_get(const field *f) {
    const uint8_t *p = (const uint8_t *)&g_app.set + f->off;
    uint16_t u;
    switch (f->type) {
    case F_U8:
    case F_BOARD:
        return *p;
    case F_S8:
        return *(const int8_t *)p;
    case F_U16:
    case F_DW:
        memcpy(&u, p, 2);
        return u;
    default:
        return 0;
    }
}

void set_field_text(int i, char *buf, size_t n) {
    if (i < 0 || i >= NFIELDS) {
        snprintf(buf, n, "?");
        return;
    }
    const field *f = &k_fields[i];
    if (f->type == F_STR) {
        char s[16];
        memcpy(s, (const uint8_t *)&g_app.set + f->off, (size_t)f->size);
        s[f->size - 1] = '\0';
        snprintf(buf, n, "%s", s);
    } else if (f->type == F_DW) {
        long v = field_get(f);
        snprintf(buf, n, "%ld.%ld W", v / 10, v % 10);
    } else if (f->type == F_BOARD) {
        snprintf(buf, n, "%s", board_name((int)field_get(f)));
    } else {
        snprintf(buf, n, "%ld", field_get(f));
    }
}

static bool is_wspr_dbm(const field *f) {   // WSPR reports 0 to 60 dBm ending in 0, 3 or 7 only
    return f->off == offsetof(osw_settings, wspr_dbm);
}

bool set_field_step(int i, int steps) {
    if (!set_field_numeric(i))
        return false;
    const field *f = &k_fields[i];
    long max = field_max(f), unit = f->type == F_DW ? 5 : max - f->min > 1000 ? 50 : max - f->min > 200 ? 10 : 1;
    long v0 = field_get(f), v = v0 + steps * unit;
    while (is_wspr_dbm(f) && v > f->min && v < max && !wspr_dbm_ok((int)v))   // on to the next power WSPR has
        v += steps > 0 ? 1 : -1;
    v = v < f->min ? f->min : v > max ? max : v;
    if (v == v0)
        return false;
    uint8_t *p = (uint8_t *)&g_app.set + f->off;
    if (f->type == F_BOARD) {
        app_set_board((osw_board_id)v);
    } else if (f->type == F_U8) {
        *p = (uint8_t)v;
    } else if (f->type == F_S8) {
        *(int8_t *)p = (int8_t)v;
    } else {
        uint16_t u = (uint16_t)v;
        memcpy(p, &u, 2);
    }
    apply_fields();
    return true;
}

const char *set_save_now(void) {
    hal_lock();
    bool rx = !txg_transmitting(&g_app.txg);
    hal_unlock();
    if (!rx)   // a flash write parks core 1, and with it the transmit protection
        return "not while transmitting";
    if (!store_save_settings(&g_app.set))
        return "the flash write failed";
    g_app.set_loaded = STORE_LOADED;
    evlog_add(&g_app.nv->log, hal_ms(), EV_SETTINGS, 2, store_slot_used(false));
    return NULL;
}

static int cmd_set_show(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    for (int i = 0; i < NFIELDS; i++)
        out_field(o, &k_fields[i]);
    out_str(o, "stored", g_app.set_loaded == STORE_LOADED ? "loaded" : "defaults");
    return 0;
}

static int cmd_set_field(out_t *o, int argc, char **argv) {
    const field *f = NULL;
    for (int i = 0; i < NFIELDS; i++)
        if (!strcmp(argv[0], k_fields[i].name))
            f = &k_fields[i];
    if (!f)
        return -1;
    if (argc > 1) {
        uint8_t *p = (uint8_t *)&g_app.set + f->off;
        if (f->type == F_STR) {
            if (strlen(argv[1]) >= (size_t)f->size) {
                out_errorf(o, "%s: at most %d characters", f->name, f->size - 1);
                return -1;
            }
            memset(p, 0, (size_t)f->size);
            memcpy(p, argv[1], strlen(argv[1]));
        } else if (f->type == F_BOARD) {
            osw_board_id id = board_by_key(argv[1]);
            if (id == BOARD_NONE && strcmp(argv[1], "none")) {
                out_errorf(o, "%s: 25w, 5w or none (%s)", f->name, f->help);
                return -1;
            }
            app_set_board(id);
        } else {
            double d;
            if (!parse_double(argv[1], &d)) {
                out_errorf(o, "%s: a number please (%s)", f->name, f->help);
                return -1;
            }
            long v = (long)(f->type == F_DW ? d * 10.0 + 0.5 : d), max = field_max(f);
            if (v < f->min || v > max) {
                if (f->type == F_DW)
                    out_errorf(o, "%s: %.1f..%.1f (%s)", f->name, f->min * 0.1, max * 0.1, f->help);
                else
                    out_errorf(o, "%s: %ld..%ld (%s)", f->name, f->min, max, f->help);
                return -1;
            }
            if (is_wspr_dbm(f) && !wspr_dbm_ok((int)v)) {
                out_errorf(o, "%s: %s", f->name, wspr_err_text(WSPR_BAD_DBM));
                return -1;
            }
            if (f->type == F_U8)
                *p = (uint8_t)v;
            else if (f->type == F_S8)
                *(int8_t *)p = (int8_t)v;
            else {
                uint16_t u = (uint16_t)v;
                memcpy(p, &u, 2);
            }
        }
        apply_fields();
    }
    out_field(o, f);
    if (argc > 1)
        out_str(o, "save", "set save keeps it");
    return 0;
}

static int cmd_set_save(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    const char *why = set_save_now();
    if (why) {
        out_errorf(o, "%s", why);
        return -1;
    }
    out_int(o, "slot", store_slot_used(false));
    out_uint(o, "seq", g_app.set.h.seq);
    return 0;
}

static int cmd_set_defaults(out_t *o, int argc, char **argv) {
    app_set_defaults();
    out_str(o, "settings", "defaults (not saved; the calibration stays)");
    return cmd_set_show(o, argc, argv);
}

static int cmd_set_load(out_t *o, int argc, char **argv) {
    g_app.set_loaded = store_load_settings(&g_app.set);
    app_apply_txg_config();
    app_keys_reload();
    return cmd_set_show(o, argc, argv);
}

#define SETFLD(n) {n, "[<value>]", NULL, cmd_set_field}
static const cons_cmd k_set[] = {
    {"show", "", "all settings", cmd_set_show},
    {"save", "", "write the settings to flash", cmd_set_save},
    {"load", "", "read them back from flash", cmd_set_load},
    {"defaults", "", "the default settings (the calibration stays)", cmd_set_defaults},
    SETFLD("callsign"), SETFLD("locator"), SETFLD("language"), SETFLD("region"), SETFLD("board"), SETFLD("theme"),
    SETFLD("backlight"), SETFLD("stages"), SETFLD("tx11"), SETFLD("tx_timeout"), SETFLD("pep80"),
    SETFLD("pep40"), SETFLD("pep20"), SETFLD("pep10"), SETFLD("pep11"), SETFLD("tune"),
    SETFLD("key_long"), SETFLD("key_double"), SETFLD("enc_dir"), SETFLD("enc_div"), SETFLD("key_as_ptt"),
    SETFLD("keyer"), SETFLD("wpm"), SETFLD("tx_audio"), SETFLD("mic_gain"), SETFLD("cw_hang"), SETFLD("sidetone"),
    SETFLD("monitor"), SETFLD("comp"), SETFLD("eq_low"), SETFLD("eq_mid"), SETFLD("eq_high"), SETFLD("vox"),
    SETFLD("vox_level"), SETFLD("anti_vox"), SETFLD("vox_hang"), SETFLD("ft8_w"), SETFLD("ft8_hz"),
    SETFLD("ft8_auto"), SETFLD("sstv_w"), SETFLD("sstv_mode"), SETFLD("sstv_keep"), SETFLD("wspr_dbm"),
    SETFLD("wspr_pct"), SETFLD("usb_card"), SETFLD("follow"), SETFLD("cb_knob"), SETFLD("knob_quiet"),
};
static const cons_group g_set = {"set", "settings (set <name> <value>, then set save)", k_set,
                                 (int)(sizeof k_set / sizeof k_set[0])};

// ---------------------------------------------------------------- cal: calibration
static int cmd_cal_show(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    osw_cal *c = &g_app.cal;
    out_int(o, "xtal_ppb", c->xtal_ppb);
    out_float(o, "xtal_hz", cal_xtal_hz(c), 1);
    out_bool(o, "touch_valid", c->touch_valid);
    out_float(o, "fwd_zero_v", c->fwd_zero_v, 4);
    out_float(o, "ref_zero_v", c->ref_zero_v, 4);
    out_arr(o, "fwd_gain");
    for (int i = 0; i < OSW_BANK_COUNT; i++)
        out_float(o, NULL, c->fwd_gain[i], 4);
    out_close(o);
    out_arr(o, "ads_gain");
    for (int i = 0; i < 4; i++)
        out_float(o, NULL, c->ads_gain[i], 5);
    out_close(o);
    out_arr(o, "ads_offset");
    for (int i = 0; i < 4; i++)
        out_float(o, NULL, c->ads_offset[i], 5);
    out_close(o);
    out_float(o, "venv_gain", c->venv_gain, 4);
    out_arr(o, "rx_iq_gain");
    for (int i = 0; i < OSW_BANK_COUNT; i++)
        out_float(o, NULL, c->rx_iq_gain[i], 4);
    out_close(o);
    out_arr(o, "rx_iq_phase");
    for (int i = 0; i < OSW_BANK_COUNT; i++)
        out_float(o, NULL, c->rx_iq_phase[i], 3);
    out_close(o);
    out_float(o, "smeter_offset_db", c->smeter_offset_db, 1);
    out_arr(o, "smeter_db");
    for (int i = 0; i < OSW_BANK_COUNT; i++)
        out_float(o, NULL, c->smeter_db[i], 2);
    out_close(o);
    out_arr(o, "rx_cal");   // per band: 1 the I/Q balance measured, 2 the S-meter
    for (int i = 0; i < OSW_BANK_COUNT; i++)
        out_uint(o, NULL, c->rx_cal[i]);
    out_close(o);
    out_arr(o, "polar");   // cal polar per band: its table, the Si5351's latency, the table's top
    for (int i = 0; i < OSW_BANK_COUNT; i++) {
        out_obj(o, NULL);
        out_str(o, "bank", bank_name((osw_bank)i));
        out_bool(o, "valid", c->pd_valid[i]);
        out_int(o, "si_lat", c->si_lat[i]);
        out_float(o, "vtop", c->pd_vtop[i], 3);
        out_close(o);
    }
    out_close(o);
    out_str(o, "stored", g_app.cal_loaded == STORE_LOADED ? "loaded" : g_app.cal_other ? "of another board, not used"
                                                                                       : "defaults");
    return 0;
}

static int cmd_cal_xtal(out_t *o, int argc, char **argv) {
    long ppb;
    if (argc < 2 || !parse_long(argv[1], &ppb) || ppb < -100000 || ppb > 100000)
        return usage(o, "cal xtal <ppb>   crystal error of the Si5351, -100000..100000 (then cal save)");
    g_app.cal.xtal_ppb = (int32_t)ppb;
    if (!app_set_xtal())
        out_errorf(o, "the synthesizer did not take it");
    out_int(o, "xtal_ppb", g_app.cal.xtal_ppb);
    out_float(o, "xtal_hz", cal_xtal_hz(&g_app.cal), 1);
    return 0;
}

// Offsets of the forward and reflected detectors with no carrier: the mean of 64 readings.
static int cmd_cal_zero(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    hal_lock();
    bool rx = !txg_transmitting(&g_app.txg);
    hal_unlock();
    if (!rx) {
        out_errorf(o, "receive only");
        return -1;
    }
    double f = 0, r = 0;
    for (int i = 0; i < 64; i++) {
        f += hal_adc_v(ADC_CH_FWD);
        r += hal_adc_v(ADC_CH_REF);
        hal_delay_ms(1);
    }
    g_app.cal.fwd_zero_v = (float)(f / 64);
    g_app.cal.ref_zero_v = (float)(r / 64);
    out_float(o, "fwd_zero_v", g_app.cal.fwd_zero_v, 4);
    out_float(o, "ref_zero_v", g_app.cal.ref_zero_v, 4);
    out_str(o, "save", "cal save keeps it");
    return 0;
}

static int cmd_cal_save(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    const char *why = app_save_cal();
    if (why) {
        out_errorf(o, "%s", why);
        return -1;
    }
    out_int(o, "slot", store_slot_used(true));
    out_uint(o, "seq", g_app.cal.h.seq);
    return 0;
}

static int cmd_cal_defaults(out_t *o, int argc, char **argv) {
    cal_default(&g_app.cal);
    app_set_xtal();
    out_str(o, "calibration", "defaults (not saved)");
    return cmd_cal_show(o, argc, argv);
}

static const cons_cmd k_cal[] = {
    {"show", "", "all calibration values", cmd_cal_show},
    {"xtal", "<ppb>", "crystal error of the Si5351", cmd_cal_xtal},
    {"zero", "", "measure the detector offsets (receive)", cmd_cal_zero},
    {"save", "", "write the calibration to flash", cmd_cal_save},
    {"defaults", "", "the default calibration (not saved)", cmd_cal_defaults},
    {"polar", "[w=<W>]", "the polar transmitter through the tap: characteristic and latency (tx arm, dummy load)",
     txcal_cmd_polar},
    {"follow", "[on|off|forget]", "that calibration follows the antenna while you speak: what it has learnt",
     follow_cmd},
    {"freq", "<carrier Hz> [apply]", "the crystal against a carrier of known frequency (WWV, CHU, RWM)", txcal_cmd_freq},
    {"hold", "[w=<W>]", "a carrier for the meters, up to 60 s (tx arm, dummy load)", txcal_cmd_hold},
    {"pwr", "<W>", "the wattmeter's reading during a carrier: the power reading", txcal_cmd_pwr},
    {"venv", "[<V>]", "a multimeter's V_ENV during a carrier (without: against the command)", txcal_cmd_venv},
    {"vin", "<V>", "the input voltage from a multimeter", txcal_cmd_vin},
    {"ipa", "", "the zero of the PA's current sensor (receive)", txcal_cmd_ipa},
    {"smtap", "[w=<W>]", "the S-meter of the band through the tap (tx arm, dummy load)", txcal_cmd_smtap},
    {"iqtap", "[w=<W>]", "the receiver's I/Q balance on the own carrier (tx arm, dummy load)", txcal_cmd_iqtap},
    {"stage", "", "the first power on a stage, 1.9 V at most: a short, an open joint, the driver (tx arm)",
     txcal_cmd_stage},
    {"sweep", "[w=<W>] [n=<3-15>]", "power and efficiency across the band: the stage's windings", txcal_cmd_sweep},
    {"status", "", "the routine under way, or the last one's result", txcal_cmd_status},
    {"stop", "", "end the routine (and its transmission)", txcal_cmd_stop},
};
static const cons_group g_cal = {"cal", "calibration, kept apart from the settings", k_cal,
                                 (int)(sizeof k_cal / sizeof k_cal[0])};

// ---------------------------------------------------------------- log
static int cmd_log_show(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    evlog *l = &g_app.nv->log;
    out_uint(o, "events", l->count);
    out_arr(o, "log");
    for (int i = 0; i < evlog_len(l); i++) {
        const ev_entry *e = evlog_get(l, i);
        out_obj(o, NULL);
        out_uint(o, "t_ms", e->t_ms);
        out_str(o, "event", ev_name(e->code));
        out_uint(o, "a", e->a);
        out_int(o, "b", e->b);
        if (e->code == EV_REFUSED || e->code == EV_TRIP || e->code == EV_FAULT || e->code == EV_TX_END)
            out_str(o, "reason", e->a < TXR_COUNT ? txg_reason_text((txg_reason)e->a) : "firmware");
        out_close(o);
    }
    out_close(o);
    return 0;
}

static int cmd_log_clear(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    evlog_init(&g_app.nv->log, false);
    out_str(o, "log", "cleared");
    return 0;
}

static int cmd_log_bb(out_t *o, int argc, char **argv) {
    blackbox *b = &g_app.nv->bb;
    out_uint(o, "samples", (unsigned)bb_len(b));
    out_uint(o, "frozen_t_ms", b->frozen_t);
    out_str(o, "reason", b->frozen_t ? txg_reason_text((txg_reason)b->reason) : "none");
    if (arg_flag(argc, argv, "dump")) {
        out_arr(o, "venv_ipa_fwd_ref_tj");
        for (int i = 0; i < bb_len(b); i++) {
            const bb_sample *s = bb_get(b, i);
            out_arr(o, NULL);
            out_float(o, NULL, s->venv_cv * 0.01, 2);
            out_float(o, NULL, s->ipa_ma * 0.001, 3);
            out_float(o, NULL, s->fwd_mv * 0.001, 3);
            out_float(o, NULL, s->ref_mv * 0.001, 3);
            out_float(o, NULL, s->tj_dc * 0.1, 1);
            out_close(o);
        }
        out_close(o);
    }
    if (arg_flag(argc, argv, "release"))
        bb_unfreeze(b);
    return 0;
}

static const cons_cmd k_log[] = {
    {"show", "", "the event log (kept across resets)", cmd_log_show},
    {"clear", "", "empty the event log", cmd_log_clear},
    {"bb", "[dump] [release]", "the black box of the last trip", cmd_log_bb},
};
static const cons_group g_log = {"log", "event log and black box", k_log, (int)(sizeof k_log / sizeof k_log[0])};

// ---------------------------------------------------------------- cat
static char g_cat_reply[128];
static size_t g_cat_len;

static void cat_capture(void *ctx, const char *s, size_t n) {
    (void)ctx;
    if (g_cat_len + n < sizeof g_cat_reply) {
        memcpy(g_cat_reply + g_cat_len, s, n);
        g_cat_len += n;
        g_cat_reply[g_cat_len] = '\0';
    }
}

static int cmd_cat_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_str(o, "protocol", "Kenwood TS-480 subset, second USB serial port");
    out_uint(o, "commands", g_app.cat.commands);
    out_uint(o, "errors", g_app.cat.errors);
    return 0;
}

static int cmd_cat_send(out_t *o, int argc, char **argv) {
    if (argc < 2)
        return usage(o, "cat send <commands>   e.g. cat send FA;MD;");
    cat_write_fn w = g_app.cat.write;
    g_cat_len = 0;
    g_cat_reply[0] = '\0';
    g_app.cat.write = cat_capture;
    cat_input(&g_app.cat, argv[1], strlen(argv[1]));
    g_app.cat.write = w;
    out_str(o, "sent", argv[1]);
    out_str(o, "reply", g_cat_reply);
    return 0;
}

static const cons_cmd k_cat[] = {
    {"status", "", "CAT counters", cmd_cat_status},
    {"send", "<commands>", "run CAT commands here and show the reply", cmd_cat_send},
};
static const cons_group g_cat = {"cat", "CAT on the second serial port", k_cat, (int)(sizeof k_cat / sizeof k_cat[0])};

void cmds_register(cons *c) {
    cons_add(c, &g_top);
    cons_add(c, &g_si);
    cons_add(c, &g_hk);
    cons_add(c, &g_i2c);
    cons_add(c, &g_relay);
    cons_add(c, &g_keys);
    cons_add(c, &g_set);
    cons_add(c, &g_cal);
    cons_add(c, &g_log);
    cons_add(c, &g_cat);
}
