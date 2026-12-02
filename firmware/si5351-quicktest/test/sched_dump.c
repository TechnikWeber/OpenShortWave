// Print a schedule exactly as the firmware sends it, without hardware.
// Used by the PC tool's tests (tools/test_qt_analysis.py).
//   ./sched_dump pattern=twotone rate=16000 timing=nullsync [xtal=25000000 f=14200000
//                target=pll fsys=150000000 wave=out.bin]
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "cmdcfg.h"
#include "util.h"

static sched_update ups[1024];
static uint32_t wbuf[1 << 16];

int main(int argc, char **argv) {
    char line[1024] = "";
    for (int i = 1; i < argc; i++) {
        strncat(line, argv[i], sizeof line - strlen(line) - 2);
        strcat(line, " ");
    }
    char tv[8] = "pll", err[160], path[256];
    kv_str(line, "target", tv, sizeof tv);
    si_plan pl;
    if (si_plan_make(&pl, strcmp(tv, "ms") ? SI_TARGET_PLL : SI_TARGET_MS,
                     kv_double(line, "xtal", 25e6), kv_double(line, "f", 14.2e6))) {
        fprintf(stderr, "no frequency plan\n");
        return 1;
    }
    double fsys = kv_double(line, "fsys", 150e6);
    sched_cfg c;
    sched_info in;
    uint32_t clkdiv;
    if (cmd_parse_sched(line, fsys, &c, &clkdiv, err, sizeof err) ||
        sched_build(&c, &pl, ups, 1024, &in, err, sizeof err)) {
        fprintf(stderr, "%s\n", err);
        return 1;
    }
    cmd_print_plan(&pl);
    cmd_print_sched(&c, &pl, ups, &in, clkdiv, fsys, NULL);
    if (kv_str(line, "wave", path, sizeof path)) {
        wave_t w;
        wave_init(&w, wbuf, 1u << 16);
        if (sched_wave(ups, &in, &w)) {
            fprintf(stderr, "waveform too long\n");
            return 1;
        }
        FILE *f = fopen(path, "wb");
        if (!f || fwrite(wbuf, 4, wave_words(&w), f) != wave_words(&w)) {
            fprintf(stderr, "cannot write %s\n", path);
            return 1;
        }
        fclose(f);
    }
    return 0;
}
