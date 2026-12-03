// OpenShortWave Si5351 quick test: does the Si5351 follow fast frequency updates
// the way the polar transmitter needs it?
//
// Text commands over USB (one per line, "key=value" arguments). Every command
// ends with "OK" or "ERR <reason>". Results are JSON lines; captures follow as
// "BIN <bytes> <crc32>" and the raw bytes. The PC tool tools/osw_quicktest.py
// runs the whole test and writes a report; a serial terminal works for single
// commands. See README.md.
// SPDX-License-Identifier: MIT
#include <stdio.h>
#include <string.h>

#include "cmdcfg.h"
#include "hw.h"
#include "i2c_wave.h"
#include "pico/stdlib.h"
#include "sched.h"
#include "si5351_regs.h"
#include "util.h"

#ifndef FW_VERSION
#define FW_VERSION "0.0.0-dev"   // set by CMakeLists.txt (OSW_FW_VERSION)
#endif
#define CAP_WORDS (92u * 1024u)   // 368 KiB: 10.0 ms of SCL + CLK0, or 20.1 ms of CLK0 alone
#define WAVE_WORDS (10u * 1024u)  // 40 KiB of I2C waveform (one loop)
#define MAX_UP 512

static uint32_t cap_buf[CAP_WORDS];
static uint32_t wave_buf[WAVE_WORDS];
static sched_update ups[MAX_UP];
static si_plan plan;
static bool plan_ok, running;
static int drive = 3, load = 3;
static uint32_t cap_last_words;

static void ok(void) {
    printf("OK\n");
}

static void fail(const char *m) {
    printf("ERR %s\n", m);
}

static void send_bin(const void *buf, uint32_t nbytes) {
    printf("BIN %lu %08lx\n", (unsigned long)nbytes, (unsigned long)crc32_update(0, buf, nbytes));
    stdio_flush();
    const char *p = (const char *)buf;
    while (nbytes) {
        int k = nbytes > 2048 ? 2048 : (int)nbytes;
        stdio_put_string(p, k, false, false);
        p += k;
        nbytes -= (uint32_t)k;
    }
    stdio_flush();
    printf("\n");
}

static int write_update_regs(uint32_t b) {
    uint8_t r[8];
    si_update_regs(&plan, b, r);
    return hw_i2c_write(SI5351_ADDR, si_update_base(&plan), r, 8);
}

static void stop_running(void) {
    if (running) {
        hw_wave_stop(100);
        running = false;
        hw_led(plan_ok);
    }
}

// ------------------------------------------------------------------ commands

static void cmd_info(void) {
    printf("{\"type\":\"info\",\"fw\":\"osw-si5351-quicktest\",\"version\":\"%s\",\"sys_hz\":%lu,"
           "\"pins\":{\"sda\":%d,\"scl\":%d,\"clk0\":%d},\"cap_words\":%lu,\"wave_words\":%lu,"
           "\"max_updates\":%d}\n",
           FW_VERSION, (unsigned long)hw_sys_hz(), PIN_SDA, PIN_SCL, PIN_CLK,
           (unsigned long)CAP_WORDS, (unsigned long)WAVE_WORDS, MAX_UP);
    ok();
}

static void cmd_scan(void) {
    printf("{\"type\":\"scan\",\"found\":[");
    int n = 0;
    for (int a = 0x08; a < 0x78; a++)
        if (hw_i2c_probe((uint8_t)a))
            printf(n++ ? ",%d" : "%d", a);
    printf("]}\n");
    ok();
}

static void cmd_status(void) {
    uint8_t s;
    if (hw_i2c_read(SI5351_ADDR, 0, &s, 1)) {
        fail("no answer from the Si5351 at 0x60");
        return;
    }
    printf("{\"type\":\"status\",\"reg0\":%u,\"sys_init\":%d,\"lol_a\":%d,\"lol_b\":%d,\"revid\":%d}\n",
           s, (s >> 7) & 1, (s >> 5) & 1, (s >> 6) & 1, s & 3);
    ok();
}

static void cmd_init(const char *line) {
    stop_running();
    char tv[8] = "pll";
    kv_str(line, "target", tv, sizeof tv);
    double xtal = kv_double(line, "xtal", 25e6), f0 = kv_double(line, "f", 14.2e6);
    drive = (int)kv_long(line, "drive", 3);
    load = (int)kv_long(line, "load", 3);
    plan_ok = false;
    hw_led(false);
    if (si_plan_make(&plan, strcmp(tv, "ms") ? SI_TARGET_PLL : SI_TARGET_MS, xtal, f0)) {
        fail("no frequency plan for this crystal and frequency");
        return;
    }
    uint8_t pairs[64][2];
    int n = si_init_sequence(&plan, drive, load, pairs, 64);
    for (int i = 0; i < n; i++)
        if (hw_i2c_write(SI5351_ADDR, pairs[i][0], &pairs[i][1], 1)) {
            fail("Si5351 does not answer: check SDA GP2, SCL GP3, 3V3, GND and the pull-ups");
            return;
        }
    sleep_ms(10);
    uint8_t s = 0xFF;
    hw_i2c_read(SI5351_ADDR, 0, &s, 1);
    plan_ok = true;
    hw_led(true);
    cmd_print_plan(&plan);
    printf("{\"type\":\"status\",\"reg0\":%u,\"sys_init\":%d,\"lol_a\":%d}\n", s, (s >> 7) & 1,
           (s >> 5) & 1);
    ok();
}

