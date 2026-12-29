// osw_sim: the firmware's console on the PC, with simulated devices. Reads commands from stdin, writes the
// answers to stdout; CAT answers go to stdout as well, prefixed "cat: ". Options:
//   --board 5w|25w   which board it is (the 25 W board without it)
//   --bench          only the Si5351, as on the bench Pico 2
//   --quiet          no prompt and no echo (for programs such as tools/osw.py --sim)
//   --gui            the display as well: gui commands, screenshots with gui shot
//   --utc <s>        the clock at the start, Unix seconds (the PC's without it): the same every time
// The board's receiver hears the invented band of simband.c. An empty line lets 20 ms pass, as every line does.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "app.h"
#include "sim.h"
#include "simrx.h"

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
    bool bench = false, quiet = false, gui = false;
    osw_board_id board = BOARD_25W;
    long long utc = (long long)time(NULL);
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--bench"))
            bench = true;
        else if (!strcmp(argv[i], "--quiet"))
            quiet = true;
        else if (!strcmp(argv[i], "--gui"))
            gui = true;
        else if (!strcmp(argv[i], "--utc") && i + 1 < argc)
            utc = strtoll(argv[++i], NULL, 10);
        else if (!strcmp(argv[i], "--board") && i + 1 < argc && board_by_key(argv[i + 1]))
            board = board_by_key(argv[++i]);
        else {
            fprintf(stderr, "usage: %s [--board 5w|25w] [--bench] [--quiet] [--gui] [--utc <s>]\n", argv[0]);
            return 2;
        }
    }
    sim_erase_flash();
    sim_reset(!bench);
    sim_set_board(board);
    sim_set_sinks(con_out, cat_out);
    app_init(bench);
    app_set_utc_ms((int64_t)utc * 1000);
    if (!bench || gui)   // the bench has no codec
        simrx_start(gui);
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
