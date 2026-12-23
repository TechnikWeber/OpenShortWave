// SPDX-License-Identifier: MIT
#include "anr.h"

#include <math.h>
#include <string.h>

#define PI_D 3.14159265358979323846
#define RISE 1.0114f      // the noise floor's rise per frame: 6 dB/s at 122 frames/s
#define BIAS 2.0f         // the minimum of the smoothed power lies about this far under the noise's mean
#define TONE_SNR 31.6f    // the notch: a peak 15 dB over the noise ...
#define NOTCH_GAIN 0.01f  // ... goes to -40 dB

static float g_win[ANR_N];   // square-root Hann, periodic: sin(pi i / N)
static const float k_floor[4] = {1.0f, 0.316f, 0.178f, 0.1f};   // -10, -15, -20 dB
static const float k_over[4] = {1.0f, 1.0f, 1.4f, 2.0f};

void anr_init(anr_t *a) {
    if (g_win[1] == 0.0f)
        for (int i = 0; i < ANR_N; i++)
            g_win[i] = (float)sin(PI_D * i / ANR_N);
    memset(a, 0, sizeof *a);
}

void anr_set(anr_t *a, int level, bool notch) {
    a->level = level < 0 ? 0 : level > 3 ? 3 : level;
    a->notch = notch;
}

void anr_flush(anr_t *a) {
    memset(a->in, 0, sizeof a->in);
    memset(a->out, 0, sizeof a->out);
    memset(a->tail, 0, sizeof a->tail);
    a->pos = 0;
}

// The k-th smallest of v[0..n) (v is reordered).
static float kth(float *v, int n, int k) {
    int lo = 0, hi = n - 1;
    while (lo < hi) {
        float p = v[(lo + hi) / 2];
        int i = lo, j = hi;
        while (i <= j) {
            while (v[i] < p)
                i++;
            while (v[j] > p)
                j--;
            if (i <= j) {
                float t = v[i];
                v[i++] = v[j];
                v[j--] = t;
            }
        }
        if (k <= j)
            hi = j;
        else if (k >= i)
            lo = i;
        else
            break;
    }
    return v[k];
}

static void frame(anr_t *a) {
    for (int i = 0; i < ANR_N; i++)
        a->buf[i] = (cpx){a->in[i] * g_win[i], 0.0f};
    fft(a->buf, ANR_LOG2);
    bool first = a->frames++ == 0;
    for (int k = 0; k < ANR_K; k++) {   // the power, smoothed, and the noise under it
        float p = a->buf[k].re * a->buf[k].re + a->buf[k].im * a->buf[k].im;
        a->smooth[k] = first ? p : 0.7f * a->smooth[k] + 0.3f * p;
        a->slow[k] = first ? p : 0.9f * a->slow[k] + 0.1f * p;
        if (first || a->smooth[k] < a->noise[k])
            a->noise[k] = a->smooth[k];
        else
            a->noise[k] *= RISE;
    }
    float fl = 0.0f;
    if (a->notch) {   // the noise across the band, for the notch: a carrier has its own bin's noise risen to it
        int m = 0;
        for (int k = 3; k < ANR_K - 3; k++)
            a->gain[m++] = a->noise[k];
        fl = kth(a->gain, m, m / 4) * BIAS;   // the quarter of the bins with the least
    }
    int lv = a->level;
    for (int k = 0; k < ANR_K; k++) {
        float p = a->buf[k].re * a->buf[k].re + a->buf[k].im * a->buf[k].im;
        float nse = a->noise[k] * BIAS + 1e-20f, g = 1.0f;
        if (lv > 0) {   // Wiener, from the a priori SNR
            float n2 = nse * k_over[lv];
            float xi = 0.98f * a->last[k] / n2 + 0.02f * fmaxf(p / n2 - 1.0f, 0.0f);
            g = fmaxf(xi / (1.0f + xi), k_floor[lv]);
        }
        a->last[k] = g * g * p;
        a->gain[k] = g;
        if (a->notch && k > 2 && k < ANR_K - 3) {   // a steady peak far over the noise: a carrier
            float s = a->smooth[k];
            bool peak = s > TONE_SNR * fl && s >= a->smooth[k - 1] && s >= a->smooth[k + 1];
            bool steady = fabsf(s - a->slow[k]) < 0.5f * a->slow[k];
            if (a->steady[k] >= ANR_STEADY)   // notched: held while it stays 9 dB over the noise, speech or not
                a->steady[k] = s > 0.25f * TONE_SNR * fl ? a->steady[k] : 0;
            else
                a->steady[k] = peak && steady ? (uint8_t)(a->steady[k] + 1) : 0;
        } else {
            a->steady[k] = 0;
        }
    }
    if (a->notch)   // the peak and two bins either side, where the window spreads a carrier: 300 Hz
        for (int k = 3; k < ANR_K - 3; k++)
            if (a->steady[k] >= ANR_STEADY)
                for (int j = k - 2; j <= k + 2; j++)
                    a->gain[j] = NOTCH_GAIN;
    for (int k = 0; k < ANR_K; k++) {   // the gains, both halves, and back: real(fft(conj(Y))) / N
        float g = a->gain[k];
        a->buf[k].re *= g;
        a->buf[k].im *= -g;
        if (k > 0 && k < ANR_N / 2) {
            a->buf[ANR_N - k].re *= g;
            a->buf[ANR_N - k].im *= -g;
        }
    }
    fft(a->buf, ANR_LOG2);
    const float s = 1.0f / ANR_N;
    for (int i = 0; i < ANR_H; i++) {
        a->out[i] = a->tail[i] + a->buf[i].re * s * g_win[i];
        a->tail[i] = a->buf[i + ANR_H].re * s * g_win[i + ANR_H];
    }
    memmove(a->in, a->in + ANR_H, ANR_H * sizeof a->in[0]);
}

float anr_push(anr_t *a, float x) {
    a->in[ANR_H + a->pos] = x;
    float y = a->out[a->pos];
    if (++a->pos == ANR_H) {
        a->pos = 0;
        frame(a);
    }
    return y;
}
