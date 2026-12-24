// hal.h on the PC, see sim.h.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "coupler.h"
#include "hal.h"
#include "limits25_tab.h"
#include "si5351.h"
#include "sim.h"
#include "sipio.h"
#include "tx.h"
#include "util.h"

static struct {
    uint32_t now;
    uint32_t core1;
    bool board;
    // Si5351
    uint8_t si[256];
    uint8_t si_status;
    // TCA9555
    uint8_t tca[8];
    uint8_t tca_ptr;
    bool buttons[3];
    bool jp203_cut;
    // ADS1115
    uint16_t ads_cfg;
    uint8_t ads_ptr;
    float vin, t_pa;
    // encoder
    int32_t enc;
    // flash
    uint8_t flash[4][HAL_SLOT_SIZE];
    int reboots;
    sim_sink con, cat;
    bool in_tick;
    bool ptt, key[2];
} S;

// ---------------------------------------------------------------- the transmitter's hardware
#define TXS_SAMPLES 125   // pairs of FWD and REF a millisecond: every 8 us
static struct {
    uint32_t pwm[HAL_TX_PWM_N], pio[HAL_TX_PIO_N];
    bool run, env_off, drive, pio_live, bus_pio, pio_on;
    uint32_t pwm_w, pio_w;      // written
    uint32_t pwm_t, ms;         // PWM words taken; milliseconds since the start
    uint32_t pio_c;             // PIO words the PIO has begun
    uint64_t pio_next;          // when the next frame begins [PIO cycles]
    uint32_t pio_frames, pio_stalls;
    int lead;
    txf_state fs;
    uint32_t tripped;
    double sum_fwd, sum_ref, sum_d2;
    uint32_t n_rf, n_d2;
    float det_f, det_r;         // the detectors behind their RC [V]
    float venv_ms, venv_last, fwd_w, ref_w, pep_w;
    uint32_t q_max;
    float gamma2;               // |reflection|^2 of the antenna
    bool drive_lost;
    uint32_t stall_until;
    float mic_hz, mic_amp, mic_ph, mic_acc;
    float mic[256];
    uint32_t mic_w, mic_r;
} T;

static uint8_t g_noinit[sizeof(app_noinit) + 64];

void sim_reset(bool board) {
    uint8_t flash[4][HAL_SLOT_SIZE];
    memcpy(flash, S.flash, sizeof flash);
    sim_sink con = S.con, cat = S.cat;
    memset(&S, 0, sizeof S);
    memcpy(S.flash, flash, sizeof flash);
    S.con = con;
    S.cat = cat;
    S.now = 1000;
    S.board = board;
    S.si_status = 0x01;   // REVID 1, both PLLs locked
    S.tca[2] = S.tca[3] = 0xFF;   // outputs register at power-on
    S.tca[6] = S.tca[7] = 0xFF;   // all inputs
    S.vin = 13.8f;
    S.t_pa = 25.0f;
    memset(&T, 0, sizeof T);
}

void sim_erase_flash(void) {
    memset(S.flash, 0xFF, sizeof S.flash);
}

void sim_set_sinks(sim_sink con, sim_sink cat) {
    S.con = con;
    S.cat = cat;
}

static void (*g_core1)(void);

void sim_set_core1(void (*fn)(void)) {
    g_core1 = fn;
}

static void tx_hw_ms(void);

static void tick(void) {
    S.now++;
    S.core1++;
    if (!S.in_tick) {
        S.in_tick = true;
        app_fast_tick();
        if (S.now >= T.stall_until)
            while (tx_work()) {
            }
        tx_hw_ms();
        if (g_core1)
            g_core1();
        S.in_tick = false;
    }
}

static void (*g_idle)(void);

void sim_set_idle(void (*fn)(void)) {
    g_idle = fn;
}

void sim_run(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++) {
        tick();
        app_poll();
        if (g_idle)
            g_idle();
    }
}

void sim_button(int ctrl, bool pressed) {
    if (ctrl >= 0 && ctrl < 3)
        S.buttons[ctrl] = pressed;
}

void sim_turn(int transitions) {
    S.enc += transitions;
}

void sim_set_vin(float v) {
    S.vin = v;
}

void sim_set_pa_temp(float c) {
    S.t_pa = c;
}

void sim_set_jp203_cut(bool cut) {
    S.jp203_cut = cut;
}

void sim_set_si_status(uint8_t status) {
    S.si_status = status;
}

uint8_t sim_si_reg(int reg) {
    return S.si[reg & 0xFF];
}

