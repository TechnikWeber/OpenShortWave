// hal.h on the RP2350 (OSW v0.4, or the bench Pico 2 with OSW_BENCH).
//
//   Si5351 bus   bit-banged on GP18/GP19 (bench: GP2/GP3); the board's pull-ups R201/R202, the module's on the bench.
//                Both pin pairs belong to I2C1, as do GP6/GP7, so the hardware block serves only the main bus.
//                While the transmitter runs, a PIO has these pins for the phase updates (txhw.c).
//   main bus     I2C1 on GP6/GP7 at 400 kHz: TCA9555, ADS1115, PCM3060, SC18IS606
//   encoder      GP16/GP17, polled every millisecond by core 1
//   codec        PCM3060 over I2C1, its I/Q and audio by a PIO and DMA (codec.c); core 1 runs the receiver
//   display      ST7796S on SPI0 with DMA (lcd.c), its touch through the SC18IS606 (touch.c), LVGL (gui_rp2350.c);
//                the bench runs all of it but the pins and the touch, without a display
//   flash        settings and calibration in four sectors 64 KiB below the end of the flash, then the QSO log (32
//                KiB); the last 16 KiB stay free (the RP2350-E10 workaround block of UF2 files can land in the last
//                page). Below them the voice memories (512 KiB), below those the SSTV pictures (1476 KiB); the program
//                ends below all of it
//   transmitter  txhw.c: the envelope's PWM, the PIO, the ADC's stream and the fast checks
// SPDX-License-Identifier: MIT
#include <stdarg.h>
#include <string.h>

#include "hardware/adc.h"
#include "hardware/clocks.h"
#include "hardware/flash.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/irq.h"
#include "hardware/pwm.h"
#include "hardware/structs/m33_eppb.h"
#include "hardware/structs/nvic.h"
#include "hardware/structs/scb.h"
#include "hardware/watchdog.h"
#include "pico/bootrom.h"
#include "hardware/sync.h"
#include "pico/flash.h"
#include "pico/multicore.h"
#include "pico/stdlib.h"
#include "pico/unique_id.h"
#include "tusb.h"

#include "app.h"
#include "board.h"
#include "codec.h"
#include "hal.h"
#include "lcd.h"
#include "platform.h"
#include "tx.h"
#include "usb_audio.h"

#ifdef OSW_BENCH
#define SI_SDA 2
#define SI_SCL 3
#else
#define SI_SDA GP_SI_SDA
#define SI_SCL GP_SI_SCL
#endif

#define I2C_HZ 400000u
#define I2C_TIMEOUT_US 3000u
#define SI_HALF_CYCLES 190u   // 1.3 us at 150 MHz: about 300 kHz with the edges
#define STORE_OFFSET (PICO_FLASH_SIZE_BYTES - 64u * 1024u)
#define CON_ITF 0
#define CAT_ITF 1

extern char __flash_binary_end;

static spin_lock_t *g_lock;   // hal_lock: never with the interrupts off, the trip interrupt of core 1 must run
static volatile uint32_t g_core1_ticks;
static volatile int32_t g_enc;
static uint8_t g_enc_state;
static uint32_t g_wd_seen;
static bool g_wd_on;
static bool g_watchdog_reset;
static uint32_t g_last[2];   // the watchdog's scratch registers 0 and 1 as the last reset left them (hal_mark)
static uint32_t g_reboot_at;
static uint32_t g_usb_off_at, g_usb_on_at;   // usb card: off the bus, then on again
static bool g_reboot_bootsel;
static volatile bool g_con_dtr, g_con_hello;   // the USB interrupt sets them
static uint32_t g_led_t;
static bool g_supply;    // the 13.8 V are there (hal_supply)
static bool g_started;   // plat_start is done: the codec and the display follow hal_supply at once
static app_noinit __uninitialized_ram(g_noinit);

// ---------------------------------------------------------------- what stopped a core
// A panic (the SDK's and TinyUSB's, PICO_PANIC_FUNCTION) or a fault: the core notes where, in RAM that a reset leaves
// alone, and restarts the radio at once. A hang: core 1 sees that core 0 has not fed the watchdog for HANG_MS and rings
// a doorbell that is core 0's NMI, which comes even with its interrupts off or in a fault; the NMI notes where core 0
// was, four times 0.1 s apart, before the watchdog restarts the radio. hal_get_info gives it after the restart.
#define STOP_MAGIC 0x0573C0DEu
#define HANG_MS 550u   // of the watchdog's 1000 ms
typedef struct {
    uint32_t magic, kind, core, n;
    uint32_t pc[4], lr, arg, text;
} stop_rec;
static stop_rec __uninitialized_ram(g_stop);
static stop_rec g_stop_last;   // as the last reset left it
static int g_bell = -1;        // the doorbell of core 0's NMI

