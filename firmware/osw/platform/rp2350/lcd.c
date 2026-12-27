// SPDX-License-Identifier: MIT
#include "lcd.h"

#include <string.h>

#include "hardware/dma.h"
#include "hardware/gpio.h"
#include "hardware/pwm.h"
#include "hardware/spi.h"
#include "pico/stdlib.h"

#include "app.h"
#include "board.h"
#include "hal.h"
#include "platform.h"
#include "touch.h"

#define LCD_SPI spi0
#define LCD_HZ 37500000u   // clk_peri 150 MHz / 4; lcd clock lowers it (the data sheet's limit is 15 MHz)
#define BAND_ROWS 20
#define BL_TOP 5999u       // 150 MHz / 6000 = 25 kHz

static uint16_t g_band[2][480 * BAND_ROWS];   // LVGL draws into one while DMA sends the other

static struct {
    bool ready;   // SPI and DMA set up
    bool on;      // the module has its supply and its pins are connected: without it nothing is sent
    lv_display_t *disp;
    uint dma;
    uint32_t hz;
    uint32_t flushes;
    int light;
    uint16_t win[4];        // the window LVGL's driver set for the next band: x0, x1, y0, y1 (CASET, RASET)
    lcd_band_fn capture;    // a screenshot: each band goes here as well
} L;

void lcd_idle(void) {
    if (!L.ready)
        return;
    while (dma_channel_is_busy(L.dma))
        plat_idle();
    while (spi_is_busy(LCD_SPI))
        tight_loop_contents();
    while (spi_is_readable(LCD_SPI))   // what came back on the missing MISO
        (void)spi_get_hw(LCD_SPI)->dr;
    spi_get_hw(LCD_SPI)->icr = SPI_SSPICR_RORIC_BITS;
}