uint16_t sim_tca_outputs(void) {
    return (uint16_t)(S.tca[2] | (S.tca[3] << 8));
}

int sim_reboots(void) {
    return S.reboots;
}

void sim_set_ptt(bool on) {
    S.ptt = on;
}

void sim_set_key(int n, bool on) {
    S.key[n & 1] = on;
}

void sim_set_antenna(float swr) {
    float g = swr <= 1.0f ? 0.0f : (swr - 1.0f) / (swr + 1.0f);
    T.gamma2 = g * g;
}

void sim_set_drive_lost(bool lost) {
    T.drive_lost = lost;
}

void sim_set_mic(float hz, float amp) {
    T.mic_hz = hz;
    T.mic_amp = amp;
}

void sim_stall_core1(uint32_t ms) {
    T.stall_until = S.now + ms;
}

void sim_tx_get(sim_tx_state *s) {
    memset(s, 0, sizeof *s);
    s->running = T.run;
    s->drive = T.drive;
    s->env_off = T.env_off;
    s->bus_pio = T.bus_pio;
    s->pwm_taken = T.pwm_t;
    s->pio_frames = T.pio_frames;
    s->pio_stalls = T.pio_stalls;
    s->venv_v = T.venv_last;
    s->fwd_w = T.fwd_w;
    s->ref_w = T.ref_w;
    s->pep_w = T.pep_w;
    s->q_max = T.q_max;
}

void sim_tx_clear(void) {
    T.pep_w = 0.0f;
    T.q_max = 0;
}

// ---------------------------------------------------------------- time
uint32_t hal_ms(void) {
    return S.now;
}

uint64_t hal_us(void) {
    return (uint64_t)S.now * 1000u;
}

void hal_delay_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++)
        tick();
}

// ---------------------------------------------------------------- Si5351
bool hal_si_write(uint8_t reg, const uint8_t *data, int n) {
    if (T.bus_pio)   // the PIO has the bus
        return false;
    for (int i = 0; i < n; i++) {
        uint8_t r = (uint8_t)(reg + i);
        if (r == SI_REG_STATUS)
            continue;
        S.si[r] = data[i];
    }
    return true;
}

bool hal_si_read(uint8_t reg, uint8_t *data, int n) {
    if (T.bus_pio)
        return false;
    for (int i = 0; i < n; i++) {
        uint8_t r = (uint8_t)(reg + i);
        data[i] = r == SI_REG_STATUS ? S.si_status : S.si[r];
    }
    return true;
}

bool hal_si_probe(uint8_t addr) {
    return addr == SI5351_ADDR;
}

// ---------------------------------------------------------------- main bus devices
static uint16_t tca_inputs(void) {
    uint16_t out = (uint16_t)(S.tca[2] | (S.tca[3] << 8));
    uint16_t cfg = (uint16_t)(S.tca[6] | (S.tca[7] << 8));   // 1 = input
    uint16_t in = 0xFFFF;                                      // pull-ups on the free pins and buttons
    if (S.buttons[0])
        in &= (uint16_t)~TCA_BTN1_N;
    if (S.buttons[1])
        in &= (uint16_t)~TCA_BTN2_N;
    if (S.buttons[2])
        in &= (uint16_t)~TCA_ENC_SW_N;
    if (!S.jp203_cut)
        in &= (uint16_t)~TCA_TX11_EN;
    in &= (uint16_t)~(TCA_RELAYS & cfg);   // relay lines as inputs: held low by their pull-downs
    return (uint16_t)((in & cfg) | (out & ~cfg));
}

static float ads_volts(int ch) {
    // the PA's current: the stage turns about 80 % of its input into RF (the mean V_ENV of the last millisecond)
    float venv = sqrtf(T.venv_ms), ipa = 0.05f + (venv > 0.5f ? T.fwd_w / (0.8f * venv) : 0.0f);
    switch (ch) {
    case ADS_CH_IPA: return ipa / IPA_A_PER_V;
    case ADS_CH_VIN: return S.vin / VIN_PER_V;
    case ADS_CH_TEMP: return TEMP_V0 + S.t_pa * TEMP_V_PER_K;
    default: return T.venv_last / VENV_PER_V;
    }
}

static bool present(uint8_t addr) {
    if (!S.board)
        return false;
    return addr == I2C_ADDR_TCA9555 || addr == I2C_ADDR_ADS1115 || addr == I2C_ADDR_PCM3060 ||
           addr == I2C_ADDR_SC18IS606;
}

