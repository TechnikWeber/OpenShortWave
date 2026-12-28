// The calibrations that run as a sequence, see txcal.h.
// SPDX-License-Identifier: MIT
#include "txcal.h"

#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "bands.h"
#include "board.h"
#include "boards.h"
#include "hal.h"
#include "rx.h"
#include "tapm.h"
#include "tx.h"
#include "util.h"

#define PI_D 3.14159265358979323846
#define DEG (180.0 / PI_D)
#define SAMPLES(ms) ((uint32_t)((double)(ms) * CODEC_FS_HZ / 1000.0 + 0.5))
#define TX_ON_MS 2000u     // a test transmission's RF is on within this ...
#define TX_OFF_MS 2000u    // ... and it is back in receive, the Si5351's bus the CPU's, within this
#define WIN_MS 3000u       // a window of the receiver's measurement is done within this
#define SETTLE_MS 10       // a change of the level or the latency reaches the tap within this
#define STAIR_MS 20        // a step of the staircase
#define TT_MS 40           // a window of the two-tone: bins 25 Hz apart, 48 periods of its envelope
#define SW_SPAN 120        // the latency's coarse sweep: +-120 PIO cycles (26 us) in steps of 24 ...
#define SW_STEP 24
#define SW_MORE 6          // ... up to SW_EXT times 6 steps more on a side where D has not risen to SW_WALL times
#define SW_EXT 3           //     its least (the walls of the curve, steep, where a measurement tells most) ...
#define SW_WALL 4.0f
#define FN_SPAN 24         // ... then +-24 in steps of 6 around the coarse result
#define FN_STEP 6
#define FIT_K 10.0f        // the parabola through the points up to 10 times (10 dB) the least D
#define SW_MAX 40          // points of the sweeps
#define SI_MIN 20          // the latency stays in this range [PIO cycles]
#define SI_MAX 800
#define AVG_MS 300         // the meters' means
#define HOLD_MS 60000u     // cal hold at most
#define FQ_WIN_A 40        // cal freq: the search's windows [ms], bins 25 Hz apart ...
#define FQ_STEP_A 25.0
#define FQ_WIN_B 500       // ... then 2 Hz apart ...
#define FQ_STEP_B 2.0
#define FQ_WIN_C 250       // ... then the phase's slope over FQ_NC windows
#define FQ_NC 16
#define FQ_GROUPS 16       // windows of the search at most (TAPM_BINS bins each)
#define SWEEP_MAX 15
#define STAGE_V 1.9f       // cal stage: V_ENV, below the 2 V from which the protection checks the forward power ...
#define STAGE_LOW 0.16f    // ... and what it begins with, as a share of that: 0.3 V
#define STAGE_SHORT 5.0f   // there this many times the stage's current and 0.1 A more is a short
#define STAGE_ETA 0.85f    // the efficiency of a stage that works, of both boards (sim/pa: 80-91 %)
#define W_LEAST 0.02f      // shares of the board's rated power: the least a routine transmits (0.5 W, 0.1 W) ...
#define W_METER 1.6f       // ... and the most a wattmeter can have read (40 W, 8 W)

typedef enum { K_NONE = 0, K_POLAR, K_FREQ, K_HOLD, K_PWR, K_VENV, K_VIN, K_IPA, K_SMTAP, K_IQTAP, K_SWEEP,
               K_STAGE } kind_t;
static const char *const k_name[] = {"none", "polar", "freq", "hold", "pwr", "venv", "vin", "ipa", "smtap", "iqtap",
                                     "sweep", "stage"};

// The two-tone's bins [Hz from its carrier, upper sideband]: the tones, IMD3, IMD5, IMD7 and the carrier.
static const float k_tt_hz[] = {700, 1900, -500, 3100, -1700, 4300, -2900, 5500, 0};
enum { TT_T1, TT_T2, TT_I3L, TT_I3H, TT_I5L, TT_I5H, TT_I7L, TT_I7H, TT_CAR, TT_N };

typedef struct {
    float d;            // the distortion: IMD3, 5 and 7 against the tones (a power ratio)
    float imd3_dbc;     // the stronger IMD3 product against one tone
    float imd5_dbc;
    float car_dbc;      // the carrier against one tone
    float tone_dbfs;    // a tone at the tap
    float peak;         // the receiver's largest sample (1: clipped)
} tt_meas;

static struct {
    kind_t kind;
    txcal_state state;
    int step, sub;
    uint32_t t_sub, t_begin;
    uint32_t gen;            // the armed window
    bool armed;
    bool screen_arm;         // txcal_start armed the test transmissions: disarmed at the end
    bool ending;             // waiting for receive before the end
    txcal_state end_state;
    uint32_t t_end;
    char why[100];
    const char *what;        // the step now
    int percent;
    // the transmission
    float w;
    tx_cal_view v;
    double fc;               // its carrier at the tap [Hz from the receive LO]
    osw_bank bank;
    // ---- polar
    int i;
    cpx st_m[CAL_PD_N], rf_m[CAL_PD_N];
    uint32_t st_t[CAL_PD_N], rf_t[CAL_PD_N];
    float rf_vtop[CAL_PD_N];
    float vtop, mag[CAL_PD_N], ph[CAL_PD_N];
    float ampm_deg, ft_db, ref_dbfs;
    bool backup;             // the band's old calibration, back if the new one fails or is worse
    uint8_t old_valid;
    int16_t old_si;
    float old_vtop, old_mag[CAL_PD_N], old_ph[CAL_PD_N];
    int si_old, si_new;
    int sw_pass, sw_n, sw_len, sw_i, sw_c;
    int sw_s[SW_MAX], sw_list[SW_MAX];
    float sw_d[SW_MAX];
    tt_meas before, after;
    double acc[TT_N];
    float acc_pk;
    int nacc;
    // ---- freq
    double f_car, off, f_meas, ppb_old, ppb_new, resid_deg, fa, fb;
    int sa_n, sa_i;          // the search: its bins, the window under way
    double sa_f0, sa_step;
    float sa_db[FQ_GROUPS * TAPM_BINS];
    uint32_t c_t[FQ_NC];
    float c_ph[FQ_NC];
    float level_dbfs;
    bool apply;
    uint32_t lo;             // the receive LO it measures at
    // ---- the meters
    bool hold;               // cal hold's carrier
    uint32_t t_hold;
    kind_t meas;             // the meters' measurement under way or last (pwr, venv, vin, ipa)
    bool meas_run, meas_ok;
    float given, old, result;
    double s1, s2;
    int ns;
    uint32_t t_m0, t_ads;
    // ---- sweep
    uint32_t dial0;
    int sp_n, sp_i;
    uint32_t sp_f[SWEEP_MAX];
    float sp_w[SWEEP_MAX], sp_eta[SWEEP_MAX], sp_db[SWEEP_MAX], sp_swr[SWEEP_MAX], sp_venv[SWEEP_MAX];
    double a_fwd, a_vin, a_ipa, a_venv, a_vm, a_swr;
    int a_n;
    // ---- stage
    float z_rest, z_i, z_v, z_w, z_wx, z_ix, z_swr;   // the current at rest; measured; as the design (x)
    int z_n;
    const char *z_ok;        // the verdict on a stage that works
    // ---- smtap, iqtap
    float sm_dbm, sm_new, sm_fwd;
    iqcal_result iq;
} C;

static void out_result(out_t *o);

// ---------------------------------------------------------------- the frame of a routine
static void begin(kind_t k, float w) {
    memset(&C, 0, sizeof C);
    C.kind = k;
    C.state = TXCAL_RUN;
    C.w = w;
    C.t_begin = hal_ms();
    C.what = "start";
}

static void report(void) {
    out_t *o = app_event_begin("cal");
    if (!o)
        return;
    out_result(o);
    out_end(o, 0);
}

static void end_now(void) {
    tapm_stop(&g_tapm);
    g_rx.tx_listen &= (uint8_t)~RX_LISTEN_CAL;
    tx_cal_reset();
    if (C.end_state == TXCAL_FAIL && C.backup) {   // the band's calibration as it was
        osw_cal *c = &g_app.cal;
        c->pd_valid[C.bank] = C.old_valid;
        c->si_lat[C.bank] = C.old_si;
        c->pd_vtop[C.bank] = C.old_vtop;
        memcpy(c->pd_mag[C.bank], C.old_mag, sizeof C.old_mag);
        memcpy(c->pd_ph[C.bank], C.old_ph, sizeof C.old_ph);
        C.backup = false;
    }
    if (C.kind == K_SWEEP && C.dial0) {   // the dial as it was
        radio_set_vfo(&g_app.radio, g_app.radio.cur, C.dial0);
        C.dial0 = 0;
    }
    if (C.screen_arm) {
        hal_lock();
        txg_arm(&g_app.txg, false);
        hal_unlock();
        C.screen_arm = false;
    }
    C.ending = false;
    C.hold = false;
    C.state = C.end_state;
    if (C.state == TXCAL_DONE)
        C.percent = 100;
    C.what = C.state == TXCAL_DONE ? "done" : "failed";
    report();
}

static void end_with(txcal_state s) {
    if (C.ending || C.state != TXCAL_RUN)
        return;
    C.ending = true;
    C.end_state = s;
    C.t_end = hal_ms();
    tx_cal_view v;
    tx_cal_get(&v);
    if (v.state != TXS_RX && (C.hold || C.kind == K_POLAR || C.kind == K_SMTAP || C.kind == K_IQTAP ||
                              C.kind == K_SWEEP || C.kind == K_STAGE || C.kind == K_HOLD))
        tx_cal_stop();
}

