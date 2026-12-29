// The self-test screen (docs/ui/25w/self-test.png): the checks the radio runs when it starts (the console's post), each
// with its reading, and the guided steps after assembly. REPEAT runs the checks again.
//
// The guided steps: the touch (CALIB.), then for the band of the dial the receiver's I/Q balance, the S-meter and the
// transmitter's self-calibration, all three through the coupler's tap into a dummy load (the console's cal iqtap,
// smtap and polar), and once the crystal against a standard-frequency station (cal freq). NEXT picks a step, START
// runs it (a step that transmits asks first; while one runs START stops it), and a good result is saved at once.
// Each per-band step shows the four bands, so that changing the band (MENU, Band) and START again calibrates them all.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "bands.h"
#include "gui_kit.h"
#include "hal.h"
#include "txcal.h"

#define LIST_Y 56
#define ROW_H 16
#define COL_W 236

static const struct {
    const char *check, *name;
} k_names[] = {
    {"si5351", "Si5351"},         {"tca9555", "I/O expander"},     {"board", "Board"},
    {"relays", "Relays"},         {"ads1115", "ADC"},              {"supply", "Supply"},
    {"venv_off", "Envelope off"}, {"pa_temp", "PA temperature"},   {"codec", "Codec"},
    {"touch_bridge", "Touch bridge"}, {"core1", "Core 1"},         {"flash_layout", "Flash"},
    {"chip_temp", "Chip temperature"},
};

enum { ST_TOUCH, ST_IQ, ST_SM, ST_POLAR, ST_XTAL, ST_N };

static const struct {
    const char *name, *routine;   // the routine of txcal_start, NULL: the touch's screen
    bool per_band, tx;
    float w;                      // its power as a share of the rated one, 0: the band's
} k_steps[ST_N] = {
    {"Display, touch, knob and buttons", NULL, false, false, 0.0f},
    {"Receiver: I/Q balance through the tap", "iqtap", true, true, TXCAL_W_IQTAP},
    {"S-meter through the tap", "smtap", true, true, TXCAL_W_SMTAP},
    {"Transmitter: the self-calibration", "polar", true, true, 0.0f},
    {"Crystal against a standard station", "freq", false, false, 0.0f},
};

static const struct {
    const char *name;
    uint32_t hz;
} k_stations[] = {
    {"WWV\n5 MHz", 5000000u},     {"WWV\n10 MHz", 10000000u}, {"WWV\n15 MHz", 15000000u},
    {"CHU\n7.85 MHz", 7850000u},  {"RWM\n9.996", 9996000u},   {"RWM\n14.996", 14996000u},
};
#define NSTATIONS ((int)(sizeof k_stations / sizeof k_stations[0]))
#define G_Y 187   // the guided steps' first row
#define G_H 14

typedef struct {
    gk_status st;
    gk_keys k;
    alabel count;
    lv_obj_t *bar;
    lv_obj_t *icon[APP_POST_MAX], *name[APP_POST_MAX];
    alabel val[APP_POST_MAX];
    int slots;   // the rows made for checks
    int shown;   // checks drawn: -1 none yet
    uint32_t runs;
    // the guided steps
    alabel g_mark[ST_N], g_name[ST_N], g_state[ST_N], g_band;
    lv_obj_t *hint;   // longer than an alabel holds
    int sel;          // the step chosen
    int running;      // the step whose routine runs, -1 none
    uint32_t freq_hz, t_freq;   // cal freq: the station, the dial set at t_freq (the synthesizer settles first)
    char note[200];   // the confirmation's text
    char last[100];   // the last step's result
} test_screen;
GK_STATE(test_screen, S);
#define S (*S_)

static const char *nice(const char *check) {
    for (unsigned i = 0; i < sizeof k_names / sizeof k_names[0]; i++)
        if (!strcmp(k_names[i].check, check))
            return k_names[i].name;
    return check;
}

