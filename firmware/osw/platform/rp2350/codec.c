// SPDX-License-Identifier: MIT
#include "codec.h"

#include <math.h>
#include <string.h>

#include "hardware/dma.h"
#include "hardware/pio.h"
#include "pico/stdlib.h"

#include "app.h"
#include "board.h"
#include "hal.h"
#include "interp.h"
#include "i2s.pio.h"
#include "platform.h"
#include "rx.h"
#include "tx.h"
#include "uac.h"

_Static_assert(osw_i2s_BCK == GP_I2S_BCK && osw_i2s_LRCK == GP_I2S_LRCK, "i2s.pio names the pins of board.h");

#define RING_BITS 13                     // 8 KiB a ring: 2048 words, 1024 frames, 10.9 ms
#define RING_W (1u << (RING_BITS - 2))   // words
#define FRAMES (RING_W / 2)
#define CHUNK 96                         // frames per call of codec_work: 1 ms
#define LEAD 512                         // the DAC frames after the receiver's frames they come from: 5.5 ms
#define STALE_US 8000u                   // longer without codec_work (core 1 parked by a flash write): start anew
#define OUT_GAIN 2.0f                    // the audio (the AGC holds -12 dBFS) times 2 at full volume
#define TONE_AMP 0.25f                   // the test tone, before the volume
#define FULL (1.0f / 2147483648.0f)      // 24-bit samples in the top bits of a 32-bit word

// PCM3060 registers (write only, data sheet SLAS533B)
#define REG_SYS 0x40   // MRST, SRST, ADPSV, DAPSV, S/E
#define REG_DAC 0x43   // CSEL2, M/S2, FMT2
#define REG_ADC 0x48   // CSEL1, M/S1, FMT1
#define SYS_RESET 0x71    // MRST = 0: the mode registers to their defaults; both converters in power save
#define SYS_SAVE 0xF1     // power save, the DAC single-ended (only VOUTL+ is used)
#define SYS_ON 0xC1       // both converters on, single-ended
#define DAC_SLAVE 0x80    // CSEL2 = 1: SCKI1/BCK1/LRCK1, as the ADC; slave; 24-bit I2S
#define ADC_MASTER 0x40   // CSEL1 = 0: SCKI1/BCK1/LRCK1; master at 256 fs; 24-bit I2S

static uint32_t g_in[RING_W] PLAT_DMA_RING(g_in, RING_BITS);
static uint32_t g_out[RING_W] PLAT_DMA_RING(g_out, RING_BITS);
static cpx g_iq[CHUNK];

static struct {
    bool present, running;
    PIO pio;          // NULL: no state machine free
    uint sm, off, ch_in, ch_out;
    uint32_t rd;      // the next frame to take from g_in
    uint32_t wr;      // the next frame to write into g_out
    uint32_t aud_r;   // the next sample of the receiver's audio ring
    uint64_t t_last;
    interp_t ip;
    int tx_frac;      // frames towards the next sample of the sidetone
    volatile bool swap_iq;
    volatile float tone_hz;
    float tone_ph;
    // core 1, over the second that runs
    uint64_t t_sec;
    uint32_t busy_us, max_us;
    float pk_i, pk_q, pk_out;
    // the last whole second, for the console
    volatile uint32_t frames, overruns, load_pm, max_us_last;
    volatile float i_dbfs, q_dbfs, out_dbfs;
} C;

static bool reg(uint8_t r, uint8_t v) {
    uint8_t b[2] = {r, v};
    return hal_i2c_write(I2C_ADDR_PCM3060, b, 2);
}

static float dbfs(float a) {
    return a > 1e-9f ? 20.0f * log10f(a) : -180.0f;
}

// ---------------------------------------------------------------- core 1
static void restart_at(uint32_t w) {
    C.rd = w;
    C.wr = (w + LEAD) & (FRAMES - 1);
    C.aud_r = g_rx.audio_w;
}

