// SSTV reception in the radio, see sstvrx.h.
// SPDX-License-Identifier: MIT
#include "sstvrx.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "bands.h"
#include "rx.h"
#include "tx.h"

#define JUMP_HZ 1000   // a dial change so large is another station

static struct {
    sstv_rx *d;            // NULL: it does not run
    uint32_t rd;           // the next sample of the audio ring
    uint32_t dial;         // the receive frequency and the sideband of the last call
    bool usb;
    bool stopped;
    uint8_t state;         // of the last event
    uint32_t pictures;
    int64_t utc_ms;
    uint32_t dial_hz;
} R;

static const struct {   // modes that are not here, after the Dayton paper: named when their header comes
    uint8_t vis;
    const char *name;
} k_other[] = {{12, "Robot 72"}, {55, "SC2-180"}, {76, "Scottie DX"}, {93, "PD 50"}, {94, "PD 290"}, {95, "PD 120"},
               {96, "PD 180"}, {97, "PD 240"}, {98, "PD 160"}, {99, "PD 90"}, {113, "P3"}, {114, "P5"}, {115, "P7"}};

static const char *other(int vis) {
    for (unsigned i = 0; i < sizeof k_other / sizeof k_other[0]; i++)
        if (k_other[i].vis == vis)
            return k_other[i].name;
    return NULL;   // more likely a mistake than a mode
}

const char *sstvrx_state_name(const sstvrx_status *s) {
    static const char *const k[] = {"listening", "looking for the lines", "picture", "complete", "broken off"};
    if (!s->on)
        return "off";
    if (s->stopped && s->state == SSTV_LISTEN)
        return "stopped";
    if (s->state == SSTV_LOST && s->by_hand)
        return "ended";
    return s->state < sizeof k / sizeof k[0] ? k[s->state] : "?";
}

const char *sstvrx_start(uint16_t *img, void *mem, size_t len) {
    memset(&R, 0, sizeof R);
    if (!img || !mem || len < sizeof(sstv_rx) || ((uintptr_t)mem & 7u))
        return "too little memory for the SSTV decoder";
    R.d = (sstv_rx *)mem;
    sstv_rx_init(R.d, img);
    R.rd = g_rx.audio_w;
    R.dial = radio_rx_hz(&g_app.radio);
    R.usb = mode_is_usb(g_app.radio.mode);
    g_rx.sstv = true;
    return NULL;
}

void sstvrx_stop(void) {
    R.d = NULL;
    g_rx.sstv = false;
}

const sstv_rx *sstvrx_dsp(void) {
    return R.d;
}

void sstvrx_end(void) {
    if (!R.d || (R.d->state != SSTV_PICTURE && R.d->state != SSTV_FIND))
        return;
    sstv_rx_stop(R.d);
    R.stopped = true;
}

const char *sstvrx_hand(int id) {
    if (!R.d)
        return "the SSTV screen is not shown";
    if (!sstv_get(id))
        return "no such mode";
    if (tx_active())
        return "the radio transmits";
    R.stopped = false;
    sstv_rx_start(R.d, id);
    return NULL;
}

const char *sstvrx_tune(void) {
    osw_radio *r = &g_app.radio;
    const osw_band *b = bands_get(bands_find(r->region, r->vfo[r->cur]));
    if (!b || !b->sstv_hz)
        return "no SSTV frequency on this band";
    if (g_app.locked)
        return "the tuning is locked";
    if (tx_active())
        return "the radio transmits";
    radio_set_mode(r, b->usb ? MODE_USB : MODE_LSB);
    radio_set_vfo(r, r->cur, b->sstv_hz);
    return NULL;
}

void sstvrx_get(sstvrx_status *s) {
    memset(s, 0, sizeof *s);
    s->id = -1;
    s->utc_ms = -1;
    if (!R.d)
        return;
    const sstv_rx *d = R.d;
    const sstv_mode *m = sstv_get(d->id);
    s->on = true;
    s->state = d->state;
    s->id = d->id;
    s->by_hand = d->by_hand;
    s->stopped = R.stopped;
    s->line = d->line;
    s->pictures = d->pictures;
    s->other = d->other >= 0 ? other(d->other) : NULL;
    s->off_hz = d->off_hz;
    s->ppm = d->ppm;
    s->snr_db = d->snr_db;
    s->utc_ms = R.utc_ms;
    s->dial_hz = R.dial_hz;
    if (m) {
        s->lines = m->lines;
        s->left_s = (uint16_t)((float)(m->lines - d->line) / (float)m->per * (float)sstv_cycle_ns(m) * 1e-9f + 0.5f);
    }
}

