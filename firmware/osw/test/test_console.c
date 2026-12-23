// Console: parsing, text and JSON output, line input.
// SPDX-License-Identifier: MIT
#include <stdlib.h>
#include <string.h>

#include "console.h"
#include "test.h"

static char g_buf[4096];
static size_t g_len;

static void sink(void *ctx, const char *s, size_t n) {
    (void)ctx;
    if (g_len + n < sizeof g_buf) {
        memcpy(g_buf + g_len, s, n);
        g_len += n;
        g_buf[g_len] = '\0';
    }
}

static void clear(void) {
    g_len = 0;
    g_buf[0] = '\0';
}

static int t_add(out_t *o, int argc, char **argv) {
    long a, b;
    if (!arg_long(argc, argv, "a", &a) || !arg_long(argc, argv, "b", &b)) {
        out_errorf(o, "usage: t add a=<n> b=<n>");
        return -1;
    }
    out_int(o, "sum", a + b);
    return 0;
}

static int t_nest(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_str(o, "name", "say \"hi\"\n");
    out_obj(o, "pll");
    out_bool(o, "locked", true);
    out_float(o, "vco", 700.5, 1);
    out_close(o);
    out_arr(o, "list");
    out_int(o, NULL, 1);
    out_int(o, NULL, 2);
    out_close(o);
    out_float(o, "bad", 0.0 / 0.0, 2);
    return 0;
}

static const cons_cmd k_t[] = {
    {"add", "a=<n> b=<n>", "add two numbers", t_add},
    {"nest", "", "nested output", t_nest},
};
static const cons_group k_tg = {"t", "test commands", k_t, 2};

static int g_lines;
static void hook(void *ctx) {
    (void)ctx;
    g_lines++;
}

void test_console(void) {
    cons c;
    cons_init(&c, sink, NULL);
    cons_add(&c, &k_tg);
    c.echo = false;

    clear();
    CHECK(cons_exec(&c, "t add a=2 b=40") == 0 && !strcmp(g_buf, "sum: 42\n"), "text answer: [%s]", g_buf);
    clear();
    CHECK(cons_exec(&c, "t.add a=1 b=1") == 0 && !strcmp(g_buf, "sum: 2\n"), "dotted form: [%s]", g_buf);
    clear();
    CHECK(cons_exec(&c, "t add a=1") != 0 && strstr(g_buf, "error: usage"), "usage error: [%s]", g_buf);
    clear();
    CHECK(cons_exec(&c, "frobnicate") != 0 && strstr(g_buf, "unknown command"), "unknown: [%s]", g_buf);
    clear();
    cons_exec(&c, "help");
    CHECK(strstr(g_buf, "groups: t") && strstr(g_buf, "json on|off"), "help lists: [%s]", g_buf);
    clear();
    cons_exec(&c, "t");
    CHECK(strstr(g_buf, "t add a=<n> b=<n>"), "group help: [%s]", g_buf);

    clear();
    cons_exec(&c, "json on");
    CHECK(!strcmp(g_buf, "{\"cmd\":\"json\",\"data\":{\"json\":true},\"ok\":true}\n"), "json on: [%s]", g_buf);
    clear();
    cons_exec(&c, "t add a=2 b=3");
    CHECK(!strcmp(g_buf, "{\"cmd\":\"t.add\",\"data\":{\"sum\":5},\"ok\":true}\n"), "JSON answer: [%s]", g_buf);
    clear();
    cons_exec(&c, "nope");
    CHECK(!strcmp(g_buf, "{\"cmd\":\"nope\",\"data\":{},\"error\":\"unknown command; try help\",\"ok\":false}\n"),
          "JSON error: [%s]", g_buf);
    clear();
    cons_exec(&c, "t nest");
    CHECK(!strcmp(g_buf, "{\"cmd\":\"t.nest\",\"data\":{\"name\":\"say \\\"hi\\\"\\n\",\"pll\":{\"locked\":true,"
                         "\"vco\":700.5},\"list\":[1,2],\"bad\":null},\"ok\":true}\n"),
          "JSON nesting and escaping: [%s]", g_buf);
    clear();
    cons_exec(&c, "json off");
    CHECK(!strcmp(g_buf, "json: no\n"), "json off answers in text: [%s]", g_buf);
    clear();
    cons_exec(&c, "t nest");
    CHECK(strstr(g_buf, "pll:\n  locked: yes\n  vco: 700.5\n") && strstr(g_buf, "list: 1 2\n"),
          "text nesting: [%s]", g_buf);

    // line input: CR LF, backspace, quotes, overflow, heartbeat hook
    cons_on_line(&c, hook, NULL);
    g_lines = 0;
    clear();
    const char *in = "t add a=1 b=9\r\nt add a=1 b=X\b2\n";
    cons_input(&c, in, strlen(in));
    CHECK(g_lines == 2, "two lines (CR LF counts once): %d", g_lines);
    CHECK(strstr(g_buf, "sum: 10\n") && strstr(g_buf, "sum: 3\n"), "backspace edits: [%s]", g_buf);
    clear();
    char longline[300];
    memset(longline, 'x', sizeof longline);
    longline[sizeof longline - 1] = '\n';
    cons_input(&c, longline, sizeof longline);
    CHECK(strstr(g_buf, "line too long"), "overflow reported: [%s]", g_buf);
    c.echo = true;
    clear();
    cons_input(&c, "hb\r", 3);
    CHECK(strstr(g_buf, "hb\r\n") && strstr(g_buf, "osw> "), "echo and prompt: [%s]", g_buf);

    double hz;
    CHECK(parse_freq("14.074M", &hz) && NEAR(hz, 14074000.0, 1e-3), "14.074M");
    CHECK(parse_freq("7074k", &hz) && NEAR(hz, 7074000.0, 1e-3), "7074k");
    CHECK(parse_freq("7074.5kHz", &hz) && NEAR(hz, 7074500.0, 1e-3), "7074.5kHz");
    CHECK(parse_freq("14074000", &hz) && NEAR(hz, 14074000.0, 1e-3), "plain Hz");
    CHECK(!parse_freq("abc", &hz) && !parse_freq("14x", &hz), "bad frequencies");
    long v;
    CHECK(parse_long("0x1F", &v) && v == 31 && !parse_long("12a", &v), "integers");
    bool on;
    CHECK(parse_onoff("yes", &on) && on && parse_onoff("0", &on) && !on && !parse_onoff("maybe", &on), "on/off");
    char *argv[] = {"cmd", "w=5", "fast", "\"x\""};
    CHECK(arg_flag(4, argv, "fast") && !arg_flag(4, argv, "w") && arg_kv(4, argv, "w") &&
              !strcmp(arg_kv(4, argv, "w"), "5"),
          "argument helpers");
}
