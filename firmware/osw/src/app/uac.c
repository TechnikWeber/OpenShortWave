// SPDX-License-Identifier: MIT
#include "uac.h"

#include <math.h>
#include <string.h>

#include "app.h"
#include "hal.h"
#include "meter.h"
#include "resamp.h"
#include "rx.h"

#define LOW_PER_US (RS_FS_LOW / 1e6)   // samples at 15.625 kHz per microsecond
#define TONE_AMP 0.25f                 // the test tone: -12 dBFS, where the AGC holds the receiver
#define KP 12.9                        // the loop: ppm per sample of fill error ...
#define KI 1.01                        // ... and ppm per sample and second: 0.02 Hz, damping 0.8
#define PPM_MAX 2000.0
#define INTEG_MAX 1500.0
#define AVG (1.0f / 32.0f)             // the fill averaged over 32 packets

_Static_assert(UAC_RING >= METER_N && (UAC_RING & (UAC_RING - 1)) == 0, "usb status measures the newest METER_N");

static struct {
    // radio -> PC, core 0
    bool rx_on;
    uint32_t rx_r;            // the next sample of the receiver's ring
    double rx_due;            // without the codec: samples due by the clock
    uint64_t rx_t_us;
    rs_up_t up;
    float pend[RS_UP_MAX];    // converted, not yet given
    int npend, ipend;
    float tone_hz, tone_ph;
    uint32_t rx_sent, rx_skips;
    float rx_pk, rx_pk_last;
    uint64_t rx_sec_us;
    // PC -> radio: core 0 writes w, core 1 writes r
    volatile bool tx_on, tx_run, monitor;
    rs_down_t down;
    int16_t ring[UAC_RING];
    volatile uint32_t w, r;
    volatile uint32_t tx_under;
    uint32_t under_seen, tx_got, tx_over;
    float fill_avg;
    double integ, ppm;
    float pc_gain;
    bool pc_mute;
    int16_t pc_vol;
    uint64_t drain_t_us;
    double drain_due;
} U;

static inline void fence(void) {
    __atomic_thread_fence(__ATOMIC_SEQ_CST);
}

static inline int16_t to16(float v) {
    float s = v * 32767.0f;
    s = s > 32767.0f ? 32767.0f : s < -32767.0f ? -32767.0f : s;
    return (int16_t)lrintf(s);
}

// ---------------------------------------------------------------- radio -> PC
void uac_rx_start(bool on) {
    U.rx_on = on;
    rs_up_init(&U.up);
    U.npend = U.ipend = 0;
    U.rx_r = *(volatile uint32_t *)&g_rx.audio_w;   // from the newest audio on
    U.rx_due = 0.0;
    U.rx_t_us = 0;
}

static float next_source(bool live) {
    float s = live ? rx_audio_at(U.rx_r) : 0.0f;
    U.rx_r++;
    if (U.tone_hz > 0.0f) {
        s = TONE_AMP * sinf(U.tone_ph);
        U.tone_ph += 6.2831853f * U.tone_hz / (float)RS_FS_LOW;
        if (U.tone_ph > 6.2831853f)
            U.tone_ph -= 6.2831853f;
    }
    return s;
}

int uac_rx_pull(int16_t *out, int max, bool live, uint64_t now_us) {
    int n = 0;
    while (n < max && U.ipend < U.npend)
        out[n++] = to16(U.pend[U.ipend++]);
    uint32_t avail;
    if (live) {
        uint32_t w = *(volatile uint32_t *)&g_rx.audio_w;
        fence();
        avail = w - U.rx_r;
        if (avail > UAC_SKIP) {   // after a stall: the newest 16 ms
            U.rx_r = w - UAC_TARGET;
            avail = UAC_TARGET;
            U.rx_skips++;
        }
    } else {
        if (U.rx_t_us)
            U.rx_due += (double)(now_us - U.rx_t_us) * LOW_PER_US;
        U.rx_t_us = now_us;
        if (U.rx_due > UAC_SKIP) {
            U.rx_due = UAC_TARGET;
            U.rx_skips++;
        }
        avail = (uint32_t)U.rx_due;
    }
    uint32_t used = 0;
    while (n < max && used < avail) {
        U.npend = rs_up_push(&U.up, next_source(live), U.pend);
        U.ipend = 0;
        used++;
        while (n < max && U.ipend < U.npend)
            out[n++] = to16(U.pend[U.ipend++]);
    }
    if (!live)
        U.rx_due -= used;
    for (int i = 0; i < n; i++) {
        float m = fabsf((float)out[i]) * (1.0f / 32767.0f);
        U.rx_pk = m > U.rx_pk ? m : U.rx_pk;
    }
    if (now_us - U.rx_sec_us >= 1000000u) {
        U.rx_pk_last = U.rx_pk;
        U.rx_pk = 0.0f;
        U.rx_sec_us = now_us;
    }
    U.rx_sent += (uint32_t)n;
    return n;
}

