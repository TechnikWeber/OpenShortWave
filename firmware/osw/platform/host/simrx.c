// SPDX-License-Identifier: MIT
#include "simrx.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "console.h"
#include "ft8tx.h"
#include "gui.h"
#include "gui_host.h"
#include "hal.h"
#include "radio.h"
#include "rx.h"
#include "sim.h"
#include "simband.h"
#include "tx.h"

static bool g_display;
static uint64_t g_n;    // samples so far
static uint32_t g_ms;   // simulated milliseconds so far
static float g_iq_gain = 1.0f, g_iq_phase, g_car_dbm = -60.0f;
static uint32_t g_car_f;

// Core 1: every simulated millisecond, in sim_run and in hal_delay_ms alike, the codec's samples to the receiver: the
// band at the LO the Si5351 really runs, through the filters whose relays are in, or, while K901 transmits, the
// measurement tap with the own transmitter.
static void core1(void) {
    static cpx buf[128];
    g_ms++;
    uint64_t want = (uint64_t)g_ms * (uint64_t)CODEC_FS_HZ / 1000u;   // 93.75 samples per millisecond
    int n = (int)(want - g_n);
    g_n = want;
    if (!sim_codec_on())
        return;
    int64_t utc;
    bool clock = app_utc_ms(&utc);
    double t = clock ? (double)(utc % 86400000) / 1000.0 : hal_ms() / 1000.0;   // FT8 follows UTC
    uint32_t lo = app_rx_lo_hz();
    const char *ft8 = ft8tx_on_air();   // the answering station hears the radio's FT8 and FT4
    if (ft8 && clock) {
        int pr = ft8tx_proto();
        simband_heard(ft8, (long)(utc % 86400000 / (pr == FT8RX_FT4 ? 7500 : 15000)), pr);
    }
    if (sim_tr()) {
        int got = sim_tap_take(buf, n);
        for (int i = got; i < n; i++)
            buf[i] = (cpx){0.0f, 0.0f};
        simband_sstv_hear(buf, n, sim_lo_hz());   // the SSTV station hears the radio's pictures
        simband_tap(buf, n);
    } else {
        double lo_true = sim_lo_hz();
        simband_set_bank(sim_band_bank());
        simband_gen(lo_true > 1e5 ? lo_true : (double)lo, t, buf, n);
    }
    if (tx_active())   // as codec.c decides it
        rx_iq_tx(buf, n, lo, 0);
    else
        rx_iq(buf, n, lo);
}

static void idle(void) {
    if (g_display)
        gui_poll();
}

// ---------------------------------------------------------------- console
static int c_iq(out_t *o, int argc, char **argv) {
    const char *s;
    double v;
    if ((s = arg_kv(argc, argv, "gain")) != NULL) {
        if (!parse_double(s, &v) || v < 0.8 || v > 1.25) {
            out_errorf(o, "usage: sim iq [gain=<0.8-1.25>] [phase=<-10..10 degrees>]");
            return 1;
        }
        g_iq_gain = (float)v;
    }
    if ((s = arg_kv(argc, argv, "phase")) != NULL) {
        if (!parse_double(s, &v) || v < -10.0 || v > 10.0) {
            out_errorf(o, "usage: sim iq [gain=<0.8-1.25>] [phase=<-10..10 degrees>]");
            return 1;
        }
        g_iq_phase = (float)v;
    }
    simband_set_iq(g_iq_gain, g_iq_phase);
    out_float(o, "gain", g_iq_gain, 4);
    out_float(o, "phase_deg", g_iq_phase, 3);
    return 0;
}

