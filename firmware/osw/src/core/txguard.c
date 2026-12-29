// Transmit protection, see txguard.h.
// SPDX-License-Identifier: MIT
#include "txguard.h"

#include <math.h>
#include <string.h>

#include "board.h"
#include "util.h"

#define T_RELAY_MS 5         // relays settle before the drive (the G6K-2 operates within 3 ms)
#define T_RELAY_RB_MS 50     // the readback must match within this
#define T_DRIVE_MS 2         // drive before the envelope: with millisecond ticks at least 2 ms (>= 1.5 ms)
#define T_RAMP_MIN_MS 1      // envelope at D = 0 at least this long
#define T_RAMP_READ_MS 2     // the V_ENV reading must be taken this long after the ramp began
#define T_RAMP_MAX_MS 50     // V_ENV must fall within this
#define T_DRIVE_OFF_MS 2     // relays switch this long after the drive stops
#define T_STALE_MS 50        // readings older than this do not count
#define T_VIN_LOW_MS 100     // the supply may sag below the limit this long while transmitting
#define V_ENV_SAFE 0.5f      // the drive may stop below this
#define V_ENV_MAX 11.0f      // the ceiling, but where the rated power needs more (the top of 10 m, 25 W board)
#define TRIP_WINDOW_MS 10000u
#define HEAT_MARGIN_K 2.0f   // the regulator aims this far below tj_max
#define HEAT_REFUSE_K 5.0f   // a new transmission needs this much room
// the forward power held at the power asked for (txg_match)
#define HOLD_FWD_V 0.35f     // measured where FWD should be above this: 1.5 W, on the 5 W board 0.6 W
#define HOLD_LOUD 0.35f      // ... and above this part of what the peak gives (a carrier in AM is)
#define HOLD_MEAN 32.0f      // the mean is that of the last loud milliseconds, so many at full power
#define HOLD_FIRST 0.5f      // ... and acts from this weight on: a millisecond or three
#define HOLD_JUMP 0.15f      // a millisecond this far off it: another antenna, and the mean begins anew. How loud it
                             // is makes less than 9 % (the stages as computed, SWR up to 2)
#define HOLD_REST 0.02f      // V_ENV rests while the mean is no further off: it must not modulate the signal
#define HOLD_DOWN 0.04f      // else it falls by this in a millisecond
#define HOLD_UP 0.005f       // ... and rises by this
#define HOLD_NEAR 0.01f      // the next transmission begins with it within this part of the frequency

void txg_default_config(txg_config *c) {
    memset(c, 0, sizeof *c);
    c->board = BOARD_NONE;
    c->stages_fitted = 0;
    c->tx11_enabled = false;
    for (int i = 0; i <= OSW_BANK_COUNT; i++)
        c->max_pep_w[i] = board_rated_w();
    c->tune_max_w = g_brd->tune_max_w;
    c->test_max_w = g_brd->test_max_w;
    c->timeout_s = 180;
    c->test_timeout_s = 30;
    c->heartbeat_ms = 1500;
    c->vin_min = 10.5f;
    c->vin_max = 16.0f;
    c->ipa_max = g_brd->ipa_max_a;
    c->tj_max = g_brd->lim->tj_max;
    c->region = 1;
}

static void enter(txg *g, txg_state s) {
    g->state = s;
    g->t_state = g->now;
}

static void receive_outputs(txg *g) {
    g->out.relays = bands_relays_rx(g->rx_bank);
    g->out.clk2 = false;
    g->out.drive = false;
    g->out.env = false;
    g->out.env_peak_v = 0.0f;
    g->out.trip_level = CPL_TRIP_NORMAL;
}

void txg_init(txg *g, const txg_config *cfg) {
    memset(g, 0, sizeof *g);
    g->cfg = *cfg;
    g->rx_bank = OSW_BANK_NONE;
    g->bank = OSW_BANK_NONE;
    g->p_allow = 1e9f;
    g->hold = true;
    g->over = 1.0f;
    g->over_bank = OSW_BANK_NONE;
    paheat_reset(&g->heat);
    receive_outputs(g);
    enter(g, TXS_RX);
}

void txg_set_rx_bank(txg *g, osw_bank b) {
    g->rx_bank = b;
    if (g->state == TXS_RX)
        g->out.relays = bands_relays_rx(b);
}

