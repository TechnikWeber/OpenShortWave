// SPDX-License-Identifier: MIT
#include "rx.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "cwdec.h"
#include "hal.h"
#include "meter.h"
#include "tx.h"
#include "txfollow.h"
#include "vmem.h"

rx_t g_rx;
tapm_t g_tapm;

static const char *const k_agc[AGC_COUNT] = {"off", "fast", "mid", "slow"};

const char *rx_agc_name(rx_agc a) {
    return (unsigned)a < AGC_COUNT ? k_agc[a] : "?";
}

void rx_passband(osw_mode m, int32_t *lo_hz, int32_t *hi_hz) {
    int32_t w = g_rx.width_hz[(unsigned)m < MODE_COUNT ? m : MODE_USB];
    int32_t lo, hi;
    if (g_rx.sstv && w < RX_SSTV_W && (m == MODE_USB || m == MODE_LSB || m == MODE_DIGU || m == MODE_DIGL))
        w = RX_SSTV_W;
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
    if (g_rx.hush)
        return 0.0f;
    float v = g_rx.mute ? 0.0f : (float)g_rx.vol / 100.0f;
    if (vmem_listening())   // a voice memory: past the squelch
        return v * v;
    float r = (float)(hal_ms() - g_rx.t_sql) / 20.0f;   // the squelch's ramp of 20 ms, no click
    r = r > 1.0f ? 1.0f : r;
    v *= g_rx.sql_open ? r : 1.0f - r;
    return v * v;
}

float rx_af_db(void) {
    float g = rx_out_gain(), p = g_rx.af_ms * g * g;
    return 10.0f * log10f(p > 1e-12f ? p : 1e-12f);
}

void rx_sql_next(void) {
    static const int16_t k[] = {0, -121, -109, -97, -85, -73};   // off, S1, S3, S5, S7, S9
    int i = 0;
    while (i < (int)(sizeof k / sizeof k[0]) - 1 && k[i] != g_rx.sql_dbm)
        i++;
    g_rx.sql_dbm = k[(i + 1) % (int)(sizeof k / sizeof k[0])];
}

// The squelch from the S-meter: open at its level, closed 3 dB under it after 300 ms.
static void squelch(uint32_t now) {
    if (!g_rx.sql_dbm) {   // off: open (with the ramp, if it was closed)
        if (!g_rx.sql_open) {
            g_rx.sql_open = true;
            g_rx.t_sql = now;
        }
        g_rx.t_sql_ok = now;   // switched on, it starts with the hang
        return;
    }
    float lvl = (float)g_rx.sql_dbm - (g_rx.sql_open ? 3.0f : 0.0f);
    if (g_rx.s_dbm >= lvl) {
        g_rx.t_sql_ok = now;
        if (!g_rx.sql_open) {
            g_rx.sql_open = true;
            g_rx.t_sql = now;
        }
    } else if (g_rx.sql_open && now - g_rx.t_sql_ok > 300u) {
        g_rx.sql_open = false;
        g_rx.t_sql = now;
    }
}

// The I/Q correction of bank b from the calibration; none if it is not plausible.
static void band_iq(int b, float *gain, float *phase_deg) {
    bool cal = b >= 0 && b < OSW_BANK_COUNT && g_app.cal.rx_iq_gain[b] > 0.5f && g_app.cal.rx_iq_gain[b] < 2.0f;
    *gain = cal ? g_app.cal.rx_iq_gain[b] : 1.0f;
    *phase_deg = cal ? g_app.cal.rx_iq_phase[b] : 0.0f;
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
    band_iq(g_app.radio.rx_bank, &c->iq_gain, &c->iq_phase_deg);
    c->nr = g_rx.sstv ? 0 : g_rx.nr;
    c->nb = g_rx.nb;
    c->anf = g_rx.anf && !g_rx.sstv;
    c->sam = g_rx.sam;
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
        float ms = g_rx.af_ms;
        bool vm = vmem_listening(), end;
        for (int i = 0; i < na; i++) {
            float y = vm ? vmem_next(&end) : a[i];   // a voice memory on the loudspeaker instead
            y = y > 1.0f ? 1.0f : y < -1.0f ? -1.0f : y;
            g_rx.audio[g_rx.audio_w++ & (RX_AUDIO_N - 1)] = y;
            ms += (y * y - ms) * 0.00128f;   // 1 / (50 ms at 15.625 kHz)
        }
        g_rx.af_ms = ms;
        iq += k;
        n -= k;
    }
}