void osw_panic(const char *fmt, ...) __attribute__((noreturn));
void osw_fault(const uint32_t *frame) __attribute__((noreturn));
void osw_nmi(const uint32_t *frame);

static void stop_note(uint32_t kind, uint32_t pc, uint32_t lr, uint32_t arg, uint32_t text) {
    g_stop.kind = kind;
    g_stop.core = get_core_num();
    g_stop.n = 1;
    g_stop.pc[0] = pc;
    g_stop.lr = lr;
    g_stop.arg = arg;
    g_stop.text = text;
    g_stop.magic = STOP_MAGIC;
}

static void __attribute__((noreturn)) stop_restart(void) {
    watchdog_reboot(0, 0, 0);   // the reset leaves the transmitter off (R205 holds GP_PA_EN_N high)
    for (;;)
        tight_loop_contents();
}

// The SDK's panic, entered with the caller's return address in LR (PICO_PANIC_FUNCTION_DOES_NOT_RETURN).
void osw_panic(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    uint32_t a = va_arg(ap, uint32_t);   // its first value, if it has one
    va_end(ap);
    stop_note(HAL_STOP_PANIC, (uint32_t)(uintptr_t)__builtin_return_address(0), 0, a, (uint32_t)(uintptr_t)fmt);
    stop_restart();
}

// The fault and the NMI find what they interrupted on the stack that was in use: MSP or PSP, by EXC_RETURN's bit 2.
// They stay in the flash: in RAM they would move the start of .bss over an 8 kB boundary (the DMA rings' alignment)
// and lose the 8 kB; core 1 never rings while a flash write runs (it waits in RAM then).
void __attribute__((naked)) isr_hardfault(void) {
    __asm volatile("tst lr, #4\n\t"
                   "ite eq\n\t"
                   "mrseq r0, msp\n\t"
                   "mrsne r0, psp\n\t"
                   "movw r1, #:lower16:osw_fault\n\t"
                   "movt r1, #:upper16:osw_fault\n\t"
                   "bx r1\n\t");
}

void __attribute__((used)) osw_fault(const uint32_t *frame) {
    stop_note(HAL_STOP_FAULT, frame[6], frame[5], (scb_hw->hfsr & 0xFFFF0000u) | (scb_hw->cfsr & 0xFFFFu), 0);
    stop_restart();
}

void __attribute__((naked)) isr_nmi(void) {
    __asm volatile("tst lr, #4\n\t"
                   "ite eq\n\t"
                   "mrseq r0, msp\n\t"
                   "mrsne r0, psp\n\t"
                   "movw r1, #:lower16:osw_nmi\n\t"
                   "movt r1, #:upper16:osw_nmi\n\t"
                   "bx r1\n\t");   // LR still holds EXC_RETURN: osw_nmi returns from the NMI
}

void __attribute__((used)) osw_nmi(const uint32_t *frame) {
    if (g_bell >= 0)
        sio_hw->doorbell_in_clr = 1u << g_bell;
    if (g_stop.magic != STOP_MAGIC || g_stop.kind != HAL_STOP_HANG) {
        g_stop.kind = HAL_STOP_HANG;
        g_stop.core = 0;
        g_stop.n = 0;
        g_stop.lr = frame[5];
        g_stop.arg = watchdog_hw->scratch[0];   // core 0's step and its time (hal_mark)
        g_stop.text = 0;
        g_stop.magic = STOP_MAGIC;
    }
    if (g_stop.n < 4)
        g_stop.pc[g_stop.n++] = frame[6];
}

// Core 1, each millisecond: core 0 has not fed the watchdog for HANG_MS; its NMI notes where it is, 0.1 s apart.
static void hang_watch(void) {
    static uint32_t next;
    static uint8_t rung;
    if (!g_wd_on || g_bell < 0)
        return;
    if (watchdog_get_time_remaining_ms() > 1000u - HANG_MS) {
        rung = 0;
        return;
    }
    if (rung < 4 && (int32_t)(g_core1_ticks - next) >= 0) {
        rung++;
        next = g_core1_ticks + 100u;
        multicore_doorbell_set_other_core((uint)g_bell);
    }
}

// ---------------------------------------------------------------- set-up
// ---------------------------------------------------------------- the stacks
// Core 0's is both scratch banks, 8 kB from 0x20080000 (PICO_STACK_SIZE; CMakeLists.txt moves SCRATCH_Y down over
// SCRATCH_X): the display's redraw goes deep, and the USB interrupts run on this stack wherever they stop the main loop
// (plat_usb_background). Core 1's 4 kB are in main RAM. Each is painted before its core uses it (core 0's by
// plat_init_safe, under its frame), and info says how much of each nothing has reached since (stack_free,
// core1_stack_free). The stack guard (MSPLIM) stops a core at the bottom of its own stack.
extern uint32_t __StackBottom;
#define STACK_PAINT 0x5AC0FFEEu
#define CORE1_STACK 4096u

