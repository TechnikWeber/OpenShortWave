// The CW screen (docs/ui/screen4.png): the frequency and the S-meter, a spectrum of ±1.5 kHz around the dial with
// the filter on it (from the receiver's decimated I/Q, so a station sits where its tone would be heard), the
// decoder's text (rx_cw_text: its speed and the tone's SNR in its title), the text to send and a keyboard with the
// usual texts. Showing it puts the receiver in CW. SEND keys the text (tx_cw_send: the transmitter comes on with the
// first element, as with a key), and the line shows what is still to key. ESC leaves (it first clears the text to
// send, if there is one, or stops the sending).
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bands.h"
#include "fft.h"
#include "gui_kit.h"
#include "rx.h"
#include "tx.h"
#include "wfall.h"

#define SP_Y 62
#define SP_H 47
#define HZ_PX 6.25f   // 3 kHz over 480 px
#define ZN_LOG2 10
#define ZN (1 << ZN_LOG2)   // 1024 points of 15.625 kHz: 15.3 Hz per bin
#define TXT_MAX 48
#define DEC_COLS 64   // the decoder's rows at most

typedef struct {
    gk_status st;
    lv_obj_t *rx_l, *band, *mode_l, *filt, *pitch;
    gk_freq f;
    lv_obj_t *cv;
    alabel sp_info, dec_title, tx_text;
    lv_obj_t *dec;       // the decoded text: two rows of a teleprinter
    int cols;            // characters a row
    lv_obj_t *row0[10];   // the labels of the top row: letters, or digits
    bool digits;
    char txt[TXT_MAX + 1];
    uint32_t t_fft;
    float pw[ZN];        // averaged power per bin
    bool have;
    float zdb[ZN], ztmp[W];   // draw_spectrum's levels and their sorting
} cw_screen;
GK_STATE(cw_screen, C);
#define C (*C_)

// the FFT's input and output, in the screen's memory after the spectrum's pixels
static cpx *const g_z = (cpx *)(void *)(gk_pool + W * SP_H);
_Static_assert(W * SP_H * 2 % 8 == 0 && W * SP_H * 2 + ZN * sizeof(cpx) <= sizeof gk_pool,
               "the CW screen's FFT fits into gk_pool");

static const char *const k_rows[3] = {"QWERTYUIOP", "ASDFGHJKL\x08", "ZXCVBNM/?."};
static const char k_digits[] = "1234567890";

// ---------------------------------------------------------------- the text to send
static void txt_add(const char *s) {
    size_t n = strlen(C.txt), k = strlen(s);
    if (n + k > TXT_MAX) {   // keep the newest
        size_t drop = n + k - TXT_MAX;
        memmove(C.txt, C.txt + drop, n - drop + 1);
        n -= drop;
    }
    memcpy(C.txt + n, s, k + 1);
}

static void show_txt(void) {   // the text being typed; while it is empty, what is still to key
    char t[64], p[TXT_MAX + 1];
    if (!C.txt[0] && tx_cw_pending(p, sizeof p))
        snprintf(t, sizeof t, "\xe2\x96\xb8 %s", p);
    else
        snprintf(t, sizeof t, "%.*s_", TXT_MAX, C.txt);
    al_set(&C.tx_text, t);
}

static void on_char(lv_event_t *e) {
    int code = event_ud(e);
    char ch = (char)code;
    if (ch == '\x08') {
        size_t n = strlen(C.txt);
        if (n)
            C.txt[n - 1] = '\0';
    } else {
        char s[2] = {ch, 0};
        txt_add(s);
    }
    show_txt();
}

static void on_top(lv_event_t *e) {   // the top row: a letter, or a digit after 123
    int i = event_ud(e);
    char s[2] = {C.digits ? k_digits[i] : k_rows[0][i], 0};
    txt_add(s);
    show_txt();
}