static bool fresh(const txg *g) {
    return g->meas.valid && (uint32_t)(g->now - g->meas.t_ms) <= T_STALE_MS;
}

txg_reason txg_check(const txg *g, txg_source src, uint32_t f_hz) {
    if (g->state == TXS_STUCK || g->fault)
        return TXR_FAULT;
    if (g->state != TXS_RX)
        return TXR_BUSY;
    const osw_band *b = bands_get(bands_find(g->cfg.region, f_hz));
    if (!b || b->tx_bank < 0)
        return TXR_RX_ONLY;
    if (g->cfg.board == BOARD_NONE)
        return TXR_NO_BOARD;
    if (g->cfg.board != g_brd->id || (fresh(g) && g->meas.board != g->cfg.board))   // without readings: below
        return TXR_WRONG_BOARD;
    bool cb = b->flags & BAND_F_CB;
    if (cb && !g->meas.tx11_cut)
        return TXR_11M_JUMPER;
    if (cb && !g->cfg.tx11_enabled)
        return TXR_11M_SETTING;
    if (!(g->cfg.stages_fitted & (1u << b->tx_bank)))
        return TXR_NOT_FITTED;
    if (!(g->cfg.max_pep_w[cb ? OSW_BANK_COUNT : b->tx_bank] > 0.0f))
        return TXR_NOT_ALLOWED;
    if (src == TXSRC_TEST && !g->armed)
        return TXR_NOT_ARMED;
    if (!fresh(g))
        return TXR_NO_SENSORS;
    if (g->meas.vin < g->cfg.vin_min)
        return TXR_VIN_LOW;
    if (g->meas.vin > g->cfg.vin_max)
        return TXR_VIN_HIGH;
    if (g->tj > g->cfg.tj_max - HEAT_REFUSE_K)
        return TXR_HOT;
    if (!g->meas.si_locked)
        return TXR_SI5351;
    return TXR_OK;
}

static float source_cap_w(const txg *g) {
    if (g->src == TXSRC_TUNE)
        return g->cfg.tune_max_w;
    if (g->src == TXSRC_TEST)
        return g->cfg.test_max_w;
    return 1e9f;
}

txg_reason txg_request(txg *g, txg_source src, uint32_t f_hz, float pep_w) {
    txg_reason r = txg_check(g, src, f_hz);
    if (r != TXR_OK) {
        g->last = r;
        return r;
    }
    const osw_band *b = bands_get(bands_find(g->cfg.region, f_hz));
    g->bank = (osw_bank)b->tx_bank;
    g->cb = b->flags & BAND_F_CB;
    g->src = src;
    g->f_hz = f_hz;
    g->pep_w = pep_w > 0.0f ? pep_w : 0.0f;
    g->release = false;
    g->rb_ok = false;
    g->fwd_low_n = 0;
    g->t_start = g->now;
    g->t_hb = g->now;
    g->t_vin_low = 0;
    g->started = false;
    g->swr = 0.0f;
    g->hold = true;
    g->over_w = 0.0f;
    g->over_move = false;
    if (g->over_bank != g->bank || fabsf((float)f_hz - (float)g->over_f) > HOLD_NEAR * (float)f_hz)
        g->over = 1.0f;   // another band or another part of it
    g->out.relays = bands_relays_tx(g->bank);
    g->out.clk2 = true;
    g->out.drive = false;
    g->out.env = false;
    g->out.env_peak_v = 0.0f;
    float w = osw_minf(g->pep_w, source_cap_w(g));
    if (src == TXSRC_TUNE && w <= g_brd->tune_off_w)
        g->out.trip_level = CPL_TRIP_OFF;
    else if (src == TXSRC_TUNE && w <= g_brd->tune_relaxed_w)
        g->out.trip_level = CPL_TRIP_RELAXED;
    else
        g->out.trip_level = CPL_TRIP_NORMAL;
    g->last = TXR_OK;
    enter(g, TXS_RELAYS);
    return TXR_OK;
}

void txg_release(txg *g, txg_source src) {
    if (src == g->src && (g->state == TXS_RELAYS || g->state == TXS_DRIVE || g->state == TXS_ON))
        g->release = true;
}

