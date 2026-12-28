// Housekeeping, see hk.h.
// SPDX-License-Identifier: MIT
#include "hk.h"

#include <string.h>

#include "board.h"
#include "hal.h"

#define TCA_REG_IN 0x00
#define TCA_REG_OUT 0x02
#define TCA_REG_CFG 0x06
#define ADS_REG_CONV 0x00
#define ADS_REG_CFG 0x01
#define ADS_FS_V 4.096f       // PGA +-4.096 V: every input stays below 2.5 V
#define ADS_CONV_US 2000u     // 860 samples/s: up to 1.32 ms with the wake-up, the rate 10 % low; with margin
#define TCA_PERIOD_MS 10u

static bool tca_write(hk_t *h, uint8_t reg, uint16_t v) {
    uint8_t d[3] = {reg, (uint8_t)(v & 0xFF), (uint8_t)(v >> 8)};
    if (hal_i2c_write(I2C_ADDR_TCA9555, d, 3))
        return true;
    h->i2c_errors++;
    return false;
}

static bool tca_read(hk_t *h, uint16_t *v) {
    uint8_t reg = TCA_REG_IN, d[2];
    if (!hal_i2c_write_read(I2C_ADDR_TCA9555, &reg, 1, d, 2)) {
        h->i2c_errors++;
        return false;
    }
    *v = (uint16_t)(d[0] | (d[1] << 8));
    return true;
}

static bool inputs_read(hk_t *h) {
    uint16_t v;
    if (!tca_read(h, &v))
        return false;
    h->inputs = v;
    h->board = board_of_inputs(v);
    return true;
}

static bool ads_start(hk_t *h, int ch) {
    // OS = start, MUX = AINch against GND, PGA +-4.096 V, single shot, 860 SPS, comparator off
    uint16_t cfg = (uint16_t)(0x8000u | ((4u + (unsigned)ch) << 12) | (1u << 9) | (1u << 8) | (7u << 5) | 3u);
    uint8_t d[3] = {ADS_REG_CFG, (uint8_t)(cfg >> 8), (uint8_t)(cfg & 0xFF)};
    if (hal_i2c_write(I2C_ADDR_ADS1115, d, 3))
        return true;
    h->i2c_errors++;
    return false;
}

static bool ads_result(hk_t *h, int16_t *raw) {
    uint8_t reg = ADS_REG_CONV, d[2];
    if (!hal_i2c_write_read(I2C_ADDR_ADS1115, &reg, 1, d, 2)) {
        h->i2c_errors++;
        return false;
    }
    *raw = (int16_t)((d[0] << 8) | d[1]);
    return true;
}

void hk_init(hk_t *h) {
    memset(h, 0, sizeof *h);
    h->tca = hal_i2c_probe(I2C_ADDR_TCA9555);
    h->ads = hal_i2c_probe(I2C_ADDR_ADS1115);
    h->codec = hal_i2c_probe(I2C_ADDR_PCM3060);
    h->bridge = hal_i2c_probe(I2C_ADDR_SC18IS606);
    if (h->tca) {
        // outputs low first, then the relay pins become outputs: no relay moves at start
        tca_write(h, TCA_REG_OUT, 0);
        tca_write(h, TCA_REG_CFG, TCA_INPUTS);
        inputs_read(h);   // the board ID at once: the limits depend on it
    }
    if (h->ads)
        h->ads_on = ads_start(h, 0);
    h->ads_t0 = hal_us();
}

static float ads_phys(int ch, float v) {
    switch (ch) {
    case ADS_CH_IPA: return v * g_brd->ipa_a_per_v;
    case ADS_CH_VIN: return v * VIN_PER_V;
    case ADS_CH_TEMP: return (v - TEMP_V0) / TEMP_V_PER_K;
    default: return v * VENV_PER_V;
    }
}

void hk_poll(hk_t *h, const osw_cal *cal, uint32_t now) {
    h->polls++;
    if (h->tca && now - h->t_inputs >= TCA_PERIOD_MS) {
        inputs_read(h);
        h->t_inputs = now;
    }
    // The register of the ADS1115 keeps the last result until the next conversion has ended. So a result counts for its
    // channel only when the start was acknowledged and the conversion has had its time, in microseconds: two ticks of
    // the millisecond counter may be hardly more than one millisecond apart. A start that failed is tried again.
    if (h->ads && hal_us() - h->ads_t0 >= ADS_CONV_US) {
        int16_t raw;
        int ch = h->ads_ch;
        if (h->ads_on && ads_result(h, &raw)) {
            float v = raw * (ADS_FS_V / 32768.0f);
            if (cal)
                v = v * (cal->ads_gain[ch] != 0.0f ? cal->ads_gain[ch] : 1.0f) + cal->ads_offset[ch];
            h->ads_raw[ch] = raw;
            h->ads_v[ch] = v;
            float p = ads_phys(ch, v);
            switch (ch) {
            case ADS_CH_IPA: h->ipa = p; break;
            case ADS_CH_VIN: h->vin = p; break;
            case ADS_CH_TEMP: h->t_pa = p; break;
            default: h->venv = p * (cal && cal->venv_gain != 0.0f ? cal->venv_gain : 1.0f); break;
            }
            h->t_ads[ch] = now;
        }
        if (h->ads_on)
            h->ads_ch = (ch + 1) & 3;
        h->ads_on = ads_start(h, h->ads_ch);
        h->ads_t0 = hal_us();
    }
    h->fwd_v = hal_adc_v(ADC_CH_FWD) - (cal ? cal->fwd_zero_v : 0.0f);
    h->ref_v = hal_adc_v(ADC_CH_REF) - (cal ? cal->ref_zero_v : 0.0f);
    h->mic_v = hal_adc_v(ADC_CH_MIC);
    h->chip_c = hal_chip_temp_c();
}

bool hk_set_relays(hk_t *h, uint16_t bits) {
    bits &= TCA_RELAYS;
    if (!h->tca)
        return false;
    if (!tca_write(h, TCA_REG_OUT, bits))
        return false;
    h->relays = bits;
    if (inputs_read(h))   // read back at once, for the transmit protection
        h->t_inputs = hal_ms();
    return true;
}

bool hk_pressed(const hk_t *h, uint16_t bit) {
    return h->tca && !(h->inputs & bit);
}

bool hk_tx11_cut(const hk_t *h) {
    return h->tca && (h->inputs & TCA_TX11_EN);
}

void hk_meas(const hk_t *h, txg_meas *m, bool si_locked, uint32_t now) {
    memset(m, 0, sizeof *m);
    uint32_t oldest = now;
    for (int ch = 0; ch < 4; ch++)
        if ((int32_t)(h->t_ads[ch] - oldest) < 0)
            oldest = h->t_ads[ch];
    m->t_ms = oldest;
    m->vin = h->vin;
    m->ipa = h->ipa;
    m->t_pa = h->t_pa;
    m->venv = h->venv;
    m->relays_rb = h->inputs & TCA_RELAYS;
    m->tx11_cut = hk_tx11_cut(h);
    m->board = h->board;
    m->si_locked = si_locked;
    bool fresh = h->ads && h->tca;
    for (int ch = 0; ch < 4; ch++)
        fresh = fresh && h->t_ads[ch] != 0;
    m->valid = fresh;
}