float rx_design_dbm_fs(int bank) {
    static const float fs[OSW_BANK_COUNT] = RX_DBM_FS;
    return fs[bank >= 0 && bank < OSW_BANK_COUNT ? bank : OSW_BANK_20];
}

float rx_dbm_fs(int bank) {
    float d = rx_design_dbm_fs(bank) + g_app.cal.smeter_offset_db;
    if (bank >= 0 && bank < OSW_BANK_COUNT)
        d += g_app.cal.smeter_db[bank];
    return d;
}

static void rx_core(const cpx *iq, int n, uint32_t lo_hz);

void rx_iq(const cpx *iq, int n, uint32_t lo_hz) {
    tapm_feed(&g_tapm, iq, n);
    if (g_rx.in_tx) {   // the end of a transmission the receiver listened to: its state of before
        g_rx.in_tx = false;
        g_rx.dsp.agc_peak = g_rx.saved.agc_peak;
        g_rx.dsp.agc_gain = g_rx.saved.agc_gain;
        g_rx.dsp.agc_hang = g_rx.saved.agc_hang;
        g_rx.s_dbm = g_rx.saved.s_dbm;
        g_rx.s_peak = g_rx.saved.s_peak;
        g_rx.sql_open = g_rx.saved.sql_open;
    }
    rx_core(iq, n, lo_hz);
}

bool rx_tx_listening(void) {
    return g_rx.tx_listen != 0 || g_rx.iqc_state == RX_IQC_RUN;
}

void rx_iq_tx(const cpx *iq, int n, uint32_t lo_hz, int behind) {
    tapm_feed(&g_tapm, iq, n);
    follow_tap(iq, n, lo_hz, behind);
    if (!rx_tx_listening())
        return;
    if (!g_rx.in_tx) {
        g_rx.in_tx = true;
        g_rx.saved.agc_peak = g_rx.dsp.agc_peak;
        g_rx.saved.agc_gain = g_rx.dsp.agc_gain;
        g_rx.saved.agc_hang = g_rx.dsp.agc_hang;
        g_rx.saved.s_dbm = g_rx.s_dbm;
        g_rx.saved.s_peak = g_rx.s_peak;
        g_rx.saved.sql_open = g_rx.sql_open;
    }
    rx_core(iq, n, lo_hz);
}

float rx_monitor_gain(void) {
    if (!(g_rx.tx_listen & RX_LISTEN_MONITOR) || g_rx.mute)
        return 0.0f;
    float v = (float)g_rx.vol / 100.0f;
    return v * v * (float)(g_app.set.monitor <= 100 ? g_app.set.monitor : 100) * 0.01f;
}

