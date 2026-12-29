// The transmit screen (docs/ui/25w/transmit.png): the transmit frequency, meters for power, SWR and the limiter (ALC),
// the monitor of the own signal through the coupler's tap, the PA panel with its readings and the protection's
// verdict, keys for the microphone, compression, equaliser, power and VOX. While transmitting the meters show the
// coupler's readings (tx.h), the monitor the spectrum of the own signal (the receiver on the tap) and the verdict
// line the transmission; otherwise the first meter is the microphone's level (for its gain and VOX's level) and the
// verdict says whether a transmission would be allowed now, and if not why (the same as the console's tx check).
// MIC picks the transmit audio and opens the voice memories, COMP the compressor, EQ the equaliser's presets, PWR
// the band's power limit, VOX its level.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bands.h"
#include "board.h"
#include "gui_kit.h"
#include "rx.h"
#include "spectrum.h"
#include "tx.h"
#include "util.h"
#include "vmem.h"

#define MON_Y 84
#define MON_H 112
#define MON_X0 120   // the carrier on the monitor: 6 kHz over 480 px, 12.5 Hz per pixel
#define MB_N 3       // meters
#define MB_W 92      // their bars: 25.0 W has room beside them
#define MON_DB 84.0f // the monitor's range under its top
#define HOLD_MS 1000 // the power's peak and the SWR stay this long: speech has gaps
typedef struct {
    gk_status st;
    lv_obj_t *txrx, *txrx_l, *band, *mode_l, *filt;
    gk_freq f;
    gk_keys k;
    lv_obj_t *mb_cv[MB_N];
    alabel mb_n[MB_N], mb_v[MB_N];
    int mb_shown[MB_N];
    float pep_w, swr;            // the readings held (0: none)
    uint32_t pep_t, swr_t;
    lv_obj_t *comp_l, *eq_l;
    lv_obj_t *mon_cv, *mon_note;
    alabel mon_scale[5];
    uint32_t mon_lines, mon_t;   // the spectrum's line drawn, and when
    float mon_ref;               // the level at the monitor's top [dBFS]: the signal's peak, falling slowly
    int mon_live;                // -1: not drawn yet
    int mon_sign;                // +1: the signal right of the carrier, -1 (LSB) mirrored
    alabel scale_c, pa_title, pa_vals, verdict;
    lv_obj_t *vbox;
    alabel vicon;
    int tx_shown;   // -1: not drawn yet
    float mlv[W];                // draw_monitor's levels
} tx_screen;
GK_STATE(tx_screen, T);
#define T (*T_)

static uint16_t *mb_buf(int i) {
    return gk_pool + i * MB_W * 10;
}

