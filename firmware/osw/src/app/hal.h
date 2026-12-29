// What the application needs from the hardware. platform/rp2350 implements it on the board (and on the bench
// Pico 2 with OSW_BENCH), platform/host with simulated devices for the tests and the simulator on the PC.
//
// Threads: core 0 runs app_poll (console, CAT, housekeeping, settings); core 1 runs app_fast_tick every
// millisecond (transmit protection, encoder). hal_lock/hal_unlock guard what both touch; they are short, and never
// taken in an interrupt (on the RP2350 they leave the interrupts on: the transmitter's checks run in one).
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "out.h"
#include "txfast.h"

// ---------------------------------------------------------------- time
uint32_t hal_ms(void);
uint64_t hal_us(void);
void hal_delay_ms(uint32_t ms);   // core 0 only, keeps USB alive

// ---------------------------------------------------------------- Si5351 bus (its own pins)
bool hal_si_write(uint8_t reg, const uint8_t *data, int n);
bool hal_si_read(uint8_t reg, uint8_t *data, int n);
bool hal_si_probe(uint8_t addr);

// ---------------------------------------------------------------- main I2C bus (I2C1 on GP6/GP7)
bool hal_i2c_write(uint8_t addr, const uint8_t *data, int n);
bool hal_i2c_write_read(uint8_t addr, const uint8_t *w, int wn, uint8_t *r, int rn);
bool hal_i2c_probe(uint8_t addr);

// ---------------------------------------------------------------- analog and digital inputs
float hal_adc_v(int ch);       // RP2350 ADC, ADC_CH_MIC/FWD/REF, volts
float hal_chip_temp_c(void);   // the RP2350's own sensor
bool hal_ptt(void);            // microphone PTT pressed
bool hal_key(int n);           // key jack: 0 = tip (dit, straight key), 1 = ring (dah)
int32_t hal_enc_count(void);   // quadrature transitions of the encoder since boot, signed

// ---------------------------------------------------------------- the 13.8 V
// Core 0: they came (at the start as well) or went (app.c, supply_poll). The PC's USB alone runs the Pico, U203, U204
// and U1003, but neither the front buck, the codec nor the display module. Without the 13.8 V their clocks stand still
// and the pins towards them are low or let go, so that the Pico does not feed them through their input diodes. When the
// 13.8 V come, the clocks start, the codec and the display are set up (again) and the picture is drawn.
void hal_supply(bool on);

// ---------------------------------------------------------------- transmitter (src/app/tx.c)
// The safe state: PA_EN_N high (drivers off), the envelope half bridge off (both inputs low), the PWM stopped.
void hal_tx_safe(void);

