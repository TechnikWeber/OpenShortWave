// hal.h on the PC, see sim.h.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "boards.h"
#include "coupler.h"
#include "hal.h"
#include "rx.h"
#include "si5351.h"
#include "sim.h"
#include "simband.h"
#include "simpa.h"
#include "sipio.h"
#include "tx.h"
#include "util.h"

static struct {
    uint32_t now;
    uint32_t us;                // the microseconds since: sim_advance_us
    uint32_t core1;
    bool board;
    osw_board_id id;            // which board: its ID at U203, its stages and sensors
    // Si5351
    uint8_t si[256];
    uint8_t si_status;
    int si_lock_ms;             // after a PLL reset its LOL bit for so long (-1: for ever; 0: none, the default)
    uint8_t si_relock;          // the LOL bits of PLLs still locking
    uint32_t si_relock_until;
    // TCA9555
    uint8_t tca[8];
    uint8_t tca_ptr;
    bool buttons[3];
    bool jp203_cut;
    // ADS1115
    uint16_t ads_cfg;
    uint8_t ads_ptr;
    uint64_t ads_us;            // when the running conversion began
    bool ads_busy;
    int16_t ads_code;           // the last result: the register holds it until the next conversion has ended
    int ads_nack;               // so many starts of a conversion get no acknowledge
    float vin, t_pa;
    bool supply;                // hal_supply: the clocks run
    // encoder
    int32_t enc;
    // flash
    uint8_t flash[4][HAL_SLOT_SIZE];
    uint32_t vmem_ops;          // erases and page programs of the voice memories
    int reboots;
    sim_sink con, cat;
    bool in_tick;
    bool ptt, key[2];
} S;

// ---------------------------------------------------------------- the transmitter's hardware
#define TXS_SAMPLES 125   // pairs of FWD and REF a millisecond: every 8 us
#define FQ_N 8            // frames the PIO has begun whose registers the Si5351 has not yet taken
#define TAP_N 1024        // the measurement tap at the codec's rate, for the receiver (simrx.c): 11 ms
#define CODEC_LATE 17     // the codec's filter delays it by so many of its samples (sim pa real): 0.18 ms
#define DEG 0.017453293f
static struct {
    uint32_t pwm[HAL_TX_PWM_N], pio[HAL_TX_PIO_N];
    bool run, env_off, drive, pio_live, bus_pio, pio_on;
    uint32_t pwm_w, pio_w;      // written
    uint32_t pwm_t, ms;         // PWM words taken; milliseconds since the start
    uint32_t k;                 // PWM periods since the start; the PIO's time runs on after the end
    uint32_t pio_c;             // PIO words the PIO has begun
    uint64_t pio_next;          // when the next frame begins [PIO cycles]
    uint32_t pio_frames, pio_stalls;
    struct {
        uint64_t at;            // when PLL B runs its frequency [PIO cycles]
        uint8_t r[4];           // registers 38..41
        bool pll;               // the frame addresses them
    } fq[FQ_N];
    uint32_t fq_w, fq_r;
    txf_state fs;
    uint32_t tripped;
    double sum_fwd, sum_ref, sum_d2;
    uint32_t n_rf, n_d2;
    float det_f, det_r;         // the detectors behind their RC [V]
    float venv_ms, venv_last, fwd_w, ref_w, pep_w, top_w;
    uint32_t q_max;
    cpx gamma;                  // the reflection of the antenna ...
    float gamma2, swr;          // ... its |reflection|^2, and its SWR
    double ant_f0, ant_q;       // ... from a series resonance at the carrier (sim_set_antenna_res), f0 0: fixed
    bool drive_lost;
    sim_stage stage;            // a fault of the stage (sim_set_stage)
    uint32_t stall_until;
    float mic_hz, mic_amp, mic_ph, mic_acc;
    float mic[256];
    uint32_t mic_w, mic_r;
    // the RF at the stage against the receive LO, for the receiver on the measurement tap
    double ph;                  // the carrier's phase [rad]
    double cyc;                 // ... unwrapped: the cycles CLK2 ran ahead of the receive LO since the start
    double f_off;               // CLK2 - the receive LO [Hz], from the Si5351's registers
    cpx tap[TAP_N];
    uint32_t tap_w, tap_r;
    cpx late[CODEC_LATE];
    int late_i;
    double acc_re, acc_im;
    int acc_f;                  // of the codec's sample under way: its time so far, in 1/160
} T;

static struct {   // the voice at the microphone (voice_sample)
    uint32_t rng;
    int phrase, syl;            // samples left
    bool in_phrase, in_syl;
    float level, pitch, env, ph, c[3], y1[3], y2[3];
} V;
static void voice_start(void);

// What the real hardware does, against which the firmware calibrates itself (the console's sim pa, sim tx, sim
// xtal). The defaults: what the chain assumes (txdsp.c), an ideal stage and an exact crystal.
static struct {
    float env_true;             // PWM periods from a PWM word to V_ENV at the stage (the converter's filter)
    int si_true;                // PIO cycles from a frame's START until PLL B runs its frequency
    float amam, ampm_deg, ampm_v0, ft_db, ft_deg;   // the stage, as sim/polar/polarsim.py PA
    bool real;                  // the computed one instead, into the antenna there is, with the converter's filter and
                                // the codec's delay (simpa.h): env_true, amam and ampm count no more
    double xtal_ppb;            // the crystal's real error
    cpx ft;                     // the feedthrough as a phasor
} M;

