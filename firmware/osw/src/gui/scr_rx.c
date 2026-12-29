// The receive screen (docs/ui/25w/receive.png): status line, the frequency with the tuning step underlined, the
// S-meter, spectrum and waterfall (wfall.c), six keys whose sheets slide in from below. Tap or drag in the spectrum
// or the waterfall to tune, tap a digit of the frequency to make it the tuning step.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "bands.h"
#include "gui_kit.h"
#include "mem.h"
#include "rx.h"
#include "wfall.h"

#define SPEC_Y 84

typedef struct {
    gk_status st;
    lv_obj_t *rx_l, *band, *mode_l, *filt, *agc, *nr, *nb;
    int tx_shown;   // the pill: 1 TX, 0 RX
    gk_freq f;
    gk_keys k;
    int drag_x0;
    uint32_t drag_f0;
    bool dragging;
} rx_screen;
GK_STATE(rx_screen, R);
#define R (*R_)

// ---------------------------------------------------------------- the sheets of the keys
// MODE
static int mode_count(void) {
    return MODE_COUNT;
}
static void mode_item(int i, char *buf, size_t n, bool *on) {
    gk_upper(buf, mode_name((osw_mode)i), n);
    *on = gk_radio()->mode == (osw_mode)i;
}
static void mode_pick(int i) {
    radio_set_mode(gk_radio(), (osw_mode)i);
}
const gk_sheet gk_mode_sheet = {"MODE", mode_count, mode_item, mode_pick, false, NULL, NULL, NULL};

// FILTER: the widths of the mode in use
static int filter_count(void) {
    int n;
    rx_filter_widths(gk_radio()->mode, &n);
    return n;
}
static void filter_item(int i, char *buf, size_t n, bool *on) {
    int k;
    const uint16_t *w = rx_filter_widths(gk_radio()->mode, &k);
    gk_width_text(w[i], buf, n, false);
    *on = g_rx.width_hz[gk_radio()->mode] == w[i];
}
static void filter_pick(int i) {
    int k;
    g_rx.width_hz[gk_radio()->mode] = rx_filter_widths(gk_radio()->mode, &k)[i];
}
static const gk_sheet k_filter = {"FILTER", filter_count, filter_item, filter_pick, false, NULL, NULL, NULL};

// DSP: toggles
static int dsp_count(void) {
    return 6;
}
static void dsp_item(int i, char *buf, size_t n, bool *on) {
    switch (i) {
    case 0:
        if (g_rx.nr)
            snprintf(buf, n, "NR %d", g_rx.nr);
        else
            snprintf(buf, n, "NR off");
        *on = g_rx.nr > 0;
        break;
    case 1:
        snprintf(buf, n, "NB");
        *on = g_rx.nb;
        break;
    case 2:
        snprintf(buf, n, "Notch");
        *on = g_rx.anf;
        break;
    case 3:
        snprintf(buf, n, "AGC %s", rx_agc_name(g_rx.agc));
        *on = g_rx.agc != AGC_OFF;
        break;
    case 5:
        snprintf(buf, n, "SAM");
        *on = g_rx.sam;
        break;
    default:
        if (g_rx.sql_dbm) {
            char s[12];
            rx_s_text((float)g_rx.sql_dbm, s, sizeof s);
            snprintf(buf, n, "SQL %s", s);
        } else {
            snprintf(buf, n, "SQL off");
        }
        *on = g_rx.sql_dbm != 0;
        break;
    }
}
static void dsp_pick(int i) {
    if (i == 0)
        g_rx.nr = (uint8_t)((g_rx.nr + 1) % 4);
    else if (i == 1)
        g_rx.nb = !g_rx.nb;
    else if (i == 2)
        g_rx.anf = !g_rx.anf;
    else if (i == 3)
        rx_agc_next();
    else if (i == 5)
        g_rx.sam = !g_rx.sam;
    else
        rx_sql_next();
}
static const gk_sheet k_dsp = {"DSP", dsp_count, dsp_item, dsp_pick, true,
                               "NR 1-3 take more noise away; the notch takes steady whistles (not in CW); SQL opens "
                               "the loudspeaker from that S-meter level; SAM: AM locked to its carrier, clean when "
                               "fading takes the carrier.",
                               NULL, NULL};

static void key(int i) {
    switch (i) {
    case 0:
        gk_sheet_toggle(&gk_band_sheet);
        break;
    case 1:
        gk_sheet_toggle(&gk_mode_sheet);
        break;
    case 2:
        gk_sheet_toggle(&k_filter);
        break;
    case 3:
        gk_sheet_toggle(&k_dsp);
        break;
    case 4:
        gk_sheet_close();
        gk_show(SCR_TX);
        break;
    default:
        gk_sheet_toggle(&gk_menu_sheet);
        break;
    }
}

// ---------------------------------------------------------------- tuning by touch
static void tune_to(int64_t f, int64_t round_hz) {
    osw_radio *r = gk_radio();
    if (g_app.locked || f <= 0)
        return;
    f = (f + round_hz / 2) / round_hz * round_hz;
    if (app_cb_knob())   // the CB channel under the finger
        f = cb_channel_hz(cb_nearest((uint32_t)f));
    radio_set_vfo(r, r->cur, (uint32_t)f);
}

