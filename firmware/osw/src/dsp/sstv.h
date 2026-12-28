// SSTV, slow-scan television: the modes in one table, a sender that turns a picture into tones and a receiver that
// draws it again. Written from J. L. Barber (N7CXI), "Proposal for SSTV Mode Specifications" (Dayton SSTV forum,
// 20 May 2000).
//
// A picture is frequency modulation of an audio tone: 1500 Hz is black, 2300 Hz white, 1200 Hz the sync pulse of a
// line. A header of 0.91 s comes first: a leader of 1900 Hz with a break of 10 ms at 1200 Hz in its middle, then the
// VIS code (vertical interval signalling), 7 bits and an even parity of 30 ms each between a start and a stop bit,
// which names the mode. In Martin and Scottie a line is green, blue and red one after the other; in Robot 36 it is
// the brightness of a line and, in half its time, one of two colour differences averaged over a pair of lines.
//
// The sender (sstv_tx) gives the tone sample by sample, as its mean over the sample: the edges lie where the table has
// them, not at the next sample, and no error adds up. The caller turns it into a phase that runs on.
//
// The receiver (sstv_rx) takes the audio at 15.625 kHz:
// 1. A complex band-pass around 1900 Hz, decimation by 3 and a mixer to 0 Hz give 5208 samples a second, kept for
//    393 ms in a ring.
// 2. Listening, products of samples 0.96 ms apart, summed over 0.2 s, find the leader and its frequency: it stands
//    1900 Hz above the sender's dial, so its difference is the tuning error (up to 250 Hz), which the mixer takes out
//    from then on. A tone 700 Hz below it for 24 ms may be the start bit: 0.3 s later the correlation of the whole
//    code decides, a tone against the others over each bit.
// 3. In a picture the parts of the table are taken as soon as they are in the ring. A sync pulse is correlated with
//    1200 Hz around the place where it should be. A Kalman filter keeps the start of the lines and the ratio of the two
//    clocks from it: that takes out the slant (100 ppm would be 25 pixels in Martin 1), and lines whose pulse is lost
//    run on. The pulse's own frequency holds the tuning.
// 4. A scan is filtered again, narrower the noisier the signal is, and each pixel is the angle of the sum of the
//    products of neighbouring samples over its time: weak samples, whose phase is mostly noise, count less.
// 5. When the start was missed (sstv_rx_start), the pulses of a few lines, added up over the time of a line, show where
//    the lines begin; in Robot 36 the separator tone tells even and odd lines apart. The same sum finds the lines again
//    after a gap in the sender's sound.
//
// Tried in noise (test_sstv.c, sim: picture error against the level): see the firmware README, "SSTV in the radio".
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "fft.h"

#define SSTV_W 320
#define SSTV_H 256              // Robot 36 has 240 lines: the picture's upper ones
#define SSTV_FS 15625.0f        // the audio's rate
#define SSTV_BLACK 1500.0f      // [Hz]
#define SSTV_WHITE 2300.0f
#define SSTV_SYNC 1200.0f
#define SSTV_LEAD 1900.0f

typedef enum { SSTV_M1 = 0, SSTV_M2, SSTV_S1, SSTV_S2, SSTV_R36, SSTV_MODES } sstv_id;

// ---------------------------------------------------------------- the table
typedef enum {
    SSTV_TONE = 0,               // a porch or a separator
    SSTV_PULSE,                  // the sync pulse
    SSTV_G, SSTV_B, SSTV_R,      // 320 pixels of a colour
    SSTV_Y, SSTV_RY, SSTV_BY,    // 320 pixels of the brightness, or of a colour difference of a pair of lines
} sstv_what;

typedef struct {
    uint8_t what;                // sstv_what
    uint8_t line;                // the line within the cycle
    uint16_t hz;                 // a tone's frequency
    uint32_t ns;                 // its time, or that of one pixel
} sstv_part;

typedef struct {
    const char *key, *name;      // "martin1", "Martin 1"
    uint8_t vis;                 // its VIS code
    uint8_t per;                 // lines in a cycle of the parts: 1, in Robot 36 2
    uint16_t lines;
    uint32_t lead_ns;            // Scottie: a sync pulse before the first line
    uint8_t n;                   // the parts of a cycle
    const sstv_part *part;
} sstv_mode;

const sstv_mode *sstv_get(int id);        // NULL outside the table
int sstv_by_vis(int vis);                 // -1: not here
int sstv_by_key(const char *key);         // -1: not here
uint32_t sstv_cycle_ns(const sstv_mode *m);
uint32_t sstv_ms(const sstv_mode *m);     // the whole transmission with its header

// The i-th part of a transmission from its first leader on, and the line of the picture it belongs to (-1: before the
// first line); false after the last.
bool sstv_step(const sstv_mode *m, uint32_t i, sstv_part *p, int *line);

