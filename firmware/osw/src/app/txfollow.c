// The calibration follows the antenna, see txfollow.h.
// SPDX-License-Identifier: MIT
#include "txfollow.h"

#include <math.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "hal.h"
#include "pdtrack.h"
#include "rx.h"
#include "tx.h"
#include "txcal.h"
#include "util.h"

_Static_assert(PDT_N == CAL_PD_N, "the characteristic has as many points as the stored calibration");

#define F_MIN_HZ 5000.0        // the carrier at the tap: this far from the receive LO at least ...
#define F_MAX_HZ 35000.0       // ... and at most (the codec's filter)
#define GIVE_EVERY 3           // stretches from one table for the chain to the next
#define LOST 30                // so many stretches in a row not explained: from the calibration again
#define GRID_UP 1.02f          // the points reach to another supply when the power's is so much above ...
#define GRID_DOWN 0.7f         // ... or below what they reach to
#define PER_REF (5.0f / 6.0f)   // samples of the transmission a sample of the codec: 78.125 kHz over 93.75 kHz

// Who has the record: IDLE and FULL core 0, ARMED and RUN core 1.
enum { F_IDLE = 0, F_ARMED, F_RUN, F_FULL };

#define SHIFT_STEP 8           // the Si5351's latency moves by so many PIO cycles at once at most (the frames' slack),
#define SHIFT_MAX 40           // and so far from the calibration's: 9 us
#define CYC_REF ((float)(SIPIO_PER_PWM * TXD_TK_Z) / (float)TXD_TK_PWM)   // PIO cycles a sample of the transmission

typedef struct {
    bool valid;
    float vtop, mag[PDT_N], ph[PDT_N];
    int shift;                 // the Si5351's latency, against the calibration's [PIO cycles]
} table;

static struct {
    volatile uint8_t st;
    volatile bool fresh;       // core 0 has changed the table of the band that transmits
    table known[OSW_BANK_COUNT];   // what was learnt (under hal_lock)
    uint32_t sum[OSW_BANK_COUNT];  // ... and the calibration that it began with
    pdt_rec rec;
    // core 1
    const txd_t *t;            // the chain
    osw_bank run;              // its band
    bool pd, on;               // the band's calibration counts; this transmission follows
    int si_lat;                // ... and its latency
    uint32_t j0, lag;          // the record's first sample of z; the PWM periods from its air time to the stage
    int k, skip;               // the tap's samples in the record (-1: before the first), and those to leave out
    // of the record: by core 1
    osw_bank rec_bank;
    uint32_t rec_lo;
    // core 0
    pdt_t p;
    osw_bank bank;             // whose characteristic p has
    bool eval;                 // a record is being evaluated
    int since;                 // stretches since the last table for the chain
    int shift;                 // the latency's shift
} F;

static inline void fence(void) {
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
}

// ---------------------------------------------------------------- core 1
static void load(txd_t *t, bool follow) {
    table k;
    k.valid = false;
    if (F.run < 0)
        return;
    if (follow) {
        hal_lock();
        k = F.known[F.run];
        F.fresh = false;
        hal_unlock();
    }
    t->cfg.si_lat = F.si_lat + (k.valid ? k.shift : 0);
    const osw_cal *c = &g_app.cal;
    if (k.valid)
        txd_set_table(t, k.mag, k.ph, PDT_N, k.vtop);
    else if (F.pd)
        txd_set_table(t, c->pd_mag[F.run], c->pd_ph[F.run], CAL_PD_N, c->pd_vtop[F.run]);
    else
        t->pd.on = false;
}

void follow_start(txd_t *t, osw_bank b, bool pd, bool follow) {
    if (F.st == F_RUN)   // of the chain before
        F.st = F_ARMED;
    F.t = t;
    F.run = b;
    F.pd = pd;
    F.on = follow;
    F.si_lat = t->cfg.si_lat;
    load(t, follow);
}

void follow_send(txd_t *t, bool steady) {
    if (!F.on)
        return;
    if (F.fresh)
        load(t, true);
    if (F.st == F_ARMED && steady) {
        F.j0 = txd_record(t, F.rec.ref, PDT_REF);
        F.lag = txd_lag(t);
        F.k = -1;
        F.rec.peak = 0.0f;
        F.rec_bank = F.run;
        F.st = F_RUN;
    } else if (F.st == F_RUN && !steady) {
        txd_record(t, NULL, 0);
        F.st = F_ARMED;
    }
}

static inline int16_t i16(float x) {
    x *= 32767.0f;
    return (int16_t)(x > 32767.0f ? 32767.0f : x < -32767.0f ? -32767.0f : x);
}

