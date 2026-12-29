// The transmitter's hardware on the RP2350 (hal.h, milestone M2), and the ADC, which it shares with the housekeeping.
//
//   PWM7     GP14 the high side, GP15 the low side (its output inverted): phase-correct, 195 levels, 384.6 kHz. A DMA
//            channel writes its CC from a ring of 1024 words (2.66 ms), one word a period (DREQ_PWM_WRAP7), endless.
//   PIO      the program of sipio.h on the Si5351's pins at sys / 32.5. A DMA channel moves the words written into
//            its TX FIFO in batches, so it never takes a word the chain has not written yet.
//   ADC      a DMA channel into a ring of 256 samples, endless. While transmitting round robin over the microphone, FWD
//            and REF at 375 kS/s (125 kS/s each, the ring 0.68 ms), which the ISR takes; while receiving over the
//            microphone, FWD, REF and the chip's temperature at 62.5 kS/s (15.625 kS/s each, the ring 4 ms), which
//            core 1 takes each millisecond (txhw_tick): the microphone for VOX (hal_rx_mic). hal_adc_v gives the
//            latest samples and hal_chip_temp_c the latest temperature.
//   ISR      PWM6 wraps every 8 us and interrupts core 1 at the highest priority. Every sample of FWD and REF goes
//            through txf_sample (txfast.h, rule 36); a trip, or a PWM word the chain has not written in time, stops
//            the DMA and sets D = 0 from the next PWM period. It also starts the PIO's batches, takes the microphone
//            (a CIC of order 2, / 8: 15.625 kHz) and sums the means for hal_tx_rf.
//
// The start: the PWM takes a word at a wrap and outputs it from the next period, so the PIO starts two PWM periods
// (780 cycles) after the PWM: its cycle 0 is then the beginning of word 0 at the output (tx cfg si_lat and env_lead
// calibrate what the hardware adds).
// SPDX-License-Identifier: MIT
#include <string.h>

#include "hardware/adc.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/irq.h"
#include "hardware/pio.h"
#include "hardware/pwm.h"
#include "hardware/structs/systick.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"

#include "app.h"
#include "board.h"
#include "hal.h"
#include "platform.h"
#include "sipio.h"
#include "txdsp.h"

#ifdef OSW_BENCH
#define SI_SDA 2
#define SI_SCL 3
#else
#define SI_SDA GP_SI_SDA
#define SI_SCL GP_SI_SCL
#endif

#ifndef ADC_TEMPERATURE_CHANNEL_NUM
#define ADC_TEMPERATURE_CHANNEL_NUM 4
#endif

_Static_assert(TXD_STEPS == ENV_PWM_TOP + 1, "the chain's levels are the PWM's");
_Static_assert(HAL_TX_PWM_N == 1024u && HAL_TX_PIO_N == 256u, "the rings' sizes below");

#define ENV_SLICE 7
#define ISR_SLICE 6
#define ISR_IRQ PWM_IRQ_WRAP_1
#define ISR_TOP 1199u          // 8 us at 150 MHz
#define PWM_RING_BITS 12       // 4 KiB
#define PIO_RING_BITS 10       // 1 KiB
#define ADC_N 256u
#define ADC_RING_BITS 9        // 512 bytes
#define ADC_DIV 127.0f         // 48 MHz / 128 = 375 kS/s
#define ADC_DIV_RX 767.0f      // 48 MHz / 768 = 62.5 kS/s
#define MIC_N 64u              // 4 ms
#define MIC_DEC 8              // 125 kS/s / 8 = 15.625 kHz
#define START_CYCLES 780u      // two PWM periods
#define LOW_WORDS 8            // fewer words ahead of the PWM: the chain is late

static uint32_t g_pwm[HAL_TX_PWM_N] PLAT_DMA_RING(g_pwm, PWM_RING_BITS);
static uint16_t g_adc[ADC_N] PLAT_DMA_RING(g_adc, ADC_RING_BITS);
static uint32_t g_pio[HAL_TX_PIO_N] PLAT_DMA_RING(g_pio, PIO_RING_BITS);