static void show_checks(void) {
    const app_post_item *it;
    int n = app_post_items(&it), pass = 0, fail = 0, skip = 0;
    for (int i = 0; i < S.slots; i++) {
        bool on = i < n;
        show(S.icon[i], on);
        show(S.name[i], on);
        show(S.val[i].o, on);
        if (!on)
            continue;
        int r = it[i].result;
        pass += r > 0;
        fail += r == 0;
        skip += r < 0;
        lv_label_set_text(S.icon[i], r > 0 ? "\xe2\x9c\x93" : r == 0 ? "\xe2\x9c\x97" : "\xe2\x80\x93");
        set_color(S.icon[i], r > 0 ? COL(K_GREEN) : r == 0 ? COL(K_RED) : COL(K_FAINT));
        lv_label_set_text(S.name[i], nice(it[i].name));
        set_color(S.name[i], r < 0 ? COL(K_DIM) : COL(K_TEXT));
        bool todo = r < 0 && it[i].detail[0];   // skipped until somebody does what it says
        al_set(&S.val[i], r < 0 && !todo ? "not on this board" : it[i].detail);
        set_color(S.val[i].o, r > 0 ? COL(K_DIM) : r == 0 ? COL(K_RED) : todo ? COL(K_AMBER) : COL(K_FAINT));
    }
    char t[64];
    snprintf(t, sizeof t, "%d passed  \xc2\xb7  %d failed  \xc2\xb7  %d skipped", pass, fail, skip);
    al_set(&S.count, t);
    int done = pass + fail;
    lv_obj_set_width(S.bar, done ? (W - 20) * pass / done : 0);
    lv_obj_set_style_bg_color(S.bar, fail ? COL(K_AMBER) : COL(K_GREEN), 0);
    S.shown = n;
}

// ---------------------------------------------------------------- the guided steps
static int dial_bank(void) {
    const osw_band *b = bands_get(gk_band_now());
    return b && b->tx_bank >= 0 ? b->tx_bank : -1;
}

static bool step_done(int s, int bank) {
    const osw_cal *c = &g_app.cal;
    switch (s) {
    case ST_TOUCH:
        return c->touch_valid != 0;
    case ST_IQ:
        return (c->rx_cal[bank] & CAL_RX_IQ) != 0;
    case ST_SM:
        return (c->rx_cal[bank] & CAL_RX_SM) != 0;
    case ST_POLAR:
        return c->pd_valid[bank] != 0;
    default:
        return c->xtal_ppb != 0;
    }
}

static void run_step(int s, uint32_t hz) {
    const char *why = txcal_start(k_steps[s].routine, (double)hz);
    if (why) {
        snprintf(S.last, sizeof S.last, "%s: %s", k_steps[s].name, why);
        gk_toast(S.last);
        return;
    }
    S.running = s;
    S.last[0] = '\0';
}

static int confirm_count(void) {
    return 2;
}
static void confirm_item(int i, char *buf, size_t n, bool *on) {
    snprintf(buf, n, "%s", i ? "cancel" : "transmit");
    *on = false;
}
static void confirm_pick(int i) {
    if (!i)
        run_step(S.sel, 0);
}
static gk_sheet k_confirm = {"TRANSMIT", confirm_count, confirm_item, confirm_pick, false, NULL, NULL, NULL};

static int station_count(void) {
    return NSTATIONS;
}
static void station_item(int i, char *buf, size_t n, bool *on) {
    snprintf(buf, n, "%s", k_stations[i].name);
    *on = gk_radio()->vfo[gk_radio()->cur] == k_stations[i].hz;
}
static void station_pick(int i) {   // the dial on the station in AM; the routine once the synthesizer has it
    osw_radio *r = gk_radio();
    if (!radio_set_vfo(r, r->cur, k_stations[i].hz)) {
        gk_toast("The receiver does not tune there.");
        return;
    }
    radio_set_mode(r, MODE_AM);
    S.freq_hz = k_stations[i].hz;
    S.t_freq = hal_ms();
}
static const gk_sheet k_station = {"STATION", station_count, station_item, station_pick, false,
                                   "A station of standard frequency that you hear well: the radio tunes to it in AM, "
                                   "measures its carrier for some seconds and sets the crystal by it.",
                                   NULL, NULL};

static void start(void) {
    txcal_view v;
    txcal_get(&v);
    if (v.state == TXCAL_RUN) {
        txcal_stop();
        return;
    }
    int s = S.sel, b = dial_bank();
    if (s == ST_TOUCH) {
        gk_show(SCR_CAL);
        return;
    }
    if (s == ST_XTAL) {
        gk_sheet_open(&k_station);
        return;
    }
    if (b < 0) {
        gk_toast("Tune to a band that transmits first (MENU, Band).");
        return;
    }
    char bl[16];
    gk_band_label(gk_band_now(), bl, sizeof bl);
    float w = k_steps[s].w > 0.0f ? k_steps[s].w * board_rated_w() : (float)g_app.set.max_pep_dw[b] * 0.1f;
    snprintf(S.note, sizeof S.note,
             "Is a dummy load at the antenna jack, good for %.0f W? The step transmits on %s for a few seconds at "
             "%.1f W or less, and the receiver measures it through the coupler's tap.",
             (double)(w > 5.0f ? w : 5.0f), bl, (double)w);
    k_confirm.note = S.note;
    gk_sheet_open(&k_confirm);
}

