// SPDX-License-Identifier: MIT
#include "ana.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "bands.h"
#include "beacon.h"
#include "boards.h"
#include "coupler.h"
#include "hal.h"
#include "tx.h"

#define SETTLE_MS 6          // the carrier's rise and the detectors, after the protection says on
#define MEAS_MS 10           // readings of FWD and REF averaged, one a millisecond
#define ON_MAX_MS 300        // the carrier on within this
#define OFF_MAX_MS 300       // and off again
#define BUSY_MAX_MS 1000     // the transmitter busy at most (the last point handing the bus back)

typedef enum { P_REQ = 0, P_ON, P_MEAS, P_OFF } phase;

static struct {
    ana_state st;
    phase ph;
    ana_point pt[ANA_MAX];
    int n, done;
    uint32_t from, to;
    float w;
    osw_radio saved;   // the radio as it was before the sweep
    uint32_t f_now;    // the VFO of this point
    uint32_t t0;       // the phase's start [ms]
    uint32_t t_read;   // the millisecond of the last reading
    int nm;
    float sf, sr;      // sums of FWD and REF [V]
    const char *why;
} A;

static uint32_t point_hz(int i) {
    uint64_t span = (uint64_t)(A.to - A.from) * (uint32_t)i;
    return A.from + (uint32_t)((span + (uint32_t)(A.n - 1) / 2u) / (uint32_t)(A.n - 1));
}

static void restore(void) {
    uint32_t ch = g_app.radio.changed;
    g_app.radio = A.saved;
    g_app.radio.changed = ch | RADIO_CH_FREQ | RADIO_CH_MODE | RADIO_CH_BANK | RADIO_CH_SPLIT;
    tx_tune_power(0.0f);
}

static void event_end(void) {
    out_t *o = app_event_begin("ana_end");
    if (o) {
        out_str(o, "state", A.st == ANA_DONE ? "done" : "stopped");
        if (A.why)
            out_str(o, "why", A.why);
        out_int(o, "points", A.done);
        out_end(o, 0);
    }
}

void ana_stop(const char *why) {
    if (A.st != ANA_RUN)
        return;
    if (A.ph != P_REQ) {   // its carrier fades out
        bool fw;
        app_tx_request(TXSRC_TUNE, false, &fw);
    }
    A.st = ANA_STOPPED;
    A.why = why;
    restore();
    event_end();
}

const char *ana_start(int band, uint32_t from, uint32_t to, int n, float w) {
    osw_radio *r = &g_app.radio;
    if (A.st == ANA_RUN)
        return "a sweep runs already (ana stop)";
    bcn_status bs;
    beacon_get(&bs);
    if (bs.state != BCN_OFF)
        return "the WSPR beacon runs (wspr stop)";
    if (g_app.locked)
        return "the tuning is locked (lock off)";
    hal_lock();
    bool rx = g_app.txg.state == TXS_RX;
    hal_unlock();
    if (!rx)
        return "not while transmitting";
    if (band < 0)
        band = bands_find(r->region, from ? from : radio_tx_hz(r));
    const osw_band *b = bands_get(band);
    if (!b || b->tx_bank < 0)
        return "the analyser sweeps a band the radio transmits on: tune to one, or give band=";
    int reg = (r->region >= 1 && r->region <= 3) ? r->region - 1 : 0;
    uint32_t lo = b->lo_hz[reg], hi = b->hi_hz[reg];
    if (!from)
        from = lo + ANA_EDGE_HZ;
    if (!to)
        to = hi - ANA_EDGE_HZ;
    if (from < lo || to > hi || from >= to) {
        static char m[96];
        snprintf(m, sizeof m, "from and to inside %s, %lu to %lu Hz, from below to", b->name, (unsigned long)lo,
                 (unsigned long)hi);
        return m;
    }
    if (!n)
        n = 41;
    if (n < 3 || n > ANA_MAX)
        return "n: 3 to 101 points";
    if (!(w > 0.0f))
        w = g_brd->ana_w;
    if (w < g_brd->ana_min_w || w > g_brd->tune_off_w) {
        static char m[64];
        snprintf(m, sizeof m, "w: %.2f to %.2f W (above, the protection trips on REF)", (double)g_brd->ana_min_w,
                 (double)g_brd->tune_off_w);
        return m;
    }
    hal_lock();
    txg_reason why = txg_check(&g_app.txg, TXSRC_TUNE, from + (to - from) / 2u);
    hal_unlock();
    if (why != TXR_OK && why != TXR_BUSY)
        return txg_reason_text(why);
    A.saved = *r;
    memset(A.pt, 0, sizeof A.pt);
    A.n = n;
    A.done = 0;
    A.from = from;
    A.to = to;
    A.w = w;
    A.why = NULL;
    A.ph = P_REQ;
    A.t0 = hal_ms();
    A.st = ANA_RUN;
    radio_set_split(r, false);   // the carrier on the VFO in use, without an offset
    radio_set_xit(r, false, 0);
    return NULL;
}

