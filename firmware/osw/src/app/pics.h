// The SSTV pictures: the one in memory (g_pic: received, painted or taken out of the flash; the SSTV screen lends it
// gk_pool) and the kept ones, in the flash below the voice memories: eight places, and a ninth for the painting that
// is under way, so that leaving the screen does not lose it.
//
// A place in the flash: a sector for the header, then 320 x 256 pixels in RGB565. Keeping a picture takes about 2.5 s:
// pics_poll erases and writes one sector a call, which parks core 1 each time (the receiver has gaps, the loudspeaker
// is silent meanwhile), and the header comes last, so that a power cut leaves the place empty. While the radio
// transmits it waits. The header's second page holds the mark: each change of it clears one more bit.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "console.h"
#include "hal.h"
#include "sstv.h"

#define PICS_N 8            // the places
#define PICS_DRAFT 8        // the painting that is under way
#define PICS_BYTES (SSTV_W * SSTV_H * 2u)
_Static_assert(PICS_DRAFT + 1 == HAL_PICS_N, "the places of the flash");

typedef enum { PICS_NONE = 0, PICS_RX, PICS_PAINTED, PICS_PC } pics_kind;   // received, painted here, from the PC

typedef struct {
    int64_t utc_ms;         // when it began; -1: the clock was not set
    uint32_t dial_hz;       // where it was received; else 0
    uint8_t kind;           // pics_kind
    int8_t mode;            // sstv_id, -1: none
    uint16_t lines;         // so many are there
    int16_t snr_db;
    uint8_t pad[6];
} pics_info;

typedef struct {
    uint16_t *img;          // SSTV_W x SSTV_H; NULL: the SSTV screen is not shown
    pics_info i;            // what it is
    int8_t kept;            // the place it is kept in, -1: in none
    int8_t base;            // the place its painting began on, for UNDO: it is overwritten last; -1: none
} pics_ram;
extern pics_ram g_pic;

void pics_init(void);
void pics_poll(void);                              // core 0's loop (app_poll)

const pics_info *pics_get(int place);              // NULL: empty
const uint16_t *pics_pixels(int place);            // in the flash
uint32_t pics_seq(int place);                      // the higher, the newer; 0: empty
bool pics_marked(int place);                       // it is not overwritten by itself
int pics_room(void);                               // where the next one goes: an empty place, else the oldest one
                                                   // without a mark; -1: all are marked
void pics_none(uint16_t *img);                     // g_pic: this memory, nothing in it yet

// NULL: done, or started; otherwise why not
const char *pics_save(int place, const uint16_t *img, const pics_info *i);   // img stays as it is until pics_busy ends
const char *pics_keep(void);                       // the picture in memory into the place pics_room names
const char *pics_mark(int place, bool on);
const char *pics_delete(int place);

bool pics_busy(void);                              // a picture is being written
int pics_done_pct(void);                           // ... so much of it
bool pics_writing(int place);                      // ... into this place, or one from the PC
bool pics_finish(void);                            // all of it now; false: it was given up, as the radio transmits
const char *pics_error(void);                      // why the last one was not kept, NULL: it was

// A picture from the PC, in stretches of PICS_PUT_N bytes, one after the other (osw.py sstv put)
#define PICS_PUT_N 128u
const char *pics_put_begin(int *place);
const char *pics_put(uint32_t off, const uint8_t *b);
const char *pics_put_end(const pics_info *i);
