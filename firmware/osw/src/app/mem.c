// The memory channels and the scan (mem.h).
// SPDX-License-Identifier: MIT
#include "mem.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "bands.h"
#include "hal.h"
#include "radio.h"
#include "rx.h"

static struct {
    scan_kind kind;
    bool hold;
    int ch;
    uint32_t hz;            // the frequency the scan tuned to
    uint32_t lines;         // g_rx.lines then
    uint32_t lo_hz, hi_hz;  // SCAN_BAND: the band's edges
    uint32_t step;          // ... and the step; 0: the CB channels
    uint32_t t_sig;         // holding: when the signal was last there
    uint32_t steps;
} N;

// ---------------------------------------------------------------- the channels
static osw_memch *ch(int i) {
    return &g_app.set.mem[i];
}

bool mem_used(int i) {
    return i >= 0 && i < OSW_MEMS && ch(i)->hz != 0 && ch(i)->mode < MODE_COUNT;
}

bool mem_get(int i, uint32_t *hz, int *mode) {
    if (!mem_used(i))
        return false;
    *hz = ch(i)->hz;
    *mode = ch(i)->mode;
    return true;
}

int mem_find(uint32_t hz, int mode) {
    for (int i = 0; i < OSW_MEMS; i++)
        if (mem_used(i) && ch(i)->hz == hz && ch(i)->mode == mode)
            return i;
    return -1;
}

const char *mem_store(int i) {
    if (i < 0 || i >= OSW_MEMS)
        return "no such channel";
    const osw_radio *r = &g_app.radio;
    ch(i)->hz = r->vfo[r->cur];
    ch(i)->mode = (uint8_t)r->mode;
    return NULL;
}

const char *mem_recall(int i) {
    if (!mem_used(i))
        return "the channel is empty";
    osw_radio *r = &g_app.radio;
    if (!radio_set_vfo(r, r->cur, ch(i)->hz))
        return "the receiver does not tune there";
    radio_set_mode(r, (osw_mode)ch(i)->mode);
    return NULL;
}

void mem_clear(int i) {
    if (i >= 0 && i < OSW_MEMS)
        memset(ch(i), 0, sizeof *ch(i));
}

// ---------------------------------------------------------------- the scan
static uint32_t mode_step(osw_mode m) {
    switch (m) {
    case MODE_CW:
    case MODE_CWR:
        return 500u;
    case MODE_AM:
        return 5000u;
    case MODE_FM:
        return 10000u;
    default:
        return 1000u;
    }
}

static void tune(uint32_t hz, int mode) {
    osw_radio *r = &g_app.radio;
    if (mode >= 0)
        radio_set_mode(r, (osw_mode)mode);
    radio_set_vfo(r, r->cur, hz);
    N.hz = r->vfo[r->cur];
    N.lines = g_rx.lines;
    N.steps++;
}

static bool next(void) {
    if (N.kind == SCAN_MEM) {
        for (int k = 1; k <= OSW_MEMS; k++) {
            int i = (N.ch + k) % OSW_MEMS;
            if (mem_used(i)) {
                N.ch = i;
                tune(ch(i)->hz, ch(i)->mode);
                return true;
            }
        }
        return false;
    }
    uint32_t f = N.step ? N.hz + N.step : cb_channel_hz(cb_step(N.hz, 1));
    tune(N.step && f > N.hi_hz ? N.lo_hz : f, -1);
    return true;
}

const char *scan_start(scan_kind k) {
    scan_stop();
    if (app_transmitting())
        return "not while transmitting";
    osw_radio *r = &g_app.radio;
    if (k == SCAN_MEM) {
        int n = 0;
        for (int i = 0; i < OSW_MEMS; i++)
            n += mem_used(i);
        if (!n)
            return "no memory channel is set";
        N.kind = SCAN_MEM;
        N.ch = mem_find(r->vfo[r->cur], r->mode);   // from the channel on the dial, else from the first
        if (N.ch < 0)
            N.ch = OSW_MEMS - 1;
    } else if (k == SCAN_BAND && app_cb_knob()) {
        N.kind = SCAN_BAND;
        N.step = 0;
        N.ch = -1;
        N.hz = r->vfo[r->cur];
    } else if (k == SCAN_BAND) {
        const osw_band *b = bands_get(bands_find(r->region, r->vfo[r->cur]));
        if (!b)
            return "the dial is not in a band";
        int g = r->region >= 1 && r->region <= 3 ? r->region - 1 : 0;
        N.kind = SCAN_BAND;
        N.step = mode_step(r->mode);
        N.lo_hz = (b->lo_hz[g] + N.step - 1u) / N.step * N.step;
        N.hi_hz = b->hi_hz[g];
        N.ch = -1;
        N.hz = r->vfo[r->cur] / N.step * N.step;   // the first one measured: the next step above the dial
        if (N.hz < N.lo_hz || N.hz >= N.hi_hz)
            N.hz = N.hi_hz;
    } else {
        return "no such scan";
    }
    N.steps = 0;
    N.hold = false;
    next();
    return NULL;
}

void scan_stop(void) {
    N.kind = SCAN_OFF;
    N.hold = false;
}

void scan_get(scan_view *v) {
    v->kind = N.kind;
    v->hold = N.hold;
    v->ch = N.kind == SCAN_MEM ? N.ch : -1;
    v->hz = N.hz;
    v->steps = N.steps;
}

