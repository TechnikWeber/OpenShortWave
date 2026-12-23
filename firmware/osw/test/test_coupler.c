// Coupler: power, SWR estimates and trip thresholds against coupler25.py.
// SPDX-License-Identifier: MIT
#include "coupler.h"
#include "limits25_tab.h"
#include "test.h"

void test_coupler(void) {
    const float pw[] = {0.5f, 1.0f, 5.0f, 10.0f, 25.0f, 50.0f};
    for (unsigned i = 0; i < sizeof pw / sizeof pw[0]; i++) {
        float v = coupler_fwd_v(pw[i]);
        CHECK(NEAR(coupler_power_w(v), pw[i], 0.01 * pw[i]), "power round trip at %.1f W", pw[i]);
    }
    CHECK(NEAR(coupler_power_w(1.993f), 25.0, 0.05), "2.0 V at the ADC is 25 W");
    CHECK(NEAR(coupler_fwd_v(1.0f), 0.2625, 1e-4), "1 W gives 0.26 V");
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

    CHECK(NEAR(coupler_trip_ratio(fwd25, CPL_TRIP_NORMAL), 0.384, 1e-3), "trip at 0.38 at 25 W");
    CHECK(NEAR(coupler_trip_ratio(coupler_fwd_v(1.0f), CPL_TRIP_NORMAL), 0.184, 1e-3), "trip at 0.18 at 1 W");
    CHECK(NEAR(coupler_trip_ratio(fwd25, CPL_TRIP_RELAXED), 0.541, 1e-3), "relaxed trip beyond SWR 3");
    CHECK(coupler_trip_ratio(fwd25, CPL_TRIP_OFF) > 100.0f, "no trip while tuning at 1 W");
}
