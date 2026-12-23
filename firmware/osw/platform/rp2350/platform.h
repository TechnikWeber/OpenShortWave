// What main.c needs from hal_rp2350.c beyond hal.h.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#ifdef OSW_BENCH
#define PLAT_BENCH true
#else
#define PLAT_BENCH false
#endif

void plat_init_safe(void);   // first thing after reset: the transmit outputs in their safe state
void plat_init(void);        // buses, ADC, clocks, inputs
void plat_core1_tick(void);  // core 1, every millisecond: encoder, tick counter
void plat_usb_poll(void);    // console and CAT input
void plat_service(void);     // watchdog, heartbeat LED, a pending reboot
void plat_watchdog_start(void);
