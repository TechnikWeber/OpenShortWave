# Si5351 quick test report

Date 2026-12-19T15:36:49 · tool 0.1.0 · firmware 0.1.0

## Problems

- i2c: 'i2ctest speed=400000 n=200': read-back failed before the test

The replacement module passed setup with CLK0 connected to GP4. At 100 kHz,
all 200 PIO write attempts failed readback. The 400 kHz stage stopped at its
initial register read. The run did not reach 1 MHz, phase capture or IMD analysis.
The readback errors alone do not establish which writes reached the chip.

After the run, the Pico still answered over USB. An I²C scan returned no
addresses and the status read at 0x60 failed, while GP4 still counted
14.2010 MHz. Both modules lost I²C readback during the PIO test. Only the
replacement passed the 14.2 MHz setup and reported PLL A lock.

## Readback isolated with a Pico-only reset

With the failed bus idle, the operator measured 3.29 V from both SDA and SCL
to breakout ground. A fresh scan still found no device. CLK0 was at 14.2011 MHz.
Rebooting only the Pico over USB restored access to the still-powered Si5351
before any new chip initialization. PLL A remained locked.

One PIO write at 100 kHz reproduced the immediate readback failure. After a
second Pico-only reset, the PLL A register block contained changed data. The
same sequence at 1 MHz also failed immediate readback and showed changed PLL
data after the reset. The firmware does not log the randomly selected write
payload, so these checks establish a register change but cannot verify every
transmitted bit. The last scan found the module at 0x60 with its outputs disabled.

The next firmware test is to inspect the Pico I²C controller state across
the pin handover and try controller-only recovery before retrying the same
read. Verify the immediate readback before resuming the full phase test.

## Setup

| | |
|---|---|
| Crystal | 25 MHz |
| CLK0 | 14.201600 MHz (+113 ppm, ±7 ppm) |
| Si5351 status after init | SYS_INIT 0, LOL_A 0 (0 = good) |

## Files

- [Setup and test result](results.json)
- [PLL A status with CLK0 disconnected](replacement-pll-lock.json)
- [I²C scan and GP4 frequency after the readback failure](after-i2ctest.json)
- [Idle line voltages and device responses](idle-bus.json)
- [First Pico-only reset and single 100 kHz write](pico-reset.json)
- [Register readback after the 100 kHz write and reset](after-single-write-reset.json)
- [Single 1 MHz write, reset and readback](single-write-1mhz-reset.json)
