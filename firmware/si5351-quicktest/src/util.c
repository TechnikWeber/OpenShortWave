// Small helpers, see util.h.
// SPDX-License-Identifier: MIT
#include "util.h"

#include <stdlib.h>
#include <string.h>

uint32_t crc32_update(uint32_t crc, const void *data, size_t len) {
    const uint8_t *p = (const uint8_t *)data;
    crc = ~crc;
    while (len--) {
        crc ^= *p++;
        for (int k = 0; k < 8; k++)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }
    return ~crc;
}

int kv_str(const char *line, const char *key, char *out, int outlen) {
    size_t kl = strlen(key);
    const char *p = line;
    while (*p) {
        while (*p == ' ' || *p == '\t')
            p++;
        if (!strncmp(p, key, kl) && p[kl] == '=') {
            p += kl + 1;
            int n = 0;
            while (*p && *p != ' ' && *p != '\t' && *p != '\r' && *p != '\n' && n < outlen - 1)
                out[n++] = *p++;
            out[n] = 0;
            return 1;
        }
        while (*p && *p != ' ' && *p != '\t')
            p++;
    }
    return 0;
}

double kv_double(const char *line, const char *key, double dflt) {
    char v[40];
    if (!kv_str(line, key, v, sizeof v))
        return dflt;
    return strtod(v, NULL);
}

long kv_long(const char *line, const char *key, long dflt) {
    char v[40];
    if (!kv_str(line, key, v, sizeof v))
        return dflt;
    return strtol(v, NULL, 0);
}
