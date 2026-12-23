// SPDX-License-Identifier: MIT
#include "touchcal.h"

#include <math.h>

#define SCALE 1000.0   // the raw readings, less their mean, divided by this: the normal equations stay well scaled

// a x = b for a 3 x 3 matrix, Gauss with pivoting; false if singular
static bool solve3(const double a[3][3], const double b[3], double x[3]) {
    double m[3][4];
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++)
            m[i][j] = a[i][j];
        m[i][3] = b[i];
    }
    for (int c = 0; c < 3; c++) {
        int p = c;
        for (int r = c + 1; r < 3; r++)
            if (fabs(m[r][c]) > fabs(m[p][c]))
                p = r;
        if (fabs(m[p][c]) < 1e-6)
            return false;
        for (int j = 0; j < 4; j++) {
            double t = m[c][j];
            m[c][j] = m[p][j];
            m[p][j] = t;
        }
        for (int r = 0; r < 3; r++) {
            if (r == c)
                continue;
            double f = m[r][c] / m[c][c];
            for (int j = c; j < 4; j++)
                m[r][j] -= f * m[c][j];
        }
    }
    for (int i = 0; i < 3; i++)
        x[i] = m[i][3] / m[i][i];
    return true;
}

static bool to_fixed(double v, int32_t *t) {
    double f = v * 65536.0;
    if (!(fabs(f) < 2147483647.0))
        return false;
    *t = (int32_t)lround(f);
    return true;
}

bool touchcal_fit(const touchcal_pt *p, int n, int32_t t[6], float *err_px) {
    if (n < 3)
        return false;
    double mx = 0.0, my = 0.0;
    for (int i = 0; i < n; i++) {
        mx += p[i].rx;
        my += p[i].ry;
    }
    mx /= n;
    my /= n;
    // the normal equations of x = A u + B v + C (and y the same), u and v the scaled raw readings
    double a[3][3] = {{0}}, bx[3] = {0}, by[3] = {0};
    for (int i = 0; i < n; i++) {
        double r[3] = {(p[i].rx - mx) / SCALE, (p[i].ry - my) / SCALE, 1.0};
        for (int j = 0; j < 3; j++) {
            for (int k = 0; k < 3; k++)
                a[j][k] += r[j] * r[k];
            bx[j] += r[j] * p[i].x;
            by[j] += r[j] * p[i].y;
        }
    }
    double cx[3], cy[3];
    if (!solve3(a, bx, cx) || !solve3(a, by, cy))
        return false;
    // back to the raw readings: x = (A / s) rx + (B / s) ry + C - (A mx + B my) / s
    double k[6] = {cx[0] / SCALE, cx[1] / SCALE, cx[2] - (cx[0] * mx + cx[1] * my) / SCALE,
                   cy[0] / SCALE, cy[1] / SCALE, cy[2] - (cy[0] * mx + cy[1] * my) / SCALE};
    if (fabs(k[0] * k[4] - k[1] * k[3]) < 1e-6)   // squeezed into a line: the panel did not follow the taps
        return false;
    int32_t r[6];
    for (int i = 0; i < 6; i++)
        if (!to_fixed(k[i], &r[i]))
            return false;
    float worst = 0.0f;
    for (int i = 0; i < n; i++) {
        int x, y;
        touchcal_map(r, p[i].rx, p[i].ry, &x, &y);
        float d = hypotf((float)(x - p[i].x), (float)(y - p[i].y));
        worst = d > worst ? d : worst;
    }
    for (int i = 0; i < 6; i++)
        t[i] = r[i];
    if (err_px)
        *err_px = worst;
    return true;
}

void touchcal_map(const int32_t t[6], int rx, int ry, int *x, int *y) {
    int64_t sx = (int64_t)t[0] * rx + (int64_t)t[1] * ry + t[2];
    int64_t sy = (int64_t)t[3] * rx + (int64_t)t[4] * ry + t[5];
    *x = (int)((sx + (sx >= 0 ? 32768 : -32768)) / 65536);   // rounded
    *y = (int)((sy + (sy >= 0 ? 32768 : -32768)) / 65536);
}
