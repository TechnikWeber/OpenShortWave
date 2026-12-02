// Small helpers shared by the firmware and the PC tests.
// SPDX-License-Identifier: MIT
#pragma once
#include <stddef.h>
#include <stdint.h>

// CRC-32 (IEEE 802.3, as zlib.crc32). Pass 0 as crc for the first block.
uint32_t crc32_update(uint32_t crc, const void *data, size_t len);

// Command arguments of the form "key=value" separated by spaces.
// Returns 1 and copies the value if the key is present, else 0.
int kv_str(const char *line, const char *key, char *out, int outlen);
double kv_double(const char *line, const char *key, double dflt);
long kv_long(const char *line, const char *key, long dflt);
