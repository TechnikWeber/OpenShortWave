// SPDX-License-Identifier: MIT
#include "spectrum.h"

#include <math.h>
#include <string.h>

#define PI_D 3.14159265358979323846

void spec_init(spectrum_t *s, int avg) {
    memset(s, 0, sizeof *s);
    double sum = 0.0, sum2 = 0.0;
    for (int i = 0; i < SPEC_N; i++) {   // 4-term Blackman-Harris, periodic
        double a = 2.0 * PI_D * i / SPEC_N;
        double w = 0.35875 - 0.48829 * cos(a) + 0.14128 * cos(2.0 * a) - 0.01168 * cos(3.0 * a);
        s->win[i] = (float)w;
        sum += w;
        sum2 += w * w;
    }
    s->qa = 1.0f;
    s->norm = (float)(1.0 / (sum * sum));
    s->enbw = (float)(SPEC_N * sum2 / (sum * sum));
    for (int i = 0; i < SPEC_N; i++) {
        s->pw[i] = 1e-15f;
        s->db[i] = -150.0f;
    }
    spec_set_avg(s, avg);
}

void spec_set_avg(spectrum_t *s, int avg) {
    s->avg = avg < 1 ? 1 : avg > 32 ? 32 : avg;
}

void spec_set_iq(spectrum_t *s, float qa, float qb) {
    s->qa = qa;
    s->qb = qb;
}

static void finish_fft(spectrum_t *s) {
    for (int i = 0; i < SPEC_N; i++) {
        float x = s->buf[i].re, y = s->buf[i].im;
        s->buf[i].re = x * s->win[i];
        s->buf[i].im = (s->qa * y + s->qb * x) * s->win[i];
    }
    fft(s->buf, SPEC_LOG2);
    for (int k = 0; k < SPEC_N; k++) {   // fftshift: 0 Hz to the middle
        cpx v = s->buf[k];
        s->acc[(k + SPEC_N / 2) & (SPEC_N - 1)] += v.re * v.re + v.im * v.im;
    }
    s->nacc++;
}

bool spec_push(spectrum_t *s, const cpx *iq, int n) {
    bool line = false;
    while (n > 0) {
        int take = SPEC_N - s->fill;
        if (take > n)
            take = n;
        memcpy(&s->buf[s->fill], iq, (size_t)take * sizeof *iq);
        s->fill += take;
        iq += take;
        n -= take;
        if (s->fill < SPEC_N)
            break;
        s->fill = 0;
        finish_fft(s);
        if (s->nacc >= s->avg) {
            float k = s->norm / (float)s->nacc;
            for (int i = 0; i < SPEC_N; i++) {
                float p = s->acc[i] * k + 1e-15f;   // 1e-15: -150 dBFS, below anything real
                if (!(p >= 1e-15f))                  // NaN from a bad input: the floor
                    p = 1e-15f;
                s->pw[i] = p;
                s->db[i] = 10.0f * log10f(p);
                s->acc[i] = 0.0f;
            }
            s->nacc = 0;
            s->lines++;
            line = true;
        }
    }
    return line;
}

float spec_band_dbfs(const spectrum_t *s, float f0, float f1, float fs) {
    float hz = spec_bin_hz(fs);
    if (f1 < f0) {
        float t = f0;
        f0 = f1;
        f1 = t;
    }
    int k0 = (int)lroundf(f0 / hz) + SPEC_N / 2, k1 = (int)lroundf(f1 / hz) + SPEC_N / 2;
    if (k0 < 0)
        k0 = 0;
    if (k1 > SPEC_N - 1)
        k1 = SPEC_N - 1;
    double p = 0.0;
    for (int k = k0; k <= k1; k++)
        p += s->pw[k];
    return 10.0f * log10f((float)(p / s->enbw) + 1e-15f);
}
