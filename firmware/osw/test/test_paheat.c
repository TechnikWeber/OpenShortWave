// Junction estimate and loss table against heat25.py and limits25.py.
// SPDX-License-Identifier: MIT
#include "limits25_tab.h"
#include "paheat.h"
#include "test.h"

void test_paheat(void) {
    paheat h;
    paheat_reset(&h);
    paheat_step(&h, 1.0f, 1e-3f);
    CHECK(NEAR(paheat_rise(&h), 0.73, 0.01), "0.73 K/W after 1 ms, as limits25.py (%.3f)", paheat_rise(&h));
    paheat_reset(&h);
    for (int i = 0; i < 60000; i++)
        paheat_step(&h, 1.0f, 1e-3f);
    CHECK(NEAR(paheat_rise(&h), 19.0, 0.01), "19 K/W in the steady state (%.3f)", paheat_rise(&h));
    CHECK(NEAR(paheat_tj(&h, 40.0f), 59.0, 0.01), "junction = sensor + rise");
    for (int i = 0; i < 60000; i++)
        paheat_step(&h, 0.0f, 1e-3f);
    CHECK(paheat_rise(&h) < 0.2f, "cools down again");

    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.5f, 1.0f, 121.0f), 4.41, 1e-3), "80 m, 3.5 MHz, SWR 1 at 11 V");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.575f, 1.0f, 121.0f), 2.705, 1e-3), "between two frequencies");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.5f, 1.1f, 121.0f), 5.47, 1e-3), "between two SWR rows");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.5f, 5.0f, 121.0f), 75.18, 1e-3), "above SWR 3: an open line");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.5f, 1.0f, 60.5f), 2.205, 1e-3), "loss with V_ENV squared");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_80, 3.0f, 1.0f, 121.0f), 4.41, 1e-3), "below the band: its lower edge");
    CHECK(paheat_loss_w(OSW_BANK_NONE, 14.0f, 1.0f, 121.0f) == 0.0f, "no bank, no loss");
    CHECK(NEAR(paheat_loss_w(OSW_BANK_10, 27.0f, 1.0f, 121.0f), 3.74 + (0.79 - 3.74) * (0.04 / 1.37), 1e-3),
          "11 m on the 10 m table");
    CHECK(NEAR(paheat_venv_drain(OSW_BANK_80, 2.0f), 11.0, 1e-4) &&
              NEAR(paheat_venv_drain(OSW_BANK_80, 30.0f), 8.42, 1e-4),
          "drain limit of V_ENV");
    CHECK(NEAR(paheat_vds_v(OSW_BANK_40, 7.0f, 3.0f, 11.0f), 88.5, 1e-3), "drain peak at SWR 3 on 40 m");

    // a long 25 W carrier at the bottom of 80 m with the room at 40 C: U803 about 15 K above the room plus
    // the heat sink; the estimate with the table (an upper bound) must exceed 125 C there, which is why the
    // firmware holds the carrier below 25 W (sim/pa/README.md)
    float v25 = lim_bands[OSW_BANK_80].v_env_25w;
    float p = paheat_loss_w(OSW_BANK_80, 3.5f, 1.0f, v25 * v25);
    CHECK(p > lim_p_limit_w, "a 25 W carrier at 3.5 MHz loses more than %.1f W (%.2f)", lim_p_limit_w, p);
}
