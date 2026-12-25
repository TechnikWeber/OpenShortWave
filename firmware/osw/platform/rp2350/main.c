// OSW firmware on the RP2350: core 0 runs the console, CAT, housekeeping and the display, and USB in an interrupt of
// its own (hal_rp2350.c, plat_usb_background: the sound card wants a packet every millisecond); core 1 runs the
// 1 kHz tick of the transmit protection and the encoder, and between the ticks the transmit chain (tx_work: the PWM's
// and the PIO's rings) and the receiver (the codec's I/Q to rx_iq, the audio back to the codec). The transmitter's
// fast checks interrupt core 1 every 8 us (txhw.c).
// SPDX-License-Identifier: MIT
#include "pico/flash.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "tusb.h"

#include "app.h"
#include "hal.h"
#include "platform.h"

static volatile bool g_ready;   // core 1 starts the protection's tick once app_init is done

static void core1_main(void) {
    flash_safe_execute_core_init();   // a flash write on core 0 parks this core in RAM meanwhile
    uint64_t next = time_us_64() + 1000u;
    for (;;) {
        if ((int64_t)(time_us_64() - next) >= 0) {   // the tick first; a late one runs at once
            next += 1000u;
            hal_mark(1, MARK_C1_TICK);
            if (g_ready)
                app_fast_tick();
            hal_mark(1, MARK_C1_PLAT);
            plat_core1_tick();
            hal_mark(1, MARK_C1_WORK);
        } else if (!g_ready || !plat_core1_work()) {   // the receiver works in chunks of 1 ms at most
            tight_loop_contents();
        }
    }
}

int main(void) {
    plat_init_safe();
    plat_init();
    multicore_launch_core1(core1_main);
    tusb_init();
    app_init(PLAT_BENCH);
    plat_start();
    g_ready = true;
    plat_watchdog_start();
    plat_usb_background();
    for (;;) {   // the marks say where it was if the watchdog resets it (info: before_reset)
        hal_mark(0, MARK_C0_USB_POLL);
        plat_usb_poll();
        hal_mark(0, MARK_C0_APP);
        app_poll();
        hal_mark(0, MARK_C0_GUI);
        plat_gui_poll();
        hal_mark(0, MARK_C0_SERVICE);
        plat_service();
    }
}
