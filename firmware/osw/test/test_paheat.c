// Junction estimate and loss table of both boards against heat25.py, limits25.py and limits5.py.
// SPDX-License-Identifier: MIT
#include "boards.h"
#include "paheat.h"
#include "test.h"

// The V_ENV the drain allows keeps the drain's peak at the board's limit, at every frequency and SWR.
static void test_drain(void) {
    const lim_tab *l = g_brd->lim;
    float worst = 0.0f;
    for (int b = 0; b < OSW_BANK_COUNT; b++)
        for (int k = 0; k < LIM_NF; k++)
            for (float swr = 1.0f; swr < 40.0f; swr += swr < 3.5f ? 0.05f : 8.0f) {
                float v = paheat_venv_drain((osw_bank)b, swr);
                float vds = paheat_vds_v((osw_bank)b, l->band[b].f_mhz[k], swr, v);
                worst = vds > worst ? vds : worst;
            }
    CHECK(worst > 0.98f * l->vds_limit && worst < 1.015f * l->vds_limit,
          "%s board: the drain's peak at most %.1f V, limit %.0f V", g_brd->name, worst, l->vds_limit);
    for (int b = 0; b < OSW_BANK_COUNT; b++)
        for (int k = 0; k < LIM_NF; k++) {
            float f = l->band[b].f_mhz[k], v = paheat_venv_rated((osw_bank)b, f);
            CHECK(v <= paheat_venv_drain((osw_bank)b, 1.0f),
                  "%s board: full power into 50 ohm at %.3f MHz needs %.2f V, allowed", g_brd->name, f, v);
        }
}

static void test_25w(void) {
    paheat h;
    paheat_reset(&h);
    paheat_step(&h, 1.0f, 1e-3f);
    CHECK(NEAR(paheat_rise(&h), 0.73, 0.01), "0.73 K/W after 1 ms, as limits25.py (%.3f)", paheat_rise(&h));
    paheat_reset(&h);
    for (int i = 0; i < 60000; i++)
        paheat_step(&h, 1.0f, 1e-3f);
    CHECK(NEAR(paheat_rise(&h), 19.0, 0.01), "19 K/W in the steady state (%.3f)", paheat_rise(&h));
    CHECK(NEAR(paheat_tj(&h, 40.0f), 59.0, 0.01), "junction = sensor + rise");
    for (int i = 0; i < 60000; i++)
        paheat_step(&h, 0.0f, 1e-3f);
    CHECK(paheat_rise(&h) < 0.2f, "cools down again");

    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.5f, 1.0f, 121.0f), 4.42, 1e-3), "80 m, 3.5 MHz, SWR 1 at 11 V");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.575f, 1.0f, 121.0f), 2.715, 1e-3), "between two frequencies");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.5f, 1.1f, 121.0f), 5.48, 1e-3), "between two SWR rows");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.5f, 5.0f, 121.0f), 75.18, 1e-3), "above SWR 3: an open line");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.5f, 1.0f, 60.5f), 2.21, 1e-3), "loss with V_ENV squared");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.0f, 1.0f, 121.0f), 4.42, 1e-3), "below the band: its lower edge");
    CHECK(paheat_loss_w(OSW_BANK_NONE, 14.0f, 1.0f, 121.0f) == 0.0f, "no bank, no loss");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_10, 27.0f, 1.0f, 121.0f), 4.53 + (0.7 - 4.53) * (0.43 / 1.76), 1e-3),
          "11 m on the 10 m table");
    CHECK(NEAR(paheat_venv_drain(OSW_BANK_80, 2.0f), 11.0, 1e-4) &&
              NEAR(paheat_venv_drain(OSW_BANK_80, 30.0f), 8.42, 1e-4),
          "drain limit of V_ENV");
    CHECK(NEAR(paheat_vds_v(OSW_BANK_40, 7.0f, 3.0f, 11.0f), 88.5, 1e-3), "drain peak at SWR 3 on 40 m");

    // the ceiling rises at the top of 10 m, for 25 W up to 29.7 MHz, and nowhere else
    CHECK(paheat_venv_rated(OSW_BANK_10, 26.565f) == 11.0f && NEAR(paheat_venv_rated(OSW_BANK_10, 28.3f), 11.0, 1e-3) &&
              NEAR(paheat_venv_rated(OSW_BANK_10, 29.0f), 11.782, 1e-3) &&
              NEAR(paheat_venv_rated(OSW_BANK_10, 29.7f), 12.6, 1e-4) &&
              NEAR(paheat_venv_rated(OSW_BANK_10, 30.0f), 12.6, 1e-4),
          "10 m: 11 V up to the middle, %.2f V at 29.0 MHz, 12.6 V at 29.7 MHz", paheat_venv_rated(OSW_BANK_10, 29.0f));
    for (int b = 0; b < OSW_BANK_10; b++)
        CHECK(paheat_venv_rated((osw_bank)b, 2.0f) <= 11.0f && paheat_venv_rated((osw_bank)b, 2.0f) ==
                                                                   paheat_venv_rated((osw_bank)b, 50.0f),
              "bank %d: one V_ENV over the band, 11 V at most", b);
    CHECK(paheat_venv_rated(OSW_BANK_NONE, 14.0f) == 0.0f, "no bank, no V_ENV");

    // a long 25 W carrier at the bottom of 80 m with the room at 40 C: U803 about 15 K above the room plus
    // the heat sink; the estimate with the table (an upper bound) must exceed 125 C there, which is why the
    // firmware holds the carrier below 25 W (sim/pa/README.md)
    float v = paheat_venv_rated(OSW_BANK_80, 3.5f);
    float p = paheat_loss_w(OSW_BANK_80, 3.5f, 1.0f, v * v);
    CHECK(p > lim_25w.p_limit_w, "a 25 W carrier at 3.5 MHz loses more than %.1f W (%.2f)", lim_25w.p_limit_w, p);
}