bool hal_i2c_write(uint8_t addr, const uint8_t *d, int n) {
    if (!present(addr) || n < 1)
        return false;
    if (addr == I2C_ADDR_TCA9555) {
        S.tca_ptr = d[0] & 7;
        for (int i = 1; i < n; i++) {   // the pointer toggles within a register pair
            uint8_t r = (uint8_t)((S.tca_ptr & 6) | ((S.tca_ptr + i - 1) & 1));
            if (r >= 2)
                S.tca[r] = d[i];
        }
    } else if (addr == I2C_ADDR_ADS1115) {
        S.ads_ptr = d[0] & 3;
        if (S.ads_ptr == 1 && n >= 3)
            S.ads_cfg = (uint16_t)((d[1] << 8) | d[2]);
    }
    return true;
}

bool hal_i2c_write_read(uint8_t addr, const uint8_t *w, int wn, uint8_t *r, int rn) {
    if (!hal_i2c_write(addr, w, wn))
        return false;
    if (addr == I2C_ADDR_TCA9555) {
        uint16_t in = tca_inputs();
        for (int i = 0; i < rn; i++) {
            uint8_t reg = (uint8_t)((S.tca_ptr & 6) | ((S.tca_ptr + i) & 1));
            r[i] = reg < 2 ? (uint8_t)(reg ? in >> 8 : in & 0xFF) : S.tca[reg];
        }
    } else if (addr == I2C_ADDR_ADS1115) {
        int ch = ((S.ads_cfg >> 12) & 7) - 4;
        int16_t code = (int16_t)(ads_volts(ch < 0 ? 0 : ch) / 4.096f * 32768.0f);
        uint16_t v = S.ads_ptr == 0 ? (uint16_t)code : S.ads_cfg;
        for (int i = 0; i < rn; i++)
            r[i] = (uint8_t)(i == 0 ? v >> 8 : v & 0xFF);
    } else {
        memset(r, 0, (size_t)rn);
    }
    return true;
}

bool hal_i2c_probe(uint8_t addr) {
    return present(addr);
}

// ---------------------------------------------------------------- inputs
float hal_adc_v(int ch) {
    switch (ch) {
    case ADC_CH_FWD: return T.run ? T.det_f : 0.002f;
    case ADC_CH_REF: return T.run ? T.det_r : 0.001f;
    default: return 1.65f;
    }
}

float hal_chip_temp_c(void) {
    return 30.0f;
}

bool hal_ptt(void) {
    return S.ptt;
}

bool hal_key(int n) {
    return S.key[n & 1];
}

int32_t hal_enc_count(void) {
    return S.enc;
}

// ---------------------------------------------------------------- transmitter
void hal_tx_safe(void) {
    T.drive = false;
    if (T.run)
        hal_tx_stop();
}

uint32_t *hal_tx_pwm_ring(void) {
    return T.pwm;
}

uint32_t *hal_tx_pio_ring(void) {
    return T.pio;
}

void hal_tx_start(const txf_table *checks, bool pio, int env_lead) {
    T.run = true;
    T.env_off = false;
    T.pio_live = pio;
    T.pio_on = true;
    T.lead = env_lead;
    T.pwm_t = T.ms = 0;
    T.pio_c = 0;
    T.pio_next = 0;
    T.tripped = 0;
    T.sum_fwd = T.sum_ref = T.sum_d2 = 0.0;
    T.n_rf = T.n_d2 = 0;
    T.det_f = T.det_r = 0.0f;
    T.mic_w = T.mic_r = 0;
    T.mic_acc = 0.0f;
    txf_reset(&T.fs, checks);
}

void hal_tx_written(uint32_t pwm_w, uint32_t pio_w) {
    T.pwm_w = pwm_w;
    T.pio_w = pio_w;
}

uint32_t hal_tx_pwm_taken(void) {
    return T.pwm_t;
}

uint32_t hal_tx_pio_taken(void) {   // the DMA keeps the PIO's FIFO of 8 words full
    uint32_t t = T.pio_c + 8u;
    return t < T.pio_w ? t : T.pio_w;
}

void hal_tx_set_checks(const txf_table *checks) {
    T.fs.tab = checks;
}

void hal_tx_env_off(void) {
    T.env_off = true;
}

void hal_tx_drive(bool on) {
    T.drive = on;
}

void hal_tx_stop(void) {
    T.run = false;
    T.env_off = false;
}

bool hal_tx_running(void) {
    return T.run;
}