// The streams of the transmitter. The transmit chain (src/dsp/txdsp.h) fills two rings on core 1: a PWM word (CC:
// the low side's level << 16 | the high side's) for every period of 2.6 us, and the PIO's words of the Si5351's
// frames (src/dsp/sipio.h). hal_tx_start (core 1) starts both with what the rings hold: word n of the PWM is out in
// period n, and the PIO's time 0 is the start of period 0. From then on the PWM takes a word every period and the
// PIO its frames' words as it needs them, while the ADC samples the microphone, FWD and REF (375 kS/s in turn) and an
// interrupt on core 1 runs the fast checks (txfast.h) on every pair of FWD and REF: on a trip, or when the PWM or the
// PIO would take a word the chain has not written, it sets D = 0 at once (the low side on) and says why.
#define HAL_TX_PWM_N 1024u   // the PWM's ring [words]: 2.66 ms
#define HAL_TX_PIO_N 256u    // the PIO's ring [words]: 64 frames
#define HAL_TRIP_SWR 1u      // TXF_TRIP_SWR: REF above the limit of the FWD sample
#define HAL_TRIP_FWD 2u      // TXF_TRIP_FWD_LOW: FWD below half of what V_ENV gives (rule 36)
#define HAL_TRIP_LATE 4u     // the PWM or the PIO would have taken a word the chain had not written
uint32_t *hal_tx_pwm_ring(void);
uint32_t *hal_tx_pio_ring(void);
// pio: the chain writes frames (SSB, FM), so the PIO waiting for a word is late as well; env_lead: the words from the
// PWM to the converter's output (txd_config).
void hal_tx_start(const txf_table *checks, bool pio, int env_lead);
void hal_tx_written(uint32_t pwm_w, uint32_t pio_w);   // words written so far
uint32_t hal_tx_pwm_taken(void);    // PWM words the hardware has taken since the start
uint32_t hal_tx_pio_taken(void);    // PIO words taken (up to 8 of them still wait in its FIFO)
void hal_tx_set_checks(const txf_table *checks);   // another table (core 1: the input voltage moved)
void hal_tx_env_off(void);          // D = 0 at once: the PWM's words stop, the low side stays on
void hal_tx_drive(bool on);         // PA_EN_N low: the gate drivers on
// The end (core 1): the PWM and its pins off (both inputs low), the ADC's sampling and the checks off. The PIO goes
// on until it has sent every word written, the last frame (the PLL back at the carrier) included, then waits.
void hal_tx_stop(void);
bool hal_tx_running(void);          // between hal_tx_start and hal_tx_stop: the flash waits
uint32_t hal_tx_tripped(void);      // HAL_TRIP_* since the last call
// Since the last call: the means of FWD and REF at the ADC [V], and of D^2 of the PWM words out; false: no samples.
bool hal_tx_rf(float *fwd_v, float *ref_v, float *d2);
// ... FWD, and what the V_ENV commanded gives into 50 ohm there, both weighted with the latter (txf_means).
bool hal_tx_match(float *fwd_v, float *exp_v);
// The microphone at 15.625 kHz (full scale +-1 about the middle of the ADC): up to max of the samples since the last
// call.
int hal_tx_mic(float *out, int max);
// The microphone while receiving (core 1), the same way: for VOX, its meter and the voice memories. Nothing while the
// transmitter's hardware runs (between hal_tx_start and hal_tx_stop hal_tx_mic has the samples).
int hal_rx_mic(float *out, int max);
// The Si5351's bus (core 0): to the PIO once CLK2 is on, and back once the PIO waits with the bus idle.
bool hal_tx_bus_take(void);
bool hal_tx_bus_parked(void);
void hal_tx_bus_give(void);
void hal_tx_hw_status(out_t *o);    // the hardware's own counters, for tx status

// ---------------------------------------------------------------- storage: four flash sectors
#define HAL_SLOT_SET_A 0
#define HAL_SLOT_SET_B 1
#define HAL_SLOT_CAL_A 2
#define HAL_SLOT_CAL_B 3
#define HAL_SLOT_SIZE 4096u
const void *hal_slot(int slot);   // memory-mapped content
// Erase and program; core 1 is parked meanwhile, so it refuses while the transmitter runs. data in RAM.
bool hal_slot_write(int slot, const void *data, size_t n);

// ---------------------------------------------------------------- storage: the voice memories (vmem.c)
#define HAL_VMEM_N 4
#define HAL_VMEM_SIZE (128u * 1024u)   // each: 33 s at 7.8125 kHz in IMA ADPCM
#define HAL_VMEM_SECTOR 4096u
#define HAL_VMEM_PAGE 256u
const uint8_t *hal_vmem(int i);   // memory-mapped content
// Erase the sector at off of memory i (core 1 parked for about 45 ms), or program the page at off (core 1 parked for
// about 1 ms; data in RAM); both refuse while the transmitter runs.
bool hal_vmem_erase(int i, uint32_t off);
bool hal_vmem_page(int i, uint32_t off, const uint8_t *page);

// ---------------------------------------------------------------- storage: the SSTV pictures (pics.c), below them
#define HAL_PICS_N 9
#define HAL_PICS_SIZE (164u * 1024u)   // each: a sector for its header, 160 kB of pixels
#define HAL_PICS_SECTOR 4096u
#define HAL_PICS_PAGE 256u
const uint8_t *hal_pics(int i);   // memory-mapped content
// As the voice memories; the page lies in the RAM, as nobody reads the flash while it is written.
bool hal_pics_erase(int i, uint32_t off);
bool hal_pics_page(int i, uint32_t off, const uint8_t *page);

