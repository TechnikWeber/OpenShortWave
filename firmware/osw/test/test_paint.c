// Painting an SSTV picture. First the painter alone (paint.c): a stroke covers what lies within the brush's radius and
// nothing else, undo gives back exactly the picture before it, the eraser what lies under the painting, texts keep out
// of the callsign's lines, a full list goes on from the flash. Then the SSTV screen with the finger: strokes, colours, a
// text that is typed, moved and put down, KEEP, a painting over RECEIVE and over another screen and back, the question
// before one would be lost, the kept pictures with their mark and DELETE. With OSW_SHOT_DIR set, the screens are written
// there.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "app.h"
#include "gui_host.h"
#include "paint.h"
#include "pics.h"
#include "sim.h"
#include "simpic.h"
#include "simrx.h"
#include "sstv_ui.h"
#include "sstvrx.h"
#include "test.h"
#include "tx.h"
#include "util.h"

#define N (SSTV_W * SSTV_H)

static char g_con[8192];
static size_t g_con_n;
static uint16_t g_img[N], g_was[N], g_base[N];
static uint8_t g_ops[PIC_REST_BYTES];

static void con_sink(const char *s, size_t n) {
    if (g_con_n + n < sizeof g_con) {
        memcpy(g_con + g_con_n, s, n);
        g_con_n += n;
        g_con[g_con_n] = '\0';
    }
}

static const char *run(const char *line, uint32_t ms) {
    g_con_n = 0;
    g_con[0] = '\0';
    cons_exec(&g_app.con, line);
    sim_run(ms);
    return g_con;
}

static bool has(const char *s) {
    return strstr(g_con, s) != NULL;
}

static void shot(const char *name) {
    const char *dir = getenv("OSW_SHOT_DIR");
    if (!dir)
        return;
    char path[512];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    lv_refr_now(NULL);
    CHECK(gui_host_png(path), "screenshot %s", path);
}

static int differ(const uint16_t *a, const uint16_t *b) {
    int n = 0;
    for (int i = 0; i < N; i++)
        n += a[i] != b[i];
    return n;
}

// ---------------------------------------------------------------- the painter
static bool undo(paint *p) {
    bool ok = paint_undo(p);
    for (int i = 0; paint_busy(p) && i < 1000; i++)
        paint_poll(p, 50);
    return ok && !paint_busy(p);
}

static float from_line(float x, float y, float ax, float ay, float bx, float by) {
    float dx = bx - ax, dy = by - ay, l2 = dx * dx + dy * dy;
    float t = l2 > 0.0f ? ((x - ax) * dx + (y - ay) * dy) / l2 : 0.0f;
    t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
    return hypotf(x - ax - t * dx, y - ay - t * dy);
}

static void strokes(void) {
    static const float k_r[PAINT_WIDTHS] = {1.5f, 3.5f, 8.0f};
    static const int k_l[][4] = {{40, 100, 90, 60}, {160, 40, 160, 200}, {20, 220, 300, 220}, {250, 60, 252, 60},
                                 {70, 180, 70, 180}, {10, 250, 310, 40}, {2, 18, 317, 255}, {200, 24, 20, 30}};
    paint p;
    int wrong = 0, head = 0;
    paint_begin(&p, g_img, g_ops, sizeof g_ops, PAINT_ON_COLOUR, 0xFFFF);
    memcpy(g_base, g_img, sizeof g_base);
    CHECK(g_img[PAINT_HEAD * SSTV_W] == 0xFFFF && g_img[N - 1] == 0xFFFF && g_img[0] != 0xFFFF && !p.changed,
          "a white picture under the callsign");
    for (unsigned k = 0; k < sizeof k_l / sizeof k_l[0]; k++) {
        int w = (int)k % PAINT_WIDTHS;
        const int *l = k_l[k];
        CHECK(paint_down(&p, l[0], l[1], 4, w), "a stroke begins");
        paint_move(&p, l[2], l[3]);
        paint_up(&p);
        for (int i = 0; i < N; i++) {
            int x = i % SSTV_W, y = i / SSTV_W;
            float d = from_line((float)x, (float)y, (float)l[0], (float)l[1], (float)l[2], (float)l[3]) - k_r[w];
            if (y < PAINT_HEAD)
                head += g_img[i] != g_base[i];
            else if (fabsf(d) > 0.02f)   // on the very edge either is right
                wrong += (g_img[i] != 0xFFFF) != (d < 0.0f);
        }
        CHECK(undo(&p) && !differ(g_img, g_base), "undo: white again (%d)", differ(g_img, g_base));
    }
    CHECK(!wrong && !head, "every pixel within the radius of the brush, no other (%d wrong, %d in the header)", wrong, head);
    CHECK(p.changed && !p.count && !p.n && !paint_undo(&p), "and nothing more to undo");
}

