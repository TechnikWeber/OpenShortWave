// SPDX-License-Identifier: MIT
#include "simband.h"

#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "bands.h"
#include "board.h"
#include "ft8/constants.h"
#include "ft8/encode.h"
#include "ft8/message.h"
#include "ft8rx.h"
#include "rx.h"
#include "simpic.h"
#include "sstv.h"

#define FS ((double)CODEC_FS_HZ)
#define TWO_PI 6.283185307179586
#define NFORM 3
#define ODD 0x80   // FT8: transmits in the odd slots

typedef struct {
    uint32_t f_hz;      // carrier; SSB: the suppressed carrier; FT8, FT4: the lowest tone
    char kind;          // U, L: SSB upper, lower sideband; C: CW; F: FT8; G: FT4; A: AM; M: FM; K: a carrier;
                        // S: SSTV, in the band's sideband
    int8_t dbm;         // level: the carrier; SSB: the loudest syllables; CW, FT8 and FT4: key down
    uint8_t p;          // SSB, AM, FM: per cent of the time on the air; CW: words per minute;
                        // FT8, FT4: per cent of its slots (| ODD for the odd slots)
    const char *text;   // CW: the message, letters, digits and single spaces
} st_def;

// Invented stations. The levels of the SSB stations are those of the mockup (tools/ui_mockup.py) on 20 m.
static const st_def k_st[] = {
    // 80 m: CW, FT8 on 3.573, SSB on the lower sideband
    {3512000, 'C', -88, 22, "CQ CQ DE Q1RAB Q1RAB K"},
    {3527300, 'C', -95, 18, "Q2DF DE Q3HG UR RST 579 579 BK"},
    {3548100, 'C', -101, 15, "CQ DE Q4KL Q4KL K"},
    {3573480, 'F', -97, 70, NULL},
    {3573910, 'F', -104, 60 | ODD, NULL},
    {3574240, 'F', -92, 70, NULL},
    {3574660, 'F', -110, 50 | ODD, NULL},
    {3575050, 'F', -101, 70, NULL},
    {3575430, 'F', -107, 60 | ODD, NULL},
    {3615000, 'L', -78, 60, NULL},
    {3640000, 'L', -70, 85, NULL},
    {3665000, 'L', -86, 50, NULL},
    {3690000, 'L', -66, 80, NULL},
    {3720000, 'L', -83, 60, NULL},
    {3745000, 'L', -75, 70, NULL},
    {3775000, 'L', -89, 40, NULL},
    // 40 m: CW, FT8 on 7.074, SSB on the lower sideband, broadcasters above 7.2 MHz
    {7004500, 'C', -84, 26, "CQ DX CQ DX DE Q1DX Q1DX K"},
    {7012800, 'C', -97, 20, "Q8AA DE Q6BB R R FB OM 73 TU"},
    {7021500, 'C', -90, 24, "TEST Q5TT TEST"},
    {7030200, 'C', -106, 13, "CQ QRP DE Q2PP Q2PP K"},
    {7074350, 'F', -90, 70, NULL},
    {7074720, 'F', -98, 70 | ODD, NULL},
    {7075080, 'F', -86, 60, NULL},
    {7075460, 'F', -104, 70 | ODD, NULL},
    {7075810, 'F', -95, 70, NULL},
    {7076190, 'F', -109, 50 | ODD, NULL},
    {7076530, 'F', -100, 70, NULL},
    {7076880, 'F', -93, 60 | ODD, NULL},
    {7064000, 'L', -79, 60, NULL},
    {7088000, 'L', -73, 70, NULL},
    {7105000, 'L', -86, 50, NULL},
    {7121000, 'L', -64, 80, NULL},
    {7136000, 'L', -92, 40, NULL},
    {7153000, 'L', -77, 60, NULL},
    {7168000, 'L', -70, 70, NULL},
    {7182000, 'L', -88, 50, NULL},
    {7195000, 'L', -82, 40, NULL},
    {7205000, 'A', -55, 100, NULL},
    {7215000, 'A', -62, 100, NULL},
    {7235000, 'A', -50, 100, NULL},
    {7265000, 'A', -58, 100, NULL},
    {7280000, 'A', -66, 100, NULL},
    // 20 m: CW, FT8 on 14.074, SSB on the upper sideband (around 14.2 MHz as in the mockup)
    {14010500, 'C', -95, 28, "CQ CQ DE Q1ABC Q1ABC K"},
    {14023500, 'C', -86, 22, "Q7XY DE Q2KLM TNX FER CALL UR RST 599 599 NAME JO BK"},
    {14031200, 'C', -104, 16, "CQ DE Q3DEF Q3DEF K"},
    {14044800, 'C', -98, 25, "TEST Q4GH TEST"},
    {14056700, 'C', -110, 14, "CQ CQ CQ DE Q5QRP Q5QRP PSE K"},
    {14074420, 'F', -96, 70, NULL},
    {14074760, 'F', -108, 70 | ODD, NULL},
    {14075130, 'F', -101, 60, NULL},
    {14075490, 'F', -112, 70 | ODD, NULL},
    {14075715, 'F', -99, 70, NULL},
    {14076040, 'F', -115, 50 | ODD, NULL},
    {14076380, 'F', -104, 70, NULL},
    {14076610, 'F', -97, 60 | ODD, NULL},
    {14145000, 'U', -86, 50, NULL},
    {14155000, 'U', -95, 40, NULL},
    {14179000, 'U', -76, 70, NULL},
    {14185500, 'U', -90, 60, NULL},
    {14192500, 'C', -91, 18, "CQ CQ DE Q6CW Q6CW K"},
    {14200000, 'U', -60, 95, NULL},
    {14210500, 'U', -82, 50, NULL},
    {14216000, 'U', -98, 55, NULL},
    {14219800, 'K', -109, 100, NULL},
    {14225000, 'U', -91, 60, NULL},
    {14243000, 'U', -82, 50, NULL},
    {14260000, 'U', -88, 40, NULL},
    {14285000, 'U', -74, 60, NULL},
    {14300000, 'U', -98, 30, NULL},
    {14325000, 'U', -84, 50, NULL},
    // 11 m: CB channels, FM and AM, SSB on channels 35 and 38
    {27065000, 'A', -80, 30, NULL},
    {27125000, 'M', -74, 40, NULL},
    {27185000, 'M', -68, 60, NULL},
    {27205000, 'M', -90, 30, NULL},
    {27255000, 'M', -85, 30, NULL},
    {27355000, 'U', -86, 40, NULL},
    {27385000, 'L', -80, 50, NULL},
    // 10 m: CW, FT8 on 28.074, beacons, SSB, AM and FM
    {28018000, 'C', -102, 20, "CQ CQ DE Q3TEN Q3TEN K"},
    {28035000, 'C', -97, 24, "Q1AB DE Q9ZZ GM UR 559 559 BK"},
    {28074550, 'F', -104, 60, NULL},
    {28075020, 'F', -112, 60 | ODD, NULL},
    {28075600, 'F', -100, 50, NULL},
    {28076150, 'F', -116, 60 | ODD, NULL},
    {28076500, 'F', -108, 50, NULL},
    {28200000, 'C', -105, 15, "VVV DE Q1BCN Q1BCN"},
    {28222500, 'C', -112, 12, "VVV DE Q2BCN"},
    {28390000, 'U', -89, 40, NULL},
    {28455000, 'U', -82, 50, NULL},
    {28495000, 'U', -93, 30, NULL},
    {28560000, 'U', -87, 40, NULL},
    {29000000, 'A', -90, 30, NULL},
    {29600000, 'M', -86, 25, NULL},
    {29640000, 'M', -94, 20, NULL},
    // FT4 on 7.0475 and 14.080 MHz (at the end, so that the stations before keep their numbers)
    {7048120, 'G', -92, 70, NULL},
    {7048560, 'G', -100, 70 | ODD, NULL},
    {7048930, 'G', -88, 60, NULL},
    {7049370, 'G', -104, 70 | ODD, NULL},
    {7049810, 'G', -96, 60, NULL},
    {7050240, 'G', -98, 50 | ODD, NULL},
    {14080640, 'G', -100, 70, NULL},
    {14081050, 'G', -94, 60 | ODD, NULL},
    {14081720, 'G', -106, 70, NULL},
    {14082290, 'G', -98, 60 | ODD, NULL},
    // SSTV on the bands' image centres of activity
    {3735000, 'S', -70, 0, NULL},
    {7165000, 'S', -74, 0, NULL},
    {14230000, 'S', -80, 0, NULL},
    {28680000, 'S', -84, 0, NULL},
};
#define NST ((int)(sizeof k_st / sizeof k_st[0]))