static struct {
    bool ok;                       // claimed: the PIO's state machine and program, three DMA channels
    PIO pio;
    uint sm, off;
    uint ch_pwm, ch_pio, ch_adc;
    spin_lock_t *adc_lock;         // the single readings of core 0 against the stream's start and end
    volatile bool adc_stream;
    volatile bool adc_rx;          // the stream of the receive time (four channels, txhw_tick)
    volatile uint16_t last[3];     // the latest sample of each channel of the stream
    volatile float temp_c;         // the chip's temperature at its last reading
    // core 1 (tx.c) for the ISR
    volatile uint32_t pwm_w, pio_w;
    volatile bool run, pio_on, pio_live, env_off, bus_pio;
    int lead;
    // the ISR
    volatile uint32_t pwm_t;       // PWM words the DMA took
    volatile uint32_t pio_sent;    // PIO words given to the DMA
    uint32_t adc_n, adc_done;
    txf_state fs;
    volatile uint32_t tripped;
    uint32_t s_fwd, s_ref, n_rf, s_q2, n_q2;
    uint32_t ci1, ci2, cc1, cc2;
    int mic_k;
    int16_t mic[MIC_N];
    volatile uint32_t mic_w, mic_r;
    volatile uint32_t isr_n, isr_max;
} H;

enum { ADC_OFF, ADC_RX, ADC_TX };
static void adc_stream(int mode);

static inline uint32_t irq_off(void) {
    return save_and_disable_interrupts();
}

static inline void irq_on(uint32_t s) {
    restore_interrupts(s);
}

// ---------------------------------------------------------------- the ISR (core 1, every 8 us)
static void __not_in_flash_func(env_zero)(void) {   // D = 0 from the next PWM period: the low side on
    dma_channel_abort(H.ch_pwm);
    pwm_hw->slice[ENV_SLICE].cc = TXD_PWM_ZERO;
    H.env_off = true;
}

static void __not_in_flash_func(trip)(uint32_t why) {
    H.tripped |= why;
    if (!H.env_off)
        env_zero();
}

static void __not_in_flash_func(pio_batch)(void) {   // the words written, to the PIO's FIFO
    if (!dma_channel_is_busy(H.ch_pio)) {
        uint32_t w = H.pio_w, s = H.pio_sent;
        if (w != s) {
            dma_channel_set_read_addr(H.ch_pio, &g_pio[s & (HAL_TX_PIO_N - 1u)], false);
            dma_channel_set_trans_count(H.ch_pio, w - s, true);
            H.pio_sent = w;
        }
    }
}

static void __not_in_flash_func(mic_in)(uint32_t x) {   // CIC of order 2, / 8; its gain is 64
    H.ci1 += x;
    H.ci2 += H.ci1;
    if (++H.mic_k < MIC_DEC)
        return;
    H.mic_k = 0;
    uint32_t c = H.ci2, y1 = c - H.cc1;
    H.cc1 = c;
    uint32_t y2 = y1 - H.cc2;
    H.cc2 = y1;
    int32_t v = ((int32_t)y2 - 64 * 2048) / 4;   // the middle of the ADC at 0, full scale +-32768
    v = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
    if (H.mic_w - H.mic_r < MIC_N) {
        H.mic[H.mic_w & (MIC_N - 1u)] = (int16_t)v;
        H.mic_w++;
    }
}

