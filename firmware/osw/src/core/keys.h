// The controls of the front: two buttons and the push of the encoder, freely assignable (the owner's wish of
// 23 December 2026), PTT included for portable use. Each control has an action for a short press, a long press
// and a double press. A control whose short press is PTT_HOLD works as a momentary switch: it transmits while
// held and has no other gestures. One with PTT_TOGGLE switches at each release at once, without a double press.
//
// The turning of the encoder stays tuning (or whatever the knob function selects); keys_accel speeds it up.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

typedef enum {
    KEY_BTN1 = 0,
    KEY_BTN2,
    KEY_ENC,   // push of the encoder
    KEY_CTRL_COUNT
} key_ctrl;

typedef enum {
    KEY_G_SHORT = 0,
    KEY_G_LONG,
    KEY_G_DOUBLE,
    KEY_G_COUNT
} key_gesture;

typedef enum {
    ACT_NONE = 0,
    ACT_PTT_HOLD,     // transmit while held
    ACT_PTT_TOGGLE,   // press to transmit, press again to receive
    ACT_TUNE,         // tuning carrier on or off
    ACT_MENU,
    ACT_BAND_UP,
    ACT_BAND_DOWN,
    ACT_BAND_SHEET,
    ACT_MODE_NEXT,
    ACT_MODE_SHEET,
    ACT_STEP,         // next tuning step
    ACT_KNOB_FN,      // next function of the knob: frequency, volume, filter, RIT, power
    ACT_VFO_AB,
    ACT_A_EQ_B,
    ACT_SPLIT,
    ACT_RIT,
    ACT_FILTER_NEXT,
    ACT_AGC_NEXT,
    ACT_NR,
    ACT_NB,
    ACT_NOTCH,
    ACT_MUTE,
    ACT_LOCK,
    ACT_FREQ_ENTRY,
    ACT_MEMORY,
    ACT_SCAN,
    ACT_CW_MEM1,
    ACT_CW_MEM2,
    ACT_CW_MEM3,
    ACT_CW_MEM4,
    ACT_VOICE_MEM1,
    ACT_VOICE_MEM2,
    ACT_SCREENSHOT,
    ACT_COUNT
} key_action;

typedef struct {
    uint8_t map[KEY_CTRL_COUNT][KEY_G_COUNT];   // key_action
    uint16_t long_ms;                           // a press this long is a long press
    uint16_t double_ms;                         // a second press within this is a double press
} key_config;

// Called for every action; down is false only when a PTT_HOLD control is released.
typedef void (*key_action_fn)(void *ctx, key_ctrl c, key_action a, bool down);

typedef struct {
    bool raw, stable;      // last sample, debounced state
    uint8_t same;          // equal samples in a row
    bool long_fired, pending, held_momentary;
    uint32_t t_down, t_up;
} key_state;

typedef struct {
    key_config cfg;
    key_state s[KEY_CTRL_COUNT];
    key_action_fn fn;
    void *ctx;
} keys;

void keys_default_config(key_config *cfg);
void keys_init(keys *k, const key_config *cfg, key_action_fn fn, void *ctx);

// Feed the raw state of a control at every poll (about every 10 ms): two equal samples in a row count.
void keys_sample(keys *k, key_ctrl c, bool pressed, uint32_t now_ms);

// Long presses and the end of the double-press window; call at every poll.
void keys_tick(keys *k, uint32_t now_ms);

// Release every momentary action (before the assignment changes, or when the input is lost).
void keys_release_all(keys *k);

const char *key_action_name(key_action a);
int key_action_parse(const char *name);   // -1 if unknown
const char *key_ctrl_name(key_ctrl c);
int key_ctrl_parse(const char *name);
const char *key_gesture_name(key_gesture g);
int key_gesture_parse(const char *name);

// Acceleration of the encoder: detents in, steps out; faster turning moves further.
typedef struct {
    uint32_t t_last;
    float rate;   // detents per second, smoothed
} keys_accel;

int keys_accel_apply(keys_accel *a, int detents, uint32_t now_ms, int max_mult);