static void rx_core(const cpx *iq, int n, uint32_t lo_hz) {
    osw_bank bank = g_app.radio.rx_bank;
    g_rx.extra_db = bands_rx_extra_db(bank, radio_rx_hz(&g_app.radio));   // the S-meter, spectrum and AGC take it
    g_rx.dbm_fs = rx_dbm_fs(bank) + g_rx.extra_db;
    if (g_rx.iqc_state == RX_IQC_RUN) {
        if (lo_hz != g_rx.iqc_lo) {
            g_rx.iqc_state = RX_IQC_LOST;
        } else if (iqcal_push(&g_rx.iqc, iq, n)) {
            __atomic_thread_fence(__ATOMIC_SEQ_CST);   // the sums before the state
            if (g_rx.iqc_state == RX_IQC_RUN)
                g_rx.iqc_state = RX_IQC_DONE;
        }
    }
    audio_out(iq, n, lo_hz);
    spec_set_iq(&g_rx.spec, g_rx.dsp.qa, g_rx.dsp.qb);   // the correction audio_out has just set
    if (!spec_push(&g_rx.spec, iq, n))
        return;
    g_rx.spec_lo_hz = lo_hz;
    int32_t lo, hi;
    rx_passband(g_app.radio.mode, &lo, &hi);
    float off = (float)((int64_t)radio_rx_hz(&g_app.radio) - (int64_t)lo_hz);   // receive frequency from the LO
    float p = spec_band_dbfs(&g_rx.spec, off + (float)lo, off + (float)hi, (float)CODEC_FS_HZ) + g_rx.dbm_fs;
    uint32_t now = hal_ms();
    g_rx.pass_dbm = p;
    g_rx.s_dbm = p > g_rx.s_dbm - 2.0f ? p : g_rx.s_dbm - 2.0f;   // about 30 dB/s down
    if (p >= g_rx.s_peak) {
        g_rx.s_peak = p;
        g_rx.t_peak = now;
    } else if (now - g_rx.t_peak > 1500u) {
        g_rx.s_peak -= 1.0f;   // held, then down by 15 dB/s
    }
    squelch(now);
    g_rx.lines++;
}

// ---------------------------------------------------------------- the I/Q measurement
bool rx_iqcal_start(uint32_t f_hz) {
    uint32_t lo = app_rx_lo_hz();
    int64_t off = (int64_t)f_hz - (int64_t)lo, a = off < 0 ? -off : off;
    if (a < RX_IQC_MIN_HZ || a > RX_IQC_MAX_HZ)
        return false;
    if (g_rx.iqc_state == RX_IQC_RUN) {   // let core 1 leave a block it may be in
        g_rx.iqc_state = RX_IQC_IDLE;
        hal_delay_ms(5);
    }
    g_rx.iqc_state = RX_IQC_IDLE;
    iqcal_start(&g_rx.iqc, (double)off, (double)CODEC_FS_HZ, IQC_BLOCKS);
    g_rx.iqc_lo = lo;
    g_rx.iqc_f = f_hz;
    g_rx.iqc_bank = (int8_t)g_app.radio.rx_bank;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);   // all of it before the state
    g_rx.iqc_state = RX_IQC_RUN;
    return true;
}

rx_iqc_state rx_iqcal_state(void) {
    return (rx_iqc_state)g_rx.iqc_state;
}

bool rx_iqcal_result(iqcal_result *r) {
    if (g_rx.iqc_state != RX_IQC_DONE)
        return false;
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
    float g, ph, qa, qb;
    band_iq(g_rx.iqc_bank, &g, &ph);
    rxd_iq_coeffs(g, ph, &qa, &qb);
    iqcal_result_get(&g_rx.iqc, qa, qb, r);
    return true;
}

