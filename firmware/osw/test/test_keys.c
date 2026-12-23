// Assignable controls: debouncing, gestures, PTT on a button, acceleration of the encoder.
// SPDX-License-Identifier: MIT
#include <string.h>

#include "keys.h"
#include "test.h"

typedef struct {
    int n;
    key_ctrl c[16];
    key_action a[16];
    bool down[16];
} rec_t;

static void rec(void *ctx, key_ctrl c, key_action a, bool down) {
    rec_t *r = ctx;
    if (r->n < 16) {
        r->c[r->n] = c;
        r->a[r->n] = a;
        r->down[r->n] = down;
    }
    r->n++;
}

// Hold a control for ms (polled every 10 ms), then release it for rel_ms.
static uint32_t press(keys *k, key_ctrl c, uint32_t t, int ms, int rel_ms) {
    for (int i = 0; i < ms; i += 10, t += 10) {
        keys_sample(k, c, true, t);
        keys_tick(k, t);
    }
    for (int i = 0; i < rel_ms; i += 10, t += 10) {
        keys_sample(k, c, false, t);
        keys_tick(k, t);
    }
    return t;
}

void test_keys(void) {
    key_config cfg;
    keys_default_config(&cfg);
    keys k;
    rec_t r;

    memset(&r, 0, sizeof r);
    keys_init(&k, &cfg, rec, &r);
    keys_sample(&k, KEY_BTN1, true, 0);   // a single sample is a glitch
    keys_sample(&k, KEY_BTN1, false, 10);
    keys_sample(&k, KEY_BTN1, false, 20);
    keys_tick(&k, 20);
    CHECK(r.n == 0, "a one-sample glitch does nothing");

    uint32_t t = press(&k, KEY_BTN1, 100, 100, 50);
    CHECK(r.n == 1 && r.a[0] == ACT_BAND_SHEET && r.c[0] == KEY_BTN1, "short press of BTN1: band sheet");
    t = press(&k, KEY_ENC, t, 800, 50);
    CHECK(r.n == 2 && r.a[1] == ACT_MENU, "long push of the encoder: menu");
    t = press(&k, KEY_ENC, t, 1500, 50);
    CHECK(r.n == 3, "a long press fires once");
    t = press(&k, KEY_ENC, t, 60, 60);
    t = press(&k, KEY_ENC, t, 60, 400);
    CHECK(r.n == 4 && r.a[3] == ACT_KNOB_FN, "double push of the encoder: the knob's function");
    t = press(&k, KEY_ENC, t, 60, 400);
    CHECK(r.n == 5 && r.a[4] == ACT_STEP, "a single push: the tuning step, after the double window");

    // double press where one is assigned
    cfg.map[KEY_BTN2][KEY_G_DOUBLE] = ACT_SPLIT;
    memset(&r, 0, sizeof r);
    keys_init(&k, &cfg, rec, &r);
    t = press(&k, KEY_BTN2, 0, 60, 60);
    t = press(&k, KEY_BTN2, t, 60, 400);
    CHECK(r.n == 1 && r.a[0] == ACT_SPLIT, "double press: split");
    t = press(&k, KEY_BTN2, t, 60, 200);
    CHECK(r.n == 1, "single press waits for the double window");
    t = press(&k, KEY_BTN2, t, 0, 300);
    CHECK(r.n == 2 && r.a[1] == ACT_FILTER_NEXT, "then fires the short action");

    // PTT on a button: transmit while held, nothing else
    cfg.map[KEY_BTN2][KEY_G_SHORT] = ACT_PTT_HOLD;
    memset(&r, 0, sizeof r);
    keys_init(&k, &cfg, rec, &r);
    for (int i = 0; i < 300; i += 10, t += 10) {
        keys_sample(&k, KEY_BTN2, true, t);
        keys_tick(&k, t);
    }
    CHECK(r.n == 1 && r.a[0] == ACT_PTT_HOLD && r.down[0], "PTT button pressed: transmit");
    for (int i = 0; i < 2000; i += 10, t += 10) {
        keys_sample(&k, KEY_BTN2, true, t);
        keys_tick(&k, t);
    }
    CHECK(r.n == 1, "held for 2 s: no long press while it is PTT");
    for (int i = 0; i < 50; i += 10, t += 10) {
        keys_sample(&k, KEY_BTN2, false, t);
        keys_tick(&k, t);
    }
    CHECK(r.n == 2 && r.a[1] == ACT_PTT_HOLD && !r.down[1], "released: receive");

    // PTT toggle on the encoder push
    cfg.map[KEY_ENC][KEY_G_SHORT] = ACT_PTT_TOGGLE;
    memset(&r, 0, sizeof r);
    keys_init(&k, &cfg, rec, &r);
    t = press(&k, KEY_ENC, t, 100, 50);
    t = press(&k, KEY_ENC, t, 100, 50);
    CHECK(r.n == 2 && r.a[0] == ACT_PTT_TOGGLE && r.a[1] == ACT_PTT_TOGGLE, "toggle fires once per press");

    // losing the input releases a held PTT
    memset(&r, 0, sizeof r);
    keys_init(&k, &cfg, rec, &r);
    for (int i = 0; i < 50; i += 10, t += 10)
        keys_sample(&k, KEY_BTN2, true, t);
    keys_release_all(&k);
    CHECK(r.n == 2 && !r.down[1], "release_all ends a held PTT");

    // names
    for (int a = 0; a < ACT_COUNT; a++)
        CHECK(key_action_parse(key_action_name((key_action)a)) == a, "action name %d round trip", a);
    CHECK(key_ctrl_parse("enc") == KEY_ENC && key_gesture_parse("double") == KEY_G_DOUBLE, "control names");
    CHECK(key_action_parse("launch") < 0, "unknown action");

    // acceleration
    keys_accel acc = {0};
    int sum = 0;
    for (int i = 0; i < 10; i++)
        sum += keys_accel_apply(&acc, 1, 1000 + 250u * i, 10);
    CHECK(sum == 10, "slow turning: one step per detent (%d)", sum);
    sum = 0;
    for (int i = 0; i < 50; i++)
        sum += keys_accel_apply(&acc, 1, 10000 + 20u * i, 10);
    CHECK(sum > 200, "fast turning moves further (%d)", sum);
    CHECK(keys_accel_apply(&acc, -1, 10000 + 20u * 51, 10) < -1, "and in both directions");
    CHECK(keys_accel_apply(&acc, 1, 10000 + 20u * 52, 1) == 1, "max_mult 1 turns it off");
}
