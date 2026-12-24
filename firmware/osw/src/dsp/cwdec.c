// A CW decoder for the receiver's audio (cwdec.h).
// SPDX-License-Identifier: MIT
#include "cwdec.h"

#include <math.h>
#include <string.h>

#include "morse.h"

#define SIG_DOWN_DB_S 6.0f
#define SIG_FAST_DB_S 15.0f   // after 7 dits of space: the station has stopped
#define NOISE_S 0.3f
#define HYST_ON_DB 2.5f
#define HYST_OFF_DB 1.5f
#define MIN_SNR_DB 10.0f
#define DIT_MIN 3.0f    // blocks: about 65 WPM
#define DIT_MAX 40.0f   // about 5 WPM
#define MARK_MAX 200    // blocks (1.2 s): longer than a dah at 5 WPM
#define SILENCE 1e-16f  // a block's power: no audio yet

void cwd_set_pitch(cwdec *d, float pitch_hz) {
    d->pitch = fabsf(pitch_hz);
    d->coeff = 2.0f * cosf(6.2831853f * d->pitch / d->fs);
}

void cwd_init(cwdec *d, float fs, float pitch_hz) {
    memset(d, 0, sizeof *d);
    d->fs = fs;
    cwd_set_pitch(d, pitch_hz);
    d->sig_db = -200.0f;
    d->noise_db = 200.0f;                     // none yet: the first block sets both
    d->dit = 0.06f * fs / (float)CWD_BLOCK;   // 20 WPM
    d->char_done = d->word_done = true;
}

static void put(cwdec *d, char c) {
    d->text[d->w & (CWD_TEXT - 1)] = c;
    d->w++;
}

static void dit_toward(cwdec *d, float len, float k) {   // k = 0.5 goes halfway
    d->dit += k * (len - d->dit);
    d->dit = d->dit < DIT_MIN ? DIT_MIN : d->dit > DIT_MAX ? DIT_MAX : d->dit;
}

// The quick moves of the dit: a dit and a dah side by side, a mark much shorter than the dit (a faster station).
static void mark_done(cwdec *d, int len) {
    float m = (float)len, prev = d->last_mark;
    d->last_mark = m;
    if (prev > 0.0f && m >= 2.5f * prev)   // a dit, then a dah
        dit_toward(d, 0.5f * (prev + m / 3.0f), 0.5f);
    else if (prev > 0.0f && prev >= 2.5f * m)   // a dah, then a dit
        dit_toward(d, 0.5f * (m + prev / 3.0f), 0.5f);
    if (m < 0.6f * d->dit)
        dit_toward(d, m, 0.5f);
    if (d->ncode < CWD_CODE)
        d->len[d->ncode] = m;
    d->ncode++;
    d->marks++;
}

// The dit a space is judged by: the one learned, or the one the last mark suggests when that is 1.5 times longer
// or more (a slower station).
static float unit(const cwdec *d) {
    float m = d->last_mark, u = m >= 2.0f * d->dit ? m / 3.0f : m;
    return u >= 1.5f * d->dit ? u : d->dit;
}

// The steady learning of the dit: a mark and the space after it within a character take 2 dits (a dit) or 4 (a dah),
// whatever the threshold makes of the edges.
static void period(cwdec *d, int space) {
    float m = d->last_mark, s = (float)space;
    if (m <= 0.0f || d->char_done || s >= 2.0f * unit(d))
        return;
    if (m < 2.0f * d->dit)
        dit_toward(d, 0.5f * (m + s), 0.2f);
    else
        dit_toward(d, 0.25f * (m + s), 0.1f);
}

static void char_end(cwdec *d) {
    if (d->ncode > 0 && d->ncode <= CWD_CODE) {
        float s[CWD_CODE], th = 2.0f * d->dit;
        int n = d->ncode;
        for (int i = 0; i < n; i++) {   // sorted
            int j = i;
            for (; j > 0 && s[j - 1] > d->len[i]; j--)
                s[j] = s[j - 1];
            s[j] = d->len[i];
        }
        if (n > 1 && s[n - 1] >= 2.0f * s[0]) {   // dits and dahs: apart where the step between them is largest
            int b = 0;
            for (int i = 1; i < n - 1; i++)
                if (s[i + 1] * s[b] > s[b + 1] * s[i])
                    b = i;
            th = sqrtf(s[b] * s[b + 1]);
        }
        char code[CWD_CODE + 1];
        for (int i = 0; i < n; i++)
            code[i] = d->len[i] < th ? '.' : '-';
        code[n] = '\0';
        char c = morse_char(code);
        put(d, c ? c : '*');
    } else if (d->ncode > 0) {
        put(d, '*');   // too long for a character
    }
    d->ncode = 0;
    d->char_done = true;
}

