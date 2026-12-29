// The transmitter, see tx.h.
// SPDX-License-Identifier: MIT
#include "tx.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "boards.h"
#include "coupler.h"
#include "hal.h"
#include "morse.h"
#include "rx.h"
#include "speech.h"
#include "txfollow.h"
#include "uac.h"
#include "util.h"
#include "vmem.h"
#include "wspr.h"

#define KEY_RING 128           // the key's history, a bit a millisecond: the RF follows it this much later at most
#define PTT_DEBOUNCE_MS 10
#define KEY_DEBOUNCE_MS 2
#define EVQ_N 16
#define METER_MS 300           // the meters' peaks
#define MIC_N 64               // the microphone's samples between the HAL and the chain
#define MIC_START 32           // the chain takes them once this many wait: 2 ms against the jitter of core 1
#define BUS_PARK_MS 50         // the PIO has sent its last frame by then
#define CHECKS_MS 100          // the fast checks' table follows the input voltage
#define TONE_AMP 0.95f         // a test tone: just below full scale, the limiter has nothing to do
#define TV_TAIL 470u           // samples of black after a picture, 30 ms: its last line leaves the chain before the fade
// WSPR at 15625 Hz: sample k is in symbol k * 12000 / (8192 * 15625) = k * 3 / 32000 (in 32 bits up to symbol 162)
#define WSPR_K_NUM 3u
#define WSPR_K_DEN 32000u
_Static_assert(WSPR_SYM_DEN * WSPR_K_DEN == WSPR_SYM_NUM * (uint32_t)TXD_FS * WSPR_K_NUM,
               "WSPR's symbols at the chain's sample rate");
#define TWO_PI 6.2831853f
_Static_assert(TXD_FS == 15625.0f, "FT8's and FT4's samples a millisecond (start_chain)");

typedef enum { BUS_CPU = 0, BUS_PIO, BUS_PARKING } bus_state;
typedef enum { TEST_NONE = 0, TEST_TONE, TEST_TWOTONE, TEST_CARRIER } test_kind;

typedef struct {   // what core 0 hands core 1 for the next transmission (under hal_lock)
    osw_mode mode;
    uint32_t f_hz;
    float pep_w;               // the band's power, or the console test's
    osw_bank bank;
    txd_si si;                 // PLL B at the carrier, as the Si5351 has it
    txd_config cfg;            // the chain's settings for the bench (si_lat, env_lead, interval, ...)
    uint8_t audio_set;         // settings tx_audio: 0 auto, 1 microphone, 2 the PC
    bool usb_open;             // the PC plays into the radio's sound card
    test_kind test;
    float test_hz;
    const uint8_t *wspr_sym;   // the beacon's symbols (tx_beacon_set), NULL for any other source
    float wspr_hz;             // the audio frequency of tone 0 above the dial
    tx_digi dig;               // FT8 and FT4 (tx_digi_set): tones NULL for any other source
    float dig_h[GFSK_H];       // ... its Gaussian filter's half step
    const uint16_t *tv_img;    // SSTV's picture (tx_sstv_set), NULL for any other source
    int8_t tv_id;
    tx_keyer keyer;
    int dit_ms, hang_ms;
    bool key_as_ptt;
    float mic_gain;
    float sidetone;            // 0..1 of the volume
    float fwd_gain, fwd_zero_v, ref_zero_v;
    bool hold;                 // no more towards the antenna than the power asked for (txg_match); not in the
                               // self-calibration and the analyser, which want V_ENV as the table has it
    bool pd;                   // the predistortion of the band's calibration (not while cal polar measures it) ...
    bool follow;               // ... and it follows the antenna (txfollow.h)
    // the voice modes
    bool vox;                  // speech at the microphone keys the transmitter ...
    float vox_db;              // ... above this level [dBFS of the microphone]
    bool anti_vox;             // ... and above the receiver's audio at the loudspeaker plus this [dB]
    float anti_vox_db;
    int vox_hang_ms;
    sp_eq eq;                  // the speech's equaliser
    int comp_db;               // ... and compressor (0: off)
} tx_plan;

typedef struct {
    uint32_t t;
    uint16_t code, a;
    int32_t b;
} tx_ev;

static struct {
    // ---- core 0
    bus_state bus;
    uint32_t t_bus;
    uint32_t t_pc, usb_got;    // the PTT watchdog
    test_kind test;            // the console's test transmission
    float test_hz, test_w;
    const uint8_t *bcn_sym;    // the beacon's next transmission (tx_beacon_set)
    float bcn_hz, bcn_w;
    tx_digi dig;               // FT8's or FT4's next transmission (tx_digi_set)
    float dig_h[GFSK_H];
    const uint16_t *tv_img;    // SSTV's (tx_sstv_set)
    int8_t tv_id;
    float tv_w;
    float tune_w;              // the analyser's tuning carrier (tx_tune_power), 0: the setting's
    txd_config cfg;            // the console's chain settings
    bool cfg_si_lat;           // tx cfg set si_lat: it overrides the band's calibration
    bool pd_off;               // the self-calibration measures the stage as it is
    bool cal_run;              // its transmission (tx_cal_start)
    bool park_forced;
    uint32_t park_forced_n;
    // ---- both, under hal_lock
    tx_plan plan;
    volatile bool clk2_ready;
    volatile bool busy;        // the Si5351's bus is not the CPU's
    tx_ev evq[EVQ_N];
    uint32_t evq_w, evq_r, evq_lost;
    tx_meter meter;
    txg_source fade_src;       // core 0 asks core 1 to fade out and release this source
    txg_source c1_req;         // core 1 asks core 0 to request this source (PTT, key)
    uint32_t t_pub;
    volatile float cal_lvl;    // the self-calibration: the carrier's level (1 otherwise) ...
    volatile int32_t cal_si_lat;   // ... and the Si5351's latency while it runs (-1 otherwise)
    // ---- core 1
    tx_plan p;                 // the plan of this transmission
    txd_t t;
    bool start_req, running, prefill, hw;
    txd_kind kind;
    tx_audio audio;
    txf_table tab[2];
    int tab_i;
    uint32_t t_tab;
    float ramp;                // the envelope's fade, 0..1
    bool fading, env_off;
    txg_state last;
    uint32_t t_start, t_on;
    txg_source src;
    // audio
    float mic[MIC_N];
    int mic_r, mic_w;
    bool mic_live;
    float hp_x, hp_y, last_u;
    float ph1, ph2;
    uint32_t mic_under, usb_under;
    // speech: VOX, the equaliser and the compressor
    sp_vox vox;
    sp_eq_state eq_s;
    sp_comp comp;
    bool proc;                 // this transmission's speech goes through them
    bool vox_asked;            // VOX asked once for this burst of speech (refused or not)
    volatile bool vmem_end;    // the voice memory is over: fade out (tx_tick)
    volatile uint32_t wspr_k;  // the beacon: samples since its start
    volatile bool wspr_end;    // ... all its symbols are out: fade out (tx_tick)
    volatile int32_t dig_k;    // FT8 and FT4: the message's sample now (negative: before symbol 0)
    uint32_t dig_sent;         // ... samples sent
    volatile bool dig_end;     // ... the message is out: fade out (tx_tick)
    sstv_tx tv;                // SSTV: the picture's tones
    volatile uint32_t tv_k;    // ... samples since its start, ...
    uint32_t tv_tail;          // ... since its last line
    volatile bool tv_end;      // ... it is out: fade out (tx_tick)
    bool ptt_after;            // the PTT was pressed during a voice memory: it transmits once that has faded
    bool speech;
    uint32_t t_speech;
    // keys
    bool ptt, ptt_raw;
    int ptt_cnt;
    bool tip, ring, tip_raw, ring_raw;
    int tip_cnt, ring_cnt;
    uint8_t key_hist[KEY_RING];
    bool key_now;              // the keyer's output, in real time (the sidetone)
    uint32_t t_key0, t_key_last;
    int key_delay;
    bool key_req;              // the key asked for this transmission
    int ks, kleft;             // the keyer: state (0 idle, 1 element, 2 gap), ms left
    bool kdah, mem_dit, mem_dah;
    float st_ph, st_env;       // the sidetone
    // CW from text: core 0 writes cq_w, core 1 reads and moves cq_r
    char cq[TX_CW_QUEUE];
    volatile uint32_t cq_w, cq_r;
    volatile bool cq_abort;
    const char *tk_code;       // the character being keyed: its elements, and the next of them
    int tk_i, tk_left;
    bool tk_on, tk_run;
    char tk_char;
    // meters
    float pk_fwd, pk_alc, pk_in;
    uint32_t t_meter;
    uint32_t trips;
} X;

static bool cw_mode(osw_mode m) {
    return m == MODE_CW || m == MODE_CWR;
}