typedef struct {
    cpx ph, rot;            // carrier phasor and its turn per sample
    double rot_for;         // the offset from the LO the turn was made for [Hz]
    uint32_t rng;
    float amp;              // amplitude at full level
    float mscale;           // AM, FM: formants() to a modulation of about 0.5 rms
    float env;              // envelope now
    // voice: over (on the air or not), phrase (talking or a pause), syllable (a sound or a gap); samples left
    int32_t over, phrase, syl;
    bool in_over, in_phrase, in_syl;
    float syl_amp;
    float r[NFORM], g1[NFORM], g2[NFORM];
    cpx pole[NFORM], z1[NFORM], z2[NFORM];
    cpx mph;                // FM: the modulation phasor
    // CW
    int ci, ei;             // character and element of the message
    int32_t key_left;
    bool key;
    // FT8, FT4
    long slot;
    bool tx;
    uint8_t sym[FT4_NN];
    uint32_t ft8_n;         // its transmissions so far
    // fading
    float fade_ph, fade_rate;
} st_run;

static st_run g_s[NST];
static uint32_t g_rng = 1;
static void resp_init(void);
static void tv_init(void);

static struct {
    float g, c, s;         // I/Q error: 1 / gain, cos and sin of the phase
    bool iq;
    uint32_t f_hz;         // the test carrier, 0 for none
    float amp;
    cpx ph, rot;
    double rot_for;
} g_x = {.g = 1.0f, .c = 1.0f};

static inline uint32_t xs(uint32_t *s) {
    uint32_t x = *s;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    return *s = x;
}

static inline float uni(uint32_t *s) {   // [0, 1)
    return (float)(xs(s) >> 8) * (1.0f / 16777216.0f);
}

static inline float gauss(uint32_t *s) {   // about normal, variance 1
    return (uni(s) + uni(s) + uni(s) + uni(s) - 2.0f) * 1.7320508f;
}

static int32_t secs(float s) {
    return (int32_t)(s * (float)FS) + 1;
}

static float expo(uint32_t *s, float mean) {
    return -mean * logf(1.0f - uni(s));
}

float simband_noise_dbm_hz(uint32_t f_hz) {
    // galactic and man-made noise of a quiet site, rising towards the lower bands
    return -141.0f - 20.0f * log10f((float)f_hz / 14.2e6f);
}

// ---------------------------------------------------------------- voices
static const float k_fc[NFORM] = {600.0f, 1300.0f, 2200.0f};   // formants [Hz from the carrier]
static const float k_fsd[NFORM] = {90.0f, 160.0f, 200.0f};     // their spread from syllable to syllable
static const float k_fbw[NFORM] = {330.0f, 480.0f, 380.0f};    // their bandwidths
static const float k_fw[NFORM] = {1.0f, 0.71f, 0.47f};         // their amplitudes