static void block(cwdec *d, float p) {
    if (p < SILENCE)   // the receiver's filters still filling: nothing to learn from
        return;
    float l = 10.0f * log10f(p + 1e-20f), bps = d->fs / (float)CWD_BLOCK;
    float ls = 10.0f * log10f(0.5f * (p + d->p_last) + 1e-20f);   // over two blocks: lower peaks of the noise
    d->p_last = p;
    d->level_db = l;
    if (d->noise_db > 199.0f)
        d->noise_db = d->sig_db = l;
    if (d->key && d->run > MARK_MAX)   // no mark: a steady carrier, or the noise taken far too low; follow the level
        d->noise_db += (l - d->noise_db) * 0.05f;
    float down = !d->key && (float)d->run > 7.0f * unit(d) ? SIG_FAST_DB_S : SIG_DOWN_DB_S;
    d->sig_db = ls > d->sig_db ? ls : d->sig_db - down / bps;
    float mid = 0.5f * (d->sig_db + d->noise_db);
    bool tone = d->sig_db - d->noise_db >= MIN_SNR_DB;
    bool raw = tone && l > (d->key ? mid - HYST_OFF_DB : mid + HYST_ON_DB);
    if (!d->key && !raw)   // the noise: its average in the spaces
        d->noise_db += (l - d->noise_db) / (NOISE_S * bps);
    if (d->sig_db < d->noise_db)
        d->sig_db = d->noise_db;
    if (raw == d->key) {   // a lone differing block counts as the state it interrupted
        d->run += 1 + d->pend;
        d->pend = 0;
    } else if (++d->pend >= 2) {
        if (!d->key) {   // a mark begins
            period(d, d->run);
            d->space_len = d->run;
            d->key = true;
            d->run = d->pend;
        } else if (d->run > MARK_MAX) {   // no mark: forgotten
            d->key = false;
            d->run = d->pend;
            d->ncode = 0;
            d->char_done = d->word_done = true;
        } else if ((float)d->run < 0.25f * d->dit) {   // too short for a mark: it was space
            d->key = false;
            d->run += d->space_len + d->pend;
        } else {
            mark_done(d, d->run);
            d->char_done = d->word_done = false;
            d->key = false;
            d->run = d->pend;
        }
        d->pend = 0;
    }
    if (!d->key) {   // a space: the end of the character, then of the word
        float u = unit(d);
        if (!d->char_done && (float)d->run >= 2.0f * u)
            char_end(d);
        if (!d->word_done && d->char_done && (float)d->run >= 5.0f * u) {
            if (d->w && d->text[(d->w - 1) & (CWD_TEXT - 1)] != ' ')
                put(d, ' ');
            d->word_done = true;
        }
    }
}

void cwd_feed(cwdec *d, const float *x, int n) {
    for (int i = 0; i < n; i++) {
        float s0 = x[i] + d->coeff * d->s1 - d->s2;
        d->s2 = d->s1;
        d->s1 = s0;
        if (++d->n == CWD_BLOCK) {
            float p = d->s1 * d->s1 + d->s2 * d->s2 - d->coeff * d->s1 * d->s2;
            block(d, p * (4.0f / ((float)CWD_BLOCK * (float)CWD_BLOCK)));   // a sine of amplitude a: a^2
            d->s1 = d->s2 = 0.0f;
            d->n = 0;
        }
    }
}

float cwd_wpm(const cwdec *d) {
    return 1.2f / (d->dit * (float)CWD_BLOCK / d->fs);
}

float cwd_snr_db(const cwdec *d) {
    return d->noise_db < 199.0f ? d->sig_db - d->noise_db : 0.0f;
}

void cwd_text(const cwdec *d, char *buf, int n) {
    if (n <= 0)
        return;
    uint32_t k = (uint32_t)(n - 1);
    if (k > d->w)
        k = d->w;
    if (k > CWD_TEXT)
        k = CWD_TEXT;
    for (uint32_t i = 0; i < k; i++)
        buf[i] = d->text[(d->w - k + i) & (CWD_TEXT - 1)];
    buf[k] = '\0';
}