static uint32_t __attribute__((aligned(32))) g_core1_stack[CORE1_STACK / 4];

static void __attribute__((noinline)) stack_paint(void) {
    uint32_t *sp;
    __asm volatile("mov %0, sp" : "=r"(sp));
    for (uint32_t *p = &__StackBottom; p < sp - 16; p++)
        *p = STACK_PAINT;
}

static uint32_t stack_unused(const volatile uint32_t *p, uint32_t bytes) {   // the painted words at its bottom
    uint32_t n = 0;
    while (n < bytes / 4 && p[n] == STACK_PAINT)
        n++;
    return 4 * n;
}

uint32_t hal_stack_free(void) {
    return stack_unused(&__StackBottom, PICO_STACK_SIZE);
}

uint32_t hal_core1_stack_free(void) {
    return stack_unused(g_core1_stack, CORE1_STACK);
}

void plat_core1_launch(void (*entry)(void)) {
    for (uint32_t i = 0; i < CORE1_STACK / 4; i++)
        g_core1_stack[i] = STACK_PAINT;
    multicore_launch_core1_with_stack(entry, g_core1_stack, CORE1_STACK);
}

void plat_init_safe(void) {
    stack_paint();
    if (g_stop.magic == STOP_MAGIC && g_stop.kind >= HAL_STOP_PANIC && g_stop.kind <= HAL_STOP_HANG && g_stop.n <= 4)
        g_stop_last = g_stop;   // what stopped a core before this start
    g_stop.magic = 0;
    g_last[0] = watchdog_hw->scratch[0];   // where the cores were when the reset came (hal_mark)
    g_last[1] = watchdog_hw->scratch[1];
    watchdog_hw->scratch[0] = watchdog_hw->scratch[1] = 0;
    gpio_init(GP_PA_EN_N);   // R205 holds it high through reset; keep it there
    gpio_put(GP_PA_EN_N, 1);
    gpio_set_dir(GP_PA_EN_N, GPIO_OUT);
    gpio_init(GP_ENV_PWM_H);
    gpio_put(GP_ENV_PWM_H, 0);
    gpio_set_dir(GP_ENV_PWM_H, GPIO_OUT);
    gpio_init(GP_ENV_PWM_L);
    gpio_put(GP_ENV_PWM_L, 0);
    gpio_set_dir(GP_ENV_PWM_L, GPIO_OUT);
}

static void input_pullup(uint pin) {
    gpio_init(pin);
    gpio_set_dir(pin, GPIO_IN);
    gpio_pull_up(pin);
}

static void si_bus_recover(void);

// ---------------------------------------------------------------- the 13.8 V
#ifndef OSW_BENCH
static void out_low(uint pin) {
    gpio_init(pin);   // an input at first, its latch low
    gpio_set_dir(pin, GPIO_OUT);
}

static void supply_clocks(bool on) {
    if (!on) {
        out_low(GP_CLK_5VF);
        out_low(GP_CODEC_SCKI);
        return;
    }
    // clock of the front buck U107: 150 MHz / 70 = 2.1429 MHz, its harmonics fall between the bands
    uint slice = pwm_gpio_to_slice_num(GP_CLK_5VF);
    pwm_set_wrap(slice, CLK_5VF_TOP);
    pwm_set_chan_level(slice, pwm_gpio_to_channel(GP_CLK_5VF), (CLK_5VF_TOP + 1) / 2);
    pwm_set_enabled(slice, true);
    gpio_set_function(GP_CLK_5VF, GPIO_FUNC_PWM);

    // system clock of the codec: USB PLL 48 MHz / 2 = 24 MHz on GPOUT0. After its supply the codec counts 1024 of them
    // (43 us) before it listens.
    clock_gpio_init(GP_CODEC_SCKI, CLOCKS_CLK_GPOUT0_CTRL_AUXSRC_VALUE_CLKSRC_PLL_USB, 2);
    hal_delay_ms(2);
}
#endif

static void supply_devices(void) {
#ifndef OSW_BENCH
    if (g_supply)
        codec_start();
    else
        codec_stop();
#endif
    plat_gui_supply(g_supply);
}

void hal_supply(bool on) {
    g_supply = on;
#ifndef OSW_BENCH
    supply_clocks(on);
#endif
    if (g_started)
        supply_devices();
}