static void set_formants(st_run *s, float sign) {
    for (int k = 0; k < NFORM; k++) {
        float f = k_fc[k] + k_fsd[k] * gauss(&s->rng);
        float th = (float)(TWO_PI * f / FS) * sign;
        s->pole[k].re = s->r[k] * cosf(th);
        s->pole[k].im = s->r[k] * sinf(th);
    }
}

// Two one-pole resonators per formant on complex noise: the spectrum of a voice on one side of the carrier.
static inline cpx formants(st_run *s) {
    cpx x = {uni(&s->rng) * 2.0f - 1.0f, uni(&s->rng) * 2.0f - 1.0f}, y = {0.0f, 0.0f};
    for (int k = 0; k < NFORM; k++) {
        cpx p = s->pole[k], *a = &s->z1[k], *b = &s->z2[k];
        float ar = s->g1[k] * x.re + p.re * a->re - p.im * a->im;
        float ai = s->g1[k] * x.im + p.re * a->im + p.im * a->re;
        a->re = ar;
        a->im = ai;
        float br = s->g2[k] * ar + p.re * b->re - p.im * b->im;
        float bi = s->g2[k] * ai + p.re * b->im + p.im * b->re;
        b->re = br;
        b->im = bi;
        y.re += br;
        y.im += bi;
    }
    return y;
}

// Power of formants() for the noise it draws: (2/3) sum w^2 E2(r), E2 the energy of the two-stage response.
static float formant_power(const st_run *s) {
    double p = 0.0;
    for (int k = 0; k < NFORM; k++) {
        double r = s->r[k], q = r * r;
        double e2 = pow(1.0 - r, 4) * (1.0 + q) / pow(1.0 - q, 3);
        p += (double)k_fw[k] * k_fw[k] * e2;
    }
    return (float)(p * 2.0 / 3.0);
}

// One sample of the talk rhythm: overs, phrases, syllables. busy: share of the time in overs (1 = always).
static void voice_tick(st_run *s, float busy, float sign) {
    if (--s->over <= 0) {
        s->in_over = busy >= 1.0f || !s->in_over;
        s->over = secs(s->in_over ? 8.0f + expo(&s->rng, 20.0f) : 4.0f + expo(&s->rng, 25.0f * (1.0f - busy) / busy));
        s->phrase = 0;
    }
    if (--s->phrase <= 0) {
        s->in_phrase = !s->in_phrase;
        s->phrase = secs(s->in_phrase ? 1.2f + expo(&s->rng, 1.8f) : 0.15f + expo(&s->rng, 0.35f));
        s->syl = 0;
    }
    if (--s->syl <= 0) {
        s->in_syl = s->in_over && s->in_phrase && !s->in_syl;
        s->syl = secs(s->in_syl ? 0.07f + expo(&s->rng, 0.12f) : 0.03f + expo(&s->rng, 0.06f));
        if (s->in_syl) {
            s->syl_amp = 0.35f + 0.65f * uni(&s->rng);
            set_formants(s, sign);
        }
    }
}

// ---------------------------------------------------------------- Morse
static const char *morse(char c) {
    static const char *const az[26] = {".-",   "-...", "-.-.", "-..",  ".",   "..-.", "--.",  "....", "..",
                                       ".---", "-.-",  ".-..", "--",   "-.",  "---",  ".--.", "--.-", ".-.",
                                       "...",  "-",    "..-",  "...-", ".--", "-..-", "-.--", "--.."};
    static const char *const d09[10] = {"-----", ".----", "..---", "...--", "....-",
                                        ".....", "-....", "--...", "---..", "----."};
    if (c >= 'A' && c <= 'Z')
        return az[c - 'A'];
    if (c >= '0' && c <= '9')
        return d09[c - '0'];
    if (c == '/')
        return "-..-.";
    if (c == '?')
        return "..--..";
    return ".";
}

// The key changes: the next element, or the gap after the one that ended.
static void cw_next(st_run *s, const st_def *d, int32_t unit) {
    const char *t = d->text;
    if (s->key) {   // an element ended
        s->key = false;
        if (morse(t[s->ci])[s->ei + 1]) {
            s->ei++;
            s->key_left = unit;
            return;
        }
        s->ei = 0;
        s->ci++;
        if (t[s->ci] == '\0') {   // the message is out: a pause before the next call
            s->ci = 0;
            s->key_left = secs(2.0f + expo(&s->rng, 5.0f));
        } else if (t[s->ci] == ' ') {
            s->ci++;
            s->key_left = 7 * unit;
        } else {
            s->key_left = 3 * unit;
        }
        return;
    }
    s->key = true;
    s->key_left = (morse(t[s->ci])[s->ei] == '-' ? 3 : 1) * unit;
}

// ---------------------------------------------------------------- the band
void simband_set_iq(float gain, float phase_deg) {
    double ph = (double)phase_deg * TWO_PI / 360.0;
    g_x.g = gain > 0.0f ? 1.0f / gain : 1.0f;
    g_x.c = (float)cos(ph);
    g_x.s = (float)sin(ph);
    g_x.iq = gain != 1.0f || phase_deg != 0.0f;
}

static int g_bank = -1;   // simband_set_bank

void simband_set_bank(int bank) {
    g_bank = bank >= 0 && bank < OSW_BANK_COUNT ? bank : -1;
}

// The receiver of the bank in use: the antenna level of full scale [dBm], and its own noise [full scale^2/Hz] from the
// noise figures of sim/qsd.
static float bank_fs(void) {
    static const float fs[OSW_BANK_COUNT] = RX_DBM_FS;
    return g_bank < 0 ? SIM_DBM_FS : fs[g_bank];
}
static float own_noise(void) {
    static const float nf[OSW_BANK_COUNT] = {13.7f, 14.1f, 15.1f, 16.9f};
    return powf(10.0f, ((g_bank < 0 ? SIM_RX_NOISE_DBM_HZ : nf[g_bank] - 174.0f) - bank_fs()) / 10.0f);
}