static void on_special(lv_event_t *e) {
    char t[48];
    const char *call = g_app.set.callsign[0] ? g_app.set.callsign : "N0CALL";
    switch (event_ud(e)) {
    case 0:   // 123
        C.digits = !C.digits;
        for (int i = 0; i < 10; i++) {
            char s[2] = {C.digits ? k_digits[i] : k_rows[0][i], 0};
            lv_label_set_text(C.row0[i], s);
        }
        break;
    case 1:
        snprintf(t, sizeof t, "CQ CQ DE %s %s K ", call, call);
        txt_add(t);
        break;
    case 2:
        txt_add("UR 599 599 ");
        break;
    case 3:
        txt_add("TU 73 ");
        break;
    case 4:
        txt_add(" ");
        break;
    case 5:   // SEND
        if (C.txt[0]) {
            if (tx_cw_send(C.txt) < 0)
                gk_toast("CW is sent in CW and CW-R.");
            else
                C.txt[0] = '\0';
        }
        break;
    default: {   // ESC
        char p[4];
        if (C.txt[0])
            C.txt[0] = '\0';
        else if (tx_cw_pending(p, sizeof p))
            tx_cw_abort();
        else
            gk_show(SCR_RX);
        break;
    }
    }
    show_txt();
}

// ---------------------------------------------------------------- the spectrum around the dial
static void draw_spectrum(void) {
    uint16_t *px = gk_pool;
    const uint16_t bg = RGB565(K_BG), grid = RGB565(K_FAINT);
    // the bins' levels [dB re full scale], and their floor
    float *db = C.zdb, *tmp = C.ztmp;
    for (int k = 0; k < ZN; k++)
        db[k] = 10.0f * log10f(C.pw[k] > 1e-20f ? C.pw[k] : 1e-20f);
    const float bin = RX_AUDIO_FS / (float)ZN;
    float lv[W];
    for (int x = 0; x < W; x++) {   // between two bins: their levels joined by a line
        float fb = (float)(x - W / 2) * HZ_PX / bin, fl = floorf(fb), a = fb - fl;
        int k0 = ((int)fl % ZN + ZN) % ZN, k1 = (k0 + 1) % ZN;
        lv[x] = db[k0] * (1.0f - a) + db[k1] * a;
        tmp[x] = lv[x];
    }
    int cnt = W;
    for (int i = 1; i < cnt; i++) {   // the floor: 30 % of the pixels are lower (insertion sort, 480 values)
        float v = tmp[i];
        int j = i - 1;
        while (j >= 0 && tmp[j] > v) {
            tmp[j + 1] = tmp[j];
            j--;
        }
        tmp[j + 1] = v;
    }
    float lo = tmp[W * 3 / 10] - 8.0f, hi = lo + 56.0f;
    int32_t plo, phi;
    rx_passband(gk_radio()->mode, &plo, &phi);
    int xp0 = W / 2 + (int)lroundf((float)plo / HZ_PX), xp1 = W / 2 + (int)lroundf((float)phi / HZ_PX);
    for (int x = 0; x < W; x++) {
        float v = (lv[x] - lo) / (hi - lo);
        v = v < 0.0f ? 0.0f : v > 1.0f ? 1.0f : v;
        int yt = SP_H - 1 - (int)lroundf(v * (float)(SP_H - 1));
        bool pass = x >= xp0 && x <= xp1, edge = x == xp0 || x == xp1;
        for (int y = 0; y < SP_H; y++) {
            uint16_t c = bg;
            if ((x % 80 == 0 && y % 4 == 0) || ((y == 11 || y == 23 || y == 35) && x % 4 == 0))
                c = grid;
            if (pass)
                c = wf_blend(K_AMBER, c, edge ? 110 : 34);
            if (y > yt)   // under the trace: amber, fading downwards
                c = wf_blend(K_AMBER, c, 150 - 125 * y / SP_H);
            if (y == yt)
                c = RGB565(K_AMBER);
            if (x == W / 2)
                c = RGB565(K_AMBER);
            px[y * W + x] = c;
        }
    }
    lv_obj_invalidate(C.cv);
}