static void fail(const char *fmt, ...) {
    if (C.ending || C.state != TXCAL_RUN)
        return;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(C.why, sizeof C.why, fmt, ap);
    va_end(ap);
    end_with(TXCAL_FAIL);
}

static void finish(void) {
    end_with(TXCAL_DONE);
}

static void next(int step) {
    C.step = step;
    C.sub = 0;
    C.armed = false;
}

static void heartbeat(void) {
    hal_lock();
    txg_heartbeat(&g_app.txg);
    hal_unlock();
}

static txg_reason last_reason(void) {
    hal_lock();
    txg_reason r = g_app.txg.fault != TXR_OK ? g_app.txg.fault : g_app.txg.last;
    hal_unlock();
    return r;
}

// The test transmission: started once; true once its RF is on (C.v then holds its state).
static bool tx_up(bool twotone, bool pd) {
    if (C.sub == 0) {
        txg_reason r = tx_cal_start(twotone, C.w, pd);
        if (r != TXR_OK) {
            fail("the transmitter refused: %s%s", r == TXR_COUNT ? "this firmware does not transmit" : txg_reason_text(r),
                 r == TXR_NOT_ARMED ? " (tx arm first, with a dummy load at the antenna)" : "");
            return false;
        }
        C.sub = 1;
        C.t_sub = hal_ms();
        return false;
    }
    tx_cal_get(&C.v);
    if (C.v.on) {
        C.sub = 0;
        return true;
    }
    if (hal_ms() - C.t_sub > TX_ON_MS)
        fail("the transmitter did not come on (%s)", txg_reason_text(last_reason()));
    return false;
}

// Back in receive: true once there and the Si5351's bus is the CPU's again.
static bool tx_down(void) {
    if (C.sub == 0) {
        tx_cal_stop();
        C.sub = 1;
        C.t_sub = hal_ms();
        return false;
    }
    tx_cal_view v;
    tx_cal_get(&v);
    if (v.state == TXS_RX && tx_bus_free()) {
        C.sub = 0;
        tx_cal_reset();
        return true;
    }
    if (hal_ms() - C.t_sub > TX_OFF_MS)
        fail("the transmitter did not go back to receive");
    return false;
}

// While measuring: the transmission stays on (C.v follows it).
static bool tx_still_on(void) {
    tx_cal_get(&C.v);
    if (C.v.on)
        return true;
    fail("the transmitter went off: %s", txg_reason_text(last_reason()));
    return false;
}

// The next window of the receiver's measurement: armed once, true when done.
static bool window(uint32_t skip, uint32_t n, tapm_win *w) {
    if (!C.armed) {
        C.gen = tapm_arm(&g_tapm, skip, n);
        C.armed = true;
        C.t_sub = hal_ms();
        return false;
    }
    if (tapm_get(&g_tapm, C.gen, w)) {
        C.armed = false;
        return true;
    }
    if (hal_ms() - C.t_sub > WIN_MS)
        fail("no samples from the receiver in %u ms (%s)", WIN_MS, app_no_samples());
    return false;
}

// The own carrier at the tap, from the synthesizer's plan: CLK2 against CLK0 / 4 [Hz].
static double tap_carrier_hz(void) {
    return g_app.synth.tx.f_hz - 0.25 * g_app.synth.rx.f_hz;
}

static float cabsf_(cpx z) {
    return sqrtf(z.re * z.re + z.im * z.im);
}

static float wrapf_(float x) {
    while (x > (float)PI_D)
        x -= (float)(2.0 * PI_D);
    while (x < -(float)PI_D)
        x += (float)(2.0 * PI_D);
    return x;
}

static float db10(double p) {
    return 10.0f * log10f((float)(p > 1e-30 ? p : 1e-30));
}

// The band of the dial's transmit frequency, or OSW_BANK_NONE.
static osw_bank dial_bank(void) {
    const osw_band *b = bands_get(bands_find(g_app.radio.region, radio_tx_hz(&g_app.radio)));
    return b && b->tx_bank >= 0 ? (osw_bank)b->tx_bank : OSW_BANK_NONE;
}

static float band_w(osw_bank b) {
    return b >= 0 ? g_app.set.max_pep_dw[b] * 0.1f : 0.0f;
}

// ---------------------------------------------------------------- the two-tone at the tap
static void tt_begin(void) {
    double f[TT_N], s = C.v.usb ? 1.0 : -1.0;
    C.fc = tap_carrier_hz();
    for (int i = 0; i < TT_N; i++)
        f[i] = C.fc + s * (double)k_tt_hz[i];
    tapm_start(&g_tapm, f, TT_N, CODEC_FS_HZ);
    memset(C.acc, 0, sizeof C.acc);
    C.acc_pk = 0.0f;
    C.nacc = 0;
}

static void tt_add(const tapm_win *w) {
    for (int i = 0; i < TT_N; i++)
        C.acc[i] += (double)w->re[i] * w->re[i] + (double)w->im[i] * w->im[i];
    C.acc_pk = w->peak > C.acc_pk ? w->peak : C.acc_pk;
    C.nacc++;
}

static void tt_eval(tt_meas *m) {
    const double *p = C.acc;
    double pt = p[TT_T1] + p[TT_T2], one = 0.5 * pt;
    m->d = pt > 1e-20 ? (float)((p[TT_I3L] + p[TT_I3H] + p[TT_I5L] + p[TT_I5H] + p[TT_I7L] + p[TT_I7H]) / pt) : 1.0f;
    m->imd3_dbc = db10((p[TT_I3L] > p[TT_I3H] ? p[TT_I3L] : p[TT_I3H]) / (one > 1e-30 ? one : 1e-30));
    m->imd5_dbc = db10((p[TT_I5L] > p[TT_I5H] ? p[TT_I5L] : p[TT_I5H]) / (one > 1e-30 ? one : 1e-30));
    m->car_dbc = db10(p[TT_CAR] / (one > 1e-30 ? one : 1e-30));
    m->tone_dbfs = db10(one / (C.nacc > 0 ? C.nacc : 1));
    m->peak = C.acc_pk;
}

// The latency of least distortion: the centre of the parabola fitted to D(s) through the points up to k times the
// least D (a delay of the envelope against the phase spreads the spectrum alike either way of the right latency, by
// its square near it). Through the walls of the curve, not only its bottom: where the rest of the stage's distortion
// sets a floor, D stays within half a dB over 70 PIO cycles, and a fit to the bottom alone lands where its noise
// is least. The least point if the parabola opens downwards, has its centre outside the points, or lacks points
// on either side.
static int fit_delay(const int *s, const float *d, int n, float k_max) {
    double m[3][4] = {{0}};
    int ib = 0;
    for (int k = 1; k < n; k++)
        if (d[k] < d[ib])
            ib = k;
    int c = n > 0 ? s[ib] : 0, half = 0, nl = 0, nr = 0, nk = 0;
    double lim = n > 0 ? (double)d[ib] * k_max : 0.0;
    for (int k = 0; k < n; k++)
        if (d[k] <= lim) {
            half = abs(s[k] - c) > half ? abs(s[k] - c) : half;
            nl += s[k] < c;
            nr += s[k] > c;
            nk++;
        }
    if (nk < 4 || !nl || !nr || !(lim > 0.0))
        return c;
    for (int k = 0; k < n; k++) {
        if (d[k] > lim)
            continue;
        double x = (s[k] - c) / (double)half, f[3] = {1.0, x, x * x}, y = d[k] / lim;
        for (int i = 0; i < 3; i++) {
            for (int j = 0; j < 3; j++)
                m[i][j] += f[i] * f[j];
            m[i][3] += f[i] * y;
        }
    }
    for (int col = 0; col < 3; col++) {   // Gauss with the pivot of the column
        int p = col;
        for (int r = col + 1; r < 3; r++)
            if (fabs(m[r][col]) > fabs(m[p][col]))
                p = r;
        if (fabs(m[p][col]) < 1e-12)
            return c;
        for (int j = 0; j < 4; j++) {
            double tt = m[col][j];
            m[col][j] = m[p][j];
            m[p][j] = tt;
        }
        for (int r = 0; r < 3; r++) {
            if (r == col)
                continue;
            double f = m[r][col] / m[col][col];
            for (int j = col; j < 4; j++)
                m[r][j] -= f * m[col][j];
        }
    }
    double b1 = m[1][3] / m[1][1], b2 = m[2][3] / m[2][2];
    if (!(b2 > 0.0))
        return c;
    double x0 = -b1 / (2.0 * b2);
    if (x0 < -1.0 || x0 > 1.0)
        return c;
    return c + (int)lround(x0 * half);
}

// The points a, a + step, ... up to b, in the latency's range, after those measured.
static void sweep_range(int a, int b, int step) {
    C.sw_len = 0;
    C.sw_i = 0;
    for (int s = a; s <= b && C.sw_n + C.sw_len < SW_MAX; s += step)
        if (s >= SI_MIN && s <= SI_MAX)
            C.sw_list[C.sw_len++] = s;
}