static uint32_t count_rising(const uint32_t *w, uint32_t nwords) {
    uint32_t cnt = 0, prev = 0;
    for (uint32_t i = 0; i < nwords; i++) {
        uint32_t x = w[i];
        cnt += (uint32_t)__builtin_popcount(x & ~((x << 1) | prev));
        prev = x >> 31;
    }
    return cnt;
}

static void cmd_freq(const char *line) {
    stop_running();
    double ms = kv_double(line, "ms", 10.0);
    uint32_t words = (uint32_t)(ms * 1e-3 * hw_sys_hz() / 32.0);
    if (words < 64 || words > CAP_WORDS) {
        fail("ms out of range");
        return;
    }
    hw_run_t r = {.cap = cap_buf, .cap_words = words, .cap_bits = 1, .cap_clkdiv = 1};
    hw_run_start(&r);
    if (hw_capture_wait(1000)) {
        fail("capture timed out");
        return;
    }
    uint32_t edges = count_rising(cap_buf, words);
    double t = words * 32.0 / hw_sys_hz();
    printf("{\"type\":\"freq\",\"edges\":%lu,\"window_s\":%.9g,\"f_meas\":%.6f}\n",
           (unsigned long)edges, t, edges / t);
    cap_last_words = words;
    ok();
}

static uint32_t rng_state = 0x12345678u;
static uint32_t rng(void) {
    rng_state ^= rng_state << 13;
    rng_state ^= rng_state >> 17;
    rng_state ^= rng_state << 5;
    return rng_state;
}

// Fast writes through the PIO waveform at a given clock, each checked by reading back.
static void cmd_i2ctest(const char *line) {
    stop_running();
    if (!plan_ok) {
        fail("run init first");
        return;
    }
    double speed = kv_double(line, "speed", 1e6);
    int n = (int)kv_long(line, "n", 100);
    const uint8_t base = si_update_base(&plan);
    int first = (int)kv_long(line, "first", base + 4);
    int k = first - base;
    if (k < 0 || k > 7 || n < 1 || n > 10000) {
        fail("bad first or n");
        return;
    }
    uint32_t clkdiv = cmd_clkdiv(hw_sys_hz(), speed);
    uint8_t ref[8];
    if (hw_i2c_read(SI5351_ADDR, base, ref, 8)) {
        fail("read-back failed before the test");
        return;
    }
    rng_state ^= time_us_32();
    int errors = 0, nak = 0, skipped = 0, first_err = -1;
    for (int i = 0; i < n; i++) {
        uint32_t b = plan.b0 + (rng() % 4001u) - 2000u;
        uint8_t r[8], rb[8], msg[10];
        si_update_regs(&plan, b, r);
        if (k && memcmp(r, ref, (size_t)k)) {   // would need a lower first register
            skipped++;
            continue;
        }
        wave_t w;
        wave_init(&w, wave_buf, WAVE_WORDS);
        msg[0] = SI5351_ADDR << 1;
        msg[1] = (uint8_t)first;
        memcpy(msg + 2, r + k, (size_t)(8 - k));
        wave_idle_until(&w, 8);
        wave_xfer(&w, msg, 2 + 8 - k);
        wave_finish(&w, 2);
        hw_run_t rr = {.wave = wave_buf, .wave_words = wave_words(&w), .wave_clkdiv = clkdiv};
        hw_run_start(&rr);
        hw_wave_stop(50);
        if (hw_i2c_read(SI5351_ADDR, (uint8_t)first, rb, 8 - k)) {
            nak++;
            hw_bus_recover();
            if (first_err < 0)
                first_err = i;
            continue;
        }
        if (memcmp(rb, r + k, (size_t)(8 - k))) {
            errors++;
            if (first_err < 0)
                first_err = i;
        }
    }
    write_update_regs(plan.b0);
    printf("{\"type\":\"i2ctest\",\"speed\":%.10g,\"clkdiv\":%lu,\"n\":%d,\"bytes\":%d,"
           "\"errors\":%d,\"readback_fail\":%d,\"skipped\":%d,\"first_error\":%d}\n",
           hw_sys_hz() / (5.0 * clkdiv), (unsigned long)clkdiv, n - skipped, 8 - k, errors, nak,
           skipped, first_err);
    ok();
}

