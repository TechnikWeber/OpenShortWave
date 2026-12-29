// Amateur bands, filter banks and relays, see bands.h.
// SPDX-License-Identifier: MIT
#include "bands.h"

#include <string.h>

#include "board.h"
#include "rxloss_tab.h"

#define R3(a) {a, a, a}
#define R(a, b, c) {a, b, c}

static const osw_band k_bands[] = {
    {"80m", R(3500000, 3500000, 3500000), R(3800000, 4000000, 3900000), OSW_BANK_80, 0,
     3573000, 3575000, 3530000, 3700000, false, 3568600, 3735000},
    {"60m", R3(5351500), R3(5366500), OSW_BANK_NONE, 0, 5357000, 0, 5354000, 5363000, true, 0, 0},
    {"40m", R3(7000000), R(7200000, 7300000, 7200000), OSW_BANK_40, 0, 7074000, 7047500, 7030000, 7150000, false,
     7038600, 7165000},
    {"30m", R3(10100000), R3(10150000), OSW_BANK_NONE, 0, 10136000, 10140000, 10116000, 10120000, true, 0, 0},
    {"20m", R3(14000000), R3(14350000), OSW_BANK_20, 0, 14074000, 14080000, 14030000, 14250000, true, 14095600,
     14230000},
    {"17m", R3(18068000), R3(18168000), OSW_BANK_NONE, 0, 18100000, 18104000, 18086000, 18130000, true, 0, 0},
    {"15m", R3(21000000), R3(21450000), OSW_BANK_NONE, 0, 21074000, 21140000, 21030000, 21250000, true, 0,
     21340000},
    {"12m", R3(24890000), R3(24990000), OSW_BANK_NONE, 0, 24915000, 24919000, 24906000, 24950000, true, 0, 0},
    {"11m", R3(26965000), R3(27405000), OSW_BANK_10, BAND_F_CB, 27265000, 27045000, 0, 27185000, true, 0, 0},
    {"10m", R3(28000000), R3(29700000), OSW_BANK_10, 0, 28074000, 28180000, 28030000, 28400000, true, 28124600,
     28680000},
};

int bands_count(void) {
    return (int)(sizeof k_bands / sizeof k_bands[0]);
}

const osw_band *bands_get(int i) {
    return (i >= 0 && i < bands_count()) ? &k_bands[i] : 0;
}

int bands_find(int region, uint32_t f_hz) {
    int r = (region >= 1 && region <= 3) ? region - 1 : 0;
    for (int i = 0; i < bands_count(); i++)
        if (f_hz >= k_bands[i].lo_hz[r] && f_hz <= k_bands[i].hi_hz[r])
            return i;
    return -1;
}

int bands_by_name(const char *name) {
    for (int i = 0; i < bands_count(); i++)
        if (!strcmp(k_bands[i].name, name))
            return i;
    return -1;
}

// 1 to 40 skip the five frequencies between them that belong to model control, and 23 lies above 24 and 25.
static const uint16_t k_cb[40] = {   // [5 kHz]
    5393, 5395, 5397, 5401, 5403, 5405, 5407, 5411, 5413, 5415, 5417, 5421, 5423, 5425, 5427, 5431, 5433, 5435, 5437,
    5441, 5443, 5445, 5451, 5447, 5449, 5453, 5455, 5457, 5459, 5461, 5463, 5465, 5467, 5469, 5471, 5473, 5475, 5477,
    5479, 5481,
};
#define CB41_HZ 26565000u   // 41 to 80 lie 10 kHz apart

uint32_t cb_channel_hz(int ch) {
    if (ch < 1 || ch > CB_CHANNELS)
        return 0;
    return ch <= 40 ? k_cb[ch - 1] * 5000u : CB41_HZ + (uint32_t)(ch - 41) * 10000u;
}

int cb_nearest(uint32_t f_hz) {
    int best = 1;
    uint32_t d_best = UINT32_MAX;
    for (int ch = 1; ch <= CB_CHANNELS; ch++) {
        uint32_t c = cb_channel_hz(ch), d = c > f_hz ? c - f_hz : f_hz - c;
        if (d < d_best) {
            d_best = d;
            best = ch;
        }
    }
    return best;
}

int cb_channel(uint32_t f_hz) {
    int ch = cb_nearest(f_hz);
    return cb_channel_hz(ch) == f_hz ? ch : 0;
}

bool cb_range(uint32_t f_hz) {
    return f_hz >= cb_channel_hz(41) && f_hz <= cb_channel_hz(40);
}

int bands_shown(int region, uint32_t f_hz) {
    int b = bands_find(region, f_hz);
    return b < 0 && cb_range(f_hz) ? bands_find(region, cb_channel_hz(1)) : b;
}

int cb_step(uint32_t f_hz, int d) {
    int ch = cb_nearest(f_hz);
    if (cb_channel_hz(ch) != f_hz && d)
        d -= d > 0 ? 1 : -1;
    d = (ch - 1 + d) % CB_CHANNELS;
    return (d < 0 ? d + CB_CHANNELS : d) + 1;
}

// The limits are where the losses of two neighbouring banks, low-pass and band-pass together, cross (sim/filters,
// rx_coverage): 10.1, 12.0 and 9.4 dB there. The lower bank's low-pass cuts off below each limit (at 4.45, 8.1 and
// 17 MHz), but the band-pass above it falls off faster; and the low-pass still keeps 3f out, by 130 dB and more.
osw_bank bands_rx_bank(uint32_t f_hz) {
    if (f_hz < 5244000u)
        return OSW_BANK_80;
    if (f_hz < 9651000u)
        return OSW_BANK_40;
    if (f_hz < 19803000u)
        return OSW_BANK_20;
    return OSW_BANK_10;
}

bool bands_rx_ok(uint32_t f_hz) {
    return f_hz >= OSW_RX_MIN_HZ && f_hz <= OSW_RX_MAX_HZ;
}

float bands_rx_extra_db(osw_bank b, uint32_t f_hz) {
    if (b < 0 || b >= OSW_BANK_COUNT)
        return 0.0f;
    const rxl_bank *t = &rxl_banks[b];
    float mhz = (float)f_hz * 1e-6f;
    if (mhz <= t->p[0].mhz)
        return t->p[0].db;
    for (int i = 1; i < t->n; i++)
        if (mhz <= t->p[i].mhz) {
            const rxl_point *a = &t->p[i - 1], *c = &t->p[i];
            return a->db + (c->db - a->db) * (mhz - a->mhz) / (c->mhz - a->mhz);
        }
    return t->p[t->n - 1].db;
}

const char *bank_name(osw_bank b) {
    static const char *names[] = {"80m", "40m", "20m", "10m"};
    return (b >= 0 && b < OSW_BANK_COUNT) ? names[b] : "none";
}

uint16_t bands_relays_rx(osw_bank rx_bank) {
    return (rx_bank >= 0 && rx_bank < OSW_BANK_COUNT) ? (uint16_t)TCA_BAND(rx_bank) : 0;
}

uint16_t bands_relays_tx(osw_bank tx_bank) {
    if (tx_bank < 0 || tx_bank >= OSW_BANK_COUNT)
        return 0;
    return (uint16_t)(TCA_BAND(tx_bank) | TCA_PAN(tx_bank) | TCA_TR);
}
