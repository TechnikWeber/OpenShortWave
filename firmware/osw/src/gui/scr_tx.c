// The transmit screen (docs/ui/screen2.png): the transmit frequency, meters for power, SWR and the limiter (COMP),
// the monitor of the own signal through the coupler's tap, the PA panel with its readings and the protection's
// verdict, keys for the microphone, compression, equaliser, power and VOX. While transmitting the meters show the
// coupler's readings (tx.h) and the verdict line the transmission; otherwise it says whether a transmission would be
// allowed now, and if not why (the same as the console's tx check). MIC picks the transmit audio, PWR the band's
// power limit; the monitor, the compressor, the equaliser and VOX come with version 1.0 (M3).
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bands.h"
#include "gui_kit.h"
#include "rx.h"
#include "tx.h"
#include "util.h"

#define MON_Y 84
#define MON_H 112
#define MON_X0 120   // the carrier on the monitor: 6 kHz over 480 px, 12.5 Hz per pixel
#define MB_N 3       // meters
#define MB_W 100     // their bars

static struct {
    gk_status st;
    lv_obj_t *txrx, *txrx_l, *band, *mode_l, *filt;
    gk_freq f;
    gk_keys k;
    lv_obj_t *mb_cv[MB_N];
    alabel mb_v[MB_N];
    int mb_shown[MB_N];
    alabel scale_c, pa_title, pa_vals, verdict;
    lv_obj_t *vbox;
    alabel vicon;
    int tx_shown;   // -1: not drawn yet
} T;

static uint16_t *mb_buf(int i) {
    return gk_pool + i * MB_W * 10;
}

static void draw_bar(int i, float frac, lv_color_t c) {
    int f = (int)lroundf(frac * 1000.0f);
    if (f == T.mb_shown[i])
        return;
    T.mb_shown[i] = f;
    uint16_t *b = mb_buf(i), bg = RGB565(K_PANEL2), col = lv_color_to_u16(c);
    for (int k = 0; k < MB_W * 10; k++)
        b[k] = bg;
    for (int x = 0; x < MB_W - 2; x += 4) {
        if ((float)x / (float)MB_W > frac)
            break;
        for (int y = 1; y <= 8; y++)
            for (int d = 0; d < 3; d++)
                b[y * MB_W + x + d] = col;
    }
    lv_obj_invalidate(T.mb_cv[i]);
}

// ---------------------------------------------------------------- PWR: the power limit of the band
static int pwr_bank(void) {   // index of max_pep_dw for the band of the dial, -1 none
    const osw_band *b = bands_get(gk_band_now());
    if (!b || b->tx_bank < 0)
        return -1;
    return (b->flags & BAND_F_CB) ? OSW_BANK_COUNT : b->tx_bank;
}

static const uint16_t k_pwr_dw[] = {10, 50, 100, 150, 200, 250};

static int pwr_count(void) {
    return pwr_bank() < 0 ? 0 : (int)(sizeof k_pwr_dw / sizeof k_pwr_dw[0]);
}
static void pwr_item(int i, char *buf, size_t n, bool *on) {
    int k = pwr_bank();
    snprintf(buf, n, "%d W", k_pwr_dw[i] / 10);
    *on = k >= 0 && g_app.set.max_pep_dw[k] == k_pwr_dw[i];
}
static void pwr_pick(int i) {
    int k = pwr_bank();
    if (k < 0)
        return;
    g_app.set.max_pep_dw[k] = k_pwr_dw[i];
    app_apply_txg_config();
}
static const gk_sheet k_pwr = {"PWR", pwr_count, pwr_item, pwr_pick, false,
                               "The largest power on this band (PEP), for every way of transmitting; the "
                               "protection lowers it further where the SWR or the heat ask for it. set save "
                               "keeps it.",
                               NULL, NULL};

// ---------------------------------------------------------------- MIC: the transmit audio
static const char *const k_audio[] = {"Auto", "Microphone", "USB (the PC)"};

