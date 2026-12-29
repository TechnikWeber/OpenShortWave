// PC tests of the hardware-independent firmware: run all, print a summary, fail on any failed check.
//   cmake -S firmware/osw -B build/osw-host -G Ninja -DOSW_HOST=ON && cmake --build build/osw-host
//   ctest --test-dir build/osw-host --output-on-failure
// SPDX-License-Identifier: MIT
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "sim.h"
#include "test.h"

int t_fails, t_checks;

static const struct {
    const char *name;
    void (*fn)(void);
    bool on_demand;   // only when named: a study, too long for every run
} k_tests[] = {
    {"si5351", test_si5351},     {"bands", test_bands}, {"coupler", test_coupler},
    {"paheat", test_paheat},     {"txguard", test_txguard}, {"keys", test_keys},
    {"console", test_console},   {"settings", test_settings}, {"evlog", test_evlog},
    {"radio", test_radio},       {"app", test_app}, {"dsp", test_dsp},
    {"rxdsp", test_rxdsp},       {"gui", test_gui},         {"touchcal", test_touchcal},
    {"uac", test_uac},           {"txdsp", test_txdsp},     {"tx", test_tx},
    {"txcal", test_txcal},       {"follow", test_follow},   {"knob", test_knob},
    {"hold", test_hold},
    {"speech", test_speech},
    {"mem", test_mem},
    {"cwdec", test_cwdec},
    {"wspr", test_wspr},
    {"ana", test_ana},
    {"ft8", test_ft8},
    {"ft8tx", test_ft8tx},
    {"sstv", test_sstv},
    {"sstvrx", test_sstvrx},
    {"sstvtx", test_sstvtx},
    {"pics", test_pics},
    {"paint", test_paint},
    {"ft8wf", test_ft8wf, true},
    {"sstvsnr", test_sstvsnr, true},
    {"followswr", test_followswr, true},
    {"holdswr", test_holdswr, true},
};

int main(int argc, char **argv) {
    if (argc > 1 && !strcmp(argv[1], "--list")) {   // the groups of every run, for running them side by side (the CI)
        for (unsigned i = 0; i < sizeof k_tests / sizeof k_tests[0]; i++)
            if (!k_tests[i].on_demand)
                printf("%s\n", k_tests[i].name);
        return 0;
    }
    for (unsigned i = 0; i < sizeof k_tests / sizeof k_tests[0]; i++) {
        if (argc > 1 ? strcmp(argv[1], k_tests[i].name) != 0 : k_tests[i].on_demand)
            continue;
        int f0 = t_fails, c0 = t_checks;
        uint32_t l0 = sim_lock_errors(NULL);
        k_tests[i].fn();
        const char *lw;
        uint32_t l1 = sim_lock_errors(&lw);
        CHECK(l1 == l0, "hal_lock in %s: %u times where the RP2350 could not take it; the last: %s", k_tests[i].name,
              (unsigned)(l1 - l0), lw);
        printf("%-10s %4d checks, %d failed\n", k_tests[i].name, t_checks - c0, t_fails - f0);
    }
    printf("%d checks, %d failed\n", t_checks, t_fails);
    if (!t_checks)
        fprintf(stderr, "no group \"%s\"\n", argc > 1 ? argv[1] : "");
    return t_fails || !t_checks ? 1 : 0;
}