uint32_t hal_tx_tripped(void) {
    uint32_t t = T.tripped;
    T.tripped = 0;
    return t;
}

bool hal_tx_rf(float *fwd_v, float *ref_v, float *d2) {
    if (!T.n_rf)
        return false;
    *fwd_v = (float)(T.sum_fwd / T.n_rf);
    *ref_v = (float)(T.sum_ref / T.n_rf);
    *d2 = T.n_d2 ? (float)(T.sum_d2 / T.n_d2) : 0.0f;
    T.sum_fwd = T.sum_ref = T.sum_d2 = 0.0;
    T.n_rf = T.n_d2 = 0;
    return true;
}

int hal_tx_mic(float *out, int max) {
    int n = 0;
    while (n < max && T.mic_r != T.mic_w)
        out[n++] = T.mic[T.mic_r++ & 255u];
    return n;
}

bool hal_tx_bus_take(void) {
    T.bus_pio = true;
    return true;
}

bool hal_tx_bus_parked(void) {
    return !T.pio_on || T.pio_c >= T.pio_w;
}

void hal_tx_bus_give(void) {
    T.bus_pio = false;
    T.pio_on = false;
}

void hal_tx_hw_status(out_t *o) {
    out_bool(o, "bus_pio", T.bus_pio);
    out_uint(o, "pwm_taken", T.pwm_t);
    out_uint(o, "pio_frames", T.pio_frames);
    out_uint(o, "pio_stalls", T.pio_stalls);
}

// The bank whose network relay is in: its stage drives the antenna.
static int pan_bank(void) {
    uint16_t out = (uint16_t)(S.tca[2] | (S.tca[3] << 8));
    for (int b = 0; b < OSW_BANK_COUNT; b++)
        if (out & TCA_PAN(b))
            return b;
    return -1;
}

// One frame of the PIO: its registers into the Si5351, as at its STOP.
static void pio_frame(uint32_t at) {
    const uint32_t *w = &T.pio[at & (HAL_TX_PIO_N - 1u)];
    uint8_t b[SIPIO_BYTES];
    for (int k = 0; k < 2; k++) {
        uint32_t v = T.pio[(at + 2u + (uint32_t)k) & (HAL_TX_PIO_N - 1u)];
        for (int i = 0; i < 3; i++)
            b[3 * k + i] = (uint8_t)~((v >> (24 - 9 * i)) & 0xFFu);
    }
    if (b[0] == (uint8_t)(SI5351_ADDR << 1) && b[1] == 38)
        for (int j = 0; j < 4; j++)
            S.si[38 + j] = b[2 + j];
    T.pio_next += SIPIO_FRAME + w[0];
    T.pio_frames++;
}

