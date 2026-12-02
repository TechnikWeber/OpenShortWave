// Parse test commands into a schedule configuration and print plans and
// schedules as JSON. Shared by the firmware and the PC tool sched_dump, so the
// PC tests see exactly what the firmware sends.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#include "sched.h"
#include "si5351_regs.h"

// Waveform clock divider for an I2C clock: f_sys / (5 * speed), rounded.
uint32_t cmd_clkdiv(double f_sys, double speed_hz);

// Fill cfg from "key=value" arguments (see README for the keys). clkdiv is the
// PIO clock divider of the I2C waveform. 0, or -1 with a message.
int cmd_parse_sched(const char *line, double f_sys, sched_cfg *cfg, uint32_t *clkdiv,
                    char *err, int errlen);

void cmd_print_plan(const si_plan *pl);

// One JSON line describing the schedule; `extra` is appended inside the object
// (e.g. "\"capture\":{...}") or NULL.
void cmd_print_sched(const sched_cfg *cfg, const si_plan *pl, const sched_update *up,
                     const sched_info *info, uint32_t clkdiv, double f_sys, const char *extra);