static int audio_count(void) {
    return 3;
}
static void audio_item(int i, char *buf, size_t n, bool *on) {
    snprintf(buf, n, "%s", k_audio[i]);
    *on = g_app.set.tx_audio == i;
}
static void audio_pick(int i) {
    g_app.set.tx_audio = (uint8_t)i;
}
static const gk_sheet k_mic = {"MIC", audio_count, audio_item, audio_pick, false,
                               "The audio for SSB, AM and FM. Auto: the microphone, but the PC's sound when the PC "
                               "keys by CAT while it plays, and always in DIGU and DIGL. set mic_gain sets the "
                               "microphone's gain, set save keeps both.",
                               NULL, NULL};

static void key(int i) {
    switch (i) {
    case 0:
        gk_sheet_toggle(&k_mic);
        break;
    case 3:
        if (pwr_bank() < 0)
            gk_toast("This band is receive only.");
        else
            gk_sheet_toggle(&k_pwr);
        break;
    case 5:
        gk_sheet_toggle(&gk_menu_sheet);
        break;
    default:
        gk_toast("The compressor, the equaliser and VOX come with version 1.0 (M3).");
        break;
    }
}

// ---------------------------------------------------------------- the screen
static void build_meters(lv_obj_t *scr) {
    static const char *const names[MB_N] = {"PWR", "SWR", "COMP"};
    for (int i = 0; i < MB_N; i++) {
        int y = 27 + i * 18;
        al_fixed(scr, &osw_font_sans_bold_9, COL(K_DIM), 296, y + 5, 'l', 'm', names[i]);
        T.mb_cv[i] = lv_canvas_create(scr);
        lv_canvas_set_buffer(T.mb_cv[i], mb_buf(i), MB_W, 10, LV_COLOR_FORMAT_RGB565);
        lv_obj_set_pos(T.mb_cv[i], 330, y);
        al_init(&T.mb_v[i], scr, &osw_font_sans_bold_11, COL(K_TEXT), 474, y + 5, 'r', 'm', "");
        T.mb_shown[i] = -1;
    }
}