static const float k_rx_fs[OSW_BANK_COUNT] = RX_DBM_FS;   // the receiver's full scale (rx.h) [dBm]

// The board that is simulated: its stages, sensors and tap, whatever the firmware takes it for (g_brd). The coupler's
// curve is the firmware's (coupler.c, of g_brd): it transmits only when both are the same.
static const osw_board *hw(void) {
    const osw_board *b = board_get(S.id);
    return b ? b : board_get(BOARD_25W);
}

static void f_update(void);

static void m_default(void) {
    M.env_true = 4.0f;   // txd_default_config: env_lead
    M.si_true = SIPIO_STOP;
    M.amam = 0.0f;
    M.ampm_deg = 0.0f;
    M.ampm_v0 = 0.2f;
    M.ft_db = -300.0f;
    M.ft_deg = 90.0f;
    M.real = false;
    M.xtal_ppb = 0.0;
    M.ft = (cpx){0.0f, 0.0f};
}

static uint8_t g_noinit[sizeof(app_noinit) + 64];

static void lock_reset(void);

void sim_reset(bool board) {
    lock_reset();
    uint8_t flash[4][HAL_SLOT_SIZE];
    memcpy(flash, S.flash, sizeof flash);
    sim_sink con = S.con, cat = S.cat;
    memset(&S, 0, sizeof S);
    memcpy(S.flash, flash, sizeof flash);
    S.con = con;
    S.cat = cat;
    S.now = 1000;
    S.board = board;
    S.id = BOARD_25W;
    S.si_status = 0x01;   // REVID 1, both PLLs locked
    S.tca[2] = S.tca[3] = 0xFF;   // outputs register at power-on
    S.tca[6] = S.tca[7] = 0xFF;   // all inputs
    S.vin = 13.8f;
    S.t_pa = 25.0f;
    memset(&T, 0, sizeof T);
    m_default();
}

static uint8_t g_vmem[HAL_VMEM_N][HAL_VMEM_SIZE];   // the voice memories' flash: kept by sim_reset
static uint8_t g_qlog[HAL_QLOG_SIZE];                 // the QSO log's: kept too
static bool g_qlog_blank;                              // ... erased once
static uint8_t g_pics[HAL_PICS_N][HAL_PICS_SIZE] __attribute__((aligned(8)));   // and the SSTV pictures

void sim_set_board(osw_board_id id) {
    S.id = id;
}

