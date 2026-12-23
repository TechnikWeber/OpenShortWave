// Settings and calibration in flash: two copies each (core/settings.h), the newer valid one is loaded, a save
// overwrites the other one.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>

#include "settings.h"

typedef enum { STORE_LOADED = 0, STORE_DEFAULTS, STORE_ERROR } store_result;

store_result store_load_settings(osw_settings *s);
store_result store_load_cal(osw_cal *c);
bool store_save_settings(osw_settings *s);   // seals s (sequence number, CRC) and writes it
bool store_save_cal(osw_cal *c);
int store_slot_used(bool cal);               // slot of the copy loaded or written last, -1 if none