static void __not_in_flash_func(tx_isr)(void) {
    uint32_t c0 = systick_hw->cvr;
    pwm_hw->intr = 1u << ISR_SLICE;
    if (H.pio_on)
        pio_batch();
    if (H.run) {
        // the PWM: the words taken since the last time
        uint32_t t0 = H.pwm_t, t1 = t0;
        if (!H.env_off) {
            uint32_t pos = (dma_hw->ch[H.ch_pwm].read_addr - (uintptr_t)g_pwm) >> 2;
            t1 = t0 + ((pos - t0) & (HAL_TX_PWM_N - 1u));
            for (uint32_t k = t0; k < t1; k++) {
                uint32_t q = g_pwm[k & (HAL_TX_PWM_N - 1u)] & 0xFFFFu;
                H.s_q2 += q * q;
            }
            H.n_q2 += t1 - t0;
            H.pwm_t = t1;
            if ((int32_t)(H.pwm_w - t1) < LOW_WORDS)
                trip(HAL_TRIP_LATE);
            uint32_t stall = 1u << (PIO_FDEBUG_TXSTALL_LSB + H.sm);
            if (H.pio_live && (H.pio->fdebug & stall)) {   // a frame due and not there
                H.pio->fdebug = stall;
                trip(HAL_TRIP_LATE);
            }
        }
        // the ADC: microphone, FWD, REF
        uint32_t apos = (dma_hw->ch[H.ch_adc].write_addr - (uintptr_t)g_adc) >> 1;
        H.adc_n += (apos - H.adc_n) & (ADC_N - 1u);
        // the level V_ENV follows now: the word at the output, env_lead periods ago
        uint32_t back = 2u + (uint32_t)H.lead, q = 0;
        if (!H.env_off && t1 >= back)
            q = g_pwm[(t1 - back) & (HAL_TX_PWM_N - 1u)] & 0xFFFFu;
        while (H.adc_n - H.adc_done >= 3u) {
            uint32_t a = H.adc_done;
            uint16_t mic = g_adc[a & (ADC_N - 1u)] & 0xFFFu;
            uint16_t fwd = g_adc[(a + 1u) & (ADC_N - 1u)] & 0xFFFu;
            uint16_t ref = g_adc[(a + 2u) & (ADC_N - 1u)] & 0xFFFu;
            H.adc_done = a + 3u;
            if (!H.env_off) {
                uint32_t why = txf_sample(&H.fs, fwd, ref, q);
                if (why)
                    trip(why);
            }
            H.s_fwd += fwd;
            H.s_ref += ref;
            H.n_rf++;
            H.last[0] = mic;
            H.last[1] = fwd;
            H.last[2] = ref;
            mic_in(mic);
        }
    }
    uint32_t c1 = systick_hw->cvr, dt = (c0 - c1) & 0xFFFFFFu;   // SysTick counts down
    H.isr_max = dt > H.isr_max ? dt : H.isr_max;
    H.isr_n++;
}

static void isr_off(void) {   // either core: the PWM block, not the NVIC
    pwm_irqn_set_slice_enabled(1, ISR_SLICE, false);
    pwm_set_enabled(ISR_SLICE, false);
    pwm_clear_irq(ISR_SLICE);
}

// ---------------------------------------------------------------- set-up (core 0, plat_start)
static pio_sm_config sm_config(void) {
    pio_sm_config c = pio_get_default_sm_config();
    sm_config_set_wrap(&c, H.off, H.off + SIPIO_LEN - 1u);
    sm_config_set_out_pins(&c, SI_SDA, 1);
    sm_config_set_set_pins(&c, SI_SDA, 1);
    sm_config_set_sideset_pins(&c, SI_SCL);
    sm_config_set_sideset(&c, 2, true, true);            // optional, on the pin's direction
    sm_config_set_out_shift(&c, false, false, 32);       // MSB first, pulled by the program
    sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);       // 8 words: two frames
    sm_config_set_clkdiv_int_frac8(&c, SIPIO_DIV_INT, SIPIO_DIV_FRAC);
    return c;
}

void txhw_init(void) {
    static const pio_program_t prog = {.instructions = sipio_prog, .length = SIPIO_LEN, .origin = -1};
    memset(g_pwm, 0, sizeof g_pwm);   // the start-up code does not clear the rings (platform.h)
    memset(g_adc, 0, sizeof g_adc);
    memset(g_pio, 0, sizeof g_pio);
    H.adc_lock = spin_lock_init((uint)spin_lock_claim_unused(true));
    H.temp_c = 25.0f;
    if (!pio_claim_free_sm_and_add_program(&prog, &H.pio, &H.sm, &H.off))
        return;   // no transmitting: the bus never goes to the PIO, the protection reports the synthesizer
    H.ch_pwm = (uint)dma_claim_unused_channel(true);
    H.ch_pio = (uint)dma_claim_unused_channel(true);
    H.ch_adc = (uint)dma_claim_unused_channel(true);

    dma_channel_config_t c = dma_channel_get_default_config(H.ch_pio);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, false);
    channel_config_set_ring(&c, false, PIO_RING_BITS);
    channel_config_set_dreq(&c, pio_get_dreq(H.pio, H.sm, true));
    dma_channel_configure(H.ch_pio, &c, &H.pio->txf[H.sm], g_pio, 0, false);

    irq_set_exclusive_handler(ISR_IRQ, tx_isr);
    irq_set_priority(ISR_IRQ, 0);   // above everything else of core 1
    isr_off();
    pwm_hw->slice[ENV_SLICE].cc = TXD_PWM_OFF;
    H.ok = true;
    adc_stream(ADC_RX);
}

