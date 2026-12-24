// The voice memories: four of up to 33 s, recorded from the microphone at 7.8125 kHz in IMA ADPCM into the flash
// (hal_vmem), played on the air (vmem play: the transmitter as from the microphone, its gain, equaliser and compressor
// too; with repeat a CQ loop that receives between the calls) or on the loudspeaker (vmem listen).
//
// A memory in the flash: its first page the header, written last (a recording cut short stays empty), the samples
// from the second page on, two to a byte, the first in the low nibble.
//
// Recording: core 0 erases the memory first (32 sectors, about 1.4 s; core 1 pauses for each of them), then core 1
// puts the microphone's samples, halved in rate (a half-band filter) and coded, into a ring of two pages, and core 0
// programs each page once it is full (core 1 pauses for about a millisecond). The loudspeaker is silent meanwhile
// (the microphone would hear it), and VOX rests.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdbool.h>
#include <stdint.h>

#include "console.h"
#include "hal.h"
#include "txguard.h"

#define VMEM_FS 7812.5f
#define VMEM_REPEAT_MIN 2
#define VMEM_REPEAT_MAX 120

typedef enum { VM_IDLE = 0, VM_ERASE, VM_REC, VM_PLAY, VM_WAIT, VM_LISTEN } vmem_state;

typedef struct {
    vmem_state state;
    int mem;                      // the memory it works on, 0..3 (-1: none)
    float s;                      // seconds recorded, played or waited
    int repeat_s;                 // the CQ loop's pause (0: once)
    float len_s[HAL_VMEM_N];      // each memory's length (0: empty)
    uint32_t lost;                // samples the recording lost (core 0 too slow with the flash)
} vmem_view;

void vmem_init(cons *con);        // core 0: the console group "vmem"
void vmem_poll(void);             // core 0, from app_poll
void vmem_get(vmem_view *v);
float vmem_len_s(int i);          // 0: empty
const char *vmem_rec(int i);      // NULL: started; otherwise why not
const char *vmem_play(int i, int repeat_s);
const char *vmem_listen(int i);
void vmem_stop(void);
bool vmem_busy(void);             // anything but idle
bool vmem_erase(int i);

// core 1
bool vmem_recording(void);        // VOX rests, the loudspeaker is silent
void vmem_rec_feed(float x);      // a sample of the microphone at 15.625 kHz, full scale 1
bool vmem_listening(void);        // the loudspeaker has the memory instead of the receiver
float vmem_next(bool *end);       // the memory's next sample at 15.625 kHz (full scale 1); *end once it is over
