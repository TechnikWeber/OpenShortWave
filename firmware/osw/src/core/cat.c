// CAT, Kenwood TS-480 subset, see cat.h.
// SPDX-License-Identifier: MIT
#include "cat.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void cat_init(cat_t *c, osw_radio *radio, cat_write_fn write, void *wctx) {
    memset(c, 0, sizeof *c);
    c->radio = radio;
    c->write = write;
    c->wctx = wctx;
}

static void reply(cat_t *c, const char *s) {
    if (c->write)
        c->write(c->wctx, s, strlen(s));
}

static void replyf(cat_t *c, const char *fmt, ...) {
    char out[64];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(out, sizeof out, fmt, ap);
    va_end(ap);
    reply(c, out);
}

// TS-480 mode digits: 1 LSB, 2 USB, 3 CW, 4 FM, 5 AM, 6 FSK, 7 CW-R, 9 FSK-R
static int mode_to_kw(osw_mode m) {
    static const int k[MODE_COUNT] = {1, 2, 3, 7, 5, 4, 2, 1};
    return (unsigned)m < MODE_COUNT ? k[m] : 2;
}

static int kw_to_mode(int d) {
    switch (d) {
    case 1: return MODE_LSB;
    case 2: return MODE_USB;
    case 3: return MODE_CW;
    case 4: return MODE_FM;
    case 5: return MODE_AM;
    case 7: return MODE_CWR;
    case 6: return MODE_DIGU;
    case 9: return MODE_DIGL;
    default: return -1;
    }
}

static bool all_digits(const char *s, int n) {
    for (int i = 0; i < n; i++)
        if (!isdigit((unsigned char)s[i]))
            return false;
    return true;
}

static bool transmitting(cat_t *c) {
    return c->transmitting && c->transmitting(c->ctx);
}

static void cmd(cat_t *c, char *s, int len) {
    osw_radio *r = c->radio;
    c->commands++;
    if (len < 2 || !r) {
        c->errors++;
        reply(c, "?;");
        return;
    }
    char a = (char)toupper((unsigned char)s[0]), b = (char)toupper((unsigned char)s[1]);
    const char *p = s + 2;
    int plen = len - 2;
#define IS(x, y) (a == (x) && b == (y))
    if (IS('I', 'D') && plen == 0) {
        reply(c, "ID020;");
    } else if ((IS('F', 'A') || IS('F', 'B')) && plen == 0) {
        replyf(c, "F%c%011lu;", b, (unsigned long)r->vfo[b == 'B']);
    } else if ((IS('F', 'A') || IS('F', 'B')) && plen == 11 && all_digits(p, 11)) {
        if (!radio_set_vfo(r, b == 'B', (uint32_t)strtoul(p, NULL, 10))) {
            c->errors++;
            reply(c, "?;");
        }
    } else if ((IS('F', 'R') || IS('F', 'T')) && plen == 0) {
        int v = IS('F', 'R') ? r->cur : (r->split ? r->cur ^ 1 : r->cur);
        replyf(c, "F%c%d;", b, v);
    } else if (IS('F', 'R') && plen == 1 && (p[0] == '0' || p[0] == '1')) {
        if ((uint8_t)(p[0] - '0') != r->cur)
            radio_swap(r);
    } else if (IS('F', 'T') && plen == 1 && (p[0] == '0' || p[0] == '1')) {
        radio_set_split(r, (uint8_t)(p[0] - '0') != r->cur);
    } else if (IS('M', 'D') && plen == 0) {
        replyf(c, "MD%d;", mode_to_kw(r->mode));
    } else if (IS('M', 'D') && plen == 1 && isdigit((unsigned char)p[0])) {
        int m = kw_to_mode(p[0] - '0');
        if (m < 0) {
            c->errors++;
            reply(c, "?;");
        } else {
            radio_set_mode(r, (osw_mode)m);
        }
    } else if (IS('I', 'F') && plen == 0) {
        int32_t off = r->rit_on ? r->rit_hz : (r->xit_on ? r->xit_hz : 0);
        if (off > 9999)
            off = 9999;
        if (off < -9999)
            off = -9999;
        // P1 freq(11) P2 spaces(5) P3 RIT/XIT(sign + 4) P4 RIT P5 XIT P6 0 P7 memory(2) P8 TX P9 mode P10 VFO
        // P11 scan P12 split P13 tone P14 tone number(2) P15 shift: 38 characters with "IF" and ';'
        replyf(c, "IF%011lu     %+05ld%d%d000%d%d%d0%d0000;", (unsigned long)r->vfo[r->cur], (long)off,
               r->rit_on ? 1 : 0, r->xit_on ? 1 : 0, transmitting(c) ? 1 : 0, mode_to_kw(r->mode), r->cur,
               r->split ? 1 : 0);
    } else if (IS('T', 'X') && (plen == 0 || (plen == 1 && isdigit((unsigned char)p[0])))) {
        if (!c->tx || !c->tx(c->ctx, true)) {
            c->errors++;
            reply(c, "?;");
        }
    } else if (IS('R', 'X') && plen == 0) {
        if (c->tx)
            c->tx(c->ctx, false);
    } else if (IS('P', 'S') && plen == 0) {
        reply(c, "PS1;");
    } else if (IS('P', 'S') && plen == 1) {
        // power on/off: the radio stays on
    } else if (IS('A', 'I') && plen == 0) {
        reply(c, "AI0;");
    } else if (IS('A', 'I') && plen == 1) {
        // auto information is not supported: hamlib polls
    } else if (IS('P', 'C') && plen == 0) {
        replyf(c, "PC%03d;", c->power_w ? c->power_w(c->ctx) : 25);
    } else if (IS('P', 'C') && plen == 3 && all_digits(p, 3)) {
        if (c->set_power_w)
            c->set_power_w(c->ctx, atoi(p));
    } else if (IS('K', 'S') && plen == 0) {
        reply(c, "KS020;");
    } else if (IS('K', 'S') && plen == 3 && all_digits(p, 3)) {
        // keyer speed: later, with the keyer
    } else if (IS('S', 'M') && plen == 1) {
        replyf(c, "SM%c%04d;", p[0], c->smeter ? c->smeter(c->ctx) : 0);
    } else if (IS('F', 'W') && plen == 0) {
        reply(c, "FW0000;");
    } else if ((IS('N', 'B') || IS('N', 'R')) && plen == 0) {
        replyf(c, "%c%c0;", a, b);
    } else if ((IS('N', 'B') || IS('N', 'R')) && plen == 1) {
        // later, with the DSP
    } else if (IS('R', 'A') && plen == 0) {
        reply(c, "RA0000;");
    } else if (IS('P', 'A') && plen == 0) {
        reply(c, "PA00;");
    } else {
        c->errors++;
        reply(c, "?;");
    }
#undef IS
}

void cat_input(cat_t *c, const char *data, size_t n) {
    for (size_t i = 0; i < n; i++) {
        char ch = data[i];
        if (ch == ';') {
            c->buf[c->len] = '\0';
            cmd(c, c->buf, c->len);
            c->len = 0;
        } else if (ch == '\r' || ch == '\n' || ch == ' ') {
            // ignored between commands
        } else if (c->len < (int)sizeof c->buf - 1) {
            c->buf[c->len++] = ch;
        } else {
            c->len = 0;   // garbage: drop it, the next ';' starts anew
            c->errors++;
        }
    }
}
