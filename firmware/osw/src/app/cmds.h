// The console commands of the firmware (help lists them; firmware/osw/README.md describes them).
// SPDX-License-Identifier: MIT
#pragma once
#include "console.h"

void cmds_register(cons *c);

// The settings of the console's set, for the settings screen: its name, its help (with the unit and the range), its
// value as text; numeric ones go up or down by steps of their unit (0.5 W for the powers), within their range, and
// take effect as set's do.
int set_field_count(void);
const char *set_field_name(int i);
const char *set_field_help(int i);
bool set_field_numeric(int i);
void set_field_text(int i, char *buf, size_t n);
bool set_field_step(int i, int steps);   // false: not numeric, or already at the end
const char *set_save_now(void);          // set save: NULL when written, else why not