void txg_arm(txg *g, bool on) {
    g->armed = on;
}

void txg_heartbeat(txg *g) {
    g->t_hb = g->now;
}

static void begin_off(txg *g, txg_reason why) {
    if (why != TXR_OK)
        g->last = why;
    g->out.env = false;
    g->out.env_peak_v = 0.0f;
    if (g->state == TXS_RELAYS) {   // the drive never ran, V_ENV never rose
        g->out.drive = false;
        g->out.clk2 = false;
        enter(g, TXS_DRIVE_OFF);
    } else if (g->state == TXS_DRIVE || g->state == TXS_ON) {
        enter(g, TXS_RAMPDOWN);
    }
}

void txg_stop(txg *g, txg_reason why) {
    if (g->state == TXS_RELAYS || g->state == TXS_DRIVE || g->state == TXS_ON)
        begin_off(g, why);
}

static void latch(txg *g, txg_reason why) {
    g->fault = why;
    g->last = why;
}

void txg_trip(txg *g, txg_reason why) {
    if (g->state != TXS_RELAYS && g->state != TXS_DRIVE && g->state != TXS_ON)
        return;
    g->trips[0] = g->trips[1];
    g->trips[1] = g->trips[2];
    g->trips[2] = g->now | 1u;   // never 0, so an empty slot stays recognisable
    if (g->hold && g->over_w > 0.0f && g->over_m > g->over)
        g->over = g->over_m;   // too much power into this antenna: the next transmission begins with less
    begin_off(g, why);
    if (why == TXR_RELAY || why == TXR_IPA_HIGH)
        latch(g, why);
    else if (g->trips[0] && (uint32_t)(g->now - g->trips[0]) < TRIP_WINDOW_MS)
        latch(g, TXR_REPEATED);
}

void txg_rf(txg *g, float fwd_v, float ref_v, float venv_ms) {
    g->fwd_v = fwd_v;
    g->ref_v = ref_v;
    g->venv_ms = venv_ms > 0.0f ? venv_ms : 0.0f;
}

void txg_hold(txg *g, bool on) {
    g->hold = on;
}

void txg_match(txg *g, float fwd_v, float exp_v) {
    if (!g->hold || g->state != TXS_ON || !(exp_v > HOLD_FWD_V))
        return;
    float loud = exp_v / txg_fwd_expected_v(g, g->out.env_peak_v);
    if (!(loud > HOLD_LOUD))
        return;
    float r = sqrtf(coupler_power_w(fwd_v) / coupler_power_w(exp_v)), w = osw_minf(loud * loud, 1.0f);
    if (fabsf(r - g->over_m) > HOLD_JUMP * g->over_m)
        g->over_w = 0.0f;
    g->over_w = osw_minf(g->over_w + w, HOLD_MEAN);
    g->over_m += (r - g->over_m) * w / g->over_w;   // the first one: r itself
    g->over_bank = g->bank;
    g->over_f = g->f_hz;
}

// V_ENV follows the mean, a millisecond on.
static void hold_step(txg *g) {
    if (!g->hold || g->over_w < HOLD_FIRST)
        return;
    float d = osw_maxf(g->over_m, 1.0f) - g->over;
    if (fabsf(d) > HOLD_REST * g->over)
        g->over_move = true;
    if (!g->over_move)
        return;
    float s = osw_clampf(d, -HOLD_UP, HOLD_DOWN);
    g->over += s;
    g->over_move = s != d;
}

void txg_clear_fault(txg *g) {
    if (g->state != TXS_STUCK && g->fault != TXR_VENV_STUCK) {
        g->fault = TXR_OK;
        memset(g->trips, 0, sizeof g->trips);   // acknowledged: count the trips anew
    }
}

bool txg_transmitting(const txg *g) {
    return g->state != TXS_RX;
}

bool txg_relays_free(const txg *g) {
    return g->state == TXS_RX;
}

float txg_fwd_expected_v(const txg *g, float venv) {
    if (g->bank < 0 || g->bank >= OSW_BANK_COUNT)
        return 0.0f;
    float k = venv / paheat_venv_rated(g->bank, g->f_hz * 1e-6f);
    return coupler_fwd_v(board_rated_w() * k * k);
}

