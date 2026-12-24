// The receive DSP of milestone M0: FFT, the spectrum and its levels, the passband and the S-meter text, and the
// invented band of the simulator measured through them.
// SPDX-License-Identifier: MIT
#include <math.h>
#include <string.h>

#include "app.h"
#include "board.h"
#include "fft.h"
#include "rx.h"
#include "simband.h"
#include "spectrum.h"
#include "test.h"

#define PI_D 3.14159265358979323846
#define FS ((double)CODEC_FS_HZ)

static spectrum_t g_sp;   // large: not on the stack

static void test_fft(void) {
    enum { N = 64 };
    cpx x[N], ref[N];
    unsigned s = 12345;
    for (int i = 0; i < N; i++) {
        s = s * 1103515245u + 12345u;
        x[i].re = (float)((s >> 16) & 0x7FFF) / 16384.0f - 1.0f;
        s = s * 1103515245u + 12345u;
        x[i].im = (float)((s >> 16) & 0x7FFF) / 16384.0f - 1.0f;
    }
    for (int k = 0; k < N; k++) {   // the plain DFT
        double re = 0.0, im = 0.0;
        for (int i = 0; i < N; i++) {
            double a = -2.0 * PI_D * k * i / N;
            re += x[i].re * cos(a) - x[i].im * sin(a);
            im += x[i].re * sin(a) + x[i].im * cos(a);
        }
        ref[k].re = (float)re;
        ref[k].im = (float)im;
    }
    fft(x, 6);
    double err = 0.0;
    for (int k = 0; k < N; k++)
        err = fmax(err, fmax(fabs(x[k].re - ref[k].re), fabs(x[k].im - ref[k].im)));
    CHECK(err < 1e-4, "FFT of 64 points against the DFT: error %.2e", err);
}

// A tone through the spectrum: its level in dBFS at the bin, and between two bins.
static float tone_db(double bins, float amp) {
    spec_init(&g_sp, 1);
    static cpx x[SPEC_N];
    for (int i = 0; i < SPEC_N; i++) {
        double a = 2.0 * PI_D * bins * i / SPEC_N;
        x[i].re = amp * (float)cos(a);
        x[i].im = amp * (float)sin(a);
    }
    bool line = spec_push(&g_sp, x, SPEC_N);
    CHECK(line, "one FFT, one line");
    int k = (int)floor(bins + 0.5) + SPEC_N / 2;
    return g_sp.db[k];
}

static void test_spectrum(void) {
    float d = tone_db(100.0, 1.0f);
    CHECK(NEAR(d, 0.0, 0.05), "a full-scale tone on a bin reads 0 dBFS (%.2f)", d);
    d = tone_db(-300.0, 0.01f);
    CHECK(NEAR(d, -40.0, 0.05), "a tone of -40 dBFS on a negative bin (%.2f)", d);
    d = tone_db(100.5, 1.0f);
    CHECK(d < -0.5f && d > -1.0f, "between two bins: the scalloping of Blackman-Harris, about -0.8 dB (%.2f)", d);
    CHECK(NEAR(g_sp.enbw, 2.004, 0.01), "noise bandwidth of the window: %.3f bins", g_sp.enbw);

    spec_init(&g_sp, 3);   // three FFTs per line
    static cpx x[SPEC_N];
    memset(x, 0, sizeof x);
    int lines = 0;
    for (int i = 0; i < 6; i++)
        lines += spec_push(&g_sp, x, SPEC_N / 2);
    CHECK(lines == 1 && g_sp.lines == 1, "3 x 2048 samples make one line of avg 3 (%d)", lines);

    // white noise of -60 dBFS in all: in 10 kHz of 93.75 kHz it is -69.7 dBFS
    spec_init(&g_sp, 8);
    unsigned s = 99;
    float sigma = (float)sqrt(1e-6 / 2.0);
    for (int b = 0; b < 8; b++) {
        for (int i = 0; i < SPEC_N; i++) {
            float g[2];
            for (int c = 0; c < 2; c++) {
                float u = 0.0f;
                for (int k = 0; k < 4; k++) {
                    s = s * 1664525u + 1013904223u;
                    u += (float)(s >> 8) / 16777216.0f;
                }
                g[c] = (u - 2.0f) * 1.7320508f * sigma;
            }
            x[i].re = g[0];
            x[i].im = g[1];
        }
        spec_push(&g_sp, x, SPEC_N);
    }
    float p = spec_band_dbfs(&g_sp, 0.0f, 10000.0f, (float)FS);
    double want = -60.0 + 10.0 * log10(10000.0 / FS);
    CHECK(NEAR(p, want, 0.7), "noise in 10 kHz: %.2f dBFS, %.2f expected", p, want);
}