static bool voice_mode(osw_mode m) {   // VOX, the equaliser and the compressor
    return m == MODE_USB || m == MODE_LSB || m == MODE_AM || m == MODE_FM;
}

// ---------------------------------------------------------------- events of core 1 for core 0
static void evq_push(uint32_t t, ev_code code, uint16_t a, int32_t b) {   // under hal_lock
    if (X.evq_w - X.evq_r >= EVQ_N) {
        X.evq_lost++;
        return;
    }
    X.evq[X.evq_w % EVQ_N] = (tx_ev){t, (uint16_t)code, a, b};
    X.evq_w++;
}

// ---------------------------------------------------------------- the plan (core 0)
static void tone_power(tx_plan *p, float w) {   // a tone at TONE_AMP gives w, or what the band allows
    w /= TONE_AMP * TONE_AMP;
    if (w > 0.0f && w < p->pep_w)
        p->pep_w = w;
}

static void make_plan(tx_plan *p) {
    const osw_settings *s = &g_app.set;
    memset(p, 0, sizeof *p);
    p->mode = g_app.radio.mode;
    p->f_hz = (uint32_t)lround(g_app.synth.tx.f_hz);
    const osw_band *b = bands_get(bands_find(g_app.radio.region, p->f_hz));
    p->bank = b && b->tx_bank >= 0 ? (osw_bank)b->tx_bank : OSW_BANK_NONE;
    bool cb = b && (b->flags & BAND_F_CB);
    p->pep_w = p->bank >= 0 ? s->max_pep_dw[cb ? OSW_BANK_COUNT : p->bank] * 0.1f : 0.0f;
    txd_si_from_plan(&p->si, g_app.synth.tx.ms, g_app.synth.tx.a, g_app.synth.tx.b, SI_C_MAX, g_app.synth.tx.xtal_hz);
    p->cfg = X.cfg;
    p->audio_set = s->tx_audio;
    uac_state us;
    uac_get(&us, hal_us());
    p->usb_open = us.tx_on;
    p->test = X.test;
    p->test_hz = X.test_hz;
    if (X.test != TEST_NONE && X.test_w > 0.0f && X.test_w < p->pep_w)
        p->pep_w = X.test_w;
    p->wspr_sym = X.bcn_sym;
    p->wspr_hz = X.bcn_hz;
    p->dig = X.dig;
    memcpy(p->dig_h, X.dig_h, sizeof p->dig_h);
    p->tv_img = X.tv_img;
    p->tv_id = X.tv_id;
    if (X.tune_w > 0.0f && X.tune_w < p->pep_w)
        p->pep_w = X.tune_w;
    if (X.bcn_sym)
        tone_power(p, X.bcn_w);   // the power that the beacon reports
    if (X.dig.tones)
        tone_power(p, X.dig.w);
    if (X.tv_img)
        tone_power(p, X.tv_w);
    p->keyer = s->keyer < TXK_COUNT ? (tx_keyer)s->keyer : TXK_STRAIGHT;
    int wpm = s->cw_wpm >= 5 && s->cw_wpm <= 50 ? s->cw_wpm : 20;
    p->dit_ms = 1200 / wpm;
    p->hang_ms = s->cw_hang_ms >= 50 && s->cw_hang_ms <= 3000 ? s->cw_hang_ms : TX_HANG_MS;
    p->key_as_ptt = s->key_as_ptt != 0;
    p->mic_gain = powf(10.0f, (s->mic_gain_db <= 40 ? s->mic_gain_db : 40) / 20.0f);
    p->sidetone = (s->sidetone <= 100 ? s->sidetone : 100) * 0.01f;
    if (p->bank >= 0) {
        p->fwd_gain = g_app.cal.fwd_gain[p->bank] > 0.05f ? g_app.cal.fwd_gain[p->bank] : 1.0f;
    } else {
        p->fwd_gain = 1.0f;
    }
    p->hold = !X.cal_run && !(X.tune_w > 0.0f);
    p->fwd_zero_v = g_app.cal.fwd_zero_v;
    p->ref_zero_v = g_app.cal.ref_zero_v;
    // the band's calibration of the polar transmitter: the Si5351's latency and the stage's characteristic
    if (p->bank >= 0) {
        int16_t sl = g_app.cal.si_lat[p->bank];
        if (!X.cfg_si_lat && sl > 0 && sl <= 1000)
            p->cfg.si_lat = sl;
        p->pd = !X.pd_off && g_app.cal.pd_valid[p->bank];
        p->follow = follow_ready(p->bank) && !X.pd_off;
    }
    p->vox = s->vox != 0;
    p->vox_db = -(float)(s->vox_db >= 5 && s->vox_db <= 60 ? s->vox_db : 30);
    p->anti_vox = s->anti_vox_db > 0;
    p->anti_vox_db = (float)(s->anti_vox_db <= 40 ? s->anti_vox_db : 40) - 40.0f;
    p->vox_hang_ms = s->vox_hang_ms >= 100 && s->vox_hang_ms <= 3000 ? s->vox_hang_ms : 700;
    sp_eq_design(&p->eq, s->eq_db, TXD_FS);
    p->comp_db = s->comp_db <= 20 ? s->comp_db : 20;
}

static void publish(void) {
    tx_plan p;
    make_plan(&p);
    hal_lock();
    X.plan = p;
    hal_unlock();
}

// ---------------------------------------------------------------- the chain (core 1)
static void chain_config(txd_config *c, const tx_plan *p, txg_source src) {
    *c = p->cfg;
    bool usb = !(p->mode == MODE_LSB || p->mode == MODE_CWR || p->mode == MODE_DIGL);
    if (src == TXSRC_TUNE || cw_mode(p->mode) || (src == TXSRC_TEST && p->test == TEST_CARRIER)) {
        c->kind = TXD_CARRIER;
        return;
    }
    if (src == TXSRC_TEST || p->mode == MODE_USB || p->mode == MODE_LSB) {   // test tones: SSB on the mode's side
        c->kind = TXD_SSB;
        c->lo_hz = usb ? 300.0f : -2700.0f;
        c->hi_hz = usb ? 2700.0f : -300.0f;
    } else if (p->mode == MODE_DIGU || p->mode == MODE_DIGL) {   // FT8 and friends: 200 to 3000 Hz of audio
        c->kind = TXD_SSB;
        c->lo_hz = usb ? 200.0f : -3000.0f;
        c->hi_hz = usb ? 3000.0f : -200.0f;
    } else if (p->mode == MODE_AM) {
        c->kind = TXD_AM;
        c->hi_hz = 3000.0f;
    } else {
        c->kind = TXD_FM;
        c->hi_hz = 3000.0f;
    }
}

static tx_audio pick_audio(const tx_plan *p, txg_source src) {
    if (src == TXSRC_TEST)
        return p->test == TEST_TWOTONE ? TXA_TWOTONE : TXA_TONE;
    if (src == TXSRC_VMEM)
        return TXA_VMEM;
    if (src == TXSRC_BEACON)
        return TXA_WSPR;
    if (src == TXSRC_DIGI)
        return TXA_DIGI;
    if (src == TXSRC_SSTV)
        return TXA_SSTV;
    bool dig = p->mode == MODE_DIGU || p->mode == MODE_DIGL;
    if (p->audio_set == 1)
        return TXA_MIC;
    if (p->audio_set == 2 || dig || (src == TXSRC_CAT && p->usb_open))
        return TXA_USB;
    return TXA_MIC;
}

static void build_checks(int i, float vin, cpl_trip_level level) {
    txf_build(&X.tab[i], level, X.p.bank, X.p.f_hz * 1e-6f, vin, X.p.fwd_gain, X.p.fwd_zero_v);
}

