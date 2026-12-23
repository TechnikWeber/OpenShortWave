// SPDX-License-Identifier: MIT
#include "rx.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "hal.h"

rx_t g_rx;

static const char *const k_agc[AGC_COUNT] = {"off", "fast", "mid", "slow"};

const char *rx_agc_name(rx_agc a) {
    return (unsigned)a < AGC_COUNT ? k_agc[a] : "?";
}

void rx_passband(osw_mode m, int32_t *lo_hz, int32_t *hi_hz) {
    int32_t w = g_rx.width_hz[(unsigned)m < MODE_COUNT ? m : MODE_USB];
    int32_t lo, hi;
    switch (m) {
    case MODE_USB:
        lo = 300, hi = 300 + w;
        break;
    case MODE_LSB:
        lo = -300 - w, hi = -300;
        break;
    case MODE_DIGU:
        lo = 100, hi = 100 + w;
        break;
    case MODE_DIGL:
        lo = -100 - w, hi = -100;
        break;
    default:   // CW (the dial is the frequency of the signal heard), AM and FM: around the dial
        lo = -w / 2, hi = w - w / 2;
        break;
    }
    *lo_hz = lo;
    *hi_hz = hi;
}

void rx_s_text(float dbm, char *buf, size_t n) {
    if (!(dbm > -200.0f)) {
        snprintf(buf, n, "S0");
        return;
    }
    if (dbm <= RX_S9_DBM + 2.5f) {
        int s = (int)lroundf((dbm - RX_S9_DBM) / 6.0f) + 9;
        snprintf(buf, n, "S%d", s < 0 ? 0 : s > 9 ? 9 : s);
    } else {
        int over = (int)lroundf((dbm - RX_S9_DBM) / 5.0f) * 5;
        snprintf(buf, n, "S9+%d", over > 60 ? 60 : over);
    }
}

void rx_iq(const cpx *iq, int n, uint32_t lo_hz) {
    if (!spec_push(&g_rx.spec, iq, n))
        return;
    g_rx.spec_lo_hz = lo_hz;
    int32_t lo, hi;
    rx_passband(g_app.radio.mode, &lo, &hi);
    float off = (float)((int64_t)radio_rx_hz(&g_app.radio) - (int64_t)lo_hz);   // receive frequency from the LO
    float p = spec_band_dbfs(&g_rx.spec, off + (float)lo, off + (float)hi, (float)CODEC_FS_HZ) + g_rx.dbm_fs;
    uint32_t now = hal_ms();
    g_rx.s_dbm = p > g_rx.s_dbm - 2.0f ? p : g_rx.s_dbm - 2.0f;   // about 30 dB/s down
    if (p >= g_rx.s_peak) {
        g_rx.s_peak = p;
        g_rx.t_peak = now;
    } else if (now - g_rx.t_peak > 1500u) {
        g_rx.s_peak -= 1.0f;   // held, then down by 15 dB/s
    }
    g_rx.lines++;
}

// ---------------------------------------------------------------- console
static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: %s", u);
    return -1;
}

static void out_rx(out_t *o) {
    char s[16];
    int32_t lo, hi;
    rx_passband(g_app.radio.mode, &lo, &hi);
    rx_s_text(g_rx.s_dbm, s, sizeof s);
    out_str(o, "s_meter", s);
    out_float(o, "s_dbm", g_rx.s_dbm, 1);
    out_float(o, "peak_dbm", g_rx.s_peak, 1);
    out_str(o, "mode", mode_name(g_app.radio.mode));
    out_int(o, "filter_hz", g_rx.width_hz[g_app.radio.mode]);
    out_int(o, "pass_lo_hz", lo);
    out_int(o, "pass_hi_hz", hi);
    out_str(o, "agc", rx_agc_name(g_rx.agc));
    out_int(o, "nr", g_rx.nr);
    out_bool(o, "nb", g_rx.nb);
    out_bool(o, "anf", g_rx.anf);
    out_int(o, "avg", g_rx.spec.avg);
    out_uint(o, "lines", g_rx.lines);
    out_float(o, "dbm_fs", g_rx.dbm_fs, 1);
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_rx(o);
    return 0;
}

static int c_filter(out_t *o, int argc, char **argv) {
    if (argc > 1) {
        long hz;
        if (!parse_long(argv[1], &hz) || hz < 50 || hz > 15000)
            return usage(o, "rx filter <hz>   50 to 15000, for the mode in use");
        g_rx.width_hz[g_app.radio.mode] = (uint16_t)hz;
    }
    out_rx(o);
    return 0;
}

static int c_agc(out_t *o, int argc, char **argv) {
    if (argc > 1) {
        int a = -1;
        for (int i = 0; i < AGC_COUNT; i++)
            if (!strcmp(argv[1], k_agc[i]))
                a = i;
        if (a < 0)
            return usage(o, "rx agc off|fast|mid|slow");
        g_rx.agc = (rx_agc)a;
    }
    out_rx(o);
    return 0;
}

