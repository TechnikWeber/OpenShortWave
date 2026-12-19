// Hardware layer, see hw.h.
// SPDX-License-Identifier: MIT
#include "hw.h"

#include <string.h>

#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/i2c.h"
#include "hardware/pio.h"
#include "hardware/pio_instructions.h"
#include "pico/stdlib.h"

#define I2C_INST i2c1
#define SM_WAVE 0u
#define SM_CAP 1u
#define BUS_MASK ((1u << PIN_SDA) | (1u << PIN_SCL))

static PIO const pio = pio0;
static uint off_wave, off_cap1, off_cap2;
static uint16_t ins_wave[1], ins_cap1[1], ins_cap2[1];
static int ch_wd, ch_wc, ch_cs, ch_cd;
static uint32_t junk;
static const uint32_t *wave_addr;
static uint32_t wave_clkdiv_now = 1;
static uint32_t wave_pass_ms = 1;   // duration of one pass through the waveform
static bool wave_on, cap_on;

uint32_t hw_sys_hz(void) {
    return clock_get_hz(clk_sys);
}

void hw_led(bool on) {
#ifdef PICO_DEFAULT_LED_PIN
    gpio_put(PICO_DEFAULT_LED_PIN, on);
#else
    (void)on;
#endif
}

static void resume_i2c(void) {
    gpio_set_function(PIN_SDA, GPIO_FUNC_I2C);
    gpio_set_function(PIN_SCL, GPIO_FUNC_I2C);
    gpio_pull_up(PIN_SDA);
    gpio_pull_up(PIN_SCL);
    // Reset I2C1 after its inputs return from PIO or GPIO bus recovery.
    i2c_init(I2C_INST, 100 * 1000);
}

static void pins_pio(void) {
    // released first (PIO drives 0 only where pindir = 1), then hand the pins over
    pio_sm_set_pins_with_mask(pio, SM_WAVE, 0, BUS_MASK);
    pio_sm_set_pindirs_with_mask(pio, SM_WAVE, 0, BUS_MASK);
    pio_gpio_init(pio, PIN_SDA);
    pio_gpio_init(pio, PIN_SCL);
    gpio_pull_up(PIN_SDA);
    gpio_pull_up(PIN_SCL);
}

void hw_init(void) {
#ifdef PICO_DEFAULT_LED_PIN
    gpio_init(PICO_DEFAULT_LED_PIN);
    gpio_set_dir(PICO_DEFAULT_LED_PIN, GPIO_OUT);
#endif
    resume_i2c();

    // CLK0 is only read by the PIO; no pull resistors on a driven input
    pio_gpio_init(pio, PIN_CLK);
    gpio_disable_pulls(PIN_CLK);

    ins_wave[0] = (uint16_t)pio_encode_out(pio_pindirs, 2);
    ins_cap1[0] = (uint16_t)pio_encode_in(pio_pins, 1);
    ins_cap2[0] = (uint16_t)pio_encode_in(pio_pins, 2);
    pio_program_t p = {.instructions = ins_wave, .length = 1, .origin = -1};
    off_wave = (uint)pio_add_program(pio, &p);
    p.instructions = ins_cap1;
    off_cap1 = (uint)pio_add_program(pio, &p);
    p.instructions = ins_cap2;
    off_cap2 = (uint)pio_add_program(pio, &p);
    pio_sm_claim(pio, SM_WAVE);
    pio_sm_claim(pio, SM_CAP);

    ch_wd = dma_claim_unused_channel(true);
    ch_wc = dma_claim_unused_channel(true);
    ch_cs = dma_claim_unused_channel(true);
    ch_cd = dma_claim_unused_channel(true);
}

int hw_i2c_write(uint8_t addr, uint8_t reg, const uint8_t *data, int n) {
    uint8_t buf[17];
    if (n < 0 || n > 16)
        return -1;
    buf[0] = reg;
    memcpy(buf + 1, data, (size_t)n);
    int r = i2c_write_timeout_us(I2C_INST, addr, buf, (size_t)n + 1, false, 20000);
    return r == n + 1 ? 0 : -1;
}

int hw_i2c_read(uint8_t addr, uint8_t reg, uint8_t *data, int n) {
    if (i2c_write_timeout_us(I2C_INST, addr, &reg, 1, true, 20000) != 1)
        return -1;
    return i2c_read_timeout_us(I2C_INST, addr, data, (size_t)n, false, 20000) == n ? 0 : -1;
}