static void guided_update(void) {
    txcal_view v;
    txcal_get(&v);
    if (S.freq_hz && v.state != TXCAL_RUN && hal_ms() - S.t_freq > 400u) {
        uint32_t f = S.freq_hz;
        S.freq_hz = 0;
        run_step(ST_XTAL, f);
    }
    if (S.running >= 0 && v.state != TXCAL_RUN) {   // the end of the screen's routine: keep a good result
        if (v.state == TXCAL_DONE) {
            const char *why = app_save_cal();
            snprintf(S.last, sizeof S.last, "%s%.80s", why ? "done, not saved: " : "done and saved", why ? why : "");
        } else {
            snprintf(S.last, sizeof S.last, "failed: %s", v.why);
        }
        gk_toast(S.last);
        S.running = -1;
    }
    int b = dial_bank();
    char t[112];
    for (int s = 0; s < ST_N; s++) {
        bool sel = s == S.sel;
        al_set(&S.g_mark[s], sel ? "\xe2\x96\xb8" : "");
        set_color(S.g_name[s].o, sel ? COL(K_TEXT) : COL(K_DIM));
        if (v.state == TXCAL_RUN && S.running == s) {
            snprintf(t, sizeof t, "%d %%  \xc2\xb7  %s", v.percent, v.step);
            al_set(&S.g_state[s], t);
            set_color(S.g_state[s].o, COL(K_AMBER));
        } else if (k_steps[s].per_band) {
            static const char *const bn[OSW_BANK_COUNT] = {"80", "40", "20", "10"};
            int n = 0;
            t[0] = '\0';
            for (int k = 0; k < OSW_BANK_COUNT; k++)
                n += snprintf(t + n, sizeof t - (size_t)n, "%s%s %s", k ? "  " : "", bn[k],
                              step_done(s, k) ? "\xe2\x9c\x93" : "\xe2\x80\x93");
            al_set(&S.g_state[s], t);
            set_color(S.g_state[s].o, b >= 0 && step_done(s, b) ? COL(K_GREEN) : COL(K_DIM));
        } else {
            al_set(&S.g_state[s], step_done(s, 0) ? "calibrated" : s == ST_TOUCH ? "START: the touch" : "START: a station");
            set_color(S.g_state[s].o, step_done(s, 0) ? COL(K_GREEN) : COL(K_DIM));
        }
    }
    char bl[16];
    gk_band_label(gk_band_now(), bl, sizeof bl);
    snprintf(t, sizeof t, b >= 0 ? "on %s, the band of the dial" : "the dial: %s, receive only", bl);
    al_set(&S.g_band, t);
    if (v.state == TXCAL_RUN && S.running >= 0)
        snprintf(t, sizeof t, "cal %s runs  \xc2\xb7  START stops it", v.name);
    else if (S.last[0])
        snprintf(t, sizeof t, "%.110s", S.last);
    else if (k_steps[S.sel].tx)
        snprintf(t, sizeof t, "START transmits into a dummy load  \xc2\xb7  NEXT picks a step");
    else
        snprintf(t, sizeof t, "START runs the step  \xc2\xb7  NEXT picks a step  \xc2\xb7  REPEAT the checks");
    set_text(S.hint, t);
    gk_keys_value(&S.k, 0, v.state == TXCAL_RUN ? "stop" : k_steps[S.sel].tx ? "TX" : "step");
    gk_keys_style(&S.k, 0, v.state == TXCAL_RUN || k_steps[S.sel].tx ? KEY_TX : KEY_ON);
}

static void key(int i) {
    switch (i) {
    case 0:
        start();
        break;
    case 1:
        S.sel = (S.sel + 1) % ST_N;
        S.last[0] = '\0';
        break;
    case 2:
        g_app.post_fail = app_post(NULL);
        S.runs++;
        show_checks();
        break;
    case 3:
        gk_toast("On the PC: the console's post gives the full report.");
        break;
    case 4:   // the touch's own screen
        gk_show(SCR_CAL);
        break;
    default:
        gk_show(SCR_RX);
        break;
    }
}

