// Settings blocks: CRC, two copies, loading an older version.
// SPDX-License-Identifier: MIT
#include <stddef.h>
#include <string.h>

#include "settings.h"
#include "si5351.h"
#include "test.h"

void test_settings(void) {
    static uint8_t slot_a[SET_SLOT_SIZE], slot_b[SET_SLOT_SIZE];
    osw_settings s;
    settings_default(&s);
    CHECK(!strcmp(s.callsign, "N0CALL") && s.stages_fitted == 0 && s.max_pep_dw[0] == 250, "defaults");
    CHECK(s.key_map[KEY_ENC][KEY_G_LONG] == ACT_MENU, "default controls");
    CHECK(sizeof(osw_settings) < SET_SLOT_SIZE && sizeof(osw_cal) < SET_SLOT_SIZE, "blocks fit a sector");

    memset(slot_a, 0xFF, sizeof slot_a);   // erased flash
    memset(slot_b, 0xFF, sizeof slot_b);
    CHECK(set_pick(slot_a, slot_b, SET_SLOT_SIZE, SET_MAGIC) == -1, "erased flash holds nothing");

    set_seal(&s, SET_MAGIC, SET_VERSION, sizeof s, 7);
    memcpy(slot_a, &s, sizeof s);
    CHECK(set_valid(slot_a, SET_SLOT_SIZE, SET_MAGIC), "sealed block is valid");
    CHECK(!set_valid(slot_a, SET_SLOT_SIZE, CAL_MAGIC), "wrong magic");
    CHECK(set_pick(slot_a, slot_b, SET_SLOT_SIZE, SET_MAGIC) == 0, "only a is valid");

    s.stages_fitted = 0x0C;
    set_seal(&s, SET_MAGIC, SET_VERSION, sizeof s, 8);
    memcpy(slot_b, &s, sizeof s);
    CHECK(set_pick(slot_a, slot_b, SET_SLOT_SIZE, SET_MAGIC) == 1, "b is newer");
    slot_b[40] ^= 0x01;
    CHECK(!set_valid(slot_b, SET_SLOT_SIZE, SET_MAGIC), "a flipped bit is caught");
    CHECK(set_pick(slot_a, slot_b, SET_SLOT_SIZE, SET_MAGIC) == 0, "falls back to a");
    slot_b[40] ^= 0x01;
    set_header *hb = (set_header *)slot_b;
    hb->seq = 0x00000002u;
    set_seal(slot_b, SET_MAGIC, SET_VERSION, sizeof s, 0x00000002u);
    ((set_header *)slot_a)->seq = 0xFFFFFFFEu;
    set_seal(slot_a, SET_MAGIC, SET_VERSION, sizeof s, 0xFFFFFFFEu);
    CHECK(set_pick(slot_a, slot_b, SET_SLOT_SIZE, SET_MAGIC) == 1, "sequence numbers wrap");

    osw_settings d;
    settings_default(&d);
    CHECK(set_load(&d, sizeof d, slot_b, SET_SLOT_SIZE, SET_MAGIC) && d.stages_fitted == 0x0C, "load");

    // an older firmware wrote a shorter block: the fields it lacks keep their defaults
    osw_settings old;
    settings_default(&old);
    old.stages_fitted = 0x04;
    old.vfo_hz[0] = 3573000;   // a field beyond the short block
    size_t short_size = offsetof(osw_settings, key_map);
    set_seal(&old, SET_MAGIC, 0, short_size, 3);
    memset(slot_a, 0xFF, sizeof slot_a);
    memcpy(slot_a, &old, short_size);
    settings_default(&d);
    CHECK(set_load(&d, sizeof d, slot_a, SET_SLOT_SIZE, SET_MAGIC), "short block loads");
    CHECK(d.stages_fitted == 0x04 && d.vfo_hz[0] == 14074000 && d.key_map[KEY_ENC][KEY_G_LONG] == ACT_MENU &&
              d.h.size == sizeof d,
          "old fields loaded, new fields at their defaults");
    CHECK(!set_load(&d, sizeof d, slot_a, 10, SET_MAGIC), "too little data");

    osw_cal c;
    cal_default(&c);
    c.xtal_ppb = 2500;
    CHECK(NEAR(cal_xtal_hz(&c), SI_XTAL_HZ * (1 + 2.5e-6), 1e-6), "crystal calibration");
    set_seal(&c, CAL_MAGIC, CAL_VERSION, sizeof c, 1);
    CHECK(set_valid(&c, sizeof c, CAL_MAGIC) && !set_valid(&c, sizeof c, SET_MAGIC), "calibration block");
}