static void on_spectrum(lv_event_t *e) {
    lv_event_code_t c = lv_event_get_code(e);
    if (c != LV_EVENT_PRESSED && c != LV_EVENT_PRESSING && c != LV_EVENT_CLICKED)
        return;
    lv_point_t p;
    lv_indev_get_point(lv_indev_active(), &p);
    osw_radio *r = gk_radio();
    if (c == LV_EVENT_PRESSED) {
        R.drag_x0 = p.x;
        R.drag_f0 = r->vfo[r->cur];
        R.dragging = false;
    } else if (c == LV_EVENT_PRESSING) {
        int dx = p.x - R.drag_x0;
        if (!R.dragging && (dx > 6 || dx < -6))
            R.dragging = true;
        if (R.dragging)   // the spectrum moves with the finger
            tune_to((int64_t)R.drag_f0 - (int64_t)lroundf((float)dx * wf_view_get()->hz_px), 10);
    } else if (c == LV_EVENT_CLICKED && !R.dragging) {
        tune_to((int64_t)r->vfo[r->cur] + wf_offset_hz(p.x), 100);
    }
}

static void touchable(lv_obj_t *o) {   // for its own events only: tools/stack_usage.py goes by them
    lv_obj_add_event_cb(o, on_spectrum, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(o, on_spectrum, LV_EVENT_PRESSING, NULL);
    lv_obj_add_event_cb(o, on_spectrum, LV_EVENT_CLICKED, NULL);
}

// ---------------------------------------------------------------- the screen
static void build(lv_obj_t *scr) {
    memset(&R, 0, sizeof R);
    R.tx_shown = -1;
    gk_status_build(scr, &R.st, false);
    pill(R.st.left, COL(K_GREEN), &R.rx_l);
    R.band = bar_text(R.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    pill(R.st.left, COL(K_CYAN), &R.mode_l);
    R.filt = bar_text(R.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    R.agc = bar_text(R.st.left, &osw_font_sans_11, COL(K_DIM), 9);
    R.nr = bar_text(R.st.left, &osw_font_sans_11, COL(K_DIM), 9);
    R.nb = bar_text(R.st.left, &osw_font_sans_11, COL(K_FAINT), 9);
    gk_freq_build(scr, &R.f, 64, true, true);
    gk_smeter_build(scr, 296, 474, 26);
    wf_create(scr, SPEC_Y);
    touchable(wf_spectrum_obj());
    touchable(wf_waterfall_obj());
    static const char *const names[NKEYS] = {"BAND", "MODE", "FILTER", "DSP", "TX", "MENU"};
    gk_keys_build(scr, &R.k, NKEYS, KEYS_Y, names);
}

static void step_text(uint32_t hz, char *buf, size_t n) {
    if (hz >= 1000 && hz % 1000 == 0)
        snprintf(buf, n, "%lu kHz", (unsigned long)(hz / 1000));
    else
        snprintf(buf, n, "%lu Hz", (unsigned long)hz);
}

static void update_status(void) {
    char t[32];
    osw_radio *r = gk_radio();
    gk_pill_tx(R.rx_l, &R.tx_shown);
    int b = gk_band_now();
    gk_band_label(b, t, sizeof t);
    set_text(R.band, b >= 0 ? t : "");
    gk_mode_text(r->mode, t, sizeof t);
    set_text(R.mode_l, t);
    gk_width_text(g_rx.width_hz[r->mode], t, sizeof t, true);
    set_text(R.filt, t);
    snprintf(t, sizeof t, "AGC %c", g_rx.agc == AGC_OFF ? '-' : rx_agc_name(g_rx.agc)[0] - 32);
    set_text(R.agc, g_rx.agc == AGC_OFF ? "AGC off" : t);
    set_color(R.agc, g_rx.agc == AGC_OFF ? COL(K_FAINT) : COL(K_DIM));
    snprintf(t, sizeof t, "NR %d", g_rx.nr);
    set_text(R.nr, g_rx.nr ? t : "NR");
    set_color(R.nr, g_rx.nr ? COL(K_DIM) : COL(K_FAINT));
    set_text(R.nb, "NB");
    set_color(R.nb, g_rx.nb ? COL(K_DIM) : COL(K_FAINT));
    gk_status_update(&R.st);
}

static void update_info(void) {
    osw_radio *r = gk_radio();
    char t[96], st[16], stp[24], rit[24];
    step_text(r->step_hz, st, sizeof st);
    if (app_cb_knob())
        snprintf(stp, sizeof stp, "knob: channels");
    else
        snprintf(stp, sizeof stp, "step %s", st);
    if (r->rit_on)
        snprintf(rit, sizeof rit, "RIT %+.2f", r->rit_hz / 1000.0);
    else
        snprintf(rit, sizeof rit, "RIT off");
    switch (g_app.knob) {   // the knob does something else than tuning: say so where the step is
    case KNOB_VOL:
        snprintf(t, sizeof t, "%s   \xc2\xb7   knob: volume %d%s", rit, g_rx.vol, g_rx.mute ? " (muted)" : "");
        break;
    case KNOB_FILTER:
        gk_width_text(g_rx.width_hz[r->mode], st, sizeof st, false);
        snprintf(t, sizeof t, "%s   \xc2\xb7   knob: filter %s", rit, st);
        break;
    case KNOB_RIT:
        snprintf(t, sizeof t, "knob: %s   \xc2\xb7   step %s", rit, st);
        break;
    default:
        if (r->mode == MODE_AM && g_rx.sam) {   // instead of the split: the synchronous detector
            float hz = rxd_sam_hz(&g_rx.dsp);
            if (rxd_sam_lock(&g_rx.dsp) > 0.5f)
                snprintf(t, sizeof t, "%s   \xc2\xb7   %s   \xc2\xb7   SAM locked %+.0f Hz", rit, stp, (double)hz);
            else
                snprintf(t, sizeof t, "%s   \xc2\xb7   %s   \xc2\xb7   SAM searching", rit, stp);
        } else {
            snprintf(t, sizeof t, "%s   \xc2\xb7   %s   \xc2\xb7   split %s", rit, stp, r->split ? "on" : "off");
        }
        break;
    }
    if (app_knob_ignored())
        snprintf(t, sizeof t, "the knob rests while the display is touched");
    scan_view v;
    scan_get(&v);
    if (v.kind != SCAN_OFF) {   // the scan instead: what it does
        char ch[32] = "";
        if (v.ch >= 0)
            snprintf(ch, sizeof ch, "channel %d   \xc2\xb7   ", v.ch + 1);
        snprintf(t, sizeof t, "SCAN %s   \xc2\xb7   %s%s", v.kind == SCAN_MEM ? "channels" : "band", ch,
                 v.hold ? "on a signal" : "the knob ends it");
    }
    al_set(&R.f.info, t);
}

static void update_keys(void) {
    char t[32];
    osw_radio *r = gk_radio();
    int b = gk_band_now();
    gk_band_label(b, t, sizeof t);
    gk_keys_value(&R.k, 0, t);
    gk_mode_text(r->mode, t, sizeof t);
    gk_keys_value(&R.k, 1, t);
    gk_width_text(g_rx.width_hz[r->mode], t, sizeof t, false);
    gk_keys_value(&R.k, 2, t);
    // what is on: two with dots between, more in short (the key is 76 px wide)
    const char *on[4];
    int n_on = 0;
    if (g_rx.nr)
        on[n_on++] = "NR";
    if (g_rx.nb)
        on[n_on++] = "NB";
    if (g_rx.anf)
        on[n_on++] = "notch";
    if (g_rx.sql_dbm && n_on < 4)
        on[n_on++] = "SQL";
    if (g_rx.sam && r->mode == MODE_AM && n_on < 4)
        on[n_on++] = "SAM";
    t[0] = '\0';
    for (int i = 0; i < n_on; i++) {
        if (i)
            strcat(t, n_on > 2 ? " " : " \xc2\xb7 ");
        strcat(t, n_on > 2 && on[i][0] == 'n' ? "NF" : on[i]);
    }
    gk_keys_value(&R.k, 3, t[0] ? t : "off");
    gk_keys_style(&R.k, 3, t[0] ? KEY_ON : KEY_PLAIN);
    const osw_band *ob = bands_get(b);
    if (gk_band_locked(b)) {
        gk_keys_value(&R.k, 4, "locked");
    } else if (ob && ob->tx_bank >= 0) {
        int k = (ob->flags & BAND_F_CB) ? OSW_BANK_COUNT : ob->tx_bank;
        char w[8];
        snprintf(t, sizeof t, "%s W", board_watts(w, sizeof w, g_app.set.max_pep_dw[k]));
        gk_keys_value(&R.k, 4, t);
    } else {
        gk_keys_value(&R.k, 4, "RX only");
    }
    gk_keys_value(&R.k, 5, "\xe2\x89\xa1");   // U+2261
}

static void update(void) {
    osw_radio *r = gk_radio();
    int32_t lo, hi;
    rx_passband(r->mode, &lo, &hi);
    wf_update(&g_rx.spec, g_rx.spec_lo_hz, g_rx.lines, g_rx.dbm_fs, radio_rx_hz(r), lo, hi, g_rx.spec.avg);
    update_status();
    gk_freq_update(&R.f, r);
    update_info();
    gk_smeter_update();
    update_keys();
}

static void status(out_t *o) {
    char f[sizeof R.f.big.text + sizeof R.f.small.text];
    snprintf(f, sizeof f, "%.63s%.63s", R.f.big.text, R.f.small.text);   // bounded: the state is in gk_state
    out_str(o, "pill", lv_label_get_text(R.rx_l));
    out_str(o, "frequency", f);
    out_str(o, "s_meter", gk_smeter_text());   // the power while the radio transmits
}

const gk_screen scr_rx = {"receive", build, update, key, status, NULL, NULL};
