// Small helpers shared by the core modules.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define OSW_COUNT(a) (sizeof(a) / sizeof((a)[0]))

static inline float osw_clampf(float x, float lo, float hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline int32_t osw_clampi(int32_t x, int32_t lo, int32_t hi) {
    return x < lo ? lo : (x > hi ? hi : x);
}

static inline float osw_minf(float a, float b) {
    return a < b ? a : b;
}

static inline float osw_maxf(float a, float b) {
    return a > b ? a : b;
}

// Piecewise linear interpolation in a table with rising xs, clamped at both ends.
float osw_interp(const float *xs, const float *ys, int n, float x);

// CRC-32 as zlib's crc32 (IEEE 802.3, reflected); start with crc = 0.
uint32_t osw_crc32(uint32_t crc, const void *data, size_t n);

// Base64: the text of n bytes (4 characters for each 3 bytes begun, without a terminator), its length; and back: the
// bytes, or -1 if the text is not base64 or gives more than max.
size_t osw_b64(const uint8_t *in, size_t n, char *out);
int osw_unb64(const char *s, uint8_t *out, size_t max);

// The date of a time in seconds since 1970 (UTC).
void osw_date(uint32_t t, int *y, int *mo, int *d);

// Copy a string into a fixed buffer, always terminated.
void osw_strlcpy(char *dst, const char *src, size_t size);
