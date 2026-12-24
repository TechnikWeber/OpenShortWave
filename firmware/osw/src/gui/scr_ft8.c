// The FT8 screen (docs/ui/screen3.png): the slot of 15 s by the UTC clock, a waterfall of 0 to 3 kHz of the
// receiver's audio (one row a second, the newest at the top, a dotted line where a slot begins), the list of
// decoded messages and the QSO under way, keys for CQ, reply, the automatic sequence, the transmit offset and the
// log. Showing it puts the radio on the band's FT8 frequency in DIGU. The waterfall is real; decoding (ft8_lib)
// and transmitting come with milestones M4 and M2, and the list says so until then. A tap on the waterfall sets
// the transmit offset.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bands.h"
#include "fft.h"
#include "gui_kit.h"
#include "hal.h"
#include "rx.h"
#include "wfall.h"

#define WF_Y 24
#define WF_ROWS 58
#define HZ_PX 6.25f       // 3 kHz over 480 px
#define NFFT_LOG2 11      // 2048 points of 15.625 kHz: 7.6 Hz per bin
#define NFFT (1 << NFFT_LOG2)

typedef struct {
    gk_status st;
    lv_obj_t *rx_l, *band, *dial, *slot;
    lv_obj_t *bar, *cv, *txm;
    alabel txm_l;
    gk_keys k;
    uint32_t audio_r;   // the next audio sample to look at
    float acc[W];       // power per pixel, summed over the FFTs of this second
    int acc_n;
    int64_t sec;        // the second of the last row
    uint32_t t_row;     // hal_ms of the last row, while the clock is unknown
    int tx_hz;
    float rdb[W], rtmp[W];   // push_row's levels and their sorting
} ft8_screen;
GK_STATE(ft8_screen, F);
#define F (*F_)

// the FFT's input and output, in the screen's memory after the waterfall's pixels
static cpx *const g_fx = (cpx *)(void *)(gk_pool + W * WF_ROWS);
_Static_assert(W * WF_ROWS * 2 % 8 == 0 && W * WF_ROWS * 2 + NFFT * sizeof(cpx) <= sizeof gk_pool,
               "the FT8 screen's FFT fits into gk_pool");

static uint16_t *wf_px(void) {
    return gk_pool;
}

static void set_tx_marker(void) {
    int x = (int)lroundf((float)F.tx_hz / HZ_PX);
    lv_obj_set_x(F.txm, x - 4);
    al_move(&F.txm_l, x + 7);
}

static void on_wf(lv_event_t *e) {
    (void)e;
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    int hz = (int)lroundf((float)p.x * HZ_PX / 10.0f) * 10;
    F.tx_hz = hz < 200 ? 200 : hz > 2900 ? 2900 : hz;
    set_tx_marker();
}

static void key(int i) {
    switch (i) {
    case 3:
        gk_toast("Tap the waterfall where to transmit.");
        break;
    case 5:
        gk_sheet_toggle(&gk_menu_sheet);
        break;
    default:
        gk_toast("CQ, replies, the automatic sequence and the log come with decoding (M4).");
        break;
    }
}

// ---------------------------------------------------------------- the waterfall
static int cmp_float(const void *a, const void *b) {
    float x = *(const float *)a, y = *(const float *)b;
    return x < y ? -1 : x > y;
}

static void push_row(bool slot_start) {
    uint16_t *px = wf_px();
    memmove(px + W, px, sizeof(uint16_t) * W * (WF_ROWS - 1));
    float *db = F.rdb, *tmp = F.rtmp;
    for (int x = 0; x < W; x++) {
        float p = F.acc_n ? F.acc[x] / (float)F.acc_n : 0.0f;
        db[x] = 10.0f * log10f(p > 1e-20f ? p : 1e-20f);
        tmp[x] = db[x];
    }
    qsort(tmp, W, sizeof tmp[0], cmp_float);
    float nf = tmp[W * 3 / 10];   // the noise between the signals
    for (int x = 0; x < W; x++) {
        float v = (db[x] - nf + 6.0f) / 42.0f * 255.0f;
        px[x] = wf_lut(v < 0.0f ? 0 : v > 255.0f ? 255 : (int)v);
    }
    if (slot_start)
        for (int x = 0; x < W; x += 3)
            px[x] = RGB565_(90, 100, 120);
    for (int x = 0; x < W; x++)
        F.acc[x] = 0.0f;
    F.acc_n = 0;
    lv_obj_invalidate(F.cv);
}

