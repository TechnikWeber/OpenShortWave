// Console output in text or JSON, see out.h.
// SPDX-License-Identifier: MIT
#include "out.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

void out_init(out_t *o, out_write_fn write, void *ctx, bool json) {
    memset(o, 0, sizeof *o);
    o->write = write;
    o->ctx = ctx;
    o->json = json;
}

void out_set_json(out_t *o, bool json) {
    o->json = json;
}

static void put(out_t *o, const char *s, size_t n) {
    if (o->write && n)
        o->write(o->ctx, s, n);
}

static void puts_(out_t *o, const char *s) {
    put(o, s, strlen(s));
}

static void putf(out_t *o, const char *fmt, ...) {
    char buf[160];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    put(o, buf, (size_t)n < sizeof buf ? (size_t)n : sizeof buf - 1);
}

static void json_string(out_t *o, const char *s) {
    put(o, "\"", 1);
    const char *run = s;
    for (; s && *s; s++) {
        unsigned char ch = (unsigned char)*s;
        if (ch == '"' || ch == '\\' || ch < 0x20) {
            put(o, run, (size_t)(s - run));
            if (ch == '"')
                puts_(o, "\\\"");
            else if (ch == '\\')
                puts_(o, "\\\\");
            else if (ch == '\n')
                puts_(o, "\\n");
            else if (ch == '\t')
                puts_(o, "\\t");
            else
                putf(o, "\\u%04x", ch);
            run = s + 1;
        }
    }
    if (s)
        put(o, run, (size_t)(s - run));
    put(o, "\"", 1);
}

static void indent(out_t *o) {
    for (int i = 0; i < o->depth; i++)
        puts_(o, "  ");
}

static void close_line(out_t *o) {
    if (o->line_open) {
        puts_(o, "\n");
        o->line_open = false;
    }
}

// The header of the frame, once: JSON opens the object, text marks an event.
static void header(out_t *o) {
    if (!o->pending)
        return;
    o->pending = false;
    if (o->json) {
        puts_(o, o->event ? "{\"event\":" : "{\"cmd\":");
        json_string(o, o->name);
        puts_(o, ",\"data\":{");
    } else if (o->event) {
        putf(o, "[%s]\n", o->name);
    }
}

// Start a field: comma and key in JSON, indentation and key in text.
static void key_(out_t *o, const char *key) {
    header(o);
    int d = o->depth;
    bool in_array = o->array[d];
    if (o->json) {
        if (!o->first[d])
            put(o, ",", 1);
        o->first[d] = false;
        if (!in_array) {
            json_string(o, key ? key : "");
            put(o, ":", 1);
        }
        return;
    }
    if (in_array) {
        put(o, o->first[d] ? "" : " ", o->first[d] ? 0 : 1);
        o->first[d] = false;
        o->line_open = true;
        return;
    }
    close_line(o);
    indent(o);
    puts_(o, key ? key : "");
    puts_(o, ": ");
}

static void end_field(out_t *o) {
    if (!o->json && !o->array[o->depth])
        puts_(o, "\n");
}

static void frame(out_t *o, const char *name, bool event) {
    o->depth = 0;
    o->first[0] = true;
    o->array[0] = false;
    o->line_open = false;
    o->err[0] = '\0';
    o->open = true;
    o->pending = true;
    o->event = event;
    snprintf(o->name, sizeof o->name, "%s", name ? name : "");
}

void out_begin(out_t *o, const char *cmd) {
    frame(o, cmd, false);
}

void out_event(out_t *o, const char *event) {
    frame(o, event, true);
}

