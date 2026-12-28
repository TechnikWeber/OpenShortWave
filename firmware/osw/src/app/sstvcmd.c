// The console group "sstv", see sstvcmd.h.
// SPDX-License-Identifier: MIT
#include "sstvcmd.h"

#include <stdio.h>
#include <string.h>

#include "app.h"
#include "pics.h"
#include "sstvrx.h"
#include "sstvtx.h"
#include "util.h"

static int answer(out_t *o, const char *why) {   // NULL: done
    if (!why)
        return 0;
    out_errorf(o, "%s", why);
    return 1;
}

static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: sstv %s", u);
    return -1;
}

// ---------------------------------------------------------------- receiving and sending
static void out_tx(out_t *o) {
    sstvtx_status s;
    sstvtx_get(&s);
    if (s.id < 0)
        return;
    out_obj(o, "tx");
    out_bool(o, "on_air", s.on);
    out_str(o, "mode", sstv_get(s.id)->key);
    if (s.on) {
        out_int(o, "line", s.line);
        out_int(o, "left_s", s.left_s);
    }
    out_uint(o, "sent", s.sent);
    if (s.why)
        out_str(o, "why", s.why);
    out_close(o);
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
    if (pics_busy())
        out_int(o, "keeping_pct", pics_done_pct());
    if (g_pic.kept >= 0)
        out_int(o, "kept_in", g_pic.kept + 1);
    const char *why = pics_error() ? pics_error() : sstvrx_not_kept();
    if (why)
        out_str(o, "not_kept", why);
    out_tx(o);
    return 0;
}

static int c_rx(out_t *o, int argc, char **argv) {
    static const char u[] = "rx martin1|martin2|scottie1|scottie2|robot36 | rx stop";
    if (argc != 2)
        return usage(o, u);
    if (!strcmp(argv[1], "stop")) {
        sstvrx_end();
        return c_status(o, 0, NULL);
    }
    int id = sstv_by_key(argv[1]);
    if (id < 0)
        return usage(o, u);
    int rc = answer(o, sstvrx_hand(id));
    return rc ? rc : c_status(o, 0, NULL);
}

static int c_tune(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    int rc = answer(o, sstvrx_tune());
    if (rc)
        return rc;
    out_uint(o, "hz", g_app.radio.vfo[g_app.radio.cur]);
    out_str(o, "mode", mode_name(g_app.radio.mode));
    return 0;
}

// ---------------------------------------------------------------- the kept pictures: 1 to 8, 9 the painting under way,
// 0 the one in memory
static bool place_arg(int argc, char **argv, int from, int to, int *place) {
    long n;
    if (argc < 2 || !parse_long(argv[1], &n) || n < from || n > to)
        return false;
    *place = (int)n - 1;
    return true;
}

static int c_tx(out_t *o, int argc, char **argv) {
    int k = -1;
    const char *m = arg_kv(argc, argv, "mode");
    int id = m ? sstv_by_key(m) : g_app.set.sstv_mode;
    if (id < 0 || argc - (m != NULL) > 2 || (argc - (m != NULL) == 2 && !place_arg(argc, argv, 0, HAL_PICS_N, &k)))
        return usage(o, "tx [<1-9>] [mode=martin1|martin2|scottie1|scottie2|robot36]");
    uint8_t was = g_app.set.sstv_mode;
    g_app.set.sstv_mode = (uint8_t)id;
    int rc = answer(o, g_app.ui_sstv_send ? g_app.ui_sstv_send(k) : "this radio has no display");
    if (rc) {
        g_app.set.sstv_mode = was;
        return rc;
    }
    out_str(o, "mode", sstv_get(g_app.set.sstv_mode)->key);
    out_float(o, "w", sstvtx_w(), 1);
    out_uint(o, "f_hz", radio_tx_hz(&g_app.radio));
    out_int(o, "s", (int)((sstv_ms(sstv_get(g_app.set.sstv_mode)) + 500u) / 1000u));
    return 0;
}

static int c_stop(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    sstvtx_stop("sstv stop");
    return c_status(o, 0, NULL);
}

static void out_pic(out_t *o, int n, const pics_info *i) {
    static const char *const k_kind[] = {"none", "received", "painted", "from the PC"};
    out_int(o, "n", n);
    out_str(o, "kind", k_kind[i->kind < OSW_COUNT(k_kind) ? i->kind : 0]);
    const sstv_mode *m = sstv_get(i->mode);
    if (m)
        out_str(o, "mode", m->key);
    if (i->utc_ms > 0) {
        char t[24];
        uint32_t s = (uint32_t)(i->utc_ms / 1000);
        int y, mo, d;
        osw_date(s, &y, &mo, &d);
        snprintf(t, sizeof t, "%04d-%02d-%02d %02u:%02u", y, mo, d, (unsigned)(s / 3600u % 24u),
                 (unsigned)(s / 60u % 60u));
        out_str(o, "utc", t);
    }
    if (i->kind == PICS_RX) {
        out_uint(o, "f_hz", i->dial_hz);
        out_int(o, "lines", i->lines);
        out_int(o, "snr_db", i->snr_db);
    }
}

