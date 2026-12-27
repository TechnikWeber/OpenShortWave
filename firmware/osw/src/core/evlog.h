// Event log and black box. The event log keeps the last 64 events (power-on, faults, trips, transmissions);
// the black box keeps the last second of transmit telemetry at 1 kHz and freezes it at a trip. Both live in RAM
// that a reset does not clear, so they can be read after a crash or a watchdog reset.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define EV_N 64

typedef enum {
    EV_NONE = 0,
    EV_BOOT,        // a: reset reason, b: firmware version code
    EV_POST,        // a: test, b: result
    EV_TX_START,    // a: source, b: frequency / 100 Hz
    EV_TX_END,      // a: reason, b: duration in ms
    EV_TRIP,        // a: reason, b: V_ENV in mV
    EV_REFUSED,     // a: reason, b: frequency / 100 Hz
    EV_FAULT,       // a: reason
    EV_SI5351,      // a: status register
    EV_I2C,         // a: address, b: error count
    EV_SUPPLY,      // a: 0 low / 1 high, b: VIN in mV
    EV_SETTINGS,    // a: 0 loaded / 1 defaults / 2 saved; b at the start, the calibration: 0 loaded / 1 defaults /
                    // 2 another board's, not used
    EV_WATCHDOG,
    EV_COUNT
} ev_code;

typedef struct {
    uint32_t t_ms;
    uint16_t code;
    uint16_t a;
    int32_t b;
} ev_entry;

typedef struct {
    uint32_t magic;
    uint32_t count;   // events ever added (the ring holds the last EV_N)
    ev_entry e[EV_N];
    uint32_t check;   // magic ^ count: the block survived a reset intact
} evlog;

// keep: keep the content if it survived a reset intact.
void evlog_init(evlog *l, bool keep);
void evlog_add(evlog *l, uint32_t t_ms, ev_code code, uint16_t a, int32_t b);
int evlog_len(const evlog *l);
const ev_entry *evlog_get(const evlog *l, int i);   // 0 = oldest held
const char *ev_name(uint16_t code);

#define BB_N 1024

typedef struct {
    uint16_t venv_cv;   // V_ENV, 10 mV
    uint16_t ipa_ma;
    uint16_t fwd_mv;
    uint16_t ref_mv;
    int16_t tj_dc;      // junction estimate, 0.1 C
} bb_sample;

typedef struct {
    uint32_t magic;
    uint32_t head;      // samples ever pushed
    uint32_t frozen_t;  // time of the freeze, 0 = running
    uint16_t reason;
    uint16_t pad;
    bb_sample s[BB_N];
    uint32_t check;
} blackbox;

void bb_init(blackbox *b, bool keep);
void bb_push(blackbox *b, const bb_sample *s);   // ignored while frozen
void bb_freeze(blackbox *b, uint32_t t_ms, uint16_t reason);
void bb_unfreeze(blackbox *b);
int bb_len(const blackbox *b);
const bb_sample *bb_get(const blackbox *b, int i);   // 0 = oldest held
