// osw_sim: the firmware's console on the PC, with simulated devices. Reads commands from stdin, writes the
// answers to stdout; CAT answers go to stdout as well, prefixed "cat: ". Options:
//   --bench   only the Si5351, as on the bench Pico 2
//   --quiet   no prompt and no echo (for programs such as tools/osw.py --sim)
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "app.h"
#include "sim.h"

static void con_out(const char *s, size_t n) {
    fwrite(s, 1, n, stdout);
    fflush(stdout);
}

static void cat_out(const char *s, size_t n) {
    fputs("cat: ", stdout);
    fwrite(s, 1, n, stdout);
    fputc('\n', stdout);
    fflush(stdout);
}

int main(int argc, char **argv) {
    bool bench = false, quiet = false;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--bench"))
            bench = true;
        else if (!strcmp(argv[i], "--quiet"))
            quiet = true;
    }
    sim_erase_flash();
    sim_reset(!bench);
    sim_set_sinks(con_out, cat_out);
    app_init(bench);
    sim_run(20);
    g_app.con.echo = false;   // the terminal echoes already
    if (!quiet)
        cons_prompt(&g_app.con);
    char line[512];
    while (fgets(line, sizeof line, stdin)) {
        if (!strncmp(line, "cat:", 4)) {   // "cat: FA;" sends to the CAT port
            app_cat_input(line + 4, strlen(line + 4));
        } else {
            if (quiet) {
                size_t n = strcspn(line, "\r\n");
                line[n] = '\0';
                cons_exec(&g_app.con, line);
            } else {
                app_con_input(line, strlen(line));
            }
        }
        sim_run(20);
    }
    return 0;
}