void plat_init(void) {
    g_watchdog_reset = watchdog_enable_caused_reboot();
    g_lock = spin_lock_init((uint)spin_lock_claim_unused(true));

    // a doorbell from core 1 is core 0's NMI: where core 0 hangs (what stopped a core)
    g_bell = multicore_doorbell_claim_unused(0x3u, false);
    if (g_bell >= 0) {
        multicore_doorbell_clear_current_core((uint)g_bell);
        eppb_hw->nmi_mask[0] |= 1u << SIO_IRQ_BELL;
    }

    // heartbeat LED of the Pico 2 module
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);

    // jacks and encoder
    input_pullup(GP_PTT_N);
    input_pullup(GP_KEY_N);
    input_pullup(GP_KEY2_N);
    input_pullup(GP_ENC_A);
    input_pullup(GP_ENC_B);

    // main bus
    i2c_init(i2c1, I2C_HZ);
    gpio_set_function(GP_I2C_SDA, GPIO_FUNC_I2C);
    gpio_set_function(GP_I2C_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(GP_I2C_SDA);
    gpio_pull_up(GP_I2C_SCL);

    // Si5351 bus: SIO, output latch low; direction out pulls a line low, direction in releases it
    gpio_init(SI_SDA);
    gpio_init(SI_SCL);
    gpio_pull_up(SI_SDA);
    gpio_pull_up(SI_SCL);
    si_bus_recover();

    // ADC: microphone, forward and reflected detector, chip temperature
    adc_init();
    adc_gpio_init(GP_MIC_ADC);
    adc_gpio_init(GP_FWD_ADC);
    adc_gpio_init(GP_REF_ADC);
    adc_set_temp_sensor_enabled(true);
    txhw_init();

#ifndef OSW_BENCH
    supply_clocks(false);   // until app_init has read VIN_SENSE; the display's pins stay inputs until lcd_init
#endif
}

void plat_start(void) {
    usb_audio_init();   // the bench too: a test tone to the PC, the PC's level (usb status)
#ifndef OSW_BENCH
    codec_init();
#endif
    plat_gui_start();   // the bench too, without a display: its pixels go nowhere (lcd.c), screenshots work
    g_started = true;
    supply_devices();   // app_init has found the 13.8 V, or not
}

bool plat_core1_work(void) {   // the transmit chain first: its PWM ring must never run dry
    if (tx_work())
        return true;
#ifdef OSW_BENCH
    return false;
#else
    return codec_work();
#endif
}

void plat_watchdog_start(void) {
    g_wd_seen = g_core1_ticks;
    watchdog_enable(1000, true);
    g_wd_on = true;
}

// Feed the watchdog only while core 1 keeps ticking: a hung core 1 (the transmit protection) resets the radio.
static void watchdog_feed(void) {
    uint32_t t = g_core1_ticks;
    if (g_wd_on && t != g_wd_seen) {
        g_wd_seen = t;
        watchdog_update();
        if (g_stop.kind == HAL_STOP_HANG)   // core 0 went on: no hang
            g_stop.magic = 0;
    }
}

static const int8_t k_qdec[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};

void plat_core1_tick(void) {
    uint8_t s = (uint8_t)((gpio_get(GP_ENC_A) ? 2u : 0u) | (gpio_get(GP_ENC_B) ? 1u : 0u));
    g_enc += k_qdec[(g_enc_state << 2) | s];
    g_enc_state = s;
    g_core1_ticks++;
    watchdog_hw->scratch[1] = (watchdog_hw->scratch[1] & 0xFF000000u) | (g_core1_ticks & 0xFFFFFFu);
    hang_watch();
    txhw_tick();
}

// ---------------------------------------------------------------- USB in the background
// TinyUSB runs in a user interrupt of the lowest priority, which TinyUSB's own interrupt sets pending after each event
// (as the pico-sdk's stdio_usb does it): the sound card's isochronous endpoints want their next packet within the
// millisecond, and the main loop takes longer at times (the FT8 decoder's steps of 3 ms, the display's bands, usb
// status measuring the PC's audio for 3 ms). A packet missed is a millisecond of silence in the PC's recording, or a
// gap in the audio the radio sends (found on the bench Pico, HISTORY.md z10). The main loop calls TinyUSB only with
// that interrupt held off (usb_lock): TinyUSB's mutexes would wait forever for code the interrupt has stopped, and core 0
// holding hal_lock must not stop for it either. Held off, the interrupt stays pending and runs at usb_unlock: that
// writes the NVIC itself, since irq_set_enabled clears what is pending (the first try lost the PC's request for the
// configuration, and the PC gave up on the Pico). Should a kick still go missing, the main loop gives one after 2 ms
// without (plat_service). Until plat_usb_background, during app_init, the waits run TinyUSB themselves (usb_now).
// Core 0 only.
static int g_usb_irq = -1;           // the user interrupt, once the background runs
static int g_usb_held;               // usb_lock's depth
static volatile uint32_t g_usb_ran;  // when usb_worker last ran (time_us_32)

static void usb_worker(void) {
    g_usb_ran = time_us_32();
    usb_audio_task();   // the receiver's audio into TinyUSB's FIFO, before the next packet is made of it
    tud_task();
}

static void usb_kick(void) {   // after TinyUSB's handler (dcd_rp2040.c): its events wait in the queue
    irq_set_pending((uint)g_usb_irq);
}

