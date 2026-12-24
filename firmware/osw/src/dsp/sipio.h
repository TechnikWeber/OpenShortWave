// The PIO program that writes the Si5351 for the transmitter's phase (platform/rp2350/txhw.c loads it), and the
// frames it takes. Pure data and arithmetic, so the tests on the PC run the program in a small emulator of the PIO
// (test/test_txdsp.c) and check the I2C it makes.
//
// The bus is open drain: a pin's direction is the bit (1 = drive low, 0 = released, the pull-up makes it high).
// SDA is the OUT and SET pin, SCL the side-set pin (1 bit, optional, on the direction). Five PIO cycles a bit:
// SCL low, SDA changes one cycle later (never while SCL is high), SCL high for two cycles. At sys / 32.5 the PIO runs
// at 4.615 MHz: SCL 923 kHz (above the 400 kHz of the Si5351's data sheet; docs/02-polar-simulation.md, 4.1), 12 PIO
// cycles a PWM period of the envelope (390 cycles of 150 MHz; the fractional divider moves an edge by 3 ns at most).
//
// A frame in the TX FIFO, four words: the delay before START [PIO cycles], the number of data words - 1 (1), and
// the 6 bytes in two words of 27 bits (three bytes of 9 bits: 8 data bits and the ACK slot, inverted, left-aligned).
// The bytes: address, register 38, then registers 38..41 of PLL B (P1[7:0], P3[19:16] | P2[19:16], P2[15:8],
// P2[7:0]). The frame takes SIPIO_FRAME cycles plus its delay; its START comes SIPIO_START cycles plus the delay after
// it began, so the STARTs of two frames lie SIPIO_FRAME + the second's delay apart. When the FIFO runs empty the
// program waits on its first PULL with the bus idle.
// SPDX-License-Identifier: MIT
#pragma once
#include <stdint.h>

#define SIPIO_LEN 16
#define SIPIO_FRAME 289      // PIO cycles of a frame without its delay
#define SIPIO_START 5        // from a frame's begin to its START, plus its delay
#define SIPIO_STOP 282       // from START to STOP
#define SIPIO_LAST_BIT 270   // from START to the rising SCL of the last data bit
#define SIPIO_WORDS 4        // FIFO words a frame
#define SIPIO_BYTES 6
#define SIPIO_DIV_INT 32     // the PIO's clock divider: sys / 32.5
#define SIPIO_DIV_FRAC 128   // of 256
#define SIPIO_PER_PWM 12     // PIO cycles a PWM period (390 sys cycles)

// The instructions, with jumps from address 0 (pio_add_program moves them to where it loads the program).
// Side-set: bit 12 enables it, bit 11 is SCL's direction; bits 10..8 the delay.
#define SIPIO_SS(v) (0x1000u | ((unsigned)(v) << 11))
#define SIPIO_D(d) ((unsigned)(d) << 8)
static const uint16_t sipio_prog[SIPIO_LEN] = {
    0x80A0,                               //  0 pull block               the delay
    0x6020,                               //  1 out x, 32
    0x0042,                               //  2 jmp x-- 2                X + 1 cycles
    0x80A0,                               //  3 pull block               data words - 1
    0x6040,                               //  4 out y, 32
    0xE081 | SIPIO_SS(0) | SIPIO_D(1),    //  5 set pindirs, 1  side 0 [1]   START: SDA low, SCL high
    0x80A0 | SIPIO_SS(1),                 //  6 pull block      side 1       a data word; SCL low
    0xE03A,                               //  7 set x, 26                    27 bits
    0xA042 | SIPIO_SS(1),                 //  8 nop             side 1       SCL low
    0x6081 | SIPIO_D(1),                  //  9 out pindirs, 1  [1]          SDA
    0xA042 | SIPIO_SS(0),                 // 10 nop             side 0       SCL high
    0x0048 | SIPIO_SS(0),                 // 11 jmp x-- 8       side 0
    0x0086 | SIPIO_SS(1),                 // 12 jmp y-- 6       side 1       SCL low; the next word
    0xE081 | SIPIO_D(1),                  // 13 set pindirs, 1  [1]          SDA low
    0xA042 | SIPIO_SS(0) | SIPIO_D(1),    // 14 nop             side 0 [1]   SCL high
    0xE080 | SIPIO_D(1),                  // 15 set pindirs, 0  [1]          SDA released: STOP
};

// Pack one frame: its delay [PIO cycles] and the 6 bytes.
static inline void sipio_frame(uint32_t w[SIPIO_WORDS], uint32_t delay, const uint8_t b[SIPIO_BYTES]) {
    w[0] = delay;
    w[1] = 1;   // two data words
    for (int k = 0; k < 2; k++) {
        uint32_t v = 0;
        for (int i = 0; i < 3; i++)   // 9 bits: the byte inverted (1 = low), then the ACK slot released (0)
            v |= (uint32_t)((~b[3 * k + i] & 0xFFu) << 1) << (23 - 9 * i);
        w[2 + k] = v;
    }
}
