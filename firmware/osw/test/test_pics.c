// The kept SSTV pictures (pics.c) and their console: a picture written in steps and read back, the header last; the
// places in turn, the oldest first, marked ones left alone; the mark changed more often than its page has bits;
// deleting; a transmission in between; a reset in between; to the PC and back in base64.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "pics.h"
#include "rx.h"
#include "sim.h"
#include "simpic.h"
#include "sstvrx.h"
#include "test.h"
#include "tx.h"
#include "util.h"

static char g_con[240000];   // sstv get: 218 kB
static size_t g_con_n;
static uint16_t g_img[SSTV_W * SSTV_H], g_two[SSTV_W * SSTV_H];

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
}

static const char *run(const char *line) {
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, line);
    return g_con;
}

static bool has(const char *s) {
    return strstr(g_con, s) != NULL;
}

static pics_info info(int lines) {
    return (pics_info){.utc_ms = 1798036327000LL, .dial_hz = 14230000, .kind = PICS_RX, .mode = SSTV_S1,
                       .lines = (uint16_t)lines, .snr_db = 17};
}

static bool save(int place) {   // and wait for its end
    pics_info i = info(256);
    if (pics_save(place, g_img, &i))
        return false;
    for (int k = 0; k < 400 && pics_busy(); k++)
        sim_run(1);
    return !pics_busy() && !pics_error();
}

static void boot(void) {
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    sim_run(20);
    cons_exec(&g_app.con, "json on");
}