static void put_out(const float o[INTERP_L]) {
    for (int p = 0; p < INTERP_L; p++) {
        float v = o[p] > 0.999f ? 0.999f : o[p] < -0.999f ? -0.999f : o[p];
        float m = fabsf(v);
        C.pk_out = m > C.pk_out ? m : C.pk_out;
        uint32_t s = (uint32_t)(int32_t)(v * 2147483647.0f);
        g_out[2 * C.wr] = s;       // left: VOUTL+, headphones and loudspeaker
        g_out[2 * C.wr + 1] = s;   // right: open
        C.wr = (C.wr + 1) & (FRAMES - 1);
    }
}

// While transmitting the receiver hangs on the measurement tap (rx_iq_tx): the sidetone (CW), or silence, at the pace
// of the codec's frames. The PC's audio is the transmitter's now (uac_tx_take in tx.c).
static void tx_out(uint32_t n) {
    for (C.tx_frac += (int)n; C.tx_frac >= INTERP_L; C.tx_frac -= INTERP_L) {
        float o[INTERP_L];
        interp_push(&C.ip, tx_sidetone_next(), o);
        put_out(o);
    }
}

// The monitor: the receiver's audio from the tap, the own signal, at the monitor's level (set monitor).
static void monitor_out(float g) {
    uint32_t aw = g_rx.audio_w;
    if (aw - C.aud_r > RX_AUDIO_N / 2)
        C.aud_r = aw;
    while (C.aud_r != aw) {
        float o[INTERP_L];
        interp_push(&C.ip, rx_audio_at(C.aud_r++) * g, o);
        put_out(o);
    }
}

static void audio_out(void) {
    uint32_t aw = g_rx.audio_w;
    if (aw - C.aud_r > RX_AUDIO_N / 2)   // fell behind: from now on
        C.aud_r = aw;
    float g = OUT_GAIN * rx_out_gain();
    float tone = C.tone_hz;
    while (C.aud_r != aw) {
        float a = rx_audio_at(C.aud_r++), pc;
        if (uac_tx_take(&pc) && uac_monitor())   // the PC's audio at the codec's pace; on the loudspeaker if asked
            a = pc;
        if (tone > 0.0f) {
            a = TONE_AMP * sinf(C.tone_ph);
            C.tone_ph += 6.2831853f * tone / (float)RX_AUDIO_FS;
            if (C.tone_ph > 6.2831853f)
                C.tone_ph -= 6.2831853f;
        }
        float o[INTERP_L];
        interp_push(&C.ip, a * g, o);
        put_out(o);
    }
}

static void second_done(uint64_t now) {
    C.load_pm = C.busy_us / 1000u;   // per mille of the second
    C.max_us_last = C.max_us;
    C.i_dbfs = dbfs(C.pk_i);
    C.q_dbfs = dbfs(C.pk_q);
    C.out_dbfs = dbfs(C.pk_out);
    C.busy_us = C.max_us = 0;
    C.pk_i = C.pk_q = C.pk_out = 0.0f;
    C.t_sec = now;
}

bool codec_work(void) {
    if (!C.running)
        return false;
    uint64_t t0 = time_us_64();
    uint32_t w = (uint32_t)(dma_hw->ch[C.ch_in].write_addr - (uintptr_t)g_in) >> 3;   // whole frames in the ring
    uint32_t n = (w - C.rd) & (FRAMES - 1);
    if (t0 - C.t_last > STALE_US || n > FRAMES - 2 * CHUNK) {   // the ring went round meanwhile
        if (C.t_last)
            C.overruns++;
        restart_at(w);
        C.t_last = t0;
        return true;
    }
    C.t_last = t0;
    if (n == 0)
        return false;
    uint32_t behind = n > CHUNK ? n - CHUNK : 0u;   // frames there already that wait for the next call
    n -= behind;
    bool swap = C.swap_iq;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t f = (C.rd + i) & (FRAMES - 1);
        float a = (float)(int32_t)g_in[2 * f] * FULL;       // left: RX_I
        float b = (float)(int32_t)g_in[2 * f + 1] * FULL;   // right: RX_Q
        float ma = fabsf(a), mb = fabsf(b);
        C.pk_i = ma > C.pk_i ? ma : C.pk_i;
        C.pk_q = mb > C.pk_q ? mb : C.pk_q;
        g_iq[i].re = swap ? b : a;
        g_iq[i].im = swap ? a : b;
    }
    C.rd = (C.rd + n) & (FRAMES - 1);
    C.frames += n;
    if (tx_active()) {
        uint32_t lo = app_rx_lo_hz();
        rx_iq_tx(g_iq, (int)n, lo, (int)behind);
        float mg = rx_tx_listening() && !tx_sidetone_mode() ? rx_monitor_gain() : 0.0f;
        if (mg > 0.0f) {
            monitor_out(OUT_GAIN * mg);
        } else {
            tx_out(n);
            C.aud_r = g_rx.audio_w;
        }
    } else {
        rx_iq(g_iq, (int)n, app_rx_lo_hz());
        audio_out();
    }
    uint64_t t1 = time_us_64();
    uint32_t us = (uint32_t)(t1 - t0);
    C.busy_us += us;
    C.max_us = us > C.max_us ? us : C.max_us;
    if (t1 - C.t_sec >= 1000000u)
        second_done(t1);
    return true;
}