// The amplitude a signal at f_hz, made for SIM_DBM_FS, keeps in the bank: through its filters, against the middle of
// its band, and for its full scale.
static float filt(double f_hz) {
    return g_bank < 0 ? 1.0f
                      : powf(10.0f, (SIM_DBM_FS - bank_fs() - bands_rx_extra_db((osw_bank)g_bank, (uint32_t)f_hz)) /
                                        20.0f);
}

void simband_set_carrier(uint32_t f_hz, float dbm) {
    g_x.f_hz = f_hz;
    g_x.amp = powf(10.0f, (dbm - SIM_DBM_FS) / 20.0f);
    g_x.ph = (cpx){1.0f, 0.0f};
    g_x.rot_for = 1e12;
}

void simband_init(uint32_t seed) {
    simband_set_iq(1.0f, 0.0f);
    simband_set_carrier(0, -200.0f);
    simband_set_bank(-1);
    memset(g_s, 0, sizeof g_s);
    g_rng = seed ? seed : 1;
    for (int i = 0; i < NST; i++) {
        st_run *s = &g_s[i];
        const st_def *d = &k_st[i];
        s->rng = (seed + 1u) * 2654435761u ^ (uint32_t)(i + 1) * 40503u;
        if (s->rng == 0)
            s->rng = 1;
        float a = (float)TWO_PI * uni(&s->rng);
        s->ph.re = cosf(a);
        s->ph.im = sinf(a);
        s->rot.re = 1.0f;   // no rotation until set_rot: an FT8 station turns its phasor before its first symbol
        s->mph.re = 1.0f;
        s->rot_for = 1e12;   // not made yet
        for (int k = 0; k < NFORM; k++) {
            s->r[k] = expf(-3.14159265f * k_fbw[k] / (float)FS);
            s->g1[k] = k_fw[k] * (1.0f - s->r[k]);
            s->g2[k] = 1.0f - s->r[k];
        }
        float p = powf(10.0f, ((float)d->dbm - SIM_DBM_FS) / 10.0f);   // full level, in full-scale units
        bool voice = d->kind == 'U' || d->kind == 'L' || d->kind == 'A' || d->kind == 'M';
        s->amp = sqrtf(p);
        if (d->kind == 'U' || d->kind == 'L')
            s->amp = sqrtf(p / formant_power(s));
        if (voice) {
            s->mscale = 0.5f / sqrtf(formant_power(s) * 0.5f);
            set_formants(s, d->kind == 'L' ? -1.0f : 1.0f);
            s->over = secs(uni(&s->rng) * 20.0f);   // the stations do not all start together
            s->in_over = uni(&s->rng) * 100.0f < (float)d->p;
        }
        if (d->kind == 'C')
            s->key_left = secs(uni(&s->rng) * 4.0f);
        s->slot = -1;
        s->fade_ph = (float)TWO_PI * uni(&s->rng);
        s->fade_rate = (float)(TWO_PI / (FS * (6.0 + (i * 37 % 11))));
    }
    resp_init();
    tv_init();
}

static void set_rot(st_run *s, double df) {
    double a = TWO_PI * df / FS;
    s->rot.re = (float)cos(a);
    s->rot.im = (float)sin(a);
    s->rot_for = df;
}

static inline cpx turn(cpx a, cpx b) {
    cpx r = {a.re * b.re - a.im * b.im, a.re * b.im + a.im * b.re};
    return r;
}

static void gen_voice(st_run *s, const st_def *d, cpx *out, int n, float fade) {
    float busy = (float)d->p / 100.0f, sign = d->kind == 'L' ? -1.0f : 1.0f;
    const float k = 1.0f / (0.006f * (float)FS);   // 6 ms
    for (int i = 0; i < n; i++) {
        voice_tick(s, busy, sign);
        cpx v = formants(s);
        s->ph = turn(s->ph, s->rot);
        if (d->kind == 'U' || d->kind == 'L') {
            s->env += ((s->in_syl ? s->syl_amp : 0.0f) - s->env) * k;
            float a = s->amp * s->env * fade;
            out[i].re += a * (v.re * s->ph.re - v.im * s->ph.im);
            out[i].im += a * (v.re * s->ph.im + v.im * s->ph.re);
        } else if (d->kind == 'A') {   // carrier and both sidebands; the voice never stops quite
            s->env += ((s->in_syl ? s->syl_amp : 0.3f) - s->env) * k;
            float m = v.re * s->mscale * s->env;
            m = m > 1.0f ? 1.0f : m < -1.0f ? -1.0f : m;
            float a = s->amp * fade * (1.0f + 0.5f * m) * (s->in_over ? 1.0f : 0.0f);
            out[i].re += a * s->ph.re;
            out[i].im += a * s->ph.im;
        } else {   // FM: 2.5 kHz peak deviation, the carrier on while in an over
            s->env += ((s->in_over ? 1.0f : 0.0f) - s->env) * k * 0.3f;
            float m = v.re * s->mscale * (s->in_syl ? s->syl_amp : 0.1f);
            m = m > 1.0f ? 1.0f : m < -1.0f ? -1.0f : m;
            float dl = (float)(TWO_PI * 2500.0 / FS) * m;
            cpx r = {1.0f - 0.5f * dl * dl, dl - dl * dl * dl / 6.0f};
            s->mph = turn(s->mph, r);
            cpx c = turn(s->ph, s->mph);
            float a = s->amp * s->env;
            out[i].re += a * c.re;
            out[i].im += a * c.im;
        }
    }
}

