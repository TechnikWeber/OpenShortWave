// Radio state and CAT (TS-480 subset).
// SPDX-License-Identifier: MIT
#include <string.h>

#include "cat.h"
#include "radio.h"
#include "test.h"

static char g_out[256];
static size_t g_n;
static bool g_tx, g_refuse;

static void w(void *ctx, const char *s, size_t n) {
    (void)ctx;
    if (g_n + n < sizeof g_out) {
        memcpy(g_out + g_n, s, n);
        g_n += n;
        g_out[g_n] = '\0';
    }
}

static const char *ask(cat_t *c, const char *s) {
    g_n = 0;
    g_out[0] = '\0';
    cat_input(c, s, strlen(s));
    return g_out;
}

static bool tx(void *ctx, bool on) {
    (void)ctx;
    if (on && g_refuse)
        return false;
    g_tx = on;
    return true;
}

static bool transmitting(void *ctx) {
    (void)ctx;
    return g_tx;
}

void test_radio(void) {
    osw_radio r;
    radio_init(&r, 14074000, 7074000, MODE_USB, 1);
    CHECK(radio_rx_hz(&r) == 14074000 && radio_tx_hz(&r) == 14074000 && r.rx_bank == OSW_BANK_20, "start");
    r.changed = 0;
    CHECK(radio_set_vfo(&r, 0, 7100000) && (r.changed & RADIO_CH_BANK) && r.rx_bank == OSW_BANK_40, "bank");
    CHECK(!radio_set_vfo(&r, 0, 50000000) && r.vfo[0] == 7100000, "outside the receive range refused");
    radio_set_split(&r, true);
    radio_set_vfo(&r, 1, 7150000);
    CHECK(radio_tx_hz(&r) == 7150000 && radio_rx_hz(&r) == 7100000, "split");
    r.rit_on = true;
    r.rit_hz = -300;
    CHECK(radio_rx_hz(&r) == 7099700, "RIT");
    r.rit_on = false;
    radio_swap(&r);
    CHECK(radio_rx_hz(&r) == 7150000 && radio_tx_hz(&r) == 7100000, "swap");
    r.step_hz = 1000;
    r.vfo[r.cur] = 7150437;
    radio_tune(&r, 2);
    CHECK(r.vfo[r.cur] == 7152000, "tuning lands on the step grid (%u)", r.vfo[r.cur]);
    radio_tune(&r, -1000000);
    CHECK(r.vfo[r.cur] == OSW_RX_MIN_HZ, "tuning stops at the range");
    CHECK(mode_parse("cw") == MODE_CW && mode_parse("x") < 0 && mode_is_usb(MODE_DIGU), "modes");

    radio_init(&r, 14074000, 7074000, MODE_USB, 1);
    cat_t c;
    cat_init(&c, &r, w, NULL);
    c.tx = tx;
    c.transmitting = transmitting;
    CHECK(!strcmp(ask(&c, "ID;"), "ID020;"), "ID");
    CHECK(!strcmp(ask(&c, "FA;"), "FA00014074000;"), "FA: [%s]", g_out);
    CHECK(!strcmp(ask(&c, "FA00007074000;"), "") && r.vfo[0] == 7074000, "FA set");
    CHECK(!strcmp(ask(&c, "FA00099000000;"), "?;"), "FA outside the range");
    CHECK(!strcmp(ask(&c, "MD;"), "MD2;"), "MD");
    CHECK(!strcmp(ask(&c, "MD1;"), "") && r.mode == MODE_LSB, "MD set");
    const char *s = ask(&c, "IF;");
    CHECK(strlen(s) == 38 && s[37] == ';', "IF is 38 characters: [%s] %zu", s, strlen(s));
    CHECK(!strncmp(s, "IF00007074000", 13) && s[29] == '1' && s[28] == '0' && s[30] == '0' && s[32] == '0',
          "IF fields at the positions hamlib reads: [%s]", s);
    CHECK(!strcmp(ask(&c, "TX;"), "") && g_tx, "TX");
    s = ask(&c, "IF;");
    CHECK(s[28] == '1', "IF shows transmit");
    CHECK(!strcmp(ask(&c, "RX;"), "") && !g_tx, "RX");
    g_refuse = true;
    CHECK(!strcmp(ask(&c, "TX;"), "?;") && !g_tx, "refused TX answers ?;");
    g_refuse = false;
    CHECK(!strcmp(ask(&c, "FT1;"), "") && r.split && !strcmp(ask(&c, "FT;"), "FT1;"), "split by FT");
    CHECK(!strcmp(ask(&c, "XY;"), "?;") && !strcmp(ask(&c, "PS;"), "PS1;"), "unknown and PS");
    CHECK(!strcmp(ask(&c, "fa;"), "FA00007074000;"), "lower case accepted");
    CHECK(!strcmp(ask(&c, "ID;FA;"), "ID020;FA00007074000;"), "two commands in one read");
    ask(&c, "FA0000");
    CHECK(!strcmp(ask(&c, "7074000;"), ""), "a command split over two reads");
}
