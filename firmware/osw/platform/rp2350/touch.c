// SPDX-License-Identifier: MIT
#include "touch.h"

#include <stdlib.h>
#include <string.h>

#include "hardware/i2c.h"
#include "pico/stdlib.h"

#include "app.h"
#include "board.h"
#include "hal.h"
#include "touchcal.h"

#define F_SPI_SS0 0x01   // SC18IS606 function: an SPI transfer with SS0 low, the bytes follow; read the answer after
#define F_CONFIG 0xF0    // configure its SPI
#define F_GPIO_WRITE 0xF4    // the levels of the pins that are GPIO: bit 0 SS0, 1 SS1, 2 SS2
#define F_GPIO_ENABLE 0xF6   // which pins are GPIO (1) instead of chip selects; a new GPIO is input only
#define F_GPIO_CONFIG 0xF7   // two bits a pin: 01 push-pull, 11 open drain, 00 and 10 input only
#define GPIO_T_CS 0x01       // SS0/GPIO0: the touch controller's chip select through R1031
#define GPIO_LCD_RST 0x02    // SS1/GPIO1: the display's reset through R1032
#define GPIO0_PUSH_PULL 0x01
#define GPIO1_OPEN_DRAIN 0x0C
#define SPI_CFG 0x01     // MSB first, mode 0, 455 kHz
#define XPT_X 0xD1       // XPT2046: 12 bits, differential, the ADC stays on between conversions
#define XPT_Y 0x91
#define XPT_Y_END 0x90   // the last conversion: power down
#define XPT_Z1 0xB1
#define XPT_Z2_END 0xC0
#define Z_PRESS 300      // z1 + 4095 - z2 above this: pressed
#define I2C_US 3000u
#define W 480
#define H 320

#define K(num, den) ((int32_t)((int64_t)(num) * 65536 / (den)))
// Until the panel is calibrated: raw 250..3850 across both axes, raw X along the screen's x (a guess; the module's
// data sheet gives no orientation). touch cal sets the real one.
static const int32_t k_default[6] = {K(W, 3600), 0, -250 * K(W, 3600), 0, K(H, 3600), -250 * K(H, 3600)};

static struct {
    bool present;
    bool on;         // the module has its supply (touch_power)
    uint32_t polls, errors;
    int rx, ry, z;   // the last raw reading
    bool pressed;
    int x, y;        // on the screen
    int32_t sx, sy;  // the raw readings of the press that runs or ran last, summed, for the calibration
    int sn;
    struct {
        int x, y;
        bool down, active;
    } inj;
} T;

// One SPI transfer through the bridge: n bytes out, the n bytes that came back in.
static bool xfer(const uint8_t *out, uint8_t *in, int n) {
    uint8_t b[1 + 24];
    if (n > 24)
        return false;
    b[0] = F_SPI_SS0;
    memcpy(b + 1, out, (size_t)n);
    if (i2c_write_timeout_us(i2c1, I2C_ADDR_SC18IS606, b, (size_t)n + 1, false, I2C_US) != n + 1)
        return false;
    busy_wait_us(18u * (uint32_t)n + 20u);   // 17.6 us a byte at 455 kHz; the bridge does not answer meanwhile
    for (int i = 0; i < 5; i++) {
        if (i2c_read_timeout_us(i2c1, I2C_ADDR_SC18IS606, in, (size_t)n, false, I2C_US) == n)
            return true;
        busy_wait_us(40);
    }
    return false;
}

static int val(const uint8_t *r, int k) {   // the 12 bits that follow the command byte r[k]
    return ((r[k + 1] << 8) | r[k + 2]) >> 3;
}

static int median3(int a, int b, int c) {
    if (a > b) {
        int t = a;
        a = b;
        b = t;
    }
    return c < a ? a : c > b ? b : c;
}

static void map(int rx, int ry, int *x, int *y) {
    int sx, sy;
    touchcal_map(g_app.cal.touch_valid ? g_app.cal.touch : k_default, rx, ry, &sx, &sy);
    *x = sx < 0 ? 0 : sx >= W ? W - 1 : sx;
    *y = sy < 0 ? 0 : sy >= H ? H - 1 : sy;
}