static void gen_cw(st_run *s, const st_def *d, cpx *out, int n, float fade) {
    int32_t unit = secs(1.2f / (float)d->p);
    const float ramp = 1.0f / (0.005f * (float)FS);   // 5 ms edges
    for (int i = 0; i < n; i++) {
        if (--s->key_left <= 0)
            cw_next(s, d, unit);
        if (s->key)
            s->env = s->env + ramp > 1.0f ? 1.0f : s->env + ramp;
        else
            s->env = s->env - ramp < 0.0f ? 0.0f : s->env - ramp;
        s->ph = turn(s->ph, s->rot);
        float a = s->amp * s->env * fade;
        out[i].re += a * s->ph.re;
        out[i].im += a * s->ph.im;
    }
}

// FT8: invented callsigns of the Q series, which no country has (Q and a digit: ft8_lib reads Q and a letter as
// 3X), and a QSO that goes round: CQ, the call with the locator, the report, R and the report, RR73, 73.
static const char *const k_ft8_call[] = {"Q1ABC", "Q2XYZ", "Q3DEF", "Q4GHI", "Q5JKL", "Q6MNO", "Q7PQR",
                                         "Q8STU", "Q9VWX", "Q1AZ",  "Q2BY",  "Q3CX",  "Q4DW",  "Q5EV"};
static const char *const k_ft8_grid[] = {"JO62", "FN42", "IO91", "PM95", "KP20", "JN58",
                                         "FN31", "EM12", "QF56", "GG66", "KN03"};
#define NCALLS (int)(sizeof k_ft8_call / sizeof k_ft8_call[0])

static void ft8_text(int i, uint32_t n, char *t, size_t len) {
    const char *me = k_ft8_call[i % NCALLS], *you = k_ft8_call[(i + 3) % NCALLS];
    const char *grid = k_ft8_grid[i % (int)(sizeof k_ft8_grid / sizeof k_ft8_grid[0])];
    int rep = 3 + i * 7 % 18;
    switch (n % 6u) {
    case 0:
        snprintf(t, len, "CQ %s %s", me, grid);
        break;
    case 1:
        snprintf(t, len, "%s %s %s", you, me, grid);
        break;
    case 2:
        snprintf(t, len, "%s %s -%02d", you, me, rep);
        break;
    case 3:
        snprintf(t, len, "%s %s R-%02d", you, me, rep);
        break;
    case 4:
        snprintf(t, len, "%s %s RR73", you, me);
        break;
    default:
        snprintf(t, len, "%s %s 73", you, me);
        break;
    }
}

bool simband_ft8_text(int station, uint32_t n, char *text, size_t len) {
    if (station < 0 || station >= (int)(sizeof k_st / sizeof k_st[0]) ||
        (k_st[station].kind != 'F' && k_st[station].kind != 'G'))
        return false;
    ft8_text(station, n, text, len);
    return true;
}

// FT8 in slots of 15 s, symbol 0 0.5 s into them; FT4 (kind G) in slots of 7.5 s, its ramp symbol 0.452 s into them.
// The tones switch at the symbols' edges, continuous in phase (no GFSK); the amplitude rises and falls in 10 ms.
static void gen_ft8(st_run *s, const st_def *d, double lo_hz, double t_s, cpx *out, int n, float fade) {
    static const uint8_t costas[7] = {3, 1, 4, 0, 6, 5, 2};
    const bool ft4 = d->kind == 'G';
    const double slot_s = ft4 ? 7.5 : 15.0, sym_s = ft4 ? 0.048 : 0.16, t0 = ft4 ? 0.452 : 0.5;
    const double step = ft4 ? 20.833333 : 6.25;
    const int nn = ft4 ? FT4_NN : FT8_NN;
    const int si = (int)(d - k_st);
    const double late = (double)(si * 37 % 9 - 2) * (ft4 ? 0.05 : 0.1);   // its DT: FT8 -0.2 to +0.6 s, FT4 half
    long slot = (long)floor(t_s / slot_s);
    double pos = t_s - slot_s * (double)slot, dt = 1.0 / FS;
    const float ramp = 1.0f / (0.01f * (float)FS);
    bool odd = (d->p & ODD) != 0;
    for (int i = 0; i < n; i++, pos += dt) {
        if (pos >= slot_s) {
            pos -= slot_s;
            slot++;
        }
        if (slot != s->slot) {   // a new slot: transmit in it?
            s->slot = slot;
            s->tx = ((slot & 1) != 0) == odd && uni(&s->rng) * 100.0f < (float)(d->p & 0x7F);
            char text[40];
            ftx_message_t m;
            ftx_message_init(&m);
            ft8_text(si, s->ft8_n, text, sizeof text);
            if (s->tx && ftx_message_encode(&m, NULL, text) == FTX_MESSAGE_RC_OK) {
                if (ft4)
                    ft4_encode(m.payload, s->sym);
                else
                    ft8_encode(m.payload, s->sym);   // a real message (ft8_lib)
                s->ft8_n++;
            } else if (ft4) {
                s->tx = false;
            } else {
                for (int k = 0; k < 79; k++)
                    s->sym[k] = (uint8_t)(xs(&s->rng) & 7);
                for (int k = 0; k < 7; k++)
                    s->sym[k] = s->sym[36 + k] = s->sym[72 + k] = costas[k];
            }
        }
        int k = (int)floor((pos - t0 - late) / sym_s);
        bool on = s->tx && k >= 0 && k < nn;
        if (on) {   // the tone of this symbol, continuous in phase
            double df = (double)d->f_hz + step * s->sym[k] - lo_hz;
            if (df != s->rot_for)
                set_rot(s, df);
        }
        if (on)
            s->env = s->env + ramp > 1.0f ? 1.0f : s->env + ramp;
        else
            s->env = s->env - ramp < 0.0f ? 0.0f : s->env - ramp;
        s->ph = turn(s->ph, s->rot);
        float a = s->amp * s->env * fade;
        out[i].re += a * s->ph.re;
        out[i].im += a * s->ph.im;
    }
}