static void draw_bar(int i, float frac, lv_color_t c) {
    int f = (int)lroundf(frac * 1000.0f) | (int)lv_color_to_u16(c) << 11;   // the length and the colour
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

static int pwr_count(void) {
    return pwr_bank() < 0 ? 0 : BOARD_PWR_N;
}
static void pwr_item(int i, char *buf, size_t n, bool *on) {
    int k = pwr_bank();
    char w[8];
    snprintf(buf, n, "%s W", board_watts(w, sizeof w, g_brd->pwr_dw[i]));
    *on = k >= 0 && g_app.set.max_pep_dw[k] == g_brd->pwr_dw[i];
}
static void pwr_pick(int i) {
    int k = pwr_bank();
    if (k < 0)
        return;
    g_app.set.max_pep_dw[k] = g_brd->pwr_dw[i];
    app_apply_txg_config();
}
static const gk_sheet k_pwr = {"PWR", pwr_count, pwr_item, pwr_pick, false,
                               "The largest power on this band (PEP), for every way of transmitting; the "
                               "protection lowers it further where the SWR or the heat ask for it. set save "
                               "keeps it.",
                               NULL, NULL};

// ---------------------------------------------------------------- the voice memories: play and record each
static int vm_count(void) {
    return 2 * HAL_VMEM_N;
}
static void vm_item(int i, char *buf, size_t n, bool *on) {
    vmem_view v;
    vmem_get(&v);
    int m = i / 2;
    bool here = v.mem == m;
    if (i & 1) {   // the buttons are narrow: two short lines
        bool rec = here && (v.state == VM_REC || v.state == VM_ERASE);
        *on = rec;
        if (rec)
            snprintf(buf, n, "stop\n%.0f s", (double)v.s);
        else
            snprintf(buf, n, "\xe2\x97\x8f %d\nrecord", m + 1);
    } else {
        bool play = here && (v.state == VM_PLAY || v.state == VM_LISTEN || v.state == VM_WAIT);
        *on = play;
        if (play)
            snprintf(buf, n, "stop\n%.0f s", (double)v.s);
        else if (v.len_s[m] > 0.0f)
            snprintf(buf, n, "\xe2\x96\xb8 %d\n%.0f s", m + 1, (double)v.len_s[m]);
        else
            snprintf(buf, n, "%d\nempty", m + 1);
    }
}
static void vm_pick(int i) {
    vmem_view v;
    vmem_get(&v);
    if (v.state != VM_IDLE) {   // whatever runs ends first
        vmem_stop();
        return;
    }
    const char *why = (i & 1) ? vmem_rec(i / 2) : vmem_play(i / 2, 0);
    if (why) {
        char t[80];
        snprintf(t, sizeof t, "Voice memory %d: %s.", i / 2 + 1, why);
        gk_toast(t);
    }
}
static const gk_sheet k_vmem = {"VOICE", vm_count, vm_item, vm_pick, true,
                                "Play transmits the memory (SSB, AM, FM); record takes the microphone until it is "
                                "picked again, 33 s at most, the loudspeaker silent. The console's vmem also "
                                "listens, loops a CQ and erases.",
                                NULL, NULL};

// ---------------------------------------------------------------- MIC: the transmit audio
static const char *const k_audio[] = {"Auto", "Microphone", "USB (the PC)"};

static int audio_count(void) {
    return 4;
}
static void audio_item(int i, char *buf, size_t n, bool *on) {
    snprintf(buf, n, "%s", i < 3 ? k_audio[i] : "voice memories");
    *on = i < 3 && g_app.set.tx_audio == i;
}
static void audio_pick(int i) {
    if (i < 3)
        g_app.set.tx_audio = (uint8_t)i;
    else
        gk_sheet_open(&k_vmem);
}
static const gk_sheet k_mic = {"MIC", audio_count, audio_item, audio_pick, false,
                               "The audio for SSB, AM and FM. Auto: the microphone, but the PC's sound when the PC "
                               "keys by CAT while it plays, and always in DIGU and DIGL. set mic_gain sets the "
                               "microphone's gain, set save keeps both.",
                               NULL, NULL};

// ---------------------------------------------------------------- COMP, EQ, VOX
static const uint8_t k_comp[] = {0, 6, 10, 15, 20};
static int comp_count(void) {
    return (int)sizeof k_comp;
}
static void comp_item(int i, char *buf, size_t n, bool *on) {
    if (k_comp[i])
        snprintf(buf, n, "%d dB", k_comp[i]);
    else
        snprintf(buf, n, "off");
    *on = g_app.set.comp_db == k_comp[i];
}
static void comp_pick(int i) {
    g_app.set.comp_db = k_comp[i];
}
static const gk_sheet k_compsh = {"COMP", comp_count, comp_item, comp_pick, false,
                                  "The speech compressor: quiet speech up to this much louder, the pauses between "
                                  "the words not. The limiter (ALC) takes the peaks. set save keeps it.",
                                  NULL, NULL};

static const struct {
    const char *name;
    int8_t db[3];
} k_eq[] = {{"flat", {0, 0, 0}}, {"clear", {-3, 2, 3}}, {"DX", {-6, 3, 6}}, {"warm", {3, 0, -3}}};
#define EQ_N ((int)(sizeof k_eq / sizeof k_eq[0]))

static int eq_now(void) {   // the preset in use, -1: the console's own
    for (int i = 0; i < EQ_N; i++)
        if (!memcmp(k_eq[i].db, g_app.set.eq_db, 3))
            return i;
    return -1;
}
static int eq_count(void) {
    return EQ_N;
}
static void eq_item(int i, char *buf, size_t n, bool *on) {
    snprintf(buf, n, "%s", k_eq[i].name);
    *on = eq_now() == i;
}
static void eq_pick(int i) {
    memcpy(g_app.set.eq_db, k_eq[i].db, 3);
}
static const gk_sheet k_eqsh = {"EQ", eq_count, eq_item, eq_pick, false,
                                "The equaliser: a shelf at 250 Hz, a peak at 1.2 kHz and a shelf at 2.5 kHz. Clear "
                                "and DX take the lows out for punch, warm the highs. set eq_low, eq_mid and eq_high "
                                "set each band, set save keeps them.",
                                NULL, NULL};

static const uint8_t k_vox[] = {0, 20, 30, 40, 50};   // 0: off; else the level [dB under full scale]
static int vox_count(void) {
    return (int)sizeof k_vox;
}
static void vox_item(int i, char *buf, size_t n, bool *on) {
    if (k_vox[i])
        snprintf(buf, n, "\xe2\x88\x92%d dB", k_vox[i]);
    else
        snprintf(buf, n, "off");
    *on = k_vox[i] ? g_app.set.vox && g_app.set.vox_db == k_vox[i] : !g_app.set.vox;
}
static void vox_pick(int i) {
    g_app.set.vox = k_vox[i] != 0;
    if (k_vox[i])
        g_app.set.vox_db = k_vox[i];
}
static const gk_sheet k_voxsh = {"VOX", vox_count, vox_item, vox_pick, false,
                                 "Speech above this level keys the transmitter in SSB, AM and FM, and keeps it on "
                                 "for set vox_hang after it (700 ms). The MIC bar shows the microphone; the "
                                 "receiver's audio raises the level (set anti_vox). set save keeps it.",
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
    case 1:
        gk_sheet_toggle(&k_compsh);
        break;
    case 2:
        gk_sheet_toggle(&k_eqsh);
        break;
    case 4:
        gk_sheet_toggle(&k_voxsh);
        break;
    default:
        gk_sheet_toggle(&gk_menu_sheet);
        break;
    }
}

