// The application: one state for the whole radio, the glue between the operating state (radio.h), the
// synthesizer, the relays, the controls, the console, CAT, the transmit protection and the transmitter (tx.h).
// Every transmit request passes app_tx_request: the synthesizer first takes the dial, then the protection decides.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "cat.h"
#include "console.h"
#include "evlog.h"
#include "hk.h"
#include "keys.h"
#include "radio.h"
#include "settings.h"
#include "store.h"
#include "synth.h"
#include "txguard.h"

#define APP_TX_ENABLED 1   // 0: requests get the protection's verdict and are then refused (milestone M0)

// POST results, one bit per check that failed
#define POST_SI5351 0x01u
#define POST_TCA9555 0x02u
#define POST_ADS1115 0x04u
#define POST_SUPPLY 0x08u
#define POST_TEMP 0x10u
#define POST_CODEC 0x20u
#define POST_CORE1 0x40u
#define POST_FLASH 0x80u
#define POST_RELAYS 0x100u
#define POST_BRIDGE 0x200u
#define POST_BOARD 0x400u

typedef struct {
    evlog log;
    blackbox bb;
} app_noinit;

typedef struct {
    osw_settings set;
    osw_cal cal;
    osw_radio radio;
    synth_t synth;
    hk_t hk;
    keys keys;
    cat_t cat;
    cons con;
    txg txg;              // core 1 runs it; core 0 touches it only under hal_lock
    txg_meas meas;        // core 0 -> core 1, under hal_lock
    app_noinit *nv;       // event log and black box
    bool bench;           // bench build: no board devices expected
    bool supply;          // the 13.8 V are there: the Si5351, the codec and the display run (app.c, supply_poll)
    bool events;          // asynchronous events on the console
    bool locked;          // tuning locked
    bool ptt_toggled;
    uint8_t knob;         // app_knob
    // the knob rests while the display is touched (app_touch)
    bool touched, touch_seen;   // now; ever
    bool enc_mute;        // the push held now began then: it does nothing
    uint32_t t_touch0, t_touch, t_ignored;   // the touch's start and its last moment, and when the knob did nothing
    void (*ui_action)(key_action a);   // the display takes the actions of menus and sheets (gui.c)
    const char *(*ui_sstv_send)(int place);   // the SSTV screen sends this kept picture (-1: the one in memory); NULL,
                                              // or why not (scr_sstv.c)
    int32_t enc_used;     // encoder transitions turned into steps
    keys_accel accel;
    float test_cap_w;     // the self-calibration's test transmissions up to this (0: txguard's default)
    int32_t lo_offset_hz; // receive LO above the dial: RX_IF_HZ, or what si offset set
    int64_t utc_ms0;      // UTC [ms since 1970] at hal_ms() = 0; 0 while nobody has set the clock
    uint32_t t_keys, t_si, t_boot;
    uint32_t t_vin;       // the last reading of VIN that supply_poll has seen
    uint8_t n_vin;        // ... and how many in a row disagreed with supply
    store_result set_loaded, cal_loaded;
    bool cal_other;       // the flash holds a calibration of another board: not used
    osw_board_id board_read;   // the board ID at the start; the tables follow it (app.c, use_board)
    uint32_t post_fail;
    uint32_t tx_refused;
} osw_app;

extern osw_app g_app;

// What turning the knob does (the action knob_fn steps through them).
typedef enum { KNOB_FREQ, KNOB_VOL, KNOB_FILTER, KNOB_RIT, KNOB_POWER, KNOB_COUNT } app_knob;

void app_init(bool bench);
void app_poll(void);        // core 0, as often as it can
void app_fast_tick(void);   // core 1, every millisecond
void app_con_input(const char *s, size_t n);
void app_cat_input(const char *s, size_t n);

// Helpers for the commands.
void app_apply_txg_config(void);       // settings -> transmit protection, its tables included
void app_set_board(osw_board_id id);   // the board the settings name, with its default powers
void app_set_defaults(void);           // the default settings, of the board in use
void app_keys_reload(void);            // settings -> controls
bool app_set_xtal(void);               // calibration -> synthesizer
bool app_synth_restart(void);          // the synthesizer set up again, from its probe on (si init)
const char *app_no_samples(void);      // why the receiver may have no samples, for a routine that waits for them
void app_set_test_cap(float w);        // test transmissions up to w (the self-calibration; 0: the console's limit)
const char *app_save_cal(void);        // the calibration to flash: NULL when written, else why not
bool app_transmitting(void);            // the protection lets a source transmit now
out_t *app_event_begin(const char *name);   // an event's frame (end it with out_end), NULL if events are off or a
                                            // command is answering
uint32_t app_rx_lo_hz(void);
txg_reason app_tx_request(txg_source src, bool on, bool *refused_by_firmware);
uint32_t app_post(out_t *o);           // run the self-test; writes results when o is not NULL
#define APP_POST_MAX 16
typedef struct {
    const char *name;   // "si5351", as the console's post names it
    int8_t result;      // 1 pass, 0 fail, -1 skipped (not on this hardware)
    char detail[40];
} app_post_item;
int app_post_items(const app_post_item **items);   // the checks of the last app_post
void app_key_action(key_ctrl c, key_action a, bool down);
bool app_band_step(int dir);
int app_power_index(void);             // max_pep_dw of the transmit frequency's band (11 m: OSW_BANK_COUNT), -1 none
void app_power_step(int d);            // its power by d steps (1 W; 0.5 W on the 5 W board); a transmission follows
bool app_band_select(int band);        // a band of bands.h, on its usual frequency for the mode
// The mode it begins with: SSB on the band's usual side, FM on 11 m while the knob steps through the CB channels, and
// any other mode stays. FM and AM from those channels do not: another band begins with its SSB.
osw_mode app_band_mode(int band);
// The knob turned by d detents, for what it does now; accel: the encoder's acceleration when it tunes.
void app_knob_turn(int d, uint32_t now, bool accel);
// The knob in the lid is turned or pushed easily by the hand that taps the display (the owner's wish of 29 December
// 2026): from the touch until half a second after it the knob does nothing (set knob_quiet 0: it always works). A push
// that has begun before goes on, and one while transmitting works, so that a PTT on the knob always ends. A touch of
// more than ten seconds is none: something lies on the display, or the panel is broken.
void app_touch(bool down);             // the display's touch, at every gui_poll
bool app_knob_quiet(void);             // the knob does nothing now
bool app_knob_ignored(void);           // ... and has been turned or pushed in the last second
// On 11 m the knob steps through the CB channels (set cb_knob; its push, or a tap on the display, goes to the frequency
// and back).
bool app_cb_knob(void);                // it does now
void app_cb_toggle(void);              // channels, or the frequency
const char *app_knob_name(int k);      // "frequency", "volume", "filter", "rit", "power"
// The clock: the PC (time command), the simulator or, later, FT8 set it; false while it is unknown.
bool app_utc_ms(int64_t *ms);
void app_set_utc_ms(int64_t ms);
void app_event_radio(void);
