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

const uint16_t *rx_filter_widths(osw_mode m, int *n) {
    static const uint16_t ssb[] = {1800, 2100, 2400, 2700, 3000, 3600}, cw[] = {150, 250, 500, 800, 1200, 2400},
                          am[] = {4000, 6000, 8000, 9000, 10000}, fm[] = {8000, 10000, 12000, 15000};
    switch (m) {
    case MODE_CW:
    case MODE_CWR:
        *n = (int)(sizeof cw / sizeof cw[0]);
        return cw;
    case MODE_AM:
        *n = (int)(sizeof am / sizeof am[0]);
        return am;
    case MODE_FM:
        *n = (int)(sizeof fm / sizeof fm[0]);
        return fm;
    default:
        *n = (int)(sizeof ssb / sizeof ssb[0]);
        return ssb;
    }
}

void rx_filter_step(int dir, bool wrap) {
    osw_mode m = g_app.radio.mode;
    int n;
    const uint16_t *w = rx_filter_widths(m, &n);
    int cur = g_rx.width_hz[m], i;
    if (dir > 0) {   // the first width of the list wider than the one in use, and on from there
        for (i = 0; i < n && w[i] <= cur; i++) {
        }
        i += dir - 1;
        i = i < n ? i : wrap ? 0 : n - 1;
    } else if (dir < 0) {
        for (i = n - 1; i >= 0 && w[i] >= cur; i--) {
        }
        i += dir + 1;
        i = i >= 0 ? i : wrap ? n - 1 : 0;
    } else {
        return;
    }
    g_rx.width_hz[m] = w[i];
}

void rx_agc_next(void) {
    g_rx.agc = (rx_agc)((g_rx.agc + 1) % AGC_COUNT);
}

void rx_set_vol(int vol) {
    g_rx.vol = (uint8_t)(vol < 0 ? 0 : vol > 100 ? 100 : vol);
}

float rx_out_gain(void) {
    float v = g_rx.mute ? 0.0f : (float)g_rx.vol / 100.0f;
    return v * v;
}

// The DSP's configuration from the radio and the settings of the receiver.
static void dsp_config(rxd_config *c, uint32_t lo_hz) {
    memset(c, 0, sizeof *c);   // compared with memcmp
    osw_mode m = g_app.radio.mode;
    int32_t lo, hi;
    rx_passband(m, &lo, &hi);
    c->kind = m == MODE_CW || m == MODE_CWR ? RXD_CW : m == MODE_AM ? RXD_AM : m == MODE_FM ? RXD_FM : RXD_SSB;
    c->lo_hz = (float)lo;
    c->hi_hz = (float)hi;
    c->pitch_hz = (float)(m == MODE_CWR ? -g_rx.pitch_hz : g_rx.pitch_hz);
    c->offset_hz = (float)((int64_t)radio_rx_hz(&g_app.radio) - (int64_t)lo_hz);
    int b = g_app.radio.rx_bank;
    bool cal = b >= 0 && b < OSW_BANK_COUNT && g_app.cal.rx_iq_gain[b] > 0.5f && g_app.cal.rx_iq_gain[b] < 2.0f;
    c->iq_gain = cal ? g_app.cal.rx_iq_gain[b] : 1.0f;
    c->iq_phase_deg = cal ? g_app.cal.rx_iq_phase[b] : 0.0f;
    c->agc = (rxd_agc)g_rx.agc;
    // the largest gain lifts a peak at the threshold to the target; with the AGC off, S9 reaches the target
    c->agc_max_db = 20.0f * log10f(RXD_TARGET) - (RX_AGC_THR_DBM - g_rx.dbm_fs);
    c->gain_db = 20.0f * log10f(RXD_TARGET) - (RX_S9_DBM - g_rx.dbm_fs);
}

