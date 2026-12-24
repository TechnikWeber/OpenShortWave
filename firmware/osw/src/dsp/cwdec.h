// A CW decoder for the receiver's audio.
//
// 1. A Goertzel filter at the pitch over blocks of CWD_BLOCK samples (6.1 ms at 15.625 kHz, about 160 Hz wide): the
//    tone's level once a block [dB].
// 2. The signal's level is a peak follower of the level over two blocks (it falls by 6 dB/s, by 15 dB/s after 7 dits
//    of space; the two blocks lower the peaks of the noise), the noise's the average level in the spaces (over
//    0.3 s). The tone comes on 2.5 dB above the middle of the two in dB and goes off 1.5 dB below it, and only with
//    10 dB or more between them: noise alone keeps them 6 to 7 dB apart.
// 3. Marks and spaces are timed in blocks. A single block of the other state does not count, and a mark shorter than
//    a quarter of the dit is noise: it counts as space. A mark longer than 1.2 s is none (a steady carrier, or the
//    noise taken far too low when the audio began): meanwhile the noise follows the level, and it is forgotten. Blocks
//    of silence (the receiver's filters still filling) are left out.
// 4. The dit: a mark and the element space after it take 2 dits for a dit (a mark under twice the dit), 4 for a dah,
//    whatever the threshold makes of the edges; two marks 2.5 times apart or more are a dit and a dah whatever was
//    learned, and a mark under 0.6 dits halves the way to it (a faster station). Its start: 20 WPM. A space is judged
//    by the dit, or by the one the last mark suggests when that is 1.5 times longer or more (so a slower station keeps
//    its characters whole): under 2 dits it lies between the elements, from 2 dits on the character ends, from 5 dits
//    on the word too.
// 5. At the character's end its marks are split into dits and dahs where the step between them is largest, when they
//    differ by twice or more (a dit and a dah of the same character, whatever the dit learned so far), else by twice
//    the dit; the character comes from the Morse table (morse.h), and an unknown code is written as '*'.
// Tried on keyed tones in noise (25 WPM; the level in the filter's 160 Hz over the noise there): about 2 % of the
// characters wrong at 12 dB (3 % keyed by hand, the elements 12 % uneven), 6 % at 10 dB, 45 % at 8 dB; 35 and 40 WPM
// at 15 dB without a fault; noise alone writes a character every one to two minutes.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define CWD_BLOCK 96
#define CWD_TEXT 128   // the ring of decoded text (a power of two)
#define CWD_CODE 8     // elements of one character at most

typedef struct {
    float fs, pitch;
    float coeff;              // Goertzel: 2 cos(2 pi pitch / fs)
    float s1, s2;
    int n;                    // samples in the block so far
    float level_db;           // the last block's level
    float p_last;             // the block before's power
    float sig_db, noise_db;   // the followers
    bool key;                 // the tone is on (after the debounce)
    int pend;                 // blocks the tone's state has differed from key
    int run;                  // blocks of the mark or space under way
    int space_len;            // the space before the mark under way [blocks]
    float dit;                // the dit's length [blocks]
    float last_mark;          // the mark before [blocks]
    float len[CWD_CODE];      // the marks of the character under way [blocks]
    int ncode;                // their number (more than CWD_CODE: no character)
    bool char_done, word_done;   // the space under way has ended the character, the word
    char text[CWD_TEXT];
    uint32_t w;               // characters written so far
    uint32_t marks;           // marks timed so far
} cwdec;

void cwd_init(cwdec *d, float fs, float pitch_hz);
void cwd_set_pitch(cwdec *d, float pitch_hz);
void cwd_feed(cwdec *d, const float *x, int n);
float cwd_wpm(const cwdec *d);                     // the speed learned (PARIS: a dit is 1.2 / WPM s)
float cwd_snr_db(const cwdec *d);                  // signal over noise, as the followers have it
void cwd_text(const cwdec *d, char *buf, int n);   // the last n - 1 characters decoded, terminated