// ---------------------------------------------------------------- the ADC
static float chip_temp(uint16_t code) {
    return 27.0f - (code * (ADC_VREF / ADC_CODES) - 0.706f) / 0.001721f;
}

float hal_adc_v(int ch) {
    if (ch < 0 || ch > 2)
        return 0.0f;
    if (H.adc_stream)
        return H.last[ch] * (ADC_VREF / ADC_CODES);
    uint32_t s = spin_lock_blocking(H.adc_lock);
    uint16_t code;
    if (H.adc_stream) {
        code = H.last[ch];
    } else {
        adc_select_input((uint)ch);
        code = adc_read();
    }
    spin_unlock(H.adc_lock, s);
    return code * (ADC_VREF / ADC_CODES);
}

float hal_chip_temp_c(void) {
    if (H.adc_stream)
        return H.temp_c;
    uint32_t s = spin_lock_blocking(H.adc_lock);
    if (!H.adc_stream) {
        adc_select_input(ADC_TEMPERATURE_CHANNEL_NUM);
        H.temp_c = chip_temp(adc_read());
    }
    spin_unlock(H.adc_lock, s);
    return H.temp_c;
}

static void adc_stream(int mode) {
    uint32_t s = spin_lock_blocking(H.adc_lock);
    adc_run(false);
    if (H.adc_stream) {   // the stream of before ends
        while (!(adc_hw->cs & ADC_CS_READY_BITS))   // the conversion under way
            tight_loop_contents();
        dma_channel_abort(H.ch_adc);
        adc_set_round_robin(0);
        adc_set_clkdiv(0.0f);
        adc_fifo_setup(false, false, 0, false, false);
        adc_fifo_drain();
        H.adc_stream = H.adc_rx = false;
    }
    H.adc_n = H.adc_done = 0;
    if (mode != ADC_OFF) {
        bool rx = mode == ADC_RX;
        adc_fifo_setup(false, false, 0, false, false);
        adc_fifo_drain();
        dma_channel_config_t c = dma_channel_get_default_config(H.ch_adc);
        channel_config_set_transfer_data_size(&c, DMA_SIZE_16);
        channel_config_set_read_increment(&c, false);
        channel_config_set_write_increment(&c, true);
        channel_config_set_ring(&c, true, ADC_RING_BITS);
        channel_config_set_dreq(&c, DREQ_ADC);
        dma_channel_configure(H.ch_adc, &c, g_adc, &adc_hw->fifo, dma_encode_endless_transfer_count(), true);
        adc_select_input(ADC_CH_MIC);   // the first sample is the microphone's: sample k is channel k mod 3 (4)
        uint32_t rr = (1u << ADC_CH_MIC) | (1u << ADC_CH_FWD) | (1u << ADC_CH_REF);
        adc_set_round_robin(rx ? rr | (1u << ADC_TEMPERATURE_CHANNEL_NUM) : rr);
        adc_set_clkdiv(rx ? ADC_DIV_RX : ADC_DIV);
        adc_fifo_setup(true, true, 1, false, false);
        H.mic_w = H.mic_r = 0;
        H.adc_rx = rx;
        H.adc_stream = true;
        adc_run(true);
    }
    spin_unlock(H.adc_lock, s);
}