bool rx_strongest(uint32_t *f_hz, float *dbfs) {
    if (!g_rx.lines)
        return false;
    float hz = spec_bin_hz((float)CODEC_FS_HZ), sum = 0.0f, bv = -1e30f;
    int k0 = (int)ceilf((float)RX_IQC_MIN_HZ / hz), k1 = (int)floorf((float)RX_IQC_MAX_HZ / hz), best = -1, cnt = 0;
    for (int k = k0; k <= k1 && k < SPEC_N / 2 - 1; k++) {
        for (int side = -1; side <= 1; side += 2) {
            int i = SPEC_N / 2 + side * k;
            float v = g_rx.spec.db[i];
            sum += v;
            cnt++;
            if (v > bv) {
                bv = v;
                best = i;
            }
        }
    }
    if (best < 1 || bv < sum / (float)cnt + 20.0f)
        return false;
    float l = g_rx.spec.db[best - 1], r = g_rx.spec.db[best + 1], d = l - 2.0f * bv + r;
    float off = d < 0.0f ? 0.5f * (l - r) / d : 0.0f;   // the peak between the bins, from a parabola
    off = off > 0.5f ? 0.5f : off < -0.5f ? -0.5f : off;
    *f_hz = (uint32_t)llround((double)g_rx.spec_lo_hz + ((double)(best - SPEC_N / 2) + (double)off) * (double)hz);
    *dbfs = bv;
    return true;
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
    out_bool(o, "sam", g_rx.sam);
    if (g_rx.sam && g_app.radio.mode == MODE_AM) {
        out_float(o, "sam_lock", rxd_sam_lock(&g_rx.dsp), 2);
        out_float(o, "sam_hz", rxd_sam_hz(&g_rx.dsp), 1);
    }
    out_uint(o, "nb_pulses", rxd_nb_pulses(&g_rx.dsp));
    if (g_rx.sql_dbm)
        out_int(o, "sql_dbm", g_rx.sql_dbm);
    else
        out_str(o, "sql_dbm", "off");
    out_bool(o, "sql_open", g_rx.sql_open);
    out_int(o, "vol", g_rx.vol);
    out_bool(o, "mute", g_rx.mute);
    out_int(o, "pitch_hz", g_rx.pitch_hz);
    out_float(o, "agc_gain_db", rxd_gain_db(&g_rx.dsp), 1);
    out_int(o, "if_hz", (int64_t)app_rx_lo_hz() - (int64_t)radio_rx_hz(&g_app.radio));
    out_int(o, "avg", g_rx.spec.avg);
    out_uint(o, "lines", g_rx.lines);
    out_float(o, "dbm_fs", g_rx.dbm_fs, 1);
    out_float(o, "extra_db", g_rx.extra_db, 1);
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

static int c_sam(out_t *o, int argc, char **argv) {
    return c_flag(o, argc, argv, &g_rx.sam, "rx sam on|off");
}

static int c_sql(out_t *o, int argc, char **argv) {
    if (argc > 1) {
        long v;
        bool on;
        if (parse_onoff(argv[1], &on) && !on)
            v = 0;
        else if (!parse_long(argv[1], &v) || v < RX_SQL_MIN || v > RX_SQL_MAX)
            return usage(o, "rx sql off|<dBm, -140..-20>");
        g_rx.sql_dbm = (int16_t)v;
    }
    out_rx(o);
    return 0;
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
        g_app.cal.rx_cal[b] |= CAL_RX_IQ;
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

// The measurement of rx iqcal and rx smcal on a steady carrier, f= or the strongest RX_IQC_MIN_HZ to RX_IQC_MAX_HZ
// from the receive LO; waits for it, about a second. 1 after an error (answered), -1 for the usage.
static int measure(out_t *o, int argc, char **argv, const char *name, uint32_t *f, iqcal_result *r) {
    int b = g_app.radio.rx_bank;
    if (b < 0 || b >= OSW_BANK_COUNT) {
        out_errorf(o, "%s: no receive bank", name);
        return 1;
    }
    if (app_transmitting()) {
        out_errorf(o, "%s: not while transmitting", name);
        return 1;
    }
    const char *s = arg_kv(argc, argv, "f");
    float lvl;
    double fd;
    if (s) {
        if (!parse_freq(s, &fd) || fd < 1e5 || fd > 6e7)
            return -1;
        *f = (uint32_t)llround(fd);
    } else if (!rx_strongest(f, &lvl)) {
        out_errorf(o, "%s: no carrier %d-%d kHz from the receive LO (%lu Hz); give f=", name, RX_IQC_MIN_HZ / 1000,
                   RX_IQC_MAX_HZ / 1000, (unsigned long)app_rx_lo_hz());
        return 1;
    }
    if (!rx_iqcal_start(*f)) {
        out_errorf(o, "%s: the carrier must lie %.1f-%d kHz from the receive LO (%lu Hz)", name,
                   RX_IQC_MIN_HZ / 1000.0, RX_IQC_MAX_HZ / 1000, (unsigned long)app_rx_lo_hz());
        return 1;
    }
    uint32_t t0 = hal_ms();
    while (rx_iqcal_state() == RX_IQC_RUN && hal_ms() - t0 < 3000u)
        hal_delay_ms(10);
    if (!rx_iqcal_result(r)) {
        bool lost = rx_iqcal_state() == RX_IQC_LOST;
        g_rx.iqc_state = RX_IQC_IDLE;
        if (lost)
            out_errorf(o, "%s: the receive LO moved", name);
        else
            out_errorf(o, "%s: no samples in 3 s (%s)", name, app_no_samples());
        return 1;
    }
    return 0;
}

// The I/Q balance measured on a steady carrier; with apply the band in use takes the correction if the measurement
// is good.
static int c_iqcal(out_t *o, int argc, char **argv) {
    uint32_t f;
    iqcal_result r;
    int e = measure(o, argc, argv, "rx iqcal", &f, &r);
    if (e)
        return e < 0 ? usage(o, "rx iqcal [f=<carrier Hz>] [apply]") : 1;
    int b = g_app.radio.rx_bank;
    const char *why = r.peak >= 0.9f            ? "the ADC is overloaded"
                      : r.level_dbfs < -100.0f  ? "the carrier is too weak"
                      : r.scatter_db > -35.0f   ? "the carrier is not steady, or too weak"
                      : r.gain < 0.8f || r.gain > 1.25f || fabsf(r.phase_deg) > 10.0f
                          ? "out of range: a station at the image, or I and Q swapped (codec swap)?"
                      : r.image_new_db > -45.0f ? "the image stays: a station at the image?"
                                                : NULL;
    bool done = false;
    if (arg_flag(argc, argv, "apply") && !why) {
        g_app.cal.rx_iq_gain[b] = r.gain;
        g_app.cal.rx_iq_phase[b] = r.phase_deg;
        g_app.cal.rx_cal[b] |= CAL_RX_IQ;
        done = true;
    }
    out_str(o, "bank", bank_name((osw_bank)b));
    out_uint(o, "f_hz", f);
    out_int(o, "offset_hz", (int64_t)f - (int64_t)g_rx.iqc_lo);
    out_float(o, "level_dbfs", r.level_dbfs, 1);
    out_float(o, "gain", r.gain, 4);
    out_float(o, "phase_deg", r.phase_deg, 3);
    out_float(o, "image_raw_db", r.image_raw_db, 1);
    out_float(o, "image_now_db", r.image_now_db, 1);
    out_float(o, "image_new_db", r.image_new_db, 1);
    out_float(o, "scatter_db", r.scatter_db, 1);
    out_bool(o, "good", why == NULL);
    if (why)
        out_str(o, "why", why);
    out_bool(o, "applied", done);
    if (done)
        out_str(o, "save", "cal save keeps it");
    return 0;
}

// The S-meter of the band in use on a carrier of known level (a signal generator at the antenna): the band takes the
// receive level that makes it read the carrier's dBm, referred to the middle of its band (the filters' extra loss at
// the carrier taken out, bands_rx_extra_db).
static int c_smcal(out_t *o, int argc, char **argv) {
    static const char u[] = "rx smcal <carrier dBm> [f=<carrier Hz>]";
    double dbm = 1.0;
    for (int i = 1; i < argc; i++)
        if (!strchr(argv[i], '=') && (!parse_double(argv[i], &dbm) || dbm < -130.0 || dbm > -10.0))
            return usage(o, u);
    if (dbm > 0.0)
        return usage(o, u);
    uint32_t f;
    iqcal_result r;
    int e = measure(o, argc, argv, "rx smcal", &f, &r);
    if (e)
        return e < 0 ? usage(o, u) : 1;
    int b = g_app.radio.rx_bank;
    float extra = bands_rx_extra_db((osw_bank)b, f);
    float before = rx_dbm_fs(b), fs = (float)dbm - r.level_dbfs - extra,
          off = fs - rx_design_dbm_fs(b) - g_app.cal.smeter_offset_db;
    const char *why = r.peak >= 0.9f           ? "the ADC is overloaded"
                      : r.scatter_db > -25.0f  ? "the carrier is not steady, or too weak"
                      : fabsf(off) > 30.0f     ? "more than 30 dB from the design: the level, or the carrier?"
                                               : NULL;
    if (!why) {
        g_app.cal.smeter_db[b] = off;
        g_app.cal.rx_cal[b] |= CAL_RX_SM;
    }
    out_str(o, "bank", bank_name((osw_bank)b));
    out_uint(o, "f_hz", f);
    out_float(o, "level_dbfs", r.level_dbfs, 2);
    out_float(o, "dbm", dbm, 1);
    out_float(o, "extra_db", extra, 2);
    out_float(o, "dbm_fs_before", before, 2);
    out_float(o, "dbm_fs", rx_dbm_fs(b), 2);
    out_float(o, "smeter_db", g_app.cal.smeter_db[b], 2);
    out_bool(o, "applied", why == NULL);
    out_str(o, why ? "why" : "save", why ? why : "cal save keeps it");
    return 0;
}

// The audio of the last ms milliseconds as the loudspeaker gets it (after the volume): its level, and the frequency
// and level of its strongest tone.
typedef struct {
    uint32_t first;
    float g;
} audio_view;

static float audio_at(void *ctx, uint32_t i) {   // the loudspeaker's audio, sample i of the stretch
    const audio_view *v = ctx;
    return rx_audio_at(v->first + i) * v->g;
}

static int c_audio(out_t *o, int argc, char **argv) {
    long ms = 200, max_ms = (long)(1000.0f * (RX_AUDIO_N - 1) / RX_AUDIO_FS);
    const char *s = arg_kv(argc, argv, "ms");
    if (s && (!parse_long(s, &ms) || ms < 10 || ms > max_ms))
        return usage(o, "rx audio [ms=<10-262>]");
    uint32_t n = (uint32_t)((float)ms * RX_AUDIO_FS / 1000.0f), end = g_rx.audio_w;
    if (end < n)
        n = end;
    audio_view v = {end - n, rx_out_gain()};
    meter_t m;
    meter_measure(audio_at, &v, n, RX_AUDIO_FS, &m);
    out_uint(o, "samples", m.n);
    out_float(o, "rms_dbfs", m.rms_dbfs, 1);
    out_float(o, "peak", m.peak, 4);
    out_float(o, "tone_hz", m.tone_hz, 1);
    out_float(o, "tone_dbfs", m.tone_dbfs, 1);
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

// ---------------------------------------------------------------- the CW decoder (core 0)
static cwdec g_cwd;
static uint32_t g_cwd_r;   // the next sample of the audio ring it takes

void rx_cw_poll(void) {
    uint32_t w = *(volatile uint32_t *)&g_rx.audio_w;
    osw_mode m = g_app.radio.mode;
    if ((m != MODE_CW && m != MODE_CWR) || tx_active()) {
        g_cwd_r = w;
        return;
    }
    if ((float)abs(g_rx.pitch_hz) != g_cwd.pitch)
        cwd_set_pitch(&g_cwd, (float)g_rx.pitch_hz);
    if (w - g_cwd_r > RX_AUDIO_N - 256u)   // fell behind: from the newest quarter second on
        g_cwd_r = w - (RX_AUDIO_N - 256u);
    float x[64];
    while (g_cwd_r != w) {
        uint32_t n = w - g_cwd_r;
        n = n > 64u ? 64u : n;
        for (uint32_t i = 0; i < n; i++)
            x[i] = rx_audio_at(g_cwd_r + i);
        cwd_feed(&g_cwd, x, (int)n);
        g_cwd_r += n;
    }
}

void rx_cw_text(char *buf, int n) {
    cwd_text(&g_cwd, buf, n);
}

uint32_t rx_cw_count(void) {
    return g_cwd.w;
}

float rx_cw_wpm(void) {
    return cwd_wpm(&g_cwd);
}

float rx_cw_snr_db(void) {
    return cwd_snr_db(&g_cwd);
}

bool rx_cw_tone(void) {
    return g_cwd.key;
}

static int c_cw(out_t *o, int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "clear")) {
        cwd_init(&g_cwd, RX_AUDIO_FS, (float)g_rx.pitch_hz);
    } else if (argc > 1) {
        out_errorf(o, "usage: rx cw [clear]");
        return -1;
    }
    char t[CWD_TEXT + 1];
    cwd_text(&g_cwd, t, sizeof t);
    out_str(o, "text", t);
    out_float(o, "wpm", cwd_wpm(&g_cwd), 1);
    out_float(o, "snr_db", cwd_snr_db(&g_cwd), 1);
    out_bool(o, "tone", g_cwd.key);
    out_uint(o, "marks", g_cwd.marks);
    return 0;
}

static const cons_cmd k_rx[] = {
    {"status", "", "S-meter, filter and the settings of the receive DSP", c_status},
    {"filter", "[<hz>]", "filter width of the mode in use", c_filter},
    {"agc", "[off|fast|mid|slow]", "AGC", c_agc},
    {"nr", "[0-3]", "noise reduction", c_nr},
    {"nb", "[on|off]", "noise blanker", c_nb},
    {"anf", "[on|off]", "automatic notch (not in CW)", c_anf},
    {"sam", "[on|off]", "AM through the synchronous detector (sam_lock, sam_hz in rx status)", c_sam},
    {"sql", "[off|<dBm>]", "squelch: the loudspeaker opens at this S-meter level", c_sql},
    {"vol", "[<0-100>]", "volume", c_vol},
    {"mute", "[on|off]", "mute the audio", c_mute},
    {"pitch", "[<hz>]", "CW: the tone of a signal on the dial", c_pitch},
    {"cw", "[clear]", "CW: the decoder's text, its speed and the tone's SNR", c_cw},
    {"iq", "[gain=] [phase=]", "I/Q correction of the band in use (calibration)", c_iq},
    {"iqcal", "[f=<Hz>] [apply]", "measure the I/Q correction on a steady carrier", c_iqcal},
    {"smcal", "<dBm> [f=<Hz>]", "the S-meter of the band on a carrier of known level", c_smcal},
    {"audio", "[ms=<10-262>]", "the audio: level and its strongest tone", c_audio},
    {"avg", "[<n>]", "FFTs averaged per spectrum line", c_avg},
    {"spec", "[n=<points>] [span=<Hz>]", "the spectrum around the receive frequency", c_spec},
};
static const cons_group g_rx_group = {"rx", "receiver: spectrum, S-meter, filters, AGC, audio", k_rx,
                                      (int)(sizeof k_rx / sizeof k_rx[0])};

void rx_init(void) {
    memset(&g_rx, 0, sizeof g_rx);
    cwd_init(&g_cwd, RX_AUDIO_FS, 600.0f);
    spec_init(&g_rx.spec, 3);
    g_rx.dbm_fs = rx_design_dbm_fs(OSW_BANK_NONE);
    g_rx.extra_db = 0.0f;
    g_rx.s_dbm = g_rx.s_peak = -140.0f;
    static const uint16_t widths[MODE_COUNT] = {2700, 2700, 500, 500, 9000, 12000, 3000, 3000};
    memcpy(g_rx.width_hz, widths, sizeof widths);
    g_rx.agc = AGC_MID;
    g_rx.vol = 50;
    g_rx.sql_open = true;
    g_rx.pitch_hz = 600;
    rxd_init(&g_rx.dsp);
    rxd_set_tap(&g_rx.dsp, g_rx.zoom, RX_ZOOM_N, &g_rx.zoom_w);
    cons_add(&g_app.con, &g_rx_group);
}
