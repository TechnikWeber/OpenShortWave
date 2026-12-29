// Minimal test framework of the PC tests.
// SPDX-License-Identifier: MIT
#pragma once
#include <math.h>
#include <stdio.h>

extern int t_fails, t_checks;

#define CHECK(cond, ...)                                     \
    do {                                                     \
        t_checks++;                                          \
        if (!(cond)) {                                       \
            t_fails++;                                       \
            printf("FAIL %s:%d: ", __FILE__, __LINE__);      \
            printf(__VA_ARGS__);                             \
            printf("\n");                                    \
        }                                                    \
    } while (0)

#define NEAR(a, b, tol) (fabs((double)(a) - (double)(b)) <= (double)(tol))

void test_si5351(void);
void test_bands(void);
void test_coupler(void);
void test_paheat(void);
void test_txguard(void);
void test_keys(void);
void test_console(void);
void test_settings(void);
void test_evlog(void);
void test_radio(void);
void test_app(void);
void test_dsp(void);
void test_rxdsp(void);
void test_gui(void);
void test_touchcal(void);
void test_uac(void);
void test_txdsp(void);
void test_tx(void);
void test_txcal(void);
void test_follow(void);
void test_followswr(void);   // on demand only
void test_knob(void);
void test_hold(void);
void test_holdswr(void);     // on demand only
void test_speech(void);
void test_mem(void);
void test_cwdec(void);
void test_wspr(void);
void test_ana(void);
void test_ft8(void);
void test_ft8wf(void);   // on demand only
void test_ft8tx(void);
void test_sstv(void);
void test_sstvrx(void);
void test_sstvtx(void);
void test_pics(void);
void test_paint(void);
void test_sstvsnr(void);   // on demand only