static int c_list(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_arr(o, "list");
    for (int k = -1; k < HAL_PICS_N; k++) {
        const pics_info *i = k >= 0 ? pics_get(k) : g_pic.img ? &g_pic.i : NULL;
        if (!i || i->kind == PICS_NONE)
            continue;
        out_obj(o, NULL);
        out_pic(o, k + 1, i);
        if (k < 0 && g_pic.kept >= 0)
            out_int(o, "kept_in", g_pic.kept + 1);
        if (k >= 0 && k < PICS_N)
            out_bool(o, "marked", pics_marked(k));
        out_close(o);
    }
    out_close(o);
    int next = pics_room();
    out_int(o, "next", next + 1);   // where the next one goes; 0: all are marked
    return 0;
}

static int c_keep(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    int place = pics_room();
    int rc = answer(o, pics_keep());
    if (!rc)
        out_int(o, "n", place + 1);
    return rc;
}

static int c_mark(out_t *o, int argc, char **argv) {
    int k;
    bool on = true;
    if (!place_arg(argc, argv, 1, PICS_N, &k) || (argc > 2 && !parse_onoff(argv[2], &on)))
        return usage(o, "mark <1-8> [on|off]   a marked picture is not overwritten by itself");
    return answer(o, pics_mark(k, on));
}

static int c_delete(out_t *o, int argc, char **argv) {
    int k;
    if (!place_arg(argc, argv, 1, HAL_PICS_N, &k))
        return usage(o, "delete <1-9>");
    return answer(o, pics_delete(k));
}

static int c_get(out_t *o, int argc, char **argv) {
    int k;
    if (!place_arg(argc, argv, 0, HAL_PICS_N, &k))
        return usage(o, "get <0-9>   0: the one in memory");
    const pics_info *i = k >= 0 ? pics_get(k) : g_pic.img ? &g_pic.i : NULL;
    if (!i || i->kind == PICS_NONE)
        return answer(o, "no picture there");
    if (!cons_json(&g_app.con))
        return answer(o, "only in JSON (json on): tools/osw.py sstv get");
    const uint8_t *px = (const uint8_t *)(k >= 0 ? pics_pixels(k) : g_pic.img);
    out_pic(o, k + 1, i);
    out_int(o, "w", SSTV_W);
    out_int(o, "h", SSTV_H);
    out_str(o, "format", "rgb565le");
    out_str_open(o, "px");
    char t[128];
    for (size_t at = 0; at < PICS_BYTES; at += 96u) {   // a multiple of 3 bytes: the parts join into one text
        size_t n = PICS_BYTES - at < 96u ? PICS_BYTES - at : 96u;
        out_str_part(o, t, osw_b64(px + at, n, t));
    }
    out_str_close(o);
    return 0;
}

static int c_put(out_t *o, int argc, char **argv) {
    static const char u[] = "put begin | put <offset> <128 bytes in base64> | put end [mode=<mode>]";
    long off;
    if (argc == 2 && !strcmp(argv[1], "begin")) {
        int k;
        int rc = answer(o, pics_put_begin(&k));
        if (!rc)
            out_int(o, "n", k + 1);
        return rc;
    }
    if (argc >= 2 && !strcmp(argv[1], "end")) {
        const char *m = arg_kv(argc, argv, "mode");
        pics_info i = {.utc_ms = -1, .kind = PICS_PC, .mode = (int8_t)(m ? sstv_by_key(m) : -1), .lines = SSTV_H};
        app_utc_ms(&i.utc_ms);
        return answer(o, pics_put_end(&i));
    }
    uint8_t b[PICS_PUT_N];
    if (argc != 3 || !parse_long(argv[1], &off) || off < 0 || osw_unb64(argv[2], b, sizeof b) != (int)sizeof b)
        return usage(o, u);
    return answer(o, pics_put((uint32_t)off, b));
}

static const cons_cmd k_sstv[] = {
    {"status", "", "the picture being received or the last one, and the one being sent", c_status},
    {"rx", "<mode>|stop", "start by hand in the middle of a picture (martin1, ...), or end it", c_rx},
    {"tune", "", "the dial to the band's image centre of activity", c_tune},
    {"tx", "[<1-9>] [mode=]", "send a kept picture, or the one in memory (set callsign, sstv_w, sstv_mode)", c_tx},
    {"stop", "", "stop sending", c_stop},
    {"list", "", "the kept pictures: 1 to 8, 9 the painting under way, 0 the one in memory", c_list},
    {"keep", "", "keep the picture in memory (set sstv_keep: every picture received by itself)", c_keep},
    {"mark", "<1-8> [on|off]", "a marked picture is not overwritten by itself", c_mark},
    {"delete", "<1-9>", "delete a kept picture", c_delete},
    {"get", "<0-9>", "a picture to the PC (tools/osw.py sstv get)", c_get},
    {"put", "begin | <offset> <base64> | end [mode=]", "a picture from the PC (tools/osw.py sstv put)", c_put},
};
static const cons_group g_sstv = {"sstv", "SSTV on the SSTV screen: receiving, sending, and the kept pictures", k_sstv,
                                  (int)(sizeof k_sstv / sizeof k_sstv[0])};

void sstvcmd_init(cons *con) {
    cons_add(con, &g_sstv);
}