static void command(const uint8_t *cmd, size_t n) {
    spi_set_format(LCD_SPI, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    gpio_put(GP_LCD_DC, 0);
    spi_write_blocking(LCD_SPI, cmd, n);
    gpio_put(GP_LCD_DC, 1);
}

static void send_cmd(lv_display_t *d, const uint8_t *cmd, size_t cmd_size, const uint8_t *param, size_t param_size) {
    (void)d;
    if (L.on) {
        lcd_idle();
        command(cmd, cmd_size);
        if (param_size)
            spi_write_blocking(LCD_SPI, param, param_size);
    }
    if (cmd_size == 1 && param_size == 4 && (cmd[0] == 0x2A || cmd[0] == 0x2B)) {   // CASET, RASET
        int k = cmd[0] == 0x2A ? 0 : 2;
        L.win[k] = (uint16_t)(param[0] << 8 | param[1]);
        L.win[k + 1] = (uint16_t)(param[2] << 8 | param[3]);
    }
}

static void send_color(lv_display_t *d, const uint8_t *cmd, size_t cmd_size, uint8_t *px, size_t n) {
    (void)d;
    if (L.on) {
        lcd_idle();
        command(cmd, cmd_size);
        spi_set_format(LCD_SPI, 16, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);   // RGB565, the high byte first
        dma_channel_transfer_from_buffer_now(L.dma, px, dma_encode_transfer_count((uint)(n / 2)));
    }
    L.flushes++;
    if (L.capture)   // a screenshot: the band to the PC as well, while DMA sends it to the display (both only read it)
        L.capture(L.win[0], L.win[2], L.win[1], L.win[3], (const uint16_t *)(const void *)px);
}

void lcd_capture(lcd_band_fn fn) {
    L.capture = fn;
}

static void flush_wait(lv_display_t *d) {   // LVGL waits here for the band before it reuses it
    (void)d;
    lcd_idle();
}

void lcd_backlight(int percent) {
    percent = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    L.light = percent;
    uint slice = pwm_gpio_to_slice_num(GP_LCD_BL);
    pwm_set_chan_level(slice, pwm_gpio_to_channel(GP_LCD_BL), (uint16_t)((BL_TOP + 1u) * (uint32_t)percent / 100u));
}

uint32_t lcd_flushes(void) {
    return L.flushes;
}

// What lv_st7796_create sends after the generic start of LVGL's MIPI driver (its lv_st7796.c, MIT): for the start
// after each reset of the controller.
static const uint8_t k_st7796_init[] = {
    0xF0, 1, 0xC3, 0xF0, 1, 0x96, 0xB4, 1, 0x01, 0xB6, 3, 0x80, 0x22, 0x3B,
    0xE8, 8, 0x40, 0x8A, 0x00, 0x00, 0x29, 0x19, 0xA5, 0x33,
    0xC1, 1, 0x06, 0xC2, 1, 0xA7, 0xC5, 1, 0x18, LV_LCD_CMD_DELAY_MS, 12,
    0xE0, 14, 0xF0, 0x09, 0x0B, 0x06, 0x04, 0x15, 0x2F, 0x54, 0x42, 0x3C, 0x17, 0x14, 0x18, 0x1B,
    0xE1, 14, 0xE0, 0x09, 0x0B, 0x06, 0x04, 0x03, 0x2B, 0x43, 0x42, 0x3B, 0x16, 0x14, 0x17, 0x1B,
    LV_LCD_CMD_DELAY_MS, 12, 0xF0, 1, 0x3C, 0xF0, 1, 0x69, LV_LCD_CMD_DELAY_MS, LV_LCD_CMD_EOF};

static void send_flags(void);

// After its reset by touch_lcd_reset, and once more by command: for a board without R1032 (OSW v0.2) or a bridge that
// does not answer.
static void controller_start(void) {
    static const uint8_t swreset = 0x01, slpout = 0x11, noron = 0x13, colmod = 0x3A, rgb565 = 0x55, dispon = 0x29;
    send_cmd(L.disp, &swreset, 1, NULL, 0);
    hal_delay_ms(120);
    send_cmd(L.disp, &slpout, 1, NULL, 0);
    hal_delay_ms(120);
    send_cmd(L.disp, &noron, 1, NULL, 0);
    send_cmd(L.disp, &colmod, 1, &rgb565, 1);
    send_cmd(L.disp, &dispon, 1, NULL, 0);
    lv_lcd_generic_mipi_send_cmd_list(L.disp, k_st7796_init);
    send_flags();
    lv_obj_invalidate(lv_screen_active());
}

// The pins towards the module: the SPI, D/C and the backlight's gate, which R1024 holds at the module's +3V3F.
static void pins(bool on) {
#ifndef OSW_BENCH   // the bench: SPI0, its DMA and LVGL as on the board, but no pins (its Si5351 is on GP2 and GP3)
    static const uint8_t low[3] = {GP_LCD_SCK, GP_LCD_MOSI, GP_LCD_DC};
    for (int i = 0; i < 3; i++) {
        gpio_init(low[i]);   // an input at first, its latch low
        gpio_set_dir(low[i], GPIO_OUT);
    }
    gpio_init(GP_LCD_BL);
    gpio_disable_pulls(GP_LCD_BL);
    gpio_set_input_enabled(GP_LCD_BL, false);   // its input would leak up to 0.12 mA into R1024 (RP2350-E9)
    if (on) {
        gpio_put(GP_LCD_DC, 1);
        gpio_set_function(GP_LCD_SCK, GPIO_FUNC_SPI);
        gpio_set_function(GP_LCD_MOSI, GPIO_FUNC_SPI);
        gpio_set_function(GP_LCD_BL, GPIO_FUNC_PWM);
    }
#else
    (void)on;
#endif
}

void lcd_power(bool on) {
    lcd_idle();
    lcd_backlight(0);
    L.on = on;
    pins(on);
    if (!on)
        return;
    touch_lcd_reset();   // the controller in step, whatever a reset left it in (it has no CS)
    controller_start();
}

bool lcd_on(void) {
    return L.on;
}

// MADCTL (mirror, BGR, and the turn LVGL has) and the inversion. The MSP4021 as LCDwiki drives it: BGR, columns
// mirrored in portrait (MADCTL 0x48); landscape is that turned by 270 degrees (MADCTL 0x28), or by 90 (0xE8) for a
// picture turned by 180.
static void send_flags(void) {
    lv_lcd_generic_mipi_set_address_mode(L.disp, true, false, false, !(g_app.set.lcd & LCD_RGB));
    lv_st7796_set_invert(L.disp, (g_app.set.lcd & LCD_INVERT) != 0);
}

static void apply_flags(void) {   // the turn as well: LVGL lays out every screen anew and sends MADCTL again
    send_flags();
    lv_display_set_rotation(L.disp, (g_app.set.lcd & LCD_TURNED) ? LV_DISPLAY_ROTATION_90 : LV_DISPLAY_ROTATION_270);
}

// ---------------------------------------------------------------- console
static int usage(out_t *o, const char *u) {
    out_errorf(o, "usage: %s", u);
    return -1;
}

static void out_lcd(out_t *o) {
    out_bool(o, "on", L.on);   // off: the module waits for the 13.8 V
    out_uint(o, "spi_hz", L.hz);
    out_uint(o, "flushes", L.flushes);
    out_bool(o, "turned", (g_app.set.lcd & LCD_TURNED) != 0);
    out_bool(o, "rgb", (g_app.set.lcd & LCD_RGB) != 0);
    out_bool(o, "invert", (g_app.set.lcd & LCD_INVERT) != 0);
    out_int(o, "backlight", L.light);
}

static int c_status(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    out_lcd(o);
    return 0;
}

static int c_reset(out_t *o, int argc, char **argv) {
    (void)argc;
    (void)argv;
    if (!L.on || !touch_lcd_reset()) {
        out_errorf(o, L.on ? "the touch bridge U1003 does not answer: no reset" : "the display waits for the 13.8 V");
        return -1;
    }
    controller_start();
    out_str(o, "reset", "done, the picture follows");
    return 0;
}

static int set_flag(out_t *o, int argc, char **argv, uint8_t bit, const char *u) {
    bool v;
    if (argc < 2 || !parse_onoff(argv[1], &v))
        return usage(o, u);
    g_app.set.lcd = (uint8_t)(v ? g_app.set.lcd | bit : g_app.set.lcd & ~bit);
    apply_flags();
    lv_obj_invalidate(lv_screen_active());
    out_lcd(o);
    out_str(o, "save", "set save keeps it");
    return 0;
}

static int c_turn(out_t *o, int argc, char **argv) {
    return set_flag(o, argc, argv, LCD_TURNED, "lcd turn on|off   the picture turned by 180 degrees");
}

static int c_rgb(out_t *o, int argc, char **argv) {
    return set_flag(o, argc, argv, LCD_RGB, "lcd rgb on|off   red and blue swapped");
}

static int c_invert(out_t *o, int argc, char **argv) {
    return set_flag(o, argc, argv, LCD_INVERT, "lcd invert on|off   the colours inverted");
}

static int c_clock(out_t *o, int argc, char **argv) {
    double mhz;
    if (argc < 2 || !parse_double(argv[1], &mhz) || mhz < 1.0 || mhz > 75.0)
        return usage(o, "lcd clock <MHz>   the SPI clock, 1-75 (150 MHz divided by an even number)");
    lcd_idle();
    L.hz = spi_set_baudrate(LCD_SPI, (uint)(mhz * 1e6));
    lv_obj_invalidate(lv_screen_active());
    out_lcd(o);
    return 0;
}

static int c_light(out_t *o, int argc, char **argv) {
    long p;
    if (argc < 2 || !parse_long(argv[1], &p) || p < 0 || p > 100)
        return usage(o, "lcd light <0-100>   the backlight in percent (set backlight keeps it)");
    lcd_backlight((int)p);
    out_lcd(o);
    return 0;
}

static const cons_cmd k_lcd[] = {
    {"status", "", "SPI clock, bands sent, picture settings", c_status},
    {"turn", "on|off", "the picture turned by 180 degrees", c_turn},
    {"rgb", "on|off", "red and blue swapped", c_rgb},
    {"invert", "on|off", "the colours inverted", c_invert},
    {"clock", "<MHz>", "the SPI clock", c_clock},
    {"light", "<0-100>", "the backlight now", c_light},
    {"reset", "", "reset the controller (GPIO1 of U1003) and start it again", c_reset},
};
static const cons_group g_lcd = {"lcd", "the display controller ST7796S", k_lcd, (int)(sizeof k_lcd / sizeof k_lcd[0])};

// ---------------------------------------------------------------- set-up
lv_display_t *lcd_init(void) {
    // backlight off until the first picture is out
    uint slice = pwm_gpio_to_slice_num(GP_LCD_BL);
    pwm_set_wrap(slice, BL_TOP);
    pwm_set_output_polarity(slice, pwm_gpio_to_channel(GP_LCD_BL) == PWM_CHAN_A,
                            pwm_gpio_to_channel(GP_LCD_BL) == PWM_CHAN_B);   // low = on
    pwm_set_chan_level(slice, pwm_gpio_to_channel(GP_LCD_BL), 0);
    pwm_set_enabled(slice, true);

    L.hz = spi_init(LCD_SPI, LCD_HZ);
    spi_set_format(LCD_SPI, 8, SPI_CPOL_0, SPI_CPHA_0, SPI_MSB_FIRST);
    pins(false);

    L.dma = (uint)dma_claim_unused_channel(true);
    dma_channel_config_t c = dma_channel_get_default_config(L.dma);
    channel_config_set_transfer_data_size(&c, DMA_SIZE_16);
    channel_config_set_read_increment(&c, true);
    channel_config_set_write_increment(&c, false);
    channel_config_set_dreq(&c, spi_get_dreq(LCD_SPI, true));
    dma_channel_configure(L.dma, &c, &spi_get_hw(LCD_SPI)->dr, g_band[0], dma_encode_transfer_count(0), false);
    L.ready = true;

    // the controller in its native portrait (320 x 480); LVGL turns it to landscape by MADCTL. What this sends goes
    // nowhere yet: lcd_power starts the controller.
    L.disp = lv_st7796_create(320, 480, LV_LCD_FLAG_BGR | LV_LCD_FLAG_MIRROR_X, send_cmd, send_color);
    lv_display_set_buffers(L.disp, g_band[0], g_band[1], sizeof g_band[0], LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_wait_cb(L.disp, flush_wait);
    apply_flags();
    cons_add(&g_app.con, &g_lcd);
    return L.disp;
}
