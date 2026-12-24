// SPDX-License-Identifier: MIT
#include "wspr.h"

#include <math.h>
#include <string.h>

// The sync vector: the lower bit of each symbol.
static const uint8_t k_sync[WSPR_SYMBOLS] = {
    1, 1, 0, 0, 0, 0, 0, 0, 1, 0, 0, 0, 1, 1, 1, 0, 0, 0, 1, 0, 0, 1, 0, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 0,
    1, 0, 1, 0, 0, 0, 0, 0, 0, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 0, 1, 1, 0, 1, 0, 0, 0, 0, 1, 1, 0, 1, 0, 1, 0,
    1, 0, 1, 0, 0, 1, 0, 0, 1, 0, 1, 1, 0, 0, 0, 1, 1, 0, 1, 0, 1, 0, 0, 0, 1, 0, 0, 0, 0, 0, 1, 0, 0, 1, 0, 0, 1,
    1, 1, 0, 1, 1, 0, 0, 1, 1, 0, 1, 0, 0, 0, 1, 1, 1, 0, 0, 0, 0, 0, 1, 0, 1, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 0, 1,
    1, 0, 1, 0, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0,
};

#define POLY1 0xF2D05351u   // the two parity taps of the convolutional code
#define POLY2 0xE4613C47u

static int up(int c) {
    return c >= 'a' && c <= 'z' ? c - 'a' + 'A' : c;
}

static int digit(int c) {
    return c >= '0' && c <= '9';
}

static int letter(int c) {
    return c >= 'A' && c <= 'Z';
}

bool wspr_call6(const char *call, char out[7]) {
    char c[8];
    size_t n = call ? strlen(call) : 0;
    if (n < 3 || n > 6)
        return false;
    for (size_t i = 0; i < n; i++) {
        c[i] = (char)up((unsigned char)call[i]);
        if (!digit(c[i]) && !letter(c[i]))
            return false;
    }
    int lead = digit(c[1]) && !digit(c[2]) ? 1 : 0;   // K1ABC: the digit is second, a space goes first
    if (n + (size_t)lead > 6)
        return false;
    memset(out, ' ', 6);
    out[6] = '\0';
    memcpy(out + lead, c, n);
    if (!digit(out[2]) || out[1] == ' ')   // a digit third, a letter or digit second
        return false;
    for (int i = 3; i < 6; i++)   // then letters (or spaces at the end)
        if (!letter(out[i]) && !(out[i] == ' ' && (i == 5 || out[i + 1] == ' ')))
            return false;
    return true;
}

bool wspr_dbm_ok(int dbm) {
    int u = dbm % 10;
    return dbm >= 0 && dbm <= 60 && (u == 0 || u == 3 || u == 7);
}

int wspr_dbm_at_most(float w) {
    if (!(w >= 0.001f))
        return -1;
    int d = (int)floorf(10.0f * log10f(w * 1000.0f) + 0.1f);   // 0.1 dB of slack: 5 W are 37 dBm
    if (d > 60)
        d = 60;
    while (d >= 0 && !wspr_dbm_ok(d))
        d--;
    return d;
}

float wspr_dbm_w(int dbm) {
    return 0.001f * powf(10.0f, (float)dbm / 10.0f);
}

static int code(int c) {   // 0-9, A-Z 10-35, space 36
    return digit(c) ? c - '0' : letter(c) ? c - 'A' + 10 : 36;
}

static int parity(uint32_t x) {
    x ^= x >> 16;
    x ^= x >> 8;
    x ^= x >> 4;
    x ^= x >> 2;
    x ^= x >> 1;
    return (int)(x & 1u);
}

static uint8_t rev8(uint8_t x) {
    x = (uint8_t)((x & 0xF0u) >> 4 | (x & 0x0Fu) << 4);
    x = (uint8_t)((x & 0xCCu) >> 2 | (x & 0x33u) << 2);
    return (uint8_t)((x & 0xAAu) >> 1 | (x & 0x55u) << 1);
}

wspr_err wspr_encode(const char *call, const char *loc, int dbm, uint8_t sym[WSPR_SYMBOLS]) {
    char c[7];
    if (call && strchr(call, '/'))
        return WSPR_COMPOUND_CALL;
    if (!wspr_call6(call, c))
        return WSPR_BAD_CALL;
    size_t nl = loc ? strlen(loc) : 0;
    if (nl != 4 && nl != 6)
        return WSPR_BAD_LOC;
    int l[4];
    for (int i = 0; i < 4; i++)
        l[i] = up((unsigned char)loc[i]);
    if (l[0] < 'A' || l[0] > 'R' || l[1] < 'A' || l[1] > 'R' || !digit(l[2]) || !digit(l[3]))
        return WSPR_BAD_LOC;
    if (nl == 6 && !(up((unsigned char)loc[4]) >= 'A' && up((unsigned char)loc[4]) <= 'X' &&
                     up((unsigned char)loc[5]) >= 'A' && up((unsigned char)loc[5]) <= 'X'))
        return WSPR_BAD_LOC;
    if (!wspr_dbm_ok(dbm))
        return WSPR_BAD_DBM;

    // 28 bits of callsign, 15 of locator and 7 of power
    uint32_t n = (uint32_t)code(c[0]);
    n = n * 36u + (uint32_t)code(c[1]);
    n = n * 10u + (uint32_t)code(c[2]);
    for (int i = 3; i < 6; i++)
        n = n * 27u + (uint32_t)(code(c[i]) - 10);
    uint32_t m = (uint32_t)((179 - 10 * (l[0] - 'A') - (l[2] - '0')) * 180 + 10 * (l[1] - 'A') + (l[3] - '0'));
    m = m * 128u + (uint32_t)dbm + 64u;
    uint8_t b[11] = {(uint8_t)(n >> 20), (uint8_t)(n >> 12), (uint8_t)(n >> 4),
                     (uint8_t)((n & 15u) << 4 | (m >> 18 & 15u)), (uint8_t)(m >> 10), (uint8_t)(m >> 2),
                     (uint8_t)((m & 3u) << 6), 0, 0, 0, 0};

    // the 50 bits and 31 zeros through the code: two bits each
    uint8_t d[WSPR_SYMBOLS];
    uint32_t reg = 0;
    for (int i = 0; i < 81; i++) {
        reg = reg << 1 | (uint32_t)(b[i >> 3] >> (7 - (i & 7)) & 1u);
        d[2 * i] = (uint8_t)parity(reg & POLY1);
        d[2 * i + 1] = (uint8_t)parity(reg & POLY2);
    }
    // interleaved: bit p goes to the position whose 8 bits reversed come p-th among those below 162
    int p = 0;
    for (int i = 0; i < 256 && p < WSPR_SYMBOLS; i++) {
        uint8_t j = rev8((uint8_t)i);
        if (j < WSPR_SYMBOLS)
            sym[j] = (uint8_t)(k_sync[j] + 2u * d[p++]);
    }
    return WSPR_OK;
}

const char *wspr_err_text(wspr_err e) {
    switch (e) {
    case WSPR_OK: return "ok";
    case WSPR_BAD_CALL: return "the callsign does not fit WSPR: 3 to 6 characters, a digit second or third";
    case WSPR_COMPOUND_CALL: return "a callsign with / needs WSPR's two-message form, not supported";
    case WSPR_BAD_LOC: return "the locator must be AA00 to RR99 (four characters, or six)";
    case WSPR_BAD_DBM: return "WSPR reports 0 to 60 dBm ending in 0, 3 or 7";
    }
    return "?";
}