static void event(void) {   // a picture began or ended
    sstvrx_status s;
    sstvrx_get(&s);
    out_t *o = app_event_begin("sstv");
    if (!o)
        return;
    out_str(o, "state", sstvrx_state_name(&s));
    if (s.id >= 0)
        out_str(o, "mode", sstv_get(s.id)->key);
    out_int(o, "line", s.line);
    out_float(o, "off_hz", s.off_hz, 1);
    out_end(o, 0);
}

static void follow_dial(void) {   // the dial up by so many Hz: in USB the tones come so much lower, in LSB higher
    uint32_t dial = radio_rx_hz(&g_app.radio);
    bool usb = mode_is_usb(g_app.radio.mode);
    int32_t d = (int32_t)(dial - R.dial);
    if (!d && usb == R.usb)
        return;
    if (usb != R.usb || d > JUMP_HZ || d < -JUMP_HZ)
        sstvrx_end();
    else
        sstv_rx_shift(R.d, (float)(usb ? -d : d));
    R.dial = dial;
    R.usb = usb;
}

void sstvrx_poll(void) {
    if (!R.d)
        return;
    uint32_t w = g_rx.audio_w;
    if (tx_active()) {   // the monitor would bring our own picture
        sstvrx_end();
        R.rd = w;
    }
    follow_dial();
    if (w - R.rd > RX_AUDIO_N - 64u)   // fell behind the receiver: a gap, which the decoder bridges
        R.rd = w - (RX_AUDIO_N - 64u);
    while (R.rd != w) {   // in stretches of the ring
        uint32_t i = R.rd & (RX_AUDIO_N - 1), n = w - R.rd;
        n = n > RX_AUDIO_N - i ? RX_AUDIO_N - i : n;
        sstv_rx_feed(R.d, &g_rx.audio[i], (int)n);
        R.rd += n;
    }
    if (R.d->pictures != R.pictures) {
        R.pictures = R.d->pictures;
        R.stopped = false;
        R.dial_hz = g_app.radio.vfo[g_app.radio.cur];
        if (!app_utc_ms(&R.utc_ms))
            R.utc_ms = -1;
        R.state = SSTV_PICTURE;
        event();
    }
    if (R.d->state != R.state) {
        if (R.d->state != SSTV_FIND)
            event();
        R.state = R.d->state;
    }
}

// ---------------------------------------------------------------- console
static int why_not(out_t *o, const char *why) {
    if (!why)
        return 0;
    out_errorf(o, "%s", why);
    return 1;
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    sstvrx_status s;
    sstvrx_get(&s);
    out_str(o, "state", sstvrx_state_name(&s));
    if (s.id >= 0) {
        out_str(o, "mode", sstv_get(s.id)->key);
        out_int(o, "line", s.line);
        out_int(o, "lines", s.lines);
        out_bool(o, "by_hand", s.by_hand);
        out_float(o, "off_hz", s.off_hz, 1);
        out_float(o, "ppm", s.ppm, 1);
        out_float(o, "snr_db", s.snr_db, 1);
    }
    if (s.state == SSTV_PICTURE)
        out_int(o, "left_s", s.left_s);
    if (s.on)
        out_uint(o, "pictures", s.pictures);
    if (s.other)
        out_str(o, "not_here", s.other);
    return 0;
}

static int c_rx(out_t *o, int argc, char **argv) {
    static const char u[] = "usage: sstv rx martin1|martin2|scottie1|scottie2|robot36 | sstv rx stop";
    if (argc != 2) {
        out_errorf(o, "%s", u);
        return 1;
    }
    if (!strcmp(argv[1], "stop")) {
        sstvrx_end();
        return c_status(o, 0, NULL);
    }
    int id = sstv_by_key(argv[1]);
    if (id < 0) {
        out_errorf(o, "%s", u);
        return 1;
    }
    int rc = why_not(o, sstvrx_hand(id));
    return rc ? rc : c_status(o, 0, NULL);
}

static int c_tune(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    int rc = why_not(o, sstvrx_tune());
    if (rc)
        return rc;
    out_uint(o, "hz", g_app.radio.vfo[g_app.radio.cur]);
    out_str(o, "mode", mode_name(g_app.radio.mode));
    return 0;
}

static const cons_cmd k_sstv[] = {
    {"status", "", "the picture being received or the last one", c_status},
    {"rx", "<mode>|stop", "start by hand in the middle of a picture (martin1, ...), or end it", c_rx},
    {"tune", "", "the dial to the band's image centre of activity", c_tune},
};
static const cons_group g_sstv = {"sstv", "SSTV in the radio: pictures received on the SSTV screen", k_sstv,
                                  (int)(sizeof k_sstv / sizeof k_sstv[0])};

void sstvrx_init(cons *con) {
    memset(&R, 0, sizeof R);
    if (con)
        cons_add(con, &g_sstv);
}