static void measured(void) {
    float f = A.sf / (float)A.nm, rv = A.sr / (float)A.nm;
    ana_point *p = &A.pt[A.done];
    p->f_hz = (uint32_t)lround(g_app.synth.tx.f_hz);
    p->swr = coupler_swr_typ(f, rv);
    p->swr_max = coupler_swr_max(f, rv);
    p->fwd_w = coupler_power_w(f);
    out_t *o = app_event_begin("ana_point");
    if (o) {
        out_int(o, "i", A.done);
        out_uint(o, "f_hz", p->f_hz);
        out_float(o, "swr", p->swr, 2);
        out_float(o, "swr_max", p->swr_max, 2);
        out_float(o, "fwd_w", p->fwd_w, 2);
        out_end(o, 0);
    }
}

void ana_poll(void) {
    if (A.st != ANA_RUN)
        return;
    osw_radio *r = &g_app.radio;
    uint32_t now = hal_ms();
    hal_lock();
    txg_state st = g_app.txg.state;
    txg_source src = g_app.txg.src;
    txg_reason last = g_app.txg.last;
    float fv = g_app.txg.fwd_v, rv = g_app.txg.ref_v;
    hal_unlock();
    bool ours = src == TXSRC_TUNE && st != TXS_RX;
    if (hal_ptt() || hal_key(0) || hal_key(1)) {   // the operator: the radio as it was, before core 1 sees the PTT
        ana_stop("the operator transmitted");
        return;
    }
    if (A.ph != P_REQ && radio_tx_hz(r) != A.f_now) {   // the operator tuned
        ana_stop("the dial changed");
        return;
    }
    bool fw;
    switch (A.ph) {
    case P_REQ: {
        if (st != TXS_RX && !ours) {
            ana_stop("the operator transmitted");
            return;
        }
        A.f_now = point_hz(A.done);
        if (r->vfo[r->cur] != A.f_now)
            radio_set_vfo(r, r->cur, A.f_now);
        tx_tune_power(A.w);
        txg_reason why = app_tx_request(TXSRC_TUNE, true, &fw);   // retunes first, once the bus is free
        if (fw) {
            ana_stop("this firmware does not transmit");
        } else if (why == TXR_BUSY) {
            if (now - A.t0 > BUSY_MAX_MS)
                ana_stop("the transmitter stayed busy");
        } else if (why != TXR_OK) {
            ana_stop(txg_reason_text(why));
        } else {
            A.ph = P_ON;
            A.t0 = now;
        }
        return;
    }
    case P_ON:
        if (st == TXS_ON && ours) {
            A.ph = P_MEAS;
            A.t0 = A.t_read = now;
            A.nm = 0;
            A.sf = A.sr = 0.0f;
        } else if (!ours) {
            ana_stop(last != TXR_OK ? txg_reason_text(last) : "the carrier ended before it was on");
        } else if (now - A.t0 > ON_MAX_MS) {
            ana_stop("the carrier did not come on");
        }
        return;
    case P_MEAS:
        if (st != TXS_ON || !ours) {
            ana_stop(last != TXR_OK ? txg_reason_text(last) : "the carrier ended early");
            return;
        }
        if (now != A.t_read) {   // the protection's means of the last millisecond, once each
            A.t_read = now;
            if (now - A.t0 > SETTLE_MS) {
                A.sf += fv;
                A.sr += rv;
                A.nm++;
            }
        }
        if (A.nm >= MEAS_MS) {
            measured();
            app_tx_request(TXSRC_TUNE, false, &fw);
            A.ph = P_OFF;
            A.t0 = now;
        }
        return;
    case P_OFF:
        if (st == TXS_RX) {   // the next point's request waits for the bus
            A.done++;
            A.t0 = now;
            if (A.done >= A.n) {
                A.st = ANA_DONE;
                restore();
                event_end();
            } else {
                A.ph = P_REQ;
            }
        } else if (now - A.t0 > OFF_MAX_MS) {
            ana_stop("the carrier did not go off");
        }
        return;
    }
}

static uint32_t cross2(int a, int b) {   // where the SWR crosses 2 between points a and b
    const ana_point *p = &A.pt[a], *q = &A.pt[b];
    float t = (p->swr - 2.0f) / (p->swr - q->swr);
    return (uint32_t)lroundf((float)p->f_hz + t * ((float)q->f_hz - (float)p->f_hz));
}