static void usb_lock(void) {
    if (g_usb_irq >= 0 && g_usb_held++ == 0) {
        nvic_hw->icer[g_usb_irq / 32] = 1u << (g_usb_irq % 32);
        __dsb();
        __isb();
    }
}

static void usb_unlock(void) {
    if (g_usb_irq >= 0 && --g_usb_held == 0)
        nvic_hw->iser[g_usb_irq / 32] = 1u << (g_usb_irq % 32);   // what came meanwhile runs now
}

static void usb_now(void) {   // a wait before the background runs
    if (g_usb_irq < 0) {
        usb_audio_task();
        tud_task();
    }
}

void plat_usb_background(void) {
    int n = user_irq_claim_unused(true);
    irq_set_exclusive_handler((uint)n, usb_worker);
    irq_set_priority((uint)n, PICO_LOWEST_IRQ_PRIORITY);
    g_usb_irq = n;   // before usb_kick can run
    irq_add_shared_handler(USBCTRL_IRQ, usb_kick, PICO_SHARED_IRQ_HANDLER_LOWEST_ORDER_PRIORITY);
    irq_set_enabled((uint)n, true);
    irq_set_pending((uint)n);   // what came in since the last wait
}

// ---------------------------------------------------------------- USB serial ports
static void cdc_write(uint8_t itf, const char *s, size_t n) {
    usb_lock();
    bool up = tud_mounted(), listening = up && tud_cdc_n_connected(itf);
    usb_unlock();
    if (!up)
        return;
    uint32_t t0 = time_us_32();
    while (n) {
        usb_lock();
        uint32_t w = tud_cdc_n_write(itf, s, (uint32_t)n);
        if (w < n)
            tud_cdc_n_write_flush(itf);
        usb_unlock();
        s += w;
        n -= w;
        if (n) {
            if (!listening || time_us_32() - t0 > 200000u)   // nobody reads: drop the rest
                return;
            usb_now();   // else the USB interrupt sends it meanwhile
            watchdog_feed();
        }
    }
    usb_lock();
    tud_cdc_n_write_flush(itf);
    usb_unlock();
}

void tud_cdc_line_state_cb(uint8_t itf, bool dtr, bool rts) {
    (void)rts;
    if (itf == CON_ITF) {
        if (dtr && !g_con_dtr)
            g_con_hello = true;   // greet from the main loop, not from inside the USB stack
        g_con_dtr = dtr;
    }
}

void plat_usb_poll(void) {
    char buf[64];
    if (g_con_hello) {
        g_con_hello = false;
        if (!cons_json(&g_app.con)) {
            static const char hello[] = "\r\nOpenShortWave " OSW_FW_VERSION " - help lists the commands\r\n";
            cdc_write(CON_ITF, hello, sizeof hello - 1);
            cons_prompt(&g_app.con);
        }
    }
    usb_lock();
    uint32_t n = tud_cdc_n_available(CON_ITF) ? tud_cdc_n_read(CON_ITF, buf, sizeof buf) : 0;
    usb_unlock();
    if (n)
        app_con_input(buf, n);
    usb_lock();
    n = tud_cdc_n_available(CAT_ITF) ? tud_cdc_n_read(CAT_ITF, buf, sizeof buf) : 0;
    usb_unlock();
    if (n)
        app_cat_input(buf, n);
}

void hal_con_write(const char *s, size_t n) {
    cdc_write(CON_ITF, s, n);
}

void hal_cat_write(const char *s, size_t n) {
    cdc_write(CAT_ITF, s, n);
}

bool hal_con_connected(void) {
    usb_lock();
    bool c = tud_mounted() && tud_cdc_n_connected(CON_ITF);
    usb_unlock();
    return c;
}

void plat_service(void) {
    watchdog_feed();
    if (g_usb_irq >= 0 && time_us_32() - g_usb_ran > 2000u)
        irq_set_pending((uint)g_usb_irq);   // a kick gone missing must not stop USB
    uint32_t now = hal_ms();
    if (now - g_led_t >= 500u) {   // heartbeat
        g_led_t = now;
        gpio_xor_mask(1u << PICO_DEFAULT_LED_PIN);
    }
    if (g_usb_off_at && (int32_t)(now - g_usb_off_at) >= 0) {   // usb card: the PC must enumerate the radio anew
        g_usb_off_at = 0;
        usb_lock();
        usb_audio_stop();
        tud_disconnect();
        usb_unlock();
        g_usb_on_at = now + 500u;
        if (!g_usb_on_at)
            g_usb_on_at = 1;
    }
    if (g_usb_on_at && (int32_t)(now - g_usb_on_at) >= 0) {
        g_usb_on_at = 0;
        usb_lock();
        usb_desc_card_reset();   // the descriptors take the card the settings ask for now
        tud_connect();
        usb_unlock();
    }
    if (g_reboot_at && (int32_t)(now - g_reboot_at) >= 0) {
        hal_tx_safe();
#ifndef OSW_BENCH
        lcd_idle();      // the display has no CS: never reset it in the middle of a byte
        codec_quiet();
#endif
        if (g_reboot_bootsel)
            reset_usb_boot(0, 0);
        watchdog_reboot(0, 0, 0);
        for (;;)
            tight_loop_contents();
    }
}