static void poll(void) {
    static const uint8_t qz[6] = {XPT_Z1, 0, 0, XPT_Z2_END, 0, 0};
    // the first X and Y after the switch-over settle: not used
    static const uint8_t qp[24] = {XPT_X, 0, 0, XPT_X, 0, 0, XPT_Y, 0, 0, XPT_Y, 0, 0,
                                   XPT_X, 0, 0, XPT_Y, 0, 0, XPT_X, 0, 0, XPT_Y_END, 0, 0};
    uint8_t r[24];
    bool was = T.pressed;
    T.polls++;
    T.pressed = false;
    if (!xfer(qz, r, 6)) {
        T.errors++;
        return;
    }
    int z1 = val(r, 0), z2 = val(r, 3);
    T.z = z1 + 4095 - z2;
    if (z1 < 16 || T.z < Z_PRESS)
        return;
    if (!xfer(qp, r, 24)) {
        T.errors++;
        return;
    }
    T.rx = median3(val(r, 3), val(r, 12), val(r, 18));
    T.ry = median3(val(r, 9), val(r, 15), val(r, 21));
    map(T.rx, T.ry, &T.x, &T.y);
    T.pressed = true;
    if (!was)   // a new press: its own mean
        T.sx = T.sy = T.sn = 0;
    if (T.sn < 1024) {   // the first 34 s of it
        T.sx += T.rx;
        T.sy += T.ry;
        T.sn++;
    }
}

bool touch_raw_last(int *rx, int *ry) {
    if (T.sn == 0)
        return false;
    *rx = (int)(T.sx / T.sn);
    *ry = (int)(T.sy / T.sn);
    return true;
}

static void read_cb(lv_indev_t *i, lv_indev_data_t *d) {
    (void)i;
    if (T.inj.active) {   // the console's touch
        d->point.x = T.inj.x;
        d->point.y = T.inj.y;
        d->state = T.inj.down ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
        if (!T.inj.down)
            T.inj.active = false;   // the release is read once
        return;
    }
    if (T.present && T.on)
        poll();
    d->point.x = T.x;
    d->point.y = T.y;
    d->state = T.pressed ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

void touch_inject(int x, int y, bool down) {
    if (down) {
        T.sn = 0;   // the panel has no raw reading of this touch: none for the calibration
        T.inj.x = x;
        T.inj.y = y;
        T.inj.down = T.inj.active = true;
    } else if (T.inj.active) {
        T.inj.down = false;
    }
}

// ---------------------------------------------------------------- console
static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: %s", u);
    return -1;
}

static void out_touch(out_t *o) {
    out_bool(o, "present", T.present);
    out_bool(o, "on", T.on);     // off: the module waits for the 13.8 V
    out_uint(o, "polls", T.polls);
    out_uint(o, "errors", T.errors);
    out_bool(o, "pressed", T.pressed);
    out_int(o, "raw_x", T.rx);   // the last touch, raw 0..4095
    out_int(o, "raw_y", T.ry);
    out_int(o, "z", T.z);        // pressure: pressed above 300
    out_int(o, "x", T.x);        // on the screen
    out_int(o, "y", T.y);
    out_bool(o, "calibrated", g_app.cal.touch_valid != 0);
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_touch(o);
    return 0;
}

