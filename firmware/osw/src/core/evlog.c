// Event log and black box, see evlog.h.
// SPDX-License-Identifier: MIT
#include "evlog.h"

#include <string.h>

#define EV_MAGIC 0x45564C47u   // "EVLG"
#define BB_MAGIC 0x42424F58u   // "BBOX"

void evlog_init(evlog *l, bool keep) {
    if (keep && l->magic == EV_MAGIC && l->check == (l->magic ^ l->count))
        return;
    memset(l, 0, sizeof *l);
    l->magic = EV_MAGIC;
    l->check = l->magic ^ l->count;
}

void evlog_add(evlog *l, uint32_t t_ms, ev_code code, uint16_t a, int32_t b) {
    ev_entry *e = &l->e[l->count % EV_N];
    e->t_ms = t_ms;
    e->code = (uint16_t)code;
    e->a = a;
    e->b = b;
    l->count++;
    l->check = l->magic ^ l->count;
}

int evlog_len(const evlog *l) {
    return l->count < EV_N ? (int)l->count : EV_N;
}

const ev_entry *evlog_get(const evlog *l, int i) {
    int n = evlog_len(l);
    if (i < 0 || i >= n)
        return 0;
    uint32_t first = l->count - (uint32_t)n;
    return &l->e[(first + (uint32_t)i) % EV_N];
}

const char *ev_name(uint16_t code) {
    static const char *n[EV_COUNT] = {"none", "boot",  "post",   "tx_start", "tx_end",   "trip",    "refused",
                                      "fault", "si5351", "i2c",  "supply",   "settings", "watchdog"};
    return code < EV_COUNT ? n[code] : "?";
}

void bb_init(blackbox *b, bool keep) {
    if (keep && b->magic == BB_MAGIC && b->check == (b->magic ^ b->head ^ b->frozen_t))
        return;
    memset(b, 0, sizeof *b);
    b->magic = BB_MAGIC;
    b->check = b->magic ^ b->head ^ b->frozen_t;
}

void bb_push(blackbox *b, const bb_sample *s) {
    if (b->frozen_t)
        return;
    b->s[b->head % BB_N] = *s;
    b->head++;
    b->check = b->magic ^ b->head ^ b->frozen_t;
}

void bb_freeze(blackbox *b, uint32_t t_ms, uint16_t reason) {
    if (b->frozen_t)
        return;   // keep the first trip
    b->frozen_t = t_ms ? t_ms : 1u;
    b->reason = reason;
    b->check = b->magic ^ b->head ^ b->frozen_t;
}

void bb_unfreeze(blackbox *b) {
    b->frozen_t = 0;
    b->reason = 0;
    b->check = b->magic ^ b->head ^ b->frozen_t;
}

int bb_len(const blackbox *b) {
    return b->head < BB_N ? (int)b->head : BB_N;
}

const bb_sample *bb_get(const blackbox *b, int i) {
    int n = bb_len(b);
    if (i < 0 || i >= n)
        return 0;
    uint32_t first = b->head - (uint32_t)n;
    return &b->s[(first + (uint32_t)i) % BB_N];
}
