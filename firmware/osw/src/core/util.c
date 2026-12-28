// Small helpers shared by the core modules, see util.h.
// SPDX-License-Identifier: MIT
#include "util.h"

#include <string.h>

float osw_interp(const float *xs, const float *ys, int n, float x) {
    if (n <= 0)
        return 0.0f;
    if (x <= xs[0])
        return ys[0];
    if (x >= xs[n - 1])
        return ys[n - 1];
    int i = 1;
    while (i < n - 1 && x > xs[i])
        i++;
    float t = (x - xs[i - 1]) / (xs[i] - xs[i - 1]);
    return ys[i - 1] + t * (ys[i] - ys[i - 1]);
}

uint32_t osw_crc32(uint32_t crc, const void *data, size_t n) {
    const uint8_t *p = data;
    crc = ~crc;
    while (n--) {
        crc ^= *p++;
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

void osw_strlcpy(char *dst, const char *src, size_t size) {
    if (!size)
        return;
    size_t i = 0;
    for (; src && src[i] && i + 1 < size; i++)
        dst[i] = src[i];
    dst[i] = '\0';
}

void osw_date(uint32_t t, int *y, int *mo, int *d) {   // days since 1970 to the date (proleptic Gregorian)
    int32_t z = (int32_t)(t / 86400u) + 719468;
    int32_t era = z / 146097, doe = z - era * 146097;
    int32_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int32_t doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *mo = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yoe + era * 400 + (*mo <= 2));
}

// ---------------------------------------------------------------- base64
static const char k_b64[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

size_t osw_b64(const uint8_t *in, size_t n, char *out) {
    size_t k = 0;
    for (size_t i = 0; i < n; i += 3) {
        uint32_t v = (uint32_t)in[i] << 16;
        if (i + 1 < n)
            v |= (uint32_t)in[i + 1] << 8;
        if (i + 2 < n)
            v |= in[i + 2];
        out[k++] = k_b64[v >> 18 & 63];
        out[k++] = k_b64[v >> 12 & 63];
        out[k++] = i + 1 < n ? k_b64[v >> 6 & 63] : '=';
        out[k++] = i + 2 < n ? k_b64[v & 63] : '=';
    }
    return k;
}

int osw_unb64(const char *s, uint8_t *out, size_t max) {
    size_t n = strlen(s), k = 0;
    if (n % 4)
        return -1;
    for (size_t i = 0; i < n; i += 4) {
        uint32_t v = 0;
        int pad = 0;
        for (int j = 0; j < 4; j++) {
            const char *p = s[i + (size_t)j] == '=' ? NULL : strchr(k_b64, s[i + (size_t)j]);
            bool end = s[i + (size_t)j] == '=' && i + 4 == n && j >= 2;
            if ((!p && !end) || (p && pad))
                return -1;
            pad += !p;
            v = v << 6 | (p ? (uint32_t)(p - k_b64) : 0u);
        }
        for (int j = 0; j < 3 - pad; j++) {
            if (k >= max)
                return -1;
            out[k++] = (uint8_t)(v >> (16 - 8 * j));
        }
    }
    return (int)k;
}
