// The touch calibration's fit: a panel turned and a little askew against the screen, with and without noise; taps
// that do not span the panel.
// SPDX-License-Identifier: MIT
#include <stdlib.h>

#include "test.h"
#include "touchcal.h"

// The panel of the test: raw X runs down the screen, raw Y across it, both a little askew.
static void panel(double x, double y, int *rx, int *ry) {
    *rx = (int)lround(3900.0 - 10.9 * y + 0.35 * x);
    *ry = (int)lround(300.0 + 7.05 * x - 0.25 * y);
}

void test_touchcal(void) {
    static const int k_pts[4][2] = {{40, 40}, {440, 40}, {440, 280}, {40, 280}};
    touchcal_pt p[4];
    for (int i = 0; i < 4; i++) {
        p[i].x = k_pts[i][0];
        p[i].y = k_pts[i][1];
        panel(p[i].x, p[i].y, &p[i].rx, &p[i].ry);
    }
    int32_t t[6];
    float err = -1.0f;
    CHECK(touchcal_fit(p, 4, t, &err) && err <= 1.0f, "four taps: fitted, %.2f px off at the crosses", err);
    int worst = 0;
    for (int y = 0; y < 320; y += 16)
        for (int x = 0; x < 480; x += 16) {
            int rx, ry, sx, sy;
            panel(x, y, &rx, &ry);
            touchcal_map(t, rx, ry, &sx, &sy);
            int d = abs(sx - x) + abs(sy - y);
            worst = d > worst ? d : worst;
        }
    CHECK(worst <= 2, "the whole screen within %d px (x + y)", worst);

    // a shaky finger: up to 12 raw counts (about 1.5 px) at each cross
    static const int k_noise[4][2] = {{12, -7}, {-9, 11}, {5, 12}, {-12, -4}};
    for (int i = 0; i < 4; i++) {
        p[i].rx += k_noise[i][0];
        p[i].ry += k_noise[i][1];
    }
    CHECK(touchcal_fit(p, 4, t, &err) && err > 0.0f && err < 4.0f, "with noise: %.2f px off at the crosses", err);

    // taps that do not span the panel
    CHECK(!touchcal_fit(p, 2, t, &err), "two taps are not enough");
    touchcal_pt line[3] = {{1000, 1000, 40, 40}, {2000, 2000, 240, 160}, {3000, 3000, 440, 280}};
    CHECK(!touchcal_fit(line, 3, t, &err), "three taps in a line");
    touchcal_pt same[4] = {{2048, 2048, 40, 40}, {2048, 2048, 440, 40}, {2048, 2048, 440, 280}, {2048, 2048, 40, 280}};
    CHECK(!touchcal_fit(same, 4, t, &err), "a panel that reads the same everywhere");
}