void sim_erase_flash(void) {
    memset(S.flash, 0xFF, sizeof S.flash);
    memset(g_vmem, 0xFF, sizeof g_vmem);
    memset(g_pics, 0xFF, sizeof g_pics);
    memset(g_qlog, 0xFF, sizeof g_qlog);
    g_qlog_blank = true;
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
static void mic_ms(void);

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

#define SIM_VIN_REG 6.5f   // below: the regulators' outputs are gone

static bool fed(void) {   // the Si5351 of the bench runs on the Pico's 3.3 V
    return !S.board || S.vin >= SIM_VIN_REG;
}

void sim_set_vin(float v) {
    S.vin = v;
    if (!fed()) {
        memset(S.si, 0, sizeof S.si);
        S.si_relock = 0;
        f_update();
    }
}

float sim_vin(void) {
    return S.vin;
}

bool sim_codec_on(void) {
    return S.supply && fed();
}

void hal_supply(bool on) {
    S.supply = on;
}

void sim_set_pa_temp(float c) {
    S.t_pa = c;
}

void sim_set_jp203_cut(bool cut) {
    S.jp203_cut = cut;
}

bool sim_jp203_cut(void) {
    return S.jp203_cut;
}

void sim_set_si_status(uint8_t status) {
    S.si_status = status;
}

void sim_set_si_lock_ms(int ms) {
    S.si_lock_ms = ms;
    if (!ms)
        S.si_relock = 0;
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

static float swr_of(float gamma2) {
    float g = sqrtf(gamma2);
    return g < 0.999f ? (1.0f + g) / (1.0f - g) : 999.0f;
}

static float gamma_set(cpx g) {
    T.gamma = g;
    T.gamma2 = g.re * g.re + g.im * g.im;
    T.swr = swr_of(T.gamma2);
    return T.swr;
}

void sim_set_antenna_deg(float swr, float deg) {
    float g = swr <= 1.0f ? 0.0f : (swr - 1.0f) / (swr + 1.0f);
    gamma_set((cpx){g * cosf(deg * DEG), g * sinf(deg * DEG)});
    T.ant_f0 = 0.0;
}

void sim_set_antenna(float swr) {
    sim_set_antenna_deg(swr, 0.0f);
}

// A resonant antenna: 50 ohm in series with a reactance of q (f/f0 - f0/f) times 50 ohm, so the reflection is
// j x / (2 + j x) with x = q (f/f0 - f0/f): SWR 1 at f0, SWR 2 where x is 0.707.
static cpx ant_gamma(double f_hz) {
    double x = T.ant_q * (f_hz / T.ant_f0 - T.ant_f0 / f_hz), d = 4.0 + x * x;
    return (cpx){(float)(x * x / d), (float)(2.0 * x / d)};
}

void sim_set_antenna_res(double f0_hz, double q) {
    T.ant_f0 = f0_hz;
    T.ant_q = q;
}

double sim_antenna_res(double *q) {
    if (q)
        *q = T.ant_q;
    return T.ant_f0;
}

float sim_antenna_swr(double f_hz) {
    cpx g = T.ant_f0 > 0.0 ? ant_gamma(f_hz) : T.gamma;
    return swr_of(g.re * g.re + g.im * g.im);
}

void sim_set_drive_lost(bool lost) {
    T.drive_lost = lost;
}

void sim_set_stage(sim_stage s) {
    T.stage = s;
}

void sim_set_mic(float hz, float amp) {
    if (hz < 0.0f && T.mic_hz >= 0.0f)
        voice_start();
    T.mic_hz = hz;
    T.mic_amp = amp;
}

void sim_set_tx_timing(float env_periods, int si_cycles) {
    M.env_true = env_periods < 1.0f ? 1.0f : env_periods > 40.0f ? 40.0f : env_periods;
    M.si_true = si_cycles < 0 ? 0 : si_cycles;
}

void sim_set_pa(float amam, float ampm_deg, float ampm_v0, float ft_db, float ft_deg) {
    M.amam = amam;
    M.ampm_deg = ampm_deg;
    M.ampm_v0 = ampm_v0 > 0.01f ? ampm_v0 : 0.01f;
    M.ft_db = ft_db;
    M.ft_deg = ft_deg;
    float a = ft_db > -200.0f ? powf(10.0f, ft_db / 20.0f) : 0.0f;
    M.ft = (cpx){a * cosf(ft_deg * DEG), a * sinf(ft_deg * DEG)};
}

void sim_set_pa_real(bool on) {
    M.real = on;
}

void sim_set_xtal_ppb(double ppb) {
    M.xtal_ppb = ppb;
    f_update();
}

void sim_get_model(sim_model *m) {
    m->env_true = M.env_true;
    m->si_true = M.si_true;
    m->amam = M.amam;
    m->ampm_deg = M.ampm_deg;
    m->ampm_v0 = M.ampm_v0;
    m->ft_db = M.ft_db;
    m->ft_deg = M.ft_deg;
    m->real = M.real;
    m->xtal_ppb = M.xtal_ppb;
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
    s->top_w = T.top_w;
    s->q_max = T.q_max;
}

void sim_tx_clear(void) {
    T.pep_w = T.top_w = 0.0f;
    T.q_max = 0;
}

// ---------------------------------------------------------------- time
uint32_t hal_ms(void) {
    return S.now;
}

uint64_t hal_us(void) {
    return (uint64_t)S.now * 1000u + S.us;
}

void hal_delay_ms(uint32_t ms) {
    for (uint32_t i = 0; i < ms; i++)
        tick();
}

void sim_advance_us(uint32_t us) {
    S.us += us;
    while (S.us >= 1000u) {
        S.us -= 1000u;
        hal_delay_ms(1);
    }
}

// ---------------------------------------------------------------- Si5351
bool hal_si_write(uint8_t reg, const uint8_t *data, int n) {
    if (T.bus_pio)   // the PIO has the bus
        return false;
    if (!fed())   // SDA low: an acknowledge from nobody
        return true;
    for (int i = 0; i < n; i++) {
        uint8_t r = (uint8_t)(reg + i);
        if (r == SI_REG_STATUS)
            continue;
        S.si[r] = data[i];
        if (r == SI_REG_PLL_RESET && S.si_lock_ms) {
            S.si_relock |= (uint8_t)(((data[i] & 0x80u) ? SI_ST_LOL_B : 0) | ((data[i] & 0x20u) ? SI_ST_LOL_A : 0));
            S.si_relock_until = S.si_lock_ms < 0 ? 0xFFFFFFFFu : S.now + (uint32_t)S.si_lock_ms;
        }
    }
    f_update();
    return true;
}

bool hal_si_read(uint8_t reg, uint8_t *data, int n) {
    if (T.bus_pio)
        return false;
    if (S.si_relock && S.now >= S.si_relock_until)
        S.si_relock = 0;
    for (int i = 0; i < n; i++) {
        uint8_t r = (uint8_t)(reg + i);
        data[i] = !fed() ? 0 : r == SI_REG_STATUS ? (uint8_t)(S.si_status | S.si_relock) : S.si[r];
    }
    return true;
}

bool hal_si_probe(uint8_t addr) {
    return addr == SI5351_ADDR || !fed();
}

// ---------------------------------------------------------------- main bus devices
static uint16_t tca_inputs(void) {
    uint16_t out = (uint16_t)(S.tca[2] | (S.tca[3] << 8));
    uint16_t cfg = (uint16_t)(S.tca[6] | (S.tca[7] << 8));   // 1 = input
    uint16_t in = 0xFFFF;                                      // pull-ups on the free pins and buttons
    if (S.id != BOARD_5W)   // the board ID: P00 on GND; P01 as well: an ID no firmware knows
        in &= (uint16_t)~(S.id == BOARD_25W ? TCA_ID0 : TCA_ID0 | TCA_ID1);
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
    float venv = sqrtf(T.venv_ms), ipa = 0.05f + (venv > 0.1f ? T.fwd_w / (0.8f * venv) : 0.0f);
    if (T.stage == SIM_STAGE_SHORT)
        ipa += venv * hw()->ipa_a_per_v / 0.2f;   // converter, shunt and choke: 0.08 ohm, 0.4 on the 5 W board
    else if (T.stage == SIM_STAGE_NETWORK && T.drive)
        ipa += 0.5f * venv * hw()->lim->p_rated_w / 100.0f;
    switch (ch) {
    case ADS_CH_IPA: return ipa / hw()->ipa_a_per_v;
    case ADS_CH_VIN: return S.vin / VIN_PER_V;
    case ADS_CH_TEMP: return TEMP_V0 + S.t_pa * TEMP_V_PER_K;
    default: return T.venv_last / VENV_PER_V;
    }
}

// A conversion of the ADS1115 at 860 samples/s takes up to 1.32 ms: the rate is good to 10 %, and it wakes up first.
#define ADS_US 1320u

static void ads_end(void) {
    if (!S.ads_busy || hal_us() - S.ads_us < ADS_US)
        return;
    int ch = ((S.ads_cfg >> 12) & 7) - 4;
    S.ads_code = (int16_t)(ads_volts(ch < 0 ? 0 : ch) / 4.096f * 32768.0f);
    S.ads_busy = false;
}

void sim_ads_nack(int n) {
    S.ads_nack = n;
}

static bool present(uint8_t addr) {
    if (!S.board)
        return false;
    return addr == I2C_ADDR_TCA9555 || addr == I2C_ADDR_ADS1115 || addr == I2C_ADDR_SC18IS606 ||
           (addr == I2C_ADDR_PCM3060 && sim_codec_on());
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
        if ((d[0] & 3) == 1 && n >= 3 && S.ads_nack > 0) {
            S.ads_nack--;
            return false;
        }
        S.ads_ptr = d[0] & 3;
        if (S.ads_ptr == 1 && n >= 3) {
            ads_end();
            S.ads_cfg = (uint16_t)((d[1] << 8) | d[2]);
            S.ads_us = hal_us();
            S.ads_busy = (d[1] & 0x80) != 0;   // OS: start a conversion
        }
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
        ads_end();
        uint16_t v = S.ads_ptr == 0 ? (uint16_t)S.ads_code : S.ads_cfg;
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
    (void)env_lead;   // the converter delays the envelope as it does (sim tx env=), whatever the chain assumes
    T.run = true;
    T.env_off = false;
    T.pio_live = pio;
    T.pio_on = true;
    T.pwm_t = T.ms = T.k = 0;
    T.pio_c = 0;
    T.pio_next = 0;
    T.fq_w = T.fq_r = 0;
    T.tripped = 0;
    T.sum_fwd = T.sum_ref = T.sum_d2 = 0.0;
    T.n_rf = T.n_d2 = 0;
    T.det_f = T.det_r = 0.0f;
    T.mic_w = T.mic_r = 0;
    T.mic_acc = 0.0f;
    T.ph = 0.0;
    T.tap_w = T.tap_r = 0;
    T.acc_re = T.acc_im = 0.0;
    T.acc_f = 0;
    simpa_env_reset();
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

bool hal_tx_match(float *fwd_v, float *exp_v) {
    txf_sums t = T.fs.sum;
    T.fs.sum = (txf_sums){0, 0, 0};
    return txf_means(&t, fwd_v, exp_v);
}

int hal_tx_mic(float *out, int max) {
    int n = 0;
    while (n < max && T.mic_r != T.mic_w)
        out[n++] = T.mic[T.mic_r++ & 255u];
    return n;
}

int hal_rx_mic(float *out, int max) {
    return T.run ? 0 : hal_tx_mic(out, max);
}

bool hal_tx_bus_take(void) {
    T.bus_pio = true;
    return true;
}

bool hal_tx_bus_parked(void) {   // every frame sent, its STOP past and its registers taken
    return !T.pio_on ||
           (T.pio_c >= T.pio_w && T.fq_r == T.fq_w && T.pio_next <= (uint64_t)T.k * SIPIO_PER_PWM);
}

void hal_tx_bus_give(void) {
    T.bus_pio = false;
    T.pio_on = false;
    T.fq_r = T.fq_w;   // a frame cut short does not count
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

int sim_band_bank(void) {
    uint16_t out = (uint16_t)(S.tca[2] | (S.tca[3] << 8)), cfg = (uint16_t)(S.tca[6] | (S.tca[7] << 8));
    out &= (uint16_t)~cfg;   // a relay line set as input stays low
    for (int b = 0; b < OSW_BANK_COUNT; b++)
        if (out & TCA_BAND(b))
            return b;
    return -1;
}

// ---------------------------------------------------------------- the Si5351 as it runs
// A PLL's or MultiSynth's divider from its 8 registers (P1, P2, P3; AN619).
static double si_ratio(const uint8_t *r) {
    uint32_t p3 = ((uint32_t)(r[5] >> 4) << 16) | ((uint32_t)r[0] << 8) | r[1];
    uint32_t p1 = ((uint32_t)(r[2] & 3u) << 16) | ((uint32_t)r[3] << 8) | r[4];
    uint32_t p2 = ((uint32_t)(r[5] & 15u) << 16) | ((uint32_t)r[6] << 8) | r[7];
    return p3 ? ((double)p1 + 512.0 + (double)p2 / (double)p3) / 128.0 : 0.0;
}

// Output x [Hz] from its MultiSynth, its R divider and the PLL its control register picks, with the real crystal.
static double si_out_hz(int x) {
    const uint8_t *ms = &S.si[SI_REG_MS0 + 8 * x];
    double d = si_ratio(ms) * (double)(1u << ((ms[2] >> 4) & 7u));
    double pll = si_ratio(&S.si[(S.si[SI_REG_CLK0 + x] & 0x20u) ? SI_REG_PLLB : SI_REG_PLLA]);
    return d > 0.0 ? SI_XTAL_HZ * (1.0 + M.xtal_ppb * 1e-9) * pll / d : 0.0;
}

double sim_tx_cycles(void) {
    return T.cyc;
}

double sim_lo_hz(void) {   // CLK0 is 4 x the receive LO
    return si_out_hz(0) / 4.0;
}

static void f_update(void) {
    T.f_off = si_out_hz(2) - sim_lo_hz();
}

// ---------------------------------------------------------------- the stage, the tap
// The stage's output phasor for a unit drive and V_ENV of v times that of the rated power (polarsim.pa_char).
static cpx stage(float v) {
    float ve = v > 0.0f ? v : 0.0f;
    float g = ve * (1.0f + M.amam * (1.0f - ve));
    float th = M.ampm_deg != 0.0f ? M.ampm_deg * DEG * expf(-ve / M.ampm_v0) : 0.0f;
    return (cpx){g * cosf(th) + M.ft.re, g * sinf(th) + M.ft.im};
}

// One PWM period of the RF into the codec's samples, each the mean over its time: 39 every 160 periods (93.75 kHz
// against 384.6 kHz). A period across the border of two samples belongs to both, in parts: whole periods would make
// the samples come unevenly, and the carrier, 12 kHz from the receive LO, jitter by 3 degrees.
static void tap_push(cpx y) {
    int part = 160 - T.acc_f < 39 ? 160 - T.acc_f : 39;
    T.acc_re += part * (double)y.re;
    T.acc_im += part * (double)y.im;
    T.acc_f += part;
    if (T.acc_f == 160) {
        if (T.tap_w - T.tap_r < TAP_N) {
            T.tap[T.tap_w & (TAP_N - 1u)] = (cpx){(float)(T.acc_re / 160.0), (float)(T.acc_im / 160.0)};
            T.tap_w++;
        }
        T.acc_f = 39 - part;
        T.acc_re = T.acc_f * (double)y.re;
        T.acc_im = T.acc_f * (double)y.im;
    }
}

int sim_tap_take(cpx *out, int max) {
    int n = 0;
    while (n < max && T.tap_r != T.tap_w) {
        cpx x = T.tap[T.tap_r++ & (TAP_N - 1u)];
        out[n++] = M.real ? T.late[T.late_i] : x;
        T.late[T.late_i] = x;
        T.late_i = (T.late_i + 1) % CODEC_LATE;
    }
    return n;
}

bool sim_tr(void) {
    return (sim_tca_outputs() & TCA_TR) != 0;
}

// The PIO begins a frame: the Si5351 takes its registers si_true cycles after its START.
static void pio_begin(uint32_t at) {
    const uint32_t *w = &T.pio[at & (HAL_TX_PIO_N - 1u)];
    uint8_t b[SIPIO_BYTES];
    for (int k = 0; k < 2; k++) {
        uint32_t v = T.pio[(at + 2u + (uint32_t)k) & (HAL_TX_PIO_N - 1u)];
        for (int i = 0; i < 3; i++)
            b[3 * k + i] = (uint8_t)~((v >> (24 - 9 * i)) & 0xFFu);
    }
    if (T.fq_w - T.fq_r >= FQ_N)   // never: at most two are under way
        T.fq_r++;
    uint32_t i = T.fq_w++ % FQ_N;
    T.fq[i].at = T.pio_next + SIPIO_START + w[0] + (uint64_t)M.si_true;
    T.fq[i].pll = b[0] == (uint8_t)(SI5351_ADDR << 1) && b[1] == 38;
    memcpy(T.fq[i].r, &b[2], 4);
    T.pio_next += SIPIO_FRAME + w[0];
    T.pio_frames++;
}

static float word_q(uint32_t i) {
    return (float)(T.pwm[i & (HAL_TX_PWM_N - 1u)] & 0xFFFFu);
}

// A millisecond of the transmitter's hardware, a PWM period at a time.
static void tx_hw_ms(void) {
    mic_ms();
    if (!T.run && !T.pio_on) {
        T.venv_last = 0.0f;
        T.venv_ms = 0.0f;
        T.fwd_w = T.ref_w = 0.0f;
        return;
    }
    uint32_t k0 = T.k, k1 = (T.ms + 1u) * 5000u / 13u;   // 5000 PWM periods in 13 ms
    int bank = pan_bank();
    const osw_board *b = hw();
    float rated = b->lim->p_rated_w, gain = 1.0f;
    const lim_band *lb = &b->lim->band[bank >= 0 ? bank : 0];
    float v_rated = osw_interp(lb->f_mhz, lb->v_env_rated, LIM_NF, (float)(si_out_hz(2) * 1e-6));
    float dbm = 10.0f * log10f(rated * 1000.0f);
    float a_tap = bank >= 0 ? powf(10.0f, (dbm - b->tap_db[bank] - k_rx_fs[bank]) / 20.0f) : 0.0f;
    bool clk2 = !(S.si[SI_REG_OE] & 0x04u);
    if (T.ant_f0 > 0.0)
        gamma_set(ant_gamma(si_out_hz(2)));
    if (M.real && bank >= 0) {
        simpa_load(b->id == BOARD_5W, bank, T.gamma);
        a_tap *= hypotf(1.0f + T.gamma.re, T.gamma.im);   // the tap hears the voltage on the antenna's line
    }
    double dph = 6.283185307179586 * T.f_off * (390.0 / 150e6);
    double s_venv2 = 0.0, s_fwd = 0.0, s_ref = 0.0;
    int s = 0, ns = 0;
    bool stalled = false;
    for (uint32_t k = k0; k < k1; k++) {
        uint64_t c1 = (uint64_t)(k + 1u) * SIPIO_PER_PWM;
        // the PIO begins its frames as their time comes, and the Si5351 takes them
        while (T.pio_on && T.pio_next < c1) {
            if (T.pio_c + SIPIO_WORDS > T.pio_w) {   // due and not written: late
                if (T.run && T.pio_live && !stalled) {
                    T.pio_stalls++;
                    T.tripped |= HAL_TRIP_LATE;
                    T.env_off = true;
                    stalled = true;
                }
                break;
            }
            pio_begin(T.pio_c);
            T.pio_c += SIPIO_WORDS;
        }
        double adj = 0.0;   // the part of the period before a change still runs at the old frequency
        while (T.fq_r != T.fq_w && T.fq[T.fq_r % FQ_N].at < c1) {
            uint32_t i = T.fq_r++ % FQ_N;
            if (T.fq[i].pll) {
                uint64_t c0 = c1 - SIPIO_PER_PWM, at = T.fq[i].at;
                double fr = at > c0 ? (double)(at - c0) / SIPIO_PER_PWM : 0.0;
                memcpy(&S.si[38], T.fq[i].r, 4);
                f_update();
                double d1 = 6.283185307179586 * T.f_off * (390.0 / 150e6);
                adj += (dph - d1) * fr;
                dph = d1;
            }
        }
        // the envelope: the word put out now, and V_ENV at the stage env_true periods later
        float v = 0.0f, q = 0.0f, p = 0.0f;
        uint32_t q_out = 0;
        if (T.run) {
            if (!T.env_off && k + 2u > T.pwm_w) {   // the PWM would take a word not written
                T.tripped |= HAL_TRIP_LATE;
                T.env_off = true;
            }
            if (!T.env_off) {
                q_out = T.pwm[k & (HAL_TX_PWM_N - 1u)] & 0xFFFFu;
                float pos = (float)k - M.env_true;
                if (pos >= 0.0f) {
                    uint32_t i0 = (uint32_t)pos;
                    float fr = pos - (float)i0;
                    q = word_q(i0) + fr * (word_q(i0 + 1u) - word_q(i0));
                }
            }
            v = q / (float)(ENV_PWM_TOP + 1u) * S.vin;
            if (M.real) {
                v = simpa_env((float)q_out / (float)(ENV_PWM_TOP + 1u) * S.vin);
                v = v > 0.0f ? v : 0.0f;
                q = v / S.vin * (float)(ENV_PWM_TOP + 1u);
            }
            T.sum_d2 += (double)q_out * q_out / ((double)(ENV_PWM_TOP + 1u) * (ENV_PWM_TOP + 1u));
            T.n_d2++;
        }
        // the RF: the stage on its band, driven while CLK2 runs
        cpx y = {0.0f, 0.0f};
        if (T.run && T.drive && !T.drive_lost && T.stage == SIM_STAGE_OK && bank >= 0 && clk2) {
            cpx c = M.real ? simpa_c(v / v_rated) : stage(v / v_rated);
            p = rated * (c.re * c.re + c.im * c.im);
            T.top_w = p > T.top_w ? p : T.top_w;
            float cs = (float)cos(T.ph), sn = (float)sin(T.ph);
            y = (cpx){a_tap * (c.re * cs - c.im * sn), a_tap * (c.re * sn + c.im * cs)};
        }
        T.ph += dph + adj;
        T.cyc += (dph + adj) * (1.0 / 6.283185307179586);
        if (T.ph > 3.141592653589793 || T.ph < -3.141592653589793)
            T.ph -= 6.283185307179586 * floor(T.ph / 6.283185307179586 + 0.5);
        tap_push(y);
        // FWD and REF every 8 us, through their RC, and the fast checks
        if (T.run && s < TXS_SAMPLES && k == k0 + (uint32_t)((uint64_t)(k1 - k0) * (uint32_t)s / TXS_SAMPLES)) {
            s++;
            uint32_t qi = (uint32_t)(q + 0.5f);
            T.q_max = qi > T.q_max ? qi : T.q_max;
            // REF as the coupler's tables give it for this SWR at this FWD (coupler25.py: the diodes compress the
            // small REF of a low power far more than FWD, so REF is not FWD's curve at the reflected power)
            float fv = coupler_fwd_v(p / gain), rv = fv * coupler_ref_ratio_typ(fv, T.swr);
            T.det_f += (fv - T.det_f) * 0.148f;   // RC 50 us at 8 us a sample
            T.det_r += (rv - T.det_r) * 0.148f;
            uint16_t fc = (uint16_t)osw_clampi((int32_t)(T.det_f * (ADC_CODES / ADC_VREF)), 0, 4095);
            uint16_t rc = (uint16_t)osw_clampi((int32_t)(T.det_r * (ADC_CODES / ADC_VREF)), 0, 4095);
            uint32_t trip = txf_sample(&T.fs, fc, rc, qi);
            if (trip && !T.env_off) {
                T.tripped |= trip;
                T.env_off = true;
            }
            s_venv2 += (double)v * v;
            s_fwd += T.det_f;
            s_ref += T.det_r;
            T.sum_fwd += T.det_f;
            T.sum_ref += T.det_r;
            T.n_rf++;
            ns++;
        }
    }
    T.k = k1;
    T.ms++;
    if (!T.run) {   // the PIO's time goes on until it has sent its last frame
        T.venv_last = 0.0f;
        T.venv_ms = 0.0f;
        T.fwd_w = T.ref_w = 0.0f;
        return;
    }
    T.pwm_t = k1;
    T.venv_ms = ns ? (float)(s_venv2 / ns) : 0.0f;
    T.venv_last = sqrtf(T.venv_ms);
    T.fwd_w = ns ? coupler_power_w((float)(s_fwd / ns)) : 0.0f;
    T.ref_w = ns ? coupler_power_w((float)(s_ref / ns)) : 0.0f;
    T.pep_w = T.fwd_w > T.pep_w ? T.fwd_w : T.pep_w;
}

// Somebody at the microphone (sim_set_mic with SIM_MIC_VOICE): the pulses of the vocal cords and some breath through
// three formants that move from syllable to syllable, in phrases of one to three seconds. It always says the same.
static float voice_uni(void) {
    V.rng = V.rng * 1664525u + 1013904223u;
    return (float)(V.rng >> 8) / 16777216.0f;
}

static void voice_start(void) {
    memset(&V, 0, sizeof V);
    V.rng = 7u;
}

static float voice_sample(void) {   // about 1 at the peaks of the loudest syllables
    static const float fc[3] = {550.0f, 1350.0f, 2350.0f}, spread[3] = {250.0f, 500.0f, 350.0f};
    static const float r[3] = {0.972f, 0.962f, 0.955f}, w[3] = {0.030f, 0.050f, 0.065f};
    if (--V.phrase <= 0) {
        V.in_phrase = !V.in_phrase;
        V.phrase = (int)(15625.0f * (V.in_phrase ? 1.4f + 1.6f * voice_uni() : 0.12f + 0.25f * voice_uni()));
        V.syl = 0;
    }
    if (--V.syl <= 0) {
        V.in_syl = V.in_phrase && !V.in_syl;
        V.syl = (int)(15625.0f * (V.in_syl ? 0.08f + 0.14f * voice_uni() : 0.02f + 0.05f * voice_uni()));
        if (V.in_syl) {
            V.level = 0.4f + 0.6f * voice_uni();
            V.pitch = 105.0f + 45.0f * voice_uni();
            for (int k = 0; k < 3; k++)
                V.c[k] = 2.0f * r[k] * cosf(6.2831853f / 15625.0f * (fc[k] + spread[k] * (voice_uni() - 0.5f)));
        }
    }
    V.env += ((V.in_syl ? V.level : 0.0f) - V.env) * 0.004f;   // 16 ms
    V.ph += V.pitch / 15625.0f;
    float x = 0.35f * (voice_uni() - 0.5f);
    if (V.ph >= 1.0f) {
        V.ph -= 1.0f;
        x += 6.0f;
    }
    float y = 0.0f;
    for (int k = 0; k < 3; k++) {
        float n = x + V.c[k] * V.y1[k] - r[k] * r[k] * V.y2[k];
        V.y2[k] = V.y1[k];
        V.y1[k] = n;
        y += w[k] * n;
    }
    return osw_clampf(y * V.env, -1.0f, 1.0f);
}

// The microphone, 15.625 samples a millisecond, while receiving too.
static void mic_ms(void) {
    for (T.mic_acc += 15.625f; T.mic_acc >= 1.0f; T.mic_acc -= 1.0f) {
        float x;
        if (T.mic_hz < 0.0f) {
            x = voice_sample();
        } else {
            T.mic_ph += 6.2831853f * T.mic_hz / 15625.0f;
            if (T.mic_ph > 6.2831853f)
                T.mic_ph -= 6.2831853f;
            x = sinf(T.mic_ph);
        }
        if (T.mic_w - T.mic_r < 256u)
            T.mic[T.mic_w++ & 255u] = T.mic_amp * x;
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

const uint8_t *hal_vmem(int i) {
    return g_vmem[i & (HAL_VMEM_N - 1)];
}

bool hal_vmem_erase(int i, uint32_t off) {
    if (i < 0 || i >= HAL_VMEM_N || off >= HAL_VMEM_SIZE || (off & (HAL_VMEM_SECTOR - 1u)) || T.run)
        return false;
    memset(&g_vmem[i][off], 0xFF, HAL_VMEM_SECTOR);
    S.vmem_ops++;
    return true;
}

bool hal_vmem_page(int i, uint32_t off, const uint8_t *page) {
    if (i < 0 || i >= HAL_VMEM_N || off >= HAL_VMEM_SIZE || (off & (HAL_VMEM_PAGE - 1u)) || T.run)
        return false;
    for (uint32_t k = 0; k < HAL_VMEM_PAGE; k++)   // programming clears bits, never sets them
        g_vmem[i][off + k] &= page[k];
    S.vmem_ops++;
    return true;
}

const uint8_t *hal_pics(int i) {
    return g_pics[i >= 0 && i < HAL_PICS_N ? i : 0];
}

bool hal_pics_erase(int i, uint32_t off) {
    if (i < 0 || i >= HAL_PICS_N || off >= HAL_PICS_SIZE || (off & (HAL_PICS_SECTOR - 1u)) || T.run)
        return false;
    memset(&g_pics[i][off], 0xFF, HAL_PICS_SECTOR);
    return true;
}

bool hal_pics_page(int i, uint32_t off, const uint8_t *page) {
    if (i < 0 || i >= HAL_PICS_N || off >= HAL_PICS_SIZE || (off & (HAL_PICS_PAGE - 1u)) || T.run)
        return false;
    if ((uintptr_t)page - (uintptr_t)g_pics < sizeof g_pics)   // the board cannot read the flash while it writes it
        return false;
    for (uint32_t k = 0; k < HAL_PICS_PAGE; k++)
        g_pics[i][off + k] &= page[k];
    return true;
}

const uint8_t *hal_qlog(void) {
    if (!g_qlog_blank) {   // a new chip
        memset(g_qlog, 0xFF, sizeof g_qlog);
        g_qlog_blank = true;
    }
    return g_qlog;
}

bool hal_qlog_erase(uint32_t off) {
    if (off >= HAL_QLOG_SIZE || (off & (HAL_QLOG_SECTOR - 1u)) || T.run)
        return false;
    hal_qlog();
    memset(&g_qlog[off], 0xFF, HAL_QLOG_SECTOR);
    return true;
}

bool hal_qlog_page(uint32_t off, const uint8_t *page) {
    if (off >= HAL_QLOG_SIZE || (off & (HAL_QLOG_PAGE - 1u)) || T.run)
        return false;
    hal_qlog();
    for (uint32_t k = 0; k < HAL_QLOG_PAGE; k++)
        g_qlog[off + k] &= page[k];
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
    i->data_offset = i->store_offset - (uint32_t)(sizeof g_vmem + sizeof g_pics);
    i->flash_used = 256u * 1024u;
}

uint32_t hal_core1_ticks(void) {
    return S.core1;
}

uint32_t hal_stack_free(void) {
    return 0;   // the PC's stack is another
}

uint32_t hal_core1_stack_free(void) {
    return 0;
}

void hal_reboot(bool bootsel) {
    (void)bootsel;
    S.reboots++;
}

void hal_mark(int core, uint8_t where) {
    (void)core;
    (void)where;
}

// hal_lock as the RP2350 takes it, a spin lock: the core that holds it must not take it again (it would spin for
// ever), and core 1's tick must not find it held by core 0 (core 0 waited or slept inside it: on the board core 1
// would spin meanwhile and its tick, which feeds the watchdog, stop).
static struct {
    int depth[2];
    uint32_t errors;
    char last[96];
} L;

static void lock_reset(void) {   // a new start: nobody holds it (the count of errors stays)
    L.depth[0] = L.depth[1] = 0;
}

static void lock_error(const char *what) {
    L.errors++;
    snprintf(L.last, sizeof L.last, "%s, at %lu ms", what, (unsigned long)S.now);
}

void hal_lock(void) {
    int c = S.in_tick ? 1 : 0;
    if (L.depth[c])
        lock_error(c ? "core 1 took hal_lock it held" : "core 0 took hal_lock it held");
    else if (c && L.depth[0])
        lock_error("core 1's tick found hal_lock held by core 0");
    L.depth[c]++;
}

void hal_unlock(void) {
    int c = S.in_tick ? 1 : 0;
    if (!L.depth[c]) {
        lock_error(c ? "core 1 released hal_lock it did not hold" : "core 0 released hal_lock it did not hold");
        return;
    }
    L.depth[c]--;
}

uint32_t sim_lock_errors(const char **last) {
    if (last)
        *last = L.last;
    return L.errors;
}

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

static uint32_t g_usb_reconnects;

void hal_usb_reconnect(void) {   // no USB here: counted for the tests
    g_usb_reconnects++;
}

uint32_t sim_usb_reconnects(void) {
    return g_usb_reconnects;
}

void *hal_noinit(size_t size) {
    return size <= sizeof g_noinit ? g_noinit : NULL;
}