static void build(lv_obj_t *scr) {
    memset(&S, 0, sizeof S);
    S.shown = -1;
    gk_status_build(scr, &S.st, false);
    lv_obj_t *l;
    pill(S.st.left, COL(K_AMBER), &l);
    lv_label_set_text(l, "SERVICE");
    l = bar_text(S.st.left, &osw_font_sans_bold_11, COL(K_TEXT), 9);
    lv_label_set_text(l, "self-test");
    l = bar_text(S.st.left, &osw_font_sans_11, COL(K_DIM), 9);
    lv_label_set_text(l, "firmware " OSW_FW_VERSION);

    al_fixed(scr, &osw_font_sans_bold_14, COL(K_TEXT), 10, 34, 'l', 'm', "Self-test");
    al_init(&S.count, scr, &osw_font_sans_10, COL(K_DIM), W - 10, 34, 'r', 'm', "");
    box(scr, 10, 45, W - 20, 4, COL(K_PANEL2), 2);
    S.bar = box(scr, 10, 45, 0, 4, COL(K_GREEN), 2);

    for (int i = 0; i < APP_POST_MAX; i++) {   // two columns
        int x = 4 + (i % 2) * (COL_W + 4), y = LIST_Y + (i / 2) * ROW_H;
        if (y + ROW_H > 168)
            break;
        S.slots = i + 1;
        S.icon[i] = label(scr, &osw_font_sans_bold_12, COL(K_GREEN));
        lv_obj_set_pos(S.icon[i], x + 4, y);
        S.name[i] = label(scr, &osw_font_sans_11, COL(K_TEXT));
        lv_obj_set_pos(S.name[i], x + 20, y + 1);
        al_init(&S.val[i], scr, &osw_font_sans_10, COL(K_DIM), x + COL_W - 6, y + 8, 'r', 'm', "");
    }
    al_fixed(scr, &osw_font_sans_bold_10, COL(K_DIM), 10, 176, 'l', 'm', "After assembly, guided");
    al_init(&S.g_band, scr, &osw_font_sans_10, COL(K_DIM), W - 10, 176, 'r', 'm', "");
    box(scr, 10, 183, W - 20, 1, COL(K_PANEL2), 0);
    for (int s = 0; s < ST_N; s++) {
        int y = G_Y + s * G_H;
        al_init(&S.g_mark[s], scr, &osw_font_sans_bold_12, COL(K_CYAN), 14, y + 7, 'm', 'm', "");
        al_init(&S.g_name[s], scr, &osw_font_sans_11, COL(K_DIM), 26, y + 7, 'l', 'm', k_steps[s].name);
        al_init(&S.g_state[s], scr, &osw_font_sans_10, COL(K_DIM), W - 10, y + 7, 'r', 'm', "");
    }
    lv_obj_t *h = box(scr, 4, 259, W - 8, 12, COL(K_WARN_BG), 4);
    S.hint = label(h, &osw_font_sans_bold_9, COL(K_WARN_TEXT));
    lv_obj_center(S.hint);
    static const char *const names[NKEYS] = {"START", "NEXT", "REPEAT", "REPORT", "CALIB.", "BACK"};
    gk_keys_build(scr, &S.k, NKEYS, KEYS_Y, names);
    static const char *const vals[NKEYS] = {"step", "step", "checks", "\xe2\x86\x92 PC", "touch", ""};
    for (int i = 0; i < NKEYS; i++)
        gk_keys_value(&S.k, i, vals[i]);
    gk_keys_style(&S.k, 0, KEY_ON);
    S.running = -1;
    S.sel = g_app.cal.touch_valid ? ST_IQ : ST_TOUCH;
    guided_update();
}

static void update(void) {
    const app_post_item *it;
    int n = app_post_items(&it);
    if (n != S.shown)
        show_checks();
    guided_update();
    gk_status_update(&S.st);
}

static void status(out_t *o) {
    const app_post_item *it;
    int n = app_post_items(&it), fail = 0;
    for (int i = 0; i < n; i++)
        fail += it[i].result == 0;
    out_int(o, "checks", n);
    out_int(o, "failed", fail);
    out_uint(o, "runs", S.runs);
    out_str(o, "step", k_steps[S.sel].name);
    out_str(o, "step_state", S.g_state[S.sel].text);
    out_str(o, "last", S.last);
}

const gk_screen scr_test = {"selftest", build, update, key, status, NULL, NULL};