// ---------------------------------------------------------------- time
uint32_t hal_ms(void) {
    return to_ms_since_boot(get_absolute_time());
}

uint64_t hal_us(void) {
    return time_us_64();
}

void hal_delay_ms(uint32_t ms) {
    uint32_t t0 = hal_ms();
    bool core0 = get_core_num() == 0;   // USB belongs to core 0
    while (hal_ms() - t0 < ms) {
        if (core0)
            plat_idle();
        else
            tight_loop_contents();
    }
}

void plat_idle(void) {
    usb_now();
    watchdog_feed();
}

// ---------------------------------------------------------------- Si5351 bus, bit-banged
static inline void si_delay(void) {
    busy_wait_at_least_cycles(SI_HALF_CYCLES);
}

static inline void sda_low(void) {
    gpio_set_dir(SI_SDA, GPIO_OUT);
}

static inline void sda_release(void) {
    gpio_set_dir(SI_SDA, GPIO_IN);
}

static inline void scl_low(void) {
    gpio_set_dir(SI_SCL, GPIO_OUT);
}

static inline void scl_release(void) {
    gpio_set_dir(SI_SCL, GPIO_IN);
    for (int i = 0; i < 200 && !gpio_get(SI_SCL); i++)   // let the pull-up finish the edge
        busy_wait_at_least_cycles(15);
}

static void si_start(void) {
    sda_release();
    scl_release();
    si_delay();
    sda_low();
    si_delay();
    scl_low();
    si_delay();
}

static void si_stop(void) {
    sda_low();
    si_delay();
    scl_release();
    si_delay();
    sda_release();
    si_delay();
}

static bool si_out(uint8_t b) {
    for (int i = 7; i >= 0; i--) {
        if (b & (1u << i))
            sda_release();
        else
            sda_low();
        si_delay();
        scl_release();
        si_delay();
        scl_low();
    }
    sda_release();
    si_delay();
    scl_release();
    si_delay();
    bool ack = !gpio_get(SI_SDA);
    scl_low();
    si_delay();
    return ack;
}

static uint8_t si_in(bool ack) {
    uint8_t b = 0;
    sda_release();
    for (int i = 0; i < 8; i++) {
        si_delay();
        scl_release();
        si_delay();
        b = (uint8_t)((b << 1) | (gpio_get(SI_SDA) ? 1u : 0u));
        scl_low();
    }
    if (ack)
        sda_low();
    si_delay();
    scl_release();
    si_delay();
    scl_low();
    sda_release();
    si_delay();
    return b;
}

// Nine clocks free a slave that holds SDA low after an interrupted transfer, then a STOP.
static void si_bus_recover(void) {
    sda_release();
    for (int i = 0; i < 9; i++) {
        scl_low();
        si_delay();
        scl_release();
        si_delay();
    }
    si_stop();
}

void plat_si_bus_recover(void) {
    si_bus_recover();
}

bool hal_si_write(uint8_t reg, const uint8_t *data, int n) {
    if (txhw_bus_pio())   // the transmitter's PIO has the bus
        return false;
    si_start();
    bool ok = si_out((uint8_t)(SI5351_ADDR << 1)) && si_out(reg);
    for (int i = 0; ok && i < n; i++)
        ok = si_out(data[i]);
    si_stop();
    return ok;
}

bool hal_si_read(uint8_t reg, uint8_t *data, int n) {
    if (txhw_bus_pio())
        return false;
    si_start();
    bool ok = si_out((uint8_t)(SI5351_ADDR << 1)) && si_out(reg);
    if (ok) {
        si_start();   // repeated start
        ok = si_out((uint8_t)((SI5351_ADDR << 1) | 1u));
        for (int i = 0; ok && i < n; i++)
            data[i] = si_in(i < n - 1);
    }
    si_stop();
    return ok;
}

bool hal_si_probe(uint8_t addr) {
    if (txhw_bus_pio())
        return false;
    si_start();
    bool ack = si_out((uint8_t)(addr << 1));
    si_stop();
    return ack;
}

// ---------------------------------------------------------------- main bus
bool hal_i2c_write(uint8_t addr, const uint8_t *data, int n) {
    return i2c_write_timeout_us(i2c1, addr, data, (size_t)n, false, I2C_TIMEOUT_US) == n;
}

