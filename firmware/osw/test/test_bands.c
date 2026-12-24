// Bands, banks and relays.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <string.h>

#include "bands.h"
#include "board.h"
#include "rxloss_tab.h"
#include "test.h"

void test_bands(void) {
    const osw_band *b = bands_get(bands_find(1, 14074000));
    CHECK(b && !strcmp(b->name, "20m") && b->tx_bank == OSW_BANK_20, "14.074 MHz is 20 m on bank 20");
    CHECK(bands_find(1, 3900000) < 0, "3.9 MHz is outside 80 m in region 1");
    b = bands_get(bands_find(2, 3900000));
    CHECK(b && !strcmp(b->name, "80m"), "3.9 MHz is 80 m in region 2");
    b = bands_get(bands_find(1, 27185000));
    CHECK(b && (b->flags & BAND_F_CB) && b->tx_bank == OSW_BANK_10, "27.185 MHz is 11 m on bank 10, flagged");
    b = bands_get(bands_find(1, 10136000));
    CHECK(b && b->tx_bank == OSW_BANK_NONE, "30 m is receive only");
    CHECK(bands_find(1, 13000000) < 0, "13 MHz is no amateur band");
    CHECK(bands_by_name("40m") >= 0 && bands_by_name("2m") < 0, "bands by name");
    for (int i = 0; i < bands_count(); i++) {
        const osw_band *x = bands_get(i);
        for (int r = 0; r < 3; r++)
            CHECK(x->lo_hz[r] < x->hi_hz[r], "%s: edges in order", x->name);
        if (x->ft8_hz)
            CHECK(bands_find(1, x->ft8_hz) == i, "%s: FT8 dial inside the band", x->name);
        if (x->ft4_hz)
            CHECK(bands_find(1, x->ft4_hz) == i, "%s: FT4 dial inside the band", x->name);
        CHECK(bands_find(1, x->ssb_hz) == i, "%s: default dial inside the band", x->name);
        CHECK(bands_rx_ok(x->lo_hz[0]) && bands_rx_ok(x->hi_hz[0]), "%s: in the receive range", x->name);
        if (x->tx_bank >= 0)
            CHECK(bands_rx_bank(x->ssb_hz) == x->tx_bank, "%s: receives through its own bank", x->name);
    }
    CHECK(bands_rx_bank(5360000) == OSW_BANK_40 && bands_rx_bank(10100000) == OSW_BANK_20 &&
              bands_rx_bank(18100000) == OSW_BANK_20 && bands_rx_bank(21000000) == OSW_BANK_10,
          "60, 30, 17 and 15 m banks");
    CHECK(bands_rx_bank(5243999) == OSW_BANK_80 && bands_rx_bank(5244000) == OSW_BANK_40 &&
              bands_rx_bank(9650999) == OSW_BANK_40 && bands_rx_bank(9651000) == OSW_BANK_20 &&
              bands_rx_bank(19790999) == OSW_BANK_20 && bands_rx_bank(19791000) == OSW_BANK_10,
          "the bank limits of sim/filters");
    CHECK(!bands_rx_ok(1000000) && !bands_rx_ok(40000000), "receive range");
    CHECK(bands_relays_rx(OSW_BANK_80) == TCA_BAND(0) && bands_relays_rx(OSW_BANK_NONE) == 0, "receive relays");

    // the filters' extra loss over the middle of the band (rxloss_tab.c from sim/filters): its ranges are those of
    // bands_rx_bank, none in the bands, at most 11 dB between them
    static const uint32_t lim[OSW_BANK_COUNT + 1] = {OSW_RX_MIN_HZ, 5244000u, 9651000u, 19791000u, OSW_RX_MAX_HZ};
    for (int b = 0; b < OSW_BANK_COUNT; b++) {
        const rxl_bank *t = &rxl_banks[b];
        bool rising = true;
        for (int i = 1; i < t->n; i++)
            rising = rising && t->p[i].mhz > t->p[i - 1].mhz;
        double lo = t->p[0].mhz * 1e6, hi = t->p[t->n - 1].mhz * 1e6;
        CHECK(rising && fabs(lo - lim[b]) < 1500.0 && fabs(hi - (b == OSW_BANK_10 ? lim[b + 1] : lim[b + 1] - 1000.0)) <
                                                        1500.0,
              "bank %s: the extra loss from %.3f to %.3f MHz, where bands_rx_bank takes it", bank_name((osw_bank)b),
              lo / 1e6, hi / 1e6);
    }
    for (int i = 0; i < bands_count(); i++) {
        const osw_band *x = bands_get(i);
        if (x->tx_bank < 0)
            continue;
        float worst = 0.0f;
        for (int r = 0; r < 3; r++) {
            float e1 = bands_rx_extra_db((osw_bank)x->tx_bank, x->lo_hz[r]),
                  e2 = bands_rx_extra_db((osw_bank)x->tx_bank, x->hi_hz[r]);
            worst = fmaxf(worst, fmaxf(fabsf(e1), fabsf(e2)));
        }
        CHECK(worst < 0.25f, "%s: the filters lose %.2f dB more at most at the band's edges", x->name, worst);
    }
    float most = 0.0f;
    bool sane = true;
    for (uint32_t f = OSW_RX_MIN_HZ; f <= OSW_RX_MAX_HZ; f += 1000u) {
        float e = bands_rx_extra_db(bands_rx_bank(f), f);
        sane = sane && e > -0.2f && e < 11.0f;
        most = fmaxf(most, e);
    }
    const rxl_point *a = &rxl_banks[OSW_BANK_80].p[12], *c = a + 1;   // halfway between two points: their mean
    float mid = bands_rx_extra_db(OSW_BANK_80, (uint32_t)lround((a->mhz + c->mhz) * 0.5e6));
    CHECK(sane && most > 10.0f && bands_rx_extra_db(OSW_BANK_NONE, 5000000u) == 0.0f &&
              fabsf(mid - (a->db + c->db) * 0.5f) < 0.02f,
          "between the bands up to %.2f dB more; halfway between %.2f and %.2f dB: %.3f dB", most, a->db, c->db,
          mid);
    CHECK(bands_relays_tx(OSW_BANK_20) == ((1u << 6) | (1u << 10) | (1u << 14)), "transmit relays of 20 m");
    CHECK((bands_relays_tx(OSW_BANK_10) & ~TCA_RELAYS) == 0 && (TCA_RELAYS & TCA_INPUTS) == 0,
          "relays and inputs do not overlap");
}