static void spectrum(void) {
    uint32_t w = g_rx.zoom_w;
    if (w < ZN)
        return;
    for (int i = 0; i < ZN; i++) {
        float win = 0.5f - 0.5f * cosf(2.0f * 3.14159265f * (float)i / (float)ZN);
        cpx z = g_rx.zoom[(w - ZN + (uint32_t)i) & (RX_ZOOM_N - 1)];
        g_z[i].re = z.re * win;
        g_z[i].im = z.im * win;
    }
    fft(g_z, ZN_LOG2);
    for (int k = 0; k < ZN; k++) {
        float p = g_z[k].re * g_z[k].re + g_z[k].im * g_z[k].im;
        C.pw[k] = C.have ? C.pw[k] + 0.35f * (p - C.pw[k]) : p;
    }
    C.have = true;
    draw_spectrum();
}

// ---------------------------------------------------------------- the screen
static void key(int i) {
    (void)i;   // no soft keys: the keyboard has the bottom
}

static void build_keyboard(lv_obj_t *scr) {
    for (int r = 0; r < 3; r++) {
        for (int i = 0; i < 10; i++) {
            int x0 = (int)lroundf(2.0f + (float)i * 47.8f), y = 188 + r * 32;
            char ch = k_rows[r][i];
            lv_obj_t *b = r == 0 ? button(scr, x0, y, 46, 30, on_top, i) : button(scr, x0, y, 46, 30, on_char, ch);
            lv_obj_set_style_radius(b, 5, 0);
            lv_obj_t *l = label(b, &osw_font_sans_bold_13, COL(K_TEXT));
            if (ch == '\x08')
                lv_label_set_text(l, "\xe2\x8c\xab");
            else {
                char s[2] = {ch, 0};
                lv_label_set_text(l, s);
            }
            lv_obj_center(l);
            if (r == 0)
                C.row0[i] = l;
        }
    }
    static const struct {
        const char *t;
        int w;
        int style;   // 0 plain, 1 a text, 2 send
    } last[] = {{"123", 46, 0}, {"CQ", 46, 1}, {"599", 46, 1}, {"TU", 46, 1}, {"SPACE", 140, 0},
                {"SEND", 94, 2}, {"ESC", 46, 0}};
    int x = 2;
    for (int i = 0; i < 7; i++) {
        lv_obj_t *b = button(scr, x, 284, last[i].w, 30, on_special, i);
        lv_obj_set_style_radius(b, 5, 0);
        lv_color_t col = COL(K_TEXT);
        if (last[i].style == 1) {
            lv_obj_set_style_bg_color(b, COL(K_KEY_MACRO), 0);
            col = COL(K_AMBER);
        } else if (last[i].style == 2) {
            lv_obj_set_style_bg_color(b, COL(K_WARN_BG), 0);
            outline(b, COL(K_AMBER), 1);
            col = COL(K_WARN_TEXT);
        }
        lv_obj_t *l = label(b, &osw_font_sans_bold_11, col);
        lv_label_set_text(l, last[i].t);
        lv_obj_center(l);
        x += last[i].w + 2;
    }
}