void follow_tap(const cpx *iq, int n, uint32_t lo_hz, int behind) {
    if (F.st != F_RUN)
        return;
    int i = 0;
    if (F.k < 0) {   // is the record's part of the tap in this block, and where? In samples of the transmission
        uint32_t now = (hal_tx_pwm_taken() - F.lag) * TXD_TK_PWM - F.j0 * TXD_TK_Z;   // ticks into the record
        float at = (float)(int32_t)now * (1.0f / TXD_TK_Z) - (float)(n - 1 + behind) * PER_REF;
        i = at < PDT_FIRST ? (int)ceilf((PDT_FIRST - at) / PER_REF) : 0;
        if (i >= n)
            return;
        F.rec.at = at + (float)i * PER_REF;
        if (F.rec.at > PDT_FIRST + 1.5f) {   // missed it
            F.st = F_ARMED;
            return;
        }
        F.rec_lo = lo_hz;
        F.k = F.skip = 0;
    }
    for (; i < n; i++) {
        float a = fabsf(iq[i].re), b = fabsf(iq[i].im);
        a = a > b ? a : b;
        F.rec.peak = a > F.rec.peak ? a : F.rec.peak;
        if (F.skip) {
            F.skip--;
            continue;
        }
        F.skip = PDT_TAP_EVERY - 1;
        F.rec.tap[F.k].re = i16(iq[i].re);
        F.rec.tap[F.k].im = i16(iq[i].im);
        if (++F.k == PDT_TAP) {
            fence();   // the record before the state that gives it away
            F.st = F.t->rec_n ? F_ARMED : F_FULL;
            return;
        }
    }
}

// ---------------------------------------------------------------- core 0
static uint32_t cal_sum(osw_bank b) {   // of the band's calibration, to see that it changed
    const osw_cal *c = &g_app.cal;
    uint32_t w[2 * CAL_PD_N + 1], h = 2166136261u;
    memcpy(w, c->pd_mag[b], sizeof c->pd_mag[b]);
    memcpy(w + CAL_PD_N, c->pd_ph[b], sizeof c->pd_ph[b]);
    memcpy(w + 2 * CAL_PD_N, &c->pd_vtop[b], sizeof w[0]);
    for (int i = 0; i < 2 * CAL_PD_N + 1; i++)
        h = (h ^ w[i]) * 16777619u;
    return h ^ c->pd_valid[b];
}

static void put(osw_bank b, const table *k) {   // NULL: nothing learnt
    hal_lock();
    if (k)
        F.known[b] = *k;
    else
        F.known[b].valid = false;
    F.fresh = true;
    hal_unlock();
}

bool follow_ready(osw_bank b) {
    if (b < 0 || !g_app.set.follow)
        return false;
    uint32_t h = cal_sum(b);
    if (h != F.sum[b]) {   // a new calibration: from there
        F.sum[b] = h;
        put(b, NULL);
        if (F.bank == b)
            F.bank = OSW_BANK_NONE;
    }
    txcal_view v;
    txcal_get(&v);
    return v.state != TXCAL_RUN;
}

static void begin(osw_bank b, float vtop) {   // the band's characteristic as it is known
    const osw_cal *c = &g_app.cal;
    F.bank = b;
    F.since = 0;
    F.shift = F.known[b].valid ? F.known[b].shift : 0;
    if (F.known[b].valid)
        pdt_start(&F.p, F.known[b].mag, F.known[b].ph, F.known[b].vtop);
    else if (c->pd_valid[b])
        pdt_start(&F.p, c->pd_mag[b], c->pd_ph[b], c->pd_vtop[b]);
    else
        pdt_start(&F.p, NULL, NULL, vtop);
}

// The own carrier at the tap, from the synthesizer's plan (as txcal.c): CLK2 against CLK0 / 4 [Hz].
static double carrier_hz(void) {
    return g_app.synth.tx.f_hz - 0.25 * g_app.synth.rx.f_hz;
}

static void give(void) {   // what is known now to the chain, or back to the calibration if it is no stage's
    table k = {.valid = true, .vtop = F.p.vtop, .shift = F.shift};
    if (pdt_get(&F.p, k.mag, k.ph)) {
        put(F.bank, &k);
    } else {
        put(F.bank, NULL);
        F.bank = OSW_BANK_NONE;
    }
}

static void evaluated(pdt_result r) {
    F.eval = false;
    F.st = F_IDLE;
    if (r == PDT_DROPPED) {
        if (F.p.bad > LOST) {   // what is known explains nothing any more
            put(F.bank, NULL);
            F.p.bad = 0;
            F.bank = OSW_BANK_NONE;
        }
        return;
    }
    if (++F.since < GIVE_EVERY || F.fresh)
        return;
    F.since = 0;
    float late;
    if (pdt_skew(&F.p, &late)) {   // the supply comes late: so shall the phase
        float d = osw_clampf(late * CYC_REF, -SHIFT_STEP, SHIFT_STEP);
        F.shift = osw_clampi(F.shift - (int)lroundf(d), -SHIFT_MAX, SHIFT_MAX);
    }
    give();
}