// The latencies measured so far, from lo to hi, and whether D rises to SW_WALL times its least on either side.
static void sweep_walls(int *lo, int *hi, bool *wl, bool *wr) {
    int b = 0;
    for (int k = 1; k < C.sw_n; k++)
        if (C.sw_d[k] < C.sw_d[b])
            b = k;
    *lo = *hi = C.sw_s[0];
    *wl = *wr = false;
    for (int k = 0; k < C.sw_n; k++) {
        *lo = C.sw_s[k] < *lo ? C.sw_s[k] : *lo;
        *hi = C.sw_s[k] > *hi ? C.sw_s[k] : *hi;
        if (C.sw_d[k] >= SW_WALL * C.sw_d[b]) {
            *wl |= C.sw_s[k] < C.sw_s[b];
            *wr |= C.sw_s[k] > C.sw_s[b];
        }
    }
}

// ---------------------------------------------------------------- cal polar
enum { P_B_ON, P_B_MEAS, P_B_OFF, P_S_ON, P_S_MEAS, P_S_OFF, P_D_ON, P_D_SWEEP, P_D_AFTER, P_D_OFF };

static float stair_lvl(int i) {   // window i: even the reference at full, odd step (i - 1) / 2
    return (i & 1) ? (float)((i - 1) / 2) / (float)(CAL_PD_N - 1) : 1.0f;
}

// The stage's characteristic from the staircase; false (failed) if it makes no sense.
static bool stair_eval(void) {
    const int n = CAL_PD_N;
    float rph[CAL_PD_N], rmag[CAL_PD_N];
    float vmin = 1e9f, vmax = 0.0f, mmin = 1e9f, mmax = 0.0f;
    for (int k = 0; k < n; k++) {
        rph[k] = atan2f(C.rf_m[k].im, C.rf_m[k].re);
        if (k)
            rph[k] = rph[k - 1] + wrapf_(rph[k] - rph[k - 1]);
        rmag[k] = cabsf_(C.rf_m[k]);
        mmin = rmag[k] < mmin ? rmag[k] : mmin;
        mmax = rmag[k] > mmax ? rmag[k] : mmax;
        vmin = C.rf_vtop[k] < vmin ? C.rf_vtop[k] : vmin;
        vmax = C.rf_vtop[k] > vmax ? C.rf_vtop[k] : vmax;
    }
    C.ref_dbfs = 20.0f * log10f(mmax > 1e-12f ? mmax : 1e-12f);
    if (C.ref_dbfs < -75.0f) {
        fail("nothing of the carrier at the tap (%.0f dBFS): K901, the tap, or the stage?", C.ref_dbfs);
        return false;
    }
    if (mmin < 0.89f * mmax) {
        fail("the carrier's level at the tap drifted by %.1f dB", 20.0f * log10f(mmax / (mmin > 1e-12f ? mmin : 1e-12f)));
        return false;
    }
    if (!(vmin > 0.05f) || vmax > 1.02f * vmin) {
        fail("the supply at full changed during the steps (the protection?)");
        return false;
    }
    C.vtop = 0.5f * (vmin + vmax);
    // what the references' phase does besides a straight line (a frequency between the clocks): small
    double st = 0, sp = 0, stt = 0, stp = 0;
    for (int k = 0; k < n; k++) {
        double t = (double)(C.rf_t[k] - C.rf_t[0]) / CODEC_FS_HZ;
        st += t;
        sp += rph[k];
        stt += t * t;
        stp += t * rph[k];
    }
    double den = n * stt - st * st, b = den > 0 ? (n * stp - st * sp) / den : 0.0, a = (sp - b * st) / n, worst = 0;
    for (int k = 0; k < n; k++) {
        double t = (double)(C.rf_t[k] - C.rf_t[0]) / CODEC_FS_HZ, e = fabs(rph[k] - (a + b * t));
        worst = e > worst ? e : worst;
    }
    if (worst * DEG > 5.0) {
        fail("the carrier's phase at the tap is not steady (%.1f deg off a straight line)", worst * DEG);
        return false;
    }
    // each step against the references around it
    for (int k = 0; k < n - 1; k++) {
        double span = (double)(int32_t)(C.rf_t[k + 1] - C.rf_t[k]);
        float f = span > 0 ? (float)((double)(int32_t)(C.st_t[k] - C.rf_t[k]) / span) : 0.5f;
        float p = rph[k] + f * (rph[k + 1] - rph[k]), m = rmag[k] + f * (rmag[k + 1] - rmag[k]);
        float s = sinf(-p), c = cosf(-p);
        cpx z = {(C.st_m[k].re * c - C.st_m[k].im * s) / m, (C.st_m[k].re * s + C.st_m[k].im * c) / m};
        C.mag[k] = cabsf_(z) * C.vtop;
        C.ph[k] = atan2f(z.im, z.re);
    }
    C.mag[n - 1] = C.vtop;
    C.ph[n - 1] = 0.0f;
    float worst_deg = 0.0f;
    for (int k = n - 2; k >= 0; k--) {   // unwrapped from the top down; too little to tell: as above
        if (C.mag[k] < 0.003f * C.vtop)
            C.ph[k] = C.ph[k + 1];
        else
            C.ph[k] = C.ph[k + 1] + wrapf_(C.ph[k] - C.ph[k + 1]);
        float deg = fabsf(C.ph[k]) * (float)DEG;
        if (C.mag[k] >= 0.003f * C.vtop && deg > worst_deg)
            worst_deg = deg;
    }
    C.ft_db = 20.0f * log10f(C.mag[0] > 1e-6f ? C.mag[0] : 1e-6f);   // V = 0: the feedthrough, of the rated power
    // the stage's own phase over the supply: each step less the feedthrough, against the top less it
    cpx z0 = {C.mag[0] * cosf(C.ph[0]), C.mag[0] * sinf(C.ph[0])}, zt = {C.vtop - z0.re, -z0.im};
    float pt = atan2f(zt.im, zt.re);
    C.ampm_deg = 0.0f;
    for (int k = 1; k < n - 1; k++) {
        cpx d = {C.mag[k] * cosf(C.ph[k]) - z0.re, C.mag[k] * sinf(C.ph[k]) - z0.im};
        if (cabsf_(d) < 0.05f * C.vtop)
            continue;
        float deg = fabsf(wrapf_(atan2f(d.im, d.re) - pt)) * (float)DEG;
        C.ampm_deg = deg > C.ampm_deg ? deg : C.ampm_deg;
    }
    for (int k = n / 4 + 1; k < n; k++)
        if (C.mag[k] <= C.mag[k - 1]) {
            fail("the output does not rise with V_ENV (step %d of %d): the stage, or the envelope?", k, n - 1);
            return false;
        }
    if (worst_deg > 120.0f || C.ampm_deg > 90.0f) {
        fail("the phase moves %.0f deg over the supply: more than a stage does", worst_deg);
        return false;
    }
    return true;
}