static int prepare(const char *line, sched_cfg *c, sched_info *in, uint32_t *clkdiv) {
    char err[160];
    if (!plan_ok) {
        fail("run init first");
        return -1;
    }
    if (cmd_parse_sched(line, hw_sys_hz(), c, clkdiv, err, sizeof err) ||
        sched_build(c, &plan, ups, MAX_UP, in, err, sizeof err)) {
        fail(err);
        return -1;
    }
    if ((uint64_t)in->loop_periods * in->period_steps > (uint64_t)WAVE_WORDS * 16u) {
        fail("waveform too long for the buffer: lower the period or raise the I2C clock");
        return -1;
    }
    wave_t w;
    wave_init(&w, wave_buf, WAVE_WORDS);
    if (sched_wave(ups, in, &w)) {
        fail("waveform does not fit");
        return -1;
    }
    return 0;
}

static void start_loop(const sched_info *in, uint32_t clkdiv, uint32_t *cap, uint32_t cap_words,
                       uint32_t skip_words, int bits, uint32_t capdiv) {
    hw_i2c_write(SI5351_ADDR, si_update_base(&plan), in->init_regs, 8);
    hw_run_t r = {.wave = wave_buf,
                  .wave_words = (uint32_t)in->loop_periods * in->period_steps / 16u,
                  .wave_clkdiv = clkdiv,
                  .loop = true,
                  .cap = cap,
                  .cap_words = cap_words,
                  .cap_skip_words = skip_words,
                  .cap_bits = bits,
                  .cap_clkdiv = capdiv};
    hw_run_start(&r);
}

// Run a pattern in a loop and capture one period of it after `skip` loops.
static void cmd_capture(const char *line, const char *dflt_pattern) {
    stop_running();
    char l2[340];
    sched_cfg c;
    sched_info in;
    uint32_t clkdiv;
    // kv_str takes the first match: the user's arguments first, the default pattern last
    snprintf(l2, sizeof l2, "%s pattern=%s", line, dflt_pattern);
    if (prepare(l2, &c, &in, &clkdiv))
        return;
    int bits = (int)kv_long(line, "bits", c.pattern == PAT_STEPS ? 2 : 1);
    uint32_t capdiv = (uint32_t)kv_long(line, "capdiv", 1);
    int skip = (int)kv_long(line, "skip", 1);
    if ((bits != 1 && bits != 2) || capdiv < 1 || skip < 0 || skip > 100) {
        fail("bits must be 1 or 2, capdiv >= 1, skip 0..100");
        return;
    }
    uint64_t period_cycles = (uint64_t)in.period_steps * clkdiv;
    uint64_t per_word = (uint64_t)(32 / bits) * capdiv;
    if (period_cycles % per_word) {
        fail("period is not a whole number of capture words");
        return;
    }
    uint64_t words = period_cycles / per_word;
    uint64_t skip_words = (uint64_t)skip * in.loop_periods * period_cycles / per_word;
    if (words > CAP_WORDS) {
        fail("capture too long: use bits=1 or capdiv=2");
        return;
    }
    start_loop(&in, clkdiv, cap_buf, (uint32_t)words, (uint32_t)skip_words, bits, capdiv);
    uint32_t ms = (uint32_t)((skip_words + words) * per_word * 1000u / hw_sys_hz()) + 200u;
    int rc = hw_capture_wait(ms);
    hw_wave_stop(200);
    write_update_regs(plan.b0);
    if (rc) {
        fail("capture timed out");
        return;
    }
    cap_last_words = (uint32_t)words;
    char extra[200];
    snprintf(extra, sizeof extra,
             "\"capture\":{\"bits\":%d,\"capdiv\":%lu,\"words\":%lu,\"skip_words\":%lu,"
             "\"skip_cycles\":%llu}",
             bits, (unsigned long)capdiv, (unsigned long)words, (unsigned long)skip_words,
             (unsigned long long)(skip_words * per_word));
    cmd_print_sched(&c, &plan, ups, &in, clkdiv, hw_sys_hz(), extra);
    send_bin(cap_buf, (uint32_t)words * 4u);
    ok();
}

static void cmd_sched(const char *line) {
    sched_cfg c;
    sched_info in;
    uint32_t clkdiv;
    if (prepare(line, &c, &in, &clkdiv))
        return;
    cmd_print_sched(&c, &plan, ups, &in, clkdiv, hw_sys_hz(), NULL);
    ok();
}