static void start_chain(void) {   // tx_work: the design of the filters takes a few hundred microseconds
    txd_config c;
    chain_config(&c, &X.p, X.src);
    X.kind = c.kind;
    X.audio = pick_audio(&X.p, X.src);
    txd_rings r = {hal_tx_pwm_ring(), HAL_TX_PWM_N - 1u, hal_tx_pio_ring(), HAL_TX_PIO_N - 1u};
    X.t.d_peak = 0.0f;
    txd_start(&X.t, &c, &X.p.si, &r);   // clears the key
    X.t.lvl = X.cal_lvl;                // before the first words, which are written ahead of TXS_ON
    X.t.key = X.src == TXSRC_TUNE || (X.src == TXSRC_TEST && X.p.test == TEST_CARRIER);
    follow_start(&X.t, X.p.bank, X.p.pd, X.p.follow);   // the band's predistortion
    X.mic_r = X.mic_w = 0;
    X.mic_live = false;
    X.proc = voice_mode(X.p.mode) && (X.audio == TXA_MIC || X.audio == TXA_USB || X.audio == TXA_VMEM);
    X.vmem_end = false;
    X.wspr_k = 0;
    X.wspr_end = false;
    int32_t late = X.p.dig.tones ? osw_clampi((int32_t)(hal_ms() - X.p.dig.t0_ms), -60000, 60000) : 0;
    X.dig_k = late * 15 + late * 5 / 8;   // TXD_FS: 15.625 samples a millisecond
    X.dig_sent = 0;
    X.dig_end = false;
    sstv_tx_init(&X.tv, X.p.tv_id, X.p.tv_img, (uint32_t)(1e9f / TXD_FS + 0.5f));
    X.tv_k = X.tv_tail = 0;
    X.tv_end = false;
    memset(&X.eq_s, 0, sizeof X.eq_s);
    sp_comp_init(&X.comp, X.p.comp_db);
    X.hp_x = X.hp_y = X.last_u = 0.0f;
    X.ph1 = X.ph2 = 0.0f;
    X.ramp = 0.0f;
    X.env_off = false;
    X.running = true;
    X.prefill = true;
    X.hw = false;
}

static void stop_chain(void) {
    if (!X.running)
        return;
    if (X.hw) {
        txd_finish(&X.t);
        hal_tx_written(X.t.n_out, X.t.pio_w);
        hal_tx_stop();
    }
    X.running = X.prefill = X.hw = false;
}

// The microphone's sample on its way to the chain (a voice memory's too): the DC out, its gain, the speech's
// equaliser and compressor.
static float voice_in(float x) {
    X.hp_y = 0.961f * (X.hp_y + x - X.hp_x);   // a highpass at 100 Hz (the passband begins at 300 Hz anyway)
    X.hp_x = x;
    float u = X.hp_y * X.p.mic_gain;
    X.last_u = X.proc ? sp_comp_run(&X.comp, sp_eq_run(&X.p.eq, &X.eq_s, u)) : u;
    return X.last_u;
}

static float mic_sample(void) {
    float buf[MIC_N];
    int room = MIC_N - 1 - ((X.mic_w - X.mic_r) & (MIC_N - 1));
    int n = room > 0 ? hal_tx_mic(buf, room) : 0;
    for (int i = 0; i < n; i++) {
        X.mic[X.mic_w] = buf[i];
        X.mic_w = (X.mic_w + 1) & (MIC_N - 1);
    }
    int have = (X.mic_w - X.mic_r) & (MIC_N - 1);
    if (!X.mic_live) {
        if (have < MIC_START)
            return 0.0f;
        X.mic_live = true;
    }
    if (!have) {
        X.mic_under++;
        return X.last_u;
    }
    float x = X.mic[X.mic_r];
    X.mic_r = (X.mic_r + 1) & (MIC_N - 1);
    sp_vox_feed(&X.vox, x);
    return voice_in(x);
}

static float next_audio(void) {
    switch (X.audio) {
    case TXA_MIC:
        return mic_sample();
    case TXA_USB: {
        float v;
        if (uac_tx_take(&v)) {   // a headset at the PC speaks in a voice mode: the same processing
            X.last_u = X.proc ? sp_comp_run(&X.comp, sp_eq_run(&X.p.eq, &X.eq_s, v)) : v;
            return X.last_u;
        }
        X.usb_under++;
        return X.last_u;
    }
    case TXA_VMEM: {
        bool end;
        float x = vmem_next(&end);
        if (end)
            X.vmem_end = true;
        return voice_in(x);
    }
    case TXA_TONE: {
        X.ph1 += TWO_PI * X.p.test_hz / TXD_FS;
        if (X.ph1 > TWO_PI)
            X.ph1 -= TWO_PI;
        return TONE_AMP * sinf(X.ph1);
    }
    case TXA_WSPR: {   // 4-FSK with a continuous phase, 1.4648 Hz a step
        if (!X.p.wspr_sym) {
            X.wspr_end = true;
            return 0.0f;
        }
        uint32_t i = X.wspr_k * WSPR_K_NUM / WSPR_K_DEN;
        X.wspr_k++;
        if (i >= WSPR_SYMBOLS) {   // all out: the last tone while it fades
            X.wspr_end = true;
            i = WSPR_SYMBOLS - 1;
        }
        X.ph1 += TWO_PI * (X.p.wspr_hz + (float)X.p.wspr_sym[i] * WSPR_TONE_HZ) / TXD_FS;
        if (X.ph1 > TWO_PI)
            X.ph1 -= TWO_PI;
        return TONE_AMP * sinf(X.ph1);
    }
    case TXA_DIGI: {   // FT8 and FT4: GFSK, continuous in phase
        const tx_digi *d = &X.p.dig;
        int32_t k = X.dig_k++;
        uint32_t len = d->tones ? (uint32_t)d->n * d->sps : 0u;
        if (k >= 0 && (uint32_t)k >= len) {   // the message is out
            X.dig_end = true;
            return 0.0f;
        }
        if (k < 0)   // before its symbol 0
            return 0.0f;
        float tone = gfsk_tone(X.p.dig_h, d->tones, d->n, d->sps, (uint32_t)k);
        X.ph1 += TWO_PI * (d->tone0_hz + tone * d->step_hz) / TXD_FS;
        if (X.ph1 > TWO_PI)
            X.ph1 -= TWO_PI;
        return TONE_AMP * gfsk_ramp(X.dig_sent++, len - 1u - (uint32_t)k, d->ramp ? d->ramp : d->sps / 8u) *
               sinf(X.ph1);
    }
    case TXA_SSTV: {   // the picture's tones, continuous in phase
        float hz = sstv_tx_hz(&X.tv);
        X.tv_k++;
        if (X.tv.end) {
            if (hz <= 0.0f)
                hz = SSTV_BLACK;
            if (++X.tv_tail > TV_TAIL)
                X.tv_end = true;
        }
        X.ph1 += TWO_PI * hz / TXD_FS;
        if (X.ph1 > TWO_PI)
            X.ph1 -= TWO_PI;
        return TONE_AMP * sinf(X.ph1);
    }
    case TXA_TWOTONE: {   // 700 and 1900 Hz, each at half: the PEP of the band
        X.ph1 += TWO_PI * 700.0f / TXD_FS;
        X.ph2 += TWO_PI * 1900.0f / TXD_FS;
        if (X.ph1 > TWO_PI)
            X.ph1 -= TWO_PI;
        if (X.ph2 > TWO_PI)
            X.ph2 -= TWO_PI;
        return 0.5f * TONE_AMP * (sinf(X.ph1) + sinf(X.ph2));
    }
    default:
        return 0.0f;
    }
}

// SSB at its full level, neither rising nor fading: the calibration may learn from it (txfollow.h).
static bool steady(void) {
    return X.p.follow && X.kind == TXD_SSB && X.t.cfg.project && X.hw && X.last == TXS_ON && X.ramp >= 1.0f &&
           !X.fading && !X.env_off && X.t.d_rated > 1e-4f && X.t.d_peak > 0.02f * X.t.d_rated;
}

bool tx_work(void) {
    if (X.start_req) {
        X.start_req = false;
        start_chain();
        return true;
    }
    if (!X.running)
        return false;
    uint32_t taken = X.hw ? hal_tx_pwm_taken() : 0u, ptaken = X.hw ? hal_tx_pio_taken() : 0u;
    int n = 0;
    while (n < 8 && X.t.n_out - taken < TX_LEAD &&
           X.t.pio_w - ptaken + 2u * SIPIO_WORDS <= HAL_TX_PIO_N - 2u * SIPIO_WORDS) {
        txd_push(&X.t, next_audio());
        n++;
    }
    if (n) {
        hal_tx_written(X.t.n_out, X.t.pio_w);
        follow_send(&X.t, steady());
    }
    if (X.prefill && X.t.n_out >= TX_LEAD) {
        X.prefill = false;
        X.hw = true;
        hal_tx_start(&X.tab[X.tab_i], X.kind == TXD_SSB || X.kind == TXD_FM, X.t.cfg.env_lead);
    }
    return n > 0;
}

// ---------------------------------------------------------------- the keys (core 1, each millisecond)
static bool debounce(bool raw, bool *state, int *cnt, int ms) {
    if (raw == *state) {
        *cnt = 0;
    } else if (++*cnt >= ms) {
        *state = raw;
        *cnt = 0;
    }
    return *state;
}

