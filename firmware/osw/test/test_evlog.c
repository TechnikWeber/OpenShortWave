// Event log and black box.
// SPDX-License-Identifier: MIT
#include <string.h>

#include "evlog.h"
#include "test.h"

void test_evlog(void) {
    static evlog l;
    memset(&l, 0xA5, sizeof l);   // RAM after power-on
    evlog_init(&l, true);
    CHECK(evlog_len(&l) == 0, "garbage is not kept");
    for (int i = 0; i < 70; i++)
        evlog_add(&l, 100u + (uint32_t)i, EV_TX_START, (uint16_t)i, i * 10);
    CHECK(evlog_len(&l) == EV_N, "ring holds %d", EV_N);
    CHECK(evlog_get(&l, 0)->a == 6 && evlog_get(&l, EV_N - 1)->a == 69, "oldest and newest");
    CHECK(evlog_get(&l, EV_N) == 0, "beyond the end");
    evlog_init(&l, true);
    CHECK(evlog_len(&l) == EV_N && evlog_get(&l, 0)->a == 6, "kept across a reset");
    l.count++;   // a torn write
    evlog_init(&l, true);
    CHECK(evlog_len(&l) == 0, "a damaged log starts anew");
    CHECK(!strcmp(ev_name(EV_TRIP), "trip") && !strcmp(ev_name(999), "?"), "event names");

    static blackbox b;
    memset(&b, 0, sizeof b);
    bb_init(&b, true);
    for (int i = 0; i < 1500; i++) {
        bb_sample s = {(uint16_t)i, 0, 0, 0, 0};
        bb_push(&b, &s);
    }
    CHECK(bb_len(&b) == BB_N && bb_get(&b, 0)->venv_cv == 1500 - BB_N, "black box keeps the last second");
    bb_freeze(&b, 5000, 15);
    bb_sample s = {9999, 0, 0, 0, 0};
    bb_push(&b, &s);
    CHECK(bb_get(&b, BB_N - 1)->venv_cv == 1499 && b.reason == 15, "frozen at the trip");
    bb_freeze(&b, 6000, 16);
    CHECK(b.frozen_t == 5000 && b.reason == 15, "the first trip is kept");
    bb_init(&b, true);
    CHECK(b.frozen_t == 5000, "kept across a reset");
    bb_unfreeze(&b);
    bb_push(&b, &s);
    CHECK(bb_get(&b, BB_N - 1)->venv_cv == 9999, "runs again");
}