// From the raw values at the screen's edges: x0 at the left, x1 at the right, y0 at the top, y1 at the bottom; with
// swap the screen's x follows raw Y (x0 and x1 are raw Y readings) and its y raw X.
static int c_cal(out_t *o, int argc, char **argv) {
    long x0, x1, y0, y1;
    if (!arg_long(argc, argv, "x0", &x0) || !arg_long(argc, argv, "x1", &x1) || !arg_long(argc, argv, "y0", &y0) ||
        !arg_long(argc, argv, "y1", &y1) || labs(x1 - x0) < 500 || labs(y1 - y0) < 500)
        return usage(o, "touch cal x0=<raw> x1=<raw> y0=<raw> y1=<raw> [swap]   raw at the left, right, top and "
                        "bottom edge (touch status shows raw_x and raw_y)");
    bool swap = arg_flag(argc, argv, "swap");
    int32_t *t = g_app.cal.touch;
    int32_t kx = K(W - 1, x1 - x0), ky = K(H - 1, y1 - y0);
    t[0] = swap ? 0 : kx;
    t[1] = swap ? kx : 0;
    t[2] = (int32_t)(-(int64_t)x0 * kx);
    t[3] = swap ? ky : 0;
    t[4] = swap ? 0 : ky;
    t[5] = (int32_t)(-(int64_t)y0 * ky);
    g_app.cal.touch_valid = 1;
    out_touch(o);
    out_str(o, "save", "cal save keeps it");
    return 0;
}

static const cons_cmd k_touch[] = {
    {"status", "", "raw values, pressure, the point on the screen", c_status},
    {"cal", "x0= x1= y0= y1= [swap]", "calibrate from the raw values at the edges", c_cal},
};
static const cons_group g_touch = {"touch", "the touch panel (XPT2046 behind the SC18IS606)", k_touch,
                                   (int)(sizeof k_touch / sizeof k_touch[0])};

// ---------------------------------------------------------------- set-up
static bool fn2(uint8_t f, uint8_t v) {   // a function of the bridge with one byte
    uint8_t b[2] = {f, v};
    for (int i = 0; i < 3; i++) {   // it does not answer until it has done the one before
        if (i2c_write_timeout_us(i2c1, I2C_ADDR_SC18IS606, b, 2, false, I2C_US) == 2)
            return true;
        busy_wait_us(50);
    }
    return false;
}

bool touch_lcd_reset(void) {
#ifdef OSW_BENCH
    return false;   // no bridge on the bench, and no display
#endif
    // GPIO1 a GPIO (input only at first, R1022 holds RESET high), its latch low, then open drain: RESET low. SS0 stays
    // the touch's chip select. Open drain, so that GPIO1 never feeds the module while +3V3F is off.
    if (!fn2(F_GPIO_ENABLE, GPIO_LCD_RST) || !fn2(F_GPIO_WRITE, 0) || !fn2(F_GPIO_CONFIG, GPIO1_OPEN_DRAIN))
        return false;
    hal_delay_ms(10);   // C1021 falls below 1 V within 1.3 ms through R1032; the controller needs 10 us
    if (!fn2(F_GPIO_WRITE, GPIO_LCD_RST))   // let go: R1022 charges C1021 (10 ms)
        return false;
    hal_delay_ms(130);  // 2.3 V after 11 ms, then 120 ms before the controller takes commands
    return true;
}

// U1003 lives on the Pico's 3.3 V and drives T_CS and the display's reset high from its own reset on, into a module
// that has no supply yet: both low then. touch_lcd_reset makes SS0 the chip select again (lcd_power calls it).
void touch_power(bool on) {
    T.on = on;
    T.pressed = false;
#ifndef OSW_BENCH
    if (!on && T.present && fn2(F_GPIO_ENABLE, GPIO_T_CS | GPIO_LCD_RST) && fn2(F_GPIO_WRITE, 0))
        fn2(F_GPIO_CONFIG, GPIO0_PUSH_PULL | GPIO1_OPEN_DRAIN);
#endif
}

bool touch_init(void) {
    static const uint8_t cfg[2] = {F_CONFIG, SPI_CFG};
#ifdef OSW_BENCH
    (void)cfg;
    T.present = false;   // the bench: the console's touch only (gui tap)
#else
    T.present = i2c_write_timeout_us(i2c1, I2C_ADDR_SC18IS606, cfg, 2, false, I2C_US) == 2;
#endif
    lv_indev_t *in = lv_indev_create();   // also without the bridge: gui tap from the console still works
    lv_indev_set_type(in, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(in, read_cb);
    cons_add(&g_app.con, &g_touch);
    return T.present;
}