// The keyer: straight, or iambic A or B (dit on the tip, dah on the ring). Returns the key, one millisecond on.
static bool keyer_ms(tx_keyer mode, bool dit, bool dah, int dit_ms) {
    if (mode == TXK_STRAIGHT)
        return dit;
    switch (X.ks) {
    case 0:   // idle
        if (dit || dah) {
            X.kdah = !dit;
            X.ks = 1;
            X.kleft = X.kdah ? 3 * dit_ms : dit_ms;
            X.mem_dit = X.mem_dah = false;
        }
        break;
    case 1:   // an element
        if (X.kdah ? dit : dah) {   // the other paddle: remembered (B keeps it even when let go)
            if (X.kdah)
                X.mem_dit = true;
            else
                X.mem_dah = true;
        }
        if (--X.kleft <= 0) {
            X.ks = 2;
            X.kleft = dit_ms;
            if (mode == TXK_IAMBIC_A) {   // A: only what is still held at the end of the element
                X.mem_dit = X.kdah && dit;
                X.mem_dah = !X.kdah && dah;
            }
        }
        break;
    default:   // the gap of one dit
        if (X.kdah ? dit : dah) {
            if (X.kdah)
                X.mem_dit = true;
            else
                X.mem_dah = true;
        }
        if (--X.kleft <= 0) {
            bool other = X.kdah ? X.mem_dit : X.mem_dah, same = X.kdah ? dah : dit;
            if (other || same) {
                X.kdah = other ? !X.kdah : X.kdah;
                X.ks = 1;
                X.kleft = X.kdah ? 3 * dit_ms : dit_ms;
                X.mem_dit = X.mem_dah = false;
            } else {
                X.ks = 0;
            }
        }
        break;
    }
    return X.ks == 1;
}

// ---------------------------------------------------------------- CW from text
static char cw_upper(char c) {
    return c >= 'a' && c <= 'z' ? (char)(c - 'a' + 'A') : c;
}

static bool cw_valid(char c) {   // keyed, or a control of the text
    return c == '<' || c == '>' || morse_code(c);
}

static void text_reset(void) {   // core 1
    X.cq_r = X.cq_w;
    X.tk_code = NULL;
    X.tk_i = X.tk_left = 0;
    X.tk_on = X.tk_run = false;
    X.tk_char = 0;
}

static bool text_busy(void) {
    return X.tk_code || X.tk_left > 0 || X.cq_r != X.cq_w;
}

// One millisecond of the text: elements of one and three dits, a dit between them, three between letters (one
// inside <..>), seven between words.
static bool text_keyer(int dit_ms) {
    if (X.tk_left > 0) {
        X.tk_left--;
        return X.tk_on;
    }
    if (X.tk_on) {   // an element ended
        X.tk_on = false;
        X.tk_left = (!X.tk_code[X.tk_i] && !X.tk_run ? 3 : 1) * dit_ms - 1;
        return false;
    }
    while (!X.tk_code || !X.tk_code[X.tk_i]) {   // the next character
        X.tk_code = NULL;
        X.tk_char = 0;
        if (X.cq_r == X.cq_w)
            return false;
        char c = X.cq[X.cq_r % TX_CW_QUEUE];
        X.cq_r++;
        if (c == '<') {
            X.tk_run = true;
        } else if (c == '>') {   // the rest of the gap after a letter
            X.tk_run = false;
            X.tk_left = 2 * dit_ms - 1;
            return false;
        } else if (c == ' ') {   // the rest of the gap of a word
            X.tk_left = 4 * dit_ms - 1;
            return false;
        } else if (morse_code(c) && morse_code(c)[0]) {
            X.tk_code = morse_code(c);
            X.tk_i = 0;
            X.tk_char = c;
        }
    }
    X.tk_on = true;
    X.tk_left = (X.tk_code[X.tk_i++] == '-' ? 3 : 1) * dit_ms - 1;
    return true;
}

static int cw_put(const char *s, uint32_t *w) {   // core 0: into the queue, not yet visible to core 1
    int n = 0;
    for (; *s; s++) {
        char c = cw_upper(*s);
        if (!cw_valid(c))
            continue;
        if (*w - X.cq_r >= TX_CW_QUEUE - 1u)
            break;
        X.cq[*w % TX_CW_QUEUE] = c;
        (*w)++;
        n++;
    }
    return n;
}

int tx_cw_send(const char *text) {
    if (!cw_mode(g_app.radio.mode))
        return -1;
    const char *call = g_app.set.callsign[0] ? g_app.set.callsign : "N0CALL";
    uint32_t w = X.cq_w;
    int n = 0;
    char part[2] = {0, 0};
    for (const char *s = text; *s; s++) {
        if (*s == '#') {
            n += cw_put(call, &w);
        } else {
            part[0] = *s;
            n += cw_put(part, &w);
        }
    }
    __atomic_thread_fence(__ATOMIC_RELEASE);   // the characters before the index that shows them
    X.cq_w = w;
    return n;
}

int tx_cw_mem(int i) {
    if (i < 0 || i >= TX_CW_MEMS)
        return 0;
    char m[sizeof g_app.set.cw_mem[0] + 1];
    memcpy(m, g_app.set.cw_mem[i], sizeof g_app.set.cw_mem[0]);
    m[sizeof g_app.set.cw_mem[0]] = '\0';
    int n = tx_cw_send(m);
    return n > 0 ? tx_cw_send(" ") + n : n;   // a word's gap after it
}

void tx_cw_abort(void) {
    X.cq_abort = true;
}

int tx_cw_pending(char *buf, size_t n) {
    if (!n)
        return 0;
    size_t k = 0;
    char c = X.tk_char;
    if (c && k + 1 < n)
        buf[k++] = c;
    for (uint32_t r = X.cq_r, w = X.cq_w; r != w && k + 1 < n; r++)
        buf[k++] = X.cq[r % TX_CW_QUEUE];
    buf[k] = '\0';
    return (int)k;
}

// The jacks, each millisecond. Core 0 makes the requests (app_tx_request: the synthesizer and the plan agree, and
// the log); the release of the PTT fades out here.
static void jacks(txg *g, uint32_t now) {
    const tx_plan *p = &X.plan;
    bool cw = cw_mode(p->mode);
    bool tip = debounce(hal_key(0), &X.tip, &X.tip_cnt, KEY_DEBOUNCE_MS);
    bool ring = debounce(hal_key(1), &X.ring, &X.ring_cnt, KEY_DEBOUNCE_MS);
    bool ptt_raw = hal_ptt() || (!cw && p->key_as_ptt && tip);
    bool was = X.ptt;
    bool ptt = debounce(ptt_raw, &X.ptt, &X.ptt_cnt, PTT_DEBOUNCE_MS);
    if (X.ptt_after && g->state == TXS_RX) {
        X.ptt_after = false;
        if (ptt)
            X.c1_req = TXSRC_PTT;
    }
    bool by_itself = g->src == TXSRC_VMEM || g->src == TXSRC_BEACON || g->src == TXSRC_DIGI || g->src == TXSRC_SSTV;
    if (ptt && !was && by_itself && g->state != TXS_RX) {   // the operator takes over
        X.fade_src = g->src;
        X.ptt_after = true;
    } else if (ptt && !was) {
        X.c1_req = TXSRC_PTT;
    } else if (!ptt && was) {
        if (X.c1_req == TXSRC_PTT)
            X.c1_req = TXSRC_NONE;
        if (g->src == TXSRC_PTT)
            X.fade_src = TXSRC_PTT;
    }

    // CW: the key in real time for the sidetone, and its history for the RF; the text when the paddles rest
    bool k = cw ? keyer_ms(p->keyer, tip, ring, p->dit_ms) : false;
    if (!cw)
        X.ks = 0;
    if (X.cq_abort || !cw || ((tip || ring) && text_busy())) {
        X.cq_abort = false;
        text_reset();
    }
    if (cw && !k && X.ks == 0)
        k = text_keyer(p->dit_ms);
    X.key_now = k;
    X.key_hist[now % KEY_RING] = k;
    if (k && g->state == TXS_RX && !X.key_req) {   // the first element: the RF follows once the relays are in
        X.key_req = true;
        X.t_key0 = now;
        X.c1_req = TXSRC_KEY;
    }
    if (!k && g->state == TXS_RX && X.c1_req != TXSRC_KEY)
        X.key_req = false;
}