static void undo_all(void) {   // a wild painting on a kept picture: back step by step, and the same again
    enum { STEPS = 40 };
    static uint32_t sum[STEPS + 1];
    paint p;
    srand(7);
    simpic_draw(1, "Q1TV", g_img);
    pics_info info = {.kind = PICS_RX, .mode = SSTV_M1, .lines = 256, .utc_ms = -1};
    CHECK(!pics_save(2, g_img, &info) && pics_finish(), "a picture to paint on");
    paint_begin(&p, g_img, g_ops, sizeof g_ops, PAINT_ON_PLACE, 2);
    memcpy(g_base, g_img, sizeof g_base);
    CHECK(!memcmp(&g_img[PAINT_HEAD * SSTV_W], &pics_pixels(2)[PAINT_HEAD * SSTV_W], (N - PAINT_HEAD * SSTV_W) * 2u) &&
              memcmp(g_img, pics_pixels(2), PAINT_HEAD * SSTV_W * 2u),
          "it lies there with our callsign over its own");
    for (int k = 0; k < STEPS; k++) {
        sum[k] = osw_crc32(0, g_img, sizeof g_img);
        if (k % 7 == 6) {
            paint_text(&p, rand() % 300 - 20, rand() % 250, rand() % PAINT_COLOURS, rand() % 3, "CQ DE K1ABC/P 599?");
            continue;
        }
        int x = rand() % 400 - 40, y = rand() % 300 - 20;
        paint_down(&p, x, y, k % 5 == 4 ? -1 : rand() % PAINT_COLOURS, rand() % PAINT_WIDTHS);
        for (int i = rand() % 60; i > 0; i--)
            paint_move(&p, x += rand() % 41 - 20, y += rand() % 41 - 20);
        if (k == 11)
            paint_move(&p, x + 700, y - 400);   // far steps
        paint_up(&p);
    }
    CHECK(p.count == STEPS && p.changed && !paint_full(&p), "%u strokes in %u bytes", p.count, p.n);
    memcpy(g_was, g_img, sizeof g_was);
    int x0, y0, x1, y1, bad = 0;
    CHECK(paint_area(&p, &x0, &y0, &x1, &y1) && !paint_area(&p, &x0, &y0, &x1, &y1), "the part that has changed, once");
    for (int k = STEPS - 1; k >= 0; k--) {
        bad += !undo(&p);
        bad += osw_crc32(0, g_img, sizeof g_img) != sum[k];
    }
    CHECK(!bad && !differ(g_img, g_base), "undo: every step back is the picture before it (%d wrong)", bad);

    // the eraser: over everything, and what lies under it is there again
    for (int k = 0; k < 10; k++) {
        paint_down(&p, 0, 20 + k * 25, k, 2);
        paint_move(&p, 319, 255 - k * 20);
        paint_up(&p);
    }
    paint_text(&p, 30, 100, 0, 2, "K1ABC");
    CHECK(differ(g_img, g_base) > 20000, "ten strokes and a text (%d pixels)", differ(g_img, g_base));
    for (int y = PAINT_HEAD; y < SSTV_H + 8; y += 12) {
        paint_down(&p, 0, y, -1, 2);
        paint_move(&p, 319, y);
        paint_up(&p);
    }
    CHECK(!differ(g_img, g_base), "the eraser over all of it: the picture is as it was (%d)", differ(g_img, g_base));

    // another picture comes into its place: nothing to go back to
    simpic_draw(2, "Q1TV", g_was);
    CHECK(paint_base_ok(&p) && !pics_save(2, g_was, &info) && pics_finish() && !paint_base_ok(&p), "its place is overwritten");
    CHECK(!paint_undo(&p) && !paint_down(&p, 50, 50, -1, 1) && !paint_full(&p) && paint_down(&p, 50, 50, 3, 1),
          "no undo and no eraser then, but a brush");
}