// ---------------------------------------------------------------- the sender
typedef struct {
    const sstv_mode *m;
    const uint16_t *img;         // SSTV_W x SSTV_H, RGB565
    uint32_t dt_ns;              // the time of a sample
    uint32_t i;                  // the part under way
    sstv_part p;
    int16_t line;                // its line, -1 before the first
    uint16_t x;                  // the pixel under way
    uint32_t left_ns;            // what is left of the tone or pixel
    float hz;                    // its frequency
    bool end;
} sstv_tx;

void sstv_tx_init(sstv_tx *t, int id, const uint16_t *img, uint32_t dt_ns);
float sstv_tx_hz(sstv_tx *t);    // the mean frequency of the next sample; 0 once the picture is out

// ---------------------------------------------------------------- the receiver
#define SSTV_NT 36               // taps of the band-pass
#define SSTV_RING 2048           // samples of the ring
#define SSTV_VT 10               // the scan's filter: 2 SSTV_VT + 1 taps
#define SSTV_FOLD 600            // steps of the sum of the pulses over a line
#define SSTV_SHAPE 64            // samples of a sync pulse with its porch
#define SSTV_Z 160               // samples of its scratch memory

typedef enum {
    SSTV_LISTEN = 0,             // waiting for a header
    SSTV_FIND,                   // started by hand: looking for the lines
    SSTV_PICTURE,                // drawing
    SSTV_DONE,                   // the last line is drawn; listening again
    SSTV_LOST,                   // broken off, or ended when it was started by hand: no pulses; listening again
} sstv_state;

typedef struct {
    uint16_t *img;               // the picture, SSTV_W x SSTV_H, RGB565: black when one begins
    uint8_t state;               // sstv_state
    int8_t id;                   // the mode of the picture, -1: none yet
    bool by_hand;                // it was started without its header
    uint16_t line;               // lines drawn so far
    uint16_t good;               // up to here with sync pulses
    uint32_t pictures;           // begun so far
    int16_t other;               // the last VIS code of a mode that is not in the table, -1: none
    float off_hz;                // the tuning error: the signal is so much too high in the audio
    float ppm;                   // the sender's clock against ours: positive when it is slow
    float sync_q;                // how pure the last sync pulses were, 0 to 1
    float snr_db;                // the signal over the noise in the audio, from them

    // the front end
    float x[2 * SSTV_NT];        // the last samples, twice
    float hr[SSTV_NT], hi[SSTV_NT];
    uint8_t xi, dec;
    cpx osc, step;               // the mixer: 1900 Hz + off_hz comes to 0 Hz
    uint32_t m;                  // samples of the ring so far
    int16_t iq[SSTV_RING][2];

    // the header
    struct {
        cpx s, l;
        float p;
    } blk[16];                   // the products of the last 16 blocks of 64 samples
    float lead_q, lead_hz;       // the leader heard last: how pure, its tuning error
    uint32_t lead_m;
    uint32_t trig;               // the last blocks in which a start bit may have begun

    // the picture
    uint8_t part;                // the part of the cycle under way
    double t;                    // where the cycle begins [samples of the ring]
    float t_part;                // the part's start in it, in the sender's time [samples]
    float cyc;                   // the cycle [samples]
    float rate;                  // the sender's time runs so much slower
    float ptt, ptr, prr;         // the Kalman filter's covariance of t and rate
    float pff;                   // the variance of the tuning [Hz^2]
    uint32_t heard;              // when the last good sync pulse came
    uint16_t hits;               // the last 16 pulses, a bit each: found or not
    uint8_t miss;                // pulses missed one after the other
    int8_t odd;                  // Robot 36: for (> 0) or against the even and odd lines as they are counted
    uint8_t pulses;              // in the mean of sync_q
    float vh[SSTV_VT + 1];       // the taps of the scan's filter, from the middle one on
    uint8_t shape_n;             // the samples of a sync pulse with the tones beside it, ...
    float shape_t;               // ... the first one from the pulse's start on, ...
    cpx shape[SSTV_SHAPE];       // ... and their mirror image
    uint8_t c[4][SSTV_W];        // the colours of the cycle
    uint8_t folds;               // lines in fold so far, ...
    uint32_t fold_m;             // ... which began here
    uint16_t fold[SSTV_FOLD];    // the purity of the sync tone over the time of a line, in steps of 4 samples
    cpx z[SSTV_Z];               // scratch
} sstv_rx;

void sstv_rx_init(sstv_rx *r, uint16_t *img);
void sstv_rx_feed(sstv_rx *r, const float *x, int n);
void sstv_rx_start(sstv_rx *r, int id);   // by hand, while a picture in this mode is being sent
void sstv_rx_stop(sstv_rx *r);            // back to listening; the picture stays as it is
void sstv_rx_shift(sstv_rx *r, float hz); // the dial moved: from now on the tones come so much higher