// VOX, each millisecond: speech at the microphone asks core 0 for the transmitter (once a burst of speech, so a
// refusal is not asked again each millisecond), and vox_hang of silence ends it. While receiving VOX takes the
// microphone itself; while transmitting the chain does (mic_sample), unless it speaks from the PC. The receiver's
// audio at the loudspeaker raises the level that keys (anti-VOX): the microphone hears the loudspeaker too.
static void vox(txg *g, uint32_t now) {
    const tx_plan *p = &X.plan;
    if (!X.running || X.audio != TXA_MIC) {
        float buf[24];
        int n;
        while ((n = X.running ? hal_tx_mic(buf, 24) : hal_rx_mic(buf, 24)) > 0)
            for (int i = 0; i < n; i++) {
                sp_vox_feed(&X.vox, buf[i]);
                if (!X.running)
                    vmem_rec_feed(buf[i]);
            }
    }
    bool on = p->vox && voice_mode(p->mode) && !vmem_recording();
    float thr = p->vox_db;
    if (on && p->anti_vox && g->state == TXS_RX) {
        float av = rx_af_db() + p->anti_vox_db;
        thr = av > thr ? av : thr;
    }
    X.speech = on && sp_vox_db(&X.vox) > thr;
    if (X.speech)
        X.t_speech = now;
    int32_t quiet = (int32_t)(now - X.t_speech);
    if (X.speech && g->state == TXS_RX && !X.vox_asked && X.c1_req == TXSRC_NONE) {
        X.vox_asked = true;
        X.c1_req = TXSRC_VOX;
    }
    if (X.vox_asked && g->state == TXS_RX && quiet > p->vox_hang_ms)
        X.vox_asked = false;
    if (g->src == TXSRC_VOX && g->state != TXS_RX && X.fade_src == TXSRC_NONE && (!on || quiet > p->vox_hang_ms))
        X.fade_src = TXSRC_VOX;
}

// The chain's key: the history, as much later as the transmitter took to come on.
static bool chain_key(const txg *g, uint32_t now) {
    if (g->state != TXS_ON)
        return false;
    int d = X.key_delay > 0 ? X.key_delay : 1;
    return X.key_hist[(now - (uint32_t)d) % KEY_RING] != 0;
}

// ---------------------------------------------------------------- following the protection (core 1)
void tx_feed(txg *g) {
    if (!X.hw)
        return;
    float fwd, ref, d2, exp;
    if (hal_tx_match(&fwd, &exp))   // before a trip ends the transmission: it counts for the next one
        txg_match(g, fwd - X.p.fwd_zero_v, exp - X.p.fwd_zero_v);
    uint32_t why = hal_tx_tripped();
    if (why) {
        X.trips++;
        X.env_off = true;
        txg_reason r = (why & HAL_TRIP_SWR) ? TXR_SWR : (why & HAL_TRIP_FWD) ? TXR_FWD_LOW : TXR_DSP_LATE;
        evq_push(g->now, EV_TRIP, (uint16_t)r, (int32_t)(sqrtf(g->venv_ms) * 1000.0f));
        txg_trip(g, r);
    }
    if (hal_tx_rf(&fwd, &ref, &d2)) {
        fwd -= X.p.fwd_zero_v;
        ref -= X.p.ref_zero_v;
        fwd = fwd > 0.0f ? fwd : 0.0f;
        ref = ref > 0.0f ? ref : 0.0f;
        float vin = g->meas.vin > 1.0f ? g->meas.vin : 0.0f;
        txg_rf(g, fwd, ref, d2 * vin * vin);
        tx_meter *m = &X.meter;
        m->fwd_w = coupler_power_w(fwd) * X.p.fwd_gain;
        m->ref_w = coupler_power_w(ref) * X.p.fwd_gain;
        m->swr = coupler_swr_typ(fwd, ref);
        m->venv_v = sqrtf(d2) * vin;
        X.pk_fwd = m->fwd_w > X.pk_fwd ? m->fwd_w : X.pk_fwd;
    }
}

static void meters(uint32_t now) {
    tx_meter *m = &X.meter;
    m->running = X.hw;
    m->kind = X.kind;
    m->d_peak = X.t.d_peak;
    m->frames = X.t.frames;
    m->late = X.t.late;
    m->clamps = X.t.clamps;
    m->trips = X.trips;
    m->mic_dbfs = sp_vox_db(&X.vox);
    m->comp_db = X.running && X.proc ? sp_comp_db(&X.comp) : 0.0f;
    m->vox = X.speech;
    if (now - X.t_meter >= METER_MS) {
        X.t_meter = now;
        m->pep_w = X.pk_fwd;
        m->alc_db = X.running && X.t.alc_gmin < 1.0f ? -20.0f * log10f(X.t.alc_gmin) : 0.0f;
        m->audio_dbfs = X.running && X.t.pk_in > 1e-6f ? 20.0f * log10f(X.t.pk_in) : -120.0f;
        X.pk_fwd = 0.0f;
        X.t.alc_gmin = 1.0f;
        X.t.pk_in = 0.0f;
    }
}

void tx_tick(txg *g, uint32_t now) {
    txg_state st = g->state;
    jacks(g, now);
    vox(g, now);
    if (st != X.last && X.last == TXS_RX)
        X.vmem_end = X.wspr_end = X.dig_end = X.tv_end = false;   // the end of the one before is not this one's
    if (X.vmem_end && X.running && g->src == TXSRC_VMEM && st != TXS_RX && X.fade_src == TXSRC_NONE)
        X.fade_src = TXSRC_VMEM;   // the voice memory is over
    if (X.wspr_end && X.running && g->src == TXSRC_BEACON && st != TXS_RX && X.fade_src == TXSRC_NONE)
        X.fade_src = TXSRC_BEACON;   // the beacon's message is out
    if (X.dig_end && X.running && g->src == TXSRC_DIGI && st != TXS_RX && X.fade_src == TXSRC_NONE)
        X.fade_src = TXSRC_DIGI;     // FT8's or FT4's message is out
    if (X.tv_end && X.running && g->src == TXSRC_SSTV && st != TXS_RX && X.fade_src == TXSRC_NONE)
        X.fade_src = TXSRC_SSTV;     // the picture is out

    // the start and the end of a transmission, for core 0's log
    if (st != X.last) {
        if (X.last == TXS_RX) {   // RX -> RELAYS: this transmission's plan
            X.p = X.plan;
            X.src = g->src;
            txg_hold(g, X.p.hold);
            X.t_start = now;
            X.meter.starts++;
            X.key_delay = 0;
            X.fading = false;
            X.fade_src = TXSRC_NONE;
            evq_push(now, EV_TX_START, (uint16_t)g->src, (int32_t)(g->f_hz / 100u));
        }
        if (st == TXS_ON) {
            X.t_on = now;
            if (X.src == TXSRC_KEY && X.key_req)   // the key started it: the RF follows the key this much later
                X.key_delay = osw_clampi((int32_t)(now - X.t_key0) + 1, 1, KEY_RING - 8);
        }
        if (st == TXS_RX)
            evq_push(now, EV_TX_END, (uint16_t)g->last, (int32_t)(now - X.t_start));
        X.last = st;
    }

    hal_tx_drive(g->out.drive);
    switch (st) {
    case TXS_RX:
    case TXS_RELAYS:
        if (X.running)
            stop_chain();
        X.start_req = false;
        if (st == TXS_RX)
            hal_tx_safe();
        X.t.d_peak = 0.0f;
        break;
    case TXS_DRIVE:
        if (!X.running && !X.start_req) {
            X.tab_i = 0;
            build_checks(0, g->meas.vin, g->out.trip_level);
            X.t_tab = now;
            X.start_req = true;
        }
        X.t.d_peak = 0.0f;
        break;
    case TXS_ON: {
        // a release asked by core 0 (or the PTT let go): fade out over 5 ms, then release
        if (X.fade_src != TXSRC_NONE && X.fade_src == g->src && !X.fading) {
            X.fading = true;
            X.fade_src = TXSRC_NONE;
        }
        if (X.hw && !X.env_off) {
            X.ramp += (X.fading ? -1.0f : 1.0f) / (float)TX_FADE_MS;
            X.ramp = osw_clampf(X.ramp, 0.0f, 1.0f);
        }
        float vin = g->meas.vin;
        float d = g->out.env && vin > 1.0f ? g->out.env_peak_v / vin : 0.0f;
        d = osw_clampf(d, 0.0f, (float)TXD_Q_MAX / (float)TXD_STEPS);
        float s = 0.5f - 0.5f * cosf(3.14159265f * X.ramp);   // a raised cosine
        X.t.d_rated = X.p.bank >= 0 && vin > 1.0f ? paheat_venv_rated(X.p.bank, X.p.f_hz * 1e-6f) / vin : 0.0f;
        X.t.d_peak = X.env_off ? 0.0f : d * s;
        X.t.lvl = X.cal_lvl;   // the self-calibration's steps
        if (X.cal_si_lat >= 0)
            X.t.cfg.si_lat = (int)X.cal_si_lat;
        if (X.fading && X.ramp <= 0.0f) {
            X.fading = false;
            txg_release(g, g->src);
        }
        if (X.fading && !X.hw)   // nothing to fade yet
            txg_release(g, g->src);
        // CW: the key's history, later by the time the transmitter took (PTT and CAT in CW hold it on)
        bool keyed = X.src == TXSRC_KEY || (cw_mode(X.p.mode) && (X.src == TXSRC_PTT || X.src == TXSRC_CAT));
        if (X.kind == TXD_CARRIER && keyed) {
            bool k = chain_key(g, now);
            X.t.key = k;
            if (k || X.t_key_last == 0)
                X.t_key_last = now;
            if (X.src == TXSRC_KEY && (int32_t)(now - X.t_key_last) > X.p.hang_ms) {
                txg_release(g, TXSRC_KEY);
                X.t_key_last = 0;
            }
        }
        // the fast checks follow the input voltage
        if (X.hw && now - X.t_tab >= CHECKS_MS && vin > 1.0f) {
            int i = X.tab_i ^ 1;
            build_checks(i, vin, g->out.trip_level);
            hal_tx_set_checks(&X.tab[i]);
            X.tab_i = i;
            X.t_tab = now;
        }
        break;
    }
    case TXS_RAMPDOWN:
    case TXS_STUCK:
        X.t.d_peak = 0.0f;
        X.t.key = false;
        if (X.hw && !X.env_off) {
            hal_tx_env_off();
            X.env_off = true;
        }
        break;
    case TXS_DRIVE_OFF:
        X.t.d_peak = 0.0f;
        stop_chain();
        X.start_req = false;
        break;
    }
    if (st != TXS_ON)
        X.t_key_last = 0;
    meters(now);
}