static void texts(void) {
    paint p;
    paint_begin(&p, g_img, g_ops, sizeof g_ops, PAINT_ON_CARD, 0);
    memcpy(g_base, g_img, sizeof g_base);
    for (int size = 0; size < 3; size++) {
        int w = paint_text_w(size, "CQ SSTV"), h = lv_font_get_line_height(paint_font(size)), out = 0, in = 0;
        CHECK(paint_text(&p, 60, 80, 6, size, "CQ SSTV"), "a text");
        int px = 0;
        for (int i = 0; i < N; i++) {
            int x = i % SSTV_W, y = i / SSTV_W;
            bool b = x >= 57 && x < 60 + w + 5 && y >= 77 && y < 80 + h + 3;
            in += b && g_img[i] != g_base[i];
            out += !b && g_img[i] != g_base[i];
            px += g_img[i] == paint_colour(6);
        }
        CHECK(in > 400 * (size + 1) && !out && px > 150 * (size + 1), "size %d: %d x %d, %d pixels, %d of them yellow, none "
              "beside it (%d)", size, w, h, in, px, out);
        CHECK(undo(&p) && !differ(g_img, g_base), "undo of a text");
    }
    CHECK(paint_text(&p, -50, 2, 2, 2, "A TEXT ACROSS THE EDGES") && paint_text(&p, 200, 240, 0, 2, "AND THE CORNER") &&
              !memcmp(g_img, g_base, PAINT_HEAD * SSTV_W * 2u),
          "a text over the edges stays out of the callsign's lines");
}

static void full(void) {   // the list of strokes is full: the painting goes on from the flash
    paint p;
    int n = 0, x = 160, y = 130;
    paint_begin(&p, g_img, g_ops, sizeof g_ops, PAINT_ON_COLOUR, 0);
    paint_down(&p, x, y, 4, 0);
    while (!paint_full(&p) && n < 100000) {
        x = x > 300 ? 280 : x < 20 ? 40 : x + (n * 7 % 11 - 5) * 2;
        y = y > 240 ? 220 : y < 30 ? 50 : y + (n * 5 % 13 - 6) * 2;
        paint_move(&p, x, y);
        n++;
    }
    CHECK(n > 5000 && !paint_down(&p, 10, 40, 1, 1) && paint_used_pct(&p) >= 99, "a list of %d points", n);
    CHECK(!paint_text(&p, 0, 50, 1, 2, "NO"), "then no text either");
    memcpy(g_was, g_img, sizeof g_was);
    pics_info info = {.kind = PICS_PAINTED, .mode = SSTV_M1, .lines = 256, .utc_ms = -1};
    CHECK(!pics_save(PICS_DRAFT, g_img, &info) && pics_finish(), "it is written down");
    paint_rebase(&p, PICS_DRAFT);
    CHECK(!paint_full(&p) && paint_down(&p, 10, 40, 1, 2) && differ(g_img, g_was) > 50 && undo(&p) && !differ(g_img, g_was),
          "and goes on from there");
    CHECK(!paint_undo(&p), "undo ends there");
    pics_delete(PICS_DRAFT);
}

// ---------------------------------------------------------------- the screen
static void finger(int x0, int y0, int x1, int y1, int n) {
    char t[48];
    for (int i = 0; i <= n; i++) {
        snprintf(t, sizeof t, "gui touch x=%d y=%d", x0 + (x1 - x0) * i / n, y0 + (y1 - y0) * i / n);
        run(t, 20);
    }
    run("gui touch up", 60);
}