// ---------------------------------------------------------------- FT8 and FT4: the station that answers the radio
// Q1SIM in JN48 hears the radio's own FT8 and FT4 messages (simband_heard) and answers in the next slot as an operator
// would: a call to its CQ, a report to its call, R and a report to its report, RR73 to R and a report, 73 to RR73; with
// none to answer it calls CQ itself in every fourth slot (FT8 once a minute, FT4 every 30 s). It sends 1234 Hz above
// the FT8 and the FT4 dial of the band the receiver is on, both at once, at -98 dBm (some +3 dB SNR on 40 m), 0.1 s
// late, without fading.
#define SIM_CALL "Q1SIM"
#define SIM_GRID "JN48"
#define SIM_AUDIO_HZ 1234.0
#define SIM_DBM (-98.0f)
#define SIM_LATE 0.1

typedef struct {
    st_run s;
    char next[40];     // its answer, "" none
    long next_slot;    // ... and the slot it goes out in
    long heard;        // the radio's last slot heard
    long busy_until;   // in a QSO with the radio up to this slot: no CQ meanwhile
    uint32_t sent;
} resp_t;
static resp_t g_r[2];   // FT8RX_FT8, FT8RX_FT4

static void resp_init(void) {
    memset(g_r, 0, sizeof g_r);
    for (int p = 0; p < 2; p++) {
        resp_t *r = &g_r[p];
        r->s.ph.re = r->s.rot.re = 1.0f;
        r->s.rot_for = 1e12;
        r->s.slot = -1;
        r->s.amp = powf(10.0f, (SIM_DBM - SIM_DBM_FS) / 20.0f);
        r->next_slot = r->heard = r->busy_until = -1;
    }
}

void simband_heard(const char *text, long slot, int proto) {
    resp_t *r = &g_r[proto == FT8RX_FT4];
    if (slot == r->heard)
        return;
    r->heard = slot;
    char w[4][16] = {{0}};
    int n = sscanf(text, "%15s %15s %15s %15s", w[0], w[1], w[2], w[3]);
    const char *x = n >= 3 ? w[2] : "";
    char *t = r->next;
    size_t len = sizeof r->next;
    t[0] = '\0';
    if (n >= 2 && !strcmp(w[0], "CQ")) {   // a CQ: the call, with the locator
        snprintf(t, len, "%s %s %s", w[1], SIM_CALL, SIM_GRID);
    } else if (n >= 2 && !strcmp(w[0], SIM_CALL)) {   // to it
        const char *them = w[1];
        if (!strcmp(x, "RR73") || !strcmp(x, "RRR"))
            snprintf(t, len, "%s %s 73", them, SIM_CALL);
        else if (x[0] == 'R' && (x[1] == '+' || x[1] == '-'))
            snprintf(t, len, "%s %s RR73", them, SIM_CALL);
        else if (x[0] == '+' || x[0] == '-')
            snprintf(t, len, "%s %s R-07", them, SIM_CALL);
        else if (strcmp(x, "73"))   // its call, with or without the locator
            snprintf(t, len, "%s %s -07", them, SIM_CALL);
    }
    r->next_slot = t[0] ? slot + 1 : -1;
    r->busy_until = slot + 2;
}

static void gen_resp(int proto, double lo_hz, double t_s, cpx *out, int n) {
    const osw_band *b = bands_get(bands_find(1, (uint32_t)lo_hz));
    const bool ft4 = proto == FT8RX_FT4;
    uint32_t dial = b ? (ft4 ? b->ft4_hz : b->ft8_hz) : 0;
    if (!dial)
        return;
    resp_t *r = &g_r[ft4];
    st_run *s = &r->s;
    double f0 = (double)dial + SIM_AUDIO_HZ - lo_hz;
    if (fabs(f0) > FS / 2.0)
        return;
    const double slot_s = ft4 ? 7.5 : 15.0, sym_s = ft4 ? 0.048 : 0.16, t0 = ft4 ? 0.452 : 0.5;
    const double step = ft4 ? 20.833333 : 6.25;
    const int nn = ft4 ? FT4_NN : FT8_NN;
    float fade = filt((double)dial + SIM_AUDIO_HZ);
    long slot = (long)floor(t_s / slot_s);
    double pos = t_s - slot_s * (double)slot, dt = 1.0 / FS;
    const float ramp = 1.0f / (0.01f * (float)FS);
    for (int i = 0; i < n; i++, pos += dt) {
        if (pos >= slot_s) {
            pos -= slot_s;
            slot++;
        }
        if (slot != s->slot) {   // a new slot: its answer, or a CQ of its own
            s->slot = slot;
            char text[40] = "";
            if (slot == r->next_slot)
                snprintf(text, sizeof text, "%s", r->next);
            else if (slot > r->busy_until && slot % 4 == 0)
                snprintf(text, sizeof text, "CQ %s %s", SIM_CALL, SIM_GRID);
            ftx_message_t m;
            ftx_message_init(&m);
            s->tx = text[0] && ftx_message_encode(&m, NULL, text) == FTX_MESSAGE_RC_OK;
            if (s->tx) {
                if (ft4)
                    ft4_encode(m.payload, s->sym);
                else
                    ft8_encode(m.payload, s->sym);
                r->sent++;
            }
        }
        int k = (int)floor((pos - t0 - SIM_LATE) / sym_s);
        bool on = s->tx && k >= 0 && k < nn;
        if (on) {
            double df = f0 + step * s->sym[k];
            if (df != s->rot_for)
                set_rot(s, df);
        }
        s->env = on ? (s->env + ramp > 1.0f ? 1.0f : s->env + ramp) : (s->env - ramp < 0.0f ? 0.0f : s->env - ramp);
        s->ph = turn(s->ph, s->rot);
        float a = s->amp * s->env * fade;
        out[i].re += a * s->ph.re;
        out[i].im += a * s->ph.im;
    }
}