void follow_poll(void) {
    if (F.eval && F.bank < 0) {   // forgotten meanwhile, or the calibration is another one: this record is no use
        F.eval = false;
        F.st = F_IDLE;
        return;
    }
    if (F.eval) {
        pdt_result r = pdt_step(&F.p, &F.rec);
        if (r != PDT_BUSY)
            evaluated(r);
        return;
    }
    if (F.st == F_ARMED || F.st == F_RUN)
        return;
    tx_cal_view v;
    tx_cal_get(&v);
    double f = carrier_hz();
    bool on = v.on && v.follow && v.kind == TXD_SSB && v.vtop > 0.05f && fabs(f) > F_MIN_HZ && fabs(f) < F_MAX_HZ;
    fence();
    if (F.st == F_FULL) {
        if (on && F.rec_bank == F.bank && F.bank == v.bank && F.rec_lo == app_rx_lo_hz()) {
            pdt_begin(&F.p, f, CODEC_FS_HZ);
            F.eval = true;
            return;
        }
        F.st = F_IDLE;
    }
    if (!on)
        return;
    if (F.bank != v.bank)
        begin(v.bank, v.vtop);
    if (v.vtop > GRID_UP * F.p.vtop || v.vtop < GRID_DOWN * F.p.vtop) {
        const osw_cal *c = &g_app.cal;
        bool up = v.vtop > F.p.vtop, cal = c->pd_valid[v.bank] != 0;
        pdt_regrid(&F.p, v.vtop, cal ? c->pd_mag[v.bank] : NULL, c->pd_ph[v.bank], c->pd_vtop[v.bank]);
        if (up && F.known[v.bank].valid)
            give();   // learnt at a lower power: above it the calibration's shape, at once
    }
    if (F.bank != v.bank)
        return;
    fence();
    F.st = F_ARMED;
}

void follow_forget(void) {
    for (int b = 0; b < OSW_BANK_COUNT; b++)
        put((osw_bank)b, NULL);
    F.bank = OSW_BANK_NONE;
}

void follow_init(void) {
    memset(&F, 0, sizeof F);
    F.run = F.bank = F.rec_bank = OSW_BANK_NONE;
}

// ---------------------------------------------------------------- the console
// How far the learnt table lies off the calibration's (without one: off the ideal stage), both turned and scaled alike
// at the highest supply that both have.
static void compare(const table *k, osw_bank b, follow_view *v) {
    const osw_cal *c = &g_app.cal;
    bool cal = c->pd_valid[b] != 0;
    float top = cal && c->pd_vtop[b] < k->vtop ? c->pd_vtop[b] : k->vtop;
    cpx ref = {1.0f, 0.0f};
    for (int i = 20; i >= 2; i--) {
        float u = top * (float)i / 20.0f;
        cpx x = pdt_table(k->mag, k->ph, k->vtop, u), y = {u, 0.0f};
        if (cal)
            y = pdt_table(c->pd_mag[b], c->pd_ph[b], c->pd_vtop[b], u);
        float n = y.re * y.re + y.im * y.im;
        if (!(n > 0.0f))
            return;
        cpx q = {(x.re * y.re + x.im * y.im) / n, (x.im * y.re - x.re * y.im) / n};   // x / y
        if (i == 20)
            ref = q;
        n = ref.re * ref.re + ref.im * ref.im;
        q = (cpx){(q.re * ref.re + q.im * ref.im) / n, (q.im * ref.re - q.re * ref.im) / n};
        float deg = atan2f(q.im, q.re) * 57.29578f, pct = 100.0f * (sqrtf(q.re * q.re + q.im * q.im) - 1.0f);
        v->turned_deg = fabsf(deg) > fabsf(v->turned_deg) ? deg : v->turned_deg;
        v->gain_pct = fabsf(pct) > fabsf(v->gain_pct) ? pct : v->gain_pct;
    }
}

void follow_get(follow_view *v) {
    memset(v, 0, sizeof *v);
    v->on = g_app.set.follow != 0;
    const osw_band *bd = bands_get(bands_find(g_app.radio.region, radio_tx_hz(&g_app.radio)));
    osw_bank b = bd ? (osw_bank)bd->tx_bank : OSW_BANK_NONE;
    if (b < 0)
        return;
    if (F.bank == b) {
        v->used = F.p.good;
        v->dropped = F.p.dropped;
        v->left_db = F.p.good ? 10.0f * log10f(F.p.left) : 0.0f;
    }
    v->late_us = F.p.locked ? F.p.late * 12.8f : 0.0f;
    v->learnt = F.known[b].valid;
    if (v->learnt)
        compare(&F.known[b], b, v);
}

int follow_cmd(out_t *o, int argc, char **argv) {
    bool on;
    if (argc >= 2 && !strcmp(argv[1], "forget")) {
        follow_forget();
    } else if (argc >= 2) {
        if (!parse_onoff(argv[1], &on)) {
            out_errorf(o, "usage: cal follow [on|off|forget]");
            return -1;
        }
        g_app.set.follow = on;
    }
    follow_view v;
    follow_get(&v);
    out_bool(o, "follow", v.on);
    out_bool(o, "learnt", v.learnt);
    out_uint(o, "used", v.used);
    out_uint(o, "dropped", v.dropped);
    out_float(o, "left_db", v.left_db, 1);
    out_float(o, "late_us", v.late_us, 1);
    out_float(o, "turned_deg", v.turned_deg, 1);
    out_float(o, "gain_pct", v.gain_pct, 1);
    return 0;
}
