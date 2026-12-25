// The command console on the first USB serial port: one line per command, "group command args", answered in
// text or, after "json on", in one line of JSON (out.h). Arguments are words or key=value pairs; double quotes
// keep spaces together. Every received line counts as the heartbeat of the host for console test
// transmissions.
//
//   osw> si freq 14.074M
//   osw> tx carrier w=5 s=10
//   osw> json on
//   {"cmd":"si.status","data":{...},"ok":true}
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "out.h"

#define CONS_LINE_MAX 200
#define CONS_ARGS_MAX 16
#define CONS_GROUPS_MAX 32   // the board registers 25 (test_app checks the room); one more is dropped

// A command: argv[0] is the command word (without its group), the arguments follow.
typedef int (*cons_fn)(out_t *o, int argc, char **argv);

typedef struct {
    const char *name;
    const char *args;   // e.g. "<hz>" or "[w=<W>] [s=<s>]"
    const char *help;
    cons_fn fn;
} cons_cmd;

typedef struct {
    const char *name;   // NULL: top-level commands
    const char *help;
    const cons_cmd *cmds;
    int n;
} cons_group;

typedef void (*cons_hook)(void *ctx);

typedef struct {
    char line[CONS_LINE_MAX];
    int len;
    bool echo, overflow;
    char last;
    out_t out;
    const cons_group *groups[CONS_GROUPS_MAX];
    int ngroups;
    cons_hook on_line;
    void *hook_ctx;
    uint32_t lines;
} cons;

void cons_init(cons *c, out_write_fn write, void *ctx);
int cons_add(cons *c, const cons_group *g);
void cons_on_line(cons *c, cons_hook fn, void *ctx);

// Bytes from the serial port.
void cons_input(cons *c, const char *buf, size_t n);

// Run one line as if it had been typed; returns the command's result (0 = ok).
int cons_exec(cons *c, const char *line);

void cons_prompt(cons *c);
bool cons_json(const cons *c);

// Argument helpers.
const char *arg_kv(int argc, char **argv, const char *key);   // value of key=value, or NULL
bool arg_long(int argc, char **argv, const char *key, long *v);
bool arg_double(int argc, char **argv, const char *key, double *v);
bool arg_flag(int argc, char **argv, const char *word);       // a bare word among the arguments
bool parse_long(const char *s, long *v);                      // decimal or 0x hex
bool parse_double(const char *s, double *v);
bool parse_freq(const char *s, double *hz);                   // 14074000, 14.074M, 7074k, 7074.5k
bool parse_onoff(const char *s, bool *v);                     // on/off, 1/0, yes/no, true/false
