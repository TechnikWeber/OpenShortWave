// The WSPR beacon's sheet (src/app/beacon.h), from the menu: START or STOP, what the beacon does (the next slot, the
// symbol on the air, why it stopped) and the band it sends on. The callsign, locator, power and the share of the
// slots are settings; the beacon needs UTC, which the PC gives the radio.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "bands.h"
#include "beacon.h"
#include "gui_kit.h"

static const char *const k_bands[4] = {"80m", "40m", "20m", "10m"};
static int g_band = -1;   // the band for the next start (index into k_bands), -1: the dial's or 20 m

static int band_index(const char *name) {
    for (int i = 0; i < 4; i++)
        if (name && !strcmp(name, k_bands[i]))
            return i;
    return -1;
}

static int count(void) {
    return 6;
}

static void item(int i, char *buf, size_t n, bool *on) {
    static bcn_status s;   // read once for the six buttons, which the sheet asks for in order
    if (i == 0)
        beacon_get(&s);
    if (g_band < 0) {   // the band of the dial when it has WSPR, else 20 m
        const osw_band *b = bands_get(gk_band_now());
        g_band = b && b->wspr_hz ? band_index(b->name) : 2;
        g_band = g_band < 0 ? 2 : g_band;
    }
    if (i == 0) {
        snprintf(buf, n, "%s", s.state == BCN_OFF ? "START" : "STOP");
        *on = s.state != BCN_OFF;
    } else if (i == 1) {
        if (s.state == BCN_SEND)
            snprintf(buf, n, "TX\n%d / 162", s.symbol < 0 ? 0 : s.symbol);
        else if (s.state == BCN_WAIT && s.next_s >= 3600)
            snprintf(buf, n, "next TX\nin %d h %02d", (int)(s.next_s / 3600), (int)(s.next_s / 60 % 60));
        else if (s.state == BCN_WAIT && s.next_s >= 60)
            snprintf(buf, n, "next TX\nin %d:%02d", (int)(s.next_s / 60), (int)(s.next_s % 60));
        else if (s.state == BCN_WAIT && s.next_s >= 0)
            snprintf(buf, n, "next TX\nin %d s", (int)s.next_s);
        else
            snprintf(buf, n, "sent\n%u", (unsigned)s.sent);
        *on = s.state == BCN_SEND;
    } else {
        int b = i - 2;
        char t[16];
        gk_band_label(bands_by_name(k_bands[b]), t, sizeof t);
        snprintf(buf, n, "%s", t);
        *on = s.state != BCN_OFF ? band_index(s.band) == b : g_band == b;
    }
}

static void pick(int i) {
    bcn_status s;
    beacon_get(&s);
    if (i == 0) {
        if (s.state != BCN_OFF) {
            beacon_stop("STOP on the display");
            return;
        }
        const char *why = beacon_start(bands_by_name(k_bands[g_band < 0 ? 2 : g_band]), 0, 0.0f);
        static char t[128];
        if (why)
            snprintf(t, sizeof t, "No beacon: %s.", why);
        else
            snprintf(t, sizeof t, "The beacon sends in %u %% of the even minutes.", (unsigned)g_app.set.wspr_pct);
        gk_toast(t);
    } else if (i >= 2 && s.state == BCN_OFF) {
        g_band = i - 2;
    }
}

const gk_sheet gk_wspr_sheet = {
    "WSPR BEACON", count, item, pick, true,
    "Callsign, locator, wspr_dbm and wspr_pct are settings; the clock comes from the PC. Tuning away ends it.",
    NULL, NULL};
