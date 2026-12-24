// The Morse code of the characters the radio keys and decodes: ASCII 32 to 95 (letters in capitals), as dots and
// dashes ("-.-.").
// SPDX-License-Identifier: MIT
#pragma once

const char *morse_code(char c);       // the code of c (a letter in either case), "" for the space, NULL if none
char morse_char(const char *code);    // the character of a code, 0 if none