static int c_carrier(out_t *o, int argc, char **argv) {
    static const char u[] = "usage: sim carrier [<Hz>|off] [dbm=<-140..-10>]";
    for (int i = 1; i < argc; i++) {
        double v;
        if (!strncmp(argv[i], "dbm=", 4)) {
            if (!parse_double(argv[i] + 4, &v) || v < -140.0 || v > -10.0) {
                out_errorf(o, "%s", u);
                return 1;
            }
            g_car_dbm = (float)v;
        } else if (!strcmp(argv[i], "off")) {
            g_car_f = 0;
        } else if (parse_freq(argv[i], &v) && v >= 1e5 && v <= 6e7) {
            g_car_f = (uint32_t)(v + 0.5);
        } else {
            out_errorf(o, "%s", u);
            return 1;
        }
    }
    simband_set_carrier(g_car_f, g_car_dbm);
    out_uint(o, "f_hz", g_car_f);
    out_float(o, "dbm", g_car_dbm, 1);
    return 0;
}

// A tone or a voice at the microphone, for VOX, the compressor and the transmitter.
static int c_mic(out_t *o, int argc, char **argv) {
    static const char u[] = "usage: sim mic [<Hz>|voice|off] [db=<-80..0 dBFS>]";
    static float hz = 1000.0f, db = -20.0f;
    bool on = true;
    for (int i = 1; i < argc; i++) {
        double v;
        if (!strncmp(argv[i], "db=", 3)) {
            if (!parse_double(argv[i] + 3, &v) || v < -80.0 || v > 0.0) {
                out_errorf(o, "%s", u);
                return 1;
            }
            db = (float)v;
        } else if (!strcmp(argv[i], "off")) {
            on = false;
        } else if (!strcmp(argv[i], "voice")) {
            hz = SIM_MIC_VOICE;
        } else if (parse_double(argv[i], &v) && v >= 50.0 && v <= 7000.0) {
            hz = (float)v;
        } else {
            out_errorf(o, "%s", u);
            return 1;
        }
    }
    sim_set_mic(on ? hz : 0.0f, on ? powf(10.0f, db / 20.0f) : 0.0f);
    out_bool(o, "on", on);
    if (hz < 0.0f)
        out_str(o, "sound", "a voice");
    else
        out_float(o, "hz", hz, 0);
    out_float(o, "dbfs", db, 1);
    return 0;
}

// The model of the transmitter: its stage and the delays the self-calibration finds.
static int kv(out_t *o, int argc, char **argv, const char *key, double lo, double hi, double *v, const char *u) {
    const char *s = arg_kv(argc, argv, key);
    if (!s)
        return 0;
    if (!parse_double(s, v) || *v < lo || *v > hi) {
        out_errorf(o, "usage: %s", u);
        return -1;
    }
    return 1;
}

static void out_model(out_t *o) {
    sim_model m;
    sim_get_model(&m);
    out_bool(o, "real", m.real);
    out_float(o, "env_periods", m.env_true, 2);
    out_int(o, "si_cycles", m.si_true);
    out_float(o, "amam", m.amam, 3);
    out_float(o, "ampm_deg", m.ampm_deg, 1);
    out_float(o, "ampm_v0", m.ampm_v0, 3);
    out_float(o, "ft_db", m.ft_db, 1);
    out_float(o, "ft_deg", m.ft_deg, 1);
    out_float(o, "xtal_ppb", m.xtal_ppb, 0);
}

static int c_stage(out_t *o, int argc, char **argv) {
    static const char *const n[] = {"ok", "short", "network", "open"};
    static int at;
    for (int k = 0; argc > 1; k++) {
        if (k == 4) {
            out_errorf(o, "usage: sim stage ok | open | short | network");
            return 1;
        }
        if (!strcmp(argv[1], n[k])) {
            at = k;
            break;
        }
    }
    sim_set_stage(at == 1 ? SIM_STAGE_SHORT : at == 2 ? SIM_STAGE_NETWORK : SIM_STAGE_OK);
    sim_set_drive_lost(at == 3);
    out_str(o, "stage", n[at]);
    return 0;
}

