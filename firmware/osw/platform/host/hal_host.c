// hal.h on the PC, see sim.h.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "hal.h"
#include "sim.h"
#include "si5351.h"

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
} S;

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

static void tick(void) {
    S.now++;
    S.core1++;
    if (!S.in_tick) {
        S.in_tick = true;
        app_fast_tick();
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
    for (int i = 0; i < n; i++) {
        uint8_t r = (uint8_t)(reg + i);
        if (r == SI_REG_STATUS)
            continue;
        S.si[r] = data[i];
    }
    return true;
}

bool hal_si_read(uint8_t reg, uint8_t *data, int n) {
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
    switch (ch) {
    case ADS_CH_IPA: return 0.05f / IPA_A_PER_V;
    case ADS_CH_VIN: return S.vin / VIN_PER_V;
    case ADS_CH_TEMP: return TEMP_V0 + S.t_pa * TEMP_V_PER_K;
    default: return 0.0f;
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
    case ADC_CH_FWD: return 0.002f;
    case ADC_CH_REF: return 0.001f;
    default: return 1.65f;
    }
}

float hal_chip_temp_c(void) {
    return 30.0f;
}

bool hal_ptt(void) {
    return false;
}

bool hal_key(int n) {
    (void)n;
    return false;
}

int32_t hal_enc_count(void) {
    return S.enc;
}

void hal_tx_safe(void) {}

// ---------------------------------------------------------------- storage
const void *hal_slot(int slot) {
    return S.flash[slot & 3];
}

bool hal_slot_write(int slot, const void *data, size_t n) {
    if (slot < 0 || slot > 3 || n > HAL_SLOT_SIZE)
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
