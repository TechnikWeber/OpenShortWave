// Coupler: power, SWR estimates and trip thresholds of both boards against coupler25.py and limits5.py.
// SPDX-License-Identifier: MIT
#include "boards.h"
#include "coupler.h"
#include "test.h"

// What holds for each board's tables.
static void test_board(void) {
    const lim_tab *l = g_brd->lim;
    const char *bn = g_brd->name;
    const float share[] = {0.004f, 0.01f, 0.02f, 0.04f, 0.2f, 0.4f, 1.0f, 2.0f};   // 0.1 to 50 W; 0.02 to 10 W
    for (unsigned i = 0; i < sizeof share / sizeof share[0]; i++) {
        float p = share[i] * l->p_rated_w, v = coupler_fwd_v(p);
        CHECK(NEAR(coupler_power_w(v), p, 0.01 * p), "%s board: power round trip at %.2f W", bn, p);
    }
    CHECK(coupler_power_w(0.0f) == 0.0f && coupler_fwd_v(0.0f) == 0.0f, "%s board: nothing in, nothing out", bn);

    // the worst SWR a reading allows is never below the SWR that produced it, at any phase
    const float swr[4] = {1.2f, 1.5f, 2.0f, 3.0f};
    for (int k = 0; k < 3; k++) {
        float fwd = coupler_fwd_v(l->cls_w[k]);
        for (int s = 0; s < 4; s++) {
            float lo = l->cls_min[k][s], hi = l->cls_max[k][s];
            for (int j = 0; j <= 4; j++) {
                float r = lo + (hi - lo) * j / 4.0f;
                float est = coupler_swr_max(fwd, r * fwd);
                CHECK(est >= swr[s] - 1e-4f, "%s board, %.2f W, SWR %.1f, ratio %.3f: estimate %.2f not below", bn,
                      l->cls_w[k], swr[s], r, est);
            }
        }
    }
    float full = coupler_fwd_v(l->p_rated_w);
    CHECK(coupler_swr_max(full, 0.003f * full) < 1.2f, "%s board: a matched load reads below SWR 1.2", bn);
    CHECK(coupler_swr_max(full, 0.6f * full) == 30.0f, "%s board: beyond SWR 3 counts as an open line", bn);
    CHECK(coupler_swr_max(0.01f, 0.01f) == 0.0f, "%s board: no forward power, no estimate", bn);
    // between the classes the estimate errs high: 40 % of the power with a ratio that is not SWR 2 at full power
    float part = coupler_fwd_v(0.4f * l->p_rated_w), r2 = 0.89f * l->cls_min[2][2];
    CHECK(coupler_swr_max(full, r2 * full) < 2.0f && coupler_swr_max(part, r2 * part) >= 2.0f,
          "%s board: between classes the smaller minimum counts", bn);

    float t = coupler_swr_typ(full, 0.5f * (l->cls_min[2][2] + l->cls_max[2][2]) * full);
    CHECK(NEAR(t, 2.0, 0.01), "%s board: display SWR at the middle of the SWR 2 range (%.3f)", bn, t);
    CHECK(coupler_swr_typ(full, 0.9f * full) > 5.0f, "%s board: display SWR of an open line is high", bn);

    // the simulator's REF: the ratio of an SWR and back, at any power and SWR
    const float rt[] = {0.02f, 0.04f, 0.08f, 0.2f, 0.48f, 1.0f, 1.6f};   // 0.5 to 40 W; 0.1 to 8 W
    const float rt_swr[] = {1.05f, 1.2f, 1.35f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 8.0f, 30.0f};
    int bad = 0;
    for (unsigned i = 0; i < sizeof rt / sizeof rt[0]; i++)
        for (unsigned j = 0; j < sizeof rt_swr / sizeof rt_swr[0]; j++) {
            float fv = coupler_fwd_v(rt[i] * l->p_rated_w);
            float back = coupler_swr_typ(fv, fv * coupler_ref_ratio_typ(fv, rt_swr[j]));
            if (!NEAR(back, rt_swr[j], 0.002 * rt_swr[j])) {
                if (!bad)
                    CHECK(0, "%s board, %.2f W, SWR %.2f: the ratio reads %.3f", bn, rt[i] * l->p_rated_w, rt_swr[j],
                          back);
                bad++;
            }
        }
    CHECK(bad == 0, "%s board: the ratio of an SWR reads as that SWR: %d off", bn, bad);
    CHECK(coupler_ref_ratio_typ(full, 1.0f) == 0.0f, "%s board: a matched load: no REF", bn);
    CHECK(coupler_trip_ratio(full, CPL_TRIP_OFF) > 100.0f, "%s board: no trip while tuning at little power", bn);
    // a REF below the floor never trips: 1 W into SWR 3 gives at most that much, and harms nothing
    for (int k = 0; k < 3; k++) {
        float ref = l->cls_max[k][3] * coupler_fwd_v(l->cls_w[k]);
        if (l->cls_w[k] == 1.0f)
            CHECK(ref < g_brd->ref_floor_v && ref > 0.8f * g_brd->ref_floor_v,
                  "%s board: the trip's floor of %.2f V just above the %.3f V of 1 W into SWR 3", bn,
                  g_brd->ref_floor_v, ref);
    }
}