// ---------------------------------------------------------------- storage: the QSO log (qlog.c), above the slots
#define HAL_QLOG_SIZE (32u * 1024u)
#define HAL_QLOG_SECTOR 4096u
#define HAL_QLOG_PAGE 256u
const uint8_t *hal_qlog(void);   // memory-mapped content
// As the voice memories: erase the sector at off, or program the page at off (its bytes of 0xFF leave the flash as it
// is, so a page takes several records one after the other); both refuse while the transmitter runs.
bool hal_qlog_erase(uint32_t off);
bool hal_qlog_page(uint32_t off, const uint8_t *page);

// ---------------------------------------------------------------- system
typedef struct {
    const char *platform;    // "rp2350", "rp2350-bench", "host"
    const char *board_id;    // unique id of the chip
    uint32_t sys_hz;
    uint32_t flash_used, flash_size;
    uint32_t data_offset;    // what the radio keeps begins here: the pictures, the voice memories, ...
    uint32_t store_offset;   // ... and the settings, the calibration and the QSO log
    bool watchdog_reset;
    bool last_valid;         // the marks the last reset left (hal_mark), none after power-on
    uint8_t last_at[2];      // the last step of core 0 and of core 1 then
    uint32_t last_ms;        // core 0's time of its mark [ms since that start, 24 bits]
    uint32_t last_ticks;     // core 1's ticks then [24 bits]
    // What stopped a core before the last reset, in RAM that a reset leaves alone (the RP2350; nothing on the PC): a
    // panic of the SDK or of TinyUSB and a fault restart at once; a hang (core 0 has not fed the watchdog for 0.55 s)
    // core 1 samples through core 0's NMI, four times 0.1 s apart, before the watchdog restarts the radio.
    uint8_t stop;            // HAL_STOP_*
    uint8_t stop_core;       // the core that stopped
    uint8_t stop_n;          // the addresses in stop_pc
    uint32_t stop_pc[4];     // the panic's caller, the faulting instruction, or where the hang was
    uint32_t stop_lr;        // the return address there (none for a panic)
    uint32_t stop_arg;       // a panic: its first value; a fault: HFSR (upper half) and CFSR; a hang: core 0's mark
    const char *stop_text;   // a panic's text, when it lies in this firmware's flash
} hal_info;

enum { HAL_STOP_NONE, HAL_STOP_PANIC, HAL_STOP_FAULT, HAL_STOP_HANG };

// Where each core is: core 0 marks the steps of its loop, core 1 those of its tick. The RP2350 keeps the marks across
// a reset (in the watchdog's scratch registers 0 and 1), so after a watchdog reset hal_get_info says where a core
// hung. Nothing on the PC.
enum {
    MARK_C0_USB = 0x01, MARK_C0_USB_POLL, MARK_C0_APP, MARK_C0_GUI, MARK_C0_SERVICE,
    MARK_C0_HK = 0x10, MARK_C0_SYNTH, MARK_C0_LOCK, MARK_C0_RELAYS, MARK_C0_TX, MARK_C0_TXCAL, MARK_C0_VMEM,
    MARK_C0_MEM, MARK_C0_CW, MARK_C0_KEYS, MARK_C0_ENC, MARK_C0_RADIO, MARK_C0_BEACON,
    MARK_C0_ANA, MARK_C0_FT8, MARK_C0_SSTV, MARK_C0_FOLLOW,
    MARK_C1_TICK = 0x80, MARK_C1_LOCK, MARK_C1_FEED, MARK_C1_GUARD, MARK_C1_TX, MARK_C1_PLAT, MARK_C1_WORK,
    MARK_C1_IDLE,
};
void hal_mark(int core, uint8_t where);

void hal_get_info(hal_info *i);
uint32_t hal_core1_ticks(void);   // advances every millisecond while core 1 runs
uint32_t hal_stack_free(void);    // core 0's stack nothing has reached since the start, bytes (0 on the PC)
uint32_t hal_core1_stack_free(void);   // the same of core 1's
void hal_reboot(bool bootsel);    // 100 ms later, so that the answer goes out first
void hal_lock(void);
void hal_unlock(void);

// Console (first USB serial port) and CAT (second); writing drops data when no program listens.
void hal_con_write(const char *s, size_t n);
void hal_cat_write(const char *s, size_t n);
bool hal_con_connected(void);
void hal_usb_reconnect(void);   // off the bus 100 ms later (the answer goes out first), on again: enumerated anew

// RAM that a reset does not clear (event log and black box).
void *hal_noinit(size_t size);
