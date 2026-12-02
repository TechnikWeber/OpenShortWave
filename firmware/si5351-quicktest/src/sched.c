// Update schedules, see sched.h.
// SPDX-License-Identifier: MIT
#include "sched.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define PI_D 3.14159265358979323846
#define TWO_PI (2.0 * PI_D)
#define MAX_TIMES 1024

double sched_wrap(double p) {
    double r = fmod(PI_D - p, TWO_PI);
    if (r < 0)
        r += TWO_PI;
    return PI_D - r;
}

double sched_target_phase(const sched_cfg *c, double t) {
    double tt = t + c->t_off;
    switch (c->pattern) {
    case PAT_TWOTONE: {
        double a1 = TWO_PI * c->f1 * tt, a2 = TWO_PI * c->f2 * tt;
        return atan2(sin(a1) + sin(a2), cos(a1) + cos(a2));
    }
    case PAT_FM:
        return c->beta * sin(TWO_PI * c->fm * tt);
    default:
        return 0.0;
    }
}

static void sort_d(double *v, int n) {
    for (int i = 1; i < n; i++) {
        double x = v[i];
        int j = i - 1;
        while (j >= 0 && v[j] > x) {
            v[j + 1] = v[j];
            j--;
        }
        v[j + 1] = x;
    }
}

// Ideal update instants in [0, period). Returns their number or -1.
static int update_times(const sched_cfg *c, double *tau, char *err, int errlen) {
    const double P = c->period_s;
    if (c->pattern == PAT_STEPS) {
        if (c->n_steps < 2 || (c->n_steps & 1) || c->n_steps > MAX_TIMES) {
            snprintf(err, errlen, "steps pattern needs an even number of steps");
            return -1;
        }
        for (int i = 0; i < c->n_steps; i++)
            tau[i] = i * P / c->n_steps;
        return c->n_steps;
    }
    if (c->rate <= 0) {
        snprintf(err, errlen, "update rate must be positive");
        return -1;
    }
    const double Ts = 1.0 / c->rate;
    if (c->timing == TIM_NULLSYNC && c->pattern == PAT_TWOTONE && c->f2 != c->f1) {
        // envelope |cos(pi d (t + t_off))| is zero at t = (k + 1/2)/d - t_off
        const double d = fabs(c->f2 - c->f1);
        if (1.0 / d < 2.0 * Ts) {
            snprintf(err, errlen, "envelope nulls closer than two update intervals");
            return -1;
        }
        static double tn[MAX_TIMES];   // static: the Pico stack is small
        int nn = 0;
        long k0 = (long)floor(c->t_off * d - 0.5) - 1;
        for (long k = k0; nn < MAX_TIMES; k++) {
            double t = (k + 0.5) / d - c->t_off;
            if (t >= P)
                break;
            if (t >= 0)
                tn[nn++] = t;
        }
        int n = 0;
        for (int i = 0; i < nn; i++) {
            double ta = tn[i], tb = (i + 1 < nn) ? tn[i + 1] : tn[0] + P;
            double s = ta + Ts / 2, e = tb - Ts / 2;
            int nint = (int)floor((e - s) / Ts + 1e-9);
            if (nint < 1)
                nint = 1;
            if (n + 1 + nint > MAX_TIMES) {
                snprintf(err, errlen, "too many updates");
                return -1;
            }
            tau[n++] = ta - Ts / 2;
            for (int j = 0; j < nint; j++)
                tau[n++] = s + j * (e - s) / nint;
        }
        for (int i = 0; i < n; i++) {
            tau[i] = fmod(tau[i], P);
            if (tau[i] < 0)
                tau[i] += P;
        }
        sort_d(tau, n);
        return n;
    }
    double mf = P * c->rate;
    int m = (int)floor(mf + 0.5);
    if (fabs(mf - m) > 1e-6 || m < 2 || m > MAX_TIMES) {
        snprintf(err, errlen, "rate x period must be a whole number of updates (2..%d)", MAX_TIMES);
        return -1;
    }
    for (int i = 0; i < m; i++)
        tau[i] = i * Ts;
    return m;
}

