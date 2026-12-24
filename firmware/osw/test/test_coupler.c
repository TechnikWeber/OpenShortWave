// Coupler: power, SWR estimates and trip thresholds against coupler25.py.
// SPDX-License-Identifier: MIT
#include "coupler.h"
#include "limits25_tab.h"
#include "test.h"

void test_coupler(void) {
    const float pw[] = {0.1f, 0.25f, 0.5f, 1.0f, 5.0f, 10.0f, 25.0f, 50.0f};
    for (unsigned i = 0; i < sizeof pw / sizeof pw[0]; i++) {
        float v = coupler_fwd_v(pw[i]);
        CHECK(NEAR(coupler_power_w(v), pw[i], 0.01 * pw[i]), "power round trip at %.1f W", pw[i]);
    }
    CHECK(NEAR(coupler_power_w(1.993f), 25.0, 0.05), "2.0 V at the ADC is 25 W");
    CHECK(NEAR(coupler_fwd_v(1.0f), 0.2625, 1e-4), "1 W gives 0.26 V");
    CHECK(NEAR(coupler_fwd_v(0.25f), 0.073, 1e-4) && NEAR(coupler_power_w(0.073f), 0.25, 1e-3),
          "0.25 W gives 73 mV: below 1 W the diodes' knee");
    CHECK(coupler_power_w(0.0f) == 0.0f && coupler_fwd_v(0.0f) == 0.0f, "nothing in, nothing out");

    // the worst SWR a reading allows is never below the SWR that produced it, at any phase
    const float swr[4] = {1.2f, 1.5f, 2.0f, 3.0f};
    for (int k = 0; k < 3; k++) {
        float fwd = coupler_fwd_v(lim_cls_w[k]);
        for (int s = 0; s < 4; s++) {
            float lo = lim_cls_min[k][s], hi = lim_cls_max[k][s];
            for (int j = 0; j <= 4; j++) {
                float r = lo + (hi - lo) * j / 4.0f;
                float est = coupler_swr_max(fwd, r * fwd);
                CHECK(est >= swr[s] - 1e-4f, "%.0f W, SWR %.1f, ratio %.3f: estimate %.2f not below", lim_cls_w[k],
                      swr[s], r, est);
            }
        }
    }
    float fwd25 = coupler_fwd_v(25.0f);
    CHECK(coupler_swr_max(fwd25, 0.003f * fwd25) < 1.2f, "a matched load reads below SWR 1.2");
    CHECK(coupler_swr_max(fwd25, 0.6f * fwd25) == 30.0f, "beyond SWR 3 counts as an open line");
    CHECK(coupler_swr_max(0.01f, 0.01f) == 0.0f, "no forward power, no estimate");
    // between the classes the estimate errs high: 10 W with the ratio of SWR 2 at 25 W
    float fwd10 = coupler_fwd_v(10.0f);
    CHECK(coupler_swr_max(fwd10, 0.2f * fwd10) >= 2.0f, "between classes the smaller minimum counts");

    float t = coupler_swr_typ(fwd25, 0.5f * (lim_cls_min[2][2] + lim_cls_max[2][2]) * fwd25);
    CHECK(NEAR(t, 2.0, 0.01), "display SWR at the middle of the SWR 2 range (%.3f)", t);
    CHECK(coupler_swr_typ(fwd25, 0.9f * fwd25) > 5.0f, "display SWR of an open line is high");

    // the simulator's REF: the ratio of an SWR and back, at any power and SWR
    const float rt_w[] = {0.5f, 1.0f, 2.0f, 5.0f, 12.0f, 25.0f, 40.0f};
    const float rt_swr[] = {1.05f, 1.2f, 1.35f, 1.5f, 2.0f, 2.5f, 3.0f, 4.0f, 8.0f, 30.0f};
    int bad = 0;
    for (unsigned i = 0; i < sizeof rt_w / sizeof rt_w[0]; i++)
        for (unsigned j = 0; j < sizeof rt_swr / sizeof rt_swr[0]; j++) {
            float fv = coupler_fwd_v(rt_w[i]), back = coupler_swr_typ(fv, fv * coupler_ref_ratio_typ(fv, rt_swr[j]));
            if (!NEAR(back, rt_swr[j], 0.002 * rt_swr[j])) {
                if (!bad)
                    CHECK(0, "%.1f W, SWR %.2f: the ratio reads %.3f", rt_w[i], rt_swr[j], back);
                bad++;
            }
        }
    CHECK(bad == 0, "the ratio of an SWR reads as that SWR: %d off", bad);
    CHECK(coupler_ref_ratio_typ(fwd25, 1.0f) == 0.0f, "a matched load: no REF");
    CHECK(NEAR(coupler_ref_ratio_typ(coupler_fwd_v(1.0f), 2.0f), 0.103, 1e-3), "SWR 2 at 1 W: REF/FWD 0.10");

    CHECK(NEAR(coupler_trip_ratio(fwd25, CPL_TRIP_NORMAL), 0.384, 1e-3), "trip at 0.38 at 25 W");
    CHECK(NEAR(coupler_trip_ratio(coupler_fwd_v(1.0f), CPL_TRIP_NORMAL), 0.184, 1e-3), "trip at 0.18 at 1 W");
    CHECK(NEAR(coupler_trip_ratio(fwd25, CPL_TRIP_RELAXED), 0.541, 1e-3), "relaxed trip beyond SWR 3");
    CHECK(coupler_trip_ratio(fwd25, CPL_TRIP_OFF) > 100.0f, "no trip while tuning at 1 W");
}
