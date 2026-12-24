// Forced into the sources of lib/ft8_lib by CMakeLists.txt: its message.c uses stpcpy, which MinGW does not have and
// other C libraries declare only on request. ft8rx.c has it.
// SPDX-License-Identifier: MIT
#pragma once
char *osw_stpcpy(char *dst, const char *src);
#define stpcpy osw_stpcpy