static void run_polar(void) {
    tapm_win w;
    switch (C.step) {
    case P_B_ON:
        C.what = "two-tone, before";
        if (!tx_up(true, true))
            return;
        if (C.v.bank != C.bank) {
            fail("the transmitter is on another bank than the dial");
            return;
        }
        tt_begin();
        C.si_old = C.v.si_lat;
        next(P_B_MEAS);
        return;
    case P_B_MEAS:
        if (!tx_still_on() || !window(SAMPLES(SETTLE_MS), SAMPLES(TT_MS), &w))
            return;
        tt_add(&w);
        if (C.nacc < 2)
            return;
        tt_eval(&C.before);
        if (C.before.peak >= 0.9f) {
            fail("the tap overloads the receiver (peak %.2f)", C.before.peak);
            return;
        }
        if (C.before.tone_dbfs < -75.0f) {
            fail("nothing of the two-tone at the tap (%.0f dBFS): K901, the tap, or the stage?", C.before.tone_dbfs);
            return;
        }
        C.percent = 10;
        next(P_B_OFF);
        return;
    case P_B_OFF:
        if (!tx_down())
            return;
        next(P_S_ON);
        return;
    case P_S_ON: {
        C.what = "the stage's characteristic";
        if (!tx_up(false, false))
            return;
        double f = tap_carrier_hz();
        C.fc = f;
        tapm_start(&g_tapm, &f, 1, CODEC_FS_HZ);
        C.i = 0;
        tx_cal_set(stair_lvl(0), -1);
        next(P_S_MEAS);
        return;
    }
    case P_S_MEAS: {
        if (!tx_still_on() || !window(SAMPLES(SETTLE_MS), SAMPLES(STAIR_MS), &w))
            return;
        cpx z = {w.re[0], w.im[0]};
        uint32_t t = w.t0 + SAMPLES(STAIR_MS) / 2u;
        if (C.i & 1) {
            C.st_m[(C.i - 1) / 2] = z;
            C.st_t[(C.i - 1) / 2] = t;
        } else {
            if (w.peak >= 0.9f) {
                fail("the tap overloads the receiver (peak %.2f)", w.peak);
                return;
            }
            C.rf_m[C.i / 2] = z;
            C.rf_t[C.i / 2] = t;
            C.rf_vtop[C.i / 2] = C.v.vtop;
        }
        C.i++;
        C.percent = 10 + 40 * C.i / (2 * CAL_PD_N - 1);
        if (C.i < 2 * CAL_PD_N - 1) {
            tx_cal_set(stair_lvl(C.i), -1);
            return;
        }
        next(P_S_OFF);
        return;
    }
    case P_S_OFF: {
        if (!tx_down() || !stair_eval())
            return;
        osw_cal *c = &g_app.cal;   // the new characteristic now, the old one kept aside
        int b = C.bank;
        C.old_valid = c->pd_valid[b];
        C.old_si = c->si_lat[b];
        C.old_vtop = c->pd_vtop[b];
        memcpy(C.old_mag, c->pd_mag[b], sizeof C.old_mag);
        memcpy(C.old_ph, c->pd_ph[b], sizeof C.old_ph);
        C.backup = true;
        c->pd_vtop[b] = C.vtop;
        memcpy(c->pd_mag[b], C.mag, sizeof C.mag);
        memcpy(c->pd_ph[b], C.ph, sizeof C.ph);
        c->pd_valid[b] = 1;
        next(P_D_ON);
        return;
    }
    case P_D_ON:
        C.what = "the Si5351's latency";
        if (!tx_up(true, true))
            return;
        tt_begin();
        C.sw_n = 0;
        C.sw_pass = 0;
        sweep_range(C.si_old - SW_SPAN, C.si_old + SW_SPAN, SW_STEP);
        if (!C.sw_len) {
            fail("the latency %d is out of its range", C.si_old);
            return;
        }
        tx_cal_set(1.0f, C.sw_list[0]);
        next(P_D_SWEEP);
        return;
    case P_D_SWEEP: {
        if (!tx_still_on() || !window(SAMPLES(SETTLE_MS), SAMPLES(TT_MS), &w))
            return;
        memset(C.acc, 0, sizeof C.acc);
        C.nacc = 0;
        tt_add(&w);
        tt_meas m;
        tt_eval(&m);
        C.sw_s[C.sw_n] = C.sw_list[C.sw_i];
        C.sw_d[C.sw_n] = m.d;
        C.sw_n++;
        int pc = 55 + 35 * C.sw_n / (2 * SW_SPAN / SW_STEP + 2 * FN_SPAN / FN_STEP + 2);
        C.percent = pc < 90 ? pc : 90;
        if (++C.sw_i < C.sw_len) {
            tx_cal_set(1.0f, C.sw_list[C.sw_i]);
            return;
        }
        C.sw_len = 0;
        if (C.sw_pass < SW_EXT) {   // a side without its wall: further out on it
            int lo, hi;
            bool wl, wr;
            sweep_walls(&lo, &hi, &wl, &wr);
            C.sw_pass++;
            if (!wl && lo > SI_MIN)
                sweep_range(lo - SW_MORE * SW_STEP, lo - SW_STEP, SW_STEP);
            if (!C.sw_len && !wr && hi < SI_MAX)
                sweep_range(hi + SW_STEP, hi + SW_MORE * SW_STEP, SW_STEP);
        }
        if (!C.sw_len && C.sw_pass <= SW_EXT) {   // then finer around the parabola's centre
            C.sw_pass = SW_EXT + 1;
            C.sw_c = fit_delay(C.sw_s, C.sw_d, C.sw_n, FIT_K);
            sweep_range(C.sw_c - FN_SPAN, C.sw_c + FN_SPAN, FN_STEP);
        }
        if (C.sw_len > 0) {
            tx_cal_set(1.0f, C.sw_list[0]);
            return;
        }
        int s0 = fit_delay(C.sw_s, C.sw_d, C.sw_n, FIT_K);
        if (s0 < SI_MIN || s0 > SI_MAX) {
            fail("no minimum of the distortion over the latency");
            return;
        }
        C.si_new = s0;
        tx_cal_set(1.0f, s0);
        memset(C.acc, 0, sizeof C.acc);
        C.nacc = 0;
        C.acc_pk = 0.0f;
        next(P_D_AFTER);
        return;
    }
    case P_D_AFTER:
        C.what = "two-tone, after";
        if (!tx_still_on() || !window(SAMPLES(SETTLE_MS), SAMPLES(TT_MS), &w))
            return;
        tt_add(&w);
        if (C.nacc < 2)
            return;
        tt_eval(&C.after);
        C.percent = 95;
        next(P_D_OFF);
        return;
    case P_D_OFF:
        if (!tx_down())
            return;
        if (C.after.d > 1.26f * C.before.d) {
            fail("not better than before (IMD3 %.1f dBc, before %.1f): the old calibration stays", C.after.imd3_dbc,
                 C.before.imd3_dbc);
            return;
        }
        g_app.cal.si_lat[C.bank] = (int16_t)C.si_new;
        C.backup = false;
        finish();
        return;
    }
}

// ---------------------------------------------------------------- cal freq
enum { F_A, F_B, F_C };

// The peak of a row of bins in dB, between them from a parabola [in bins from the first].
static bool peak_of(const float *db, int n, double *at, float *level) {
    int b = 0;
    for (int i = 1; i < n; i++)
        if (db[i] > db[b])
            b = i;
    float sum = 0.0f;
    for (int i = 0; i < n; i++)
        sum += db[i];
    if (n < 3 || db[b] < sum / (float)n + 15.0f)   // noise alone: once in a million
        return false;
    double d = 0.0;
    if (b > 0 && b < n - 1) {
        float l = db[b - 1], r = db[b + 1], c = l - 2.0f * db[b] + r;
        d = c < 0.0f ? 0.5 * (l - r) / c : 0.0;
        d = d > 0.5 ? 0.5 : d < -0.5 ? -0.5 : d;
    }
    *at = b + d;
    *level = db[b];
    return true;
}

static void fq_group(int g) {   // the search's window g: up to TAPM_BINS bins
    double f[TAPM_BINS];
    int k = 0;
    for (; k < TAPM_BINS && g * TAPM_BINS + k < C.sa_n; k++)
        f[k] = C.sa_f0 + (g * TAPM_BINS + k) * C.sa_step;
    tapm_start(&g_tapm, f, k, CODEC_FS_HZ);
}

static void run_freq(void) {
    tapm_win w;
    if (tx_active()) {
        fail("transmitting: cal freq listens");
        return;
    }
    if (app_rx_lo_hz() != C.lo) {
        fail("the receive LO moved");
        return;
    }
    switch (C.step) {
    case F_A: {
        C.what = "search";
        if (!C.armed && C.sub == 0) {
            fq_group(C.sa_i);
            C.sub = 1;
        }
        if (!window(SAMPLES(5), SAMPLES(FQ_WIN_A), &w))
            return;
        int k0 = C.sa_i * TAPM_BINS;
        for (int k = 0; k < TAPM_BINS && k0 + k < C.sa_n; k++)
            C.sa_db[k0 + k] = tapm_dbfs(&w, k);
        C.sub = 0;
        C.sa_i++;
        C.percent = 15 * C.sa_i * TAPM_BINS / C.sa_n;
        if (C.sa_i * TAPM_BINS < C.sa_n)
            return;
        double at;
        float lvl;
        if (!peak_of(C.sa_db, C.sa_n, &at, &lvl)) {
            fail("no carrier within %.0f Hz of %.0f Hz", 0.5 * C.sa_n * C.sa_step, C.f_car);
            return;
        }
        C.fa = C.sa_f0 + at * C.sa_step;
        C.sa_f0 = C.fa - FQ_STEP_B * (TAPM_BINS - 1) / 2.0;
        C.sa_step = FQ_STEP_B;
        C.sa_n = TAPM_BINS;
        C.sa_i = 0;
        next(F_B);
        return;
    }
    case F_B: {
        C.what = "closer";
        if (!C.armed && C.sub == 0) {
            fq_group(0);
            C.sub = 1;
        }
        if (!window(SAMPLES(5), SAMPLES(FQ_WIN_B), &w))
            return;
        for (int k = 0; k < TAPM_BINS; k++)
            C.sa_db[k] = tapm_dbfs(&w, k);
        double at;
        float lvl;
        if (!peak_of(C.sa_db, TAPM_BINS, &at, &lvl)) {
            fail("the carrier faded");
            return;
        }
        C.fb = C.sa_f0 + at * FQ_STEP_B;
        C.level_dbfs = lvl;
        if (w.peak >= 0.9f) {
            fail("the ADC is overloaded");
            return;
        }
        tapm_start(&g_tapm, &C.fb, 1, CODEC_FS_HZ);
        C.i = 0;
        C.percent = 25;
        next(F_C);
        return;
    }
    case F_C: {
        C.what = "phase";
        if (!window(0, SAMPLES(FQ_WIN_C), &w))
            return;
        C.c_t[C.i] = w.t0 + SAMPLES(FQ_WIN_C) / 2u;
        C.c_ph[C.i] = tapm_phase(&w, 0);
        if (C.i)
            C.c_ph[C.i] = C.c_ph[C.i - 1] + wrapf_(C.c_ph[C.i] - C.c_ph[C.i - 1]);
        C.i++;
        C.percent = 25 + 70 * C.i / FQ_NC;
        if (C.i < FQ_NC)
            return;
        double st = 0, sp = 0, stt = 0, stp = 0;
        for (int k = 0; k < FQ_NC; k++) {
            double t = (double)(int32_t)(C.c_t[k] - C.c_t[0]) / CODEC_FS_HZ;
            st += t;
            sp += C.c_ph[k];
            stt += t * t;
            stp += t * C.c_ph[k];
        }
        double den = FQ_NC * stt - st * st, b = den > 0 ? (FQ_NC * stp - st * sp) / den : 0.0;
        double a = (sp - b * st) / FQ_NC, r2 = 0;
        for (int k = 0; k < FQ_NC; k++) {
            double t = (double)(int32_t)(C.c_t[k] - C.c_t[0]) / CODEC_FS_HZ, e = C.c_ph[k] - (a + b * t);
            r2 += e * e;
        }
        C.resid_deg = sqrt(r2 / FQ_NC) * DEG;
        double fm = C.fb + b / (2.0 * PI_D);   // the carrier's frequency in the receiver [Hz from the LO]
        double lo = (double)app_rx_lo_hz();
        double eps = (C.off - fm) / lo;        // the LO runs this much fast
        C.f_meas = (double)C.f_car + (fm - C.off);
        C.ppb_old = g_app.cal.xtal_ppb;
        C.ppb_new = ((1.0 + eps) * (1.0 + C.ppb_old * 1e-9) - 1.0) * 1e9;
        if (C.resid_deg > 25.0) {
            fail("the carrier's phase wanders (%.0f deg rms): fading, or a modulated carrier?", C.resid_deg);
            return;
        }
        if (fabs(C.ppb_new) > 100000.0) {
            fail("more than 100 ppm: the frequency of the carrier?");
            return;
        }
        if (C.apply) {
            g_app.cal.xtal_ppb = (int32_t)llround(C.ppb_new);
            if (!app_set_xtal()) {
                fail("the synthesizer did not take it");
                return;
            }
        }
        finish();
        return;
    }
    }
}