static void test_rx_text(void) {
    rx_init();   // the default filter widths
    int32_t lo, hi;
    rx_passband(MODE_USB, &lo, &hi);
    CHECK(lo == 300 && hi == 3000, "USB 2.7 kHz: 300 to 3000 Hz (%ld %ld)", (long)lo, (long)hi);
    rx_passband(MODE_LSB, &lo, &hi);
    CHECK(lo == -3000 && hi == -300, "LSB mirrored (%ld %ld)", (long)lo, (long)hi);
    rx_passband(MODE_CW, &lo, &hi);
    CHECK(lo == -250 && hi == 250, "CW 500 Hz around the dial (%ld %ld)", (long)lo, (long)hi);
    char t[16];
    rx_s_text(-73.0f, t, sizeof t);
    CHECK(!strcmp(t, "S9"), "-73 dBm: %s", t);
    rx_s_text(-63.0f, t, sizeof t);
    CHECK(!strcmp(t, "S9+10"), "-63 dBm: %s", t);
    rx_s_text(-121.0f, t, sizeof t);
    CHECK(!strcmp(t, "S1"), "-121 dBm: %s", t);
    rx_s_text(-140.0f, t, sizeof t);
    CHECK(!strcmp(t, "S0"), "-140 dBm: %s", t);
}

// The invented band at 14.2 MHz: the carrier of 14.2198 MHz and the noise floor where nobody transmits.
static void test_simband(void) {
    simband_init(1);
    spec_init(&g_sp, 4);
    static cpx x[SPEC_N];
    for (int b = 0; b < 8; b++) {
        simband_gen(14200000u, 3600.0 + b * SPEC_N / FS, x, SPEC_N);
        spec_push(&g_sp, x, SPEC_N);
    }
    double bin = FS / SPEC_N;
    int kc = (int)lround(19800.0 / bin) + SPEC_N / 2;
    float pk = -200.0f;
    for (int k = kc - 1; k <= kc + 1; k++)
        pk = fmaxf(pk, g_sp.db[k] + SIM_DBM_FS);
    CHECK(pk > -110.5f && pk < -108.5f, "the carrier of -109 dBm at 14.2198 MHz reads %.1f dBm", pk);
    double sum = 0.0;
    int n = 0;
    for (int k = (int)(-40000.0 / bin) + SPEC_N / 2; k < (int)(-30000.0 / bin) + SPEC_N / 2; k++, n++)
        sum += g_sp.pw[k];
    double floor_db = 10.0 * log10(sum / n) + SIM_DBM_FS;
    double want = 10.0 * log10(pow(10.0, simband_noise_dbm_hz(14200000u) / 10.0) +   // the band's and the receiver's
                               pow(10.0, SIM_RX_NOISE_DBM_HZ / 10.0)) + 10.0 * log10(bin * g_sp.enbw);
    CHECK(NEAR(floor_db, want, 1.0), "noise floor per bin %.1f dBm, %.1f expected", floor_db, want);

    // every kind of station (FT8 before, at and after the start of its slot, CW, SSB, AM, FM, carriers): finite
    static const uint32_t los[] = {3573000, 3700000, 7030000, 7074000, 7230000, 14074000, 14200000, 27185000,
                                   28074000, 28400000};
    for (unsigned j = 0; j < sizeof los / sizeof los[0]; j++) {
        simband_init(1);
        int bad = 0;
        double p = 0.0;
        for (int b = 0; b < 8; b++) {   // 3600.45 s: FT8 starts at 0.5 s into the slot
            simband_gen(los[j], 3600.45 + b * SPEC_N / FS, x, SPEC_N);
            for (int i = 0; i < SPEC_N; i++) {
                bad += !isfinite(x[i].re) || !isfinite(x[i].im);
                p += (double)x[i].re * x[i].re + (double)x[i].im * x[i].im;
            }
        }
        double dbm = 10.0 * log10(p / (8.0 * SPEC_N) + 1e-30) + SIM_DBM_FS;
        CHECK(bad == 0 && dbm > -100.0 && dbm < -30.0, "the band at %.3f MHz: %d bad samples, %.1f dBm in all",
              los[j] / 1e6, bad, dbm);
    }
}

void test_dsp(void) {
    test_fft();
    test_spectrum();
    test_rx_text();
    test_simband();
}
