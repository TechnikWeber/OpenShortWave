// The USB sound card without USB: the rate converters (tones through both directions, their level and their spurs),
// the loop that follows the PC's clock (fast, slow, exact), the receiver's audio to the PC with and without the
// codec, a stall that skips.
// SPDX-License-Identifier: MIT
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "resamp.h"
#include "rx.h"
#include "test.h"
#include "uac.h"

#define PI_D 3.14159265358979323846

// Amplitude of the tone at f (cycles per sample) in y, and the rest's power against it [dB].
static void fit(const float *y, int n, double f, double *amp, double *snr_db) {
    double c = 0.0, s = 0.0;
    for (int i = 0; i < n; i++) {
        c += y[i] * cos(2.0 * PI_D * f * i);
        s += y[i] * sin(2.0 * PI_D * f * i);
    }
    double a = 2.0 * c / n, b = 2.0 * s / n, ps = 0.0, pe = 0.0;
    for (int i = 0; i < n; i++) {
        double v = a * cos(2.0 * PI_D * f * i) + b * sin(2.0 * PI_D * f * i);
        ps += v * v;
        pe += (y[i] - v) * (y[i] - v);
    }
    *amp = sqrt(a * a + b * b);
    *snr_db = 10.0 * log10(ps / (pe + 1e-30));
}

// The same at the frequency within +-10 ppm of f that fits best (returned): after a minute the loop may still hold
// the PC's clock a few ppm off, which moves the tone, not its purity.
static double fit_near(const float *y, int n, double f, double *amp, double *snr_db) {
    double fb = f, best = -1e30;
    for (int pass = 0; pass < 2; pass++) {
        double c = fb, step = pass ? 0.1e-6 : 1e-6;
        for (int k = -10; k <= 10; k++) {
            double ff = c * (1.0 + k * step), a, s;
            fit(y, n, ff, &a, &s);
            if (s > best) {
                best = s;
                fb = ff;
                *amp = a;
                *snr_db = s;
            }
        }
    }
    return fb;
}

static float g_buf[48000 + 8];

static void up_tones(void) {
    static const double k_hz[] = {300.0, 1000.0, 2000.0, 3000.0, 4000.0};
    for (size_t t = 0; t < sizeof k_hz / sizeof k_hz[0]; t++) {
        rs_up_t s;
        rs_up_init(&s);
        int n = 0;
        for (int i = 0; i < 15625; i++) {   // one second
            float o[RS_UP_MAX];
            int k = rs_up_push(&s, 0.5f * (float)sin(2.0 * PI_D * k_hz[t] / RS_FS_LOW * i), o);
            for (int j = 0; j < k && n < 48000 + 8; j++)
                g_buf[n++] = o[j];
        }
        double amp, snr;
        fit(g_buf + 4000, 40000, k_hz[t] / RS_FS_USB, &amp, &snr);
        CHECK(n == 48000 && NEAR(20.0 * log10(amp / 0.5), 0.0, 0.1) && snr >= 60.0,
              "15.625 -> 48 kHz, %.0f Hz: %d samples in a second, %+.3f dB, %.1f dB clean", k_hz[t], n,
              20.0 * log10(amp / 0.5), snr);
    }
}

static void down_tones(void) {
    static const double k_hz[] = {300.0, 1000.0, 2000.0, 3000.0, 4000.0};
    const double ppm = 300.0;   // the PC's clock fast
    for (size_t t = 0; t < sizeof k_hz / sizeof k_hz[0]; t++) {
        rs_down_t s;
        rs_down_init(&s);
        rs_down_trim(&s, ppm);
        int n = 0;
        for (int i = 0; i < 48000; i++) {
            float o;
            if (rs_down_push(&s, 0.5f * (float)sin(2.0 * PI_D * k_hz[t] / RS_FS_USB * i), &o) && n < 48000)
                g_buf[n++] = o;
        }
        // the PC's tone at f in its time is f (1 + ppm) in the radio's
        double amp, snr;
        fit(g_buf + 1000, 13000, k_hz[t] * (1.0 + ppm * 1e-6) / RS_FS_LOW, &amp, &snr);
        int want = (int)lround(48000.0 / (3.072 * (1.0 + ppm * 1e-6)));
        CHECK(abs(n - want) <= 2 && NEAR(20.0 * log10(amp / 0.5), 0.0, 0.1) && snr >= 60.0,
              "48 -> 15.625 kHz, %.0f Hz, the PC 300 ppm fast: %d samples (%d), %+.3f dB, %.1f dB clean", k_hz[t], n,
              want, 20.0 * log10(amp / 0.5), snr);
    }
}