static float stop_dbm(void) {
    return g_rx.sql_dbm ? (float)g_rx.sql_dbm : SCAN_S5_DBM;
}

static void report(float dbm) {
    out_t *o = app_event_begin("scan");
    if (!o)
        return;
    out_uint(o, "f_hz", N.hz);
    out_str(o, "mode", mode_name(g_app.radio.mode));
    if (N.ch >= 0)
        out_int(o, "channel", N.ch + 1);
    out_float(o, "dbm", dbm, 1);
    out_end(o, 0);
}

void mem_poll(void) {
    if (N.kind == SCAN_OFF)
        return;
    const osw_radio *r = &g_app.radio;
    if (r->vfo[r->cur] != N.hz || app_transmitting()) {   // tuned by hand, or transmitting: the scan is over
        scan_stop();
        return;
    }
    if (g_rx.lines - N.lines < SCAN_LINES || g_rx.spec_lo_hz != app_rx_lo_hz())
        return;   // the receiver has not measured here yet
    float p = g_rx.pass_dbm;
    uint32_t now = hal_ms();
    if (N.hold) {   // on a signal: on once it has been gone for SCAN_HOLD_MS
        if (p > stop_dbm() - 3.0f) {
            N.t_sig = now;
        } else if (now - N.t_sig > SCAN_HOLD_MS) {
            N.hold = false;
            if (!next())
                scan_stop();
        }
        return;
    }
    if (p >= stop_dbm()) {
        N.hold = true;
        N.t_sig = now;
        report(p);
        return;
    }
    if (!next())
        scan_stop();
}

// ---------------------------------------------------------------- console
static int ch_arg(int argc, char **argv) {   // 1..OSW_MEMS -> 0.., -1 if not
    long v;
    if (argc < 2 || !parse_long(argv[1], &v) || v < 1 || v > OSW_MEMS)
        return -1;
    return (int)v - 1;
}

static void out_scan(out_t *o) {
    scan_view v;
    scan_get(&v);
    out_obj(o, "scan");
    out_str(o, "kind", v.kind == SCAN_MEM ? "channels" : v.kind == SCAN_BAND ? "band" : "off");
    if (v.kind != SCAN_OFF) {
        out_bool(o, "hold", v.hold);
        out_uint(o, "f_hz", v.hz);
        out_uint(o, "steps", v.steps);
        if (v.ch >= 0)
            out_int(o, "channel", v.ch + 1);
    }
    out_close(o);
}

static int cmd_list(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_arr(o, "channels");
    for (int i = 0; i < OSW_MEMS; i++) {
        if (!mem_used(i))
            continue;
        out_obj(o, NULL);
        out_int(o, "channel", i + 1);
        out_uint(o, "f_hz", ch(i)->hz);
        out_str(o, "mode", mode_name((osw_mode)ch(i)->mode));
        out_close(o);
    }
    out_close(o);
    out_scan(o);
    return 0;
}

static int done(out_t *o, const char *why, int argc, char **argv) {
    if (why) {
        out_errorf(o, "%s", why);
        return 1;
    }
    return cmd_list(o, argc, argv);
}

static int cmd_store(out_t *o, int argc, char **argv) {
    int i = ch_arg(argc, argv);
    if (i < 0) {
        out_errorf(o, "usage: mem store <1-%d>   (the dial's frequency and mode; set save keeps it)", OSW_MEMS);
        return -1;
    }
    return done(o, mem_store(i), argc, argv);
}

static int cmd_recall(out_t *o, int argc, char **argv) {
    int i = ch_arg(argc, argv);
    if (i < 0) {
        out_errorf(o, "usage: mem recall <1-%d>", OSW_MEMS);
        return -1;
    }
    return done(o, mem_recall(i), argc, argv);
}

static int cmd_clear(out_t *o, int argc, char **argv) {
    int i = ch_arg(argc, argv);
    if (i < 0) {
        out_errorf(o, "usage: mem clear <1-%d>", OSW_MEMS);
        return -1;
    }
    mem_clear(i);
    return cmd_list(o, argc, argv);
}

static int cmd_scan(out_t *o, int argc, char **argv) {
    bool band = argc > 1 && !strcmp(argv[1], "band");
    if (argc > 1 && !band) {
        out_errorf(o, "usage: mem scan [band]");
        return -1;
    }
    return done(o, scan_start(band ? SCAN_BAND : SCAN_MEM), argc, argv);
}

static int cmd_stop(out_t *o, int argc, char **argv) {
    scan_stop();
    return cmd_list(o, argc, argv);
}

static const cons_cmd k_mem[] = {
    {"list", "", "the channels that are set, and the scan", cmd_list},
    {"store", "<1-16>", "the dial's frequency and mode into a channel (set save keeps it)", cmd_store},
    {"recall", "<1-16>", "tune to a channel", cmd_recall},
    {"clear", "<1-16>", "empty a channel", cmd_clear},
    {"scan", "[band]", "scan the channels, or the band of the dial; stops on a signal (the squelch, else S5)",
     cmd_scan},
    {"stop", "", "end the scan (tuning by hand ends it too)", cmd_stop},
};
static const cons_group g_mem = {"mem", "the memory channels and the scan", k_mem,
                                 (int)(sizeof k_mem / sizeof k_mem[0])};

void mem_init(cons *con) {
    memset(&N, 0, sizeof N);
    N.ch = -1;
    if (con)
        cons_add(con, &g_mem);
}