// Highest V_ENV now, and what sets it.
static float peak_limit(txg *g) {
    const lim_tab *l = g_brd->lim;
    txg_limit why = TXL_NONE;
    float w = g->pep_w;
    float maxw = g->cfg.max_pep_w[g->cb ? OSW_BANK_COUNT : g->bank];
    if (w > maxw) {
        w = maxw;
        why = TXL_SETTING;
    }
    float cap = source_cap_w(g);
    if (w > cap) {
        w = cap;
        why = TXL_SOURCE;
    }
    float rated = paheat_venv_rated(g->bank, g->f_hz * 1e-6f);
    float v = osw_minf(rated * sqrtf(w / l->p_rated_w) / (g->hold ? g->over : 1.0f), osw_maxf(rated, V_ENV_MAX));
    // VIN_SENSE sits behind the fuse and the reverse-polarity part: what they drop is missing in it already
    float vs = l->sup_d_max * g->meas.vin - g->meas.ipa * l->sup_r_series;
    if (vs < v) {
        v = vs;
        why = TXL_SUPPLY;
    }
    float swr = g->swr > 0.0f ? g->swr : 30.0f;   // no reading yet: assume an open or shorted line
    float vd = paheat_venv_drain(g->bank, swr);
    if (vd < v) {
        v = vd;
        why = TXL_SWR;
    }
    // heat: the loss that keeps the junction estimate at its limit one tick ahead, as V_ENV
    float p11 = paheat_loss_w(g->bank, g->f_hz * 1e-6f, swr, V_ENV_MAX * V_ENV_MAX);
    if (p11 > 0.0f) {
        float vh = V_ENV_MAX * sqrtf(g->p_allow / p11);
        if (vh < v) {
            v = vh;
            why = TXL_HEAT;
        }
    }
    g->limit = why;
    return v > 0.0f ? v : 0.0f;
}

// Highest loss for the next dt that keeps the estimate at or below target: T(t + dt) = T_sensor +
// sum k_i (LP_i + a_i (P - LP_i)), a_i = 1 - exp(-dt / tau_i). P = 0 always satisfies it, so the estimate
// never overshoots the target while the sensor holds still.
static float heat_allow(const paheat *h, float t_sensor, float target, float dt_s) {
    const lim_tab *l = g_brd->lim;
    float num = target - t_sensor, den = 0.0f;
    for (int i = 0; i < 3; i++) {
        float a = 1.0f - expf(-dt_s / l->tau_s[i]);
        num -= l->k_per_w[i] * (1.0f - a) * h->lp[i];
        den += l->k_per_w[i] * a;
    }
    return num > 0.0f ? num / den : 0.0f;
}

static void update_swr(txg *g) {
    float s = coupler_swr_max(g->fwd_v, g->ref_v);
    if (s <= 0.0f)
        return;   // too little forward power to tell: keep the last estimate
    if (s >= g->swr)
        g->swr = s;
    else
        g->swr += 0.05f * (s - g->swr);   // decays with about 20 ms
}

static void on_checks(txg *g) {
    const txg_meas *m = &g->meas;
    uint32_t limit_ms = 1000u * (g->src == TXSRC_TEST ? g->cfg.test_timeout_s : g->cfg.timeout_s);
    if (g->release) {
        begin_off(g, TXR_OK);
    } else if (!fresh(g)) {
        begin_off(g, TXR_NO_SENSORS);
    } else if ((uint32_t)(g->now - g->t_start) > limit_ms) {
        begin_off(g, TXR_TIMEOUT);
    } else if (g->src == TXSRC_TEST && (uint32_t)(g->now - g->t_hb) > g->cfg.heartbeat_ms) {
        begin_off(g, TXR_HEARTBEAT);
    } else if (m->ipa > g->cfg.ipa_max) {
        txg_trip(g, TXR_IPA_HIGH);
    } else if (m->relays_rb != g->out.relays) {
        txg_trip(g, TXR_RELAY);
    } else if (!m->si_locked || !m->clk2_on) {
        begin_off(g, TXR_SI5351);
    } else if (m->vin > g->cfg.vin_max) {
        begin_off(g, TXR_VIN_HIGH);
    } else if (m->vin < g->cfg.vin_min && g->t_vin_low && (uint32_t)(g->now - g->t_vin_low) > T_VIN_LOW_MS) {
        begin_off(g, TXR_VIN_LOW);
    } else {
        if (m->vin < g->cfg.vin_min) {
            if (!g->t_vin_low)
                g->t_vin_low = g->now | 1u;
        } else {
            g->t_vin_low = 0;
        }
        // forward power far below what V_ENV gives (rule 36), on the means of a millisecond; core 1 checks it
        // per sample as well
        float venv = sqrtf(g->venv_ms);
        if (venv > 2.0f && g->fwd_v < 0.35f * txg_fwd_expected_v(g, venv)) {
            if (++g->fwd_low_n >= 3)
                txg_trip(g, TXR_FWD_LOW);
        } else {
            g->fwd_low_n = 0;
        }
    }
}

