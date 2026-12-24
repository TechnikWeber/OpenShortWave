// Output of the console: the same calls write readable text or one line of JSON per command, so every command
// serves a person at a terminal and a test program alike.
//
//   text:  key: value             JSON:  {"cmd":"si.status","data":{"key":value,...},"ok":true}
//          group:                        {"cmd":"x","data":{},"error":"unknown command","ok":false}
//            key: value                  {"event":"tx","data":{...}}
//
// No heap; strings are escaped for JSON, numbers that are not finite become null. The header of a frame is
// written with its first field, so a command may still switch the mode before it writes anything.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>

typedef void (*out_write_fn)(void *ctx, const char *s, size_t n);

#define OUT_DEPTH 8
#define OUT_ERR_MAX 120

typedef struct {
    out_write_fn write;
    void *ctx;
    bool json;
    int depth;                  // nesting below "data"
    bool first[OUT_DEPTH + 1];  // nothing written yet at this depth
    bool array[OUT_DEPTH + 1];  // this depth is an array
    bool line_open;             // text: a line of array items is open
    bool open;                  // between out_begin and out_end
    bool pending;               // the frame's header is not written yet (written with the first field)
    bool event;                 // the frame is an event, not the answer to a command
    char name[48];              // command or event of the frame
    char err[OUT_ERR_MAX];
} out_t;

void out_init(out_t *o, out_write_fn write, void *ctx, bool json);
void out_set_json(out_t *o, bool json);

// Frame one command; out_end returns rc, and writes the error if one was set (or rc != 0).
void out_begin(out_t *o, const char *cmd);
int out_end(out_t *o, int rc);

// Frame an event that the radio reports on its own (TX state, trips, buttons when enabled).
void out_event(out_t *o, const char *event);

// Fields. key is ignored inside arrays.
void out_int(out_t *o, const char *key, long long v);
void out_uint(out_t *o, const char *key, unsigned long long v);
void out_hex(out_t *o, const char *key, unsigned long v, int digits);   // text 0x..; JSON a number
void out_float(out_t *o, const char *key, double v, int decimals);
void out_str(out_t *o, const char *key, const char *v);
void out_bool(out_t *o, const char *key, bool v);
void out_obj(out_t *o, const char *key);   // begin a nested object
void out_arr(out_t *o, const char *key);   // begin an array
void out_close(out_t *o);                  // end the innermost object or array

// A string too long to hold at once (a screenshot's pixels), written in parts. The parts go out as they are: they
// must need no escaping (base64, say).
void out_str_open(out_t *o, const char *key);
void out_str_part(out_t *o, const char *s, size_t n);
void out_str_close(out_t *o);

// A long text with line breaks (the licence notices): JSON a string like out_str, text the key on a line of its own
// and the text below it as it is.
void out_text(out_t *o, const char *key, const char *v);

// Error message of the current command (the last one counts).
void out_errorf(out_t *o, const char *fmt, ...);

// A line of free text; only in text mode (JSON ignores it).
void out_textf(out_t *o, const char *fmt, ...);

// Raw output, for the prompt and the echo.
void out_raw(out_t *o, const char *s);