bool hw_i2c_probe(uint8_t addr) {
    uint8_t d;
    return i2c_read_timeout_us(I2C_INST, addr, &d, 1, false, 5000) == 1;
}

void hw_bus_recover(void) {
    gpio_init(PIN_SDA);   // SIO input, output latch 0: direction out = pull low
    gpio_init(PIN_SCL);
    gpio_pull_up(PIN_SDA);
    gpio_pull_up(PIN_SCL);
    sleep_us(10);
    for (int i = 0; i < 9 && !gpio_get(PIN_SDA); i++) {
        gpio_set_dir(PIN_SCL, GPIO_OUT);
        sleep_us(5);
        gpio_set_dir(PIN_SCL, GPIO_IN);
        sleep_us(5);
    }
    gpio_set_dir(PIN_SCL, GPIO_OUT);   // STOP: SDA low, SCL high, SDA high
    sleep_us(5);
    gpio_set_dir(PIN_SDA, GPIO_OUT);
    sleep_us(5);
    gpio_set_dir(PIN_SCL, GPIO_IN);
    sleep_us(5);
    gpio_set_dir(PIN_SDA, GPIO_IN);
    sleep_us(10);
    resume_i2c();
}

int hw_run_start(const hw_run_t *r) {
    uint32_t mask = 0;
    pio_set_sm_mask_enabled(pio, (1u << SM_WAVE) | (1u << SM_CAP), false);
    wave_on = cap_on = false;

    if (r->wave_words) {
        pio_sm_config c = pio_get_default_sm_config();
        sm_config_set_wrap(&c, off_wave, off_wave);
        sm_config_set_out_pins(&c, PIN_SDA, 2);
        sm_config_set_out_shift(&c, true, false, 32);
        sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_TX);
        sm_config_set_clkdiv_int_frac8(&c, r->wave_clkdiv, 0);
        pio_sm_init(pio, SM_WAVE, off_wave, &c);
        // Empty the output shift register while autopull is still off, so the
        // first step on the bus is the first step of the waveform; then autopull on.
        pio_sm_exec(pio, SM_WAVE, pio_encode_out(pio_null, 32));
        sm_config_set_out_shift(&c, true, true, 32);
        pio->sm[SM_WAVE].shiftctrl = c.shiftctrl;
        pins_pio();

        wave_addr = r->wave;
        wave_clkdiv_now = r->wave_clkdiv;
        wave_pass_ms = (uint32_t)((uint64_t)r->wave_words * 16u * r->wave_clkdiv * 1000u / hw_sys_hz()) + 1u;
        dma_channel_config d = dma_channel_get_default_config((uint)ch_wd);
        channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
        channel_config_set_read_increment(&d, true);
        channel_config_set_write_increment(&d, false);
        channel_config_set_dreq(&d, pio_get_dreq(pio, SM_WAVE, true));
        channel_config_set_chain_to(&d, (uint)(r->loop ? ch_wc : ch_wd));
        dma_channel_configure((uint)ch_wd, &d, &pio->txf[SM_WAVE], r->wave, r->wave_words, false);
        if (r->loop) {
            // control channel: rewrite the data channel's read address and retrigger it
            dma_channel_config k = dma_channel_get_default_config((uint)ch_wc);
            channel_config_set_transfer_data_size(&k, DMA_SIZE_32);
            channel_config_set_read_increment(&k, false);
            channel_config_set_write_increment(&k, false);
            dma_channel_configure((uint)ch_wc, &k, &dma_hw->ch[ch_wd].al3_read_addr_trig,
                                  &wave_addr, 1, false);
        }
        mask |= 1u << SM_WAVE;
    }

    if (r->cap_words) {
        uint off = r->cap_bits == 2 ? off_cap2 : off_cap1;
        pio_sm_config c = pio_get_default_sm_config();
        sm_config_set_wrap(&c, off, off);
        sm_config_set_in_pins(&c, r->cap_bits == 2 ? PIN_SCL : PIN_CLK);
#if PICO_PIO_VERSION > 0
        sm_config_set_in_pin_count(&c, (uint)r->cap_bits);
#endif
        sm_config_set_in_shift(&c, true, true, 32);
        sm_config_set_fifo_join(&c, PIO_FIFO_JOIN_RX);
        sm_config_set_clkdiv_int_frac8(&c, r->cap_clkdiv, 0);
        pio_sm_init(pio, SM_CAP, off, &c);

        dma_channel_config dd = dma_channel_get_default_config((uint)ch_cd);
        channel_config_set_transfer_data_size(&dd, DMA_SIZE_32);
        channel_config_set_read_increment(&dd, false);
        channel_config_set_write_increment(&dd, true);
        channel_config_set_dreq(&dd, pio_get_dreq(pio, SM_CAP, false));
        channel_config_set_high_priority(&dd, true);
        dma_channel_configure((uint)ch_cd, &dd, r->cap, &pio->rxf[SM_CAP], r->cap_words, false);
        if (r->cap_skip_words) {
            // discard the first words, then chain into the real capture
            dma_channel_config s = dma_channel_get_default_config((uint)ch_cs);
            channel_config_set_transfer_data_size(&s, DMA_SIZE_32);
            channel_config_set_read_increment(&s, false);
            channel_config_set_write_increment(&s, false);
            channel_config_set_dreq(&s, pio_get_dreq(pio, SM_CAP, false));
            channel_config_set_chain_to(&s, (uint)ch_cd);
            channel_config_set_high_priority(&s, true);
            dma_channel_configure((uint)ch_cs, &s, &junk, &pio->rxf[SM_CAP], r->cap_skip_words, false);
        }
        mask |= 1u << SM_CAP;
    }
    if (!mask)
        return -1;

    if (r->wave_words)
        dma_channel_start((uint)ch_wd);   // fills the TX FIFO before the start
    if (r->cap_words)
        dma_channel_start((uint)(r->cap_skip_words ? ch_cs : ch_cd));
    busy_wait_us(5);
    pio_enable_sm_mask_in_sync(pio, mask);
    wave_on = r->wave_words != 0;
    cap_on = r->cap_words != 0;
    return 0;
}