// ---------------------------------------------------------------- the meters
static bool ads_fresh(int ch) {   // a new conversion of an ADS1115 channel since the last look
    uint32_t t = g_app.hk.t_ads[ch];
    if (t == C.t_ads)
        return false;
    C.t_ads = t;
    return true;
}

static void meas_begin(kind_t k, float given) {
    C.meas = k;
    C.meas_run = true;
    C.meas_ok = false;
    C.given = given;
    C.old = C.result = 0.0f;
    C.s1 = C.s2 = 0.0;
    C.ns = 0;
    C.t_m0 = 0;
    C.t_ads = g_app.hk.t_ads[k == K_VENV ? ADS_CH_VENV : k == K_VIN ? ADS_CH_VIN : ADS_CH_IPA];
}

// The mean of a meter over AVG_MS, and the calibration from it. In cal hold the carrier stays on after it.
static void run_meter(void) {
    uint32_t now = hal_ms();
    tx_cal_view v;
    tx_cal_get(&v);
    bool tx = C.meas == K_PWR || C.meas == K_VENV;
    if (tx && !v.on) {
        fail("no carrier on: cal hold first (or tune)");
        return;
    }
    if (C.meas == K_IPA && v.state != TXS_RX) {
        fail("receive only");
        return;
    }
    C.what = "measuring";
    if (C.t_m0 == 0)
        C.t_m0 = now;
    switch (C.meas) {
    case K_PWR: C.s1 += v.fwd_w; C.ns++; break;
    case K_VENV:
        if (ads_fresh(ADS_CH_VENV)) {
            C.s1 += g_app.hk.venv;
            C.s2 += C.given > 0.0f ? C.given : v.venv_v;   // the reference: the multimeter, or the command
            C.ns++;
        }
        break;
    case K_VIN:
        if (ads_fresh(ADS_CH_VIN)) {
            C.s1 += g_app.hk.ads_v[ADS_CH_VIN];
            C.ns++;
        }
        break;
    default:   // K_IPA
        if (ads_fresh(ADS_CH_IPA)) {
            C.s1 += g_app.hk.ads_v[ADS_CH_IPA];
            C.ns++;
        }
        break;
    }
    if (C.kind != K_HOLD)
        C.percent = (int)(100u * (now - C.t_m0) / AVG_MS);
    if (now - C.t_m0 < AVG_MS)
        return;
    if (C.ns < 3) {
        fail("no readings (the ADS1115?)");
        return;
    }
    double mean = C.s1 / C.ns;
    osw_cal *c = &g_app.cal;
    switch (C.meas) {
    case K_PWR: {
        int b = v.bank;
        if (b < 0 || mean < 0.2) {
            fail("too little forward power to tell (%.2f W)", mean);
            return;
        }
        C.old = c->fwd_gain[b] > 0.05f ? c->fwd_gain[b] : 1.0f;
        float g = C.old * C.given / (float)mean;
        if (g < 0.5f || g > 2.0f) {
            fail("%.2f W read against %.1f W: more than a factor 2 from the design (the wattmeter, the load?)", mean,
                 C.given);
            return;
        }
        c->fwd_gain[b] = g;
        C.result = g;
        C.bank = (osw_bank)b;
        break;
    }
    case K_VENV: {
        double ref = C.s2 / C.ns;
        if (mean < 1.0 || ref < 1.0) {
            fail("V_ENV too low to tell (%.2f V)", mean);
            return;
        }
        C.old = c->venv_gain != 0.0f ? c->venv_gain : 1.0f;
        float g = C.old * (float)(ref / mean);
        if (g < 0.8f || g > 1.25f) {
            fail("%.2f V measured against %.2f V: more than 25 %% off (the divider R704/R705?)", mean, ref);
            return;
        }
        c->venv_gain = g;
        C.result = g;
        C.given = (float)ref;
        break;
    }
    case K_VIN: {   // ADS volts (old gain and offset) back to the raw, then the gain that reads the multimeter
        int ch = ADS_CH_VIN;
        float g0 = c->ads_gain[ch] != 0.0f ? c->ads_gain[ch] : 1.0f, o0 = c->ads_offset[ch];
        double raw = (mean - o0) / g0;
        if (raw < 0.1) {
            fail("no input voltage to tell");
            return;
        }
        float g = (float)((C.given / VIN_PER_V - o0) / raw);
        if (g < 0.9f || g > 1.1f) {
            fail("%.2f V measured against %.2f V: more than 10 %% off (R101/R102?)", (raw * g0 + o0) * VIN_PER_V,
                 C.given);
            return;
        }
        C.old = g0;
        c->ads_gain[ch] = g;
        C.result = g;
        break;
    }
    default: {   // K_IPA: the offset that reads 0 A in receive
        int ch = ADS_CH_IPA;
        float g0 = c->ads_gain[ch] != 0.0f ? c->ads_gain[ch] : 1.0f, o0 = c->ads_offset[ch];
        double raw = (mean - o0) / g0;
        float o = (float)(-raw * g0);
        if (fabsf(o) > 0.12f) {   // at the INA180A1's output: 6 mV at its input, 12 times its own offset
            fail("%.2f A in receive: more than a sensor's offset", -o * g_brd->ipa_a_per_v);
            return;
        }
        C.old = o0;
        c->ads_offset[ch] = o;
        C.result = o;
        break;
    }
    }
    C.meas_run = false;
    C.meas_ok = true;
    if (C.kind == K_HOLD)   // the carrier stays for the next reading
        report();
    else
        finish();
}

// ---------------------------------------------------------------- cal hold, cal smtap, cal iqtap
enum { H_ON, H_HOLD };

static void run_hold(void) {
    if (C.step == H_ON) {
        C.what = "carrier coming on";
        if (!tx_up(false, true))
            return;
        C.hold = true;
        C.t_hold = hal_ms();
        next(H_HOLD);
        return;
    }
    C.what = "carrier on";
    if (!tx_still_on())
        return;
    if (C.meas_run)
        run_meter();
    C.percent = (int)(100u * (hal_ms() - C.t_hold) / HOLD_MS);
    if (hal_ms() - C.t_hold > HOLD_MS)
        finish();
}

enum { M_ON, M_MEAS, M_OFF };

static void run_smtap(void) {
    tapm_win w;
    switch (C.step) {
    case M_ON: {
        C.what = "carrier coming on";
        if (!tx_up(false, false))
            return;
        double f = tap_carrier_hz();
        C.fc = f;
        C.bank = C.v.bank;
        tapm_start(&g_tapm, &f, 1, CODEC_FS_HZ);
        C.s1 = 0.0;
        C.ns = 0;
        next(M_MEAS);
        return;
    }
    case M_MEAS:
        C.what = "measuring";
        if (!tx_still_on())
            return;
        C.s1 += C.v.fwd_w;   // the forward power during the window
        C.ns++;
        if (!window(SAMPLES(50), SAMPLES(200), &w))
            return;
        C.level_dbfs = tapm_dbfs(&w, 0);
        C.sm_fwd = (float)(C.s1 / (C.ns > 0 ? C.ns : 1));
        if (w.peak >= 0.9f) {
            fail("the tap overloads the receiver: less power (w=)");
            return;
        }
        next(M_OFF);
        return;
    default: {
        if (!tx_down())
            return;
        if (C.sm_fwd < 0.2f) {
            fail("too little forward power to tell (%.2f W)", C.sm_fwd);
            return;
        }
        C.sm_dbm = 10.0f * log10f(C.sm_fwd * 1000.0f) - g_brd->tap_db[C.bank];   // at the receiver's input
        // referred to the middle of the band, as rx smcal (in the band the filters' extra loss is under 0.25 dB); C.fc
        // is the carrier's distance from the receive LO, the band's frequency is the transmit dial's
        float fs = C.sm_dbm - C.level_dbfs - bands_rx_extra_db((osw_bank)C.bank, radio_tx_hz(&g_app.radio)),
              off = fs - rx_design_dbm_fs(C.bank) - g_app.cal.smeter_offset_db;
        if (fabsf(off) > 30.0f) {
            fail("more than 30 dB from the design (%.1f dB): the tap, or the receiver?", off);
            return;
        }
        C.sm_new = off;
        g_app.cal.smeter_db[C.bank] = off;
        g_app.cal.rx_cal[C.bank] |= CAL_RX_SM;
        finish();
        return;
    }
    }
}