void test_pics(void) {
    sim_erase_flash();
    boot();
    simpic_draw(1, "Q1TV", g_img);
    simpic_draw(2, "Q1TV", g_two);

    run("sstv list");
    CHECK(has("\"list\":[]") && has("\"next\":1"), "a new radio: no pictures: %s", g_con);
    CHECK(pics_room() == 0 && !pics_get(0) && !pics_marked(0) && pics_seq(0) == 0, "place 1 is empty");
    run("sstv keep");
    CHECK(has("no picture"), "nothing in memory to keep: %s", g_con);

    pics_info i = info(256);
    CHECK(!pics_save(0, g_img, &i) && pics_busy(), "a picture is being written");
    CHECK(pics_save(1, g_img, &i) != NULL, "one after the other");
    sim_run(5);
    CHECK(pics_busy() && !pics_get(0) && rx_out_gain() == 0.0f && pics_done_pct() < 60,
          "half of it: the place is still empty, the loudspeaker silent (%d %%)", pics_done_pct());
    for (int k = 0; k < 400 && pics_busy(); k++)
        sim_run(1);
    const pics_info *p = pics_get(0);
    CHECK(p && !pics_error() && !memcmp(pics_pixels(0), g_img, sizeof g_img) && rx_out_gain() > 0.0f,
          "the picture as it was, the loudspeaker back");
    CHECK(p && p->mode == SSTV_S1 && p->lines == 256 && p->dial_hz == 14230000u && p->utc_ms == 1798036327000LL &&
              p->snr_db == 17,
          "what it is");
    run("sstv list");
    CHECK(has("\"n\":1,\"kind\":\"received\",\"mode\":\"scottie1\",\"utc\":\"2026-12-23 14:32\",\"f_hz\":14230000,"
              "\"lines\":256,\"snr_db\":17,\"marked\":false") && has("\"next\":2"),
          "sstv list: %s", g_con);

    // all eight, then the oldest one again; a mark keeps it
    bool ok = true;
    for (int k = 1; k < PICS_N; k++)
        ok &= pics_room() == k && save(k);
    CHECK(ok && pics_room() == 0, "eight places in turn, then the first again (%d)", pics_room());
    run("sstv mark 1");
    run("sstv mark 2 on");
    CHECK(pics_marked(0) && pics_marked(1) && pics_room() == 2, "two marked: the third goes next (%d)", pics_room());
    run("sstv mark 1 off");
    CHECK(!pics_marked(0) && pics_get(0) && pics_room() == 0, "the mark taken off again");
    CHECK(save(0) && pics_room() == 2, "a new one in the first place; the next oldest: %d", pics_room());
    for (int k = 0; k < PICS_N; k++)
        ok &= !pics_mark(k, true);
    CHECK(ok && pics_room() == -1, "all marked: no room");
    run("sstv delete 5");
    CHECK(!pics_get(4) && pics_room() == 4, "deleted: its place is the next");
    run("sstv delete 5");
    CHECK(has("no picture in this place"), "deleting nothing: %s", g_con);

    // the mark more often than its page has bits
    uint32_t seq = pics_seq(3);
    for (int k = 0; k < 2100 && ok; k++)
        ok = !pics_mark(3, k & 1) && pics_marked(3) == (k & 1);
    CHECK(ok && pics_seq(3) == seq && !memcmp(pics_pixels(3), g_img, sizeof g_img) && pics_get(3)->snr_db == 17,
          "the mark changed 2100 times: the picture as before");

    // a reset in the middle: the place is empty, the others stay
    CHECK(!pics_save(6, g_two, &i), "over an old one");
    sim_run(10);
    boot();
    CHECK(!pics_get(6) && !pics_busy() && pics_get(5) && pics_get(7) && pics_room() == 4,
          "a reset in the middle: this place is empty, the others stay");

    // the ninth place is the painter's: it does not count as one of the eight
    CHECK(save(PICS_DRAFT) && pics_get(PICS_DRAFT) && pics_room() == 4, "the ninth place");

    // in memory: kept once; not again
    pics_none(g_two);
    g_pic.i = info(200);
    run("sstv keep");
    CHECK(has("\"n\":5"), "sstv keep: %s", g_con);
    CHECK(pics_finish() && g_pic.kept == 4 && !memcmp(pics_pixels(4), g_two, sizeof g_two), "kept in place 5");
    run("sstv keep");
    CHECK(has("kept already"), "once is enough: %s", g_con);
    run("sstv list");
    CHECK(has("\"n\":0,") && has("\"kept_in\":5"), "sstv list shows it: %s", g_con);

    // to the PC
    run("sstv get 5");
    const char *px = strstr(g_con, "\"px\":\"");
    static uint8_t back[PICS_BYTES + 3];
    char *end = px ? strchr(px + 6, '"') : NULL;
    if (end)
        *end = '\0';
    CHECK(end && osw_unb64(px + 6, back, sizeof back) == (int)PICS_BYTES && !memcmp(back, g_two, PICS_BYTES),
          "sstv get 5: the picture in base64 (%u characters)", (unsigned)g_con_n);
    run("sstv get 7");
    CHECK(has("no picture there"), "sstv get of an empty place: %s", g_con);
    run("json off");
    run("sstv get 5");
    CHECK(has("only in JSON"), "sstv get in text: %s", g_con);
    run("json on");

    // and from the PC, in stretches of 128 bytes
    g_con_n = 0;
    run("sstv put begin");
    CHECK(has("\"n\":7"), "sstv put begin: the empty place: %s", g_con);
    run("sstv put end");
    CHECK(has("not complete"), "sstv put end too early: %s", g_con);
    for (uint32_t off = 0; off < PICS_BYTES && ok; off += PICS_PUT_N) {
        char line[256];
        int n = snprintf(line, sizeof line, "sstv put %u ", (unsigned)off);
        line[(size_t)n + osw_b64((const uint8_t *)g_img + off, PICS_PUT_N, line + n)] = '\0';
        run(line);
        ok = has("\"ok\":true");
        if (off == 4096u) {
            run(line);
            CHECK(has("not the next part"), "a part twice: refused");
        }
    }
    CHECK(ok, "sstv put: %s", g_con);
    run("sstv put end mode=robot36");
    p = pics_get(6);
    CHECK(p && p->kind == PICS_PC && p->mode == SSTV_R36 && !memcmp(pics_pixels(6), g_img, sizeof g_img),
          "the picture from the PC in place 7: %s", g_con);
    uint8_t b[8];
    CHECK(osw_unb64("AAEC", b, 8) == 3 && b[2] == 2 && osw_unb64("AA==", b, 8) == 1 && osw_unb64("AAE", b, 8) == -1 &&
              osw_unb64("A*==", b, 8) == -1 && osw_unb64("=AAA", b, 8) == -1 && osw_unb64("AAECAwQF", b, 5) == -1,
          "base64 back");

    // a PC that went away in the middle does not lock the places
    run("sstv put begin");
    CHECK(has("all eight") || has("\"ok\":true"), "sstv put begin again: %s", g_con);
    sim_run(10100);
    CHECK(!pics_mark(2, false), "after 10 s without the PC the flash is free again");

    // a transmission in between: the writing waits for its end
    run("set board 25w");
    run("set stages 15");
    CHECK(!pics_save(2, g_two, &i), "a picture over place 3");
    sim_run(3);
    int pct = pics_done_pct();
    run("tx arm");
    run("tx carrier w=1");
    for (int k = 0; k < 500 && !tx_active(); k++)
        sim_run(1);
    bool on = tx_active();
    int at = pics_done_pct();
    sim_run(50);
    CHECK(on && pics_busy() && pics_done_pct() == at, "it waits while the radio transmits (%d, %d, %d %%, %s)", pct, at,
          pics_done_pct(), g_con);
    CHECK(!pics_finish() && !pics_busy() && pics_error(), "leaving the screen now gives it up");
    run("tx stop");
    sim_run(300);
    CHECK(!pics_get(2), "its place stays empty");

    // the place a painting began on is overwritten last
    for (int k = 0; k < PICS_N; k++)
        ok &= (pics_get(k) || save(k)) && !pics_mark(k, false);
    int first = pics_room();
    g_pic.base = (int8_t)first;
    CHECK(ok && first >= 0 && pics_room() != first && pics_room() >= 0, "not the one that is painted on (%d, %d)", first,
          pics_room());
    for (int k = 0; k < PICS_N; k++)
        ok &= k == first || !pics_mark(k, true);
    CHECK(ok && pics_room() == first, "unless it is the only one left (%d)", pics_room());
    pics_none(NULL);
}