// ---------------------------------------------------------------- core 0
bool tx_clk2_ready(void) {
    return X.clk2_ready;
}

bool tx_bus_free(void) {
    return !X.busy;
}

bool tx_active(void) {
    return g_app.txg.state != TXS_RX;
}

bool tx_sidetone(void) {
    return X.key_now;
}

bool tx_sidetone_mode(void) {
    return X.kind == TXD_CARRIER;
}

float tx_sidetone_next(void) {   // core 1 (the codec)
    float target = X.key_now ? 1.0f : 0.0f;
    X.st_env += (target - X.st_env) * 0.016f;   // about 4 ms at 15.625 kHz
    if (X.st_env < 1e-4f && !X.key_now)
        return 0.0f;
    float hz = g_rx.pitch_hz > 200 ? (float)g_rx.pitch_hz : 600.0f;
    X.st_ph += TWO_PI * hz / TXD_FS;
    if (X.st_ph > TWO_PI)
        X.st_ph -= TWO_PI;
    float v = (float)g_rx.vol * 0.01f;
    return 0.5f * X.plan.sidetone * v * v * X.st_env * sinf(X.st_ph);
}

void tx_pc_alive(void) {
    X.t_pc = hal_ms();
}

void tx_meter_get(tx_meter *m) {
    hal_lock();
    *m = X.meter;
    hal_unlock();
}

void tx_release(txg_source src) {
    hal_lock();
    if (g_app.txg.src == src)
        X.fade_src = src;
    hal_unlock();
}

static void drain_events(void) {
    for (;;) {
        hal_lock();
        bool any = X.evq_r != X.evq_w;
        tx_ev e = any ? X.evq[X.evq_r % EVQ_N] : (tx_ev){0, 0, 0, 0};
        if (any)
            X.evq_r++;
        hal_unlock();
        if (!any)
            return;
        evlog_add(&g_app.nv->log, e.t, (ev_code)e.code, e.a, e.b);
        if (e.code == EV_REFUSED)
            g_app.tx_refused++;
        const char *name = e.code == EV_TX_START ? "tx_start"
                           : e.code == EV_TX_END ? "tx_end"
                           : e.code == EV_TRIP   ? "tx_trip"
                                                 : "tx_refused";
        out_t *o = app_event_begin(name);
        if (!o)
            continue;
        if (e.code == EV_TX_START) {
            out_str(o, "source", txg_source_name((txg_source)e.a));
            out_uint(o, "f_hz", (unsigned long long)e.b * 100u);
        } else if (e.code == EV_TX_END) {
            out_str(o, "reason", txg_reason_text((txg_reason)e.a));
            out_float(o, "s", e.b * 1e-3, 2);
        } else if (e.code == EV_TRIP) {
            out_str(o, "reason", txg_reason_text((txg_reason)e.a));
            out_float(o, "venv_v", e.b * 1e-3, 2);
        } else {
            out_str(o, "reason", txg_reason_text((txg_reason)e.a));
        }
        out_end(o, 0);
    }
}

void tx_poll(const txg_out *out, txg_state st) {
    uint32_t now = hal_ms();
    if (now - X.t_pub >= 20u) {   // the mode, the keyer and the sidetone for core 1
        X.t_pub = now;
        publish();
        uint8_t l = g_rx.tx_listen & (uint8_t)~RX_LISTEN_MONITOR;
        g_rx.tx_listen = (uint8_t)(l | (g_app.set.monitor ? RX_LISTEN_MONITOR : 0u));
    }
    hal_lock();
    txg_source rq = X.c1_req;
    X.c1_req = TXSRC_NONE;
    hal_unlock();
    if (rq != TXSRC_NONE) {
        bool fw;
        app_tx_request(rq, true, &fw);
    }
    switch (X.bus) {
    case BUS_CPU:
        if (out->clk2 && st == TXS_RELAYS) {
            if (synth_clk2(&g_app.synth, true) && hal_tx_bus_take()) {
                X.bus = BUS_PIO;
                X.busy = true;
                X.clk2_ready = true;
            }
        }
        break;
    case BUS_PIO:
        if (!out->clk2) {
            X.clk2_ready = false;
            X.bus = BUS_PARKING;
            X.t_bus = now;
        }
        break;
    case BUS_PARKING: {
        hal_lock();
        bool running = X.running || X.start_req;
        hal_unlock();
        bool late = now - X.t_bus > BUS_PARK_MS;
        if ((!running && hal_tx_bus_parked()) || late) {
            if (late)
                X.park_forced_n++;
            hal_tx_bus_give();
            X.busy = false;
            X.bus = BUS_CPU;
            synth_set_tx(&g_app.synth, g_app.synth.tx.f_hz);   // PLL B whole again, at the carrier
            synth_clk2(&g_app.synth, false);
        }
        break;
    }
    }
    // the PTT watchdog: a transmission keyed by the computer ends when it goes silent
    uint32_t got = uac_tx_got();
    if (got != X.usb_got) {
        X.usb_got = got;
        X.t_pc = now;
    }
    hal_lock();
    if (g_app.txg.src == TXSRC_CAT && txg_transmitting(&g_app.txg) && now - X.t_pc > TX_PC_SILENT_MS)
        txg_stop(&g_app.txg, TXR_PC_SILENT);
    hal_unlock();
    drain_events();
}

void tx_publish(uint32_t *f_hz, float *pep_w, txg_source src) {
    if (src != TXSRC_TEST)
        X.test = TEST_NONE;
    if (src != TXSRC_BEACON) {
        X.bcn_sym = NULL;
        X.bcn_w = 0.0f;
    }
    if (src != TXSRC_DIGI)
        memset(&X.dig, 0, sizeof X.dig);
    if (src != TXSRC_SSTV)
        X.tv_img = NULL;
    if (src != TXSRC_TUNE)
        X.tune_w = 0.0f;
    publish();
    *f_hz = X.plan.f_hz;
    *pep_w = X.plan.pep_w;
}

void tx_tune_power(float w) {
    X.tune_w = w > 0.0f ? w : 0.0f;
}

void tx_beacon_set(const uint8_t *sym, float tone0_hz, float w) {
    X.bcn_sym = sym;
    X.bcn_hz = tone0_hz;
    X.bcn_w = w;
}

int tx_beacon_symbol(void) {
    if (!X.running || X.audio != TXA_WSPR)
        return -1;
    uint32_t i = X.wspr_k * WSPR_K_NUM / WSPR_K_DEN;
    return i > WSPR_SYMBOLS ? WSPR_SYMBOLS : (int)i;
}

void tx_digi_set(const tx_digi *d) {
    X.dig = *d;
    gfsk_table(d->bt, X.dig_h);
}

int tx_digi_symbol(void) {
    if (!X.running || X.audio != TXA_DIGI || !X.p.dig.tones || !X.p.dig.sps)
        return -1;
    int32_t k = X.dig_k;
    if (k < 0)
        return 0;
    uint32_t i = (uint32_t)k / X.p.dig.sps;
    return i > X.p.dig.n ? X.p.dig.n : (int)i;
}

void tx_sstv_set(const uint16_t *img, int id, float w) {
    X.tv_img = img;
    X.tv_id = (int8_t)id;
    X.tv_w = w;
}

