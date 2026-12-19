# Si5351 quick test report

Date 2026-12-19T15:47:22 · tool 0.1.0 · firmware 0.1.0-diag-i2c1

## Setup

| | |
|---|---|
| Crystal | 25 MHz |
| CLK0 | 14.201700 MHz (+120 ppm, ±7 ppm) |
| Si5351 status after init | SYS_INIT 0, LOL_A 0 (0 = good) |

## I2C speed

Random update writes through the PIO waveform, each read back.

| Clock | Writes | Wrong | Not read back |
|---|---|---|---|
| 100 kHz | 200 | 0 | 0 |
| 400 kHz | 200 | 0 | 0 |
| 1000 kHz | 200 | 0 | 0 |
| 1500 kHz | 200 | 0 | 0 |
| 2000 kHz | 200 | 0 | 0 |
| 3000 kHz | 200 | 0 | 0 |

## Frequency updates

Steps of 0.3 of a P1 interval, once inside one interval and once across a boundary of the integer part P1 (there a byte-by-byte update would overshoot for one byte time).

| Target | Update | Effective delay after the commit edge | Settling | SCL rise / fall delay |
|---|---|---|---|---|
| PLL | at once (apparent delay inside / across -0.5 / -0.6 µs) | -0.71 µs | under 2 µs | 267 / 227 ns |
| MS | at once (apparent delay inside / across -0.4 / -0.5 µs) | -0.67 µs | under 2 µs | 267 / 227 ns |

Effective delay = delay + settling time constant. Behind the 5 µs window of the phase meter only their sum is well determined; a settling time constant shows from about 2 µs on, which is also where it starts to matter for IMD (docs/02, PLL bandwidth below about 50 kHz).

![Step response](fig_step.png)

## Two-tone at 16000 updates/s

Power mean over 8 positions of the signal against the update grid, as in the simulation. 'Commanded' is the phase the firmware asked for; 'measured' is CLK0 as captured, with the delay calibrated out.

| Target | Timing | IMD3 commanded | IMD3 measured | + projection: commanded | measured | IMD5 measured | Phase error rms |
|---|---|---|---|---|---|---|---|
| PLL | uniform | -42.5 dBc | -42.6 dBc | -46.7 dBc | -46.8 dBc | -46.0 dBc | 4.0 mrad |
| PLL | nullsync | -47.4 dBc | -47.4 dBc | -50.0 dBc | -50.0 dBc | -49.6 dBc | 4.0 mrad |
| MS | uniform | -42.5 dBc | -42.5 dBc | -46.7 dBc | -46.7 dBc | -46.0 dBc | 4.8 mrad |
| MS | nullsync | -47.4 dBc | -47.4 dBc | -50.0 dBc | -50.0 dBc | -49.7 dBc | 4.2 mrad |

Simulation (docs/02, ideal envelope) at 16 kS/s: standard −42.5 dBc, projection −46.7 dBc, null-synchronous + projection −50.0 dBc.

![imd](fig_imd.png)

![spectrum](fig_spectrum.png)

![phase_error](fig_phase_error.png)

## Files

- `results.json`: all numbers
- `raw.npz`: every capture with its schedule (re-analyse with `tools/qt_analysis.py`)