static void test_5w(void) {
    paheat h;
    paheat_reset(&h);
    paheat_step(&h, 1.0f, 1e-3f);
    CHECK(NEAR(paheat_rise(&h), 0.69, 0.01), "a BS170: 0.69 K/W after 1 ms (%.3f)", paheat_rise(&h));
    paheat_reset(&h);
    for (int i = 0; i < 30000; i++)
        paheat_step(&h, 1.0f, 1e-2f);
    CHECK(NEAR(paheat_rise(&h), 150.0, 0.5), "a BS170: 150 K/W in the steady state (%.2f)", paheat_rise(&h));
    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.5f, 1.0f, 121.0f), 0.349, 1e-4) &&
              NEAR(paheat_loss_w(OSW_BANK_80, 3.5f, 8.0f, 121.0f), 4.726, 1e-3),
          "5 W board: the loss of one BS170 on 80 m, matched and into an open line");
    CHECK(NEAR(paheat_venv_drain(OSW_BANK_10, 3.0f), 8.01, 1e-4) &&
              NEAR(paheat_venv_drain(OSW_BANK_10, 30.0f), 4.36, 1e-4),
          "5 W board: the drain limit of V_ENV on 10 m");
    CHECK(paheat_venv_rated(OSW_BANK_10, 29.7f) == 11.0f, "5 W board: 11 V up to 29.7 MHz, 4.85 W there");
    // the analyser's carrier may run into an open line: its V_ENV below the drain's limit there, on every band
    for (int b = 0; b < OSW_BANK_COUNT; b++) {
        float v = lim_5w.band[b].v_env_rated[0] * sqrtf(g_brd->tune_off_w / lim_5w.p_rated_w);
        CHECK(v <= 1.005f * paheat_venv_drain((osw_bank)b, 30.0f), "5 W board, bank %d: %.2f W needs %.2f V, allowed "
              "into an open line %.2f V", b, g_brd->tune_off_w, v, paheat_venv_drain((osw_bank)b, 30.0f));
    }
}

void test_paheat(void) {
    for (int id = BOARD_NONE + 1; id < BOARD_COUNT; id++) {
        board_use((osw_board_id)id);
        test_drain();
    }
    board_use(BOARD_5W);
    test_5w();
    board_use(BOARD_25W);
    test_25w();
}
