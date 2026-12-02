// Command parsing and JSON output, see cmdcfg.h.
// SPDX-License-Identifier: MIT
#include "cmdcfg.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "util.h"

uint32_t cmd_clkdiv(double f_sys, double speed_hz) {
    double d = floor(f_sys / (5.0 * speed_hz) + 0.5);
    if (d < 1)
        d = 1;
    if (d > 65535)
        d = 65535;
    return (uint32_t)d;
}

int cmd_parse_sched(const char *line, double f_sys, sched_cfg *c, uint32_t *clkdiv,
                    char *err, int errlen) {
    char v[24];
    memset(c, 0, sizeof *c);
    c->pattern = PAT_TWOTONE;
    if (kv_str(line, "pattern", v, sizeof v)) {
        if (!strcmp(v, "twotone"))
            c->pattern = PAT_TWOTONE;
        else if (!strcmp(v, "fm"))
            c->pattern = PAT_FM;
        else if (!strcmp(v, "steps"))
            c->pattern = PAT_STEPS;
        else {
            snprintf(err, errlen, "unknown pattern '%s' (twotone, fm, steps)", v);
            return -1;
        }
    }
    c->f1 = kv_double(line, "f1", 700.0);
    c->f2 = kv_double(line, "f2", 1900.0);
    c->fm = kv_double(line, "fm", 1000.0);
    c->beta = kv_double(line, "beta", 2.405);
    c->step_hz = kv_double(line, "df", 1000.0);
    c->n_steps = (int)kv_long(line, "n", 16);
    double pdef = (c->pattern == PAT_STEPS) ? 9.6 : 10.0;
    c->period_s = kv_double(line, "period_ms", pdef) * 1e-3;
    c->rate = kv_double(line, "rate", 16000.0);
    c->timing = TIM_UNIFORM;
    if (kv_str(line, "timing", v, sizeof v)) {
        if (!strcmp(v, "nullsync"))
            c->timing = TIM_NULLSYNC;
        else if (strcmp(v, "uniform")) {
            snprintf(err, errlen, "unknown timing '%s' (uniform, nullsync)", v);
            return -1;
        }
    }
    c->t_off = kv_double(line, "toff_us", 0.0) * 1e-6;
    c->write = WR_AUTO;
    if (kv_str(line, "write", v, sizeof v)) {
        if (!strcmp(v, "fixed"))
            c->write = WR_FIXED;
        else if (strcmp(v, "auto")) {
            snprintf(err, errlen, "unknown write mode '%s' (auto, fixed)", v);
            return -1;
        }
    }
    c->first_reg = (int)kv_long(line, "first", 30);
    double speed = kv_double(line, "speed", 1e6);
    if (speed < 10e3 || speed > 5e6) {
        snprintf(err, errlen, "speed must be 10 kHz .. 5 MHz");
        return -1;
    }
    *clkdiv = cmd_clkdiv(f_sys, speed);
    c->step_s = *clkdiv / f_sys;
    return 0;
}

void cmd_print_plan(const si_plan *pl) {
    printf("{\"type\":\"plan\",\"target\":\"%s\",\"xtal\":%.17g,\"f0_req\":%.17g,\"f0\":%.17g,"
           "\"vco\":%.17g,\"pll\":[%lu,%lu,%lu],\"ms\":[%lu,%lu,%lu],\"b0\":%lu,\"lsb_hz\":%.17g,"
           "\"base\":%u}\n",
           pl->target == SI_TARGET_PLL ? "pll" : "ms", pl->xtal_hz, pl->f0_req_hz, pl->f0_hz,
           pl->vco_hz, (unsigned long)pl->pll_a, (unsigned long)pl->pll_b, (unsigned long)pl->pll_c,
           (unsigned long)pl->ms_a, (unsigned long)pl->ms_b, (unsigned long)pl->ms_c,
           (unsigned long)pl->b0, pl->lsb_hz, si_update_base(pl));
}

static const char *pat_name(sched_pattern p) {
    return p == PAT_TWOTONE ? "twotone" : p == PAT_FM ? "fm" : "steps";
}

void cmd_print_sched(const sched_cfg *c, const si_plan *pl, const sched_update *up,
                     const sched_info *in, uint32_t clkdiv, double f_sys, const char *extra) {
    printf("{\"type\":\"sched\",\"pattern\":\"%s\",\"f1\":%.10g,\"f2\":%.10g,\"fm\":%.10g,"
           "\"beta\":%.10g,\"df\":%.10g,\"nsteps\":%d,\"period_s\":%.10g,\"rate\":%.10g,"
           "\"timing\":\"%s\",\"toff_s\":%.10g,\"write\":\"%s\",\"first\":%d,",
           pat_name(c->pattern), c->f1, c->f2, c->fm, c->beta, c->step_hz, c->n_steps,
           c->period_s, c->rate, c->timing == TIM_NULLSYNC ? "nullsync" : "uniform", c->t_off,
           c->write == WR_FIXED ? "fixed" : "auto", c->first_reg);
    printf("\"speed\":%.10g,\"clkdiv\":%lu,\"f_sys\":%.17g,\"step_s\":%.17g,"
           "\"period_steps\":%lu,\"loop_periods\":%d,\"origin\":%ld,\"n\":%d,"
           "\"max_dev_hz\":%.6f,\"min_gap_steps\":%lu,\"bytes_hist\":[",
           f_sys / (5.0 * clkdiv), (unsigned long)clkdiv, f_sys, c->step_s,
           (unsigned long)in->period_steps, in->loop_periods, (long)in->origin, in->n,
           in->max_dev_hz, (unsigned long)in->min_gap_steps);
    for (int i = 0; i <= 8; i++)
        printf(i ? ",%d" : "%d", in->bytes_hist[i]);
    printf("],\"init_regs\":[");
    for (int i = 0; i < 8; i++)
        printf(i ? ",%u" : "%u", in->init_regs[i]);
    printf("],\"plan\":{\"target\":\"%s\",\"xtal\":%.17g,\"f0\":%.17g,\"vco\":%.17g,"
           "\"pll\":[%lu,%lu,%lu],\"ms\":[%lu,%lu,%lu],\"b0\":%lu,\"lsb_hz\":%.17g,\"base\":%u},",
           pl->target == SI_TARGET_PLL ? "pll" : "ms", pl->xtal_hz, pl->f0_hz, pl->vco_hz,
           (unsigned long)pl->pll_a, (unsigned long)pl->pll_b, (unsigned long)pl->pll_c,
           (unsigned long)pl->ms_a, (unsigned long)pl->ms_b, (unsigned long)pl->ms_c,
           (unsigned long)pl->b0, pl->lsb_hz, si_update_base(pl));
    if (extra && extra[0])
        printf("%s,", extra);
    printf("\"updates\":[");
    for (int i = 0; i < in->n; i++)
        printf("%s[%lu,%lu,%u,%u,%lu,%.9f,%.12f,%.12f]", i ? "," : "",
               (unsigned long)up[i].commit, (unsigned long)up[i].start, up[i].first_reg,
               up[i].ndata, (unsigned long)up[i].b, up[i].f_off, up[i].phi, up[i].tgt);
    printf("]}\n");
}