int sched_build(const sched_cfg *c, const si_plan *pl, sched_update *up, int max_up,
                sched_info *info, char *err, int errlen) {
    memset(info, 0, sizeof *info);
    err[0] = 0;
    const double P = c->period_s;
    double ps = P / c->step_s;
    uint32_t pst = (uint32_t)floor(ps + 0.5);
    if (pst < 16 || fabs(ps - pst) > 1e-6) {
        snprintf(err, errlen, "period is not a whole number of waveform steps");
        return -1;
    }
    info->period_steps = pst;
    info->loop_periods = 1;
    while ((info->loop_periods * (uint64_t)pst) % 16u)
        info->loop_periods *= 2;

    static double tau[MAX_TIMES];
    int n = update_times(c, tau, err, errlen);
    if (n < 0)
        return -1;
    if (n > max_up) {
        snprintf(err, errlen, "too many updates (%d > %d)", n, max_up);
        return -1;
    }
    // commit points on the waveform grid (an instant that rounds to the period
    // end wraps to step 0, so sort again after rounding)
    for (int i = 0; i < n; i++) {
        double s = floor(tau[i] / c->step_s + 0.5);
        tau[i] = fmod(s, (double)pst);
    }
    sort_d(tau, n);
    for (int i = 0; i < n; i++) {
        up[i].commit = (uint32_t)tau[i];
        up[i].t = up[i].commit * c->step_s;
    }
    for (int i = 1; i < n; i++)
        if (up[i].commit <= up[i - 1].commit) {
            snprintf(err, errlen, "two updates fall on the same waveform step");
            return -1;
        }

    // closed phase loop
    const double fc = pl->f0_hz;
    double phi = (c->pattern == PAT_STEPS) ? 0.0 : sched_target_phase(c, up[0].t);
    double maxdev = 0;
    for (int i = 0; i < n; i++) {
        double tn = (i + 1 < n) ? up[i + 1].t : up[0].t + P;
        double dt = tn - up[i].t;
        double f;
        if (c->pattern == PAT_STEPS)
            f = (i & 1) ? 0.0 : c->step_hz;
        else
            f = sched_wrap(sched_target_phase(c, tn) - phi) / (TWO_PI * dt);
        uint32_t b;
        if (si_b_for_freq(pl, fc + f, &b)) {
            snprintf(err, errlen, "frequency offset %.0f Hz is outside the update range", f);
            return -1;
        }
        double fr = si_freq_for_b(pl, b) - fc;
        up[i].b = b;
        up[i].f_off = fr;
        up[i].phi = phi;
        up[i].tgt = (c->pattern == PAT_STEPS) ? phi : sched_target_phase(c, up[i].t);
        if (fabs(fr) > maxdev)
            maxdev = fabs(fr);
        phi += TWO_PI * fr * dt;
    }
    info->max_dev_hz = maxdev;

    // register bytes
    const uint8_t base = si_update_base(pl);
    uint8_t prev[8], r[8];
    si_update_regs(pl, up[n - 1].b, prev);
    memcpy(info->init_regs, prev, 8);
    for (int i = 0; i < n; i++) {
        si_update_regs(pl, up[i].b, r);
        int k;
        if (c->write == WR_FIXED) {
            k = c->first_reg - base;
            if (k < 0 || k > 7) {
                snprintf(err, errlen, "first register must be %u..%u", base, base + 7);
                return -1;
            }
            for (int j = 0; j < k; j++)
                if (r[j] != info->init_regs[j]) {
                    snprintf(err, errlen, "register %d changes too; use write=auto or first=%d",
                             base + j, base + j);
                    return -1;
                }
        } else {
            k = 7;
            for (int j = 0; j < 8; j++)
                if (r[j] != prev[j]) {
                    k = j;
                    break;
                }
        }
        up[i].first_reg = (uint8_t)(base + k);
        up[i].ndata = (uint8_t)(8 - k);
        memcpy(up[i].data, r + k, 8 - k);
        info->bytes_hist[8 - k]++;
        memcpy(prev, r, 8);
    }

    // transfer timing: each transfer ends its last ACK at the commit point
    int64_t st0 = 0, end_prev = 0;
    uint32_t mingap = UINT32_MAX;
    for (int i = 0; i < n; i++) {
        int nb = 2 + up[i].ndata;
        int64_t s = (int64_t)up[i].commit - (int64_t)wave_commit_offset(nb);
        int64_t e = s + wave_xfer_steps(nb);
        if (i == 0) {
            st0 = s;
        } else {
            if (s < end_prev) {
                snprintf(err, errlen,
                         "update %d does not fit: %.1f us between updates, transfer needs %.1f us",
                         i, (up[i].t - up[i - 1].t) * 1e6, wave_xfer_steps(nb) * c->step_s * 1e6);
                return -1;
            }
            if ((uint64_t)(s - end_prev) < mingap)
                mingap = (uint32_t)(s - end_prev);
        }
        up[i].start = (uint32_t)(s - st0);       // buffer coordinates, made relative below
        end_prev = e;
    }
    if (end_prev > st0 + (int64_t)pst) {
        snprintf(err, errlen, "the last update of the period overlaps the first one");
        return -1;
    }
    if ((uint64_t)(st0 + pst - end_prev) < mingap)
        mingap = (uint32_t)(st0 + pst - end_prev);
    info->min_gap_steps = mingap;
    info->origin = (int32_t)st0;
    for (int i = 0; i < n; i++)
        up[i].commit = (uint32_t)((int64_t)up[i].commit - st0);
    info->n = n;
    return 0;
}

int sched_wave(const sched_update *up, const sched_info *info, wave_t *w) {
    uint8_t bytes[10];
    w->n_steps = 0;
    for (int p = 0; p < info->loop_periods; p++) {
        uint32_t off = (uint32_t)p * info->period_steps;
        for (int i = 0; i < info->n; i++) {
            bytes[0] = SI5351_ADDR << 1;
            bytes[1] = up[i].first_reg;
            memcpy(bytes + 2, up[i].data, up[i].ndata);
            if (wave_idle_until(w, off + up[i].start))
                return -1;
            if (wave_xfer(w, bytes, 2 + up[i].ndata))
                return -1;
        }
    }
    return wave_idle_until(w, (uint32_t)info->loop_periods * info->period_steps);
}