void txg_tick(txg *g, const txg_meas *m, uint32_t now_ms) {
    uint32_t dt_ms = g->started ? now_ms - g->now : 1u;
    g->started = true;
    g->now = now_ms;
    if (m)
        g->meas = *m;
    if (dt_ms > 1000u)
        dt_ms = 1000u;

    // junction estimate, also in receive so that it cools down
    bool driven = g->state == TXS_DRIVE || g->state == TXS_ON || g->state == TXS_RAMPDOWN || g->state == TXS_STUCK;
    if (driven)
        update_swr(g);
    float swr = g->swr > 0.0f ? g->swr : 30.0f;   // no reading yet: assume the worst
    float p = driven ? paheat_loss_w(g->bank, g->f_hz * 1e-6f, swr, g->venv_ms) : 0.0f;
    paheat_step(&g->heat, p, dt_ms * 1e-3f);
    float t_sensor = fresh(g) ? g->meas.t_pa : 85.0f;
    g->tj = paheat_tj(&g->heat, t_sensor);
    g->p_allow = heat_allow(&g->heat, t_sensor, g->cfg.tj_max - HEAT_MARGIN_K, 1e-3f);

    switch (g->state) {
    case TXS_RX:
        g->out.relays = bands_relays_rx(g->rx_bank);
        break;
    case TXS_RELAYS:
        if (g->release) {
            begin_off(g, TXR_OK);
        } else if (!fresh(g)) {
            begin_off(g, TXR_NO_SENSORS);
        } else if (g->meas.relays_rb != g->out.relays) {
            if ((uint32_t)(g->now - g->t_state) > T_RELAY_RB_MS)
                txg_trip(g, TXR_RELAY);
        } else if (!g->meas.clk2_on) {   // the carrier and the phase path first
            if ((uint32_t)(g->now - g->t_state) > T_RELAY_RB_MS)
                begin_off(g, TXR_SI5351);
        } else {
            if (!g->rb_ok) {
                g->rb_ok = true;
                g->t_rb = g->now;
            }
            if ((uint32_t)(g->now - g->t_rb) > T_RELAY_MS) {
                g->out.drive = true;
                enter(g, TXS_DRIVE);
            }
        }
        break;
    case TXS_DRIVE:
        if (g->release) {
            begin_off(g, TXR_OK);
        } else if ((uint32_t)(g->now - g->t_state) > T_DRIVE_MS) {
            enter(g, TXS_ON);
            g->out.env = true;
            g->out.env_peak_v = peak_limit(g);
        }
        break;
    case TXS_ON:
        on_checks(g);
        if (g->state == TXS_ON) {
            hold_step(g);
            g->out.env_peak_v = peak_limit(g);
        }
        break;
    case TXS_RAMPDOWN:
        if ((uint32_t)(g->now - g->t_state) > T_RAMP_MIN_MS && fresh(g) &&
            (int32_t)(g->meas.t_ms - g->t_state) >= T_RAMP_READ_MS && g->meas.venv < V_ENV_SAFE) {
            g->out.drive = false;
            g->out.clk2 = false;
            enter(g, TXS_DRIVE_OFF);
        } else if ((uint32_t)(g->now - g->t_state) > T_RAMP_MAX_MS) {
            latch(g, TXR_VENV_STUCK);
            enter(g, TXS_STUCK);
        }
        break;
    case TXS_STUCK:
        // the drive stays on; should V_ENV fall after all, finish the sequence and keep the fault
        if (fresh(g) && (int32_t)(g->meas.t_ms - g->t_state) > 0 && g->meas.venv < V_ENV_SAFE) {
            g->out.drive = false;
            g->out.clk2 = false;
            enter(g, TXS_DRIVE_OFF);
        }
        break;
    case TXS_DRIVE_OFF:
        if ((uint32_t)(g->now - g->t_state) > T_DRIVE_OFF_MS) {
            g->src = TXSRC_NONE;
            receive_outputs(g);
            enter(g, TXS_RX);
        }
        break;
    }
}