int hw_capture_wait(uint32_t timeout_ms) {
    if (!cap_on)
        return 0;
    absolute_time_t until = make_timeout_time_ms(timeout_ms);
    while (dma_channel_is_busy((uint)ch_cs) || dma_channel_is_busy((uint)ch_cd)) {
        if (absolute_time_diff_us(get_absolute_time(), until) < 0) {
            dma_channel_abort((uint)ch_cs);
            dma_channel_abort((uint)ch_cd);
            pio_sm_set_enabled(pio, SM_CAP, false);
            cap_on = false;
            return -1;
        }
        sleep_us(50);
    }
    pio_sm_set_enabled(pio, SM_CAP, false);
    cap_on = false;
    return 0;
}

int hw_wave_stop(uint32_t timeout_ms) {
    if (!wave_on)
        return 0;
    // The control channel would restart the data channel at the end of this
    // pass; point it at a dummy word instead, so the pass ends and nothing follows.
    dma_channel_set_write_addr((uint)ch_wc, &junk, false);
    int rc = 0;
    if (timeout_ms < 2u * wave_pass_ms + 20u)   // at least the rest of this pass
        timeout_ms = 2u * wave_pass_ms + 20u;
    absolute_time_t until = make_timeout_time_ms(timeout_ms);
    while (dma_channel_is_busy((uint)ch_wd) || dma_channel_is_busy((uint)ch_wc) ||
           !pio_sm_is_tx_fifo_empty(pio, SM_WAVE)) {
        if (absolute_time_diff_us(get_absolute_time(), until) < 0) {
            dma_channel_abort((uint)ch_wd);
            dma_channel_abort((uint)ch_wc);
            rc = -1;
            break;
        }
        sleep_us(20);
    }
    // the output shift register still holds up to 16 steps
    busy_wait_us((uint32_t)(16ull * wave_clkdiv_now * 1000000ull / hw_sys_hz()) + 2u);
    pio_sm_set_enabled(pio, SM_WAVE, false);
    pio_sm_set_pindirs_with_mask(pio, SM_WAVE, 0, BUS_MASK);
    wave_on = false;
    if (rc)
        hw_bus_recover();
    else
        resume_i2c();
    return rc;
}
