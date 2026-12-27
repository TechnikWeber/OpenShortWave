// The coupler as the firmware sees it, see coupler.h. The numbers come from limits_tab.c.
// SPDX-License-Identifier: MIT
#include "coupler.h"

#include <math.h>
#include <stdbool.h>

#include "boards.h"
#include "util.h"

#define FWD_MIN_V 0.05f

// Above the knee of the diodes FWD is nearly linear in the square root of the power, so the table is
// interpolated in sqrt(P).
float coupler_power_w(float fwd_v) {
    if (!(fwd_v > 0.0f))
        return 0.0f;
    const lim_tab *l = g_brd->lim;
    const int n = LIM_NFWD;
    int i = 1;
    while (i < n - 1 && fwd_v > l->fwd_v[i])
        i++;
    float s0 = sqrtf(l->fwd_w[i - 1]), s1 = sqrtf(l->fwd_w[i]);
    float t = (fwd_v - l->fwd_v[i - 1]) / (l->fwd_v[i] - l->fwd_v[i - 1]);
    float s = s0 + t * (s1 - s0);   // extrapolates beyond the last point
    return s > 0.0f ? s * s : 0.0f;
}

float coupler_fwd_v(float p_w) {
    if (!(p_w > 0.0f))
        return 0.0f;
    float s = sqrtf(p_w);
    const lim_tab *l = g_brd->lim;
    const int n = LIM_NFWD;
    int i = 1;
    while (i < n - 1 && s > sqrtf(l->fwd_w[i]))
        i++;
    float s0 = sqrtf(l->fwd_w[i - 1]), s1 = sqrtf(l->fwd_w[i]);
    float t = (s - s0) / (s1 - s0);
    return l->fwd_v[i - 1] + t * (l->fwd_v[i] - l->fwd_v[i - 1]);
}

// Index of the power classes (1, 5 and 25 W; 0.25, 1 and 5 W on the 5 W board) around fwd_v: lo and hi, equal outside
// the table, and the position t between them.
static void classes(float fwd_v, int *lo, int *hi, float *t) {
    float v[3];
    for (int k = 0; k < 3; k++)
        v[k] = coupler_fwd_v(g_brd->lim->cls_w[k]);
    if (fwd_v <= v[0]) {
        *lo = *hi = 0;
        *t = 0.0f;
    } else if (fwd_v >= v[2]) {
        *lo = *hi = 2;
        *t = 0.0f;
    } else {
        int k = fwd_v <= v[1] ? 0 : 1;
        *lo = k;
        *hi = k + 1;
        *t = (fwd_v - v[k]) / (v[k + 1] - v[k]);
    }
}

float coupler_swr_max(float fwd_v, float ref_v) {
    if (!(fwd_v >= FWD_MIN_V))
        return 0.0f;
    int lo, hi;
    float t;
    classes(fwd_v, &lo, &hi, &t);
    const lim_tab *l = g_brd->lim;
    // the least ratio of each SWR, the smaller of the two classes: the estimate errs high
    float m[5] = {0.0f};
    for (int s = 0; s < 4; s++)
        m[s + 1] = osw_minf(l->cls_min[lo][s], l->cls_min[hi][s]);
    float max3 = osw_minf(l->cls_max[lo][3], l->cls_max[hi][3]);
    float r = ref_v > 0.0f ? ref_v / fwd_v : 0.0f;
    if (r > max3)
        return 30.0f;
    static const float swr[5] = {1.0f, 1.2f, 1.5f, 2.0f, 3.0f};
    int i = 4;   // the highest SWR whose least ratio is at most r: at 0.25 W on the 5 W board SWR 1.2 may give no REF
    while (i > 0 && m[i] > r)
        i--;
    return i == 4 ? swr[4] : swr[i] + (r - m[i]) / (m[i + 1] - m[i]) * (swr[i + 1] - swr[i]);
}

// The middle of each SWR's range of REF/FWD at fwd_v, between the classes: SWR 1 (0), 1.2, 1.5, 2 and 3.
static void mid_ratios(float fwd_v, float mid[5]) {
    int lo, hi;
    float t;
    classes(fwd_v, &lo, &hi, &t);
    const lim_tab *l = g_brd->lim;
    mid[0] = 0.0f;
    for (int s = 0; s < 4; s++) {
        float a = 0.5f * (l->cls_min[lo][s] + l->cls_max[lo][s]);
        float b = 0.5f * (l->cls_min[hi][s] + l->cls_max[hi][s]);
        mid[s + 1] = a + t * (b - a);
    }
}

static const float k_swr5[5] = {1.0f, 1.2f, 1.5f, 2.0f, 3.0f};

float coupler_swr_typ(float fwd_v, float ref_v) {
    if (!(fwd_v >= FWD_MIN_V))
        return 0.0f;
    float mid[5];
    mid_ratios(fwd_v, mid);
    float r = ref_v > 0.0f ? ref_v / fwd_v : 0.0f;
    if (r >= mid[4]) {
        // beyond the computed range: the textbook SWR of the ratio, scaled to meet SWR 3 at mid[4]
        float g = osw_minf(0.5f * r / mid[4], 0.97f);
        return (1.0f + g) / (1.0f - g);
    }
    return osw_interp(mid, k_swr5, 5, r);
}

float coupler_ref_ratio_typ(float fwd_v, float swr) {
    if (!(swr > 1.0f))
        return 0.0f;
    float mid[5];
    mid_ratios(fwd_v, mid);
    if (swr >= 3.0f)   // beyond the tables, as coupler_swr_typ reads it: 0.5 r / mid[4] is the reflection
        return 2.0f * mid[4] * osw_minf((swr - 1.0f) / (swr + 1.0f), 0.97f);
    return osw_interp(k_swr5, mid, 5, swr);
}

float coupler_trip_ratio(float fwd_v, cpl_trip_level level) {
    if (level == CPL_TRIP_OFF)
        return 1e9f;
    int lo, hi;
    float t;
    classes(fwd_v, &lo, &hi, &t);
    const lim_tab *l = g_brd->lim;
    bool relaxed = level == CPL_TRIP_RELAXED;
    float a = relaxed ? l->cls_max[lo][3] : l->cls_thr23[lo];
    float b = relaxed ? l->cls_max[hi][3] : l->cls_thr23[hi];
    return a + t * (b - a);
}