// ---------------------------------------------------------------- the screen
static void build_meters(lv_obj_t *scr) {
    static const char *const names[MB_N] = {"PWR", "SWR", "COMP"};
    for (int i = 0; i < MB_N; i++) {
        int y = 27 + i * 18;
        al_init(&T.mb_n[i], scr, &osw_font_sans_bold_9, COL(K_DIM), 296, y + 5, 'l', 'm', names[i]);
        T.mb_cv[i] = lv_canvas_create(scr);
        lv_canvas_set_buffer(T.mb_cv[i], mb_buf(i), MB_W, 10, LV_COLOR_FORMAT_RGB565);
        lv_obj_set_pos(T.mb_cv[i], 330, y);
        al_init(&T.mb_v[i], scr, &osw_font_sans_bold_11, COL(K_TEXT), 474, y + 5, 'r', 'm', "");
        T.mb_shown[i] = -1;
    }
}

// ---------------------------------------------------------------- the monitor: the spectrum of the own signal
static uint16_t *mon_buf(void) {
    return gk_pool + MB_N * MB_W * 10;
}

static int mon_y(float db_under) {   // the row of a level this far under the top
    return (int)lroundf(db_under / MON_DB * (float)MON_H) + 4;
}

static void mon_grid(uint16_t *b) {
    uint16_t bg = RGB565(K_BG), gr = RGB565(K_PANEL2);
    for (int k = 0; k < W * MON_H; k++)
        b[k] = bg;
    for (int v = 0; v <= 60; v += 20)
        for (int x = 0; x < W; x++)
            b[mon_y((float)v) * W + x] = gr;
    for (int k = -1; k <= 4; k++)
        for (int y = 0; y < MON_H; y++)
            b[y * W + MON_X0 + k * 80] = gr;
}