// ---------------------------------------------------------------- SSTV
// One station, Q1TV, on the image frequency of the band the receiver is on: the pictures of simpic.c in turn, in
// Robot 36, Scottie 1 and Martin 1, with a pause of 6 s before each. It stands still while the receiver is elsewhere, so
// whoever tunes in for the first time sees a picture from its start.
//
// It hears the radio's own pictures too (simband_sstv_hear) and sends a whole one back.
#define TV_CALL "Q1TV"
#define TV_PAUSE_S 6.0f
#define TV_BACK_S 4.0f
#define EAR_DEC 6           // 93.75 to 15.625 kHz
#define EAR_TAPS 60

static struct {
    uint16_t img[SSTV_W * SSTV_H];
    sstv_tx t;
    bool on;
    int32_t pause;      // samples left of it
    uint32_t sent;      // pictures begun, without those it sent back
    double ph;          // of the tone and the carrier together
    bool back;          // the next one is the one it heard, ...
    int8_t back_id;     // ... in this mode
} g_tv;

static struct {
    sstv_rx d;
    uint16_t img[SSTV_W * SSTV_H];
    float h[EAR_TAPS];
    cpx x[2 * EAR_TAPS];   // the last samples at its dial, twice
    int xi, dec;
    double ph;
    float level;
    bool hot;              // something came since the last picture ended
    uint32_t pictures, heard;   // begun; whole
} g_ear;

static void ear_init(void) {
    memset(&g_ear, 0, sizeof g_ear);
    sstv_rx_init(&g_ear.d, g_ear.img);
    float sum = 0.0f;
    for (int i = 0; i < EAR_TAPS; i++) {   // a low-pass at 4 kHz
        float t = (float)i - 0.5f * (float)(EAR_TAPS - 1), a = 2.0f * 4000.0f / (float)FS;
        float w = 0.42f - 0.5f * cosf((float)TWO_PI * (float)i / (float)(EAR_TAPS - 1)) +
                  0.08f * cosf(2.0f * (float)TWO_PI * (float)i / (float)(EAR_TAPS - 1));
        g_ear.h[i] = w * sinf((float)TWO_PI * 0.5f * a * t) / ((float)TWO_PI * 0.5f * t);
        sum += g_ear.h[i];
    }
    for (int i = 0; i < EAR_TAPS; i++)
        g_ear.h[i] /= sum;
}

static void ear_done(void) {   // a picture has come whole: it goes back
    if (g_ear.d.state != SSTV_DONE || g_ear.d.pictures == g_ear.pictures)
        return;
    g_ear.pictures = g_ear.d.pictures;
    g_ear.heard++;
    memcpy(g_tv.img, g_ear.img, sizeof g_tv.img);
    simpic_head(g_tv.img, TV_CALL, "YOUR PICTURE");
    g_tv.back = true;
    g_tv.back_id = g_ear.d.id;
}

void simband_sstv_hear(const cpx *x, int n, double lo_hz) {
    const osw_band *b = bands_get(bands_find(1, (uint32_t)lo_hz));
    double df = b && b->sstv_hz ? (double)b->sstv_hz - lo_hz : 1e9;
    if (fabs(df) > FS / 2.0 - 4000.0)
        return;
    float af[64];
    int k = 0;
    for (int i = 0; i < n; i++) {
        cpx r = {(float)cos(g_ear.ph), (float)-sin(g_ear.ph)};
        cpx y = turn(x[i], r);
        g_ear.ph = fmod(g_ear.ph + TWO_PI * df / FS, TWO_PI);
        g_ear.x[g_ear.xi] = g_ear.x[g_ear.xi + EAR_TAPS] = y;
        g_ear.xi = (g_ear.xi + 1) % EAR_TAPS;
        if (++g_ear.dec < EAR_DEC)
            continue;
        g_ear.dec = 0;
        cpx s = {0.0f, 0.0f};
        for (int j = 0; j < EAR_TAPS; j++) {
            s.re += g_ear.h[j] * g_ear.x[g_ear.xi + j].re;
            s.im += g_ear.h[j] * g_ear.x[g_ear.xi + j].im;
        }
        float m = hypotf(s.re, s.im);
        g_ear.level += (m - g_ear.level) * (m > g_ear.level ? 0.1f : 0.001f);   // its AGC
        g_ear.hot = g_ear.hot || m > 1e-6f;
        af[k++] = (g_ear.level > 1e-6f ? 0.25f * s.re / g_ear.level : 0.0f) + 0.002f * gauss(&g_rng);
        if (k == 64) {
            sstv_rx_feed(&g_ear.d, af, k);
            k = 0;
        }
    }
    if (k)
        sstv_rx_feed(&g_ear.d, af, k);
    ear_done();
    if (g_ear.d.state == SSTV_PICTURE) {   // it stops its own and listens
        g_tv.on = false;
        g_tv.pause = secs(TV_PAUSE_S);
    }
}

static void ear_rest(void) {   // the radio receives again: what is left in the decoder comes out
    if (!g_ear.hot)
        return;
    static const float quiet[64];
    for (int i = 0; i < 160; i++)   // 0.66 s
        sstv_rx_feed(&g_ear.d, quiet, 64);
    ear_done();
    sstv_rx_stop(&g_ear.d);
    g_ear.pictures = g_ear.d.pictures;
    g_ear.hot = false;
    if (g_tv.back) {
        g_tv.on = false;
        g_tv.pause = secs(TV_BACK_S);
    }
}

const uint16_t *simband_sstv_heard(uint32_t *n) {
    if (n)
        *n = g_ear.heard;
    return g_ear.heard ? g_ear.img : NULL;
}

static void tv_init(void) {
    ear_init();
    g_tv.back = false;
    g_tv.on = false;
    g_tv.pause = secs(TV_PAUSE_S);
    g_tv.sent = 0;
    g_tv.ph = 0.0;
}