int out_end(out_t *o, int rc) {
    header(o);
    while (o->depth > 0)
        out_close(o);
    close_line(o);
    if (rc != 0 && !o->err[0])
        snprintf(o->err, sizeof o->err, "failed (%d)", rc);
    if (o->err[0] && rc == 0)
        rc = -1;
    if (o->json && o->event) {
        puts_(o, "}}\n");
    } else if (o->json) {
        puts_(o, "}");
        if (o->err[0]) {
            puts_(o, ",\"error\":");
            json_string(o, o->err);
        }
        puts_(o, rc == 0 ? ",\"ok\":true}\n" : ",\"ok\":false}\n");
    } else if (o->err[0]) {
        putf(o, "error: %s\n", o->err);
    }
    o->open = false;
    return rc;
}

void out_int(out_t *o, const char *key, long long v) {
    key_(o, key);
    putf(o, "%lld", v);
    end_field(o);
}

void out_uint(out_t *o, const char *key, unsigned long long v) {
    key_(o, key);
    putf(o, "%llu", v);
    end_field(o);
}

void out_hex(out_t *o, const char *key, unsigned long v, int digits) {
    key_(o, key);
    if (o->json)
        putf(o, "%lu", v);
    else
        putf(o, "0x%0*lX", digits, v);
    end_field(o);
}

void out_float(out_t *o, const char *key, double v, int decimals) {
    key_(o, key);
    if (!isfinite(v))
        puts_(o, o->json ? "null" : "-");
    else
        putf(o, "%.*f", decimals, v);
    end_field(o);
}

void out_str(out_t *o, const char *key, const char *v) {
    key_(o, key);
    if (o->json)
        json_string(o, v ? v : "");
    else
        puts_(o, v ? v : "");
    end_field(o);
}

void out_str_open(out_t *o, const char *key) {
    key_(o, key);
    if (o->json)
        put(o, "\"", 1);
}

void out_str_part(out_t *o, const char *s, size_t n) {
    put(o, s, n);
}

void out_str_close(out_t *o) {
    if (o->json)
        put(o, "\"", 1);
    end_field(o);
}

void out_text(out_t *o, const char *key, const char *v) {
    if (o->json || o->array[o->depth]) {
        out_str(o, key, v);
        return;
    }
    key_(o, key);
    puts_(o, "\n");
    size_t n = v ? strlen(v) : 0;
    while (n && v[n - 1] == '\n')
        n--;
    put(o, v, n);
    end_field(o);
}

void out_bool(out_t *o, const char *key, bool v) {
    key_(o, key);
    if (o->json)
        puts_(o, v ? "true" : "false");
    else
        puts_(o, v ? "yes" : "no");
    end_field(o);
}

static void open_(out_t *o, const char *key, bool array) {
    header(o);
    if (o->depth >= OUT_DEPTH)
        return;
    if (o->json) {
        key_(o, key);
        put(o, array ? "[" : "{", 1);
    } else if (o->array[o->depth]) {
        key_(o, key);   // an object or array inside an array: a new line per element
        close_line(o);
    } else {
        close_line(o);
        indent(o);
        puts_(o, key ? key : "");
        puts_(o, array ? ": " : ":\n");
        if (array)
            o->line_open = true;
    }
    o->depth++;
    o->first[o->depth] = true;
    o->array[o->depth] = array;
}

void out_obj(out_t *o, const char *key) {
    open_(o, key, false);
}

void out_arr(out_t *o, const char *key) {
    open_(o, key, true);
}

void out_close(out_t *o) {
    if (o->depth <= 0)
        return;
    bool array = o->array[o->depth];
    o->depth--;
    if (o->json)
        put(o, array ? "]" : "}", 1);
    else if (array)
        close_line(o);
}

void out_errorf(out_t *o, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(o->err, sizeof o->err, fmt, ap);
    va_end(ap);
}

void out_textf(out_t *o, const char *fmt, ...) {
    if (o->json)
        return;
    char buf[200];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    header(o);
    close_line(o);
    put(o, buf, (size_t)n < sizeof buf ? (size_t)n : sizeof buf - 1);
    puts_(o, "\n");
}

void out_raw(out_t *o, const char *s) {
    puts_(o, s);
}