static void run_iqtap(void) {
    switch (C.step) {
    case M_ON:
        C.what = "carrier coming on";
        if (!tx_up(false, false))
            return;
        C.bank = C.v.bank;
        if (!rx_iqcal_start((uint32_t)llround(g_app.synth.tx.f_hz))) {
            fail("the own carrier is not %d-%d kHz from the receive LO", RX_IQC_MIN_HZ / 1000, RX_IQC_MAX_HZ / 1000);
            return;
        }
        C.t_sub = hal_ms();
        next(M_MEAS);
        return;
    case M_MEAS:
        C.what = "measuring";
        if (!tx_still_on())
            return;
        if (rx_iqcal_state() == RX_IQC_RUN) {
            if (hal_ms() - C.t_sub > 3000u)
                fail("no samples in 3 s (%s)", app_no_samples());
            return;
        }
        if (!rx_iqcal_result(&C.iq)) {
            g_rx.iqc_state = RX_IQC_IDLE;
            fail("the receive LO moved");
            return;
        }
        g_rx.iqc_state = RX_IQC_IDLE;
        next(M_OFF);
        return;
    default: {
        if (!tx_down())
            return;
        const iqcal_result *r = &C.iq;
        const char *why = r->peak >= 0.9f            ? "the tap overloads the receiver: less power (w=)"
                          : r->level_dbfs < -90.0f   ? "the carrier at the tap is too weak"
                          : r->scatter_db > -35.0f   ? "the carrier at the tap is not steady"
                          : r->gain < 0.8f || r->gain > 1.25f || fabsf(r->phase_deg) > 10.0f
                              ? "out of range: I and Q swapped (codec swap)?"
                                                     : NULL;
        if (why) {
            fail("%s", why);
            return;
        }
        g_app.cal.rx_iq_gain[C.bank] = r->gain;
        g_app.cal.rx_iq_phase[C.bank] = r->phase_deg;
        g_app.cal.rx_cal[C.bank] |= CAL_RX_IQ;
        finish();
        return;
    }
    }
}

// ---------------------------------------------------------------- cal sweep
enum { W_ON, W_SETTLE, W_MEAS, W_OFF };

static void run_sweep(void) {
    switch (C.step) {
    case W_ON:
        C.what = "carrier coming on";
        radio_set_vfo(&g_app.radio, g_app.radio.cur, C.sp_f[C.sp_i]);
        if (!tx_up(false, false))
            return;
        C.t_sub = hal_ms();
        next(W_SETTLE);
        return;
    case W_SETTLE:
        if (!tx_still_on())
            return;
        if (hal_ms() - C.t_sub < 150u)   // the stage's current and the ADS1115 settle
            return;
        C.a_fwd = C.a_vin = C.a_ipa = C.a_venv = C.a_vm = C.a_swr = 0.0;
        C.a_n = 0;
        C.t_sub = hal_ms();
        C.t_ads = g_app.hk.t_ads[ADS_CH_IPA];
        next(W_MEAS);
        return;
    case W_MEAS:
        C.what = "measuring";
        if (!tx_still_on())
            return;
        if (ads_fresh(ADS_CH_IPA)) {
            tx_meter m;
            tx_meter_get(&m);
            C.a_fwd += C.v.fwd_w;
            C.a_vin += C.v.vin;
            C.a_ipa += C.v.ipa;
            C.a_venv += C.v.venv_v;
            C.a_vm += C.v.venv;
            C.a_swr += m.swr;
            C.a_n++;
        }
        if (hal_ms() - C.t_sub < 200u)
            return;
        next(W_OFF);
        return;
    default: {
        if (!tx_down())
            return;
        int i = C.sp_i;
        double n = C.a_n > 0 ? C.a_n : 1;
        float p = (float)(C.a_fwd / n), ipa = (float)(C.a_ipa / n), vm = (float)(C.a_vm / n);
        float venv = (float)(C.a_venv / n), v = venv / paheat_venv_rated(C.bank, C.sp_f[i] * 1e-6f);
        float pexp = board_rated_w() * v * v;   // as the design: the rated power at its V_ENV
        float vdc = vm > 0.5f ? vm : venv;      // the stage's supply: measured, or as commanded
        C.sp_w[i] = p;
        C.sp_eta[i] = vdc * ipa > 0.05f ? 100.0f * p / (vdc * ipa) : 0.0f;   // the stage's: RF over its DC input
        C.sp_db[i] = p > 0.01f && pexp > 0.01f ? 10.0f * log10f(p / pexp) : -99.0f;
        C.sp_swr[i] = (float)(C.a_swr / n);
        C.sp_venv[i] = venv;
        C.sp_i++;
        C.percent = 100 * C.sp_i / C.sp_n;
        if (C.sp_i < C.sp_n) {
            next(W_ON);
            return;
        }
        finish();
        return;
    }
    }
}

// ---------------------------------------------------------------- cal stage
// The first power on a stage, as it is soldered. V_ENV stays below 2 V, where neither a short nor an open joint breaks
// anything and the heat sink may still be missing: first 0.3 V, where a short draws amperes instead of a tenth of one,
// then 1.9 V, where the forward power can be read. The current counts from the sensor's reading at rest.
enum { Z_REST, Z_ON, Z_LOW, Z_MEAS, Z_OFF };

static void stage_short(float i, float v) {
    fail("a short: %.1f A at %.1f V. Look for a bridge at the transistor, from drain to source", (double)i, (double)v);
}

static bool stage_on(void) {
    tx_cal_get(&C.v);
    if (C.v.on)
        return true;
    txg_reason r = last_reason();
    if (r == TXR_IPA_HIGH)
        stage_short(C.v.ipa - C.z_rest, C.v.venv_v);
    else
        fail("the transmitter went off: %s", txg_reason_text(r));
    return false;
}

static void run_stage(void) {
    switch (C.step) {
    case Z_REST:
        C.what = "the current at rest";
        if (ads_fresh(ADS_CH_IPA)) {
            C.a_ipa += g_app.hk.ipa;
            C.a_n++;
        }
        if (hal_ms() - C.t_begin < 100u)
            return;
        if (C.a_n < 3) {
            fail("no readings (the ADS1115?)");
            return;
        }
        C.z_rest = (float)(C.a_ipa / C.a_n);
        C.percent = 20;
        next(Z_ON);
        return;
    case Z_ON: {
        C.what = "0.3 V at the stage";
        bool first = C.sub == 0;
        if (!tx_up(false, false)) {
            if (first && C.state == TXCAL_RUN && !C.ending)
                tx_cal_set(STAGE_LOW, -1);   // the relays have yet to switch: long before the envelope
            return;
        }
        C.z_ix = C.w / (STAGE_ETA * STAGE_V);
        C.a_n = 0;
        C.z_n = 0;
        C.t_sub = hal_ms();
        C.percent = 40;
        next(Z_LOW);
        return;
    }
    case Z_LOW:
        if (!stage_on())
            return;
        if (ads_fresh(ADS_CH_IPA)) {
            float i = C.v.ipa - C.z_rest;
            C.a_n++;
            C.z_n = i > STAGE_SHORT * STAGE_LOW * C.z_ix + 0.1f ? C.z_n + 1 : 0;
            if (C.z_n >= 2) {
                stage_short(i, C.v.venv_v);
                return;
            }
        }
        if (hal_ms() - C.t_sub < 100u || C.a_n < 4)
            return;
        tx_cal_set(1.0f, -1);
        C.a_fwd = C.a_ipa = C.a_venv = C.a_vm = C.a_swr = 0.0;
        C.a_n = 0;
        C.t_sub = hal_ms();
        C.percent = 60;
        next(Z_MEAS);
        return;
    case Z_MEAS:
        C.what = "1.9 V at the stage";
        if (!stage_on())
            return;
        if (ads_fresh(ADS_CH_IPA) && hal_ms() - C.t_sub >= 100u) {   // the current and the detectors have settled
            tx_meter m;
            tx_meter_get(&m);
            C.a_fwd += C.v.fwd_w;
            C.a_ipa += C.v.ipa;
            C.a_venv += C.v.venv_v;
            C.a_vm += C.v.venv;
            C.a_swr += m.swr;
            C.a_n++;
        }
        if (hal_ms() - C.t_sub < 300u)
            return;
        next(Z_OFF);
        return;
    default: {
        if (!tx_down())
            return;
        double n = C.a_n > 0 ? C.a_n : 1;
        float vm = (float)(C.a_vm / n), vr = paheat_venv_rated(C.bank, C.v.f_hz * 1e-6f);
        C.z_v = vm > 0.5f ? vm : (float)(C.a_venv / n);
        C.z_i = (float)(C.a_ipa / n) - C.z_rest;
        C.z_w = (float)(C.a_fwd / n);
        C.z_swr = (float)(C.a_swr / n);
        C.z_wx = board_rated_w() * (C.z_v / vr) * (C.z_v / vr);
        C.z_ix = C.z_wx / (STAGE_ETA * C.z_v);
        float eta = C.z_i > 0.0f ? C.z_w / (C.z_v * C.z_i) : 0.0f;
        if (C.z_w < 0.2f * C.z_wx && C.z_i < 0.3f * C.z_ix)
            fail("the transistor does not switch: an open joint (gate, drain, source), or its driver");
        else if (C.z_w < 0.2f * C.z_wx)
            fail("%.2f A, but no power: the network, its relay or the low-pass filter", (double)C.z_i);
        else if (C.z_swr > 2.0f)
            fail("SWR %.1f: is the dummy load at the antenna jack?", (double)C.z_swr);
        else {
            bool good = C.z_w > 0.6f * C.z_wx && C.z_w < 1.6f * C.z_wx && eta > 0.6f;
            C.z_ok = good ? "works as designed"
                          : "works, but not as designed: check the values of the network, then cal sweep";
            finish();
        }
        return;
    }
    }
}

