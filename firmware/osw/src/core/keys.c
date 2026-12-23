// Assignable controls, see keys.h.
// SPDX-License-Identifier: MIT
#include "keys.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

static const char *k_action_names[ACT_COUNT] = {
    "none",     "ptt_hold", "ptt_toggle", "tune",       "menu",     "band_up",  "band_down", "band_sheet",
    "mode_next", "mode_sheet", "step",    "knob_fn",    "vfo_ab",   "a_eq_b",   "split",     "rit",
    "filter_next", "agc_next", "nr",      "nb",         "notch",    "mute",     "lock",      "freq_entry",
    "memory",   "scan",     "cw_mem1",    "cw_mem2",    "cw_mem3",  "cw_mem4",  "voice_mem1", "voice_mem2",
    "screenshot",
};

static const char *k_ctrl_names[KEY_CTRL_COUNT] = {"btn1", "btn2", "enc"};
static const char *k_gesture_names[KEY_G_COUNT] = {"short", "long", "double"};

void keys_default_config(key_config *cfg) {
    memset(cfg, 0, sizeof *cfg);
    cfg->map[KEY_ENC][KEY_G_SHORT] = ACT_STEP;
    cfg->map[KEY_ENC][KEY_G_LONG] = ACT_MENU;
    cfg->map[KEY_ENC][KEY_G_DOUBLE] = ACT_KNOB_FN;   // the owner's choice of 23 December 2026: the short push waits 300 ms
    cfg->map[KEY_BTN1][KEY_G_SHORT] = ACT_BAND_SHEET;
    cfg->map[KEY_BTN1][KEY_G_LONG] = ACT_MODE_SHEET;
    cfg->map[KEY_BTN2][KEY_G_SHORT] = ACT_FILTER_NEXT;
    cfg->map[KEY_BTN2][KEY_G_LONG] = ACT_TUNE;
    cfg->long_ms = 600;
    cfg->double_ms = 300;
}

void keys_init(keys *k, const key_config *cfg, key_action_fn fn, void *ctx) {
    memset(k, 0, sizeof *k);
    k->cfg = *cfg;
    k->fn = fn;
    k->ctx = ctx;
}

static bool momentary(const keys *k, key_ctrl c) {
    return k->cfg.map[c][KEY_G_SHORT] == ACT_PTT_HOLD;
}

static void fire(keys *k, key_ctrl c, key_action a, bool down) {
    if (a != ACT_NONE && k->fn)
        k->fn(k->ctx, c, a, down);
}

static void pressed_edge(keys *k, key_ctrl c, uint32_t now) {
    key_state *s = &k->s[c];
    s->t_down = now;
    s->long_fired = false;
    if (momentary(k, c)) {
        s->held_momentary = true;
        fire(k, c, ACT_PTT_HOLD, true);
    }
}

static void released_edge(keys *k, key_ctrl c, uint32_t now) {
    key_state *s = &k->s[c];
    if (s->held_momentary) {
        s->held_momentary = false;
        fire(k, c, ACT_PTT_HOLD, false);
        return;
    }
    if (s->long_fired)
        return;
    const uint8_t *m = k->cfg.map[c];
    if (m[KEY_G_DOUBLE] == ACT_NONE || m[KEY_G_SHORT] == ACT_PTT_TOGGLE) {   // PTT does not wait for a second press
        fire(k, c, (key_action)m[KEY_G_SHORT], true);
    } else if (s->pending) {
        s->pending = false;
        fire(k, c, (key_action)m[KEY_G_DOUBLE], true);
    } else {
        s->pending = true;
        s->t_up = now;
    }
}

void keys_sample(keys *k, key_ctrl c, bool pressed, uint32_t now_ms) {
    if ((unsigned)c >= KEY_CTRL_COUNT)
        return;
    key_state *s = &k->s[c];
    if (pressed == s->raw) {
        if (s->same < 255)
            s->same++;
    } else {
        s->raw = pressed;
        s->same = 1;
    }
    if (s->same >= 2 && s->raw != s->stable) {
        s->stable = s->raw;
        if (s->stable)
            pressed_edge(k, c, now_ms);
        else
            released_edge(k, c, now_ms);
    }
}

void keys_tick(keys *k, uint32_t now_ms) {
    for (int c = 0; c < KEY_CTRL_COUNT; c++) {
        key_state *s = &k->s[c];
        const uint8_t *m = k->cfg.map[c];
        if (s->stable && !s->held_momentary && !s->long_fired && m[KEY_G_LONG] != ACT_NONE &&
            (uint32_t)(now_ms - s->t_down) >= k->cfg.long_ms) {
            s->long_fired = true;
            s->pending = false;
            fire(k, (key_ctrl)c, (key_action)m[KEY_G_LONG], true);
        }
        if (s->pending && !s->stable && (uint32_t)(now_ms - s->t_up) > k->cfg.double_ms) {
            s->pending = false;
            fire(k, (key_ctrl)c, (key_action)m[KEY_G_SHORT], true);
        }
    }
}

void keys_release_all(keys *k) {
    for (int c = 0; c < KEY_CTRL_COUNT; c++) {
        key_state *s = &k->s[c];
        if (s->held_momentary) {
            s->held_momentary = false;
            fire(k, (key_ctrl)c, ACT_PTT_HOLD, false);
        }
        s->pending = false;
        s->long_fired = s->stable;   // a control still held does nothing more until released
    }
}

const char *key_action_name(key_action a) {
    return (unsigned)a < ACT_COUNT ? k_action_names[a] : "?";
}

static int parse(const char *const *names, int n, const char *s) {
    for (int i = 0; i < n; i++)
        if (s && !strcmp(names[i], s))
            return i;
    return -1;
}

int key_action_parse(const char *name) {
    return parse(k_action_names, ACT_COUNT, name);
}

const char *key_ctrl_name(key_ctrl c) {
    return (unsigned)c < KEY_CTRL_COUNT ? k_ctrl_names[c] : "?";
}

int key_ctrl_parse(const char *name) {
    return parse(k_ctrl_names, KEY_CTRL_COUNT, name);
}

const char *key_gesture_name(key_gesture g) {
    return (unsigned)g < KEY_G_COUNT ? k_gesture_names[g] : "?";
}

int key_gesture_parse(const char *name) {
    return parse(k_gesture_names, KEY_G_COUNT, name);
}

int keys_accel_apply(keys_accel *a, int detents, uint32_t now_ms, int max_mult) {
    if (!detents)
        return 0;
    uint32_t dt = a->t_last ? now_ms - a->t_last : 1000u;
    a->t_last = now_ms;
    if (dt == 0)
        dt = 1;
    float inst = 1000.0f * (float)abs(detents) / (float)dt;
    if (dt > 400)
        a->rate = inst < 4.0f ? inst : 4.0f;   // a new start is always slow
    else
        a->rate += 0.3f * (inst - a->rate);
    int mult = a->rate < 6.0f ? 1 : a->rate < 15.0f ? 2 : a->rate < 30.0f ? 5 : 10;
    if (mult > max_mult)
        mult = max_mult;
    if (mult < 1)
        mult = 1;
    return detents * mult;
}
