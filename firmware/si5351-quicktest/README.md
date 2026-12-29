# Si5351 quick test

Can an Si5351 follow the phase updates of the polar transmitter? This firmware for the Raspberry Pi Pico 2 and a
PC program answer that in one evening, with an Si5351 module, a breadboard and a few resistors. The Pico measures
everything itself: no oscilloscope or spectrum analyser is needed.

> **Result (20 December 2026): it can** ([the numbers](#the-result)). The replacement 25 MHz breakout passed two full
> Pico 2 runs with firmware `0.1.0-diag-i2c1`. Reinitializing I²C1 after PIO releases the pins restored immediate
> register readback. At 16,000 updates/s, IMD3 derived from the measured phase reached about −50 dBc with
> null-synchronous timing and envelope projection.
> [First run](../../measurements/quicktest-20261219-154715/report.md) ·
> [Repeat after a Pico restart](../../measurements/quicktest-20261219-194731/report.md). At 24,000 updates/s it reached
> about −57 dBc on [all four bands](../../measurements/four-band-20261220/report.md).

## What it answers

1. **I²C clock:** up to which clock does the Si5351 take update writes without errors? The datasheet allows
   400 kHz. The transmitter needs about 1 MHz for 16 000 updates per second.
2. **Update behaviour:** does the Si5351 apply a multi-byte update all at once, or byte by byte? How long after the
   last byte does CLK0 change, and how fast does it settle?
3. **Phase accuracy:** does CLK0 follow the commanded phase of a two-tone signal? Which IMD3 does the measured phase
   give, compared with the simulation? At 16 kS/s the simulation gives −42.5 dBc (standard) and −50.0 dBc
   (null-synchronous with projection), see [docs/02](../../docs/02-polar-simulation.md).

## How it works

- **Deterministic I²C:** the PIO plays a precomputed I²C waveform with 5 steps per bit. Every update therefore
  starts on a known clock cycle, as it will in the transmitter. Set-up and read-back use the I²C1 hardware block at
  100 kHz.
- **The Pico as a phase meter:** a second PIO state machine samples CLK0 (and SCL) at 150 MS/s. Both state machines
  start in the same clock cycle, so every sample has a known place in the schedule.
- **Analysis on the PC:** the program demodulates the 1-bit samples into the phase of CLK0. Its window is 750
  samples (5 µs), exactly 71 periods of 14.2 MHz, so the sampling pattern cancels. It then compares the phase with
  the commanded one, fits delay, settling and crystal offset, and computes the IMD of the measured phase in the
  same way as the simulation.
- **Byte order test:** two steps of equal size, one inside an interval of the integer part P1 and one across a P1
  boundary. If the Si5351 applies each byte as it arrives, the step across the boundary overshoots by 1–2 kHz
  for one byte time. The fit then sees an update about 20 µs early. If it applies the update all at once, both steps
  give the same delay.

![Computed, not measured: a step across a P1 boundary at 1 MHz I²C](../../docs/figures/quicktest-p1-step.svg)

The figure shows why this matters: with P1 changed first, the frequency would lie 2.3 kHz off for the length of a byte.
It would not have ended polar, as the firmware can take the intermediate steps into account.

## The result

Measured on 18 to 20 December 2026 ([reports](../../measurements/)). The first module did not lock its PLL. The second
one answered all the questions, and its phase does what was computed:

![IMD3 of the phase over the update rate, computed and measured, and on all four bands](../../measurements/phase-path.png)

- **I²C clock:** every update read back correctly up to 3.75 MHz, none at 4.286 MHz. The transmitter needs about 1 MHz;
  the datasheet allows 400 kHz.
- **Update:** the chip applies it at once, across a P1 boundary as well.
- **Speed:** the output settles in under 2 µs.
- **IMD3 of the measured phase**, with the envelope from the model: −50.0 dBc at 16 000 updates/s, as simulated, and
  ≈ −57 dBc at 24 000/s on all four bands.

The assembled board has to confirm this with its own bus and reference. The envelope stage under load and the
transmitter's output are still to be measured.

## Parts

| Part | Qty | Price (Dec. 2026, approx.) | Note |
|---|---|---|---|
| Raspberry Pi Pico 2 (RP2350) with pin headers | 1 | 5–8 € | a Pico 2 W works for this test, but the board takes the Pico 2 without W (its GPIO23 switches the Pico's converter): buy that one, e.g. the Pico 2 H (SC1632) with the headers fitted |
| Si5351A module, 25 or 27 MHz crystal | 1, better 2 | 2–6 € (no-name), ≈ 11 € (Adafruit 2045) | two different modules show the spread; see notes |
| Breadboard and jumper wires (male–male) | 1 set | 5–8 € | |
| Resistors 2.2 kΩ (2), 4.7 kΩ (2), 100 Ω (1) | | < 1 € | or an assortment, ≈ 5 € |
| Micro-USB cable that carries data | 1 | ≈ 3 € | charge-only cables do not work |
| *Optional:* receiver for 14.2 MHz | | | only to listen; the test does not need it |

Without the receiver, about 15–25 €.

## Wiring

![A Raspberry Pi Pico 2 and a purple 25 MHz Si5351 module, wired point to point with solid wire, the resistors
soldered into the wires, the USB cable on the right](bench.jpg)

*The test as built for the measurements of 18–20 December 2026: the module right under the Pico, wired with solid
wire instead of a breadboard.*

| Pico 2 pin | Signal | Module pin | Extra parts |
|---|---|---|---|
| 36 (3V3 OUT) | 3.3 V | VIN or 3V3 | |
| 38 (GND) | ground | GND | |
| 3 or 8 (GND) | ground, a second wire | GND | right beside the CLK0 wire |
| 4 (GP2) | SDA | SDA | 2.2 kΩ from SDA to 3.3 V |
| 5 (GP3) | SCL | SCL | 2.2 kΩ from SCL to 3.3 V |
| 6 (GP4) | CLK0 input | CLK0 | 100 Ω in series, right at the CLK0 pin of the module; at GP4, 4.7 kΩ to 3.3 V and 4.7 kΩ to GND |

![Wiring of the Si5351 quick test on a breadboard](../../docs/figures/quicktest-wiring.svg)

- Power the module from the Pico's 3.3 V, not from 5 V.
- **Ordinary wires are enough**, no coax: jumper wires with pins, or solid wire of 0.5–0.6 mm. At 14.2 MHz a wire
  of 10 cm is a two-hundredth of the wavelength, and the Pico only needs clean logic levels. Bare stranded ends
  make loose contacts in a breadboard.
- Keep the wires short, especially SDA, SCL and CLK0 (under 10 cm).
- **The return counts as much as the signal.** The second ground wire (Pico pin 3 or 8, next to GP2–GP4) runs right
  beside CLK0, so the loop of signal and return stays small. The two wires may be twisted together.
- **Keep CLK0 apart from SDA and SCL;** do not bundle the three. CLK0 runs during the I²C test, and its edges
  coupling into SCL cause errors that are not the Si5351's (see [Notes](#notes) if 1 MHz fails).
- **The 100 Ω resistor sits at the module.** The wire (≈ 100 nH) and the input of GP4 (≈ 10 pF) ring near 150 MHz
  at every edge of CLK0. Their impedance is ≈ 100 Ω, so the resistor damps the ringing, and the slower edge on the
  wire couples less into SDA and SCL.
- The two 4.7 kΩ resistors hold GP4 at half the supply. Modules with a capacitor in series with the output
  (AC-coupled) need this. For DC-coupled modules it does no harm.
- The 2.2 kΩ pull-ups make 1 MHz possible. Pull-ups already on the module (often 10 kΩ) may stay.

## Firmware onto the Pico

**From the browser:** the [web flasher](https://technikweber.github.io/OpenShortWave/flash/) (Chrome, Edge or
another Chromium browser on a desktop) restarts the Pico into BOOTSEL, writes the firmware onto the drive after
checking that it is a Pico 2, and asks the firmware for its version afterwards.

**By hand:**

1. Download `osw-si5351-quicktest-<version>.uf2` from the
   [releases](https://github.com/TechnikWeber/OpenShortWave/releases) (`SHA256SUMS` holds the checksum). A build
   of every commit is under *Actions* → the latest *tests* run → *Artifacts* → `si5351-quicktest-uf2`. Or build it
   yourself, see below.
2. Hold the BOOTSEL button on the Pico, plug in the USB cable, release the button. A drive called `RP2350` appears.
   A Pico that already runs this firmware restarts into BOOTSEL when a program opens its serial port at 1200 baud.
3. Copy the `.uf2` file onto that drive. The Pico restarts with the quick-test firmware.

A release is made by pushing a tag `si5351-quicktest-vX.Y.Z` that matches `OSW_FW_VERSION` in `CMakeLists.txt`;
the *web page and release* workflow builds the firmware, attaches it to the release and updates the web flasher.
Every other run of that workflow (for the 3D view of the board, for instance) keeps the firmware of the latest
release in the web flasher.

## Running the test

From the repository root:

```sh
python3 -m venv .venv
.venv/bin/pip install numpy matplotlib pyserial
.venv/bin/python tools/osw_quicktest.py
```

The program finds the Pico by itself and runs every test. This takes a few minutes. It then writes a report to
`measurements/quicktest-<date>-<time>/`: `report.md` with figures, `results.json`, and the raw captures in
`raw.npz`. `--quick` runs a shorter plan (about a minute), and `--port /dev/ttyACM0` chooses the port.

- **Linux:** your user needs access to the serial port. On Fedora run `sudo usermod -aG dialout $USER`, then log
  out and in again.
- **Without hardware:** `--demo` runs the whole program against a synthetic Si5351, so you can see what the
  report looks like. Demo reports are marked as such and are not measurements.

**Sharing the results:** commit the measurement folder, or send it. The raw captures allow a new analysis later.

## Single commands

Any serial terminal works; the baud rate does not matter on USB. Example:
`.venv/bin/python -m serial.tools.miniterm /dev/ttyACM0`. Every command ends with `OK` or `ERR <reason>`; results
are JSON lines.

| Command | What it does |
|---|---|
| `help` | list of commands |
| `info` | firmware version, system clock, pins |
| `scan` | I²C addresses found; the Si5351 answers at 96 (0x60) |
| `init xtal=25000000 f=14200000 target=pll` | set up the Si5351: CLK0 at 14.2 MHz. `target=pll` varies the PLL, `target=ms` the output divider |
| `status` | status register of the Si5351 (SYS_INIT, loss of lock). `0x41`, and about one time in fifty `0xC1`, is normal here: this firmware leaves PLL B unset ([measured](../../measurements/sys-init-20261220/report.md)) |
| `freq` | measures CLK0 with the Pico over 10 ms |
| `i2ctest speed=1000000 n=200` | random update writes at this clock, each read back |
| `run pattern=twotone rate=16000 timing=nullsync` | plays the two-tone phase pattern without end |
| `stop` | ends `run` |
| `carrier` | plain carrier again |
| `stream …`, `steps …` | capture one period (binary output, used by the PC program) |
| `reg r=0 n=1`, `regw r=3 v=254` | read or write Si5351 registers |

**Listening to it:** after `run`, tune a receiver to 14.200 MHz USB and place a short wire from CLK0 near its
antenna input. Do not connect CLK0 to the receiver or to an antenna directly. You hear the phase part of the
two-tone signal without the envelope. It sounds rough and is a few kHz wide; that is expected. The PA supply will
add the envelope in the transmitter.

## Building

Needs [pico-sdk](https://github.com/raspberrypi/pico-sdk) 2.3.1 and `arm-none-eabi-gcc`:

```sh
cmake -S firmware/si5351-quicktest -B build -DPICO_SDK_PATH=/path/to/pico-sdk
cmake --build build                  # -> build/osw_si5351_quicktest.uf2
```

Tests on the PC (also run by the CI):

```sh
make -C firmware/si5351-quicktest/test check     # register arithmetic, I²C waveform, schedules
.venv/bin/python tools/test_qt_analysis.py       # analysis with synthetic captures
```

## Notes

- **1 MHz is outside the datasheet.** Many radios run the Si5351 like this; the test shows how far your module
  goes.
- **If 1 MHz fails, check the wiring first.** Without 1 MHz the program runs the phase tests at 400 kHz and
  7000 updates per second, and the whole report gets worse. In a serial terminal:
  `init xtal=25000000 f=14200000 target=pll` (`xtal=27000000` for a 27 MHz crystal), pull the CLK0 wire, then
  `i2ctest speed=1000000 n=200`. If the errors are gone, crosstalk from CLK0 caused them, not the Si5351: shorten
  the wires and move CLK0 further away from SDA and SCL.
- **Modules differ.** Some carry an MS5351M, a compatible chip from another maker, and some a 27 MHz crystal. The
  test detects the crystal by itself. Please note the marking on the chip together with the report.
- **The Adafruit board** has a voltage regulator and level shifters on SDA and SCL. They may limit the I²C clock.
  That is worth knowing, and a no-name module may get further.
- **Byte order:** the transmitter firmware can model updates that are applied byte by byte, so this result changes
  the firmware, not the decision for polar.

## Files

```
bench.jpg            the test as built (18 December 2026)
src/main.c           commands over USB
src/hw.c             Pico 2: pins, I²C1, PIO waveform and sampler, DMA
src/si5351_regs.c    frequency plans and register values (AN619)
src/i2c_wave.c       I²C transfers as a PIO waveform
src/sched.c          update schedules: closed phase loop, null-synchronous timing
src/cmdcfg.c         command arguments and JSON output
test/                PC tests of the parts above, sched_dump for the analysis tests
../../tools/         osw_quicktest.py (test plan and report), qt_analysis.py, test_qt_analysis.py
```

Licence: [MIT](../../LICENSE).