const char *txg_state_name(txg_state s) {
    static const char *n[] = {"rx", "relays", "drive", "on", "rampdown", "drive_off", "stuck"};
    return (unsigned)s < sizeof n / sizeof n[0] ? n[s] : "?";
}

const char *txg_source_name(txg_source s) {
    static const char *n[] = {"none", "ptt", "key", "cat", "vox", "tune", "test", "digi", "beacon", "vmem", "sstv"};
    return (unsigned)s < sizeof n / sizeof n[0] ? n[s] : "?";
}

const char *txg_reason_text(txg_reason r) {
    static const char *t[TXR_COUNT] = {
        [TXR_OK] = "ok",
        [TXR_BUSY] = "transmitter busy",
        [TXR_RX_ONLY] = "receive only: the board transmits on 80, 40, 20 and 10 m",
        [TXR_11M_JUMPER] = "11 m locked: JP203 is closed",
        [TXR_11M_SETTING] = "11 m not enabled in the settings",
        [TXR_NOT_FITTED] = "the stage of this band is not fitted",
        [TXR_NOT_ALLOWED] = "no transmit power allowed on this band",
        [TXR_VIN_LOW] = "supply voltage too low",
        [TXR_VIN_HIGH] = "supply voltage too high",
        [TXR_HOT] = "transistor too hot, wait",
        [TXR_NO_SENSORS] = "no readings from the housekeeping ADC",
        [TXR_NOT_ARMED] = "test transmission not armed",
        [TXR_FAULT] = "a fault is latched",
        [TXR_TIMEOUT] = "transmit time limit reached",
        [TXR_HEARTBEAT] = "host heartbeat lost",
        [TXR_SWR] = "SWR too high, tripped",
        [TXR_FWD_LOW] = "forward power missing: drive, stage or relay fault",
        [TXR_IPA_HIGH] = "PA current too high",
        [TXR_RELAY] = "relay readback wrong",
        [TXR_VENV_STUCK] = "envelope voltage does not fall: disconnect the supply",
        [TXR_SI5351] = "synthesizer not locked, or no carrier on CLK2",
        [TXR_REPEATED] = "three trips within 10 s",
        [TXR_DSP_LATE] = "transmit DSP fell behind",
        [TXR_PC_SILENT] = "the computer went silent (PTT watchdog)",
        [TXR_NO_BOARD] = "the settings do not say which board this is (set board)",
        [TXR_WRONG_BOARD] = "the board's ID does not match the setting (set board)",
    };
    return (unsigned)r < TXR_COUNT && t[r] ? t[r] : "?";
}

const char *txg_limit_text(txg_limit l) {
    static const char *t[TXL_COUNT] = {"", "band limit in the settings", "tune or test limit", "supply voltage",
                                       "transistor temperature", "SWR"};
    return (unsigned)l < TXL_COUNT ? t[l] : "?";
}

void txg_fast_build(txg_fast *f, cpl_trip_level level) {
    const float v_per_code = ADC_VREF / ADC_CODES;
    const float floor_v = g_brd->ref_floor_v;   // below about 1 W into SWR 3 nothing can be harmed
    for (int i = 0; i < TXG_FWD_BUCKETS; i++) {
        if (level == CPL_TRIP_OFF) {
            f->ref_max[i] = 0xFFFFu;
            continue;
        }
        float fwd = (float)(i << TXG_FWD_SHIFT) * v_per_code;   // lower edge of the bucket: trips sooner
        float ref = osw_maxf(coupler_trip_ratio(fwd, level) * fwd, floor_v);
        float code = ref / v_per_code;
        f->ref_max[i] = code >= 65535.0f ? 0xFFFFu : (uint16_t)code;
    }
}