static void build(lv_obj_t *scr) {
    memset(&C, 0, sizeof C);
    osw_radio *r = gk_radio();
    if (r->mode != MODE_CW && r->mode != MODE_CWR)
        radio_set_mode(r, MODE_CW);

    gk_status_build(scr, &C.st, false);
    pill(C.st.left, COL(K_GREEN), &C.rx_l);
    lv_label_set_text(C.rx_l, "RX");
    C.band = bar_text(C.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    pill(C.st.left, COL(K_AMBER), &C.mode_l);
    C.filt = bar_text(C.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    C.pitch = bar_text(C.st.left, &osw_font_sans_11, COL(K_DIM), 9);
    gk_freq_build(scr, &C.f, 54, false, false);
    gk_smeter_build(scr, 296, 474, 24);

    uint16_t *px = gk_pool;
    for (int i = 0; i < W * SP_H; i++)
        px[i] = RGB565(K_BG);
    C.cv = lv_canvas_create(scr);
    lv_canvas_set_buffer(C.cv, px, W, SP_H, LV_COLOR_FORMAT_RGB565);
    lv_obj_set_pos(C.cv, 0, SP_Y);
    al_init(&C.sp_info, scr, &osw_font_sans_8, COL(K_DIM), 6, SP_Y + 7, 'l', 'm', "");

    lv_obj_t *d = box(scr, 4, 112, W - 8, 55, COL(K_PANEL), 6);
    outline(d, COL(K_BORDER), 1);
    al_init(&C.dec_title, d, &osw_font_sans_bold_9, COL(K_DIM), 7, 8, 'l', 'm', "");
    C.dec = label(d, &osw_font_mono_12, COL(K_TEXT));
    lv_obj_set_pos(C.dec, 7, 19);
    C.cols = (W - 30) / lv_font_get_glyph_width(&osw_font_mono_12, 'M', 0);
    if (C.cols > DEC_COLS)
        C.cols = DEC_COLS;

    al_fixed(scr, &osw_font_sans_bold_10, COL(K_AMBER), 8, 177, 'l', 'm', "TX \xe2\x96\xb8");
    al_init(&C.tx_text, scr, &osw_font_mono_bold_12, COL(K_AMBER), 40, 177, 'l', 'm', "_");
    build_keyboard(scr);
}

// The decoder's text as a teleprinter writes it: the row being written under the one before, a new row every cols
// characters (so the text stands still while it grows).
static void show_decoded(void) {
    uint32_t w = rx_cw_count(), cols = (uint32_t)C.cols;
    uint32_t cur = w % cols, n = w >= cols ? cols + cur : cur;
    char t[2 * DEC_COLS + 1], s[2 * DEC_COLS + 2];
    rx_cw_text(t, (int)n + 1);
    uint32_t k = 0, first = n - cur;   // the full row before, then the row being written
    for (uint32_t i = 0; i < n; i++) {
        if (i == first && first > 0)
            s[k++] = '\n';
        s[k++] = t[i];
    }
    s[k] = '\0';
    set_text(C.dec, w ? s : "\xe2\x80\xa6");
}

static void update(void) {
    char t[64];
    osw_radio *r = gk_radio();
    int b = gk_band_now();
    gk_band_label(b, t, sizeof t);
    set_text(C.band, b >= 0 ? t : "");
    gk_upper(t, mode_name(r->mode), sizeof t);
    set_text(C.mode_l, t);
    gk_width_text(g_rx.width_hz[r->mode], t, sizeof t, false);
    set_text(C.filt, t);
    snprintf(t, sizeof t, "pitch %d Hz", g_rx.pitch_hz);
    set_text(C.pitch, t);
    gk_status_update(&C.st);
    gk_freq_update(&C.f, r);
    gk_smeter_update();
    char w[16];
    gk_width_text(g_rx.width_hz[r->mode], w, sizeof w, false);
    snprintf(t, sizeof t, "\xc2\xb1" "1.5 kHz  \xc2\xb7  CW filter %s  \xc2\xb7  AGC %s", w, rx_agc_name(g_rx.agc));
    al_set(&C.sp_info, t);
    float snr = rx_cw_snr_db();
    if (snr >= 8.0f)
        snprintf(t, sizeof t, "DECODER  \xc2\xb7  pitch %d Hz  \xc2\xb7  %.0f WPM  \xc2\xb7  SNR %.0f dB%s", g_rx.pitch_hz,
                 (double)rx_cw_wpm(), (double)snr, rx_cw_tone() ? "  \xe2\x97\x8f" : "");
    else
        snprintf(t, sizeof t, "DECODER  \xc2\xb7  pitch %d Hz  \xc2\xb7  no tone on the dial", g_rx.pitch_hz);
    al_set(&C.dec_title, t);
    show_decoded();
    show_txt();
    uint32_t now = lv_tick_get();
    if (now - C.t_fft >= 100u) {   // ten spectra a second
        C.t_fft = now;
        spectrum();
    }
}

static void status(out_t *o) {
    char f[sizeof C.f.big.text + sizeof C.f.small.text];
    snprintf(f, sizeof f, "%.63s%.63s", C.f.big.text, C.f.small.text);   // bounded: the state is in gk_state
    out_str(o, "frequency", f);
    out_str(o, "s_meter", gk_smeter_text());
    out_str(o, "to_send", C.txt);
    char d[DEC_COLS + 1];
    rx_cw_text(d, sizeof d);
    out_str(o, "decoded", d);
}

const gk_screen scr_cw = {"cw", build, update, key, status, NULL};
