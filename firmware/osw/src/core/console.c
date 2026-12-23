// The command console, see console.h.
// SPDX-License-Identifier: MIT
#include "console.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static cons *s_cur;   // the console that runs a built-in command

static int cmd_help(out_t *o, int argc, char **argv);
static int cmd_json(out_t *o, int argc, char **argv);
static int cmd_echo(out_t *o, int argc, char **argv);
static int cmd_hb(out_t *o, int argc, char **argv);

static const cons_cmd k_builtin[] = {
    {"help", "[group]", "list the commands, or those of a group", cmd_help},
    {"json", "on|off", "answer in one line of JSON per command", cmd_json},
    {"echo", "on|off", "echo typed characters and show the prompt", cmd_echo},
    {"hb", "", "heartbeat of the host (any line counts as well)", cmd_hb},
};
static const cons_group k_builtin_group = {NULL, "console", k_builtin, sizeof k_builtin / sizeof k_builtin[0]};

void cons_init(cons *c, out_write_fn write, void *ctx) {
    memset(c, 0, sizeof *c);
    out_init(&c->out, write, ctx, false);
    c->echo = true;
    cons_add(c, &k_builtin_group);
}

int cons_add(cons *c, const cons_group *g) {
    if (c->ngroups >= CONS_GROUPS_MAX)
        return -1;
    c->groups[c->ngroups++] = g;
    return 0;
}

void cons_on_line(cons *c, cons_hook fn, void *ctx) {
    c->on_line = fn;
    c->hook_ctx = ctx;
}

bool cons_json(const cons *c) {
    return c->out.json;
}

void cons_prompt(cons *c) {
    if (c->echo && !c->out.json)
        out_raw(&c->out, "osw> ");
}

// Split a line in place into words; double quotes keep spaces, \" inside quotes is a quote.
static int tokenize(char *s, char **argv, int max) {
    int argc = 0;
    while (*s) {
        while (*s == ' ' || *s == '\t')
            s++;
        if (!*s)
            break;
        if (argc >= max)
            return -1;
        if (*s == '"') {
            char *w = ++s;
            argv[argc++] = w;
            while (*s && *s != '"') {
                if (*s == '\\' && s[1])
                    s++;
                *w++ = *s++;
            }
            if (*s)
                s++;
            *w = '\0';
            if (*s == ' ' || *s == '\t')
                s++;
        } else {
            argv[argc++] = s;
            while (*s && *s != ' ' && *s != '\t')
                s++;
            if (*s)
                *s++ = '\0';
        }
    }
    return argc;
}

static const cons_cmd *find_cmd(const cons_group *g, const char *name) {
    for (int i = 0; i < g->n; i++)
        if (!strcmp(g->cmds[i].name, name))
            return &g->cmds[i];
    return NULL;
}

static const cons_group *find_group(const cons *c, const char *name) {
    for (int i = 0; i < c->ngroups; i++)
        if (c->groups[i]->name && !strcmp(c->groups[i]->name, name))
            return c->groups[i];
    return NULL;
}

static void group_help(out_t *o, const cons_group *g) {
    out_arr(o, g->name ? g->name : "commands");
    for (int i = 0; i < g->n; i++) {
        if (o->json) {
            out_obj(o, NULL);
            out_str(o, "name", g->cmds[i].name);
            out_str(o, "args", g->cmds[i].args);
            out_str(o, "help", g->cmds[i].help);
            out_close(o);
        }
    }
    out_close(o);
    if (!o->json) {
        for (int i = 0; i < g->n; i++) {
            char left[64];
            snprintf(left, sizeof left, "%s%s%s %s", g->name ? g->name : "", g->name ? " " : "", g->cmds[i].name,
                     g->cmds[i].args);
            out_textf(o, "  %-34s %s", left, g->cmds[i].help);
        }
    }
}

int cons_exec(cons *c, const char *line) {
    char buf[CONS_LINE_MAX];
    snprintf(buf, sizeof buf, "%s", line);
    // "si.status" is the same as "si status"
    char *dot = strchr(buf, '.');
    char *sp = strpbrk(buf, " \t");
    if (dot && (!sp || dot < sp) && dot != buf && isalpha((unsigned char)dot[1]))
        *dot = ' ';
    char *argv[CONS_ARGS_MAX];
    int argc = tokenize(buf, argv, CONS_ARGS_MAX);
    out_t *o = &c->out;
    if (argc == 0)
        return 0;
    char name[48];
    if (argc < 0) {
        out_begin(o, "?");
        out_errorf(o, "too many arguments (at most %d)", CONS_ARGS_MAX - 1);
        return out_end(o, -1);
    }
    const cons_group *g = find_group(c, argv[0]);
    const cons_cmd *cmd = NULL;
    int shift = 0;
    if (g) {
        if (argc < 2) {
            out_begin(o, argv[0]);
            group_help(o, g);
            return out_end(o, 0);
        }
        cmd = find_cmd(g, argv[1]);
        shift = 1;
        snprintf(name, sizeof name, "%s.%s", argv[0], argv[1]);
    } else {
        for (int i = 0; i < c->ngroups && !cmd; i++)
            if (!c->groups[i]->name)
                cmd = find_cmd(c->groups[i], argv[0]);
        snprintf(name, sizeof name, "%s", argv[0]);
    }
    if (!cmd) {
        out_begin(o, name);
        out_errorf(o, "unknown command; try help");
        return out_end(o, -1);
    }
    s_cur = c;
    out_begin(o, name);
    int rc = cmd->fn(o, argc - shift, argv + shift);
    rc = out_end(o, rc);
    s_cur = NULL;
    return rc;
}