static void take_audio(void) {
    uint32_t w = g_rx.audio_w;
    if (w - F.audio_r > RX_AUDIO_N - NFFT)   // fell behind (or just came): the newest only
        F.audio_r = w - NFFT;
    while (w - F.audio_r >= NFFT) {
        for (int i = 0; i < NFFT; i++) {
            float win = 0.5f - 0.5f * cosf(2.0f * 3.14159265f * (float)i / (float)NFFT);
            g_fx[i].re = rx_audio_at(F.audio_r + (uint32_t)i) * win;
            g_fx[i].im = 0.0f;
        }
        fft(g_fx, NFFT_LOG2);
        const float bin = RX_AUDIO_FS / (float)NFFT;
        for (int x = 0; x < W; x++) {   // the strongest bin under each pixel
            int k0 = (int)((float)x * HZ_PX / bin), k1 = (int)((float)(x + 1) * HZ_PX / bin);
            float m = 0.0f;
            for (int k = k0; k <= k1 && k < NFFT / 2; k++) {
                float p = g_fx[k].re * g_fx[k].re + g_fx[k].im * g_fx[k].im;
                m = p > m ? p : m;
            }
            F.acc[x] += m;
        }
        F.acc_n++;
        F.audio_r += NFFT;
    }
}

// ---------------------------------------------------------------- the screen
static void build(lv_obj_t *scr) {
    memset(&F, 0, sizeof F);
    F.tx_hz = 1500;
    F.sec = -1;
    osw_radio *r = gk_radio();   // FT8: DIGU on the band's FT8 frequency
    if (r->mode != MODE_DIGU)
        radio_set_mode(r, MODE_DIGU);
    const osw_band *b = bands_get(gk_band_now());
    if (b && b->ft8_hz && !g_app.locked)
        radio_set_vfo(r, r->cur, b->ft8_hz);

    gk_status_build(scr, &F.st, false);
    pill(F.st.left, COL(K_GREEN), &F.rx_l);
    lv_label_set_text(F.rx_l, "RX");
    F.band = bar_text(F.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    lv_obj_t *m, *p = pill(F.st.left, COL(K_PURPLE), &m);
    (void)p;
    lv_label_set_text(m, "FT8");
    F.dial = bar_text(F.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    F.slot = bar_text(F.st.left, &osw_font_sans_11, COL(K_DIM), 9);
    F.bar = box(scr, 0, 21, 0, 2, COL(K_PURPLE), 0);

    uint16_t *px = wf_px();
    for (int i = 0; i < W * WF_ROWS; i++)
        px[i] = wf_lut(0);
    F.cv = lv_canvas_create(scr);
    lv_canvas_set_buffer(F.cv, px, W, WF_ROWS, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(F.cv, 0, WF_Y);
    lv_obj_set_clickable(F.cv, true);
    lv_obj_add_event_cb(F.cv, on_wf, LV_EVENT_CLICKED, NULL);
    F.txm = box(scr, 0, WF_Y, 9, WF_ROWS, COL(K_RED), 0);
    lv_obj_set_style_bg_opa(F.txm, LV_OPA_TRANSP, 0);
    outline(F.txm, COL(K_RED), 1);
    al_init(&F.txm_l, scr, &osw_font_sans_bold_8, COL(K_RED), 0, WF_Y + 6, 'l', 'm', "TX");
    set_tx_marker();

    box(scr, 0, WF_Y + WF_ROWS, W, 13, COL(K_PANEL), 0);   // the scale
    for (int hz = 100; hz < 3000; hz += 100) {
        int x = (int)lroundf((float)hz / HZ_PX);
        bool major = hz % 500 == 0;
        box(scr, x, WF_Y + WF_ROWS, 1, major ? 3 : 2, major ? COL(K_DIM) : COL(K_FAINT), 0);
        if (major) {
            char t[8];
            snprintf(t, sizeof t, "%d", hz);
            al_fixed(scr, &osw_font_sans_8, COL(K_DIM), x, WF_Y + WF_ROWS + 8, 'm', 'm', t);
        }
    }

    static const int cols[5] = {8, 64, 96, 128, 168};
    static const char *const heads[5] = {"UTC", "dB", "DT", "Hz", "Message"};
    for (int i = 0; i < 5; i++)
        al_fixed(scr, &osw_font_sans_bold_9, COL(K_FAINT), cols[i], 102, 'l', 'm', heads[i]);
    box(scr, 2, 109, W - 4, 1, COL(K_PANEL2), 0);
    lv_obj_t *n = label(scr, &osw_font_sans_10, COL(K_DIM));
    lv_obj_set_width(n, 380);
    lv_label_set_long_mode(n, LV_LABEL_LONG_MODE_WRAP);
    lv_obj_set_style_text_align(n, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(n, "Decoding comes with milestone M4 (ft8_lib). The waterfall above is the receiver's "
                         "audio already, a row a second; the dotted lines are the starts of the slots.");
    lv_obj_align(n, LV_ALIGN_TOP_MID, 0, 160);

    lv_obj_t *q = box(scr, 4, 252, W - 8, 19, COL(K_PANEL), 5);
    outline(q, COL(K_BORDER), 1);
    al_fixed(q, &osw_font_sans_bold_10, COL(K_FAINT), 8, 9, 'l', 'm', "\xe2\x97\x8f no QSO");
    al_fixed(q, &osw_font_sans_10, COL(K_DIM), 84, 9, 'l', 'm', "tap the waterfall to set the transmit offset");

    static const char *const names[NKEYS] = {"CQ", "REPLY", "AUTO", "TX Hz", "LOG", "MENU"};
    gk_keys_build(scr, &F.k, NKEYS, KEYS_Y, names);
    F.audio_r = g_rx.audio_w;
    F.t_row = hal_ms();
}

static void update(void) {
    char t[48];
    osw_radio *r = gk_radio();
    int b = gk_band_now();
    gk_band_label(b, t, sizeof t);
    set_text(F.band, b >= 0 ? t : "");
    uint32_t f = r->vfo[r->cur];
    snprintf(t, sizeof t, "%lu.%03lu", (unsigned long)(f / 1000000u), (unsigned long)(f / 1000u % 1000u));
    set_text(F.dial, t);
    gk_status_update(&F.st);

    take_audio();
    int64_t ms;
    if (app_utc_ms(&ms)) {
        int64_t sec = ms / 1000;
        float in_slot = (float)(ms % 15000) / 1000.0f;
        snprintf(t, sizeof t, "slot %.1f / 15 s", (double)in_slot);
        set_text(F.slot, t);
        lv_obj_set_width(F.bar, (int)lroundf(in_slot / 15.0f * (float)W));
        if (sec != F.sec) {
            if (F.sec >= 0)
                push_row(sec % 15 == 0);
            F.sec = sec;
        }
    } else {
        set_text(F.slot, "no clock: the console's time sets it");
        lv_obj_set_width(F.bar, 0);
        uint32_t now = hal_ms();
        if (now - F.t_row >= 1000u) {
            F.t_row = now;
            push_row(false);
        }
    }

    snprintf(t, sizeof t, "%d", F.tx_hz);
    gk_keys_value(&F.k, 3, t);
    gk_keys_value(&F.k, 0, "call");
    gk_keys_value(&F.k, 1, "\xe2\x80\x93");
    gk_keys_value(&F.k, 2, "off");
    gk_keys_value(&F.k, 4, "0 QSOs");
    gk_keys_value(&F.k, 5, "\xe2\x89\xa1");
}

static void status(out_t *o) {
    out_int(o, "tx_hz", F.tx_hz);
    out_str(o, "slot", lv_label_get_text(F.slot));
}

const gk_screen scr_ft8 = {"ft8", build, update, key, status, NULL};