static void audio_out(const cpx *iq, int n, uint32_t lo_hz) {
    rxd_config c;
    dsp_config(&c, lo_hz);
    if (!g_rx.dsp.have_cfg || memcmp(&c, &g_rx.dsp.cfg, sizeof c))
        rxd_set(&g_rx.dsp, &c);
    enum { CHUNK = 64 };   // audio samples at a time: a small buffer on the stack of core 1
    float a[CHUNK];
    while (n > 0) {
        int k = n > CHUNK * RXD_DEC ? CHUNK * RXD_DEC : n;
        int na = rxd_process(&g_rx.dsp, iq, k, a);
        for (int i = 0; i < na; i++) {
            float y = a[i];
            g_rx.audio[g_rx.audio_w++ & (RX_AUDIO_N - 1)] = y > 1.0f ? 1.0f : y < -1.0f ? -1.0f : y;
        }
        iq += k;
        n -= k;
    }
}

void rx_iq(const cpx *iq, int n, uint32_t lo_hz) {
    audio_out(iq, n, lo_hz);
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
    out_int(o, "vol", g_rx.vol);
    out_bool(o, "mute", g_rx.mute);
    out_int(o, "pitch_hz", g_rx.pitch_hz);
    out_float(o, "agc_gain_db", rxd_gain_db(&g_rx.dsp), 1);
    out_int(o, "if_hz", (int64_t)app_rx_lo_hz() - (int64_t)radio_rx_hz(&g_app.radio));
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

static int c_vol(out_t *o, int argc, char **argv) {
    if (argc > 1) {
        long v;
        if (!parse_long(argv[1], &v) || v < 0 || v > 100)
            return usage(o, "rx vol <0-100>");
        rx_set_vol((int)v);
    }
    out_rx(o);
    return 0;
}

static int c_mute(out_t *o, int argc, char **argv) {
    return c_flag(o, argc, argv, &g_rx.mute, "rx mute on|off");
}

static int c_pitch(out_t *o, int argc, char **argv) {
    if (argc > 1) {
        long v;
        if (!parse_long(argv[1], &v) || v < 300 || v > 1000)
            return usage(o, "rx pitch <300-1000>   Hz, the tone of CW");
        g_rx.pitch_hz = (int16_t)v;
    }
    out_rx(o);
    return 0;
}

// The I/Q correction of the band in use (the calibration; cal save keeps it).
static int c_iq(out_t *o, int argc, char **argv) {
    int b = g_app.radio.rx_bank;
    if (b < 0 || b >= OSW_BANK_COUNT)
        return usage(o, "rx iq: no receive bank");
    double v;
    const char *s;
    if ((s = arg_kv(argc, argv, "gain")) != NULL) {
        if (!parse_double(s, &v) || v < 0.8 || v > 1.25)
            return usage(o, "rx iq [gain=<0.8-1.25>] [phase=<-10..10 degrees>]");
        g_app.cal.rx_iq_gain[b] = (float)v;
    }
    if ((s = arg_kv(argc, argv, "phase")) != NULL) {
        if (!parse_double(s, &v) || v < -10.0 || v > 10.0)
            return usage(o, "rx iq [gain=<0.8-1.25>] [phase=<-10..10 degrees>]");
        g_app.cal.rx_iq_phase[b] = (float)v;
    }
    out_str(o, "bank", bank_name((osw_bank)b));
    out_float(o, "gain", g_app.cal.rx_iq_gain[b], 4);
    out_float(o, "phase_deg", g_app.cal.rx_iq_phase[b], 3);
    out_str(o, "save", "cal save keeps it");
    return 0;
}

// The audio of the last ms milliseconds as the loudspeaker gets it (after the volume): its level, and the frequency
// and level of its strongest tone.
static int c_audio(out_t *o, int argc, char **argv) {
    enum { N = 1024 };   // 65.5 ms at 15.625 kHz: bins of 15.3 Hz, the peak interpolated
    static cpx x[N];     // not on the stack
    long ms = 200, max_ms = (long)(1000.0f * (RX_AUDIO_N - 1) / RX_AUDIO_FS);
    const char *s = arg_kv(argc, argv, "ms");
    if (s && (!parse_long(s, &ms) || ms < 10 || ms > max_ms))
        return usage(o, "rx audio [ms=<10-262>]");
    uint32_t n = (uint32_t)((float)ms * RX_AUDIO_FS / 1000.0f), end = g_rx.audio_w;
    if (end < n)
        n = end;
    double sum = 0.0;
    float peak = 0.0f, g = rx_out_gain();
    for (uint32_t i = end - n; i != end; i++) {
        float y = rx_audio_at(i) * g;
        sum += (double)y * y;
        peak = fabsf(y) > peak ? fabsf(y) : peak;
    }
    uint32_t nf = n < N ? n : N;
    for (uint32_t i = 0; i < N; i++) {   // Hann window over the newest nf samples
        float w = i < nf ? 0.5f - 0.5f * cosf(2.0f * 3.14159265f * (float)i / (float)nf) : 0.0f;
        x[i].re = i < nf ? rx_audio_at(end - nf + i) * g * w : 0.0f;
        x[i].im = 0.0f;
    }
    fft(x, 10);
    int kp = 1;
    float pk = 0.0f;
    for (int k = 1; k < N / 2 - 1; k++) {
        float p = x[k].re * x[k].re + x[k].im * x[k].im;
        if (p > pk) {
            pk = p;
            kp = k;
        }
    }
    float a = sqrtf(x[kp - 1].re * x[kp - 1].re + x[kp - 1].im * x[kp - 1].im);
    float b = sqrtf(pk), c = sqrtf(x[kp + 1].re * x[kp + 1].re + x[kp + 1].im * x[kp + 1].im);
    float den = a - 2.0f * b + c, d = den != 0.0f ? 0.5f * (a - c) / den : 0.0f;   // between the bins
    out_uint(o, "samples", n);
    out_float(o, "rms_dbfs", n ? 10.0 * log10(sum / n + 1e-20) : -200.0, 1);
    out_float(o, "peak", peak, 4);
    out_float(o, "tone_hz", (kp + d) * RX_AUDIO_FS / N, 1);
    out_float(o, "tone_dbfs", nf ? 20.0f * log10f(b * 4.0f / (float)nf + 1e-10f) : -200.0f, 1);   // Hann: x 2 x 2
    out_float(o, "agc_gain_db", rxd_gain_db(&g_rx.dsp), 1);
    return 0;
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
    {"vol", "[<0-100>]", "volume", c_vol},
    {"mute", "[on|off]", "mute the audio", c_mute},
    {"pitch", "[<hz>]", "CW: the tone of a signal on the dial", c_pitch},
    {"iq", "[gain=] [phase=]", "I/Q correction of the band in use (calibration)", c_iq},
    {"audio", "[ms=<10-262>]", "the audio: level and its strongest tone", c_audio},
    {"avg", "[<n>]", "FFTs averaged per spectrum line", c_avg},
    {"spec", "[n=<points>] [span=<Hz>]", "the spectrum around the receive frequency", c_spec},
};
static const cons_group g_rx_group = {"rx", "receiver: spectrum, S-meter, filters, AGC, audio", k_rx,
                                      (int)(sizeof k_rx / sizeof k_rx[0])};

void rx_init(void) {
    memset(&g_rx, 0, sizeof g_rx);
    spec_init(&g_rx.spec, 3);
    g_rx.dbm_fs = -10.0f;
    g_rx.s_dbm = g_rx.s_peak = -140.0f;
    static const uint16_t widths[MODE_COUNT] = {2700, 2700, 500, 500, 9000, 12000, 3000, 3000};
    memcpy(g_rx.width_hz, widths, sizeof widths);
    g_rx.agc = AGC_MID;
    g_rx.vol = 50;
    g_rx.pitch_hz = 600;
    rxd_init(&g_rx.dsp);
    rxd_set_tap(&g_rx.dsp, g_rx.zoom, RX_ZOOM_N, &g_rx.zoom_w);
    cons_add(&g_app.con, &g_rx_group);
}