void tx_sstv_get(tx_sstv_view *v) {
    v->on = X.running && X.audio == TXA_SSTV;
    v->whole = X.audio == TXA_SSTV && X.tv_end;
    v->line = X.tv.line;
    v->ms = (uint32_t)((uint64_t)X.tv_k * 1000u / (uint32_t)TXD_FS);
}

// ---------------------------------------------------------------- the self-calibration's transmissions
txg_reason tx_cal_start(bool twotone, float w, bool pd) {
    X.test = twotone ? TEST_TWOTONE : TEST_CARRIER;
    X.test_hz = 1000.0f;
    X.test_w = w;
    X.pd_off = !pd;
    X.cal_run = true;
    X.cal_lvl = 1.0f;
    X.cal_si_lat = -1;
    app_set_test_cap(w);   // the band's power, not the console's limit: the stage is measured where it works
    bool fw;
    txg_reason r = app_tx_request(TXSRC_TEST, true, &fw);
    return r == TXR_OK && fw ? TXR_COUNT : r;
}

void tx_cal_stop(void) {
    bool fw;
    app_tx_request(TXSRC_TEST, false, &fw);
}

void tx_cal_set(float lvl, int si_lat) {
    X.cal_lvl = osw_clampf(lvl, 0.0f, 1.0f);
    X.cal_si_lat = si_lat;
}

void tx_cal_reset(void) {
    X.cal_lvl = 1.0f;
    X.cal_si_lat = -1;
    X.pd_off = X.cal_run = false;
    X.test = TEST_NONE;
    app_set_test_cap(0.0f);
}

void tx_cal_get(tx_cal_view *v) {
    hal_lock();
    v->state = g_app.txg.state;
    v->on = v->state == TXS_ON && X.hw && X.ramp >= 1.0f && !X.fading && !X.env_off;
    v->f_hz = X.p.f_hz;
    v->bank = X.p.bank;
    v->kind = X.kind;
    v->follow = X.p.follow;
    v->usb = !(X.p.mode == MODE_LSB || X.p.mode == MODE_CWR || X.p.mode == MODE_DIGL);
    v->vtop = X.t.d_rated > 1e-4f ? X.t.d_peak / X.t.d_rated : 0.0f;
    v->si_lat = X.t.cfg.si_lat;
    v->fwd_w = X.meter.fwd_w;
    v->venv_v = X.meter.venv_v;
    v->vin = g_app.txg.meas.vin;
    v->ipa = g_app.txg.meas.ipa;
    v->venv = g_app.txg.meas.venv;
    hal_unlock();
}

// ---------------------------------------------------------------- console
static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: %s", u);
    return -1;
}

static const char *kind_name(txd_kind k) {
    static const char *n[] = {"ssb", "am", "fm", "carrier"};
    return (unsigned)k < 4u ? n[k] : "?";
}

static const char *audio_name(tx_audio a) {
    static const char *n[] = {"mic", "usb", "tone", "twotone", "vmem", "wspr", "digi", "sstv"};
    return (unsigned)a < TXA_COUNT ? n[a] : "?";
}

void tx_out_status(out_t *o) {
    hal_lock();
    txg g = g_app.txg;
    tx_meter m = X.meter;
    txd_kind kind = X.kind;
    tx_audio audio = X.audio;
    bool bus = X.busy;
    uint32_t mu = X.mic_under, uu = X.usb_under;
    hal_unlock();
    out_str(o, "state", txg_state_name(g.state));
    out_str(o, "source", txg_source_name(g.src));
    out_str(o, "fault", g.fault ? txg_reason_text(g.fault) : "none");
    out_str(o, "last", txg_reason_text(g.last));
    out_str(o, "limit", txg_limit_text(g.limit));
    out_float(o, "tj_c", g.tj, 1);
    out_float(o, "swr", g.swr, 2);
    out_float(o, "held_db", g.hold ? 20.0f * log10f(g.over) : 0.0f, 1);
    out_bool(o, "armed", g.armed);
    out_obj(o, "out");
    out_hex(o, "relays", g.out.relays, 4);
    out_bool(o, "clk2", g.out.clk2);
    out_bool(o, "drive", g.out.drive);
    out_bool(o, "env", g.out.env);
    out_float(o, "env_peak_v", g.out.env_peak_v, 2);
    out_close(o);
    out_obj(o, "chain");
    out_bool(o, "running", m.running);
    out_str(o, "kind", kind_name(kind));
    out_str(o, "audio", audio_name(audio));
    out_bool(o, "bus_pio", bus);
    out_float(o, "d_peak", m.d_peak, 3);
    out_float(o, "fwd_w", m.fwd_w, 2);
    out_float(o, "ref_w", m.ref_w, 2);
    out_float(o, "swr", m.swr, 2);
    out_float(o, "pep_w", m.pep_w, 1);
    out_float(o, "venv_v", m.venv_v, 2);
    out_float(o, "alc_db", m.alc_db, 1);
    out_float(o, "audio_dbfs", m.audio_dbfs, 1);
    out_float(o, "mic_dbfs", m.mic_dbfs, 1);
    out_float(o, "comp_db", m.comp_db, 1);
    out_bool(o, "vox", m.vox);
    out_uint(o, "frames", m.frames);
    out_uint(o, "late", m.late);
    out_uint(o, "clamps", m.clamps);
    out_uint(o, "trips", m.trips);
    out_uint(o, "starts", m.starts);
    out_uint(o, "mic_under", mu);
    out_uint(o, "usb_under", uu);
    out_close(o);
    out_obj(o, "hw");
    hal_tx_hw_status(o);
    out_close(o);
    out_bool(o, "firmware_tx", APP_TX_ENABLED);
}

static int cmd_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    tx_out_status(o);
    out_uint(o, "refused", g_app.tx_refused);
    out_uint(o, "park_forced", X.park_forced_n);
    return 0;
}

static int cmd_check(out_t *o, int argc, char **argv) {
    double hz = radio_tx_hz(&g_app.radio);
    const char *fs = arg_kv(argc, argv, "f");
    if (fs && !parse_freq(fs, &hz))
        return usage(o, "tx check [f=<f>] [src=ptt|key|cat|tune|test|digi|sstv]");
    txg_source src = TXSRC_PTT;
    const char *ss = arg_kv(argc, argv, "src");
    if (ss) {
        int i;
        for (i = 1; i < TXSRC_COUNT; i++)
            if (!strcmp(ss, txg_source_name((txg_source)i)))
                break;
        if (i == TXSRC_COUNT)
            return usage(o, "tx check [f=<f>] [src=ptt|key|cat|tune|test|digi|sstv]");
        src = (txg_source)i;
    }
    hal_lock();
    txg_reason r = txg_check(&g_app.txg, src, (uint32_t)hz);
    hal_unlock();
    out_float(o, "f_hz", hz, 0);
    out_str(o, "source", txg_source_name(src));
    out_bool(o, "allowed", r == TXR_OK);
    out_str(o, "reason", txg_reason_text(r));
    return 0;
}

static int cmd_clear(out_t *o, int argc, char **argv) {
    hal_lock();
    txg_clear_fault(&g_app.txg);
    hal_unlock();
    return cmd_status(o, argc, argv);
}

static int cmd_arm(out_t *o, int argc, char **argv) {
    bool on = true;
    if (argc >= 2 && !parse_onoff(argv[1], &on))
        return usage(o, "tx arm [on|off]");
    hal_lock();
    txg_arm(&g_app.txg, on);
    hal_unlock();
    out_bool(o, "armed", on);
    out_str(o, "note", on ? "test transmissions need a console line at least every 1.5 s" : "disarmed");
    return 0;
}

static int test_tx(out_t *o, int argc, char **argv, test_kind kind) {
    double hz = 1000.0, w = 0.0;
    if ((arg_kv(argc, argv, "hz") && !arg_double(argc, argv, "hz", &hz)) ||
        (arg_kv(argc, argv, "w") && !arg_double(argc, argv, "w", &w)) || hz < 100.0 || hz > 2900.0 || w < 0.0) {
        return usage(o, kind == TEST_TONE ? "tx tone [hz=<100..2900>] [w=<W>]" : "tx twotone|carrier [w=<W>]");
    }
    X.test = kind;
    X.test_hz = (float)hz;
    X.test_w = (float)w;
    bool fw;
    txg_reason r = app_tx_request(TXSRC_TEST, true, &fw);
    out_bool(o, "started", r == TXR_OK && !fw);
    out_str(o, "reason", txg_reason_text(r));
    if (r == TXR_OK) {
        out_float(o, "f_hz", X.plan.f_hz, 0);
        out_float(o, "w", X.plan.pep_w, 1);
        out_str(o, "note", "stops with tx stop, or 1.5 s after the last console line");
    }
    return r == TXR_OK ? 0 : 1;
}