static int c_pa(out_t *o, int argc, char **argv) {
    static const char u[] = "sim pa [amam=<0..0.5>] [ampm=<deg>] [v0=<0.02..2>] [ft=<dB>] [ftdeg=<deg>] | ideal | real";
    sim_model m;
    sim_get_model(&m);
    double v;
    int e;
    bool ideal = arg_flag(argc, argv, "ideal"), real = arg_flag(argc, argv, "real");
    if (ideal || real) {
        m.amam = m.ampm_deg = 0.0f;
        m.ampm_v0 = 0.2f;
        m.ft_db = -200.0f;
        m.ft_deg = 0.0f;
        sim_set_pa_real(real);
    }
    if ((e = kv(o, argc, argv, "amam", 0.0, 0.5, &v, u)) < 0)
        return 1;
    if (e)
        m.amam = (float)v;
    if ((e = kv(o, argc, argv, "ampm", -60.0, 60.0, &v, u)) < 0)
        return 1;
    if (e)
        m.ampm_deg = (float)v;
    if ((e = kv(o, argc, argv, "v0", 0.02, 2.0, &v, u)) < 0)
        return 1;
    if (e)
        m.ampm_v0 = (float)v;
    if ((e = kv(o, argc, argv, "ft", -200.0, -10.0, &v, u)) < 0)
        return 1;
    if (e)
        m.ft_db = (float)v;
    if ((e = kv(o, argc, argv, "ftdeg", -180.0, 180.0, &v, u)) < 0)
        return 1;
    if (e)
        m.ft_deg = (float)v;
    sim_set_pa(m.amam, m.ampm_deg, m.ampm_v0, m.ft_db, m.ft_deg);
    out_model(o);
    return 0;
}

static int c_txtime(out_t *o, int argc, char **argv) {
    static const char u[] = "sim tx [env=<1..40 PWM periods>] [si=<0..1000 PIO cycles>]";
    sim_model m;
    sim_get_model(&m);
    double v;
    int e;
    if ((e = kv(o, argc, argv, "env", 1.0, 40.0, &v, u)) < 0)
        return 1;
    if (e)
        m.env_true = (float)v;
    if ((e = kv(o, argc, argv, "si", 0.0, 1000.0, &v, u)) < 0)
        return 1;
    if (e)
        m.si_true = (int)v;
    sim_set_tx_timing(m.env_true, m.si_true);
    out_model(o);
    return 0;
}

static int c_xtal(out_t *o, int argc, char **argv) {
    double v;
    if (argc >= 2) {
        if (!parse_double(argv[1], &v) || v < -100000.0 || v > 100000.0) {
            out_errorf(o, "usage: sim xtal [<ppb>]   the Si5351's crystal runs this far off");
            return 1;
        }
        sim_set_xtal_ppb(v);
    }
    out_model(o);
    return 0;
}

// The load on the coupler: a fixed SWR (with the angle of its reflection, which counts for the stage of sim pa real),
// or an antenna resonant at a frequency (50 ohm there; q sets how fast its reactance grows, so how wide its window of
// SWR 2 is: about f / (0.71 q)), for the antenna analyser.
static int c_antenna(out_t *o, int argc, char **argv) {
    static const char u[] = "sim antenna [swr=<1..99> [deg=<-180..360>]] | [res=<Hz> q=<2..400>]";
    double v, q = 40.0, deg = 0.0;
    int e;
    const char *r = arg_kv(argc, argv, "res");
    if ((e = kv(o, argc, argv, "deg", -180.0, 360.0, &deg, u)) < 0 ||
        (e = kv(o, argc, argv, "swr", 1.0, 99.0, &v, u)) < 0)
        return 1;
    if (e)
        sim_set_antenna_deg((float)v, (float)deg);
    if ((e = kv(o, argc, argv, "q", 2.0, 400.0, &q, u)) < 0)
        return 1;
    if (r) {
        if (!parse_freq(r, &v) || v < 1e6 || v > 6e7) {
            out_errorf(o, "usage: %s", u);
            return 1;
        }
        sim_set_antenna_res(v, q);
    } else if (e) {
        double f0 = sim_antenna_res(NULL);
        if (f0 > 0.0)
            sim_set_antenna_res(f0, q);
    }
    double q_now, f0 = sim_antenna_res(&q_now);
    if (f0 > 0.0) {
        out_float(o, "res_hz", (float)f0, 0);
        out_float(o, "q", (float)q_now, 1);
        out_float(o, "swr2_width_hz", (float)(f0 * 0.7071 / q_now), 0);
    }
    uint32_t f = radio_tx_hz(&g_app.radio);   // at the dial
    out_float(o, "swr", sim_antenna_swr((double)f), 2);
    out_uint(o, "at_hz", f);
    return 0;
}

