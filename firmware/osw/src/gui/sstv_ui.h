// The parts of the SSTV screen: scr_sstv.c has the frame, the receiving view and what follows what, sstv_paint.c the
// painting, sstv_pics.c the kept pictures, sstv_send.c the sending. Only these four include it.
//
// The memory of the picture (gk_pool) holds either the picture being received with its decoder, or a painting with the
// list of its strokes. The views only show it, or a kept picture out of the flash, so looking at the kept ones ends
// neither. What takes the flash seconds (a painting that leaves the memory, one that is kept) is done step by step in
// the screen's update: S.go names it.
//
// What is sent is what a painting is: the picture in memory with the operator's callsign in its top lines; a kept or
// received one is taken as a painting without strokes. While it is on the air (sstvtx_busy) it stays as it is.
// SPDX-License-Identifier: MIT
#pragma once
#include "gui_kit.h"
#include "paint.h"
#include "pics.h"
#include "sstv.h"

#define PIC_Y 21
#define PIC_H (KEYS_Y - PIC_Y)   // the lines that are seen: the keys cover the last three
#define RP_X 326                 // the right side
#define RP_W 150
#define SP_H 30                  // the spectrum
#define SP_LOG2 8
#define SP_N (1 << SP_LOG2)

typedef enum { VIEW_RX = 0, VIEW_PAINT, VIEW_PICS, VIEW_ONE, VIEW_SEND } sstv_view;

typedef struct {                 // receiving
    lv_obj_t *cur, *hint;        // the line being drawn; what to do while there is no picture
    lv_obj_t *bar, *sp;
    alabel mode, text, left, off, ppm, snr;
    alabel tune, hand;           // the texts of the two buttons
    uint32_t pictures;           // what the picture's part of the screen shows
    uint16_t line;
    uint8_t state;
    uint32_t t_sp, sp_m;         // the spectrum's last turn: when, and up to which sample
    float pw[SP_N / 2];          // its power per bin, averaged; the bins from its left edge on
    uint8_t px[RP_W * SP_H];     // opacity
} view_rx;

typedef struct {                 // painting
    bool lift;                   // the finger paints nothing until it is lifted: it came at a wrong moment
    lv_obj_t *colour[PAINT_COLOURS], *width[PAINT_WIDTHS + 1], *dot[PAINT_WIDTHS];
    int8_t colour_on, width_on;  // as they are drawn
    alabel on, b[4], note[2];
    lv_obj_t *text;              // the text that is not put down yet: its frame, NULL: none
    int8_t text_c, text_w;       // its colour and size, as they are drawn
    bool held;                   // the finger holds it, ...
    int16_t gx, gy;              // ... so far from its corner
    gk_letters kb;               // the keyboard of its sheet
    alabel typed;
} view_paint;

typedef struct {                 // the kept pictures
    lv_obj_t *cell[HAL_PICS_N];
    uint32_t seq[HAL_PICS_N];    // what they show: the number of the picture in the flash, ...
    int8_t mark[HAL_PICS_N];     // ... its mark, 2: being written
    alabel count, what, state, keep, by_itself;
    lv_obj_t *itself;
    int8_t itself_on;
    uint32_t t;
} view_pics;

typedef struct {                 // one of them at its full size
    uint32_t seq;
    alabel mark, b[2];
    int8_t marked, sure;         // as they are drawn
    uint32_t sure_ms;            // DELETE was tapped once: until then; 0: not
} view_one;

typedef struct {                 // sending
    lv_obj_t *cur, *bar, *b, *note, *sm;   // the line on the air, the progress, START or STOP, a word on it, the S-meter
    alabel mode, left, text, on, power, swr, start;
    uint32_t t0;                 // the view's start: the second tap of a double tap on SEND does not transmit
    int8_t busy;                 // as the button is drawn
    int16_t line;
} view_send;

enum { GO_NONE = 0, GO_RX, GO_LEAVE, GO_KEEP, GO_PAINT, GO_FULL, GO_SEND, GO_BACK };   // what is under way
enum { FIRST_NONE = 0, FIRST_KEEP, FIRST_DROP };                     // ... and before it, with the last painting
#define ON_MEMORY 100            // besides paint_on: on the picture in memory
#define SSTV_TWICE_MS 600u