static void build_monitor(lv_obj_t *scr) {
    lv_obj_t *m = box(scr, 0, MON_Y, W, MON_H, COL(K_BG), 0);
    for (int k = -1; k <= 4; k++)   // a line every kHz
        box(m, MON_X0 + k * 80, 0, 1, MON_H, COL(K_PANEL2), 0);
    for (int v = 0; v >= -60; v -= 20) {   // and every 20 dB
        int y = (int)lroundf((float)(-v) / 84.0f * (float)MON_H) + 4;
        box(m, 0, y, W, 1, COL(K_PANEL2), 0);
        char t[12];
        if (v)
            snprintf(t, sizeof t, "\xe2\x88\x92%d dBc", -v);
        else
            snprintf(t, sizeof t, "0 dBc");
        al_fixed(m, &osw_font_sans_8, COL(K_FAINT), W - 4, y, 'r', 'm', t);
    }
    al_fixed(m, &osw_font_sans_bold_9, COL(K_TX_TEXT), 6, 8, 'l', 'm',
             "TX MONITOR  \xc2\xb7  own signal through the tap");
    lv_obj_t *n = label(m, &osw_font_sans_10, COL(K_DIM));
    lv_obj_set_width(n, 300);
    lv_label_set_long_mode(n, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(n, "The monitor comes with the calibration of the transmitter (M3): the own signal as the "
                         "coupler's tap sees it, its shape, the carrier, the opposite sideband and the IMD.");
    lv_obj_align(n, LV_ALIGN_CENTER, 30, 6);
    // the scale under it: the carrier and every kHz
    box(scr, 0, MON_Y + MON_H, W, 12, COL(K_PANEL), 0);
    for (int k = -1; k <= 4; k++) {
        char t[12];
        if (k) {
            snprintf(t, sizeof t, "%+d kHz", k);
            al_fixed(scr, &osw_font_sans_8, COL(K_DIM), MON_X0 + k * 80, MON_Y + MON_H + 6, 'm', 'm', t);
        }
    }
    al_init(&T.scale_c, scr, &osw_font_sans_bold_8, COL(K_AMBER), MON_X0, MON_Y + MON_H + 6, 'm', 'm', "");
}

static void build_pa(lv_obj_t *scr) {
    lv_obj_t *p = box(scr, 4, 212, W - 8, 57, COL(K_PANEL), 7);
    outline(p, COL(K_BORDER), 1);
    al_init(&T.pa_title, p, &osw_font_sans_bold_11, COL(K_TEXT), 9, 13, 'l', 'm', "PA");
    al_init(&T.pa_vals, p, &osw_font_sans_10, COL(K_DIM), 75, 13, 'l', 'm', "");
    T.vbox = box(p, 7, 26, W - 8 - 16, 23, COL(K_WARN_BG), 5);
    outline(T.vbox, COL(K_AMBER), 1);
    al_init(&T.vicon, T.vbox, &osw_font_sans_bold_10, COL(K_AMBER), 10, 10, 'l', 'm', "\xe2\x96\xb2");
    al_init(&T.verdict, T.vbox, &osw_font_sans_bold_10, COL(K_WARN_TEXT), 26, 10, 'l', 'm', "");
}

static void build(lv_obj_t *scr) {
    memset(&T, 0, sizeof T);
    T.tx_shown = -1;
    gk_status_build(scr, &T.st, false);
    T.txrx = pill(T.st.left, COL(K_GREEN), &T.txrx_l);
    T.band = bar_text(T.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    pill(T.st.left, COL(K_CYAN), &T.mode_l);
    T.filt = bar_text(T.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    lv_obj_t *c = bar_text(T.st.left, &osw_font_sans_11, COL(K_FAINT), 9);
    lv_label_set_text(c, "COMP off");
    lv_obj_t *e = bar_text(T.st.left, &osw_font_sans_11, COL(K_FAINT), 9);
    lv_label_set_text(e, "EQ");
    gk_freq_build(scr, &T.f, 64, true, true);
    build_meters(scr);
    build_monitor(scr);
    build_pa(scr);
    static const char *const names[NKEYS] = {"MIC", "COMP", "EQ", "PWR", "VOX", "MENU"};
    gk_keys_build(scr, &T.k, NKEYS, KEYS_Y, names);
}

static void update(void) {
    osw_radio *r = gk_radio();
    char t[96];
    bool tx = txg_transmitting(&g_app.txg);
    if ((int)tx != T.tx_shown) {
        T.tx_shown = tx;
        lv_obj_set_style_bg_color(T.txrx, tx ? COL(K_RED) : COL(K_GREEN), 0);
        set_color(T.txrx_l, tx ? lv_color_white() : COL(K_DARK));
        outline(T.st.bar, tx ? COL(K_RED) : COL(K_BORDER), tx ? 2 : 1);
    }
    set_text(T.txrx_l, tx ? "TX" : "RX");
    int b = gk_band_now();
    gk_band_label(b, t, sizeof t);
    set_text(T.band, b >= 0 ? t : "");
    gk_upper(t, mode_name(r->mode), sizeof t);
    set_text(T.mode_l, t);
    gk_width_text(g_rx.width_hz[r->mode], t, sizeof t, true);
    set_text(T.filt, t);
    gk_status_update(&T.st);

    gk_freq_update(&T.f, r);
    uint32_t ft = radio_tx_hz(r);
    if (r->split)
        snprintf(t, sizeof t, "TX %lu.%03lu.%03lu   \xc2\xb7   split on   \xc2\xb7   VOX off",
                 (unsigned long)(ft / 1000000u), (unsigned long)(ft / 1000u % 1000u), (unsigned long)(ft % 1000u));
    else
        snprintf(t, sizeof t, "TX = RX   \xc2\xb7   split off   \xc2\xb7   VOX off");
    al_set(&T.f.info, t);

    // the meters: the coupler while transmitting (the bar of power to 25 W, of SWR to 3, of the limiter to 12 dB)
    tx_meter m;
    tx_meter_get(&m);
    if (tx && m.running) {
        draw_bar(0, osw_clampf(m.fwd_w / 25.0f, 0.0f, 1.0f), COL(K_RED));
        snprintf(t, sizeof t, "%.1f W", (double)m.fwd_w);
        al_set(&T.mb_v[0], t);
        draw_bar(1, m.fwd_w > 0.5f ? osw_clampf((m.swr - 1.0f) / 2.0f, 0.0f, 1.0f) : 0.0f, COL(K_AMBER));
        if (m.fwd_w > 0.5f)
            snprintf(t, sizeof t, "%.1f", (double)m.swr);
        else
            snprintf(t, sizeof t, "\xe2\x80\x93");
        al_set(&T.mb_v[1], t);
        draw_bar(2, osw_clampf(m.alc_db / 12.0f, 0.0f, 1.0f), COL(K_CYAN));
        snprintf(t, sizeof t, "%.0f dB", (double)m.alc_db);
        al_set(&T.mb_v[2], t);
    } else {
        draw_bar(0, 0.0f, COL(K_RED));
        al_set(&T.mb_v[0], "0 W");
        draw_bar(1, 0.0f, COL(K_AMBER));
        al_set(&T.mb_v[1], "\xe2\x80\x93");
        draw_bar(2, 0.0f, COL(K_CYAN));
        al_set(&T.mb_v[2], "\xe2\x80\x93");
    }

    snprintf(t, sizeof t, "%lu.%03lu", (unsigned long)(ft / 1000000u), (unsigned long)(ft / 1000u % 1000u));
    al_set(&T.scale_c, t);

    const osw_band *ob = bands_get(b);
    if (ob && ob->tx_bank >= 0) {
        char bl[16];
        gk_band_label(b, bl, sizeof bl);
        snprintf(t, sizeof t, "PA %s", bl);
    } else {
        snprintf(t, sizeof t, "PA");
    }
    al_set(&T.pa_title, t);
    const hk_t *h = &g_app.hk;
    if (h->ads)
        snprintf(t, sizeof t, "V_ENV %.1f V  \xc2\xb7  I %.2f A  \xc2\xb7  PA %d \xc2\xb0" "C  \xc2\xb7  supply %.1f V",
                 (double)h->venv, (double)h->ipa, (int)lroundf(h->t_pa), (double)h->vin);
    else
        snprintf(t, sizeof t, "no PA sensors here (the bench): chip %d \xc2\xb0" "C", (int)lroundf(h->chip_c));
    al_set(&T.pa_vals, t);

    bool ok;
    gk_tx_reason(t, sizeof t, &ok);
    al_set(&T.verdict, t);

    int k = pwr_bank();
    if (k >= 0) {
        snprintf(t, sizeof t, "%d W", (g_app.set.max_pep_dw[k] + 5) / 10);
        gk_keys_value(&T.k, 3, t);
    } else {
        gk_keys_value(&T.k, 3, "RX only");
    }
    static const char *const av[] = {"auto", "mic", "usb"};
    gk_keys_value(&T.k, 0, av[g_app.set.tx_audio < 3 ? g_app.set.tx_audio : 0]);
    gk_keys_value(&T.k, 1, "off");
    gk_keys_value(&T.k, 2, "flat");
    gk_keys_value(&T.k, 4, "off");
    gk_keys_value(&T.k, 5, "\xe2\x89\xa1");
}

static void status(out_t *o) {
    char f[sizeof T.f.big.text + sizeof T.f.small.text];
    snprintf(f, sizeof f, "%s%s", T.f.big.text, T.f.small.text);
    out_str(o, "frequency", f);
    out_str(o, "verdict", T.verdict.text);
}

const gk_screen scr_tx = {"transmit", build, update, key, status, NULL};