static void tap(int x, int y) {
    char t[32];
    snprintf(t, sizeof t, "gui tap x=%d y=%d", x, y);
    run(t, 250);
}

static const char *status(void) {
    return run("gui status", 0);
}

static bool until_done(void) {   // what goes into the flash has got there
    for (int i = 0; i < 300 && (S.go != GO_NONE || pics_busy()); i++)
        sim_run(20);
    sim_run(60);
    return S.go == GO_NONE && !pics_busy();
}

static bool same_as(int place) {
    return pics_get(place) && !memcmp(gk_pool, pics_pixels(place), PICS_BYTES);
}

// taps on the painting view
#define TAP_COLOUR(i) tap(326 + (i) % 4 * 38 + 17, 48 + (i) / 4 * 30 + 13)
#define TAP_WIDTH(i) tap(326 + (i) * 38 + 17, 157)   // 3: the eraser
#define TAP_UNDO() tap(360, 193)   // PUT while a text floats
#define TAP_TEXT() tap(440, 193)   // DROP
#define TAP_KEEP() tap(360, 227)
#define TAP_NEW() tap(440, 227)

static void screen(void) {
    run("set callsign K1ABC", 0);
    run("set locator FN42", 0);
    run("gui screen sstv", 300);
    CHECK(sstvrx_dsp() && g_pic.img == gk_pool, "the SSTV screen receives");
    run("gui key 2", 300);
    status();
    CHECK(has("PAINT ON ...") && has("\"view\":\"receive\""), "PAINT asks what to paint on: %s", g_con);
    run("gui pick 1", 300);
    status();
    CHECK(has("\"view\":\"paint\"") && has("\"on\":\"on white\"") && !sstvrx_dsp() && S.painting && !S.p.changed,
          "on white, and the decoder rests: %s", g_con);
    memcpy(g_base, gk_pool, sizeof g_base);

    // strokes with the finger: the picture lies at its own size under the status line
    finger(40, 80, 240, 80, 10);
    CHECK(S.p.count == 1 && S.p.changed && gk_pool[59 * SSTV_W + 140] == paint_colour(4), "a red stroke where the finger was");
    CHECK(gui_host_fb()[80 * GUI_W + 140] == paint_colour(4), "and it is seen");
    memcpy(g_was, gk_pool, sizeof g_was);
    TAP_COLOUR(9);
    TAP_WIDTH(2);
    finger(100, 60, 100, 200, 7);
    status();
    CHECK(has("\"colour\":9") && has("\"width\":2") && has("\"strokes\":2") && gk_pool[100 * SSTV_W + 105] == paint_colour(9),
          "a wide blue one: %s", g_con);
    finger(280, 150, 420, 150, 7);   // out of the picture on the right
    CHECK(S.p.count == 3 && !S.p.down && gk_pool[129 * SSTV_W + 319] == paint_colour(9), "a stroke ends at the edge");
    TAP_UNDO();
    TAP_UNDO();
    CHECK(S.p.count == 1 && !differ(gk_pool, g_was), "UNDO twice (%d pixels)", differ(gk_pool, g_was));
    TAP_WIDTH(3);
    finger(20, 80, 260, 80, 12);
    CHECK(S.colour == -1 && !differ(gk_pool, g_base), "the eraser along the red one: white (%d)", differ(gk_pool, g_base));
    TAP_WIDTH(3);
    CHECK(S.colour == 9, "the eraser off: the last colour");
    TAP_UNDO();
    TAP_UNDO();
    CHECK(!S.p.count && !S.p.changed, "all undone: nothing to keep");

    // a text: typed, moved by the finger, put down
    finger(30, 100, 290, 240, 12);
    memcpy(g_was, gk_pool, sizeof g_was);
    TAP_TEXT();
    run("gui pick 32", 100);                     // CQ SSTV
    static const char *const k_pick[] = {"gui pick 38", "gui pick 37", "gui pick 7", "gui pick 37", "gui pick 20",
                                         "gui pick 20", "gui pick 11"};   // SPACE, 123, 7, 123 again, two backspaces, A
    for (unsigned i = 0; i < sizeof k_pick / sizeof k_pick[0]; i++)
        run(k_pick[i], 20);
    status();
    CHECK(has("\"sheet\":\"TEXT\"") && has("\"typed\":\"CQ SSTVA\""), "the keyboard: %s", g_con);
    shot("gui-sstv-text.png");
    run("gui pick 40", 300);                     // OK
    TAP_COLOUR(6);
    TAP_WIDTH(1);
    status();
    CHECK(has("\"floats\":true") && has("\"sheet\":\"none\"") && !differ(gk_pool, g_was), "it lies on the picture: %s", g_con);
    int x = S.tx, y = S.ty;
    finger(150, 140, 110, 200, 6);
    CHECK(S.tx == x - 40 && S.ty == y + 60 && S.p.count == 1, "the finger moves it, and paints nothing (%d, %d)", S.tx - x,
          S.ty - y);
    shot("gui-sstv-paint.png");
    TAP_UNDO();                                  // PUT
    CHECK(!S.floats && S.p.count == 2 && differ(gk_pool, g_was) > 500, "PUT: it is in the picture");
    TAP_TEXT();
    run("gui pick 31", 100);                     // the callsign
    run("gui pick 40", 300);
    TAP_TEXT();                                  // DROP
    CHECK(!S.floats && S.p.count == 2, "DROP: it is not");

    // KEEP: into a place, and the next time into the same one
    TAP_KEEP();
    CHECK(until_done() && same_as(0) && !S.p.changed && pics_get(0)->kind == PICS_PAINTED, "KEEP: place 1 holds it");
    status();
    CHECK(has("\"kept_in\":1") && has("kept in place 1"), "and the screen says so: %s", g_con);
    TAP_COLOUR(7);
    finger(200, 60, 300, 60, 5);
    CHECK(!sstv_kept() && S.p.changed && !same_as(0), "painted on: that is another one");
    TAP_KEEP();
    CHECK(until_done() && same_as(0) && !pics_get(1), "KEEP again: the same place");

    // over RECEIVE: a painting that lies in a place needs no draft; one that does not goes there
    run("gui key 1", 100);
    CHECK(until_done() && sstvrx_dsp() && !pics_get(PICS_DRAFT), "RECEIVE: the decoder runs again, no draft");
    run("gui key 3", 300);
    status();
    CHECK(has("\"view\":\"pictures\"") && has("\"count\":\"1 of 8\""), "PICTURES: %s", g_con);
    tap(55, 60);                                 // the first one
    status();
    CHECK(has("\"view\":\"picture\"") && has("\"n\":1"), "its picture: %s", g_con);
    CHECK(gui_host_fb()[(21 + 39) * GUI_W + 250] == paint_colour(7), "at its full size");
    run("gui key 2", 300);                       // PAINT on it
    status();
    CHECK(has("\"view\":\"paint\"") && has("on picture 1") && same_as(0) && !sstvrx_dsp(), "PAINT: a copy of it: %s", g_con);
    TAP_COLOUR(11);
    finger(60, 230, 260, 230, 9);
    memcpy(g_was, gk_pool, sizeof g_was);
    TAP_WIDTH(3);
    finger(60, 230, 260, 230, 9);
    CHECK(same_as(0), "the eraser brings the kept picture back");
    TAP_UNDO();
    CHECK(!differ(gk_pool, g_was), "and UNDO the stroke");
    run("gui key 1", 100);                       // RECEIVE
    CHECK(until_done() && sstvrx_dsp() && pics_get(PICS_DRAFT) && !memcmp(g_was, pics_pixels(PICS_DRAFT), PICS_BYTES),
          "RECEIVE: the painting waits in the ninth place");
    run("gui key 2", 300);
    run("gui pick 1", 300);                      // my painting
    status();
    CHECK(!differ(gk_pool, g_was) && has("\"on\":\"going on\"") && !S.p.changed, "PAINT, my painting: there it is: %s", g_con);

    // another screen: it waits until the painting is in the flash
    TAP_COLOUR(0);
    TAP_WIDTH(0);
    finger(20, 40, 300, 260, 12);
    memcpy(g_was, gk_pool, sizeof g_was);
    run("gui screen receive", 20);
    CHECK(gk_current() == SCR_SSTV && pics_busy(), "another screen: the painting goes into the flash first");
    for (int i = 0; i < 100 && gk_current() == SCR_SSTV; i++)
        sim_run(20);
    CHECK(gk_current() == SCR_RX && !g_pic.img && !memcmp(g_was, pics_pixels(PICS_DRAFT), PICS_BYTES), "then the screen changes");

    // a new painting would push it out: the question
    run("gui screen sstv", 300);
    run("gui key 2", 300);
    run("gui pick 3", 300);                      // black
    status();
    CHECK(has("YOUR PAINTING IS IN NO PLACE YET") && has("\"view\":\"receive\""), "it asks first: %s", g_con);
    shot("gui-sstv-ask.png");
    run("gui pick 3", 300);                      // back
    CHECK(sstvrx_dsp() && sstv_drafted() && S.go == GO_NONE, "Back: nothing has happened");
    run("gui key 2", 300);
    run("gui pick 3", 300);
    run("gui pick 1", 20);                       // keep it
    CHECK(until_done() && pics_get(1) && !memcmp(g_was, pics_pixels(1), PICS_BYTES) && !pics_get(PICS_DRAFT) && S.painting,
          "Keep it: out of the ninth place into place 2");
    status();
    CHECK(has("\"on\":\"on black\"") && !gk_pool[N - 1], "and the new one begins on black: %s", g_con);
    finger(20, 40, 300, 260, 12);
    TAP_NEW();
    run("gui pick 4", 300);                      // the test card
    run("gui pick 2", 100);                      // drop it
    status();
    CHECK(has("on the test card") && S.p.count == 0 && !pics_get(2) && !pics_get(PICS_DRAFT), "Drop it: %s", g_con);

    // a full list on the screen: the painting is written down, then the finger goes on
    finger(20, 200, 300, 200, 4);
    S.p.max = S.p.n + 90u;
    TAP_COLOUR(10);
    finger(20, 100, 300, 240, 60);
    memcpy(g_was, gk_pool, sizeof g_was);
    CHECK(paint_full(&S.p) && S.go == GO_NONE && gk_pool[70 * SSTV_W + 270] != paint_colour(10), "the list is full");
    finger(200, 60, 300, 60, 4);
    CHECK(until_done() && !paint_full(&S.p) && !S.p.n && sstv_drafted() &&
              !memcmp(g_was, pics_pixels(PICS_DRAFT), PICS_BYTES), "the next stroke: into the ninth place first");
    finger(200, 60, 300, 60, 4);
    TAP_UNDO();
    CHECK(!differ(g_was, gk_pool) && !S.p.changed, "then strokes and UNDO go on from there");
    status();
    CHECK(has("\"on\":\"going on\"") && has("\"kept_in\":0"), "in no place yet: %s", g_con);

    // while the radio transmits, nothing goes into the flash: it waits
    finger(20, 60, 300, 60, 12);
    run("set board 25w", 0);
    run("set stages 15", 100);
    run("tx arm", 0);
    run("tx carrier w=1", 0);
    for (int k = 0; k < 100 && !tx_active(); k++)
        sim_run(5);
    CHECK(tx_active(), "a transmission: %s", g_con);
    TAP_KEEP();
    sim_run(1000);
    status();
    CHECK(S.go == GO_KEEP && !pics_busy() && has("waits: the radio transmits"), "KEEP waits for its end: %s", g_con);
    run("tx stop", 300);
    CHECK(until_done() && same_as(2), "then it is kept");

    // the kept ones: the mark, the next one, DELETE twice
    run("gui key 3", 300);
    shot("gui-sstv-pictures.png");
    tap(265, 60);                                // the third
    tap(360, 157);                               // MARK
    CHECK(pics_marked(2), "MARK");
    status();
    CHECK(has("\"n\":3") && has("\"marked\":true"), "the third one is marked: %s", g_con);
    shot("gui-sstv-picture.png");
    tap(440, 193);                               // the next one: round to the first
    status();
    CHECK(has("\"n\":1"), "the next one: %s", g_con);
    tap(360, 193);
    tap(360, 193);                               // two back
    status();
    CHECK(has("\"n\":2"), "and back: %s", g_con);
    tap(440, 157);                               // DELETE
    status();
    CHECK(has("SURE?") && pics_get(1), "DELETE asks: %s", g_con);
    sim_run(3200);
    status();
    CHECK(has("\"delete\":\"DELETE\""), "for three seconds: %s", g_con);
    tap(440, 157);
    tap(440, 157);
    sim_run(100);
    status();
    CHECK(!pics_get(1) && has("\"view\":\"pictures\"") && has("2 of 8"), "twice: it is gone: %s", g_con);

    // the picture under a painting is not deleted; the memory's ninth place opens the painting
    tap(55, 60);
    run("gui key 2", 300);
    status();
    CHECK(has("on picture 1"), "painting on the first one: %s", g_con);
    run("gui key 3", 300);
    tap(55, 60);
    tap(440, 157);
    tap(440, 157);
    CHECK(pics_get(0), "it stays while a painting lies on it");
    run("gui key 3", 300);
    tap(265, 226);                               // the ninth cell
    status();
    CHECK(has("\"view\":\"paint\"") && has("on picture 1"), "the painting under way: %s", g_con);

    // the mode of a picture that is sent
    run("gui key 5", 300);
    run("gui pick 5", 300);
    CHECK(g_app.set.sstv_mode == SSTV_R36 && g_pic.i.mode == SSTV_R36, "MODE: Robot 36");
    status();
    run("gui screen receive", 1500);
    CHECK(gk_current() == SCR_RX && !pics_get(PICS_DRAFT), "a painting without a stroke leaves nothing behind");
}