int simband_sstv(uint32_t *sent) {
    if (sent)
        *sent = g_tv.sent;
    return g_tv.on ? (int)(g_tv.t.m - sstv_get(0)) : -1;
}

void simband_sstv_picture(uint32_t n, uint16_t *img) {
    simpic_draw((int)(n % SIMPIC_N), TV_CALL, img);
}

static void gen_sstv(st_run *s, const st_def *d, double df, cpx *out, int n, float fade) {
    static const uint8_t mode[3] = {SSTV_R36, SSTV_S1, SSTV_M1};
    const osw_band *b = bands_get(bands_find(1, d->f_hz));
    const double sign = b && !b->usb ? -1.0 : 1.0;
    const float a = s->amp * fade;
    for (int i = 0; i < n; i++) {
        if (!g_tv.on) {
            if (--g_tv.pause > 0)
                continue;
            int id = g_tv.back ? g_tv.back_id : mode[g_tv.sent % 3u];
            if (!g_tv.back)
                simband_sstv_picture(g_tv.sent++, g_tv.img);
            sstv_tx_init(&g_tv.t, id, g_tv.img, (uint32_t)(1e9 / FS + 0.5));   // 31 ppm slow
            g_tv.on = true;
            g_tv.back = false;
        }
        float hz = sstv_tx_hz(&g_tv.t);
        if (g_tv.t.end) {
            g_tv.on = false;
            g_tv.pause = secs(TV_PAUSE_S);
            continue;
        }
        g_tv.ph += TWO_PI * (df + sign * (double)hz) / FS;
        g_tv.ph -= g_tv.ph > TWO_PI ? TWO_PI : g_tv.ph < -TWO_PI ? -TWO_PI : 0.0;
        out[i].re += a * (float)cos(g_tv.ph);
        out[i].im += a * (float)sin(g_tv.ph);
    }
}

static void unit(cpx *p) {
    float m = sqrtf(p->re * p->re + p->im * p->im);
    if (m > 1e-6f) {
        p->re /= m;
        p->im /= m;
    } else {   // lost: start again at 1
        p->re = 1.0f;
        p->im = 0.0f;
    }
}

static void detector(cpx *out, int n) {
    if (g_x.iq)   // the detector's error: Q = (Q cos ph + I sin ph) / gain
        for (int i = 0; i < n; i++)
            out[i].im = (out[i].im * g_x.c + out[i].re * g_x.s) * g_x.g;
}

void simband_tap(cpx *out, int n) {
    float sigma = sqrtf(own_noise() * (float)FS * 0.5f);
    for (int i = 0; i < n; i++) {
        out[i].re += gauss(&g_rng) * sigma;
        out[i].im += gauss(&g_rng) * sigma;
    }
    detector(out, n);
}

void simband_gen(double lo_hz, double t_s, cpx *out, int n) {
    ear_rest();
    float g = filt(lo_hz);   // the band's noise through the filters, the receiver's own behind them [full scale²/Hz]
    float n0 = powf(10.0f, (simband_noise_dbm_hz((uint32_t)lo_hz) - SIM_DBM_FS) / 10.0f) * g * g + own_noise();
    float sigma = sqrtf(n0 * (float)FS * 0.5f);
    for (int i = 0; i < n; i++) {
        out[i].re = gauss(&g_rng) * sigma;
        out[i].im = gauss(&g_rng) * sigma;
    }
    for (int j = 0; j < NST; j++) {
        const st_def *d = &k_st[j];
        st_run *s = &g_s[j];
        double df = (double)d->f_hz - lo_hz;
        if (fabs(df) > FS / 2.0 + 5000.0)
            continue;
        if (d->kind != 'F' && d->kind != 'G' && d->kind != 'S' && df != s->rot_for)
            set_rot(s, df);
        float fade = filt((double)d->f_hz);   // through the filters
        if (d->kind != 'A' && d->kind != 'K') {   // slow fading of the distant stations
            fade *= 1.0f - 0.35f * (0.5f + 0.5f * sinf(s->fade_ph));
            s->fade_ph += s->fade_rate * (float)n;
            if (s->fade_ph > (float)TWO_PI)
                s->fade_ph -= (float)TWO_PI;
        }
        switch (d->kind) {
        case 'U':
        case 'L':
        case 'A':
        case 'M':
            gen_voice(s, d, out, n, fade);
            break;
        case 'C':
            gen_cw(s, d, out, n, fade);
            break;
        case 'F':
        case 'G':
            gen_ft8(s, d, lo_hz, t_s, out, n, fade);
            break;
        case 'S':
            gen_sstv(s, d, df, out, n, fade);
            break;
        default: {   // a carrier
            float a = s->amp * fade;
            for (int i = 0; i < n; i++) {
                s->ph = turn(s->ph, s->rot);
                out[i].re += a * s->ph.re;
                out[i].im += a * s->ph.im;
            }
            break;
        }
        }
        unit(&s->ph);   // keep the phasors on the unit circle
        if (d->kind == 'M')
            unit(&s->mph);
    }
    for (int p = 0; p < 2; p++) {
        gen_resp(p, lo_hz, t_s, out, n);
        unit(&g_r[p].s.ph);
    }
    double dx = (double)g_x.f_hz - lo_hz;
    if (g_x.f_hz && fabs(dx) < FS / 2.0) {   // the test carrier
        if (dx != g_x.rot_for) {
            g_x.rot = (cpx){(float)cos(TWO_PI * dx / FS), (float)sin(TWO_PI * dx / FS)};
            g_x.rot_for = dx;
        }
        float a = g_x.amp * filt((double)g_x.f_hz);
        for (int i = 0; i < n; i++) {
            g_x.ph = turn(g_x.ph, g_x.rot);
            out[i].re += a * g_x.ph.re;
            out[i].im += a * g_x.ph.im;
        }
        unit(&g_x.ph);
    }
    detector(out, n);
}