// Core 1, each millisecond: the stream of the receive time, up to 4 ms of it.
void txhw_tick(void) {
    if (!H.adc_rx)
        return;
    uint32_t s = spin_lock_blocking(H.adc_lock);
    if (H.adc_rx) {
        uint32_t apos = (dma_hw->ch[H.ch_adc].write_addr - (uintptr_t)g_adc) >> 1;
        H.adc_n += (apos - H.adc_n) & (ADC_N - 1u);
        uint16_t t = 0;
        bool any = false;
        while (H.adc_n - H.adc_done >= 4u) {
            uint32_t a = H.adc_done;
            uint16_t mic = g_adc[a & (ADC_N - 1u)] & 0xFFFu;
            H.last[1] = g_adc[(a + 1u) & (ADC_N - 1u)] & 0xFFFu;
            H.last[2] = g_adc[(a + 2u) & (ADC_N - 1u)] & 0xFFFu;
            t = g_adc[(a + 3u) & (ADC_N - 1u)] & 0xFFFu;
            H.adc_done = a + 4u;
            H.last[0] = mic;
            any = true;
            if (H.mic_w - H.mic_r < MIC_N) {   // the middle of the ADC at 0, full scale +-32768, as the ISR's
                H.mic[H.mic_w & (MIC_N - 1u)] = (int16_t)(((int32_t)mic - 2048) * 16);
                H.mic_w++;
            }
        }
        if (any)
            H.temp_c = chip_temp(t);
    }
    spin_unlock(H.adc_lock, s);
}

// ---------------------------------------------------------------- the envelope's pins
static void env_pins_sio(void) {   // both inputs of the half bridge low: both transistors off
    gpio_put(GP_ENV_PWM_H, 0);
    gpio_put(GP_ENV_PWM_L, 0);
    if (gpio_get_function(GP_ENV_PWM_H) != GPIO_FUNC_SIO) {
        gpio_set_function(GP_ENV_PWM_H, GPIO_FUNC_SIO);
        gpio_set_function(GP_ENV_PWM_L, GPIO_FUNC_SIO);
    }
}

static void env_stop(void) {   // with the interrupts off
    if (H.ok) {
        dma_channel_abort(H.ch_pwm);
        pwm_hw->slice[ENV_SLICE].cc = TXD_PWM_OFF;
    }
    env_pins_sio();
    pwm_set_enabled(ENV_SLICE, false);
}

void hal_tx_safe(void) {
    gpio_put(GP_PA_EN_N, 1);
    if (H.run) {
        hal_tx_stop();
    } else {
        uint32_t s = irq_off();
        env_pins_sio();
        irq_on(s);
    }
}

// ---------------------------------------------------------------- the transmitter (core 1)
uint32_t *hal_tx_pwm_ring(void) {
    return g_pwm;
}

uint32_t *hal_tx_pio_ring(void) {
    return g_pio;
}

static void __not_in_flash_func(start_timed)(bool pio) {   // from RAM: the same 780 cycles every time
    uint32_t s = irq_off();
    dma_channel_start(H.ch_pwm);   // waits for the first wrap
    pwm_set_enabled(ISR_SLICE, true);
    pwm_set_enabled(ENV_SLICE, true);
    busy_wait_at_least_cycles(START_CYCLES);
    if (pio) {
        H.pio->fdebug = 1u << (PIO_FDEBUG_TXSTALL_LSB + H.sm);
        pio_sm_set_enabled(H.pio, H.sm, true);
    }
    irq_on(s);
}

