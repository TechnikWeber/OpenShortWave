// OSW firmware on the RP2350: core 0 runs USB, the console, CAT and housekeeping; core 1 runs the 1 kHz tick of
// the transmit protection and the encoder.
// SPDX-License-Identifier: MIT
#include "pico/flash.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "tusb.h"

#include "app.h"
#include "platform.h"

static volatile bool g_ready;   // core 1 starts the protection's tick once app_init is done

static void core1_main(void) {
    flash_safe_execute_core_init();   // a flash write on core 0 parks this core in RAM meanwhile
    uint64_t next = time_us_64();
    for (;;) {
        next += 1000u;
        while ((int64_t)(time_us_64() - next) < 0)
            tight_loop_contents();
        if (g_ready)
            app_fast_tick();
        plat_core1_tick();
    }
}

int main(void) {
    plat_init_safe();
    plat_init();
    multicore_launch_core1(core1_main);
    tusb_init();
    app_init(PLAT_BENCH);
    g_ready = true;
    plat_watchdog_start();
    for (;;) {
        tud_task();
        plat_usb_poll();
        app_poll();
        plat_service();
    }
}