// ---------------------------------------------------------------- the poll
void txcal_init(void) {
    memset(&C, 0, sizeof C);
}

void txcal_poll(void) {
    if (C.ending) {
        tx_cal_view v;
        tx_cal_get(&v);
        if ((v.state == TXS_RX && tx_bus_free()) || hal_ms() - C.t_end > TX_OFF_MS)
            end_now();
        return;
    }
    if (C.state != TXCAL_RUN)
        return;
    heartbeat();   // the routine is the host of its test transmissions
    switch (C.kind) {
    case K_POLAR: run_polar(); break;
    case K_FREQ: run_freq(); break;
    case K_HOLD: run_hold(); break;
    case K_PWR:
    case K_VENV:
    case K_VIN:
    case K_IPA: run_meter(); break;
    case K_SMTAP: run_smtap(); break;
    case K_IQTAP: run_iqtap(); break;
    case K_SWEEP: run_sweep(); break;
    case K_STAGE: run_stage(); break;
    default: finish(); break;
    }
}

void txcal_get(txcal_view *v) {
    v->state = C.state;
    v->name = k_name[C.kind];
    v->step = C.what ? C.what : "";
    v->percent = C.percent;
    v->why = C.why;
    v->hold = C.hold;
}

void txcal_stop(void) {
    if (C.state != TXCAL_RUN)
        return;
    if (C.kind == K_HOLD && !C.meas_run)   // the hold's normal end
        finish();
    else
        fail("stopped");
}

// ---------------------------------------------------------------- the screens' way in
static void sink_none(void *ctx, const char *s, size_t n) {
    (void)ctx;
    (void)s;
    (void)n;
}

const char *txcal_start(const char *name, double f_hz) {
    static out_t o;
    static char why[OUT_ERR_MAX];
    char nm[8], fa[24], ap[] = "apply";
    snprintf(nm, sizeof nm, "%s", name);
    char *argv[3] = {nm, fa, ap};
    bool tx = strcmp(name, "freq") != 0, was;
    out_init(&o, sink_none, NULL, true);
    out_begin(&o, "cal");
    hal_lock();
    was = g_app.txg.armed;
    if (tx)
        txg_arm(&g_app.txg, true);
    hal_unlock();
    int rc = 1;
    if (!strcmp(name, "polar")) {
        rc = txcal_cmd_polar(&o, 1, argv);
    } else if (!strcmp(name, "iqtap")) {
        rc = txcal_cmd_iqtap(&o, 1, argv);
    } else if (!strcmp(name, "smtap")) {
        rc = txcal_cmd_smtap(&o, 1, argv);
    } else if (!tx) {
        snprintf(fa, sizeof fa, "%.0f", f_hz);
        rc = txcal_cmd_freq(&o, 3, argv);
    } else {
        out_errorf(&o, "no such routine");
    }
    snprintf(why, sizeof why, "%s", o.err[0] ? o.err : "refused");
    out_end(&o, 0);   // into nothing
    if (rc) {
        if (tx && !was) {
            hal_lock();
            txg_arm(&g_app.txg, false);
            hal_unlock();
        }
        return why;
    }
    C.screen_arm = tx && !was;
    return NULL;
}

// ---------------------------------------------------------------- console
static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: %s", u);
    return -1;
}

static bool busy(out_t *o) {
    if (C.state == TXCAL_RUN) {
        out_errorf(o, "cal %s runs (cal status, cal stop)", k_name[C.kind]);
        return true;
    }
    return false;
}

static bool in_rx(out_t *o) {
    if (tx_active()) {
        out_errorf(o, "not while transmitting");
        return false;
    }
    return true;
}

// The power of a routine that transmits: w=, or def of the rated power (0: the band's), at most the band's. 0, -1 for
// the usage, or 1 after an error.
static int tx_power(out_t *o, int argc, char **argv, float def, float *w) {
    osw_bank b = dial_bank();
    if (b < 0) {
        out_errorf(o, "the dial is not in a transmit band");
        return 1;
    }
    float rated = board_rated_w(), least = W_LEAST * rated * 0.999f;
    double d = def > 0.0f ? def * rated : band_w(b);
    if (arg_kv(argc, argv, "w") && (!arg_double(argc, argv, "w", &d) || d < least || d > rated))
        return -1;
    *w = (float)d < band_w(b) ? (float)d : band_w(b);
    if (*w < least) {
        out_errorf(o, "the band's power limit is %.1f W (set pep..)", band_w(b));
        return 1;
    }
    return 0;
}

static int started(out_t *o) {
    out_str(o, "cal", k_name[C.kind]);
    out_str(o, "state", "running");
    if (C.w > 0.0f)
        out_float(o, "w", C.w, 1);
    out_str(o, "note", "the event cal reports the end; cal status shows the progress");
    return 0;
}

int txcal_cmd_polar(out_t *o, int argc, char **argv) {
    static const char u[] = "cal polar [w=<W>]   (tx arm and a dummy load first)";
    float w;
    if (busy(o) || !in_rx(o))
        return 1;
    int e = tx_power(o, argc, argv, 0.0f, &w);
    if (e)
        return e < 0 ? usage(o, u) : 1;
    osw_bank b = dial_bank();
    begin(K_POLAR, w);
    C.bank = b;
    next(P_B_ON);
    return started(o);
}

int txcal_cmd_freq(out_t *o, int argc, char **argv) {
    static const char u[] = "cal freq <carrier Hz> [apply]   (tune near a carrier of known frequency: WWV, CHU, RWM)";
    double f = 0.0;
    for (int i = 1; i < argc; i++)
        if (strcmp(argv[i], "apply") && !parse_freq(argv[i], &f))
            return usage(o, u);
    if (!(f > 1e6 && f < 6e7))
        return usage(o, u);
    if (busy(o) || !in_rx(o))
        return 1;
    uint32_t lo = app_rx_lo_hz();
    double off = f - (double)lo, a = fabs(off);
    if (a < 500.0 || a > 40000.0) {
        out_errorf(o, "the carrier must lie 0.5-40 kHz from the receive LO (%lu Hz): tune near it", (unsigned long)lo);
        return 1;
    }
    double span = f * 40e-6 > 300.0 ? f * 40e-6 : 300.0;   // the crystal within 40 ppm
    int n = (int)(2.0 * span / FQ_STEP_A) + 1;
    n = n > FQ_GROUPS * TAPM_BINS ? FQ_GROUPS * TAPM_BINS : n;
    begin(K_FREQ, 0.0f);
    C.f_car = f;
    C.off = off;
    C.lo = lo;
    C.apply = arg_flag(argc, argv, "apply");
    C.sa_n = n;
    C.sa_step = FQ_STEP_A;
    C.sa_f0 = off - 0.5 * (n - 1) * FQ_STEP_A;
    next(F_A);
    return started(o);
}

int txcal_cmd_hold(out_t *o, int argc, char **argv) {
    float w;
    if (busy(o) || !in_rx(o))
        return 1;
    int e = tx_power(o, argc, argv, TXCAL_W_HOLD, &w);
    if (e)
        return e < 0 ? usage(o, "cal hold [w=<W>]   a carrier for the meters, up to 60 s (tx arm first)") : 1;
    begin(K_HOLD, w);
    C.bank = dial_bank();
    next(H_ON);
    return started(o);
}

// cal pwr and cal venv measure during a carrier: cal hold's (which goes on), or any other.
static int meter(out_t *o, kind_t k, float given) {
    bool held = C.state == TXCAL_RUN && C.kind == K_HOLD && C.hold;
    if (held) {
        if (C.meas_run) {
            out_errorf(o, "cal %s measures (cal status)", k_name[C.meas]);
            return 1;
        }
    } else {
        if (busy(o))
            return 1;
        begin(k, 0.0f);
    }
    meas_begin(k, given);
    return started(o);
}

int txcal_cmd_pwr(out_t *o, int argc, char **argv) {
    double v, rated = board_rated_w();
    if (argc < 2 || !parse_double(argv[1], &v) || v < W_LEAST * rated * 0.999 || v > W_METER * rated)
        return usage(o, "cal pwr <W>   the wattmeter's reading during a carrier (cal hold)");
    return meter(o, K_PWR, (float)v);
}

int txcal_cmd_venv(out_t *o, int argc, char **argv) {
    double v = 0.0;
    if (argc >= 2 && (!parse_double(argv[1], &v) || v < 1.0 || v > 40.0))
        return usage(o, "cal venv [<V>]   V_ENV from a multimeter during a carrier (cal hold); without: the command");
    return meter(o, K_VENV, (float)v);
}

int txcal_cmd_vin(out_t *o, int argc, char **argv) {
    double v;
    if (argc < 2 || !parse_double(argv[1], &v) || v < 5.0 || v > 30.0)
        return usage(o, "cal vin <V>   the input voltage from a multimeter");
    if (busy(o))
        return 1;
    begin(K_VIN, 0.0f);
    meas_begin(K_VIN, (float)v);
    return started(o);
}

int txcal_cmd_ipa(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    if (busy(o) || !in_rx(o))
        return 1;
    begin(K_IPA, 0.0f);
    meas_begin(K_IPA, 0.0f);
    return started(o);
}