// A millisecond of the transmitter's hardware.
static void tx_hw_ms(void) {
    // the PIO: frames as their time comes, also after the end until it has sent every word written
    if (T.pio_on) {
        uint64_t now_c = (uint64_t)(T.ms + 1u) * 5000u / 13u * SIPIO_PER_PWM;
        while (T.pio_next <= now_c) {
            if (T.pio_c + SIPIO_WORDS > T.pio_w) {
                if (T.run && T.pio_live) {   // the frame is due and not written: late
                    T.pio_stalls++;
                    T.tripped |= HAL_TRIP_LATE;
                    T.env_off = true;
                }
                break;
            }
            pio_frame(T.pio_c);
            T.pio_c += SIPIO_WORDS;
        }
    }
    if (!T.run) {
        T.venv_last = 0.0f;
        T.venv_ms = 0.0f;
        T.fwd_w = T.ref_w = 0.0f;
        if (T.pio_on)   // the PIO's time goes on until it has sent its last frame
            T.ms++;
        return;
    }
    // the PWM: 5000 words in 13 ms; FWD and REF every 8 us
    uint32_t t0 = T.pwm_t, t1 = (T.ms + 1u) * 5000u / 13u;
    int bank = pan_bank();
    float v25 = bank >= 0 ? lim_bands[bank].v_env_25w : 1.0f, gain = 1.0f;
    double s_venv2 = 0.0, s_fwd = 0.0, s_ref = 0.0;
    for (int s = 0; s < TXS_SAMPLES; s++) {
        uint32_t k = t0 + (uint32_t)((uint64_t)(t1 - t0) * (uint32_t)s / TXS_SAMPLES);
        if (!T.env_off && k + 2u > T.pwm_w) {   // the PWM would take a word not written
            T.tripped |= HAL_TRIP_LATE;
            T.env_off = true;
        }
        uint32_t q = 0;
        if (!T.env_off && k >= (uint32_t)T.lead)
            q = T.pwm[(k - (uint32_t)T.lead) & (HAL_TX_PWM_N - 1u)] & 0xFFFFu;
        T.q_max = q > T.q_max ? q : T.q_max;
        float venv = (float)q / (float)(ENV_PWM_TOP + 1u) * S.vin;
        float p = 0.0f;
        if (T.drive && !T.drive_lost && bank >= 0) {
            float r = venv / v25;
            p = 25.0f * r * r;
        }
        float fv = coupler_fwd_v(p / gain), rv = coupler_fwd_v(T.gamma2 * p / gain);
        T.det_f += (fv - T.det_f) * 0.148f;   // RC 50 us at 8 us a sample
        T.det_r += (rv - T.det_r) * 0.148f;
        uint16_t fc = (uint16_t)osw_clampi((int32_t)(T.det_f * (ADC_CODES / ADC_VREF)), 0, 4095);
        uint16_t rc = (uint16_t)osw_clampi((int32_t)(T.det_r * (ADC_CODES / ADC_VREF)), 0, 4095);
        uint32_t trip = txf_sample(&T.fs, fc, rc, q);
        if (trip && !T.env_off) {
            T.tripped |= trip;
            T.env_off = true;
        }
        s_venv2 += (double)venv * venv;
        s_fwd += T.det_f;
        s_ref += T.det_r;
        T.sum_fwd += T.det_f;
        T.sum_ref += T.det_r;
        T.n_rf++;
    }
    for (uint32_t k = t0; k < t1; k++) {   // D^2 of the words out
        uint32_t q = T.env_off ? 0u : T.pwm[k & (HAL_TX_PWM_N - 1u)] & 0xFFFFu;
        float d = (float)q / (float)(ENV_PWM_TOP + 1u);
        T.sum_d2 += (double)d * d;
        T.n_d2++;
    }
    T.pwm_t = t1;
    T.ms++;
    T.venv_ms = (float)(s_venv2 / TXS_SAMPLES);
    T.venv_last = sqrtf(T.venv_ms);
    T.fwd_w = coupler_power_w((float)(s_fwd / TXS_SAMPLES));
    T.ref_w = coupler_power_w((float)(s_ref / TXS_SAMPLES));
    T.pep_w = T.fwd_w > T.pep_w ? T.fwd_w : T.pep_w;
    // the microphone: 15.625 samples a millisecond
    for (T.mic_acc += 15.625f; T.mic_acc >= 1.0f; T.mic_acc -= 1.0f) {
        T.mic_ph += 6.2831853f * T.mic_hz / 15625.0f;
        if (T.mic_ph > 6.2831853f)
            T.mic_ph -= 6.2831853f;
        if (T.mic_w - T.mic_r < 256u)
            T.mic[T.mic_w++ & 255u] = T.mic_amp * sinf(T.mic_ph);
    }
}

// ---------------------------------------------------------------- storage
const void *hal_slot(int slot) {
    return S.flash[slot & 3];
}

bool hal_slot_write(int slot, const void *data, size_t n) {
    if (slot < 0 || slot > 3 || n > HAL_SLOT_SIZE || T.run)   // a flash write would park core 1
        return false;
    memset(S.flash[slot], 0xFF, HAL_SLOT_SIZE);
    memcpy(S.flash[slot], data, n);
    return true;
}

// ---------------------------------------------------------------- system
void hal_get_info(hal_info *i) {
    memset(i, 0, sizeof *i);
    i->platform = "host";
    i->board_id = "0000000000000000";
    i->sys_hz = OSW_SYS_HZ;
    i->flash_size = 4u << 20;
    i->store_offset = i->flash_size - 64u * 1024u;
    i->flash_used = 256u * 1024u;
}

uint32_t hal_core1_ticks(void) {
    return S.core1;
}

void hal_reboot(bool bootsel) {
    (void)bootsel;
    S.reboots++;
}

void hal_lock(void) {}
void hal_unlock(void) {}

void hal_con_write(const char *s, size_t n) {
    if (S.con)
        S.con(s, n);
}

void hal_cat_write(const char *s, size_t n) {
    if (S.cat)
        S.cat(s, n);
}

bool hal_con_connected(void) {
    return true;
}

void *hal_noinit(size_t size) {
    return size <= sizeof g_noinit ? g_noinit : NULL;
}
