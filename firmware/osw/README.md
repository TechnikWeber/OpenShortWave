# OSW transceiver firmware

The firmware of OSW v0.3 on its Raspberry Pi Pico 2 (RP2350): operation, tests, calibration and diagnosis in one
firmware. Everything the radio can check about itself can be started from a computer over USB, so that a test
program (or Claude, with the radio on USB and a dummy load) can work through the bring-up from the command line.

Licence: [MIT](../../LICENSE). Only permissive libraries: pico-sdk (BSD-3), TinyUSB (MIT), LVGL (MIT, in
[`lib/lvgl`](lib/lvgl/README.md)); later FreeRTOS (MIT), ft8_lib (MIT) and CMSIS-DSP (Apache-2.0). Code from GPL
projects is not taken over. The fonts of the display are converted from DejaVu (its free licence:
[`src/gui/LICENSE_DEJAVU`](src/gui/LICENSE_DEJAVU)).

**[→ The firmware in the browser](https://technikweber.github.io/OpenShortWave/sim/)**: the receive screen on an
invented band, with the console ([Simulator](#simulator)).

## Milestones

| | Content | Status |
|---|---|---|
| **M0** | skeleton: console, synthesizer, relays, housekeeping, controls, settings, CAT, the transmit protection as logic; the six screens (receive with spectrum and waterfall, bands, transmit, FT8, CW, self-test); the receive DSP (filters, AGC, SSB, CW, AM, FM); simulator on the PC and in the browser, with sound | **this firmware** (23 December 2026); runs on the bench Pico 2 with the Si5351 module |
| M1 | bring-up of the board without transmitting; receiver: the codec driver, the receive DSP on the board, I/Q calibration, S-meter, display and touch, USB audio | the drivers for codec, display and touch and the USB sound card are written and compiled by the CI; the test on the board comes when it is built |
| M2 | transmitting, safely: envelope PWM, the Si5351 phase path through a PIO, the protection on the hardware, tuning carrier, test transmissions | written 24 December 2026 ([The transmitter](#the-transmitter)): the PC tests transmit end to end on the simulated board, the CI compiles it for the board; the bench test of the PIO's frames and the first transmission on the board come next |
| M3 | version 1.0: all calibrations, the guided self-test on the radio, the workshop page | |
| M4 | FT8/FT4 in the radio, CW decoder, AM/SAM/FM | |
| M5 | the ideas list (WSPR, antenna analyser, …) | |

Every transmit request (PTT, a button with PTT, the key, CAT, the tuning carrier, a test from the console) goes to
the transmit protection, which gives its verdict (`tx check` shows it) and owns the sequence; in receive the transmit
outputs stay in their safe state (PA_EN_N high, both inputs of the envelope half bridge low).

## Layout

| Folder | What |
|---|---|
| `src/core/` | everything without hardware, tested on the PC: Si5351 plans, bands, the 25 W limits from `sim/pa`, the transmit protection and its fast checks per sample (`txguard.c`, `txfast.c`), controls, console, settings, event log, radio state, CAT |
| `src/app/` | the application on top of a hardware interface (`hal.h`): synthesizer, port expander and housekeeping ADC, flash store, self-test, the commands, the receiver's spectrum, S-meter and audio (`rx.c`), the transmitter (`tx.c`: the chain's sources, the keyer, the bus of the Si5351, the PTT watchdog), the USB sound card without the USB stack (`uac.c`) |
| `src/dsp/` | signal processing without hardware, the same on core 1 and on the PC: FFT and spectrum, the receive DSP (`rxdsp.c`), the transmit chain (`txdsp.c`) and the PIO program that writes the Si5351 for it (`sipio.h`), the rate converters of the USB sound card (`resamp.c`), level and tone of a stretch of audio (`meter.c`) |
| `src/gui/` | the display (LVGL): `gui.c` switches the screens and holds what they share (`gui_kit.h`: status line, keys, frequency, S-meter, sheets, the band tiles, the keypad, the menu), one file per screen (`scr_rx.c`, `scr_tx.c`, `scr_ft8.c`, `scr_cw.c`, `scr_test.c`), the spectrum and waterfall OSW draws itself (`wfall.c`), the fonts, `lv_conf.h` (the settings of LVGL) |
| `platform/rp2350/` | `hal.h` on the Pico 2: USB, I²C, ADC, flash, both cores; the transmitter's PWM, PIO, ADC stream and trip interrupt (`txhw.c`), the codec (`codec.c`, `i2s.pio`), the display (`lcd.c`) and its touch (`touch.c`), LVGL on the board (`gui_rp2350.c`), the sound card on TinyUSB (`usb_audio.c`) |
| `platform/host/` | `hal.h` with simulated devices: the tests, the simulator `osw_sim`, the display in a frame buffer, the invented band of the receiver (`simband.c`), the transmitter's hardware (the PWM, the PIO's frames into the Si5351, the stage into an antenna, the detectors) |
| `platform/web/` | the simulator in the browser (Emscripten); its page is [`web/sim`](../../web/sim) |
| `lib/lvgl/` | LVGL 9.6.1, the parts OSW uses ([what was left out, and how to update it](lib/lvgl/README.md)) |
| `test/` | the PC tests |
| `tools/gen_limits.py` | writes `src/core/limits25_tab.c` from `sim/pa/results/limits25.json`; the CI checks that it is current |
| `tools/ui_mockup.py` | the mockup of the planned screens in `docs/ui` ([The display](#the-display)) |
| `tools/gen_fonts.py` | writes `src/gui/fonts.c` from the DejaVu fonts of matplotlib (Pillow): the sizes and characters the screens use |

Core 0 runs USB, the console, CAT, the housekeeping, the settings and the display; core 1 runs the 1 kHz tick of the
transmit protection and reads the encoder, and between the ticks the transmit chain and the receiver; the
transmitter's fast checks interrupt it every 8 µs. The watchdog (1 s) is fed only while core 1 ticks.

## Building

The firmware, with pico-sdk 2.3.1 and the Arm GNU toolchain:

```sh
cmake -S firmware/osw -B build/osw -G Ninja -DPICO_SDK_PATH=/path/to/pico-sdk
cmake --build build/osw                     # build/osw/osw.uf2
cmake -S firmware/osw -B build/osw-bench -G Ninja -DPICO_SDK_PATH=/path/to/pico-sdk -DOSW_BENCH=ON
cmake --build build/osw-bench               # build/osw-bench/osw-bench.uf2
```

The CI builds both on every push (workflow `tests`, job `transceiver-pico`; artifact `osw-firmware-uf2`).

The bench build is for the Pico 2 of the [Si5351 quick test](../si5351-quicktest/): the Si5351 module on GP2 (SDA) and
GP3 (SCL), nothing else. GP2 and GP3 are the display pins of the board, so the board needs the normal build.

The tests and the simulator on the PC need only a C compiler and CMake:

```sh
cmake -S firmware/osw -B build/osw-host -G Ninja -DOSW_HOST=ON
cmake --build build/osw-host
build/osw-host/osw_tests            # or: ctest --test-dir build/osw-host; osw_tests <group> runs one group
build/osw-host/osw_sim              # the console with simulated devices; --bench: only the Si5351
build/osw-host/osw_sim --gui        # with the display: gui commands, gui shot writes a PNG
```

The simulator for the browser needs [Emscripten](https://emscripten.org/) (the CI uses 7.0.5):

```sh
emcmake cmake -S firmware/osw -B build/osw-web -DOSW_HOST=ON -DOSW_WEB=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/osw-web         # osw_web.js and osw_web.wasm: copy them into web/sim
python3 -m http.server -d web       # then http://localhost:8000/sim/
```

On Windows, Smart App Control blocks programs it does not know, and with them freshly built test programs; then the
CI runs them (job `transceiver`, with the address and undefined-behaviour sanitizers as well). The same goes for a
local build of the firmware: the pico-sdk builds its helpers picotool and pioasm itself.

## Flashing

Hold BOOTSEL while plugging the Pico in and copy the `.uf2` onto the drive that appears. A Pico that runs this
firmware (or the quick test) goes into its boot loader by itself when a program opens one of its serial ports at
1200 baud, or after `reboot bootsel`; `python tools/osw.py flash osw-bench.uf2` does all of it (it checks that the
file is for the RP2350, waits for the drive, copies, and asks the new firmware for its version and self-test).

The settings and the calibration stay when a new firmware is flashed: they live in four flash sectors 64 KiB below
the end of the flash, each block twice (the newer valid copy is loaded, a save overwrites the older one).

## USB

Two serial ports: the **console** (the first, e.g. COM5 or /dev/ttyACM0) and **CAT** (the second). The serial
number starts with `OSW-`. Any terminal works; the baud rate does not matter, except 1200.

CAT speaks a subset of the Kenwood TS-480 protocol (ID FA FB FR FT MD IF TX RX PS AI PC KS SM FW NB NR RA PA): in
WSJT-X or flrig choose the TS-480 on the second port. Transmitting over CAT passes the protection like any other
source.

A **sound card** (USB Audio Class 2; Windows 10 and 11, Linux and macOS have the driver): the PC's microphone "OSW
transceiver" is the receiver's audio before the volume, as WSJT-X wants it, its speaker the radio's transmit audio,
both at 48 kHz, 16 bits, one channel. The radio converts between its 15.625 kHz and 48 kHz (`src/dsp/resamp.c`: flat
to 4 kHz within 0.1 dB, every spur of a tone 60 dB down) and follows the PC's clock in the direction to the radio:
the PC's 48 kHz may be some hundred ppm off the radio's, so a slow loop (about 10 s) trims the converter to hold
16 ms in a ring (`src/app/uac.c`). Towards the PC the radio's clock leads, and TinyUSB sends 47, 48 or 49 samples a
millisecond. `usb status` shows both streams, the PC's clock against the radio's, the level of the PC's audio and its
strongest tone; `usb tone 1000` sends a tone to the PC instead of the receiver (-12 dBFS, the receiver's level with
the AGC: for setting the PC's input), `usb monitor on` plays the PC's audio on the loudspeaker. The bench build has
the sound card as well, without a codec: silence or the tone to the PC, the PC's audio measured. A transmission
keyed by CAT sends the PC's audio while the PC plays (and in DIGU and DIGL always), and ends when the PC has said
nothing for a second (the PTT watchdog, [The transmitter](#the-transmitter)).

## The console

One command per line; `help` lists everything, `help` with a group name (or the group name alone) its commands.
Arguments are words or `key=value`; double quotes keep spaces together.

```text
osw> freq 7.074M
osw> si status
osw> json on
{"cmd":"si.status","data":{"present":true,"status":1,...},"ok":true}
```

After `json on` every answer is one line of JSON (`{"cmd":…,"data":{…},"ok":true}`, or `"ok":false` with
`"error"`), and `events on` adds lines such as `{"event":"key","data":{…}}` when a control is used, the tuning changes
or a transmission starts, ends, trips or is refused. Every received line counts as the host's heartbeat, which the
test transmissions need.

| Group | Commands |
|---|---|
| (top) | `info`, `status`, `post` (self-test), `reboot [bootsel]`, `freq`, `mode`, `band`, `vfo`, `split`, `step`, `rit`, `lock`, `time` (UTC, for FT8 and the clock), `events` |
| `rx` | `status` (S-meter in dBm, filter, DSP, the AGC's gain, the IF), `filter [<Hz>]`, `agc`, `nr [0-3]`, `nb`, `anf` (noise reduction, noise blanker, automatic notch), `sql [off|<dBm>]` (the squelch, the loudspeaker only), `vol [<0-100>]`, `mute`, `pitch [<Hz>]` (CW), `iq [gain=] [phase=]` (the I/Q correction of the band in use), `iqcal [f=<Hz>] [apply]` (measure it on a steady carrier, [The receiver](#the-receiver)), `smcal <dBm> [f=<Hz>]` (the S-meter of the band on a carrier of known level), `audio [ms=]` (the audio's level and its strongest tone), `avg [<n>]`, `spec [n=] [span=]` (the spectrum around the receive frequency, with its peak) |
| `gui` | `status`, `screen [receive\|transmit\|ft8\|cw\|selftest]`, `tap x= y=`, `touch x= y=\|up`, `key <1-6>` (a soft key of the screen), `pick <n>` (an item of the open sheet), `close`, `shot [file=] [stream]` (screenshot: the board sends it in JSON, the simulator writes a PNG or with `stream` sends it as the board does) |
| `si` | `status`, `init`, `rx <f>` (LO, CLK0 = 4 × f), `tx <f>` (plans CLK2), `clk2 on\|off`, `reg r= [v=]`, `offset` |
| `hk` | `read`: supply, PA current and temperature, V_ENV, detectors, microphone, jacks, buttons, JP203, encoder |
| `i2c` | `scan [bus=main\|si]`, `read a= r= [n=]`, `write a= r= d=` (not the port expander: its relays belong to the protection) |
| `relay` | `show`, `test` (clicks every relay once with readback, receive only) |
| `keys` | `show`, `map <control> <gesture> <action>`, `actions`, `inject`, `turn` (the knob, for what it does), `defaults` |
| `set` | `show`, `<name> [<value>]` for each setting, `save`, `load`, `defaults` |
| `cal` | `show` (with the I/Q correction and the receive level per band), `xtal <ppb>`, `zero` (detector offsets), `save`, `defaults` |
| `codec` | the board: `status` (peaks of I and Q at the ADC, the load of core 1, overruns), `swap on\|off` (I and Q swapped: the spectrum mirrored), `tone <Hz>\|off` (a test tone to the headphones and the loudspeaker) |
| `sim` | the simulator only: `iq [gain=] [phase=]` (the detector's I/Q error), `carrier [<Hz>\|off] [dbm=]` (a steady carrier at the antenna) |
| `usb` | the board: `status` (both streams, the ring's fill, the PC's clock against the radio's in ppm, the PC's level and strongest tone), `tone <Hz>\|off` (a test tone to the PC), `monitor on\|off` (the PC's audio to the loudspeaker) |
| `lcd` | the board: `status`, `turn on\|off` (the picture by 180°), `rgb on\|off` (red and blue swapped), `invert on\|off`, `clock <MHz>` (SPI), `light <0-100>`, `reset` (the controller's reset through GPIO1 of U1003, its start and the picture again); `set save` keeps the first three |
| `touch` | the board: `status` (raw values, pressure, the point on the screen), `cal x0= x1= y0= y1= [swap]` (from the raw values at the left, right, top and bottom edge; `cal save` keeps it) |
| `tx` | `status` (the protection, the chain, the meters, the hardware's counters), `check [f=] [src=]` (would the protection allow it, and if not why), `clear` (a latched fault), `arm [on\|off]`, `tone [hz=] [w=]`, `twotone [w=]`, `carrier [w=]` (test transmissions, armed and with the heartbeat), `stop`, `cfg [si_lat=] [env_lead=] [interval=] [nullsync=] [project=] [alc=] [null_thr=] [edge_ms=]` (the chain's timing, for the bench) |
| `cw` | `send <text>` (# the callsign, `<AR>` a prosign), `stop`, `status`, `mem [<1-4> [<text>]]`, `play <1-4>` |
| `log` | `show` (event log, kept across resets), `clear`, `bb [dump] [release]` (black box) |
| `cat` | `status`, `send <commands>` (runs CAT commands here and shows the reply) |

The power-on self-test (`post`) checks the Si5351 and its lock, the port expander and the relay readback, the
housekeeping ADC, the supply (9–17 V), V_ENV (below 0.5 V), the PA temperature, the codec, the touch bridge, core 1,
the flash layout and the chip temperature. On the bench build the devices of the board are skipped.

## Test program

`tools/osw.py` drives the console in JSON; a radio needs pyserial, the simulator nothing but Python:

```sh
python tools/osw.py check                    # the bring-up checks, report in measurements/osw-check-<date>/
python tools/osw.py cmd "si status"          # one command and its answer
python tools/osw.py shell                    # type commands, answers in JSON
python tools/osw.py flash build/osw.uf2      # boot loader over USB, copy, wait for the firmware
python tools/osw.py shot [screen.png]        # a screenshot of the display as a PNG; --wait: one at each press of
                                             # the control with the action screenshot (screen-001.png, ...)
python tools/osw.py check --sim build/osw-host/osw_sim [--bench]
```

`check` asks for the firmware and runs the self-test, scans both I²C buses, tunes the synthesizer to eleven
frequencies across the receive range (each locked, with an even divider and the VCO within 600–875 MHz), steps twenty
times across 20 m without a PLL reset, reads the sensors at rest, clicks the relays with readback, asks the transmit
protection for its refusals and tries CAT and the encoder. It writes `report.md` and `results.json` with every command
and answer. The CI runs it against `osw_sim` for the board and the bench (artifact `osw-sim-report`).

`shot` needs no frame buffer on the board: it has the screen drawn once more and sends each band of 20 rows as it
goes to the display, in RGB565 and base64 (`gui shot`, one line of JSON of about 410 kB, a few seconds over USB). The control with the action screenshot does the same as an event when the PC has switched them on
(`events on`); `shot --wait` does that and saves each. A PC that keeps the port open without reading holds the display
for at most 8 s.

## The display

The 4″ display (480 × 320, ST7796S on SPI, the resistive touch through the XPT2046 on the module) gets its screens
from LVGL; the spectrum and the waterfall OSW draws itself, pixel by pixel. The plan is the mockup the owner approved
on 23 December 2026: six screens at the real size, drawn by [`tools/ui_mockup.py`](tools/ui_mockup.py) into
[`docs/ui`](docs/ui) (Pillow and the DejaVu fonts of matplotlib; the signals, call signs and values are invented).
The 3D image at the top of the [README](../../README.md) shows the first of them on the display, and the
[3D view](https://technikweber.github.io/OpenShortWave/3d/) switches between all six.

The six screens exist in the firmware (23 December 2026), as in the mockup, with what milestone M0 has behind them:

- **Receive** (`scr_rx.c`): the status line; the frequency (a tap on a digit makes it the tuning step); the S-meter;
  spectrum and waterfall over 48 kHz with the band plan and the passband, where a tap tunes to the signal and a drag
  moves the band under the finger; the keys BAND, MODE, FILTER and DSP, whose sheets slide in from below, TX (the
  transmit screen) and MENU.
- **Bands** (the key BAND, a button, or the menu): a tile per band and one for the broadcast bands (SWL), each with
  where a tap goes and what the band allows: receive only, the stage not fitted, 11 m locked by JP203, or the power.
  ENTER opens a keypad for any frequency from 2.5 to 33 MHz.
- **Transmit** (`scr_tx.c`): the transmit frequency; meters for power, SWR and the limiter while transmitting; the
  monitor of the own signal (with the calibration of M3); the readings of the PA and the protection's verdict on the
  dial (as `tx check`), or the transmission and what limits its power. MIC picks the transmit audio, PWR the power
  limit of the band; the compressor, the equaliser and VOX come with M3.
- **FT8** (`scr_ft8.c`): puts the radio in DIGU on the band's FT8 frequency; the slot of 15 s by the UTC clock and a
  waterfall of 0 to 3 kHz of the receiver's audio (a row a second, a dotted line where a slot begins), where a tap
  sets the transmit offset. Decoding and transmitting FT8 in the radio (ft8_lib) come with M4; WSJT-X on the PC
  works over CAT and the sound card.
- **CW** (`scr_cw.c`): puts the receiver in CW; the frequency, the S-meter, a spectrum of ±1.5 kHz around the dial with
  the filter on it (from the receiver's I/Q before the channel filter, ten times a second), the text to send and a
  keyboard with CQ, 599 and TU; SEND keys the text (the line then shows what is still to key), ESC clears the text,
  stops the sending, then goes back. The decoder comes with M4.
- **Self-test** (`scr_test.c`): the checks of the start (as the console's `post`), each with its reading, and the
  guided steps after assembly with what each needs; REPEAT runs the checks again, CALIB. calibrates the touch.
- **Touch calibration** (`scr_cal.c`, also MENU: Touch): four crosses near the corners, one after the other. The
  panel's mean raw reading of each tap and the place of its cross give the map by least squares (`touchcal.c`, an
  affine map: it takes a panel turned, mirrored or a little askew); when all taps lie within 8 px of their crosses
  the map holds at once and a tap shows a dot where it lands. SAVE writes it with the calibration, REPEAT starts
  again, BACK goes back to the screen before; leaving without SAVE keeps the calibration as it was. The knob and the
  buttons work as everywhere, so a panel that does not work cannot lock the radio. On the board it needs real taps:
  one from the console (`gui tap`) has no raw reading of the panel.

MENU (also the knob's long press) switches between them. A key whose function comes later says what and when, for
2.5 s. `gui screen <name>` shows one, and the CI keeps a screenshot of each from the [simulator](#simulator)
(artifact `osw-sim-report`).

On the board LVGL draws into two bands of 20 rows, which DMA sends to the ST7796S on SPI0 at 37.5 MHz (16-bit frames,
the high byte first) while the next one is drawn; the touch (XPT2046 behind the SC18IS606) is read 30 times a second.
LVGL's own heap is 64 kB: in the browser, which has 32-bit pointers as the RP2350, the receive screen takes 21 kB and
37 kB with the band sheet open (`gui status`). A change of screen builds the new one from nothing, so all screens share
one memory for their pixels and FFTs (`gk_pool`, 181 kB, the receive screen's spectrum and waterfall being the
largest); the firmware takes 490 of the RP2350's 512 kB of RAM. For the first start of a board, the console has what
may need setting:

- `lcd turn on`, `lcd rgb on`, `lcd invert on` if the picture is upside down, red and blue are swapped or the colours
  are negative; `lcd clock 25` if the picture shows errors (the data sheet's limit is 15 MHz); then `set save`.
- The touch: the guided calibration (MENU, Touch; the knob's long push opens the menu). If the panel is too far off
  even for that: `touch status` while touching the four edges, then `touch cal x0= x1= y0= y1=` with the raw values
  (with `swap` if raw X follows the screen's y), then `cal save`.
- The display controller has no CS line: a reset in the middle of a transfer leaves it some bits out of step. So
  the firmware resets it at every start, through GPIO1 of the touch bridge U1003 (open drain, 10 ms low, then
  120 ms for the controller), and lets each transfer finish before it reboots itself. `lcd reset` does it again
  and redraws the screen.

![The receive screen as the firmware draws it, in the simulator in the browser: 14.200 MHz at S9, spectrum and waterfall with SSB stations, a CW station and a carrier](docs/ui/sim-receive.png)

*The receive screen as the firmware draws it, at its real size: a screenshot of the
[simulator in the browser](https://technikweber.github.io/OpenShortWave/sim/) on the invented 20 m band.*

![Six planned screens of the firmware: receive, transmit, FT8, CW, bands and the self-test](docs/ui/osw-ui-mockup.png)

Each screen has a status line at the top and six soft keys of 44 px at the bottom (CW: the keyboard); everything works
with the knob and the two buttons as well. A dark theme: green marks receive and red transmit, cyan the spectrum, the passband and
what is selected, amber the tuned frequency and warnings. The spectrum and the waterfall come from the receiver's own
FFT; on transmit they show the own signal through the tap of the coupler.

## The receiver

The receive LO runs 12 kHz above the dial (a low IF), so the signal heard stays clear of the detector's DC offset and
its 1/f noise; the I/Q correction keeps the image 24 kHz above the dial out. From the codec's I/Q at 93.75 kHz
(`src/dsp/rxdsp.c`, core 1 on the board):

1. DC removal, then the I/Q correction of the band (gain and phase from the calibration, `rx iq`).
   The noise blanker (`rx nb`) works here, on the whole band before any narrow filter, which would stretch a
   pulse: a sample 13 dB over the band's average power (10 ms, the pulses left out) blanks itself, the 12 samples
   before it (a delay of 16 samples gives that look-ahead) and the 20 after, 0.35 ms per pulse; `rx status`
   counts the pulses.
2. A shift that brings the middle of the passband to 0 Hz, and decimation by 6 to 15.625 kHz (133 taps: flat to
   6 kHz, 80 dB from 9.6 kHz, where aliases would land in the channel).
3. The channel filter: a Kaiser lowpass of half the filter width, 70 dB, up to 511 taps (a 250 Hz CW filter is
   down 100 dB 400 Hz off the dial, the other sideband of SSB 70 dB and more). A new width designs it on core 1 in
   single precision, half the taps (they are symmetric): a fraction of a millisecond, where double arithmetic,
   which core 1 has no unit for, would take milliseconds and a click.
4. The AGC with a look-ahead of 4 ms, so a loud start does not click: fast, mid and slow hang 0.1, 0.3 and 1 s and
   then recover at 60, 25 and 10 dB/s; it brings a signal to −12 dBFS, but lifts nothing weaker than −95 dBm further,
   so the noise of an empty band stays quiet. Off: a fixed gain that puts S9 at −12 dBFS.
5. The demodulator: SSB and CW take the real part after a shift back (CW to its pitch, 600 Hz, `rx pitch`; CWR the
   other way), AM the envelope without its carrier, FM the change of phase (2.5 kHz deviation gives −12 dBFS).
6. Noise reduction and the automatic notch (`src/dsp/anr.c`, `rx nr 1-3`, `rx anf`) on the audio's spectrum:
   frames of 256 samples (61 Hz per bin), half overlapping, under a square-root Hann window both ways. The noise
   per bin is the minimum of the smoothed power, rising by 6 dB/s; the gain a Wiener gain from the a priori SNR,
   decision-directed (Ephraim and Malah), so that the noise left does not warble; steps 1 to 3 let it fall to
   −10, −15 and −20 dB. The notch takes a bin that stays a peak 15 dB over the band's noise, steady within 3 dB,
   for a third of a second: a carrier, which goes with two bins either side (−40 dB, 300 Hz) while it lasts;
   speech moves on sooner, and CW keeps its tone (no notch in CW). Either costs 16 ms of delay.
7. A DC blocker, into a ring of the audio: the loudspeaker gets it times the volume (`rx vol`, the square of
   0..100 %) and the squelch (`rx sql`: open at that S-meter level, closed 3 dB under it after 300 ms, a ramp of
   20 ms either way); FT8 and the USB sound card take it as it is, so they keep hearing the band.

The spectrum and the waterfall get the same I/Q correction, so the images of strong stations leave them as well.

**Measuring the I/Q correction** (`src/dsp/iqcal.c`): a steady carrier 1.5 to 40 kHz from the receive LO, best on
the dial (12 kHz under the LO), so that its image falls where the dial's image does: a signal generator at the
antenna, a broadcast carrier, or, from M2, the radio's own transmitter at low power through the tap (the guided
calibration then measures each band without help). `rx iqcal` takes the strongest carrier in that range, or the one
given with `f=`, and measures for 0.9 s: the DFTs of I and of Q at the carrier, in 40 blocks of 2048 samples with a
Hann window, give Q's gain and phase against I, and with them the correction. It answers with the image without a
correction, with the one in use and with the new one, the carrier's level and the scatter between the blocks;
`rx iqcal apply` takes the correction for the band in use if the measurement is good (no overload, the carrier
steady and 35 dB clear of the noise, the values plausible, the image gone), and `cal save` keeps it. A station at
the image's frequency looks like an error of I and Q; one a few hertz from it turns between the blocks and gives
itself away by the scatter, one within a fraction of a hertz does not: measure on two carriers, or on the radio's
own, if in doubt. The simulator has `sim iq` and `sim carrier` to try it.

**The S-meter** reads the power in the passband against the level that reaches the codec's full scale, −10 dBm at
the antenna as designed. `rx smcal <dBm>` corrects that per band on a carrier of known level (a signal generator,
or from M2 the own transmitter through the tap, whose level coupler25.py gives): the same measurement as `rx iqcal`
gives the carrier's level at the ADC, and the band takes the difference (`cal show`: `smeter_db`; `cal save`).

On the board (`platform/rp2350/codec.c`) the codec's ADC is the I2S master; one PIO state machine reads I and Q and
writes the DAC's samples in the same frame, and DMA keeps both in rings without end. Core 1 takes the new frames
between its 1 ms ticks, in chunks of 1 ms, through steps 1–7, interpolates the audio by 6 back to 93.75 kHz
(`src/dsp/interp.c`: 48 taps, the images 60 dB down) and writes it into the DAC's ring 5.5 ms after the frames it
came from. `codec status` shows the peaks at the ADC and the load of core 1; how much of core 1 the DSP takes is the
first thing to measure on the board (the channel filter of up to 511 taps is the largest part).

`osw_tests rxdsp` checks the filters, both sidebands, the levels of SSB, CW, AM and FM, the AGC on a jump of 60 dB
up and down, noise reduction on speech-like bursts in noise (the pauses at least 7, 10 and 13 dB quieter, the speech
within 1 dB), the notch on a steady carrier alone and under speech (−30 dB or more) and not on speech, the noise
blanker on pulses every 10 ms, the I/Q correction (an error of 10 % and 5° leaves an image at −24 dB; corrected,
under −60 dB) and its measurement (gain to 0.001 and phase to 0.02° on either side of the LO, with a DC offset and noise; a station 7 Hz
from the image is caught by the scatter), and then the receiver on the simulated band through the console: the
carrier on 14.2198 MHz in CW sounds at 600 Hz (`rx audio`), the knob sets volume, filter and RIT, and `rx iqcal`
finds the simulator's detector error of 8 % and 4° and takes the image out of the spectrum, `rx smcal` sets the
S-meter of the band on a carrier 10 dB stronger than claimed, and the squelch closes and opens on it.

## The transmitter

Milestone M2, written 24 December 2026: [`src/app/tx.c`](src/app/tx.c) between the protection
([`src/core/txguard.c`](src/core/txguard.c)) and the hardware ([`platform/rp2350/txhw.c`](platform/rp2350/txhw.c)),
with the chain of [`src/dsp/txdsp.c`](src/dsp/txdsp.c). The PC tests transmit end to end on the simulated board
(`osw_tests tx`); on the board it waits for the first build.

**The chain** (core 1; [docs/02-polar-simulation.md](../../docs/02-polar-simulation.md), the method S3): the audio at
15.625 kHz → SSB: a complex bandpass of the passband (255 taps; AM: the carrier and the audio; FM: the phase; CW and
the tuning carrier: a carrier shaped by the key, edges of 5 ms) → a limiter with a look-ahead of 2 ms → ×5 to
78.125 kHz, the complex envelope. Its phase goes to the Si5351: frames of six bytes rewrite the registers 38–41 of
PLL B every 64 µs, or centred on the envelope's nulls, and a PIO writes them on the Si5351's own bus at 923 kHz
([`src/dsp/sipio.h`](src/dsp/sipio.h); the synthesizer plans the carrier so that the numerator stays in a window of at
least ±8 kHz where only these four registers change). Its magnitude, projected on the phase the Si5351 really runs,
drives the envelope converter: a PWM word every period of 2.6 µs (384.6 kHz, 195 levels, noise-shaped, 20 ns of dead
time at each edge). Words and frames go into two rings, 1.66 ms ahead of the hardware.

**The hardware** (txhw.c): PWM7 on GP14 and GP15 takes its word from a DMA ring of 1024 every period; the PIO takes
the frames' words in batches of what is written; the ADC samples the microphone, FWD and REF in turn at 375 kS/s; an
interrupt every 8 µs on core 1 (PWM6, the highest priority) checks every pair of FWD and REF and sets D = 0 from the
next PWM period when one of these trips:
- REF above the limit for the FWD of the same sample (the protection's table);
- FWD below half of what V_ENV gives into 50 Ω for 6 samples (48 µs), once V_ENV is above 2 V (rule 36 of the
  design: a drive, a stage or a relay that failed);
- the chain late: fewer than 8 PWM words written ahead, or a frame due that is not there.

`hal_lock` leaves the interrupts on, so nothing holds the checks up, and the flash is not written while the
transmitter runs (the write would park core 1).

**The sequence** (the protection owns it): RELAYS: the relays switch, core 0 switches CLK2 on and hands the Si5351's
bus to the PIO; the protection goes on only once CLK2 runs. DRIVE: PA_EN_N low, the chain starts with D = 0 (the
bootstrap of the high side charges). ON: the envelope rises over 5 ms to at most env_peak_v / V_IN, the power the
protection allows (the band's limit, the source's cap, the supply, the heat, the SWR). A release fades out over 5 ms.
RAMPDOWN: D = 0. DRIVE_OFF: the PWM stops (both inputs of the half bridge low) and the last frame puts PLL B back at
the carrier; core 0 takes the bus back once the PIO waits with the bus idle, writes PLL B whole and switches CLK2
off. A frequency change made while transmitting waits for the end.

**Sources:** the microphone's PTT (or a control with PTT) sends the microphone (a high-pass at 100 Hz, then
`set mic_gain`, 10 dB by default); CAT sends the PC's audio while the PC plays into the sound card, otherwise the
microphone; DIGU and DIGL always the PC's audio (`set tx_audio`: 0 so, 1 always the microphone, 2 always the PC; MIC
on the transmit screen). A transmission keyed by CAT ends when the PC has said nothing for a second (no CAT, no
console line, no audio): the PTT watchdog. The tuning carrier (BTN2 long) sends `set tune` (5 W), with the relaxed
SWR trip up to 5.5 W.

**CW:** the key jack takes a straight key or a paddle (`set keyer 0|1|2`: straight, iambic A, iambic B; the dit on
the tip, the dah on the ring; `set wpm`). The first element starts the transmitter; the RF follows the key as much
later as the relays and the drive took (about 10 ms), so no element is cut, while the sidetone follows at once (`set
sidetone`, percent of the volume, at the receiver's pitch). Semi break-in: the transmitter stays on for `set cw_hang`
ms (500) after the last element. PTT or CAT in CW hold it on, and the key keys it. **CW from text:** `cw send
<text>`, the CW screen's SEND and the four memories (`cw mem`, `cw play`, the controls' actions cw_mem1–4; # is the
callsign, `<AR>` a prosign) key at the keyer's speed while the paddles rest; a touch of a paddle ends the text.

**Test transmissions** (`tx arm`, then `tx tone [hz=] [w=]`, `tx twotone [w=]` or `tx carrier [w=]`, at most 5 W)
need a console line at least every 1.5 s and end with `tx stop`. `tx status` shows the protection, the chain (its
kind, the audio, d_peak, FWD, REF, SWR, PEP, V_ENV, the limiter, frames, late words, clamps, trips) and the
hardware's counters (the interrupt's longest run in cycles). `tx cfg` sets the chain's timing for the bench: si_lat
(PIO cycles from a frame's START until the Si5351 takes it), env_lead (PWM periods the envelope leads the phase: the
converter's filter), interval, nullsync, project, alc, null_thr, edge_ms.

**To do on the bench and the board:** the PIO's frames on the bench Pico with the Si5351 module (PLL B follows them,
the I²C at 923 kHz within the Si5351's margin; the receiver or a counter sees the carrier move); on the board the PWM
word's latency (one period or two), si_lat and env_lead against the opposite sideband and the IMD of two tones
through the tap (the guided calibration of M3), the load of core 1 with the chain and the interrupt, then the first
transmissions into a dummy load at rising power.

## Simulator

The firmware also runs on simulated devices: the same application, console and screens, with a simulated codec whose
receiver hears an invented band ([`platform/host/simband.c`](platform/host/simband.c)). SSB stations talk in overs,
CW sends real Morse, FT8 keeps its 15 s slots by the clock, broadcasters fill 41 m in AM, 11 m has FM and AM; the
call signs (Q…) belong to no country, and the levels on 20 m follow the mockup. What you hear is the firmware's own
[receiver](#the-receiver).

- **In the browser:** [technikweber.github.io/OpenShortWave/sim](https://technikweber.github.io/OpenShortWave/sim/),
  compiled to WebAssembly by the workflow `web page and release` on every push and published with the 3D view. The
  mouse is the touch, the wheel or the arrow keys the encoder; BTN1, BTN2 and the encoder's push are buttons below the
  screen, and a console takes every command. The button Sound plays the receiver through the PC's loudspeakers
  (WebAudio, 15.625 kHz), with the radio's volume next to it.
- **On the PC:** `osw_sim --gui`, then for example `gui tap x=340 y=200` (tunes 10 kHz up), `gui key 1` and
  `gui pick 3` (40 m), `gui shot file=screen.png`.
- **In the tests:** `osw_tests gui` draws the screen and checks it pixel by pixel, tunes by tapping and dragging and
  works through the sheets; the CI keeps the screenshots (artifact `osw-sim-report`, folder `screens`).

## The controls

The two buttons and the push of the encoder are freely assignable (the owner's wish of 23 December 2026): each has an
action for a short, a long and a double press, from 33 actions (`keys actions`), PTT included, so the radio can be
used portable without a microphone switch. A control with `ptt_hold` on its short press is a momentary switch: it
transmits while held and has no other gestures. `ptt_toggle` switches on and off with each press, at once (a double
press on that control is ignored).

| | short | long | double |
|---|---|---|---|
| BTN1 | band sheet | mode sheet | — |
| BTN2 | next filter | tuning carrier | — |
| encoder push | tuning step | menu | knob function |

For example `keys map btn2 short ptt_hold`, then `set save`. Turning the encoder tunes by the step, faster when
turned fast (×2, ×5, ×10). The action `knob_fn` changes what it does: frequency, volume (2 % per detent), filter, RIT
(10 Hz per detent), the band's power (1 W per detent; a transmission follows at once), and back; the line under the
frequency says it while it is not the frequency. As the encoder push has a double press, its short press acts 300 ms after the release (a second push
within that is the double press); a radio with saved settings from before keeps its old map until `keys defaults`
and `set save`.

## Settings

`set show` lists them: callsign, locator, language, ITU region, theme, backlight, the fitted PA stages (bit 0 80 m to
bit 3 10/11 m; none until set: no transmitting before that), 11 m (JP203 must be cut as well), the longest
transmission, the power limit per band (25 W at most, 11 m included), the tuning carrier, the controls, the encoder,
the keyer (`keyer` 0 straight, 1 iambic A, 2 iambic B; `wpm`), the transmit audio (`tx_audio`), the microphone's
gain (`mic_gain`, dB), the CW hang (`cw_hang`, ms) and the sidetone (`sidetone`, percent of the volume); the CW
memories with `cw mem`.
The VFOs and the mode are kept with `set save` too. The calibration is kept apart: `set defaults` leaves it alone.
