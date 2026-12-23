// Settings and calibration in flash, see store.h.
// SPDX-License-Identifier: MIT
#include "store.h"

#include <string.h>

#include "hal.h"

static int g_used[2] = {-1, -1};   // [0] settings, [1] calibration

static store_result load(void *dst, size_t size, uint32_t magic, int slot_a, int which) {
    const void *a = hal_slot(slot_a), *b = hal_slot(slot_a + 1);
    int pick = set_pick(a, b, HAL_SLOT_SIZE, magic);
    if (pick < 0) {
        g_used[which] = -1;
        return STORE_DEFAULTS;
    }
    if (!set_load(dst, size, pick ? b : a, HAL_SLOT_SIZE, magic))
        return STORE_ERROR;
    g_used[which] = slot_a + pick;
    return STORE_LOADED;
}

static bool save(void *blob, size_t size, uint32_t magic, uint16_t version, int slot_a, int which) {
    const void *a = hal_slot(slot_a), *b = hal_slot(slot_a + 1);
    int pick = set_pick(a, b, HAL_SLOT_SIZE, magic);
    uint32_t seq = 1;
    int target = slot_a;
    if (pick >= 0) {
        const set_header *h = (const set_header *)(pick ? b : a);
        seq = h->seq + 1;
        target = slot_a + (pick ^ 1);   // overwrite the older copy
    }
    set_seal(blob, magic, version, size, seq);
    if (!hal_slot_write(target, blob, size))
        return false;
    if (!set_valid(hal_slot(target), HAL_SLOT_SIZE, magic))   // read back
        return false;
    g_used[which] = target;
    return true;
}

store_result store_load_settings(osw_settings *s) {
    settings_default(s);
    store_result r = load(s, sizeof *s, SET_MAGIC, HAL_SLOT_SET_A, 0);
    if (r == STORE_ERROR)
        settings_default(s);
    return r;
}

store_result store_load_cal(osw_cal *c) {
    cal_default(c);
    store_result r = load(c, sizeof *c, CAL_MAGIC, HAL_SLOT_CAL_A, 1);
    if (r == STORE_ERROR)
        cal_default(c);
    return r;
}

bool store_save_settings(osw_settings *s) {
    return save(s, sizeof *s, SET_MAGIC, SET_VERSION, HAL_SLOT_SET_A, 0);
}

bool store_save_cal(osw_cal *c) {
    return save(c, sizeof *c, CAL_MAGIC, CAL_VERSION, HAL_SLOT_CAL_A, 1);
}

int store_slot_used(bool cal) {
    return g_used[cal ? 1 : 0];
}