// The receiver on the coupler's tap while transmitting (RX_LISTEN_VIEW): 12.5 Hz a pixel, the carrier at MON_X0
// (LSB mirrored, so that the speech is always to the right), the top at the signal's peak.
static void draw_monitor(bool tx) {
    if (!tx) {
        if (T.mon_live != 0) {
            T.mon_live = 0;
            show(T.mon_cv, false);
            show(T.mon_note, true);
        }
        return;
    }
    const spectrum_t *s = &g_rx.spec;
    uint32_t now = hal_ms();
    if (s->lines == T.mon_lines || (T.mon_live == 1 && now - T.mon_t < 150u))
        return;   // a new line, five times a second at most (the display's bus)
    T.mon_lines = s->lines;
    T.mon_t = now;
    float hz = spec_bin_hz((float)CODEC_FS_HZ);
    float c = (float)((int64_t)radio_tx_hz(gk_radio()) - (int64_t)g_rx.spec_lo_hz) / hz + (float)(SPEC_N / 2);
    float step = 12.5f / hz * (float)T.mon_sign;
    float *lv = T.mlv;
    float pk = -200.0f;
    for (int x = 0; x < W; x++) {
        float p = c + (float)(x - MON_X0) * step;
        int k = (int)floorf(p);
        if (k < 0 || k >= SPEC_N - 1) {
            lv[x] = -200.0f;
            continue;
        }
        float f = p - (float)k;
        lv[x] = s->db[k] + f * (s->db[k + 1] - s->db[k]);
        pk = lv[x] > pk ? lv[x] : pk;
    }
    if (T.mon_live != 1 || pk > T.mon_ref)
        T.mon_ref = pk;
    else
        T.mon_ref = T.mon_ref - 0.5f > pk ? T.mon_ref - 0.5f : pk;   // falls 2.5 dB a second, to the peak
    uint16_t *b = mon_buf(), fill = RGB565(K_ON_BG), top = RGB565(K_CYAN);
    mon_grid(b);
    for (int x = 0; x < W; x++) {
        int y = mon_y(T.mon_ref - lv[x]);
        if (y >= MON_H)
            continue;
        if (y < 0)
            y = 0;
        b[y * W + x] = top;
        for (int yy = y + 1; yy < MON_H; yy++)
            if (b[yy * W + x] != RGB565(K_PANEL2))
                b[yy * W + x] = fill;
    }
    lv_obj_invalidate(T.mon_cv);
    if (T.mon_live != 1) {
        T.mon_live = 1;
        show(T.mon_cv, true);
        show(T.mon_note, false);
    }
}

