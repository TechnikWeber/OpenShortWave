// Small helpers shared by the core modules, see util.h.
// SPDX-License-Identifier: MIT
#include "util.h"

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
