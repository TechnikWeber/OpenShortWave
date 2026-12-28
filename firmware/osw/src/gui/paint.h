// Painting an SSTV picture: strokes with a round brush in twelve colours and three widths, an eraser that brings back
// what lies under the painting, texts with an outline, and undo back to the beginning. Nothing of LVGL but its fonts,
// so the tests can paint without a display.
//
// A painting is what it began on (a colour, the test card or a kept picture) and the list of strokes and texts since,
// some two bytes a point: undo draws all of it again but the last, a stretch at a time (paint_poll), as a long list
// takes the RP2350 half a second. When the list is full the painter takes no more (paint_full): the screen then writes
// the painting into the flash and goes on from there (paint_rebase). The top 16 lines belong to the callsign
// (paint_head) and are never painted over.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "lvgl.h"
#include "sstv.h"

#define PAINT_HEAD 16        // lines of the callsign
#define PAINT_COLOURS 12
#define PAINT_WIDTHS 3       // of the brush, and sizes of a text
#define PAINT_TEXT_MAX 40

typedef enum { PAINT_ON_COLOUR = 0, PAINT_ON_CARD, PAINT_ON_PLACE } paint_on;

typedef struct {
    uint16_t *img;           // SSTV_W x SSTV_H, RGB565
    uint8_t *op;             // the strokes and texts
    uint32_t n, max;         // bytes
    uint32_t count;          // so many strokes and texts
    uint8_t on;              // paint_on: what lies under them, ...
    int8_t place;            // ... a place of pics.h, ...
    uint16_t colour;         // ... or a colour (RGB565)
    uint32_t seq;            // ... the picture in it then
    bool changed;            // since the beginning; the screen clears it when it has kept the painting
    bool busy, inside;       // drawing again after an undo, inside a stroke, ...
    uint32_t at;             // ... up to here
    // the stroke under way
    bool down, full, erase;
    uint16_t c;
    float r;
    int16_t x, y;            // its last point, ...
    float mx, my;            // ... and where it is drawn to: the middle before it
    int16_t x0, y0, x1, y1;  // drawn since paint_area; x1 < x0: nothing
} paint;

uint16_t paint_colour(int i);                       // RGB565
uint16_t paint_edge(uint16_t c);                    // around the letters of this colour: black, or white
const lv_font_t *paint_font(int size);

void paint_begin(paint *p, uint16_t *img, void *mem, size_t len, paint_on on, int arg);   // arg: the colour in
                                                    // RGB565, or the place; draws the picture it begins on
void paint_rebase(paint *p, int place);             // the picture in this place is the painting as it is now
bool paint_base_ok(const paint *p);                 // false: its place holds another picture by now

// x, y: pixels of the picture; colour: 0 to PAINT_COLOURS - 1, -1: the eraser
bool paint_down(paint *p, int x, int y, int colour, int width);   // false: busy, the list is full, or nothing to
                                                    // bring back for the eraser (paint_base_ok)
void paint_move(paint *p, int x, int y);
void paint_up(paint *p);
bool paint_text(paint *p, int x, int y, int colour, int size, const char *s);   // x, y: its upper left corner
bool paint_undo(paint *p);                          // false: nothing to undo
void paint_poll(paint *p, int points);              // draws on after an undo, about so many points
bool paint_busy(const paint *p);                    // ... until this is false; strokes and texts wait for it
bool paint_full(const paint *p);
int paint_used_pct(const paint *p);
bool paint_area(paint *p, int *x0, int *y0, int *x1, int *y1);   // what has changed since the last call; false: nothing

void paint_head(uint16_t *img, const char *call, const char *loc);   // the top 16 lines: the callsign, the locator
void paint_header(paint *p);                        // ... with the operator's own, as the settings have them now
int paint_text_w(int size, const char *s);