static void build_monitor(lv_obj_t *scr) {
    lv_obj_t *m = box(scr, 0, MON_Y, W, MON_H, COL(K_BG), 0);
    for (int k = -1; k <= 4; k++)   // a line every kHz
        box(m, MON_X0 + k * 80, 0, 1, MON_H, COL(K_PANEL2), 0);
    for (int v = 0; v <= 60; v += 20)   // and every 20 dB
        box(m, 0, mon_y((float)v), W, 1, COL(K_PANEL2), 0);
    T.mon_cv = lv_canvas_create(m);
    lv_canvas_set_buffer(T.mon_cv, mon_buf(), W, MON_H, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(T.mon_cv, 0, 0);
    show(T.mon_cv, false);
    for (int v = 0; v >= -60; v -= 20) {
        int y = mon_y((float)-v);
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
    lv_label_set_text(n, "While transmitting: the own signal as the coupler's tap sees it, its shape, the "
                         "carrier, the opposite sideband and the IMD.");
    lv_obj_align(n, LV_ALIGN_CENTER, 30, 6);
    T.mon_note = n;
    T.mon_live = -1;
    T.mon_sign = 1;
    // the scale under it: the carrier and every kHz
    box(scr, 0, MON_Y + MON_H, W, 12, COL(K_PANEL), 0);
    for (int k = -1, j = 0; k <= 4; k++) {
        if (k)
            al_init(&T.mon_scale[j++], scr, &osw_font_sans_8, COL(K_DIM), MON_X0 + k * 80, MON_Y + MON_H + 6, 'm',
                    'm', "");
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
    T.comp_l = bar_text(T.st.left, &osw_font_sans_11, COL(K_FAINT), 9);
    T.eq_l = bar_text(T.st.left, &osw_font_sans_11, COL(K_FAINT), 9);
    gk_freq_build(scr, &T.f, 64, true, true);
    build_meters(scr);
    build_monitor(scr);
    build_pa(scr);
    static const char *const names[NKEYS] = {"MIC", "COMP", "EQ", "PWR", "VOX", "MENU"};
    gk_keys_build(scr, &T.k, NKEYS, KEYS_Y, names);
    g_rx.tx_listen |= RX_LISTEN_VIEW;   // the receiver on the tap while transmitting, for the monitor
}

static void leave(void) {
    g_rx.tx_listen &= (uint8_t)~RX_LISTEN_VIEW;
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
    int b = gk_band_now(), bs = gk_band_shown();
    gk_band_label(bs, t, sizeof t);
    set_text(T.band, bs >= 0 ? t : "");
    gk_upper(t, mode_name(r->mode), sizeof t);
    set_text(T.mode_l, t);
    gk_width_text(g_rx.width_hz[r->mode], t, sizeof t, true);
    set_text(T.filt, t);
    gk_status_update(&T.st);

    gk_freq_update(&T.f, r);
    uint32_t ft = radio_tx_hz(r);
    tx_meter m;
    tx_meter_get(&m);
    char vx[24];
    if (!g_app.set.vox)
        snprintf(vx, sizeof vx, "VOX off");
    else if (m.vox)
        snprintf(vx, sizeof vx, "VOX: speech");
    else
        snprintf(vx, sizeof vx, "VOX \xe2\x88\x92%d dB", g_app.set.vox_db);
    if (r->split)
        snprintf(t, sizeof t, "TX %lu.%03lu.%03lu   \xc2\xb7   split on   \xc2\xb7   %s",
                 (unsigned long)(ft / 1000000u), (unsigned long)(ft / 1000u % 1000u), (unsigned long)(ft % 1000u), vx);
    else
        snprintf(t, sizeof t, "TX = RX   \xc2\xb7   split off   \xc2\xb7   %s", vx);
    al_set(&T.f.info, t);

    // the meters: the coupler while transmitting (the peak envelope power, its bar to the rated one, the bar of the SWR
    // to 3, of the compressor to 20 dB or of the limiter to 12 dB); receiving, the microphone (for its gain and VOX's
    // level) from -60 dBFS
    bool comp = g_app.set.comp_db > 0 && (r->mode == MODE_USB || r->mode == MODE_LSB || r->mode == MODE_AM ||
                                          r->mode == MODE_FM);
    al_set(&T.mb_n[0], tx ? "PWR" : "MIC");
    al_set(&T.mb_n[2], comp ? "COMP" : "ALC");
    if (tx && m.running) {
        uint32_t now = hal_ms();
        float pep = m.pep_w > m.fwd_w ? m.pep_w : m.fwd_w;
        if (pep >= T.pep_w || now - T.pep_t > HOLD_MS) {
            T.pep_w = pep;
            T.pep_t = now;
        }
        if (m.fwd_w > g_brd->ana_min_w) {   // the coupler's diodes need so much to tell an SWR
            T.swr = m.swr;
            T.swr_t = now;
        } else if (now - T.swr_t > HOLD_MS) {
            T.swr = 0.0f;
        }
        draw_bar(0, osw_clampf(T.pep_w / board_rated_w(), 0.0f, 1.0f), COL(K_RED));
        snprintf(t, sizeof t, "%.1f W", (double)T.pep_w);
        al_set(&T.mb_v[0], t);
        draw_bar(1, osw_clampf((T.swr - 1.0f) / 2.0f, 0.0f, 1.0f), COL(K_AMBER));
        if (T.swr >= 1.0f)
            snprintf(t, sizeof t, "%.1f", (double)T.swr);
        else
            snprintf(t, sizeof t, "\xe2\x80\x93");
        al_set(&T.mb_v[1], t);
        float g = comp ? m.comp_db : m.alc_db;
        draw_bar(2, osw_clampf(g / (comp ? 20.0f : 12.0f), 0.0f, 1.0f), COL(K_CYAN));
        snprintf(t, sizeof t, "%.0f dB", (double)g);
        al_set(&T.mb_v[2], t);
    } else if (!tx) {
        T.pep_w = T.swr = 0.0f;
        bool loud = g_app.set.vox && m.mic_dbfs > -(float)g_app.set.vox_db;
        draw_bar(0, osw_clampf((m.mic_dbfs + 60.0f) / 60.0f, 0.0f, 1.0f), loud ? COL(K_AMBER) : COL(K_GREEN));
        if (m.mic_dbfs > -99.0f)
            snprintf(t, sizeof t, "%.0f dB", (double)m.mic_dbfs);
        else
            snprintf(t, sizeof t, "\xe2\x80\x93");
        al_set(&T.mb_v[0], t);
        draw_bar(1, 0.0f, COL(K_AMBER));
        al_set(&T.mb_v[1], "\xe2\x80\x93");
        draw_bar(2, 0.0f, COL(K_CYAN));
        al_set(&T.mb_v[2], "\xe2\x80\x93");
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
    int sign = r->mode == MODE_LSB || r->mode == MODE_DIGL || r->mode == MODE_CWR ? -1 : 1;
    if (sign != T.mon_sign || !T.mon_scale[0].text[0]) {
        T.mon_sign = sign;
        T.mon_live = T.mon_live ? 2 : 0;   // drawn again at once
        for (int k = -1, j = 0; k <= 4; k++) {
            if (!k)
                continue;
            if (k * sign < 0)
                snprintf(t, sizeof t, "\xe2\x88\x92%d kHz", k < 0 ? -k : k);
            else
                snprintf(t, sizeof t, "+%d kHz", k < 0 ? -k : k);
            al_set(&T.mon_scale[j++], t);
        }
    }
    draw_monitor(tx && m.running);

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
        char w[8];
        snprintf(t, sizeof t, "%s W", board_watts(w, sizeof w, g_app.set.max_pep_dw[k]));
        gk_keys_value(&T.k, 3, t);
    } else {
        gk_keys_value(&T.k, 3, "RX only");
    }
    static const char *const av[] = {"auto", "mic", "usb"};
    gk_keys_value(&T.k, 0, av[g_app.set.tx_audio < 3 ? g_app.set.tx_audio : 0]);
    int e = eq_now();
    char cv[12], ct[24];
    if (g_app.set.comp_db)
        snprintf(cv, sizeof cv, "%d dB", g_app.set.comp_db);
    else
        snprintf(cv, sizeof cv, "off");
    gk_keys_value(&T.k, 1, cv);
    gk_keys_style(&T.k, 1, g_app.set.comp_db ? KEY_ON : KEY_PLAIN);
    snprintf(ct, sizeof ct, "COMP %s", cv);
    set_text(T.comp_l, ct);
    set_color(T.comp_l, g_app.set.comp_db ? COL(K_TEXT) : COL(K_FAINT));
    gk_keys_value(&T.k, 2, e >= 0 ? k_eq[e].name : "own");
    gk_keys_style(&T.k, 2, e ? KEY_ON : KEY_PLAIN);
    snprintf(ct, sizeof ct, "EQ %s", e >= 0 ? k_eq[e].name : "own");
    set_text(T.eq_l, ct);
    set_color(T.eq_l, e ? COL(K_TEXT) : COL(K_FAINT));
    if (g_app.set.vox)
        snprintf(t, sizeof t, "\xe2\x88\x92%d dB", g_app.set.vox_db);
    else
        snprintf(t, sizeof t, "off");
    gk_keys_value(&T.k, 4, t);
    gk_keys_style(&T.k, 4, g_app.set.vox ? KEY_ON : KEY_PLAIN);
    gk_keys_value(&T.k, 5, "\xe2\x89\xa1");
}

static void status(out_t *o) {
    char f[sizeof T.f.big.text + sizeof T.f.small.text];
    snprintf(f, sizeof f, "%.63s%.63s", T.f.big.text, T.f.small.text);   // bounded: the state is in gk_state
    out_str(o, "frequency", f);
    out_str(o, "verdict", T.verdict.text);
    out_str(o, "meter0", T.mb_n[0].text);
    out_str(o, "meter0_value", T.mb_v[0].text);
    out_bool(o, "monitor", T.mon_live == 1);
}

const gk_screen scr_tx = {"transmit", build, update, key, status, leave, NULL};