// ---------------------------------------------------------------- PC -> radio
void uac_tx_start(bool on) {
    U.tx_run = false;   // core 1 stops taking before the ring starts anew
    fence();
    U.tx_on = on;
    rs_down_init(&U.down);
    rs_down_trim(&U.down, U.integ);   // the PC's clock as last measured
    U.w = U.r;
    U.under_seen = U.tx_under;
    U.fill_avg = 0.0f;
}

void uac_tx_volume(bool mute, int16_t vol_db256) {
    U.pc_mute = mute;
    U.pc_vol = vol_db256;
    U.pc_gain = powf(10.0f, (float)vol_db256 / (256.0f * 20.0f));
}

void uac_tx_push(const int16_t *in, int n) {
    if (!U.tx_on)
        return;
    float g = U.pc_mute ? 0.0f : U.pc_gain * (1.0f / 32768.0f);
    uint32_t r = U.r;
    fence();
    uint32_t w = U.w;
    if ((int32_t)(w - r) < 0)   // core 1 took one more while the stream started anew
        w = r;
    for (int i = 0; i < n; i++) {
        float v;
        if (rs_down_push(&U.down, (float)in[i] * g, &v)) {
            if (w - r >= UAC_RING) {   // nobody takes them
                U.tx_over++;
                continue;
            }
            U.ring[w & (UAC_RING - 1)] = to16(v);
            w++;
        }
    }
    fence();
    U.w = w;
    U.tx_got += (uint32_t)n;
    // the loop: from the ring's fill, the PC's clock
    if (U.tx_under != U.under_seen) {   // core 1 ran it empty: fill it again before it takes more
        U.under_seen = U.tx_under;
        U.tx_run = false;
    }
    float fill = (float)(w - r);
    if (!U.tx_run) {
        if (fill >= UAC_TARGET) {
            U.fill_avg = fill;
            U.tx_run = true;
        }
        return;
    }
    U.fill_avg += (fill - U.fill_avg) * AVG;
    double e = (double)U.fill_avg - UAC_TARGET;
    U.integ += KI * e * 1e-3;   // one packet a millisecond
    U.integ = U.integ > INTEG_MAX ? INTEG_MAX : U.integ < -INTEG_MAX ? -INTEG_MAX : U.integ;
    double ppm = KP * e + U.integ;
    U.ppm = ppm > PPM_MAX ? PPM_MAX : ppm < -PPM_MAX ? -PPM_MAX : ppm;
    rs_down_trim(&U.down, U.ppm);
}

bool uac_tx_take(float *v) {
    if (!U.tx_run)
        return false;
    uint32_t w = U.w, r = U.r;
    fence();
    if (r == w) {
        U.tx_under++;
        return false;
    }
    *v = (float)U.ring[r & (UAC_RING - 1)] * (1.0f / 32768.0f);
    fence();
    U.r = r + 1;
    return true;
}

void uac_tx_drain(uint64_t now_us) {
    if (U.drain_t_us)
        U.drain_due += (double)(now_us - U.drain_t_us) * LOW_PER_US;
    U.drain_t_us = now_us;
    float v;
    while (U.drain_due >= 1.0) {
        U.drain_due -= 1.0;
        if (!uac_tx_take(&v)) {
            U.drain_due = 0.0;
            break;
        }
    }
}

bool uac_monitor(void) {
    return U.monitor;
}

void uac_set_tone(float hz) {
    U.tone_hz = hz;
}

uint32_t uac_tx_got(void) {
    return U.tx_got;
}

void uac_get(uac_state *s, uint64_t now_us) {
    memset(s, 0, sizeof *s);
    s->rx_on = U.rx_on;
    s->tx_on = U.tx_on;
    s->tx_running = U.tx_run;
    s->monitor = U.monitor;
    s->tone_hz = U.tone_hz;
    s->rx_sent = U.rx_sent;
    s->rx_skips = U.rx_skips;
    s->rx_peak = now_us - U.rx_sec_us < 2000000u ? (U.rx_pk_last > U.rx_pk ? U.rx_pk_last : U.rx_pk) : 0.0f;
    s->tx_got = U.tx_got;
    s->tx_over = U.tx_over;
    s->tx_under = U.tx_under;
    s->fill = (int)(U.w - U.r);
    s->ppm = (float)U.ppm;
    s->pc_mute = U.pc_mute;
    s->pc_db = (float)U.pc_vol / 256.0f;
}

// ---------------------------------------------------------------- console
static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: %s", u);
    return -1;
}