// The PC sends a 1 kHz tone with its clock off by ppm; core 1 takes 15625 samples a second of the radio's. After a
// minute the loop has found the PC's clock and holds the fill.
static void follow_clock(double ppm) {
    uac_init(NULL);
    uac_tx_start(true);
    double pc_due = 0.0, take_due = 0.0, ph = 0.0;
    int n_last = 0;
    uac_state st;
    for (int ms = 0; ms < 60000; ms++) {
        pc_due += 48.0 * (1.0 + ppm * 1e-6);   // one packet a millisecond of the PC's, here in the radio's time
        int n = (int)pc_due;
        pc_due -= n;
        int16_t pkt[50];
        for (int i = 0; i < n; i++) {
            pkt[i] = (int16_t)lrint(16384.0 * sin(ph));
            ph += 2.0 * PI_D * 1000.0 / 48000.0;
        }
        uac_tx_push(pkt, n);
        take_due += RS_FS_LOW / 1000.0;
        while (take_due >= 1.0) {
            take_due -= 1.0;
            float v;
            bool got = uac_tx_take(&v);
            if (ms >= 59000 && got && n_last < 15625)
                g_buf[n_last++] = v;
        }
        if (ms == 30000)
            uac_get(&st, 0);
    }
    uac_state end;
    uac_get(&end, 0);
    double amp = 0.0, snr = 0.0, f0 = 1000.0 * (1.0 + ppm * 1e-6) / RS_FS_LOW;
    double off = (fit_near(g_buf, n_last, f0, &amp, &snr) / f0 - 1.0) * 1e6;
    CHECK(NEAR(end.ppm, ppm, 10.0) && abs(end.fill - UAC_TARGET) <= 24 && end.tx_over == 0 &&
              end.tx_under == st.tx_under,
          "the PC %+.0f ppm: the loop finds %+.1f ppm, the ring %d (%d), dropped %u, missing %u after 30 s %u",
          ppm, end.ppm, end.fill, UAC_TARGET, end.tx_over, end.tx_under, st.tx_under);
    CHECK(n_last > 15000 && NEAR(20.0 * log10(amp / 0.5), 0.0, 0.2) && snr >= 55.0 && fabs(off) <= 10.0,
          "the PC %+.0f ppm: its 1 kHz tone at the radio %+.2f dB, %.1f dB clean, %+.1f ppm off (%d samples)", ppm,
          20.0 * log10(amp / 0.5), snr, off, n_last);
    uac_tx_start(false);
}

// The receiver's audio to the PC: core 1 writes 15625 samples a second, the PC takes 48 a millisecond from a FIFO
// of 512 that is filled as far as it has room.
static void to_pc_live(void) {
    uac_init(NULL);
    g_rx.audio_w = 100000;
    uac_rx_start(true);
    double due = 0.0, ph = 0.0;
    int fifo = 0, total = 0, kept = 0;
    for (int ms = 0; ms < 10000; ms++) {
        due += RS_FS_LOW / 1000.0;
        while (due >= 1.0) {
            due -= 1.0;
            g_rx.audio[g_rx.audio_w & (RX_AUDIO_N - 1)] = (float)(0.5 * sin(ph));
            g_rx.audio_w++;
            ph += 2.0 * PI_D * 1000.0 / RS_FS_LOW;
        }
        int16_t buf[512];
        int n = uac_rx_pull(buf, 512 - fifo, true, (uint64_t)ms * 1000u);
        for (int i = 0; i < n; i++)
            if (ms >= 9000 && kept < 40000)
                g_buf[kept++] = (float)buf[i] / 32767.0f;
        fifo += n;
        total += n;
        fifo -= fifo >= 48 ? 48 : fifo;
    }
    uac_state st;
    uac_get(&st, 0);
    double amp, snr;
    fit(g_buf + 1000, kept - 2000, 1000.0 / RS_FS_USB, &amp, &snr);
    CHECK(abs(total - 480000) <= 600 && st.rx_skips == 0 && NEAR(20.0 * log10(amp / 0.5), 0.0, 0.1) && snr >= 60.0,
          "receiver to the PC: %d samples in 10 s (480000), %u skips, its 1 kHz tone %+.3f dB, %.1f dB clean", total,
          st.rx_skips, 20.0 * log10(amp / 0.5), snr);
    // core 0 stalls for 100 ms: the backlog goes, the newest 16 ms stay
    for (int i = 0; i < 1563; i++)
        g_rx.audio[g_rx.audio_w++ & (RX_AUDIO_N - 1)] = 0.0f;
    int16_t buf[512];
    uac_rx_pull(buf, 512, true, 10100000u);
    uac_get(&st, 0);
    CHECK(st.rx_skips == 1, "after a stall of 100 ms: %u skip", st.rx_skips);
    uac_rx_start(false);
}

// The bench: no codec, the test tone by the clock.
static void to_pc_clock(void) {
    uac_init(NULL);
    uac_rx_start(true);
    int total = 0, kept = 0;
    uac_set_tone(700.0f);
    for (int ms = 0; ms < 2000; ms++) {
        int16_t buf[100];
        int n = uac_rx_pull(buf, 100, false, 5000000u + (uint64_t)ms * 1000u);
        for (int i = 0; i < n; i++)
            if (ms >= 1000 && kept < 40000)
                g_buf[kept++] = (float)buf[i] / 32767.0f;
        total += n;
    }
    double amp, snr;
    fit(g_buf + 500, kept - 1000, 700.0 / RS_FS_USB, &amp, &snr);
    CHECK(abs(total - 96000) <= 100 && NEAR(amp, 0.25, 0.003) && snr >= 60.0,
          "the bench: %d samples by the clock in 2 s (96000), the 700 Hz tone at %.4f (0.25), %.1f dB clean", total,
          amp, snr);
    uac_set_tone(0.0f);
    uac_rx_start(false);
}

void test_uac(void) {
    up_tones();
    down_tones();
    follow_clock(300.0);
    follow_clock(-500.0);
    follow_clock(0.0);
    to_pc_live();
    to_pc_clock();
}
