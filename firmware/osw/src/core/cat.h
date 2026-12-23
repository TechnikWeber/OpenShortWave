// CAT on the second USB serial port: a subset of the Kenwood TS-480 protocol, as WSJT-X, JS8Call, fldigi, flrig
// and N1MM know it through hamlib. Commands end with ';'; unknown ones are answered with "?;".
//
//   ID  FA  FB  FR  FT  MD  IF  TX  RX  PS  AI  PC  KS  SM  FW  NB  NR  RA  PA
//
// Transmitting goes through the transmit protection like every other source (TXSRC_CAT).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "radio.h"

typedef void (*cat_write_fn)(void *ctx, const char *s, size_t n);

typedef struct {
    // the radio side; any of the hooks may be NULL
    osw_radio *radio;
    bool (*tx)(void *ctx, bool on);   // transmit on or off; false if refused
    bool (*transmitting)(void *ctx);
    int (*power_w)(void *ctx);        // power setting [W]
    void (*set_power_w)(void *ctx, int w);
    int (*smeter)(void *ctx);         // 0..30 as the TS-480 reports it
    void *ctx;
    cat_write_fn write;
    void *wctx;
    char buf[48];
    int len;
    uint32_t commands, errors;
} cat_t;

void cat_init(cat_t *c, osw_radio *radio, cat_write_fn write, void *wctx);
void cat_input(cat_t *c, const char *data, size_t n);