// The 13.8 V, from the bench supply's knob: 0 is the PC's USB alone.
static int c_supply(out_t *o, int argc, char **argv) {
    double v;
    if (argc >= 2) {
        if (!parse_double(argv[1], &v) || v < 0.0 || v > 20.0) {
            out_errorf(o, "usage: sim supply [<0..20 V>]   0: unplugged, the PC's USB alone");
            return 1;
        }
        sim_set_vin((float)v);
    }
    out_float(o, "volts", sim_vin(), 2);
    return 0;
}

// The solder jumper JP203: closed, as on a new board, it locks transmitting on 11 m.
static int c_jp203(out_t *o, int argc, char **argv) {
    if (argc >= 2) {
        bool cut = !strcmp(argv[1], "cut");
        if (!cut && strcmp(argv[1], "closed")) {
            out_errorf(o, "usage: sim jp203 [cut|closed]   cut, and set tx11 1: 11 m transmits");
            return 1;
        }
        sim_set_jp203_cut(cut);
    }
    out_bool(o, "cut", sim_jp203_cut());
    return 0;
}

static const cons_cmd k_sim[] = {
    {"iq", "[gain=] [phase=]", "the detector's I/Q error (Q = A / gain sin(wt + phase))", c_iq},
    {"carrier", "[<Hz>|off] [dbm=]", "a steady carrier at the antenna, as from a signal generator", c_carrier},
    {"mic", "[<Hz>|voice|off] [db=]", "a tone or a voice at the microphone (VOX, the transmitter)", c_mic},
    {"pa", "[amam=] [ampm=] [v0=] [ft=] [ftdeg=] | ideal | real", "the class E stage: AM-AM, AM-PM and feedthrough; "
     "real: as computed for the board, the band and the antenna, with the envelope's filter", c_pa},
    {"stage", "[ok|open|short|network]", "a joint of the stage: cal stage finds it", c_stage},
    {"tx", "[env=] [si=]", "the delays of the envelope and of the Si5351 that cal polar finds", c_txtime},
    {"xtal", "[<ppb>]", "the Si5351's crystal off by this much (cal freq finds it)", c_xtal},
    {"antenna", "[swr= [deg=]] | [res=<Hz> q=]", "the load: a fixed SWR, or an antenna resonant at res (ana sweep)",
     c_antenna},
    {"supply", "[<V>]", "the 13.8 V; 0: unplugged, the PC's USB alone", c_supply},
    {"jp203", "[cut|closed]", "the solder jumper that locks transmitting on 11 m (set tx11 as well)", c_jp203},
};
static const cons_group g_sim = {"sim", "the simulated band (host only)", k_sim,
                                 (int)(sizeof k_sim / sizeof k_sim[0])};

void simrx_start(bool display) {
    static bool lvgl;
    simband_init(1);
    g_iq_gain = 1.0f;
    g_iq_phase = 0.0f;
    g_car_f = 0;
    g_n = 0;
    g_ms = 0;
    g_display = display;
    if (display) {
        if (!lvgl)
            gui_host_init();
        else
            gui_init();   // LVGL stays; the screens are built again
        lvgl = true;
    }
    bool have = false;
    for (int i = 0; i < g_app.con.ngroups; i++)
        have = have || g_app.con.groups[i] == &g_sim;
    if (!have)
        cons_add(&g_app.con, &g_sim);
    sim_set_core1(core1);
    sim_set_idle(idle);
}

void simrx_stop(void) {
    sim_set_core1(NULL);
    sim_set_idle(NULL);
    g_display = false;
}