bool hal_i2c_write_read(uint8_t addr, const uint8_t *w, int wn, uint8_t *r, int rn) {
    if (i2c_write_timeout_us(i2c1, addr, w, (size_t)wn, true, I2C_TIMEOUT_US) != wn)
        return false;
    return i2c_read_timeout_us(i2c1, addr, r, (size_t)rn, false, I2C_TIMEOUT_US) == rn;
}

bool hal_i2c_probe(uint8_t addr) {
    uint8_t d;
    return i2c_read_timeout_us(i2c1, addr, &d, 1, false, I2C_TIMEOUT_US) == 1;
}

// ---------------------------------------------------------------- inputs
bool hal_ptt(void) {
    return !gpio_get(GP_PTT_N);
}

bool hal_key(int n) {
    return !gpio_get(n ? GP_KEY2_N : GP_KEY_N);
}

int32_t hal_enc_count(void) {
    return g_enc;
}

// ---------------------------------------------------------------- storage
const void *hal_slot(int slot) {
    return (const void *)(XIP_BASE + STORE_OFFSET + (uint32_t)(slot & 3) * FLASH_SECTOR_SIZE);
}

typedef struct {
    uint32_t off;
    const uint8_t *data;   // whole pages, from RAM
    size_t n;
    const uint8_t *tail;   // the last part of a page, padded with 0xFF
    bool erase;            // the sector at off first
} flash_job;

static void flash_do(void *p) {
    const flash_job *j = p;
#ifndef OSW_BENCH
    codec_quiet();   // core 1 is parked now: the DAC's ring would play its last 11 ms over and over
#endif
    if (j->erase)
        flash_range_erase(j->off, FLASH_SECTOR_SIZE);
    if (j->n)
        flash_range_program(j->off, j->data, j->n);
    if (j->tail)
        flash_range_program(j->off + j->n, j->tail, FLASH_PAGE_SIZE);
}

bool hal_slot_write(int slot, const void *data, size_t n) {
    static uint8_t tail[FLASH_PAGE_SIZE];
    if (slot < 0 || slot > 3 || n > FLASH_SECTOR_SIZE || hal_tx_running())   // a running transmitter needs core 1
        return false;
    size_t whole = n & ~(size_t)(FLASH_PAGE_SIZE - 1u);
    flash_job j = {STORE_OFFSET + (uint32_t)slot * FLASH_SECTOR_SIZE, data, whole, NULL, true};
    if (n > whole) {
        memset(tail, 0xFF, sizeof tail);
        memcpy(tail, (const uint8_t *)data + whole, n - whole);
        j.tail = tail;
    }
    hal_tx_safe();
    watchdog_feed();
    return flash_safe_execute(flash_do, &j, 500) == PICO_OK;
}

// What the radio keeps besides: a sector erased or a page programmed, never in the program.
static bool data_job(uint32_t at, const uint8_t *page, bool erase) {
    if (hal_tx_running() || (uintptr_t)&__flash_binary_end - XIP_BASE > at)
        return false;
    flash_job j = {at, page, page ? FLASH_PAGE_SIZE : 0u, NULL, erase};
    watchdog_feed();
    return flash_safe_execute(flash_do, &j, 500) == PICO_OK;
}

// The voice memories below the store, 512 KiB.
#define VMEM_OFFSET (STORE_OFFSET - HAL_VMEM_N * HAL_VMEM_SIZE)

const uint8_t *hal_vmem(int i) {
    return (const uint8_t *)(XIP_BASE + VMEM_OFFSET + (uint32_t)(i & (HAL_VMEM_N - 1)) * HAL_VMEM_SIZE);
}

static bool vmem_job(int i, uint32_t off, const uint8_t *page, bool erase) {
    return i >= 0 && i < HAL_VMEM_N && off < HAL_VMEM_SIZE &&
           data_job(VMEM_OFFSET + (uint32_t)i * HAL_VMEM_SIZE + off, page, erase);
}

bool hal_vmem_erase(int i, uint32_t off) {
    return !(off & (HAL_VMEM_SECTOR - 1u)) && vmem_job(i, off, NULL, true);
}

bool hal_vmem_page(int i, uint32_t off, const uint8_t *page) {
    return !(off & (HAL_VMEM_PAGE - 1u)) && vmem_job(i, off, page, false);
}

// The SSTV pictures below the voice memories, 1476 KiB.
#define PICS_OFFSET (VMEM_OFFSET - HAL_PICS_N * HAL_PICS_SIZE)

const uint8_t *hal_pics(int i) {
    return (const uint8_t *)(XIP_BASE + PICS_OFFSET + (uint32_t)(i >= 0 && i < HAL_PICS_N ? i : 0) * HAL_PICS_SIZE);
}

static bool pics_job(int i, uint32_t off, const uint8_t *page, bool erase) {
    return i >= 0 && i < HAL_PICS_N && off < HAL_PICS_SIZE &&
           data_job(PICS_OFFSET + (uint32_t)i * HAL_PICS_SIZE + off, page, erase);
}