void cons_input(cons *c, const char *buf, size_t n) {
    for (size_t i = 0; i < n; i++) {
        char ch = buf[i];
        char prev = c->last;
        c->last = ch;
        if (ch == '\n' && prev == '\r')
            continue;   // CR LF
        if (ch == '\r' || ch == '\n') {
            if (c->echo && !c->out.json)
                out_raw(&c->out, "\r\n");
            c->line[c->len] = '\0';
            c->lines++;
            if (c->on_line)
                c->on_line(c->hook_ctx);
            if (c->overflow) {
                out_begin(&c->out, "?");
                out_errorf(&c->out, "line too long (at most %d characters)", CONS_LINE_MAX - 1);
                out_end(&c->out, -1);
            } else {
                cons_exec(c, c->line);
            }
            c->len = 0;
            c->overflow = false;
            cons_prompt(c);
        } else if (ch == 0x08 || ch == 0x7F) {
            if (c->len > 0) {
                c->len--;
                if (c->echo && !c->out.json)
                    out_raw(&c->out, "\b \b");
            }
        } else if (ch == 0x03) {   // Ctrl-C
            c->len = 0;
            c->overflow = false;
            if (c->echo && !c->out.json)
                out_raw(&c->out, "^C\r\n");
            cons_prompt(c);
        } else if ((unsigned char)ch >= 0x20) {
            if (c->len < CONS_LINE_MAX - 1) {
                c->line[c->len++] = ch;
                if (c->echo && !c->out.json) {
                    char e[2] = {ch, '\0'};
                    out_raw(&c->out, e);
                }
            } else {
                c->overflow = true;
            }
        }
    }
}

// ---------------------------------------------------------------- built-in commands

static int cmd_help(out_t *o, int argc, char **argv) {
    cons *c = s_cur;
    if (argc >= 2) {
        const cons_group *g = find_group(c, argv[1]);
        if (!g) {
            out_errorf(o, "no group %s", argv[1]);
            return -1;
        }
        group_help(o, g);
        return 0;
    }
    for (int i = 0; i < c->ngroups; i++)
        if (!c->groups[i]->name)
            group_help(o, c->groups[i]);
    out_arr(o, "groups");
    for (int i = 0; i < c->ngroups; i++)
        if (c->groups[i]->name)
            out_str(o, NULL, c->groups[i]->name);
    out_close(o);
    out_textf(o, "help <group> lists the commands of a group.");
    return 0;
}

static int cmd_json(out_t *o, int argc, char **argv) {
    bool on;
    if (argc < 2 || !parse_onoff(argv[1], &on)) {
        out_errorf(o, "usage: json on|off");
        return -1;
    }
    out_set_json(o, on);   // the answer to this command already comes in the new form
    out_bool(o, "json", on);
    return 0;
}

static int cmd_echo(out_t *o, int argc, char **argv) {
    bool on;
    if (argc < 2 || !parse_onoff(argv[1], &on)) {
        out_errorf(o, "usage: echo on|off");
        return -1;
    }
    s_cur->echo = on;
    out_bool(o, "echo", on);
    return 0;
}

static int cmd_hb(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_uint(o, "lines", s_cur->lines);
    return 0;
}

// ---------------------------------------------------------------- argument helpers

const char *arg_kv(int argc, char **argv, const char *key) {
    size_t k = strlen(key);
    for (int i = 1; i < argc; i++)
        if (!strncmp(argv[i], key, k) && argv[i][k] == '=')
            return argv[i] + k + 1;
    return NULL;
}

bool parse_long(const char *s, long *v) {
    if (!s || !*s)
        return false;
    char *end;
    long x = strtol(s, &end, 0);
    if (*end)
        return false;
    *v = x;
    return true;
}

bool parse_double(const char *s, double *v) {
    if (!s || !*s)
        return false;
    char *end;
    double x = strtod(s, &end);
    if (*end || !isfinite(x))
        return false;
    *v = x;
    return true;
}

bool parse_freq(const char *s, double *hz) {
    if (!s || !*s)
        return false;
    char *end;
    double x = strtod(s, &end);
    if (end == s || !isfinite(x))
        return false;
    double mult = 1.0;
    if (*end == 'k' || *end == 'K')
        mult = 1e3, end++;
    else if (*end == 'M' || *end == 'm')
        mult = 1e6, end++;
    if (*end == 'H' && end[1] == 'z')
        end += 2;
    else if (*end == 'h' && end[1] == 'z')
        end += 2;
    if (*end)
        return false;
    *hz = x * mult;
    return true;
}

bool parse_onoff(const char *s, bool *v) {
    if (!s)
        return false;
    if (!strcmp(s, "on") || !strcmp(s, "1") || !strcmp(s, "yes") || !strcmp(s, "true")) {
        *v = true;
        return true;
    }
    if (!strcmp(s, "off") || !strcmp(s, "0") || !strcmp(s, "no") || !strcmp(s, "false")) {
        *v = false;
        return true;
    }
    return false;
}

bool arg_long(int argc, char **argv, const char *key, long *v) {
    return parse_long(arg_kv(argc, argv, key), v);
}

bool arg_double(int argc, char **argv, const char *key, double *v) {
    return parse_double(arg_kv(argc, argv, key), v);
}

bool arg_flag(int argc, char **argv, const char *word) {
    for (int i = 1; i < argc; i++)
        if (!strcmp(argv[i], word))
            return true;
    return false;
}