void hal_tx_start(const txf_table *checks, bool pio, int env_lead) {
    if (!H.ok || !H.bus_pio)
        return;   // tx_feed sees no RF; the protection ends it
    adc_stream(ADC_TX);
    H.pwm_t = 0;
    H.tripped = 0;
    H.s_fwd = H.s_ref = H.n_rf = H.s_q2 = H.n_q2 = 0;
    H.ci1 = H.ci2 = H.cc1 = H.cc2 = 0;
    H.mic_k = 0;
    H.mic_w = H.mic_r = 0;
    H.lead = env_lead;
    H.pio_live = pio;
    H.env_off = false;
    txf_reset(&H.fs, checks);

    // the PWM: D = 0 until the first word
    pwm_config pc = pwm_get_default_config();
    pwm_config_set_phase_correct(&pc, true);
    pwm_config_set_clkdiv_int(&pc, 1);
    pwm_config_set_wrap(&pc, ENV_PWM_TOP);
    pwm_config_set_output_polarity(&pc, false, true);
    pwm_init(ENV_SLICE, &pc, false);
    pwm_hw->slice[ENV_SLICE].cc = TXD_PWM_ZERO;
    gpio_set_function(GP_ENV_PWM_H, GPIO_FUNC_PWM);
    gpio_set_function(GP_ENV_PWM_L, GPIO_FUNC_PWM);
    dma_channel_config_t c = dma_channel_get_default_config(H.ch_pwm);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_32);
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, false);
    channel_config_set_ring(&c, false, PWM_RING_BITS);
    channel_config_set_dreq(&c, pwm_get_dreq(ENV_SLICE));
    channel_config_set_high_priority(&c, true);
    dma_channel_configure(H.ch_pwm, &c, &pwm_hw->slice[ENV_SLICE].cc, g_pwm, dma_encode_endless_transfer_count(),
                          false);

    // the PIO: its FIFO full before it starts
    dma_channel_abort(H.ch_pio);
    H.pio_sent = 0;
    if (pio) {
        pio_sm_set_enabled(H.pio, H.sm, false);
        pio_sm_clear_fifos(H.pio, H.sm);
        pio_sm_restart(H.pio, H.sm);
        pio_sm_exec(H.pio, H.sm, pio_encode_jmp(H.off));
        pio_batch();
        uint32_t t0 = time_us_32();
        while (dma_channel_is_busy(H.ch_pio) && !pio_sm_is_tx_fifo_full(H.pio, H.sm) && time_us_32() - t0 < 10u)
            tight_loop_contents();
    }
    H.pio_on = pio;

    // the ISR on this core; SysTick times it
    if (!(systick_hw->csr & 1u)) {
        systick_hw->rvr = 0x00FFFFFFu;
        systick_hw->cvr = 0;
        systick_hw->csr = 5u;   // the processor's clock, on
    }
    pwm_config ic = pwm_get_default_config();
    pwm_config_set_wrap(&ic, ISR_TOP);
    pwm_init(ISR_SLICE, &ic, false);
    pwm_clear_irq(ISR_SLICE);
    pwm_irqn_set_slice_enabled(1, ISR_SLICE, true);
    irq_set_enabled(ISR_IRQ, true);
    H.run = true;
    start_timed(pio);
}

void hal_tx_written(uint32_t pwm_w, uint32_t pio_w) {
    __dmb();   // the words in the rings before the counts that let the DMA take them
    H.pwm_w = pwm_w;
    H.pio_w = pio_w;
}

uint32_t hal_tx_pwm_taken(void) {
    return H.pwm_t;
}

uint32_t hal_tx_pio_taken(void) {
    if (!H.ok)
        return 0;
    uint32_t s = irq_off();
    uint32_t left = dma_channel_is_busy(H.ch_pio) ? dma_hw->ch[H.ch_pio].transfer_count & 0x0FFFFFFFu : 0u;
    uint32_t t = H.pio_sent - left;
    irq_on(s);
    return t;
}

void hal_tx_set_checks(const txf_table *checks) {
    H.fs.tab = checks;
}

void hal_tx_env_off(void) {
    if (!H.run)
        return;
    uint32_t s = irq_off();
    if (!H.env_off)
        env_zero();
    irq_on(s);
}

void hal_tx_drive(bool on) {
    gpio_put(GP_PA_EN_N, !on);
}

void hal_tx_stop(void) {
    uint32_t s = irq_off();
    bool was = H.run;
    H.run = false;
    env_stop();
    irq_on(s);
    if (was)
        adc_stream(ADC_RX);
    __dmb();
    if (!H.pio_on)
        isr_off();
}

bool hal_tx_running(void) {
    return H.run;
}