bool codec_running(void) {
    return C.running;
}

void codec_quiet(void) {
    memset(g_out, 0, sizeof g_out);
}

// ---------------------------------------------------------------- console
static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: %s", u);
    return -1;
}

static void out_codec(out_t *o) {
    out_bool(o, "present", C.present);
    out_bool(o, "running", C.running);
    out_float(o, "fs_hz", CODEC_FS_HZ, 0);
    out_uint(o, "frames", C.frames);
    out_uint(o, "overruns", C.overruns);
    out_float(o, "load_pct", C.load_pm / 10.0, 1);   // core 1: receiver DSP and audio, last second
    out_uint(o, "max_us", C.max_us_last);            // the longest call (with a spectrum FFT)
    out_float(o, "i_dbfs", C.i_dbfs, 1);             // peaks at the ADC, last second
    out_float(o, "q_dbfs", C.q_dbfs, 1);
    out_float(o, "dac_dbfs", C.out_dbfs, 1);
    out_bool(o, "swap_iq", C.swap_iq);
    out_float(o, "tone_hz", C.tone_hz, 0);
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_codec(o);
    return 0;
}

static int c_swap(out_t *o, int argc, char **argv) {
    bool v;
    if (argc < 2 || !parse_onoff(argv[1], &v))
        return usage(o, "codec swap on|off   I and Q swapped (the spectrum mirrored)");
    C.swap_iq = v;
    out_codec(o);
    return 0;
}

static int c_tone(out_t *o, int argc, char **argv) {
    long hz;
    if (argc >= 2 && !strcmp(argv[1], "off")) {
        C.tone_hz = 0.0f;
    } else if (argc >= 2 && parse_long(argv[1], &hz) && hz >= 100 && hz <= 5000) {
        C.tone_hz = (float)hz;
    } else {
        return usage(o, "codec tone <100-5000> | off   a tone instead of the receiver (with the volume)");
    }
    out_codec(o);
    return 0;
}

static const cons_cmd k_codec[] = {
    {"status", "", "levels at the ADC, load of core 1, overruns", c_status},
    {"swap", "on|off", "I and Q swapped", c_swap},
    {"tone", "<Hz> | off", "a test tone to the headphones and the loudspeaker", c_tone},
};
static const cons_group g_codec = {"codec", "the codec PCM3060: the receiver's I/Q in, the audio out", k_codec,
                                   (int)(sizeof k_codec / sizeof k_codec[0])};

// ---------------------------------------------------------------- set-up, core 0
void codec_init(void) {
    cons_add(&g_app.con, &g_codec);
    if (!pio_claim_free_sm_and_add_program(&osw_i2s_program, &C.pio, &C.sm, &C.off)) {
        C.pio = NULL;
        return;
    }
    C.ch_in = (uint)dma_claim_unused_channel(true);
    C.ch_out = (uint)dma_claim_unused_channel(true);
    pio_gpio_init(C.pio, GP_I2S_DIN);
    pio_gpio_init(C.pio, GP_I2S_DOUT);
    pio_gpio_init(C.pio, GP_I2S_BCK);
    pio_gpio_init(C.pio, GP_I2S_LRCK);
    pio_sm_set_consecutive_pindirs(C.pio, C.sm, GP_I2S_DIN, 1, true);
    pio_sm_set_consecutive_pindirs(C.pio, C.sm, GP_I2S_BCK, 2, false);
    pio_sm_set_consecutive_pindirs(C.pio, C.sm, GP_I2S_DOUT, 1, false);
}