static int c_nr(out_t *o, int argc, char **argv) {
    if (argc > 1) {
        long v;
        bool on;
        if (parse_onoff(argv[1], &on))
            v = on ? 2 : 0;
        else if (!parse_long(argv[1], &v) || v < 0 || v > 3)
            return usage(o, "rx nr 0|1|2|3|off|on");
        g_rx.nr = (uint8_t)v;
    }
    out_rx(o);
    return 0;
}

static int c_flag(out_t *o, int argc, char **argv, bool *flag, const char *u) {
    if (argc > 1) {
        bool on;
        if (!parse_onoff(argv[1], &on))
            return usage(o, u);
        *flag = on;
    }
    out_rx(o);
    return 0;
}

static int c_nb(out_t *o, int argc, char **argv) {
    return c_flag(o, argc, argv, &g_rx.nb, "rx nb on|off");
}

static int c_anf(out_t *o, int argc, char **argv) {
    return c_flag(o, argc, argv, &g_rx.anf, "rx anf on|off");
}

static int c_avg(out_t *o, int argc, char **argv) {
    if (argc > 1) {
        long v;
        if (!parse_long(argv[1], &v) || v < 1 || v > 32)
            return usage(o, "rx avg <1-32>   FFTs per spectrum line");
        spec_set_avg(&g_rx.spec, (int)v);
    }
    out_rx(o);
    return 0;
}

// The last spectrum line in n points across the span, centred on the receive frequency; and its peak.
static int c_spec(out_t *o, int argc, char **argv) {
    long n = 48, span = 48000;
    arg_long(argc, argv, "n", &n);
    arg_long(argc, argv, "span", &span);
    if (n < 2 || n > 480 || span < 1000 || span > (long)CODEC_FS_HZ)
        return usage(o, "rx spec [n=<points, 2-480>] [span=<Hz>]");
    float hz = spec_bin_hz((float)CODEC_FS_HZ), step = (float)span / (float)n;
    float c = (float)((int64_t)radio_rx_hz(&g_app.radio) - (int64_t)g_rx.spec_lo_hz);
    int kpk = 0;
    for (int k = 1; k < SPEC_N; k++)
        if (g_rx.spec.pw[k] > g_rx.spec.pw[kpk])
            kpk = k;
    out_uint(o, "center_hz", radio_rx_hz(&g_app.radio));
    out_float(o, "step_hz", step, 1);
    out_int(o, "peak_hz", (int64_t)g_rx.spec_lo_hz + (int64_t)lroundf((float)(kpk - SPEC_N / 2) * hz));
    out_float(o, "peak_dbm", g_rx.spec.db[kpk] + g_rx.dbm_fs, 1);
    out_arr(o, "dbm");
    for (int i = 0; i < n; i++) {
        float f0 = c - (float)span / 2.0f + step * (float)i;
        int k0 = (int)floorf(f0 / hz) + SPEC_N / 2, k1 = (int)floorf((f0 + step) / hz) + SPEC_N / 2;
        float best = -150.0f;
        for (int k = k0 < 0 ? 0 : k0; k <= k1 && k < SPEC_N; k++)
            best = g_rx.spec.db[k] > best ? g_rx.spec.db[k] : best;
        out_float(o, NULL, best + g_rx.dbm_fs, 1);
    }
    out_close(o);
    return 0;
}

static const cons_cmd k_rx[] = {
    {"status", "", "S-meter, filter and the settings of the receive DSP", c_status},
    {"filter", "[<hz>]", "filter width of the mode in use", c_filter},
    {"agc", "[off|fast|mid|slow]", "AGC (milestone M1)", c_agc},
    {"nr", "[0-3]", "noise reduction (M1)", c_nr},
    {"nb", "[on|off]", "noise blanker (M1)", c_nb},
    {"anf", "[on|off]", "automatic notch (M1)", c_anf},
    {"avg", "[<n>]", "FFTs averaged per spectrum line", c_avg},
    {"spec", "[n=<points>] [span=<Hz>]", "the spectrum around the receive frequency", c_spec},
};
static const cons_group g_rx_group = {"rx", "receiver: spectrum, S-meter, filters", k_rx,
                                      (int)(sizeof k_rx / sizeof k_rx[0])};

void rx_init(void) {
    memset(&g_rx, 0, sizeof g_rx);
    spec_init(&g_rx.spec, 3);
    g_rx.dbm_fs = -10.0f;
    g_rx.s_dbm = g_rx.s_peak = -140.0f;
    static const uint16_t widths[MODE_COUNT] = {2700, 2700, 500, 500, 9000, 12000, 3000, 3000};
    memcpy(g_rx.width_hz, widths, sizeof widths);
    g_rx.agc = AGC_MID;
    cons_add(&g_app.con, &g_rx_group);
}