typedef struct {
    gk_status st;
    lv_obj_t *rx_p, *rx_l, *band, *dial, *side;
    lv_obj_t *area, *cv;         // the picture's part of the screen; the picture
    lv_obj_t *over, *right;      // what the view lays over it, and the view's right side: cleaned at a change
    gk_keys k;
    const char *why;             // the decoder did not start
    int tx_shown;
    uint8_t view;                // sstv_view
    int8_t want;                 // the one to change to, -1: none
    int8_t place;                // VIEW_ONE: its picture

    uint8_t go;                  // GO_..., with a picture on its way into the flash:
    bool storing;                // it is being written, ...
    int8_t go_place;             // ... into this place, -1: not yet chosen
    uint8_t first;               // FIRST_...
    uint8_t on;                  // GO_PAINT: what the next painting begins on (paint_on, ON_MEMORY), ...
    uint16_t arg;                // ... its colour or place, ...
    uint8_t after;               // ... the view it is shown in, VIEW_PAINT or VIEW_SEND, ...
    bool at_once;                // ... and it goes on the air at once (the console's sstv tx)
    bool sending;                // it was on the air at the last update, ...
    uint32_t sent;               // ... with so many sent before
    uint8_t back;                // GO_BACK, GO_RX: receive again as soon as nothing is under way
    const char *waits;           // why it does not go on just now

    uint8_t fails;               // so often the flash did not take the draft

    bool painting;               // the memory holds a painting, and the decoder rests
    int8_t mine;                 // the place it was kept in last, -1: in none yet, ...
    uint32_t mine_seq;           // ... and as which picture: KEEP writes it there again
    paint p;
    int8_t colour, width;        // the brush: a colour, -1 the eraser; and a text's size
    int8_t ink;                  // the last colour that was not the eraser
    bool floats;                 // a text lies on the picture and is not put down yet, ...
    int16_t tx, ty;              // ... its upper left corner here
    char text[PAINT_TEXT_MAX + 1];

    union {
        view_rx rx;
        view_paint pt;
        view_pics pics;
        view_one one;
        view_send send;
    } u;
} sstv_screen;
GK_STATE(sstv_screen, S);
#define S (*S_)

// gk_pool: the picture, then the decoder and the spectrum's FFT, or the strokes of a painting
#define PIC_PX (SSTV_W * SSTV_H)
#define PIC_REST ((uint8_t *)gk_pool + PIC_PX * 2)
#define PIC_REST_BYTES (sizeof gk_pool - PIC_PX * 2)

typedef struct {
    const char *name;            // gui status
    void (*build)(void);         // on S.over and S.right, S.u being zero
    void (*update)(void);
    void (*status)(out_t *o);
} sstv_part_view;
extern const sstv_part_view sstv_v_paint, sstv_v_pics, sstv_v_one, sstv_v_send;

// scr_sstv.c
void sstv_show(sstv_view v);     // at the next update, so also inside an event of LVGL
void sstv_canvas(const uint16_t *px);   // the picture that is seen, NULL: none
void sstv_area(int x0, int y0, int x1, int y1);   // this part of it is drawn anew
void sstv_paint_on(int on, int arg);     // begins a painting (paint_on, ON_MEMORY); asks first if one would be lost
void sstv_start(void);           // the picture in memory goes on the air, or if it is there already, it ends
void sstv_paint_sheet(void);     // on what?
void sstv_keep(void);            // the picture in memory into a place
bool sstv_drafted(void);         // the ninth place holds a painting
bool sstv_kept(void);            // the picture in memory lies in one of the eight places, just as it is
lv_obj_t *sstv_button(int x, int y, int w, lv_event_cb_t cb, int ud, alabel *l, const char *text);
void sstv_row(int y, const char *name, alabel *v);
void sstv_time(char *buf, size_t n, int64_t utc_ms);   // "28 Dec 14:03", an en dash without a time

// sstv_paint.c
void sstv_paint_touch(int x, int y, int phase);   // x, y: of the picture; phase: 0 down, 1 moved, 2 up
bool sstv_text_put(void);        // the text that floats into the picture; false: the list of strokes is full