int txcal_cmd_smtap(out_t *o, int argc, char **argv) {
    float w;
    if (busy(o) || !in_rx(o))
        return 1;
    int e = tx_power(o, argc, argv, TXCAL_W_SMTAP, &w);
    if (e)
        return e < 0 ? usage(o, "cal smtap [w=<W>]   the S-meter of this band through the tap (tx arm, a dummy load)")
                     : 1;
    begin(K_SMTAP, w);
    next(M_ON);
    return started(o);
}

int txcal_cmd_iqtap(out_t *o, int argc, char **argv) {
    float w;
    if (busy(o) || !in_rx(o))
        return 1;
    int e = tx_power(o, argc, argv, TXCAL_W_IQTAP, &w);
    if (e)
        return e < 0 ? usage(o, "cal iqtap [w=<W>]   the receiver's I/Q on the own carrier (tx arm, a dummy load)") : 1;
    begin(K_IQTAP, w);
    next(M_ON);
    return started(o);
}

int txcal_cmd_sweep(out_t *o, int argc, char **argv) {
    static const char u[] = "cal sweep [w=<W>] [n=<points 3-15>]   power and efficiency across the band (tx arm)";
    float w;
    long n = 7;
    if (busy(o) || !in_rx(o))
        return 1;
    int e = tx_power(o, argc, argv, TXCAL_W_SWEEP, &w);
    if (e)
        return e < 0 ? usage(o, u) : 1;
    if ((arg_kv(argc, argv, "n") && !arg_long(argc, argv, "n", &n)) || n < 3 || n > SWEEP_MAX)
        return usage(o, u);
    int bi = bands_find(g_app.radio.region, radio_tx_hz(&g_app.radio));
    const osw_band *b = bands_get(bi);
    int r = g_app.radio.region >= 1 && g_app.radio.region <= 3 ? g_app.radio.region - 1 : 0;
    begin(K_SWEEP, w);
    C.bank = dial_bank();
    C.dial0 = g_app.radio.vfo[g_app.radio.cur];
    C.sp_n = (int)n;
    uint32_t lo = b->lo_hz[r] + 2000u, hi = b->hi_hz[r] - 3000u;   // the carrier and the two-tone stay inside
    for (int i = 0; i < C.sp_n; i++)
        C.sp_f[i] = lo + (uint32_t)((uint64_t)(hi - lo) * (uint64_t)i / (uint64_t)(C.sp_n - 1));
    next(W_ON);
    return started(o);
}

int txcal_cmd_stage(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    if (busy(o) || !in_rx(o))
        return 1;
    osw_bank b = dial_bank();
    if (b < 0) {
        out_errorf(o, "the dial is not in a transmit band");
        return 1;
    }
    float v = STAGE_V / paheat_venv_rated(b, radio_tx_hz(&g_app.radio) * 1e-6f);
    begin(K_STAGE, board_rated_w() * v * v);
    C.bank = b;
    next(Z_REST);
    return started(o);
}

static void out_tt(out_t *o, const char *key, const tt_meas *m) {
    out_obj(o, key);
    out_float(o, "imd3_dbc", m->imd3_dbc, 1);
    out_float(o, "imd5_dbc", m->imd5_dbc, 1);
    out_float(o, "distortion_db", db10(m->d), 1);
    out_float(o, "carrier_dbc", m->car_dbc, 1);
    out_float(o, "tone_dbfs", m->tone_dbfs, 1);
    out_close(o);
}

static void out_result(out_t *o) {
    static const char *st[] = {"idle", "running", "done", "failed"};
    out_str(o, "cal", k_name[C.kind]);
    out_str(o, "state", st[C.state]);
    if (C.state == TXCAL_RUN) {
        out_str(o, "step", C.what ? C.what : "");
        out_int(o, "percent", C.percent);
    }
    if (C.why[0])
        out_str(o, "why", C.why);
    bool ok = C.state == TXCAL_DONE;
    switch (C.kind) {
    case K_POLAR:
        out_str(o, "bank", bank_name(C.bank));
        if (C.before.tone_dbfs != 0.0f)
            out_tt(o, "before", &C.before);
        if (C.vtop > 0.0f) {
            out_float(o, "vtop", C.vtop, 3);
            out_float(o, "ampm_deg", C.ampm_deg, 1);
            out_float(o, "feedthrough_db", C.ft_db, 1);
            out_arr(o, "mag_db");   // against the ideal stage, c(V) = V
            for (int k = 1; k < CAL_PD_N; k++)
                out_float(o, NULL, 20.0 * log10((double)C.mag[k] / (C.vtop * k / (CAL_PD_N - 1))), 2);
            out_close(o);
            out_arr(o, "ph_deg");
            for (int k = 0; k < CAL_PD_N; k++)
                out_float(o, NULL, C.ph[k] * DEG, 1);
            out_close(o);
        }
        if (C.si_new) {
            out_int(o, "si_lat_before", C.si_old);
            out_int(o, "si_lat", C.si_new);
            out_float(o, "delay_us", (C.si_new - C.si_old) / (12.0 * 0.3846153846), 2);
            out_arr(o, "sweep");
            for (int k = 0; k < C.sw_n; k++) {
                out_arr(o, NULL);
                out_int(o, NULL, C.sw_s[k]);
                out_float(o, NULL, db10(C.sw_d[k]), 1);
                out_close(o);
            }
            out_close(o);
        }
        if (C.after.tone_dbfs != 0.0f)
            out_tt(o, "after", &C.after);
        if (ok)
            out_str(o, "save", "cal save keeps it");
        break;
    case K_FREQ:
        out_float(o, "carrier_hz", C.f_car, 1);
        if (C.fb != 0.0)
            out_float(o, "level_dbfs", C.level_dbfs, 1);
        if (ok) {
            out_float(o, "measured_hz", C.f_meas, 3);
            out_float(o, "error_hz", C.f_meas - C.f_car, 3);
            out_float(o, "phase_rms_deg", C.resid_deg, 1);
            out_int(o, "xtal_ppb_before", (long long)llround(C.ppb_old));
            out_int(o, "xtal_ppb", (long long)llround(C.ppb_new));
            out_bool(o, "applied", C.apply);
            out_str(o, C.apply ? "save" : "apply", C.apply ? "cal save keeps it" : "cal freq <Hz> apply takes it");
        }
        break;
    case K_HOLD:
    case K_PWR:
    case K_VENV:
    case K_VIN:
    case K_IPA:
        if (C.kind == K_HOLD)
            out_bool(o, "carrier", C.hold);
        if (C.meas != K_NONE) {
            static const char *key[] = {"fwd_gain", "venv_gain", "vin_gain", "ipa_offset_v"};
            out_str(o, "measure", k_name[C.meas]);
            out_str(o, "measured", C.meas_run ? "running" : C.meas_ok ? "done" : "no");
            if (C.meas_ok) {
                out_float(o, "reference", C.given, 3);
                out_float(o, "before", C.old, 5);
                out_float(o, key[C.meas - K_PWR], C.result, 5);
                out_str(o, "save", "cal save keeps it");
            }
        }
        break;
    case K_SMTAP:
        if (ok) {
            out_str(o, "bank", bank_name(C.bank));
            out_float(o, "fwd_w", C.sm_fwd, 2);
            out_float(o, "rx_dbm", C.sm_dbm, 1);
            out_float(o, "level_dbfs", C.level_dbfs, 1);
            out_float(o, "smeter_db", C.sm_new, 2);
            out_str(o, "note", "about 1.5 dB: the tap's own tolerance; cal save keeps it");
        }
        break;
    case K_IQTAP:
        if (ok) {
            out_str(o, "bank", bank_name(C.bank));
            out_float(o, "gain", C.iq.gain, 4);
            out_float(o, "phase_deg", C.iq.phase_deg, 3);
            out_float(o, "image_raw_db", C.iq.image_raw_db, 1);
            out_float(o, "image_new_db", C.iq.image_new_db, 1);
            out_str(o, "save", "cal save keeps it");
        }
        break;
    case K_SWEEP:
        out_str(o, "bank", bank_name(C.bank));
        out_arr(o, "f_w_eta_db_swr_venv");
        for (int i = 0; i < C.sp_i; i++) {
            out_arr(o, NULL);
            out_uint(o, NULL, C.sp_f[i]);
            out_float(o, NULL, C.sp_w[i], 2);
            out_float(o, NULL, C.sp_eta[i], 1);
            out_float(o, NULL, C.sp_db[i], 2);
            out_float(o, NULL, C.sp_swr[i], 2);
            out_float(o, NULL, C.sp_venv[i], 2);
            out_close(o);
        }
        out_close(o);
        if (ok) {
            bool low = false;
            for (int i = 0; i < C.sp_n; i++)
                low |= C.sp_db[i] < -2.0f || C.sp_eta[i] < 60.0f;
            out_str(o, "verdict", low ? "low somewhere: check the stage's windings and the low-pass filter"
                                      : "as designed");
        }
        break;
    case K_STAGE:
        out_str(o, "bank", bank_name(C.bank));
        if (C.z_wx > 0.0f) {
            out_float(o, "v_env", C.z_v, 2);
            out_float(o, "a", C.z_i, 3);
            out_float(o, "a_design", C.z_ix, 3);
            out_float(o, "w", C.z_w, 2);
            out_float(o, "w_design", C.z_wx, 2);
            out_float(o, "swr", C.z_swr, 2);
        }
        if (ok)
            out_str(o, "verdict", C.z_ok);
        break;
    default: break;
    }
}

int txcal_cmd_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_result(o);
    return 0;
}

int txcal_cmd_stop(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    bool run = C.state == TXCAL_RUN;
    txcal_stop();
    out_bool(o, "stopped", run);
    return 0;
}