bool hal_pics_erase(int i, uint32_t off) {
    return !(off & (HAL_PICS_SECTOR - 1u)) && pics_job(i, off, NULL, true);
}

bool hal_pics_page(int i, uint32_t off, const uint8_t *page) {
    return !(off & (HAL_PICS_PAGE - 1u)) && pics_job(i, off, page, false);
}

// The QSO log above the four slots of the store, 32 KiB of its 64.
#define QLOG_OFFSET (STORE_OFFSET + 4u * FLASH_SECTOR_SIZE)
_Static_assert(4u * FLASH_SECTOR_SIZE + HAL_QLOG_SIZE <= 64u * 1024u, "the QSO log inside the store");

const uint8_t *hal_qlog(void) {
    return (const uint8_t *)(XIP_BASE + QLOG_OFFSET);
}

static bool qlog_job(uint32_t off, const uint8_t *page, bool erase) {
    return off < HAL_QLOG_SIZE && data_job(QLOG_OFFSET + off, page, erase);
}

bool hal_qlog_erase(uint32_t off) {
    return !(off & (HAL_QLOG_SECTOR - 1u)) && qlog_job(off, NULL, true);
}

bool hal_qlog_page(uint32_t off, const uint8_t *page) {
    return !(off & (HAL_QLOG_PAGE - 1u)) && qlog_job(off, page, false);
}

// ---------------------------------------------------------------- system
void hal_get_info(hal_info *i) {
    static char id[2 * PICO_UNIQUE_BOARD_ID_SIZE_BYTES + 1];
    if (!id[0])
        pico_get_unique_board_id_string(id, sizeof id);
    memset(i, 0, sizeof *i);
    i->platform = PLAT_BENCH ? "rp2350-bench" : "rp2350";
    i->board_id = id;
    i->sys_hz = clock_get_hz(clk_sys);
    i->flash_used = (uint32_t)((uintptr_t)&__flash_binary_end - XIP_BASE);
    i->data_offset = PICS_OFFSET;
    i->store_offset = STORE_OFFSET;
    i->flash_size = PICO_FLASH_SIZE_BYTES;
    i->watchdog_reset = g_watchdog_reset;
    i->last_valid = (g_last[0] >> 24) != 0 || (g_last[1] >> 24) != 0;
    i->last_at[0] = (uint8_t)(g_last[0] >> 24);
    i->last_at[1] = (uint8_t)(g_last[1] >> 24);
    i->last_ms = g_last[0] & 0xFFFFFFu;
    i->last_ticks = g_last[1] & 0xFFFFFFu;
    const stop_rec *s = &g_stop_last;
    if (s->magic == STOP_MAGIC && (s->kind != HAL_STOP_HANG || g_watchdog_reset)) {
        i->stop = (uint8_t)s->kind;
        i->stop_core = (uint8_t)s->core;
        i->stop_n = (uint8_t)s->n;
        memcpy(i->stop_pc, s->pc, sizeof i->stop_pc);
        i->stop_lr = s->lr;
        i->stop_arg = s->arg;
        if (s->text >= XIP_BASE && s->text < (uint32_t)(uintptr_t)&__flash_binary_end)
            i->stop_text = (const char *)(uintptr_t)s->text;   // the panic's text in this firmware
    }
}

// Scratch registers 0 and 1 only: the boot ROM's reboot (BOOTSEL) takes 2 and 3 for its parameters, the SDK 4 to 7.
void hal_mark(int core, uint8_t where) {
    if (core == 0)
        watchdog_hw->scratch[0] = (uint32_t)where << 24 | ((time_us_32() / 1000u) & 0xFFFFFFu);
    else
        watchdog_hw->scratch[1] = (uint32_t)where << 24 | (g_core1_ticks & 0xFFFFFFu);
}

uint32_t hal_core1_ticks(void) {
    return g_core1_ticks;
}

void hal_usb_reconnect(void) {
    g_usb_off_at = hal_ms() + 100u;
    if (!g_usb_off_at)
        g_usb_off_at = 1;
}

void hal_reboot(bool bootsel) {
    g_reboot_bootsel = bootsel;
    g_reboot_at = hal_ms() + 100u;
    if (!g_reboot_at)
        g_reboot_at = 1;
}

void hal_lock(void) {
    if (get_core_num() == 0)
        usb_lock();   // core 1 may wait for the lock: the USB interrupt must not stop core 0 meanwhile
    spin_lock_unsafe_blocking(g_lock);
}

void hal_unlock(void) {
    spin_unlock_unsafe(g_lock);
    if (get_core_num() == 0)
        usb_unlock();
}

void *hal_noinit(size_t size) {
    return size <= sizeof g_noinit ? (void *)&g_noinit : NULL;
}