void ana_get(ana_status *s) {
    memset(s, 0, sizeof *s);
    s->state = A.st;
    s->n = A.n;
    s->done = A.done;
    s->from_hz = A.from;
    s->to_hz = A.to;
    s->w = A.w;
    s->why = A.why;
    s->best = -1;
    for (int i = 0; i < A.done; i++)
        if (A.pt[i].swr > 0.0f && (s->best < 0 || A.pt[i].swr < A.pt[s->best].swr))
            s->best = i;
    if (s->best < 0 || A.pt[s->best].swr >= 2.0f)
        return;
    for (int i = s->best - 1; i >= 0 && A.pt[i].swr > 0.0f; i--)
        if (A.pt[i].swr >= 2.0f) {
            s->lo2_hz = cross2(i, i + 1);
            break;
        }
    for (int i = s->best + 1; i < A.done && A.pt[i].swr > 0.0f; i++)
        if (A.pt[i].swr >= 2.0f) {
            s->hi2_hz = cross2(i - 1, i);
            break;
        }
}

bool ana_running(void) {
    return A.st == ANA_RUN;
}

const ana_point *ana_points(int *n) {
    *n = A.done;
    return A.pt;
}

// ---------------------------------------------------------------- console
static void out_status(out_t *o) {
    static const char *const st[] = {"idle", "sweeping", "done", "stopped"};
    ana_status s;
    ana_get(&s);
    out_str(o, "state", st[s.state]);
    if (s.state == ANA_IDLE)
        return;
    out_uint(o, "from_hz", s.from_hz);
    out_uint(o, "to_hz", s.to_hz);
    out_int(o, "n", s.n);
    out_int(o, "done", s.done);
    out_float(o, "w", s.w, 2);
    if (s.best >= 0) {
        out_uint(o, "best_hz", A.pt[s.best].f_hz);
        out_float(o, "best_swr", A.pt[s.best].swr, 2);
    }
    if (s.lo2_hz)
        out_uint(o, "swr2_lo_hz", s.lo2_hz);
    if (s.hi2_hz)
        out_uint(o, "swr2_hi_hz", s.hi2_hz);
    if (s.lo2_hz && s.hi2_hz) {
        out_uint(o, "swr2_mid_hz", s.lo2_hz + (s.hi2_hz - s.lo2_hz) / 2u);
        out_uint(o, "swr2_width_hz", s.hi2_hz - s.lo2_hz);
    }
    if (s.why)
        out_str(o, "why", s.why);
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_status(o);
    return 0;
}

static int c_points(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_arr(o, "points");
    for (int i = 0; i < A.done; i++) {
        out_obj(o, NULL);
        out_uint(o, "f_hz", A.pt[i].f_hz);
        out_float(o, "swr", A.pt[i].swr, 2);
        out_float(o, "swr_max", A.pt[i].swr_max, 2);
        out_float(o, "fwd_w", A.pt[i].fwd_w, 2);
        out_close(o);
    }
    out_close(o);
    return 0;
}

static int c_sweep(out_t *o, int argc, char **argv) {
    static const char u[] = "usage: ana sweep [band=<name>] [from=<f>] [to=<f>] [n=<3-101>] [w=<W>]";
    const char *bs = arg_kv(argc, argv, "band"), *fs = arg_kv(argc, argv, "from"), *ts = arg_kv(argc, argv, "to");
    double from = 0.0, to = 0.0, w = 0.0;
    long n = 0;
    int band = bs ? bands_by_name(bs) : -1;
    if ((bs && band < 0) || (fs && !parse_freq(fs, &from)) || (ts && !parse_freq(ts, &to)) ||
        (arg_kv(argc, argv, "n") && !arg_long(argc, argv, "n", &n)) ||
        (arg_kv(argc, argv, "w") && !arg_double(argc, argv, "w", &w)) || from < 0.0 || to < 0.0 || from > 4e9 ||
        to > 4e9) {
        out_errorf(o, "%s", u);
        return -1;
    }
    const char *why = ana_start(band, (uint32_t)lround(from), (uint32_t)lround(to), (int)n, (float)w);
    if (why) {
        out_errorf(o, "ana sweep: %s", why);
        return 1;
    }
    out_status(o);
    return 0;
}

static int c_stop(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    ana_stop("ana stop");
    out_status(o);
    return 0;
}

static const cons_cmd k_ana[] = {
    {"sweep", "[band=<name>] [from=<f>] [to=<f>] [n=<3-101>] [w=<W>]",
     "the SWR over a band with a weak carrier (1 W; 0.5 W on the 5 W board), point by point", c_sweep},
    {"status", "", "the sweep: its progress, the lowest SWR, the window of SWR 2", c_status},
    {"points", "", "the points: frequency, SWR (middle and worst), forward power", c_points},
    {"stop", "", "stop the sweep (the radio's frequency and mode come back)", c_stop},
};
static const cons_group g_ana = {"ana", "the antenna analyser: SWR over a band", k_ana,
                                 (int)(sizeof k_ana / sizeof k_ana[0])};

void ana_init(cons *con) {
    memset(&A, 0, sizeof A);
    if (con)
        cons_add(con, &g_ana);
}