static float ring_at(void *ctx, uint32_t i) {   // the PC's audio, the newest METER_N samples
    uint32_t first = *(uint32_t *)ctx;
    return (float)U.ring[(first + i) & (UAC_RING - 1)] * (1.0f / 32768.0f);
}

static void out_state(out_t *o) {
    uac_state s;
    uac_get(&s, hal_us());
    out_obj(o, "to_pc");
    out_bool(o, "streaming", s.rx_on);
    out_uint(o, "samples", s.rx_sent);
    out_uint(o, "skips", s.rx_skips);
    out_float(o, "peak", s.rx_peak, 4);   // the largest sample in the last second
    out_float(o, "tone_hz", s.tone_hz, 0);
    out_close(o);
    out_obj(o, "from_pc");
    out_bool(o, "streaming", s.tx_on);
    out_bool(o, "running", s.tx_running);
    out_uint(o, "samples", s.tx_got);
    out_uint(o, "dropped", s.tx_over);
    out_uint(o, "missing", s.tx_under);
    out_int(o, "fill", s.fill);
    out_float(o, "clock_ppm", s.ppm, 1);
    out_bool(o, "pc_mute", s.pc_mute);
    out_float(o, "pc_volume_db", s.pc_db, 1);
    out_bool(o, "monitor", s.monitor);
    if (s.tx_on) {   // what the PC sends: its level and strongest tone, the newest 65 ms
        uint32_t first = U.w - METER_N;
        meter_t m;
        meter_measure(ring_at, &first, METER_N, (float)RS_FS_LOW, &m);
        out_float(o, "rms_dbfs", m.rms_dbfs, 1);
        out_float(o, "peak", m.peak, 4);
        out_float(o, "tone_hz", m.tone_hz, 1);
        out_float(o, "tone_dbfs", m.tone_dbfs, 1);
    }
    out_close(o);
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_state(o);
    return 0;
}

static int c_tone(out_t *o, int argc, char **argv) {
    long hz;
    if (argc >= 2 && !strcmp(argv[1], "off"))
        uac_set_tone(0.0f);
    else if (argc >= 2 && parse_long(argv[1], &hz) && hz >= 100 && hz <= 5000)
        uac_set_tone((float)hz);
    else
        return usage(o, "usb tone <100-5000> | off   a tone to the PC instead of the receiver (-12 dBFS)");
    out_state(o);
    return 0;
}

static int c_monitor(out_t *o, int argc, char **argv) {
    bool v;
    if (argc < 2 || !parse_onoff(argv[1], &v))
        return usage(o, "usb monitor on|off   the PC's audio to the loudspeaker instead of the receiver");
    U.monitor = v;
    out_state(o);
    return 0;
}

static const char *const k_card[UAC_CARD_COUNT] = {"default", "headset", "line", "radio"};

int uac_card(void) {
    int c = g_app.set.usb_card;
    return c > UAC_CARD_DEFAULT && c < UAC_CARD_COUNT ? c : UAC_CARD_FIRMWARE;
}

static int c_card(out_t *o, int argc, char **argv) {
    if (argc >= 2) {
        int c = -1;
        for (int i = 0; i < UAC_CARD_COUNT; i++)
            if (!strcmp(argv[1], k_card[i]))
                c = i;
        if (c < 0)
            return usage(o, "usb card default|headset|line|radio   how the PC sees the sound card");
        int was = uac_card();
        g_app.set.usb_card = (uint8_t)c;
        if (uac_card() != was)
            hal_usb_reconnect();   // the PC enumerates the radio anew: its serial ports go and come back too
    }
    out_str(o, "card", k_card[uac_card()]);
    out_str(o, "setting", k_card[g_app.set.usb_card < UAC_CARD_COUNT ? g_app.set.usb_card : 0]);
    if (argc >= 2)
        out_str(o, "save", "set save keeps it");
    return 0;
}

static const cons_cmd k_usb[] = {
    {"status", "", "the sound card: streams, fill, the PC's clock, the PC's level and tone", c_status},
    {"tone", "<Hz> | off", "a test tone to the PC instead of the receiver", c_tone},
    {"monitor", "on|off", "the PC's audio to the loudspeaker", c_monitor},
    {"card", "[default|headset|line|radio]", "how the PC sees the sound card (Windows' voice processing)", c_card},
};
static const cons_group g_usb = {"usb", "the USB sound card (48 kHz, one channel each way)", k_usb,
                                 (int)(sizeof k_usb / sizeof k_usb[0])};

void uac_init(cons *con) {
    rs_init();
    uac_tx_volume(false, 0);
    uac_rx_start(false);
    uac_tx_start(false);
    if (con)
        cons_add(con, &g_usb);
}
