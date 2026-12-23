// The operating state of the radio, see radio.h.
// SPDX-License-Identifier: MIT
#include "radio.h"

#include <string.h>

static void update_bank(osw_radio *r) {
    osw_bank b = bands_rx_bank(radio_rx_hz(r));
    if (b != r->rx_bank) {
        r->rx_bank = b;
        r->changed |= RADIO_CH_BANK;
    }
}

void radio_init(osw_radio *r, uint32_t vfo_a, uint32_t vfo_b, osw_mode mode, int region) {
    memset(r, 0, sizeof *r);
    r->vfo[0] = bands_rx_ok(vfo_a) ? vfo_a : 14074000u;
    r->vfo[1] = bands_rx_ok(vfo_b) ? vfo_b : 7074000u;
    r->mode = (unsigned)mode < MODE_COUNT ? mode : MODE_USB;
    r->step_hz = 10;
    r->region = region;
    r->rx_bank = OSW_BANK_NONE;
    update_bank(r);
    r->changed = RADIO_CH_FREQ | RADIO_CH_MODE | RADIO_CH_BANK | RADIO_CH_SPLIT;
}

uint32_t radio_rx_hz(const osw_radio *r) {
    int64_t f = r->vfo[r->cur] + (r->rit_on ? r->rit_hz : 0);
    return f > 0 ? (uint32_t)f : 0u;
}

uint32_t radio_tx_hz(const osw_radio *r) {
    int64_t f = r->vfo[r->split ? r->cur ^ 1u : r->cur] + (r->xit_on ? r->xit_hz : 0);
    return f > 0 ? (uint32_t)f : 0u;
}

bool radio_set_vfo(osw_radio *r, int v, uint32_t hz) {
    if (v < 0 || v > 1 || !bands_rx_ok(hz))
        return false;
    if (r->vfo[v] != hz) {
        r->vfo[v] = hz;
        r->changed |= RADIO_CH_FREQ;
        update_bank(r);
    }
    return true;
}

bool radio_tune(osw_radio *r, int32_t steps) {
    int64_t step = r->step_hz ? r->step_hz : 1;
    int64_t f = r->vfo[r->cur];
    f = (f / step) * step + steps * step;   // land on the step grid
    if (f < OSW_RX_MIN_HZ)
        f = OSW_RX_MIN_HZ;
    if (f > OSW_RX_MAX_HZ)
        f = OSW_RX_MAX_HZ;
    return radio_set_vfo(r, r->cur, (uint32_t)f);
}

void radio_set_mode(osw_radio *r, osw_mode m) {
    if ((unsigned)m < MODE_COUNT && m != r->mode) {
        r->mode = m;
        r->changed |= RADIO_CH_MODE;
    }
}

void radio_swap(osw_radio *r) {
    r->cur ^= 1u;
    r->changed |= RADIO_CH_FREQ;
    update_bank(r);
}

void radio_equalize(osw_radio *r) {
    r->vfo[r->cur ^ 1u] = r->vfo[r->cur];
    r->changed |= RADIO_CH_FREQ;
}

void radio_set_split(osw_radio *r, bool on) {
    if (on != r->split) {
        r->split = on;
        r->changed |= RADIO_CH_SPLIT;
    }
}

static int32_t clamp_offset(int32_t hz) {
    return hz > 9999 ? 9999 : hz < -9999 ? -9999 : hz;
}

void radio_set_rit(osw_radio *r, bool on, int32_t hz) {
    r->rit_on = on;
    r->rit_hz = clamp_offset(hz);
    r->changed |= RADIO_CH_FREQ;
    update_bank(r);
}

void radio_set_xit(osw_radio *r, bool on, int32_t hz) {
    r->xit_on = on;
    r->xit_hz = clamp_offset(hz);
    r->changed |= RADIO_CH_FREQ;
}

static const char *k_modes[MODE_COUNT] = {"lsb", "usb", "cw", "cwr", "am", "fm", "digu", "digl"};

const char *mode_name(osw_mode m) {
    return (unsigned)m < MODE_COUNT ? k_modes[m] : "?";
}

int mode_parse(const char *name) {
    for (int i = 0; i < MODE_COUNT; i++)
        if (name && !strcmp(name, k_modes[i]))
            return i;
    return -1;
}

bool mode_is_usb(osw_mode m) {
    return m == MODE_USB || m == MODE_CW || m == MODE_DIGU;
}
