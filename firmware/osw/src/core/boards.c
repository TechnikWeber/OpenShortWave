// The boards the firmware runs on, see boards.h.
// SPDX-License-Identifier: MIT
#include "boards.h"

#include <stdio.h>
#include <string.h>

#include "board.h"

static const osw_board k_boards[BOARD_COUNT] = {
    [BOARD_25W] = {
        .id = BOARD_25W,
        .key = "25w",
        .name = "25 W",
        .lim = &lim_25w,
        .ipa_a_per_v = 2.5f,         // R703 20 mohm, 0.4 V/A; full scale 8.25 A
        .ipa_max_a = 6.0f,
        .tap_db = {89.8f, 89.4f, 87.1f, 85.1f},   // sim/qsd
        .ref_floor_v = 0.10f,
        .tune_off_w = 1.2f,
        .tune_relaxed_w = 5.5f,
        .tune_max_w = 10.0f,
        .test_max_w = 5.0f,
        .ana_w = 1.0f,
        .ana_min_w = 0.5f,
        .pep_dw = 250,
        .tune_dw = 50,
        .ft8_dw = 100,
        .sstv_dw = 100,
        .wspr_dbm = 37,              // 5 W
        .pwr_dw = {10, 50, 100, 150, 200, 250},
        .knob_dw = 10,
    },
    [BOARD_5W] = {
        .id = BOARD_5W,
        .key = "5w",
        .name = "5 W",
        .lim = &lim_5w,
        .ipa_a_per_v = 0.5f,         // R703 0.1 ohm, 2 V/A; full scale 1.65 A
        .ipa_max_a = 1.5f,           // up to 1.22 A at the V_ENV the drain allows, whatever the load (limits5.py)
        .tap_db = {83.4f, 82.9f, 80.6f, 78.7f},   // sim/qsd
        .ref_floor_v = 0.20f,        // 1 W into SWR 3 gives up to 0.19 V
        .tune_off_w = 0.75f,         // 53 V at the drain on CB channel 41 into an open line (limits5.py)
        .tune_relaxed_w = 2.2f,
        .tune_max_w = 2.0f,
        .test_max_w = 1.0f,
        .ana_w = 0.5f,
        .ana_min_w = 0.25f,
        .pep_dw = 50,
        .tune_dw = 10,
        .ft8_dw = 20,
        .sstv_dw = 20,
        .wspr_dbm = 30,              // 1 W
        .pwr_dw = {5, 10, 20, 30, 40, 50},
        .knob_dw = 5,
    },
};

const osw_board *g_brd = &k_boards[BOARD_25W];

const osw_board *board_get(osw_board_id id) {
    return id > BOARD_NONE && id < BOARD_COUNT ? &k_boards[id] : NULL;
}

void board_use(osw_board_id id) {
    const osw_board *b = board_get(id);
    if (b)
        g_brd = b;
}

osw_board_id board_by_key(const char *key) {
    for (int i = BOARD_NONE + 1; i < BOARD_COUNT; i++)
        if (key && !strcmp(key, k_boards[i].key))
            return (osw_board_id)i;
    return BOARD_NONE;
}

osw_board_id board_of_inputs(uint16_t inputs) {
    switch (inputs & TCA_ID) {
    case TCA_ID: return BOARD_5W;
    case TCA_ID & ~TCA_ID0: return BOARD_25W;
    default: return BOARD_NONE;
    }
}

const char *board_watts(char *buf, int n, int dw) {
    if (dw % 10)
        snprintf(buf, (size_t)n, "%d.%d", dw / 10, dw % 10);
    else
        snprintf(buf, (size_t)n, "%d", dw / 10);
    return buf;
}