static int cmd_tone(out_t *o, int argc, char **argv) {
    return test_tx(o, argc, argv, TEST_TONE);
}

static int cmd_twotone(out_t *o, int argc, char **argv) {
    return test_tx(o, argc, argv, TEST_TWOTONE);
}

static int cmd_carrier(out_t *o, int argc, char **argv) {
    return test_tx(o, argc, argv, TEST_CARRIER);
}

static int cmd_stop(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    hal_lock();
    txg_source src = g_app.txg.src;
    hal_unlock();
    if (src != TXSRC_NONE)
        tx_release(src);
    if (src == TXSRC_PTT)
        g_app.ptt_toggled = false;
    out_str(o, "released", txg_source_name(src));
    return 0;
}

static int cmd_cfg(out_t *o, int argc, char **argv) {
    txd_config *c = &X.cfg;
    for (int i = 1; i < argc; i++) {
        char key[16];
        const char *eq = strchr(argv[i], '=');
        if (!eq || eq - argv[i] >= (long)sizeof key)
            return usage(o, "tx cfg [si_lat=<cycles>] [env_lead=<periods>] [interval=<periods>] [nullsync=on|off] "
                            "[project=on|off] [alc=on|off] [null_thr=<0..1>] [edge_ms=<ms>]");
        memcpy(key, argv[i], (size_t)(eq - argv[i]));
        key[eq - argv[i]] = '\0';
        const char *v = eq + 1;
        long l;
        double d;
        bool b;
        if (!strcmp(key, "si_lat") && parse_long(v, &l) && l >= 0 && l <= 1000) {
            c->si_lat = (int)l;
            X.cfg_si_lat = true;
        }
        else if (!strcmp(key, "env_lead") && parse_long(v, &l) && l >= 0 && l <= 20)
            c->env_lead = (int)l;
        else if (!strcmp(key, "interval") && parse_long(v, &l) && l >= TXD_MIN_INTERVAL && l <= 200)
            c->interval = (int)l;
        else if (!strcmp(key, "nullsync") && parse_onoff(v, &b))
            c->nullsync = b;
        else if (!strcmp(key, "project") && parse_onoff(v, &b))
            c->project = b;
        else if (!strcmp(key, "alc") && parse_onoff(v, &b))
            c->alc = b;
        else if (!strcmp(key, "null_thr") && parse_double(v, &d) && d >= 0.0 && d <= 1.0)
            c->null_thr = (float)d;
        else if (!strcmp(key, "edge_ms") && parse_double(v, &d) && d >= 1.0 && d <= 20.0)
            c->edge_ms = (float)d;
        else
            return usage(o, "tx cfg: unknown name or value out of range");
    }
    publish();
    out_uint(o, "si_lat", c->si_lat);
    out_uint(o, "env_lead", c->env_lead);
    out_uint(o, "interval", c->interval);
    out_bool(o, "nullsync", c->nullsync);
    out_bool(o, "project", c->project);
    out_bool(o, "alc", c->alc);
    out_float(o, "null_thr", c->null_thr, 2);
    out_float(o, "edge_ms", c->edge_ms, 1);
    out_str(o, "note", "for the bench; not saved");
    return 0;
}

// ---------------------------------------------------------------- console: CW from text
static void join(char *buf, size_t n, int argc, char **argv, int from) {
    size_t k = 0;
    buf[0] = '\0';
    for (int i = from; i < argc && k + 1 < n; i++) {
        int w = snprintf(buf + k, n - k, "%s%s", k ? " " : "", argv[i]);
        if (w < 0)
            break;
        k += (size_t)w < n - k ? (size_t)w : n - k - 1;
    }
}

static void out_cw(out_t *o) {
    char p[TX_CW_QUEUE + 2];
    tx_cw_pending(p, sizeof p);
    out_str(o, "mode", mode_name(g_app.radio.mode));
    out_str(o, "keyer", g_app.set.keyer == 0 ? "straight" : g_app.set.keyer == 1 ? "iambic_a" : "iambic_b");
    out_uint(o, "wpm", g_app.set.cw_wpm);
    out_str(o, "pending", p);
}

static int cmd_cw_send(out_t *o, int argc, char **argv) {
    char text[CONS_LINE_MAX];
    join(text, sizeof text, argc, argv, 1);
    if (!text[0])
        return usage(o, "cw send <text>   (# is the callsign, <..> a prosign)");
    int n = tx_cw_send(text);
    if (n < 0) {
        out_errorf(o, "CW is sent in the modes cw and cwr");
        return -1;
    }
    out_int(o, "queued", n);
    out_cw(o);
    return 0;
}

static int cmd_cw_stop(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    tx_cw_abort();
    out_bool(o, "stopped", true);
    return 0;
}

static int cmd_cw_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_cw(o);
    return 0;
}

static void out_mem(out_t *o, int i) {
    char m[sizeof g_app.set.cw_mem[0] + 1];
    memcpy(m, g_app.set.cw_mem[i], sizeof g_app.set.cw_mem[0]);
    m[sizeof g_app.set.cw_mem[0]] = '\0';
    out_str(o, NULL, m);
}

static int cmd_cw_mem(out_t *o, int argc, char **argv) {
    long i = 0;
    if (argc >= 2 && (!parse_long(argv[1], &i) || i < 1 || i > TX_CW_MEMS))
        return usage(o, "cw mem [<1-4> [<text>]]   show the memories, or set one (set save keeps it)");
    if (argc >= 3) {
        char text[CONS_LINE_MAX];
        join(text, sizeof text, argc, argv, 2);
        char *m = g_app.set.cw_mem[i - 1];
        memset(m, 0, sizeof g_app.set.cw_mem[0]);
        size_t k = 0;
        for (const char *s = text; *s && k < sizeof g_app.set.cw_mem[0]; s++) {
            char c = cw_upper(*s);
            if (cw_valid(c) || c == '#')
                m[k++] = c;
        }
    }
    out_arr(o, "memories");
    for (int k = 0; k < TX_CW_MEMS; k++)
        out_mem(o, k);
    out_close(o);
    return 0;
}

static int cmd_cw_play(out_t *o, int argc, char **argv) {
    long i;
    if (argc < 2 || !parse_long(argv[1], &i) || i < 1 || i > TX_CW_MEMS)
        return usage(o, "cw play <1-4>");
    int n = tx_cw_mem((int)i - 1);
    if (n < 0) {
        out_errorf(o, "CW is sent in the modes cw and cwr");
        return -1;
    }
    out_int(o, "queued", n);
    out_cw(o);
    return 0;
}

static const cons_cmd k_cw[] = {
    {"send", "<text>", "key the text (# the callsign, <AR> a prosign); a paddle ends it", cmd_cw_send},
    {"stop", "", "end the text", cmd_cw_stop},
    {"status", "", "the keyer, the speed and the text still to key", cmd_cw_status},
    {"mem", "[<1-4> [<text>]]", "the CW memories: show them, or set one", cmd_cw_mem},
    {"play", "<1-4>", "key a memory", cmd_cw_play},
};
static const cons_group g_cw = {"cw", "CW from text: the keyboard and the memories", k_cw,
                                (int)(sizeof k_cw / sizeof k_cw[0])};

static const cons_cmd k_tx[] = {
    {"status", "", "the protection, the chain and the meters", cmd_status},
    {"check", "[f=<f>] [src=<source>]", "would a transmission be allowed, and if not why", cmd_check},
    {"clear", "", "acknowledge a latched fault", cmd_clear},
    {"arm", "[on|off]", "allow test transmissions from the console", cmd_arm},
    {"tone", "[hz=<hz>] [w=<W>]", "test: a tone on the mode's sideband (armed, with the heartbeat)", cmd_tone},
    {"twotone", "[w=<W>]", "test: 700 and 1900 Hz, the PEP of the band (armed, with the heartbeat)", cmd_twotone},
    {"carrier", "[w=<W>]", "test: a carrier (armed, with the heartbeat)", cmd_carrier},
    {"stop", "", "end the transmission (it fades out over 5 ms)", cmd_stop},
    {"cfg", "[name=value ...]", "the chain's timing and options, for the bench", cmd_cfg},
};
static const cons_group g_tx = {"tx", "the transmitter", k_tx, (int)(sizeof k_tx / sizeof k_tx[0])};

void tx_init(cons *con) {
    memset(&X, 0, sizeof X);
    txd_default_config(&X.cfg);
    X.cal_lvl = 1.0f;
    X.cal_si_lat = -1;
    X.test_hz = 1000.0f;
    X.last = TXS_RX;
    X.t_pc = hal_ms();
    X.meter.audio_dbfs = -120.0f;
    publish();
    if (con) {
        cons_add(con, &g_tx);
        cons_add(con, &g_cw);
    }
}
