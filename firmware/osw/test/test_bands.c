// Bands, banks and relays.
// SPDX-License-Identifier: MIT
#include <string.h>

#include "bands.h"
#include "board.h"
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
    CHECK(bands_relays_tx(OSW_BANK_20) == ((1u << 6) | (1u << 10) | (1u << 14)), "transmit relays of 20 m");
    CHECK((bands_relays_tx(OSW_BANK_10) & ~TCA_RELAYS) == 0 && (TCA_RELAYS & TCA_INPUTS) == 0,
          "relays and inputs do not overlap");
}