static void received(void) {   // a picture that came in, in no place: it can be painted on as well
    run("gui screen sstv", 300);
    simpic_draw(0, "Q1TV", gk_pool);             // as the decoder would have drawn it
    g_pic.i = (pics_info){.kind = PICS_RX, .mode = SSTV_M1, .lines = 256, .utc_ms = -1, .dial_hz = 14230000};
    memcpy(g_was, gk_pool, sizeof g_was);
    run("gui key 2", 300);
    run("gui pick 1", 20);
    CHECK(until_done() && S.painting && pics_get(PICS_DRAFT) && pics_get(PICS_DRAFT)->kind == PICS_RX, "on the picture received");
    status();
    CHECK(has("on the received one") && !sstv_drafted() &&
              !memcmp(&gk_pool[PAINT_HEAD * SSTV_W], &g_was[PAINT_HEAD * SSTV_W], (N - PAINT_HEAD * SSTV_W) * 2u),
          "it lies there under our callsign: %s", g_con);
    TAP_COLOUR(4);
    TAP_WIDTH(2);
    finger(30, 60, 290, 200, 12);
    TAP_WIDTH(3);
    finger(30, 60, 290, 200, 12);
    CHECK(!memcmp(&gk_pool[PAINT_HEAD * SSTV_W], &g_was[PAINT_HEAD * SSTV_W], (N - PAINT_HEAD * SSTV_W) * 2u),
          "the eraser brings it back");
    run("gui key 1", 20);
    CHECK(until_done() && sstv_drafted() && sstvrx_dsp(), "RECEIVE: now the ninth place holds the painting");
    run("gui key 2", 300);
    run("gui pick 2", 300);                      // white
    run("gui pick 2", 300);                      // drop it
    CHECK(S.painting && !pics_get(PICS_DRAFT), "dropped");
    run("gui screen receive", 300);
}

void test_paint(void) {
    sim_erase_flash();
    sim_reset(true);
    sim_set_sinks(con_sink, NULL);
    app_init(false);
    simrx_start(true);
    sim_run(200);
    run("json on", 0);
    run("set callsign K1ABC", 0);
    strokes();
    undo_all();
    texts();
    full();
    pics_delete(2);
    screen();
    received();
    simrx_stop();
}
