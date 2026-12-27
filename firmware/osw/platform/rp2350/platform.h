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

// A DMA ring of 2^bits bytes, aligned to its size for the DMA's address wrap. The linker puts the rings at the start
// of RAM (ld/section_osw_rings.incl), where the alignment costs nothing; there the start-up code does not clear them.
// Without that script they fall into .bss.
#define PLAT_DMA_RING(name, bits) __attribute__((section(".bss.osw_rings." #name), aligned(1u << (bits))))

void plat_init_safe(void);    // first thing after reset: the transmit outputs in their safe state
void plat_init(void);         // buses, ADC, inputs; the clocks for the front buck and the codec wait for hal_supply
void plat_start(void);        // after app_init: the codec, the display with its touch, the screens (the bench: no
                              // codec, the screens without a display); then hal_supply reaches them
void plat_core1_launch(void (*entry)(void));   // core 1 on its stack in main RAM, painted (hal_core1_stack_free)
void plat_core1_tick(void);   // core 1, every millisecond: encoder, tick counter
bool plat_core1_work(void);   // core 1 between its ticks: the codec's frames to the receiver; true if there was work
void plat_usb_background(void);   // after app_init: TinyUSB in a user interrupt from then on (hal_rp2350.c)
void plat_usb_poll(void);     // console and CAT input
void plat_gui_poll(void);     // the display (gui_rp2350.c)
void plat_service(void);      // watchdog, heartbeat LED, a pending reboot
void plat_watchdog_start(void);
void plat_idle(void);         // core 0 while it waits (a display transfer, a delay): the watchdog; USB in app_init
void plat_gui_start(void);    // LVGL and the screens, the display and the touch still without supply (gui_rp2350.c)
void plat_gui_supply(bool on);   // the display module's supply came or went (hal_supply)
void plat_si_bus_recover(void);   // nine clocks and a STOP on the Si5351's bus
void txhw_tick(void);         // core 1, each millisecond: the ADC's stream of the receive time (txhw.c)
void txhw_init(void);         // the transmitter's PIO, DMA channels and interrupt (txhw.c); before hal_adc_v
bool txhw_bus_pio(void);      // the PIO has the Si5351's bus