static void test_25w(void) {
    CHECK(NEAR(coupler_power_w(1.993f), 25.0, 0.05), "2.0 V at the ADC is 25 W");
    CHECK(NEAR(coupler_fwd_v(1.0f), 0.2625, 1e-4), "1 W gives 0.26 V");
    CHECK(NEAR(coupler_fwd_v(0.25f), 0.073, 1e-4) && NEAR(coupler_power_w(0.073f), 0.25, 1e-3),
          "0.25 W gives 73 mV: below 1 W the diodes' knee");
    float full = coupler_fwd_v(25.0f), one = coupler_fwd_v(1.0f);
    CHECK(NEAR(coupler_ref_ratio_typ(one, 2.0f), 0.103, 1e-3), "SWR 2 at 1 W: REF/FWD 0.10");
    CHECK(NEAR(coupler_trip_ratio(full, CPL_TRIP_NORMAL), 0.384, 1e-3), "trip at 0.38 at 25 W");
    CHECK(NEAR(coupler_trip_ratio(one, CPL_TRIP_NORMAL), 0.184, 1e-3), "trip at 0.18 at 1 W");
    CHECK(NEAR(coupler_trip_ratio(full, CPL_TRIP_RELAXED), 0.541, 1e-3), "relaxed trip beyond SWR 3");
}

static void test_5w(void) {
    CHECK(NEAR(coupler_power_w(1.615f), 5.0, 0.01), "1.6 V at the ADC is 5 W on the 5 W board");
    CHECK(NEAR(coupler_fwd_v(1.0f), 0.5485, 1e-4), "1 W gives 0.55 V there, twice that of the 25 W board");
    float full = coupler_fwd_v(5.0f), one = coupler_fwd_v(1.0f);
    CHECK(NEAR(coupler_trip_ratio(full, CPL_TRIP_NORMAL), 0.310, 1e-3), "5 W board: trip at 0.31 at 5 W");
    CHECK(NEAR(coupler_trip_ratio(one, CPL_TRIP_NORMAL), 0.195, 1e-3), "5 W board: trip at 0.20 at 1 W");
    CHECK(NEAR(coupler_trip_ratio(full, CPL_TRIP_RELAXED), 0.456, 1e-3), "5 W board: relaxed trip beyond SWR 3");
}

void test_coupler(void) {
    for (int id = BOARD_NONE + 1; id < BOARD_COUNT; id++) {
        board_use((osw_board_id)id);
        test_board();
    }
    board_use(BOARD_5W);
    test_5w();
    board_use(BOARD_25W);
    test_25w();
}