uint32_t hal_tx_tripped(void) {
    uint32_t s = irq_off();
    uint32_t t = H.tripped;
    H.tripped = 0;
    irq_on(s);
    return t;
}

bool hal_tx_rf(float *fwd_v, float *ref_v, float *d2) {
    uint32_t s = irq_off();
    uint32_t f = H.s_fwd, r = H.s_ref, n = H.n_rf, q2 = H.s_q2, nq = H.n_q2;
    H.s_fwd = H.s_ref = H.n_rf = H.s_q2 = H.n_q2 = 0;
    irq_on(s);
    if (!n)
        return false;
    *fwd_v = (float)f / (float)n * (ADC_VREF / ADC_CODES);
    *ref_v = (float)r / (float)n * (ADC_VREF / ADC_CODES);
    *d2 = nq ? (float)q2 / (float)nq / (float)(TXD_STEPS * TXD_STEPS) : 0.0f;
    return true;
}

bool hal_tx_match(float *fwd_v, float *exp_v) {
    uint32_t s = irq_off();
    txf_sums t = H.fs.sum;
    H.fs.sum = (txf_sums){0, 0, 0};
    irq_on(s);
    return txf_means(&t, fwd_v, exp_v);
}

int hal_tx_mic(float *out, int max) {
    int n = 0;
    uint32_t w = H.mic_w, r = H.mic_r;
    while (n < max && r != w) {
        out[n++] = H.mic[r & (MIC_N - 1u)] * (1.0f / 32768.0f);
        r++;
    }
    H.mic_r = r;
    return n;
}

int hal_rx_mic(float *out, int max) {
    return H.adc_rx ? hal_tx_mic(out, max) : 0;
}

// ---------------------------------------------------------------- the Si5351's bus (core 0)
bool hal_tx_bus_take(void) {
    if (!H.ok)
        return false;
    pio_sm_set_enabled(H.pio, H.sm, false);
    pio_sm_config c = sm_config();
    pio_sm_init(H.pio, H.sm, H.off, &c);
    uint32_t pins = (1u << SI_SDA) | (1u << SI_SCL);
    pio_sm_set_pins_with_mask(H.pio, H.sm, 0, pins);      // the output latch low: a direction out pulls low
    pio_sm_set_pindirs_with_mask(H.pio, H.sm, 0, pins);   // both released
    H.bus_pio = true;
    pio_gpio_init(H.pio, SI_SDA);
    pio_gpio_init(H.pio, SI_SCL);
    return true;
}

bool hal_tx_bus_parked(void) {
    if (!H.pio_on)
        return true;
    if (H.pio_sent != H.pio_w || dma_channel_is_busy(H.ch_pio))
        return false;
    return pio_sm_is_tx_fifo_empty(H.pio, H.sm) && pio_sm_get_pc(H.pio, H.sm) == H.off;   // at the first PULL
}

void hal_tx_bus_give(void) {
    if (!H.ok)
        return;
    H.pio_on = false;
    __dmb();
    busy_wait_us_32(20);   // an ISR that still saw the PIO on has finished its batch
    if (!H.run)
        isr_off();
    dma_channel_abort(H.ch_pio);
    pio_sm_set_enabled(H.pio, H.sm, false);
    gpio_set_function(SI_SDA, GPIO_FUNC_SIO);   // the SIO's latch is low and its direction in: released
    gpio_set_function(SI_SCL, GPIO_FUNC_SIO);
    H.bus_pio = false;
    plat_si_bus_recover();   // a frame cut short leaves the Si5351 in the middle of a byte
}

bool txhw_bus_pio(void) {
    return H.bus_pio;
}

// ---------------------------------------------------------------- console (tx status: the hardware)
void hal_tx_hw_status(out_t *o) {
    out_bool(o, "claimed", H.ok);
    out_bool(o, "bus_pio", H.bus_pio);
    out_bool(o, "adc_stream", H.adc_stream);
    out_uint(o, "isr_calls", H.isr_n);
    out_uint(o, "isr_max_cycles", H.isr_max);
    out_uint(o, "pwm_taken", H.pwm_t);
    out_uint(o, "pio_sent", H.pio_sent);
}