static void cmd_run(const char *line) {
    stop_running();
    sched_cfg c;
    sched_info in;
    uint32_t clkdiv;
    if (prepare(line, &c, &in, &clkdiv))
        return;
    start_loop(&in, clkdiv, NULL, 0, 0, 1, 1);
    running = true;
    printf("{\"type\":\"run\",\"n\":%d,\"max_dev_hz\":%.1f,\"loop_ms\":%.3f}\n", in.n, in.max_dev_hz,
           in.loop_periods * c.period_s * 1e3);
    ok();
}

static void cmd_carrier(void) {
    stop_running();
    if (!plan_ok) {
        fail("run init first");
        return;
    }
    if (write_update_regs(plan.b0)) {
        fail("write failed");
        return;
    }
    ok();
}

static void cmd_reg(const char *line) {
    int r = (int)kv_long(line, "r", 0), n = (int)kv_long(line, "n", 1);
    uint8_t v[16];
    if (r < 0 || r > 255 || n < 1 || n > 16 || hw_i2c_read(SI5351_ADDR, (uint8_t)r, v, n)) {
        fail("read failed");
        return;
    }
    printf("{\"type\":\"reg\",\"r\":%d,\"values\":[", r);
    for (int i = 0; i < n; i++)
        printf(i ? ",%u" : "%u", v[i]);
    printf("]}\n");
    ok();
}

static void cmd_regw(const char *line) {
    long r = kv_long(line, "r", -1), v = kv_long(line, "v", -1);
    uint8_t b = (uint8_t)v;
    if (r < 0 || r > 255 || v < 0 || v > 255 || hw_i2c_write(SI5351_ADDR, (uint8_t)r, &b, 1)) {
        fail("write failed");
        return;
    }
    ok();
}

static void cmd_help(void) {
    printf("# info | scan | status | init xtal=25000000 f=14200000 target=pll|ms drive=3 load=3\n"
           "# freq ms=10 | i2ctest speed=1000000 n=100 first=30\n"
           "# sched|stream|run pattern=twotone|fm|steps rate=16000 timing=uniform|nullsync\n"
           "#   speed=1000000 write=auto|fixed first=30 toff_us=0 f1=700 f2=1900 fm=1000\n"
           "#   beta=2.405 df=1000 n=16 period_ms=10 [stream: bits=1|2 capdiv=1 skip=1]\n"
           "# steps df=1000 n=16 ... (stream with the steps pattern, SCL and CLK0)\n"
           "# stop | carrier | dump | reg r=0 n=1 | regw r=3 v=254\n");
    ok();
}

static void handle(char *line) {
    char cmd[16];
    int i = 0;
    while (*line == ' ')
        line++;
    while (line[i] && line[i] != ' ' && i < 15) {
        cmd[i] = line[i];
        i++;
    }
    cmd[i] = 0;
    const char *args = line + i;
    if (!cmd[0])
        return;
    if (!strcmp(cmd, "info"))
        cmd_info();
    else if (!strcmp(cmd, "scan"))
        cmd_scan();
    else if (!strcmp(cmd, "status"))
        cmd_status();
    else if (!strcmp(cmd, "init"))
        cmd_init(args);
    else if (!strcmp(cmd, "freq"))
        cmd_freq(args);
    else if (!strcmp(cmd, "i2ctest"))
        cmd_i2ctest(args);
    else if (!strcmp(cmd, "sched"))
        cmd_sched(args);
    else if (!strcmp(cmd, "stream"))
        cmd_capture(args, "twotone");
    else if (!strcmp(cmd, "steps"))
        cmd_capture(args, "steps");
    else if (!strcmp(cmd, "run"))
        cmd_run(args);
    else if (!strcmp(cmd, "stop")) {
        stop_running();
        ok();
    } else if (!strcmp(cmd, "carrier"))
        cmd_carrier();
    else if (!strcmp(cmd, "dump")) {
        send_bin(cap_buf, cap_last_words * 4u);
        ok();
    } else if (!strcmp(cmd, "reg"))
        cmd_reg(args);
    else if (!strcmp(cmd, "regw"))
        cmd_regw(args);
    else if (!strcmp(cmd, "help"))
        cmd_help();
    else
        fail("unknown command (try help)");
}

int main(void) {
    stdio_init_all();
    hw_init();
    char line[300];
    int n = 0;
    absolute_time_t banner = make_timeout_time_ms(1500);
    bool shown = false;
    for (;;) {
        if (!shown && absolute_time_diff_us(get_absolute_time(), banner) < 0) {
            printf("# OpenShortWave Si5351 quick test %s - type help\n", FW_VERSION);
            shown = true;
        }
        int ch = getchar_timeout_us(1000);
        if (ch == PICO_ERROR_TIMEOUT)
            continue;
        if (ch == '\r' || ch == '\n') {
            line[n] = 0;
            if (n)
                handle(line);
            n = 0;
        } else if (n < (int)sizeof line - 1) {
            line[n++] = (char)ch;
        }
    }
}