static void dma_stop(uint ch) {   // the enable bit first, or the abort could start it again (RP2350-E5)
    hw_clear_bits(&dma_hw->ch[ch].al1_ctrl, DMA_CH0_CTRL_TRIG_EN_BITS);
    dma_channel_abort(ch);
}

// The state machine and the DMA from the start of a frame and of the rings: the supply may have gone in the middle of a
// frame, and the program looks only at LRCK at a frame's end, so it could go on some bits out of step (i2s.pio).
static void streams_start(void) {
    pio_sm_set_enabled(C.pio, C.sm, false);
    dma_stop(C.ch_in);
    dma_stop(C.ch_out);
    pio_sm_config c = osw_i2s_program_get_default_config(C.off);
    sm_config_set_in_pin_base(&c, GP_I2S_DOUT);
    sm_config_set_out_pins(&c, GP_I2S_DIN, 1);
    sm_config_set_jmp_pin(&c, GP_I2S_LRCK);
    sm_config_set_in_shift(&c, false, false, 32);    // MSB first, push by the program
    sm_config_set_out_shift(&c, false, false, 32);   // MSB first, pull by the program
    sm_config_set_clkdiv_int_frac8(&c, 1, 0);
    pio_sm_init(C.pio, C.sm, C.off + osw_i2s_offset_start, &c);   // the FIFOs empty

    // the rings, endless: the I/Q frames in, the DAC frames out, word for word with the state machine (silent at
    // first: the start-up code does not clear them, platform.h)
    memset(g_in, 0, sizeof g_in);
    memset(g_out, 0, sizeof g_out);
    dma_channel_config_t d = dma_channel_get_default_config(C.ch_in);
    channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
    channel_config_set_read_increment(&d, false);
    channel_config_set_write_increment(&d, true);
    channel_config_set_ring(&d, true, RING_BITS);
    channel_config_set_dreq(&d, pio_get_dreq(C.pio, C.sm, false));
    channel_config_set_high_priority(&d, true);
    dma_channel_configure(C.ch_in, &d, g_in, &C.pio->rxf[C.sm], dma_encode_endless_transfer_count(), true);

    d = dma_channel_get_default_config(C.ch_out);
    channel_config_set_transfer_data_size(&d, DMA_SIZE_32);
    channel_config_set_read_increment(&d, true);
    channel_config_set_write_increment(&d, false);
    channel_config_set_ring(&d, false, RING_BITS);
    channel_config_set_dreq(&d, pio_get_dreq(C.pio, C.sm, true));
    channel_config_set_high_priority(&d, true);
    dma_channel_configure(C.ch_out, &d, &C.pio->txf[C.sm], g_out, dma_encode_endless_transfer_count(), true);

    pio_sm_set_enabled(C.pio, C.sm, true);   // waits for the codec's first frame
}

bool codec_start(void) {
    interp_init(&C.ip);
    // The mode registers to their defaults, the formats while both converters save power (as the data sheet
    // asks), then both on: the ADC starts BCK and LRCK, the converters are ready after 2048 / fs (22 ms).
    C.present = reg(REG_SYS, SYS_RESET);
    if (!C.present)
        return false;
    hal_delay_ms(1);
    if (!C.pio || !reg(REG_SYS, SYS_SAVE) || !reg(REG_DAC, DAC_SLAVE) || !reg(REG_ADC, ADC_MASTER))
        return false;
    streams_start();
    if (!reg(REG_SYS, SYS_ON))
        return false;
    hal_delay_ms(25);
    C.t_last = 0;   // a new start is no overrun
    C.t_sec = time_us_64();
    C.running = true;   // core 1 begins with the next call of codec_work
    return true;
}

void codec_stop(void) {
    C.running = C.present = false;
    if (!C.pio)
        return;
    pio_sm_set_enabled(C.pio, C.sm, false);
    pio_sm_set_pins_with_mask(C.pio, C.sm, 0, 1u << GP_I2S_DIN);   // low, in the middle of a word too
}
