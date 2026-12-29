# OSW transceiver firmware

The firmware of OSW, for the 25 W and the 5 W board, on their Raspberry Pi Pico 2 (RP2350): operation,
tests, calibration and diagnosis in one firmware ([Two boards](#two-boards)). Everything the radio can check about
itself can be started from a computer over USB, so that a test program (or Claude, with the radio on USB and a dummy
load) can work through the bring-up from the command line.

Licence: [MIT](../../LICENSE). Only permissive libraries: pico-sdk (BSD-3), TinyUSB (MIT), LVGL (MIT, in
[`lib/lvgl`](lib/lvgl/README.md)), ft8_lib (MIT, the FT8 and FT4 protocols, in [`lib/ft8_lib`](lib/ft8_lib/README.md)); later
perhaps CMSIS-DSP (Apache-2.0). No operating system: core 0 runs in short cooperative steps, core 1 the tick and the
DSP (FreeRTOS would need a stack for each task and a port for the PC tests and the browser, and nothing needs it).
Code from GPL projects is not taken over. The fonts of the display are converted from DejaVu (its free licence:
[`src/gui/LICENSE_DEJAVU`](src/gui/LICENSE_DEJAVU)). Their notices, which the licences of the Pico SDK, TLSF and
the fonts ask a binary to carry, are in [THIRD_PARTY_NOTICES.txt](../../THIRD_PARTY_NOTICES.txt): `CMakeLists.txt`
builds the file into the firmware, the console command `licences` prints it, and the releases and the web pages carry
it. A new library adds its notice there.

**[→ The firmware in the browser](https://technikweber.github.io/OpenShortWave/sim/)**: the receive screen on an
invented band, with the console ([Simulator](#simulator)).

## Milestones

| | Content | Status |
|---|---|---|
| **M0** | skeleton: console, synthesizer, relays, housekeeping, controls, settings, CAT, the transmit protection as logic; the six screens (receive with spectrum and waterfall, bands, transmit, FT8, CW, self-test); the receive DSP (filters, AGC, SSB, CW, AM, FM); simulator on the PC and in the browser, with sound | **this firmware** (23 December 2026); runs on the bench Pico 2 with the Si5351 module |
| M1 | bring-up of the board without transmitting; receiver: the codec driver, the receive DSP on the board, I/Q calibration, S-meter, display and touch, USB audio | the drivers for codec, display and touch and the USB sound card are written and compiled by the CI; the test on the board comes when it is built |
| M2 | transmitting, safely: envelope PWM, the Si5351 phase path through a PIO, the protection on the hardware, tuning carrier, test transmissions | written 24 December 2026 ([The transmitter](#the-transmitter)): the PC tests transmit end to end on the simulated board, the CI compiles it for the board; the bench test of the PIO's frames and the first transmission on the board come next |
| M3 | version 1.0: all calibrations, the guided self-test on the radio, the workshop page | written 24 December 2026: the calibrations through the coupler's tap and with meters, the check of the windings ([Calibration](#calibration)), the guided self-test on the radio, the monitor, compressor, equaliser and VOX, four voice memories ([The transmitter](#the-transmitter)), sixteen memory channels with a scan, the settings screen ([The display](#the-display)); the PC tests run all of it on the simulated board; the workshop page and a front panel in the browser ([In the browser](#in-the-browser-the-front-panel-and-the-workshop)), tried on the simulator |
| M4 | FT8/FT4 in the radio, CW decoder, AM/SAM/FM | the CW decoder and SAM written 24 December 2026 ([The receiver](#the-receiver)); FT8 in the radio written 24 December 2026, receiving and transmitting, with the QSO sequence and the QSO log ([FT8 in the radio](#ft8-in-the-radio)); FT4 the same day ([FT4](#ft4)) |
| M5 | the ideas list (WSPR, antenna analyser, …) | the WSPR beacon and the antenna analyser written 24 December 2026 ([The WSPR beacon](#the-wspr-beacon), [The antenna analyser](#the-antenna-analyser)); SSTV written 28 December 2026: receiving, painting, the kept pictures and sending ([SSTV in the radio](#sstv-in-the-radio)) |

Every transmit request (PTT, a button with PTT, the key, CAT, the tuning carrier, a test from the console) goes to
the transmit protection, which gives its verdict (`tx check` shows it) and owns the sequence; in receive the transmit
outputs stay in their safe state (PA_EN_N high, both inputs of the envelope half bridge low).

## Layout

| Folder | What |
|---|---|
| `src/core/` | everything without hardware, tested on the PC: Si5351 plans, bands, the two boards (`boards.c`) and their limits from `sim/pa` (`limits_tab.c`), the transmit protection and its fast checks per sample (`txguard.c`, `txfast.c`), controls, console, settings, event log, radio state, CAT, the Morse code (`morse.c`) |
| `src/app/` | the application on top of a hardware interface (`hal.h`): synthesizer, port expander and housekeeping ADC, flash store, self-test, the commands, the receiver's spectrum, S-meter and audio (`rx.c`), the transmitter (`tx.c`: the chain's sources, the keyer, the bus of the Si5351, the PTT watchdog), the calibrations (`txcal.c`) and the one that follows the antenna (`txfollow.c`), the voice memories (`vmem.c`), the memory channels and the scan (`mem.c`), the WSPR beacon (`beacon.c`), the antenna analyser (`ana.c`), the FT8 and FT4 decoder (`ft8rx.c`), FT8 and FT4 transmitting and the QSO sequence (`ft8tx.c`), the QSO log (`qlog.c`), SSTV: receiving (`sstvrx.c`), sending (`sstvtx.c`), the kept pictures (`pics.c`) and the console (`sstvcmd.c`), the USB sound card without the USB stack (`uac.c`) |
| `src/dsp/` | signal processing without hardware, the same on core 1 and on the PC: FFT and spectrum, the receive DSP (`rxdsp.c`), the transmit chain (`txdsp.c`) and the PIO program that writes the Si5351 for it (`sipio.h`), the stage's characteristic learnt from speech (`pdtrack.c`), the rate converters of the USB sound card (`resamp.c`), level and tone of a stretch of audio (`meter.c`), the transmitter's speech processing (`speech.c`: equaliser, compressor, VOX), IMA ADPCM for the voice memories (`adpcm.c`), the CW decoder (`cwdec.c`), the GFSK of FT8 and FT4 (`gfsk.c`), SSTV (`sstv.c`: its modes, sender and receiver) |
| `src/gui/` | the display (LVGL): `gui.c` switches the screens and holds what they share (`gui_kit.h`: status line, keys, frequency, S-meter, sheets, the band tiles, the keypad, the menu), one file per screen (`scr_rx.c`, `scr_tx.c`, `scr_ft8.c`, `scr_cw.c`, `scr_test.c`, `scr_cal.c`, `scr_set.c`, `scr_ana.c`, `scr_sstv.c` with its views `sstv_paint.c`, `sstv_pics.c` and `sstv_send.c`) and the WSPR sheet (`sh_wspr.c`), the painter of SSTV pictures (`paint.c`), the on-screen keyboard (`keyboard.c`), the spectrum and waterfall OSW draws itself (`wfall.c`), the fonts, `lv_conf.h` (the settings of LVGL) |
| `platform/rp2350/` | `hal.h` on the Pico 2: USB, I²C, ADC, flash, both cores; the transmitter's PWM, PIO, ADC stream and trip interrupt (`txhw.c`), the codec (`codec.c`, `i2s.pio`), the display (`lcd.c`) and its touch (`touch.c`), LVGL on the board (`gui_rp2350.c`), the sound card on TinyUSB (`usb_audio.c`) |
| `platform/host/` | `hal.h` with simulated devices: the tests, the simulator `osw_sim`, the display in a frame buffer, the invented band of the receiver (`simband.c`, with Q1SIM, a station that answers the radio's FT8 and FT4, and Q1TV, which sends the SSTV pictures of `simpic.c` and sends back those it hears), the transmitter's hardware (the PWM, the PIO's frames into the Si5351, the stage into an antenna, the detectors; with `sim pa real` the stages as [sim/pa](../../sim/pa/README.md#the-calibration-and-the-antenna) computes them, `simpa.c`) |
| `platform/web/` | the simulator in the browser (Emscripten); its page is [`web/sim`](../../web/sim) |
| `lib/lvgl/` | LVGL 9.6.1, the parts OSW uses ([what was left out, and how to update it](lib/lvgl/README.md)) |
| `lib/ft8_lib/` | ft8_lib 2.0, its folder `ft8` (the FT8 and FT4 protocols; [what OSW takes, and how to update it](lib/ft8_lib/README.md)) |
| `test/` | the PC tests; `web_smoke.mjs` uses the simulator of the browser as its page does, with Node |
| `tools/gen_limits.py` | writes `src/core/limits_tab.c`, the limits of both boards, from `limits25.json` and `limits5.json` in `sim/pa/results`; the CI checks that it is current |
| `tools/gen_simpa.py` | writes `platform/host/simpa_tab.c`, the computed class E stages of both boards at 17 loads per band for the simulator, from `sim/pa/results/antenna_curves.json`; the CI checks that it is current |
| `tools/gen_sstv_ref.py` | writes `test/sstv_ref.h`: what pySSTV, another encoder, sends in each SSTV mode, for the tests ([SSTV in the radio](#sstv-in-the-radio)) |
| `tools/ui_tour.py` | the pictures of every screen in `docs/ui`, taken from the simulator, their overview and the animation; the CI checks that they are current ([The display](#the-display)) |
| `tools/ui_mockup.py` | the mockup the screens were planned with (`docs/ui/osw-ui-mockup.png`) |
| `tools/gen_fonts.py` | writes `src/gui/fonts.c` from the DejaVu fonts of matplotlib (Pillow): the sizes and characters the screens use; `--only <font> …` draws only these anew, as another version of Pillow draws every letter a little differently |

Core 0 runs the console, CAT, the housekeeping, the settings and the display, and USB in an interrupt of the lowest
priority, which TinyUSB's own interrupt sets pending (the sound card's isochronous endpoints want their next packet
within the millisecond, and the FT8 decoder works in steps of 3 ms; the main loop calls TinyUSB with that interrupt held
off); core 1 runs the 1 kHz tick of the transmit protection and reads the encoder, and between the ticks the transmit
chain and the receiver; the transmitter's fast checks interrupt it every 8 µs. The watchdog (1 s) is fed only while core
1 ticks. Each core marks the step it is in (`hal_mark`, in the watchdog's scratch registers, which a reset keeps): after
a watchdog reset `info` says in `before_reset` where core 0 and core 1 were. Core 0's stack is both scratch banks of the
RP2350, 8 kB (SCRATCH_X and SCRATCH_Y lie one after the other; CMakeLists.txt moves SCRATCH_Y down over SCRATCH_X): the
display's redraw goes deep, and the USB interrupts run on it wherever they stop the main loop. Core 1's 4 kB are in main
RAM. `info` says how much of each nothing has reached since the start (`stack_free`, `core1_stack_free`). Each core's
stack limit (MSPLIM, the pico-sdk's `PICO_USE_STACK_GUARDS`) stops a stack that runs over before it overwrites what lies
below it (core 0's lies on the end of main RAM, core 1's in it): the core faults and locks up, and the watchdog restarts
the radio within a second (`info`: a watchdog reset, `before_reset` with the cores' steps). On the PC, `hal_lock` counts
where the RP2350 could not take it (taken again by the core that holds it, or held by core 0 when core 1's tick comes),
and the tests fail on it.

`tools/stack_usage.py` estimates both stacks from what GCC writes beside each object (`-fstack-usage` and
`-fcallgraph-info=su`, set for the RP2350 builds; the CI prints it in the job transceiver-pico): the deepest chain
from each core's loop and from each interrupt that can stop it, with the frame the core pushes for it. A call through
a function pointer goes to the functions the sources store in a pointer of that name (`.fn = c_status`, an assignment,
or through the parameters of the function that stores it), if the image holds their address. LVGL sends every event
through the same functions, so the tool follows each event by itself, to the callbacks given for it: what a touch
calls, a redraw does not. LVGL walks the objects of a screen by calling itself, once a level of nesting: the tool
counts such a walk as often as the screens nest, `GUI_NEST` in `src/gui/gui.h` (5 levels, the screen counted), and
`osw_tests gui` opens every screen and every sheet and holds that number against them. A screen that nests deeper
fails the test; with a larger number the estimate grows, and the CI warns once it exceeds a stack.

The first estimate counts every chain the code allows, the second leaves out what the screens never draw (shadows,
layers, arcs, lines, rotated images and letters, and the callbacks of LVGL's widgets they never make). On 25 December
2026, when a walk still counted once, the second gave core 0 4512 bytes at worst (a screenshot through the console's
`keys`, with both USB interrupts on top), more than the 4 kB it had then: so core 0 got both scratch banks, and core 1's
stack, of which it needs 2064 bytes, moved to main RAM (4 kB of RAM; 9.6 kB stay free). The bench Pico then measured
core 0 (commit 483cbfc, measurements/osw-screens-20261225-1806): 3932 bytes within 4 s of its start, 4516 after a band
change (on the console or through CAT, as WSJT-X makes it), 4744 with a screenshot of the transmit screen: 4 kB would
have overflowed, 3448 of the 8 kB stayed free. The estimate lay below that, by the levels of nesting it did not count
(616 bytes each in the main loop). Since 27 December 2026 it counts them: 7112 of core 0's 8192 bytes, above what the
radio did, as it should be; the deepest chain is still the screenshot. With every chain the code allows it comes to
about 12.7 kB, more than the stack, but only through widgets and drawing that no screen has (a chart, shadows). The CI
prints the current numbers.

## Two boards

One firmware file runs on both boards. The pins, the port expander and its relays, the housekeeping ADC with its
dividers, the synthesizer, the codec, the display and the envelope's PWM are wired alike; what differs is in one table
per board ([`src/core/boards.c`](src/core/boards.c)), the limits of the stage among it, computed in
[sim/pa](../../sim/pa/README.md) ([5 W](../../sim/pa/README.md#firmware-limits-at-5-w),
[25 W](../../sim/pa/README.md#firmware-limits-at-25-w)):

| | 25 W board | 5 W board |
|---|---|---|
| Board ID on U203: P00, P01, P15 | P00 on GND | all three open |
| Final stage | one EPC2052 per band | three BS170 for all bands |
| Drain at most, junction estimate held at | 90 V, 125 °C | 54 V, 125 °C |
| PA current: scale, fault above | 2.5 A/V, 6 A | 0.5 A/V, 1.5 A |
| Power per band at most and by default | 25 W | 5 W |
| Tuning carrier: default, at most; no trip on REF up to | 5 W, 10 W; 1.2 W | 1 W, 2 W; 0.75 W |
| Test transmissions at most | 5 W | 1 W |
| Antenna analyser: carrier, range | 1 W, 0.5–1.2 W | 0.5 W, 0.25–0.75 W |
| FT8, WSPR by default | 10 W, 37 dBm | 2 W, 30 dBm |
| Measurement tap below the antenna line, 80 to 10 m | 89.8, 89.4, 87.1, 85.1 dB | 83.4, 82.9, 80.6, 78.7 dB |

V_ENV ends at 11 V, but for the top of 10 m on the 25 W board: there the ceiling rises in a straight line from 11 V at
28.33 MHz to 12.6 V at 29.7 MHz, for 25 W up to the end of the band (`paheat_venv_rated`; [the top of
10 m](../../sim/pa/README.md#the-top-of-10-m)). The supply, the SWR and the heat still take it back.

The wrong table would be dangerous: both stages reach full power at a V_ENV of about 11 V, so with the table of the 5 W
board the 25 W board would send 25 W and read a fifth of its current, and with that of the 25 W board the BS170 would
get mismatches they do not survive. So three things have to agree before the protection allows a transmission:
- **the board ID**, which the firmware reads at the start and every 10 ms after it. It picks the table at the start; if
  it reads otherwise later, the radio refuses to transmit;
- **the setting `board`** (25w or 5w; none on a new radio and after `set defaults`), which a person makes once: `set
  board 25w` and `set save` on the console, the settings screen, or the button on the workshop page, which names the
  board it has read. It sets that board's usual powers. The self-test reminds of it as long as it is missing;
- **the table in use.** Without a known ID (the bench) it follows the setting.

The calibration carries its board too: after the move of a Pico to the other board the radio starts with the defaults
and leaves the stored one in the flash. `info` gives `board` (the table), `board_read` (the ID), `board_set` (the
setting) and `rated_w`. The displays, the front panel, the power steps, the knob and CAT scale with the rated power.

## Without the 13.8 V

The PC's USB alone supplies the Pico and U203, U204 and U1003 on its 3.3 V, but not the Si5351, the codec, the relays,
the PA, the front buck and the display module. The firmware reads VIN_SENSE first (`supply_poll` in `src/app/app.c`):
- **USB alone:** the console, CAT, the sound card (silent), the settings and a new firmware work, screenshots too. The
  clocks for the front buck and the codec stand still, the lines to the display module are low and the backlight's is
  let go, so that the Pico does not feed the module through its inputs. The Si5351 is not asked: its bus hangs low
  then, which would read as an answer and a locked PLL. The self-test skips what needs the 13.8 V, and `info` says
  `supply` false.
- **When the 13.8 V come** (9 V or more, twelve readings in a row, 0.1 s), at the start or later: the clocks start, the
  Si5351 is set up at the dial, the codec and the display controller are reset and set up, the picture and its light
  come, and the self-test runs again; about half a second.
- **When they go** (below 7 V, three readings in a row): a transmission ends (mostly within the fast checks already,
  which miss the forward power), the codec's streams, the clocks and the display stop. The Pico runs on from USB, and
  everything is set up anew when they are back.

A supply between 5 and 9 V counts as a fault in the self-test. Both changes come as the event `supply` and stand in the
log. The bench build runs its Si5351 module from the Pico and needs none of this; if U204 does not answer, the
firmware takes the 13.8 V for there.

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
GP3 (SCL), nothing else. GP2 and GP3 are the display pins of the board, so the board needs the normal build. The bench
build runs the display's software as well, without a display: SPI0 and its DMA send every band to no pin, the touch
is off (`gui tap` touches from the console), and `tools/osw.py shot` takes the screens as the RP2350 draws them.

The tests and the simulator on the PC need only a C compiler and CMake:

```sh
cmake -S firmware/osw -B build/osw-host -G Ninja -DOSW_HOST=ON
cmake --build build/osw-host
build/osw-host/osw_tests            # or: ctest --test-dir build/osw-host; osw_tests <group> runs one group
build/osw-host/osw_sim              # the console with simulated devices, the 25 W board; --board 5w: the 5 W board;
                                    # --bench: only the Si5351
build/osw-host/osw_sim --gui        # with the display: gui commands, gui shot writes a PNG
```

The simulator for the browser needs [Emscripten](https://emscripten.org/) (the CI uses 7.0.5):

```sh
emcmake cmake -S firmware/osw -B build/osw-web -DOSW_HOST=ON -DOSW_WEB=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/osw-web         # osw_web.js and osw_web.wasm: copy them into web/sim
node firmware/osw/test/web_smoke.mjs build/osw-web   # tries them without a browser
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
the end of the flash, each block twice (the newer valid copy is loaded, a save overwrites the older one). So do the QSO
log beside them, and below them the voice memories (512 KiB) and the SSTV pictures (1476 KiB): of the 4 MB, 2044 KiB are
left for the program, which takes about 960.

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
the sound card as well, without a codec: silence or the tone to the PC, the PC's audio measured. TinyUSB 0.18.0, the
version pico-sdk 2.3.1 ships, keeps an isochronous endpoint's last packet marked available when the PC leaves a
stream and panics when the PC starts it again, as Windows does while it opens the sound card (pico-sdk issue 2236;
fixed in TinyUSB 0.19.0): `platform/rp2350/usb_audio.c` frees both endpoints' buffers when the PC leaves a stream,
and stops the build on any other TinyUSB version (0.21 renames the callback that takes the PC's audio). The sound
card is line in and line out ("Line (OSW audio)" both ways in Windows): as a headset, as it was until 25 December
2026, Windows 11 hangs its voice processing (Voice Clarity) on the microphone, whose noise suppression takes a steady
tone away within half a second (on the bench Pico `usb tone 1000` arrived at -94 dBFS instead of -12.04 dBFS), and
FT8 and FT4 are steady tones; to a line input Windows adds nothing. `usb card headset|line` switches (the function's
category and the terminal types of the descriptors), and the PC enumerates the radio anew; the line card's serial
number ends in -L, so the PC keeps the two apart, each with its own serial ports. `set save` keeps the choice. A
headset needs Voice Clarity off for its microphone (Settings, System, Sound, the device, Audio enhancements: Off).
A transmission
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
| (top) | `info` (with the board, its ID and the 13.8 V, and with `before_reset` after a watchdog reset: where the cores hung), `licences` (the notices of the libraries and fonts in the firmware), `status`, `post` (self-test), `reboot [bootsel]`, `freq`, `mode`, `band`, `channel [<1-80>]` (the CB channel on 11 m, or tune to one), `vfo`, `split`, `step`, `rit`, `lock`, `time` (UTC, for FT8 and the clock), `events` |
| `rx` | `status` (S-meter in dBm, filter, DSP, the AGC's gain, the IF), `filter [<Hz>]`, `agc`, `nr [0-3]`, `nb`, `anf` (noise reduction, noise blanker, automatic notch), `sql [off|<dBm>]` (the squelch, the loudspeaker only), `vol [<0-100>]`, `mute`, `pitch [<Hz>]` (CW), `cw [clear]` (the CW decoder's text, speed and SNR), `sam` (AM through the synchronous detector), `iq [gain=] [phase=]` (the I/Q correction of the band in use), `iqcal [f=<Hz>] [apply]` (measure it on a steady carrier, [The receiver](#the-receiver)), `smcal <dBm> [f=<Hz>]` (the S-meter of the band on a carrier of known level; between the bands it reads right too), `audio [ms=]` (the audio's level and its strongest tone), `avg [<n>]`, `spec [n=] [span=]` (the spectrum around the receive frequency, with its peak) |
| `gui` | `status`, `screen [receive\|transmit\|ft8\|ft4\|cw\|selftest\|touchcal\|settings\|analyser\|sstv]`, `tap x= y=`, `touch x= y=\|up`, `key <1-6>` (a soft key of the screen), `pick <n>` (an item of the open sheet), `close`, `shot [file=] [stream]` (screenshot: the board sends it in JSON, the simulator writes a PNG or with `stream` sends it as the board does) |
| `si` | `status`, `init`, `rx <f>` (LO, CLK0 = 4 × f), `tx <f>` (plans CLK2), `clk2 on\|off`, `reg r= [v=]`, `offset` |
| `hk` | `read`: supply, PA current and temperature, V_ENV, detectors, microphone, jacks, buttons, JP203, encoder |
| `i2c` | `scan [bus=main\|si]`, `read a= r= [n=]`, `write a= r= d=` (not the port expander: its relays belong to the protection) |
| `relay` | `show`, `test` (clicks every relay once with readback, receive only) |
| `keys` | `show`, `map <control> <gesture> <action>`, `actions`, `inject`, `turn` (the knob, for what it does), `defaults` |
| `set` | `show`, `<name> [<value>]` for each setting, `save`, `load`, `defaults` |
| `cal` | `show` (with the I/Q correction and the receive level per band), `xtal <ppb>`, `zero` (detector offsets), `save`, `defaults`; the routines of [Calibration](#calibration): `polar`, `follow` ([that follows the antenna](#the-calibration-follows-the-antenna)), `iqtap`, `smtap`, `freq`, `hold` with `pwr` and `venv`, `vin`, `ipa`, `sweep`, `status`, `stop` |
| `codec` | the board: `status` (peaks of I and Q at the ADC, the load of core 1, overruns), `swap on\|off` (I and Q swapped: the spectrum mirrored), `tone <Hz>\|off` (a test tone to the headphones and the loudspeaker) |
| `sim` | the simulator only: `iq [gain=] [phase=]` (the detector's I/Q error), `carrier [<Hz>\|off] [dbm=]` (a steady carrier at the antenna), `mic [<Hz>\|off] [db=]` (a tone at the microphone), `pa [amam=] [ampm=] [v0=] [ft=] [ftdeg=]\|ideal\|real` (the class E stage's AM-AM, AM-PM and feedthrough; `real`: as computed, into any antenna), `stage [ok\|open\|short\|network]` (a joint of the stage, for `cal stage`), `tx [env=] [si=]` (the delays `cal polar` finds), `xtal [<ppb>]` (the Si5351's crystal off, for `cal freq`), `antenna [swr=] [deg=] \| [res=<Hz> q=]` (the load: a fixed SWR, with `deg` the angle of its reflection for `pa real`, or an antenna resonant at `res`, for `ana sweep`), `supply [<V>]` (the 13.8 V; 0: unplugged, the PC's USB alone) |
| `usb` | the board: `status` (both streams, the ring's fill, the PC's clock against the radio's in ppm, the PC's level and strongest tone), `tone <Hz>\|off` (a test tone to the PC), `monitor on\|off` (the PC's audio to the loudspeaker) |
| `lcd` | the board: `status`, `turn on\|off` (the picture by 180°), `rgb on\|off` (red and blue swapped), `invert on\|off`, `clock <MHz>` (SPI), `light <0-100>`, `reset` (the controller's reset through GPIO1 of U1003, its start and the picture again); `set save` keeps the first three |
| `touch` | the board: `status` (raw values, pressure, the point on the screen), `cal x0= x1= y0= y1= [swap]` (from the raw values at the left, right, top and bottom edge; `cal save` keeps it) |
| `tx` | `status` (the protection, the chain, the meters, the hardware's counters), `check [f=] [src=]` (would the protection allow it, and if not why), `clear` (a latched fault), `arm [on\|off]`, `tone [hz=] [w=]`, `twotone [w=]`, `carrier [w=]` (test transmissions, armed and with the heartbeat), `stop`, `cfg [si_lat=] [env_lead=] [interval=] [nullsync=] [project=] [alc=] [null_thr=] [edge_ms=]` (the chain's timing, for the bench) |
| `cw` | `send <text>` (# the callsign, `<AR>` a prosign), `stop`, `status`, `mem [<1-4> [<text>]]`, `play <1-4>` |
| `vmem` | the voice memories: `status`, `rec <1-4>`, `play <1-4> [repeat=<s>]`, `listen <1-4>`, `stop`, `erase <1-4>` |
| `mem` | the memory channels: `list`, `store <1-16>`, `recall <1-16>`, `clear <1-16>`, `scan [band]`, `stop` |
| `wspr` | the WSPR beacon: `status`, `start [band=<name>] [n=<count>] [hz=<1420-1580>]`, `stop` |
| `ana` | the antenna analyser: `sweep [band=<name>] [from=<f>] [to=<f>] [n=<3-101>] [w=<0.5-1.2>]` (5 W board: 0.25 to 0.75 W), `status`, `points`, `stop` |
| `ft8` | FT8 and FT4 in the radio, while the FT8 or the FT4 screen runs its decoder: `status` (the decoder: its `mode`, the slot's block, the slots decoded, blocks lost, slots of its own transmissions; and in `tx` the QSO: its step, the other station, the reports, the message, its slots, the tries, the seconds to the next), `decodes` (the last slot's messages: SNR, DT, Hz, text), `cq`, `reply <callsign>` (its CQ, or its message to you, in the last slot), `stop` |
| `sstv` | SSTV, while its screen runs the decoder: `status` (the picture: its mode, line and time left, how far off tune, the sender's clock, the SNR), `rx <mode>\|stop` (starts a picture without its header: `martin1`, `martin2`, `scottie1`, `scottie2`, `robot36`; or ends one), `tune` (the band's SSTV frequency), `tx [<1-9>] [mode=]` (sends a kept picture, or the one in memory) and `stop`; the kept pictures, 1 to 8, 9 the painting under way, 0 the one in the screen's memory: `list`, `keep`, `mark <1-8> [on\|off]`, `delete <1-9>`, `get <0-9>` and `put` (to the PC and from it, with `tools/osw.py sstv`) |
| `qso` | the QSO log: `status`, `list [n=<count>]` (the newest first), `adif` (all QSOs as ADIF records, the oldest first, for a logbook program), `clear yes` |
| `log` | `show` (event log, kept across resets), `clear`, `bb [dump] [release]` (black box) |
| `cat` | `status`, `send <commands>` (runs CAT commands here and shows the reply) |

The power-on self-test (`post`) checks the Si5351 and its lock, the port expander, the board ID against the setting and
the relay readback, the housekeeping ADC, the supply (9–17 V), V_ENV (below 0.5 V), the PA temperature, the codec, the
touch bridge, core 1, the flash layout and the chip temperature. On the bench build the devices of the board are
skipped, with the PC's USB alone those that need the 13.8 V.

## Test program

`tools/osw.py` drives the console in JSON; a radio needs pyserial, the simulator nothing but Python:

```sh
python tools/osw.py check                    # the bring-up checks, report in measurements/osw-check-<date>/
python tools/osw.py cmd "si status"          # one command and its answer
python tools/osw.py shell                    # type commands, answers in JSON
python tools/osw.py flash build/osw.uf2      # boot loader over USB, copy, wait for the firmware
python tools/osw.py shot [screen.png]        # a screenshot of the display as a PNG; --wait: one at each press of
                                             # the control with the action screenshot (screen-001.png, ...)
python tools/osw.py sstv                     # the SSTV pictures the radio keeps
python tools/osw.py sstv get [3] [pic.png]   # one of them as a PNG file, or all of them
python tools/osw.py sstv put photo.jpg       # a picture file into the radio (Pillow)
python tools/osw.py audio [--minutes 60]     # the sound card both ways at once, with the console busy; report in
                                             # measurements/osw-audio-<date>/
python tools/osw.py audio --selftest         # its analysis on made-up recordings (numpy only)
python tools/osw.py check --sim build/osw-host/osw_sim [--board 5w] [--bench]
```

`check` asks for the firmware and runs the self-test, scans both I²C buses, tunes the synthesizer to eleven
frequencies across the receive range (each locked, with an even divider and the VCO within 600–875 MHz), steps twenty
times across 20 m without a PLL reset, reads the sensors at rest, clicks the relays with readback, asks the transmit
protection for its refusals and tries CAT and the encoder. It writes `report.md` and `results.json` with every command
and answer. The radio needs its 13.8 V for it. The CI runs it against `osw_sim` for both boards and the bench (artifact
`osw-sim-report`).

`shot` needs no frame buffer on the board: it has the screen drawn once more and sends each band of 20 rows as it
goes to the display, in RGB565 and base64 (`gui shot`, one line of JSON of about 410 kB, a few seconds over USB). The control with the action screenshot does the same as an event when the PC has switched them on
(`events on`); `shot --wait` does that and saves each. A PC that keeps the port open without reading holds the display
for at most 8 s.

`audio` tests the sound card both ways at once, with the console busy meanwhile (`usb status` every 2 s, `info` every 30
s), for a minute or as long as `--minutes` says. The radio sends its test tone (`usb tone 1031`), the PC records it, and
the recording is searched for gaps: samples lost or inserted turn the tone's phase by a step, and since 1031 is a prime
the step tells how many; a packet that never came leaves a dip of silence as well. At the same time the PC plays a 1000
Hz tone at -12 dBFS to the radio, whose meter reads its frequency and level (`usb status`); the samples the PC played
against those the radio received show packets lost on the way (Windows reports its playback position in steps of about
10 ms: the line through all polls may change by ten packets, or three standard errors), beside the radio's own counters
(its buffer dropped or missing, its skips towards the PC) and the PC's clock as the radio's loop finds it. The radio
must not restart, and `info` gives both cores' stacks. It needs numpy, ffmpeg on Windows (the playback goes through
winmm) or arecord and aplay on Linux, and finds the devices by "OSW" in their names (`--capture` and `--playback` pick
others by part of the name, or an ALSA device). The CI runs `audio --selftest`: four gaps cut into a made-up recording
must be found where they are, with their length, a clean tone must show none, and the fit of the counts must tell three
packets lost a poll from none.

## In the browser: the front panel and the workshop

Two pages next to the simulator talk to the radio's console over Web Serial (Chrome or Edge on a desktop), in the same
JSON as `tools/osw.py` ([`web/lib/osw.js`](../../web/lib/osw.js)). The browser offers the Raspberry Pi devices; the
page sends `json on` and tells the console from CAT by the answer (CAT says `?;`). Both can be tried on the simulator
instead of a radio: they load the firmware of [`web/sim`](../../web/sim) into the page (where a fresh radio has no
stage fitted, so the page sets `set stages 15` there, the front panel `set board` as well). `?board=5w` behind the
address makes the simulated radio the 5 W board.

- **[Front panel](https://technikweber.github.io/OpenShortWave/panel/)** ([`web/panel`](../../web/panel)): the
  frequency (the wheel tunes by the step, or by the digit under the pointer; a click on a digit makes it the step),
  band, mode, filter, AGC, noise reduction, blanker, notch, SAM, squelch, the loudspeaker's volume, VFO A/B, split,
  RIT and the band's power limit; the S-meter, power, SWR and ALC or compression, the supply and the PA's temperature;
  the protection's verdict (`tx check src=cat`), the events and a console. The page asks `status` and `rx status` four
  times a second. **PTT** is the space bar or a button: `cat send TX;` and `cat send RX;`, a transmission keyed by
  CAT, so the protection decides as for any other source, and the PTT watchdog ends it when the page has said
  nothing for a second (a lost cable, a hung browser); the page ends it itself when it loses the focus. **Audio**:
  the radio's receive audio (its USB microphone) plays on the PC's headset, and the headset's microphone goes to the
  radio's transmit audio (its USB loudspeaker) while PTT is held, with the receiver quiet meanwhile; the page finds
  both by the name OSW (WebAudio with `setSinkId`). In the simulator the page plays its receiver instead, and while
  PTT is held the simulated microphone hears a tone of 1 kHz (`sim mic`), so that the meters move.
- **[Workshop](https://technikweber.github.io/OpenShortWave/workshop/)** ([`web/workshop`](../../web/workshop)): it
  shows which board the radio is by its ID, with a button that makes the setting for a new one, and whether the 13.8 V
  are there; then
  1. the checks of `tools/osw.py check`, the same items with the same `report.md` and `results.json`, saved by the
     browser for `measurements/osw-check-<date>/`;
  2. the [calibrations](#calibration) step by step: the detectors and the current sensor at rest (`cal zero`, `cal
     ipa`), the supply against a multimeter (`cal vin`), the crystal against WWV, CHU or RWM (`cal freq`, the dial on
     the station in AM first), and for the band picked the first power on its stage (`cal stage`), the I/Q balance, the
     S-meter, the polar transmitter, the sweep across the band (the check of the windings, with its table) and a carrier
     for a wattmeter and a multimeter (`cal hold`, `pwr`, `venv`); the steps that transmit wait for the box "dummy load"
     and are armed around the routine (`tx arm on`, then off); each shows its progress (`cal status`) and its result in
     words, and Keep writes the calibration to the flash (`cal save`);
  3. a report of the session: every routine with its result and the calibration per band before and after, for
     `measurements/osw-cal-<date>/`.

## The display

The 4″ display (480 × 320, ST7796S on SPI, the resistive touch through the XPT2046 on the module) gets its screens
from LVGL; the spectrum and the waterfall OSW draws itself, pixel by pixel. All of them, as the firmware draws them:

![Every screen of the radio: receive, bands, frequency, CB channels, memory, DSP, transmit, voice, CW, FT8, WSPR, four of SSTV, the antenna analyser, the menu, the settings, the self-test and the touch calibration](docs/ui/osw-ui.png)

*The 25 W radio in the [simulator](#simulator); the band, its stations and their call signs are invented. One after the
other and moving: [osw-ui.gif](docs/ui/osw-ui.gif); each one at its real size, 480 × 320: [25 W](docs/ui/25w),
[5 W](docs/ui/5w).*

[`tools/ui_tour.py`](tools/ui_tour.py) uses the simulated radio of either board and takes these pictures, in about a
minute. The CI takes them again on every push and compares (`--check`): a changed screen, or a new entry in the menu,
needs its picture. The 3D pictures show the receive screen on the display, the
[3D view](https://technikweber.github.io/OpenShortWave/3d/) all of them. The plan was a
[mockup](docs/ui/osw-ui-mockup.png) of six screens, which the owner approved on 23 December 2026.

The screens, one by one:

- **Receive** (`scr_rx.c`): the status line; the frequency (a tap on a digit makes it the tuning step); the S-meter;
  spectrum and waterfall over 48 kHz with the band plan and the passband, where a tap tunes to the signal and a drag
  moves the band under the finger; the keys BAND, MODE, FILTER and DSP (NR, NB, notch, AGC, SQL, SAM), whose sheets
  slide in from below, TX (the transmit screen) and MENU. While a scan runs, the line under the frequency says what
  it does. On 11 m the channel stands large before its frequency while the knob steps through the
  [CB channels](#cb-channels); the box CH beside it switches between the channels and the frequency. While the radio
  transmits, the green RX at the top left is a red TX, and in the place of the S-meter stand the peak envelope power
  and the SWR; on the CW screen as well.
- **Bands** (the key BAND, a button, or the menu): a tile per band and one for the broadcast bands (SWL), each with
  where a tap goes and what the band allows: receive only, the stage not fitted, 11 m locked by JP203, or the power.
  ENTER opens a keypad for any frequency from 2.5 to 33 MHz. MEMORY opens the sixteen memory channels: a channel
  tunes to it, STORE and then a channel puts the dial into it, SCAN goes through the channels that are set and stops
  on a signal. The band screen's SCAN, and a control given the action `scan`, scan the channels, or the band when no
  channel is set; again ends it ([The receiver](#the-receiver)).
- **Transmit** (`scr_tx.c`): the transmit frequency; meters for the peak envelope power and the SWR (each held for a
  second, as speech has gaps) and for the limiter (the compressor's gain instead when it is on) while transmitting, the
  microphone's level while receiving (amber above VOX's level, for setting the gain and VOX); the monitor of the own
  signal through the coupler's tap (12.5 Hz a pixel, from 1.5 kHz under the carrier to 4.5 kHz above it); the readings
  of the PA and the protection's verdict on the dial (as `tx check`), or the transmission and what limits its power. MIC
  picks the transmit audio and opens the voice memories (play, record), COMP the compressor (off, 6 to 20 dB), EQ the
  equaliser's presets (flat, clear, DX, warm), PWR the power limit of the band, VOX its level (off, 20 to 50 dB below
  full scale).
- **FT8** (`scr_ft8.c`): puts the radio in DIGU on the band's FT8 frequency and runs the decoder
  ([FT8 in the radio](#ft8-in-the-radio)); the slot of 15 s by the UTC clock, a waterfall of 0 to 3 kHz from the
  decoder's spectra (a row a second, a dotted line where a slot begins; the own signal while transmitting), where a
  tap sets the transmit offset (`ft8_hz`), and the last slot's messages (UTC, SNR, DT, audio
  frequency, text; CQ on green, the own callsign on amber), calls to the radio first, then the QSO's station, the
  CQs and the rest, each strongest first, with the radio's own message on top in red while a QSO runs. A tap on a
  message answers it; the line under the list shows the QSO. CQ calls CQ (again: stops), REPLY answers the first call
  to the radio, else the strongest CQ (during a QSO: stops it), AUTO the automatic sequence, TX Hz the transmit
  offset, LOG the newest QSO and their number; see [Transmitting](#transmitting). WSJT-X on the PC works over CAT and
  the sound card as well. **FT4** (MENU: FT4) is the same screen for FT4: the band's FT4 frequency, slots of 7.5 s,
  the decoder and the transmitter in FT4 ([FT4](#ft4)).
- **CW** (`scr_cw.c`): puts the receiver in CW; the frequency, the S-meter, a spectrum of ±1.5 kHz around the dial with
  the filter on it (from the receiver's I/Q before the channel filter, ten times a second), the text to send and a
  keyboard with CQ, 599 and TU; SEND keys the text (the line then shows what is still to key), ESC clears the text,
  stops the sending, then goes back. The decoder's text runs in two rows as a teleprinter writes it, with its speed
  and the tone's SNR in its title ([The receiver](#the-receiver)).
- **Self-test** (`scr_test.c`): the checks of the start (as the console's `post`), each with its reading, and the
  guided steps after assembly: the touch, then for the band of the dial the receiver's I/Q balance, the S-meter and
  the transmitter's self-calibration, all three through the coupler's tap into a dummy load, and once the crystal
  against a standard-frequency station ([Calibration](#calibration)). NEXT picks a step, START runs it (a step that
  transmits asks first and names the power; while one runs, START stops it), and a good result is saved at once; each
  per-band step shows the four bands (80 ✓ 40 – …), so changing the band and START again calibrates them all.
  REPEAT runs the checks again, REPORT says that the console's `post` gives the full report, CALIB. opens the touch
  calibration.
- **Touch calibration** (`scr_cal.c`, also MENU: Touch): four crosses near the corners, one after the other. The
  panel's mean raw reading of each tap and the place of its cross give the map by least squares (`touchcal.c`, an
  affine map: it takes a panel turned, mirrored or a little askew); when all taps lie within 8 px of their crosses
  the map holds at once and a tap shows a dot where it lands. SAVE writes it with the calibration, REPEAT starts
  again, BACK goes back to the screen before; leaving without SAVE keeps the calibration as it was. The knob and the
  buttons work as everywhere, so a panel that does not work cannot lock the radio. On the board it needs real taps:
  one from the console (`gui tap`) has no raw reading of the panel.
- **Settings** (`scr_set.c`, MENU: Settings): the console's settings as a list with their values and the help of
  the chosen one; a tap or the arrows choose, − and + change a number by its unit at once (as `set` does), SAVE
  writes the settings and with them the memory channels, BACK goes back. The callsign and the locator are text and
  stay with the console's `set`.
- **Analyser** (`scr_ana.c`, MENU: Analyser): SWEEP measures the SWR over the band of the dial at
  1 W ([The antenna analyser](#the-antenna-analyser)) and draws it as the points come: the reflection as the
  vertical scale (SWR 1 at the bottom, 1.5, 2 in amber, 3 and 5), the middle of the window of SWR 2 as a green
  line, and the window in the line above the plot. SWEEP again stops it, BAND picks the band, POINTS 21, 41 or 81.
  Leaving the screen ends a sweep.
- **SSTV** (`scr_sstv.c`, MENU: SSTV): the picture at its full size on the left, 253 of its 256
  lines, line by line as it comes; on the right its mode, the line, the time left, how far the signal is off tune, the
  sender's clock, the signal over the noise and a spectrum of its tones, with a button for the band's SSTV frequency
  and one that starts a picture by hand or stops it. PAINT paints a picture with the finger: twelve colours, three
  widths, an eraser, UNDO, texts from the keyboard. PICTURES shows the eight kept ones, a tap one of them at its full
  size. SEND shows what goes out, with START and STOP, the time, the power and the SWR; MODE picks its mode
  ([SSTV in the radio](#sstv-in-the-radio)).
- **WSPR** (`sh_wspr.c`, MENU: WSPR, a sheet): START and STOP the beacon ([The WSPR beacon](#the-wspr-beacon)),
  what it does (the time to its next transmission, the symbol on the air, or how many it sent) and the band it sends on;
  a refusal (no callsign, no clock) comes as a note.

MENU (also the knob's long press) switches between them. A key whose function comes later says what and when, for
2.5 s. `gui screen <name>` shows one.

On the board LVGL draws into two bands of 20 rows, which DMA sends to the ST7796S on SPI0 at 37.5 MHz (16-bit frames,
the high byte first) while the next one is drawn; the touch (XPT2046 behind the SC18IS606) is read 30 times a second.
LVGL's own heap is 64 kB: in the browser, which has 32-bit pointers as the RP2350, the receive screen takes 21 kB and
37 kB with the band sheet open (`gui status`). A change of screen builds the new one from nothing, so all screens share
one memory for their pixels and FFTs (`gk_pool`, 181 kB, the receive screen's spectrum and waterfall being the
largest) and one for their state (`gk_state`, 11 kB: the shown screen's struct lies there, and `GK_STATE` in
`gui_kit.h` checks when compiling that each fits); the firmware takes 518,968 of the RP2350's 524,288 bytes of RAM
(99 %, 29 December 2026; 5.4 kB are left). The DMA rings, aligned to their size (8 kB at most), lie at the start of RAM,
where that costs nothing (`platform/rp2350/ld`; at the start of `.bss` the gap before them grew by up to 8 kB whenever
`.data` passed a boundary). For the first start of a board, the console has what may need setting:

- `lcd turn on`, `lcd rgb on`, `lcd invert on` if the picture is upside down, red and blue are swapped or the colours
  are negative; `lcd clock 25` if the picture shows errors (the data sheet's limit is 15 MHz); then `set save`.
- The touch: the guided calibration (MENU, Touch; the knob's long push opens the menu). If the panel is too far off
  even for that: `touch status` while touching the four edges, then `touch cal x0= x1= y0= y1=` with the raw values
  (with `swap` if raw X follows the screen's y), then `cal save`.
- The display controller has no CS line: a reset in the middle of a transfer leaves it some bits out of step. So
  the firmware resets it at every start, through GPIO1 of the touch bridge U1003 (open drain, 10 ms low, then
  120 ms for the controller), and lets each transfer finish before it reboots itself. `lcd reset` does it again
  and redraws the screen.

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
   other way), AM the envelope without its carrier, FM the change of phase (2.5 kHz deviation gives −12 dBFS). AM
   through the synchronous detector (`rx sam on`, SAM in the DSP sheet; the mode then shows as SAM) locks a PLL to the
   carrier (30 Hz, damped 0.7, following it up to 300 Hz from the dial) and takes the part in phase with it: when
   fading takes the carrier down more than the sidebands, the envelope folds over and distorts (the second harmonic at
   −7 dBc with the carrier 12 dB under its sidebands), the part in phase does not (under −40 dBc). Its error is the
   quadrature part over the carrier, not over the envelope, which the sidebands may take through zero; `rx status`
   gives `sam_lock` (1 minus twice the power left in quadrature: above 0.5 it is locked) and `sam_hz`, the carrier
   from the dial, and the receive screen says locked or searching.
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

**The CW decoder** (`src/dsp/cwdec.c`): in CW and CW-R core 0 feeds it the receiver's audio from the ring. A Goertzel
filter at the pitch over blocks of 6.1 ms (about 160 Hz wide) gives the tone's level; the tone is on halfway (in dB)
between a peak follower of the tone (over two blocks, which lowers the peaks of the noise; it falls by 6 dB/s, by
15 dB/s once a station has stopped) and the noise's average in the spaces, with 2.5 dB of hysteresis on and 1.5 dB
off, and only with 10 dB between them, which noise alone does not reach. Marks and spaces are timed in blocks; a
single block of the other state does not count, a mark under a quarter of the dit is noise, and one over 1.2 s is
none (a steady carrier, or a noise estimate gone wrong: the noise then follows the level). The dit comes from a mark
and the element space after it (2 dits for a dit, 4 for a dah, whatever the threshold makes of the edges), two marks
2.5 times apart are a dit and a dah whatever was learned, and a mark under 0.6 dits halves the way to a faster
station; a space is judged by the dit, or by the last mark when that suggests a station 1.5 times slower. At its end
each character is split into dits and dahs where the step between its marks is largest. Tried on a Python copy with
keyed tones in noise at 25 WPM: about 2 % of the characters wrong at 12 dB SNR in its 160 Hz (3 % keyed by hand, the
elements 12 % uneven), 6 % at 10 dB, 45 % at 8 dB; 8 to 40 WPM; noise alone writes a character every one to two
minutes. `rx cw` gives the text, the speed and the SNR, `rx cw clear` starts afresh; the CW screen shows the text.

**Memory channels and the scan** (`src/app/mem.c`): sixteen channels in the settings, each a frequency and a mode
(`mem store 3`, `mem recall 3`, `mem clear 3`; `set save` keeps them; MEMORY on the band screen). `mem scan` steps
through the channels that are set, `mem scan band` through the band of the dial from the dial up, in steps of the mode
(1 kHz in SSB and the data modes, 500 Hz in CW, 5 kHz in AM, 10 kHz in FM), on 11 m through the
[CB channels](#cb-channels) while the knob steps through them. Each frequency is measured for two
spectrum lines after the tuning (about 130 ms), and the scan stops on a signal: above the squelch when it is set, else
above S5 (−97 dBm in the passband); it goes on once the signal has been gone for 3 s. Tuning by hand, a transmission or
`mem stop` ends it, and the event `scan` reports where it stopped.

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

**The S-meter** reads the power in the passband against the level that reaches the codec's full scale, −28 dBm at
the antenna on 80 m to −25 dBm on 10 m as designed (`RX_DBM_FS`, from [sim/qsd](../../sim/qsd/README.md)).
`rx smcal <dBm>` corrects that per band on a carrier of known level (a signal generator, or from M2 the own
transmitter through the tap, whose level sim/qsd gives, `RX_TAP_DB`): the same measurement as
`rx iqcal` gives the carrier's level at the ADC, and the band takes the difference (`cal show`: `smeter_db`;
`cal save`). Between the bands the filters of a bank lose up to 10.9 dB more than in the middle of its band
(sim/filters/README.md, Between the bands): the receiver adds that back from a table of sim/filters
(`bands_rx_extra_db`, `src/core/rxloss_tab.c` written by `tools/gen_rxloss.py`), so the S-meter, the spectrum and
the AGC read the antenna's level everywhere (`rx status`: `extra_db`); `rx smcal` and `cal smtap` take it out, so a
band's calibration holds for the middle of its band wherever the carrier was. The simulator puts the same loss on
its signals, and the receiver's own noise behind the filters.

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
S-meter of the band on a carrier 10 dB stronger than claimed, the squelch closes and opens on it, and at 5 MHz,
between the bands, the S-meter reads the carrier's level through the 7.9 dB the 80 m filters lose more there; the
tables' test checks that the extra loss covers the banks' ranges and is under 0.25 dB in every band. SAM: the level
and the lock on a carrier 40 Hz off, the faded carrier against the envelope detector, a tone without a carrier, and
the broadcast station of the simulated 40 m band. `osw_tests cwdec` keys text 15 dB over the noise at 20, 35, 12, 8
and 40 WPM, checks noise alone, a silence first and a steady carrier, and reads the call of the CW station on
14.0105 MHz of the simulated band; `osw_tests mem` stores, recalls and clears channels, scans them and the band on a
carrier, and keeps them across a restart.

## The transmitter

Milestone M2, written 24 December 2026: [`src/app/tx.c`](src/app/tx.c) between the protection
([`src/core/txguard.c`](src/core/txguard.c)) and the hardware ([`platform/rp2350/txhw.c`](platform/rp2350/txhw.c)),
with the chain of [`src/dsp/txdsp.c`](src/dsp/txdsp.c); M3 added the speech processing, VOX, the monitor and the voice
memories the same day. The PC tests transmit end to end on the simulated board (`osw_tests tx`, `osw_tests speech`); on
the board it waits for the first build.

**The chain** (core 1; [docs/02-polar-simulation.md](../../docs/02-polar-simulation.md), the method S3): the audio at
15.625 kHz → SSB: a complex bandpass of the passband (255 taps; AM: the carrier and the audio; FM: the phase; CW and
the tuning carrier: a carrier shaped by the key, edges of 5 ms) → a limiter with a look-ahead of 2 ms → ×5 to
78.125 kHz, the complex envelope. Its phase goes to the Si5351: frames of six bytes rewrite the registers 38–41 of
PLL B every 64 µs, or centred on the envelope's nulls, and a PIO writes them on the Si5351's own bus at 923 kHz
([`src/dsp/sipio.h`](src/dsp/sipio.h); the synthesizer plans the carrier so that the numerator stays in a window of at
least ±8 kHz where only these four registers change). Its magnitude, projected on the phase the Si5351 really runs,
drives the envelope converter: a PWM word every period of 2.6 µs (384.6 kHz, 195 levels, noise-shaped, 20 ns of dead
time at each edge). Words and frames go into two rings, 1.66 ms ahead of the hardware. Before that the band's
calibration takes the stage's own curves off, AM-AM from the supply and AM-PM from the phase, and
[follows the antenna](#the-calibration-follows-the-antenna) while somebody speaks.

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
off. A frequency change made while transmitting waits for the end. A new band resets the Si5351's PLLs, and the
synthesizer waits until the status shows them locked again (milliseconds; at most 30 ms each): a transmission keyed
with the new frequency (a CAT packet may set it and key at once) starts on a locked PLL B, or is refused.

**Sources:** the microphone's PTT (or a control with PTT) sends the microphone (a high-pass at 100 Hz, then
`set mic_gain`, 10 dB by default); CAT sends the PC's audio while the PC plays into the sound card, otherwise the
microphone; DIGU and DIGL always the PC's audio (`set tx_audio`: 0 so, 1 always the microphone, 2 always the PC; MIC
on the transmit screen). A transmission keyed by CAT ends when the PC has said nothing for a second (no CAT, no
console line, no audio): the PTT watchdog. The tuning carrier (BTN2 long) sends `set tune` (5 W, on the 5 W board
1 W), with the relaxed SWR trip up to 5.5 W (2.2 W). The voice memories, the WSPR beacon, FT8 and FT4 and the
[SSTV pictures](#sstv-in-the-radio) are sources of their own; pressing the PTT takes over from each of them.

**Speech** (`src/dsp/speech.c`): the microphone's audio passes the equaliser (a shelf at 250 Hz, a peak at 1.2 kHz and
a shelf at 2.5 kHz, each ±12 dB: `set eq_low`, `eq_mid`, `eq_high`, the presets on EQ) and the compressor (`set comp`,
up to 20 dB: quiet speech is lifted towards half of full scale; well below the speech, between the words, the gain
falls back, so the pauses do not hiss) before the limiter. **VOX** (`set vox 1`, `vox_level`, `anti_vox`,
`vox_hang`): speech at the microphone (above a highpass at 300 Hz, so hum and handling do not key) keys the
transmitter and holds it for the hang; anti-VOX keeps the receiver's own audio from the loudspeaker from keying it.
**The monitor** (`set monitor`, percent of the volume): the own signal through the tap on the loudspeaker while
transmitting, the receiver hanging on the tap as for the transmit screen's spectrum.

**Voice memories** (`src/app/vmem.c`, `vmem`, MIC on the transmit screen): four of up to 33 s, recorded from the
microphone at 7.8125 kHz in IMA ADPCM into the flash. `vmem rec 1` erases the memory (about 1.4 s) and records until
`vmem stop`; `vmem play 1` transmits it as the microphone would (its gain, equaliser and compressor too), and with
`repeat=<s>` calls again after s seconds of receiving until stopped (a CQ loop); `vmem listen 1` plays it on the
loudspeaker. A recording cut short stays empty: the memory's header is written last.

**CW:** the key jack takes a straight key or a paddle (`set keyer 0|1|2`: straight, iambic A, iambic B; the dit on
the tip, the dah on the ring; `set wpm`). The first element starts the transmitter; the RF follows the key as much
later as the relays and the drive took (about 10 ms), so no element is cut, while the sidetone follows at once (`set
sidetone`, percent of the volume, at the receiver's pitch). Semi break-in: the transmitter stays on for `set cw_hang`
ms (500) after the last element. PTT or CAT in CW hold it on, and the key keys it. **CW from text:** `cw send
<text>`, the CW screen's SEND and the four memories (`cw mem`, `cw play`, the controls' actions cw_mem1–4; # is the
callsign, `<AR>` a prosign) key at the keyer's speed while the paddles rest; a touch of a paddle ends the text.

**Test transmissions** (`tx arm`, then `tx tone [hz=] [w=]`, `tx twotone [w=]` or `tx carrier [w=]`, at most 5 W, on
the 5 W board 1 W) need a console line at least every 1.5 s and end with `tx stop`. `tx status` shows the protection,
the chain (its kind, the audio, d_peak, FWD, REF, SWR, PEP, V_ENV, the limiter, frames, late words, clamps, trips) and
the hardware's counters (the interrupt's longest run in cycles). `tx cfg` sets the chain's timing for the bench:
si_lat (PIO cycles from a frame's START until the Si5351 takes it), env_lead (PWM periods the envelope leads the
phase: the converter's filter), interval, nullsync, project, alc, null_thr, edge_ms.

### The power towards the antenna

The power set is the most that goes towards the antenna (the owner, 29 December 2026; `txg_match` in
[`src/core/txguard.c`](src/core/txguard.c)). V_ENV is computed for 50 Ω, and from the same V_ENV an antenna of SWR 2
takes 0.6 to 1.9 times the power, as the angle of its reflection has it. So the firmware takes V_ENV back:

1. The interrupt that checks every sample of FWD already knows what V_ENV gives into 50 Ω, behind the same RC as the
   detector. It sums both, weighted with the expectation, so that the peaks of speech count.
2. Every millisecond the protection takes their ratio, and the mean of the last loud ones. A millisecond more than 15 %
   off it is another antenna, and the mean begins anew.
3. V_ENV is divided by that, down by 4 % and up by 0.5 % a millisecond, and rests while the ratio stays within 2 %: it
   must not modulate the signal.

It only ever lowers V_ENV. An antenna that takes less than 50 Ω gets less, as before, and the limits of the supply, the
drain and the heat hold as before. The first loud milliseconds into an antenna not known yet go out as they did; the
next transmission within 1 % of the frequency begins with the value known, also after an SWR trip. `tx status` gives it
as `held_db`. The self-calibration, `cal hold` and the antenna analyser keep the V_ENV of the table. In the simulator,
with the stages as computed, the power towards the antenna in watts, the least to the most of eight angles, the other
limits included (`osw_tests holdswr`):

| Carrier, full power set | SWR 1.5, not held | held | SWR 2, not held | held |
|---|---|---|---|---|
| 25 W board, 80 m | 18–35 | 18–25 | 11–34 | 11–25 |
| 40 m | 19–34 | 19–25 | 16–40 | 16–25 |
| 20 m | 18–34 | 18–25 | 15–43 | 15–25 |
| 10 m | 18–36 | 18–26 | 12–42 | 12–25 |
| 5 W board, 80 m | 3.8–6.5 | 3.8–5.0 | 3.0–7.2 | 3.0–5.0 |
| 40 m | 3.3–5.7 | 3.3–5.0 | 2.6–6.1 | 2.6–5.0 |
| 20 m | 3.9–6.6 | 3.9–5.0 | 3.0–7.8 | 3.0–5.0 |
| 10 m | 3.3–6.4 | 3.3–5.0 | 2.3–6.4 | 2.3–4.9 |

The peaks of loud speech come to the same, 27 W at most on 10 m. As FWD now decides on the power, into 50 Ω as well, its
calibration with a wattmeter counts (`cal pwr`, per band). Below 1.5 W, 0.6 W on the 5 W board, the detector's diode is
too inaccurate, and V_ENV stays that of the table. What is still to be cleared up stands in
[NEXT.md](../../NEXT.md#firmware-open).

`osw_tests hold` tries the measurement alone, then the radio on both boards: a carrier, the first word and the next
transmission, an antenna that changes in the middle of a word, the calibration and the analyser.

### To do on the bench and the board

The PIO's frames on the bench Pico with the Si5351 module (PLL B follows them, the I²C at 923 kHz within the Si5351's
margin; the receiver or a counter sees the carrier move); on the board the PWM word's latency (one period or two),
si_lat and env_lead against the opposite sideband and the IMD of two tones through the tap (`cal polar`,
[Calibration](#calibration)), the load of core 1 with the chain and the interrupt, then the first transmissions into a
dummy load at rising power.

## The WSPR beacon

WSPR (K1JT's Weak Signal Propagation Reporter) sends a callsign, a locator of four characters and the power in 110.6 s
of slow 4-FSK, from second 1 of an even UTC minute; receivers around the world decode it far below the noise and
report it to wsprnet.org, so a beacon shows where the antenna reaches. `src/core/wspr.c` codes the message as the
protocol describes it (50 bits, a convolutional code of constraint length 32, interleaving by bit reversal, the sync
vector: 162 symbols, the tones 1.4648 Hz apart), written anew; the PC tests check it against the symbols of WSJT's
`wsprcode` for the protocol's example, K1ABC FN42 37.

`src/app/beacon.c` (`wspr start`) takes the callsign and locator of the settings (`set callsign`, `set locator`; a
callsign with / needs WSPR's two-message form and is refused, as is N0CALL), `set wspr_dbm` (37, 5 W; on the 5 W board
30, 1 W: a value from 0 dBm on ending in 0, 3 or 7, at most the board's power and the band's limit) and `set wspr_pct`
(20: the share of the two-minute slots it sends in, picked at random as WSPR beacons do). It tunes to the band's WSPR
dial in DIGU (80 m 3.5686, 40 m 7.0386, 20 m 14.0956, 10 m 28.1246 MHz; none on 11 m) and picks an audio frequency of
1420 to 1580 Hz above it (`hz=`), so the four tones stay inside WSPR's 200 Hz. It needs UTC: the radio keeps no time
while it is off, so `time` sets it (the front panel and the workshop in the browser send the computer's clock when
they connect, the simulators take it themselves), and a `tx_timeout` of 116 s at least. In a chosen slot it asks the
protection for a transmission of its own source, `beacon`, at second 1: the chain plays the symbols with a continuous
phase at the power it reports (the tone at 0.95 of full scale, so the plan's PEP is the power over 0.95²), and after
162 symbols it fades out. A busy transmitter or a hot transistor skips a slot; any other refusal or trip stops the
beacon, as do `wspr stop`, tuning away, a change of mode and the operator's PTT, which takes over at once (as from a
voice memory). `n=` stops it after that many transmissions. `wspr status` gives the message, the frequency, the
seconds to the next transmission (`next_s`: the next slot it picks, which it knows ahead, as the choice is a hash of
the slot) or the symbol on the air, and what it sent, skipped or was refused.

The PC tests run a whole transmission on the simulated board: the refusals, the start 1.0 to 1.15 s into the even
minute, the frequency of the first 15 symbols at the RF (from the phase the Si5351's CLK2 runs ahead of the receive
LO, over 403 ms in each symbol's middle: within 0.3 Hz), the power, the end after 110.6 s, `wspr stop`, the PTT
taking over, tuning away, and with a quarter of the slots the look-ahead: the slots before the one it names pass
without a transmission, and it sends in that one.

## The antenna analyser

`ana sweep` (`src/app/ana.c`) measures the SWR of the antenna over a band the radio transmits on, point by point: each
point is a short carrier of the tuning source at 1 W (`w=`, 0.5 to 1.2 W; on the 5 W board 0.5 W, 0.25 to 0.75 W). At
1.2 W (0.75 W) or less the protection does not trip on REF at all (`CPL_TRIP_OFF`: even an open or shorted line is safe
there, sim/pa), so the sweep runs into any antenna, also far from its resonance. Per point the relays switch, the
carrier runs 16 ms, FWD and REF are averaged over its last 10 ms and the relays switch back: about 50 ms a point, two
seconds for the default 41 points over the band (1 kHz inside its edges; `from=`, `to=` and `n=` choose others within
the band). Each point gives the SWR in the middle of the range the reading allows and the worst it allows (the
coupler's tables: the phase of the load moves REF within a range for each SWR) and the forward power. At 1 W the
diodes of the coupler cannot tell SWR 1.0 from about 1.3, so `ana status` gives the lowest point and, more useful at 1
W, where the SWR crosses 2 on either side and the middle of that window: the antenna's resonance. `ana points` lists
the points, and with `events on` each point comes as an event `ana_point` while the sweep runs. Afterwards the radio's
frequency, mode, split and XIT are as before. The operator's PTT or key (read directly, before core 1 has debounced
them), the TUNE button, any other transmission (CAT, VOX, a voice memory), tuning, a trip or `ana stop` end the sweep
at once, and the radio is back on the operator's frequency before a transmission of theirs begins. The analyser does
not run with the WSPR beacon, with the tuning locked or while transmitting.

The simulator's REF detector gives the middle of the ratio ranges the tables hold for the antenna's SWR at the forward
power (`coupler_ref_ratio_typ`), so that a sweep in it reads the simulated antenna's SWR; on the board the phase of
the load adds the spread of those ranges, which `swr_max` shows. The PC tests sweep 20 m into a simulated antenna
resonant at 14.150 MHz (`sim_set_antenna_res`, in the simulator's console `sim antenna res=14.15M q=40`: SWR 1 there,
the reactance rising as a dipole's, SWR 2 about f/(1.4 q) either side): the points in order, each reading within 3 %
of the antenna's SWR at its frequency, the power, the lowest point at the resonance and the window of SWR 2 around
it, the radio as before, and the sweep ended by `ana stop`, the PTT and a CAT transmission.

## FT8 in the radio

The FT8 screen decodes FT8 without a PC (`src/app/ft8rx.c`, with the protocol of
[ft8_lib](lib/ft8_lib/README.md): its search for the Costas arrays, the LDPC code, the CRC and the messages). The
receiver's audio (15.625 kHz, before the volume) is resampled to 6.4 kHz (64 taps in 16 phases, flat to 2.8 kHz,
−1.1 dB at 3 kHz; what would fold onto the band comes from above 3.36 kHz, where the receiver's channel filter of DIGU
is already 70 dB down), where two symbols of 0.16 s are 2048 samples: the FFT of `src/dsp` then
gives bins of 3.125 Hz, two a tone, as ft8_lib's waterfall wants them. Every 0.16 s, in step with the UTC slots, one
complex FFT takes two windows of two symbols, the last and the one 80 ms before it: two time steps a symbol, as
ft8_lib's demo has them. With one step a symbol, a signal whose symbols fall between the steps shows two symbols in
every spectrum and is lost however strong it is (the first version, which kept the larger of the two spectra in each
bin, mixed in the neighbouring symbol the same way). With two, every signal has a step that its symbol fills. The
waterfall keeps 200 to 3000 Hz of both steps and both sub-bins, in 4 bits a bin (84 kB for the 93 blocks of a slot;
with ft8_lib's 8 bits it would need 167 kB): the level against the spectrum's noise (the level 30 % of its bins lie
below), in steps of 2 dB from 2 dB under it to 14.5 dB over it, where weak signals are decided, then wider steps up
to 49 dB. No step is wider than 8 dB, so a signal's tone stays apart from what its neighbouring symbols and tones
leave in the other bins, up to some +28 dB in 2500 Hz; a stronger one starts to lose bits. Against 8 bits a bin (0.5 dB
steps, as ft8_lib keeps it) the 4 bits cost about 0.1 dB: the PC tests' study `osw_tests ft8wf` decodes the same
slots, alike to the sample, with both, 60 stations at each SNR; half are decoded at −18.8 dB with 4 bits and at
−18.9 dB with 8 (135 against 141 from −17 to −21 dB; the CI's workflow runs it when started by hand with the study
ft8wf). At 14.24 s into the slot
(a signal up to 1 s late is whole by then) the search (ft8_lib's, on these levels) looks for the Costas arrays in
120 steps (some 1.5 ms each on the RP2350) and keeps the best 120 candidates. They are decoded one after the other,
3 ms of core 0 a call of the loop, while the next slot begins: its first blocks overwrite only blocks the decoding
no longer needs. A candidate beside a message decoded already is the same signal and is skipped. ft8_lib decodes a
candidate (`ftx_decode_candidate`) from a small waterfall of its 79 symbols and 8 tones; its LDPC decoder is
`bp_decode` of ft8_lib, with its 4.4 kB of messages in the decoder's memory instead of on core 0's stack, and
a stop when it gets no closer (after 8 iterations, more than 12 checks failing and none fewer for 4). Each message
gets its SNR in 2500 Hz (its tones over the noise of their spectra), DT (against 0.5 s into the slot), the audio
frequency of its lowest tone (to some 2 Hz: the bins are 3.125 Hz apart), and its text; callsigns are kept for the hashed ones of
nonstandard messages (128, for 10 minutes). With `events on` each comes as an event `ft8`; `ft8 decodes` lists the
last slot's, strongest first.

The memory, 125 kB, is the part of the screens' memory (`gk_pool`) the FT8 screen's waterfall leaves free, so the
decoder runs only while the FT8 screen is shown. It needs UTC (`time`, or the front panel when it connects); without
it the screen still shows the waterfall.

`osw_tests ft8` sends messages of ft8_lib's encoder as audio into the receiver's ring, with white noise, through the
decoder on the simulated clock: a station on time and a strong one (+25 dB) late in the same slot (decoded by 14.3 s
into the slot, DT, frequency and SNR), a nonstandard callsign whole after CQ and then only as its hash (the decoder
gives it back from its table), the start without a clock, and 20 stations a slot over 300 to 2900 Hz and DT −0.25 to
+0.7 s at SNRs from −6 to −22 dB (the share decoded and the errors printed in the test's output). The simulated
band's FT8 stations send real messages (Q calls, which no country has), each with a DT of its own, and
`osw_tests gui` checks that the FT8 screen lists them.

### Transmitting

`src/app/ft8tx.c` sends the FT8 protocol's standard messages (packed and coded by ft8_lib's encoder) in the slots of
15 s, and runs the QSO the way the protocol has it:

| | we call CQ | we answer a CQ |
|---|---|---|
| 1 | `CQ <me> <locator>` | |
| 2 | they: `<me> <them> <locator>` | `<them> <me> <locator>` |
| 3 | `<them> <me> −12` (their SNR) | they: `<me> <them> −07` |
| 4 | they: `<me> <them> R−07` | `<them> <me> R−12` |
| 5 | `<them> <me> RR73`, logged | they: `<me> <them> RR73` |
| 6 | they: `<me> <them> 73`: complete | `<them> <me> 73`, logged: complete |

With AUTO on (`ft8_auto`, the default) the radio takes the next step by itself when the decodes of the other
station's slot bring its message to us; a call from another station during a QSO waits for the operator (a tap on
it). A message that brings no answer goes out again: CQ up to 12 times, the other messages 5, RR73 and 73 once more
when the other station repeats its message, else the QSO is complete. The radio transmits in the slots of the
other parity than the station it answers; its own transmissions are not decoded (the decoder keeps the slot before's
list). The tones are GFSK as the protocol defines them (`src/dsp/gfsk.c`: the steps between the 8 tones, 6.25 Hz apart,
through a Gaussian filter with BT 2, continuous in phase; 20 ms of raised cosine at both ends), made at the
transmitter's 15.625 kHz (`tx.c`, the source `digi`) at the audio frequency `ft8_hz` (1500 Hz) above the dial, in
DIGU. Symbol 0 begins exactly 0.5 s into the slot: the transmission is asked for 0.1 s before (the relays and the
drive take some 10 ms), and the chain counts its samples from that moment. An answer that is decided late (the decodes
come some 14.5 s into the slot before) begins up to 2 s into the slot, cut short at its beginning rather than moved,
so its DT stays 0 and the other station's decoder still finds it by the Costas arrays that are left. The power is
`ft8_w` (10 W), at most the band's limit, through the same protection as every transmission.

It needs the FT8 screen (which runs the decoder), UTC, the callsign (`set callsign`; of the locator the messages carry
the first four characters, and none when it is not set), DIGU, no beacon running and `tx_timeout` of 14 s at least. It stops when the screen
is left, the dial or the mode is changed, the clock is lost, the protection ends a transmission early, or the
operator transmits (the PTT takes over); `ft8 stop` and the keys stop it at once, fading out a transmission.

The QSO log (`src/app/qlog.c`) keeps the QSOs in 32 kB of flash above the settings: 32 bytes each (the callsign,
the locator, the reports, the time of the first message, the frequency, the power, the mode), 1024 QSOs; when it is
full, the oldest 128 go. A QSO is written once the transmitter is back in receive (a page of the flash parks core 1
for some 1 ms) and survives a power cut; a record cut short by one is passed over. Each record carries the parity of
the log's round, so the newest is found again after a restart even when it filled a sector to its end. `qso adif`
gives them for a logbook program on the PC (ADIF 3.1.4, with `STATION_CALLSIGN` and `MY_GRIDSQUARE` from the
settings).

`osw_tests ft8tx` checks the GFSK (the frequency between two symbols, smooth, and the ramps) and sends a message as
the transmitter makes it through the decoder, on time and 0.7 s late (decoded, at its frequency, DT 0); the log through
two rounds, a restart after a sector filled to its end, a record cut short, the list and ADIF; and on the simulated
board with the receiver on the simulated 40 m: the refusals, a CQ on at 0.4 s and off at 13.14 s into its slot, the
tones of its first 12 symbols at the RF (to 0.5 Hz), the power, then two QSOs with Q1SIM, the simulated band's station
that answers the radio (simband.c; it hears what the radio sends and answers in the next slot, 1234 Hz above the FT8
dial at some +3 dB, and calls CQ once a minute when it has nobody to answer): one from our CQ, one answering its CQ,
begun 1 s into the slot, both in the log with the reports. In the simulator, with a callsign set, CQ on the FT8 screen
brings Q1SIM's answer.

### FT4

FT4 is FT8's faster sibling: the same messages, the same code and QSO, in slots of 7.5 s; 105 symbols of 48 ms
(4 tones 20.83 Hz apart, four Costas arrays of four, each its own, and a ramp symbol at both ends), so it is some
3.5 dB less sensitive. The menu's FT4 shows the FT8 screen in FT4: DIGU on the band's FT4 frequency (3.575, 7.0475,
10.140, 14.080, 18.104, 21.140, 24.919, 27.045 and 28.180 MHz), the decoder and the transmitter in FT4; the keys, the
list, AUTO, the log and the console's `ft8` group are the same. On 11 m FT8 is on 27.265 and FT4 on 27.045 MHz, both
USB, as CB stations use them (JS8Call on 27.245 MHz is another mode); transmitting there needs what 11 m always needs
(JP203 cut, enabled in the settings).

The decoder takes the protocol when it starts (`ft8rx_start`). For FT4 it resamples to 10.67 kHz (256 outputs for 375
inputs, the same filter), where two symbols of 48 ms are 1024 samples: bins of 10.4 Hz, two a tone; a waterfall of
208 to 3000 Hz in 4 bits a bin (42 kB for the 156 blocks of a slot, half of FT8's). The search, with ft8_lib's FT4
sync score, begins 6.58 s into the slot (a signal up to 1 s late is whole) and looks at DT −0.6 to +1.0 s in 136
steps; ft8_lib decodes each candidate from a small waterfall of 105 symbols and 4 tones (it undoes FT4's scrambling of
the payload). The SNR is again in 2500 Hz, over the noise of the wider bins.

The transmitter sends FT4's GFSK with BT 1 (`gfsk.c`, 750 samples a symbol at 15.625 kHz), the amplitude rising over
the first ramp symbol and falling over the last (raised cosine). The first symbol begins 0.452 s into the slot, so
that the first Costas array begins at 0.5 s; that is where other FT4 programs are said to put it (a reimplementation
citing WSJT-X), not yet checked against WSJT-X on the air. An answer that is decided late begins up to 1 s into the
slot, cut short at its beginning. The log gives FT4 QSOs as `MODE` MFSK with `SUBMODE` FT4, as ADIF wants them.

`osw_tests ft8tx` sends FT4 as the transmitter makes it through the decoder (on time: its frequency to 6 Hz, DT, SNR;
begun 1 s into the slot, 12 of 105 symbols lost: still decoded; four slots each at −14, −15 and −16 dB: all decoded
at −14 dB, half at −15 dB, one at −16 dB, where WSJT-X is said to reach −17.5 dB), and on the simulated board with the
receiver on 7.0475 MHz: a CQ on at 0.35 s and off at 5.49 s into its slot, the tones of its first 12 symbols at the
RF (to 0.5 Hz), the power, the same two QSOs with Q1SIM
(it answers FT4 on the band's FT4 dial and calls CQ there every 30 s), the second begun 0.75 s into the slot, both in
the log as FT4 and in ADIF; and a CQ ended when the decoder changes to FT8. `osw_tests gui` opens FT4 from the menu
and checks the dial, the slots and the simulated FT4 stations in its list.

## SSTV in the radio

Slow-scan television: a picture as a tone, 1500 Hz for black and 2300 Hz for white, line by line over half a minute to
two minutes. Written 28 December 2026 and tried in the simulator: the modes, the sender's tones and the receiver
([`src/dsp/sstv.c`](src/dsp/sstv.c), after J. L. Barber (N7CXI), "Proposal for SSTV Mode Specifications", Dayton 2000),
receiving, painting, the kept pictures and sending.

![Three screens of the radio: a painted antenna mast with the text CQ SSTV and the painter's colours; the same picture on the air, with the time left and STOP; and the picture coming back from the station Q1TV](docs/ui/osw-ui-sstv.png)

*Painted, sent and come back, in the simulator: Q1TV of its invented band sends back the pictures it hears.*

| Mode | Lines | Time with its header | Colours |
|---|---|---|---|
| Martin 1 | 256 | 115.2 s | green, blue, red, one after the other |
| Martin 2 | 256 | 59.0 s | as Martin 1, half as long |
| Scottie 1 | 256 | 110.5 s | green, blue, red, the sync pulse before the red |
| Scottie 2 | 256 | 72.0 s | as Scottie 1, two thirds as long |
| Robot 36 | 240 | 36.9 s | brightness, with a colour difference for each pair of lines |

The modes are rows of one table, which sender and receiver share: the VIS code that names the mode and the parts of a
line with their times. A picture has 320 × 256 pixels in RGB565; Robot 36 sends its upper 240 lines. Not in this radio:
the PD modes (PD 120 has 640 × 496 pixels, too many for the RAM) and digital SSTV. When the header of a mode comes that
the radio does not have, the screen names it.

**The screen** (MENU: SSTV) receives while it is shown: the picture and the decoder take the memory that all screens
share. It changes from CW, AM or FM to the band's sideband; the dial stays, and a button takes the frequency on which
the SSTV stations meet (IARU Region 1: 3.735, 7.165, 14.230, 21.340 and 28.680 MHz). A picture begins with its header
and is drawn line by line. BY HAND starts one whose header was missed, with the mode the operator names; STOP ends one,
and so do a transmission and a change of the frequency by more than 1 kHz. A smaller turn of the dial is taken out of
the tones at once, so tuning does not disturb the picture. Meanwhile noise reduction and the automatic notch are off, as
they would take the tones away, and the filter is at least 2.7 kHz wide; the operator's settings come back when the
screen is left. The console's `sstv` does the same, and `events on` tells when a picture begins and ends
([`src/app/sstvrx.c`](src/app/sstvrx.c)).

**Painting** (PAINT, [`src/gui/paint.c`](src/gui/paint.c)): with the finger or a stylus on the picture itself, on white,
black, a colour or the test card, on the picture just received, or on a kept one (PICTURES, tap it, PAINT). Twelve
colours, a brush of 3, 7 or 16 pixels, an eraser that brings back what lies under the painting, and UNDO, stroke by
stroke back to the beginning. TEXT opens the keyboard of the CW screen, with the callsign and the usual words; the text
then lies on the picture in a frame: the finger moves it, a colour or a width changes it, PUT makes it part of the
picture. Its letters get an edge in black or white, so that they stand out on any ground. The upper 16 lines belong to
the callsign and the locator, and nothing paints over them. A painting is what it lies on and the list of its strokes,
two bytes a point, in the 17 kB of the shared memory that the picture leaves; when that is full, after some 8000 points,
the painting goes into the flash and on from there, and UNDO ends at that point.

**The kept pictures** (PICTURES, [`src/app/pics.c`](src/app/pics.c)): eight places in the flash. A received picture with
at least half of its lines is kept by itself when it ends (a button of that view, or `set sstv_keep`, switches that off);
without room the oldest one without a mark goes. A tap shows a picture at its full size with its date, frequency, mode
and signal, its mark and DELETE. Writing one takes about 2.5 s by the flash's data sheet, a sector at a time and the
header last, so that a power cut leaves the place empty. Meanwhile the receiver has gaps and the loudspeaker is silent;
it waits for the end of a transmission and never falls into a picture. A ninth place holds the painting under way: as
receiving and every other screen need the memory it lies in, it goes there first, and PAINT, "my painting", brings it
back. Before a new painting takes its place, the radio asks. Between the radio and the PC the pictures travel as PNG
files ([Test program](#test-program)).

**Sending** (SEND, [`src/app/sstvtx.c`](src/app/sstvtx.c)): the painting, a kept picture (PICTURES, tap it, SEND), the
one just received or the test card, with the operator's callsign and locator in its upper 16 lines. The view shows the
mode with its time, the frequency, the power, and what is missing if it cannot start. START, or SEND once more, sends; a
red line on the picture shows where the transmission is. STOP ends it, and so do RECEIVE, another screen and the PTT,
which takes over; the console's `sstv tx` and `sstv stop` do the same as the keys. After a whole picture the radio
receives again by itself, for the answer. In the transmitter the picture is a [source](#the-transmitter) of its own: the
phase runs on from tone to tone, so the envelope stays constant, and the protection, the relays and the limits of power
and time are those of every transmission. It needs the callsign (`set callsign`), a sideband mode, and a `tx_timeout`
(180 s at first) longer than the picture; `set sstv_w` is its power, 10 W at first, on the 5 W board 2 W.

**The sender** gives the tone of each sample as its mean over the sample's time, so the edges lie where the table has
them and no error adds up.

**The receiver** takes the receiver's audio (15.625 kHz). A band-pass, a mixer to 0 Hz and a decimation by 3 give 5208
samples a second, of which it keeps the last 0.4 s: 8 of its 13.6 kB. In detail:

- **The header:** the leader of 1900 Hz shows how far the dial is off (up to 250 Hz), and the mixer takes that out. Then
  a correlation over the whole code decides: each of its bits, the parity, the stop bit.
- **The lines:** each sync pulse is correlated with what it should look like, together with the tones beside it. From
  its place a Kalman filter keeps the start of the lines and the ratio of the two clocks: a difference of 100 ppm, which
  would slant Martin 1 by 25 pixels, is gone after the first lines. The pulse's own frequency holds the tuning. A line
  whose pulse is lost runs on.
- **The pixels:** the scan is filtered, narrower the weaker the signal is, and a pixel is the mean frequency over its
  time, in which weak samples count less.
- **Without a header** (the picture was found late), the operator picks the mode and starts by hand: the pulses of a few
  lines, added up over the time of a line, show where the lines begin. The same finds them again after a gap in the
  sender's sound.
- **The end:** when no pulses have come for 10 s, the picture is broken off, and what was drawn from the noise since is
  cleared.

Measured on the PC (`osw_tests sstvsnr`), through a channel of 300 to 2700 Hz, 30 Hz off tune and with clocks 40 ppm
apart: the mean error of a picture's colours, of 255.

| SNR in 2500 Hz | clean | 20 dB | 15 dB | 10 dB | 7 dB | 5 dB | 3 dB | 0 dB |
|---|---|---|---|---|---|---|---|---|
| Martin 1 | 1.1 | 5.4 | 6.9 | 9.3 | 11.1 | 12.8 | 15.7 | 23.1 |
| Martin 2 | 2.2 | 6.6 | 8.3 | 10.6 | 12.5 | 14.1 | 16.8 | 24.1 |
| Scottie 1 | 1.2 | 5.4 | 6.9 | 9.3 | 11.1 | 12.7 | 15.6 | 23.2 |
| Scottie 2 | 1.8 | 6.2 | 7.9 | 10.2 | 11.9 | 13.7 | 16.3 | 23.9 |
| Robot 36 | 2.7 | 9.2 | 11.1 | 14.2 | 16.6 | 18.8 | 22.7 | 31.2 |

At 10 dB a picture is good, at 3 dB one can still tell what it shows. Of 200 headers, up to 200 Hz off tune, 198 were
found at −3 dB and 158 at −5 dB; six hours of noise gave no false one.

`osw_tests sstv` sends every mode and receives it again: clean; at 10 dB with the dial 100 Hz off and the clocks 100 ppm
apart; started by hand after 12.3 s; broken off after 20 s; with a gap of 25 ms in its sound. The error of each picture
has a limit. As a mistake in the shared table would show in neither sender nor receiver, both are held against another
encoder, [pySSTV](https://github.com/dnet/pySSTV) (MIT): `tools/gen_sstv_ref.py` writes the tones it sends for colour bars
to `test/sstv_ref.h`; the table must have its times, the sender its tones, and the receiver must show the bars in their
colours. With `OSW_WAV_DIR=<folder>` the test also writes a transmission of every mode as a WAV file, for an SSTV program
on a PC.

The way through the transmitter costs the picture little: the filter of the sideband, the polar chain, the PWM and the
Si5351, on the simulated board into Q1TV's receiver. The mean error of the test card's colours, of 255, without its
finest lines:

| | Martin 1 | Martin 2 | Scottie 1 | Scottie 2 | Robot 36 |
|---|---|---|---|---|---|
| the sender's tones straight into the receiver | 0.8 | 1.7 | 0.8 | 1.4 | 2.3 |
| through the transmitter | 0.9 | 2.1 | 0.9 | 1.7 | 3.0 |

After the last line the transmitter sends 30 ms of black: without them the fade would take the last 10 to 20 pixels of
Martin and Scottie. A whole Martin 1 with the power set at first stays far from the limit of the heat into SWR 1: by the
protection's estimate no transistor gets hotter than 59 °C with the sensor at 40 °C, on every band of both boards. Into
SWR 2, with the sensor at 60 °C, it reaches 117 °C on the 25 W board and 123 °C on the 5 W board, still at full power
(it is held at 125 °C).

`osw_tests sstvrx` receives on the simulated board: Q1TV of the [simulator](#simulator) on 20 m through the detector,
the filters and the receive DSP onto the display, with the dial turned by 60 Hz in the middle of the picture; by hand
in the middle of the next; in the lower sideband on 80 m; and it checks that the receiver's settings come back.
`osw_tests pics` keeps, marks, overwrites and deletes pictures, with a transmission and a power cut in between, and sends
one to the PC and back. `osw_tests paint` paints: every pixel of a stroke against the distance from its line, forty steps
of a wild painting back one by one, the eraser over all of it, texts, a full list; then the same on the screen with the
finger, over receiving, other screens and a transmission and back. `osw_tests sstvtx` sends: what the radio says when
the callsign, the stage, the mode or the time limit is wrong; the test card through the whole transmitter to Q1TV and
back onto the display; STOP, the PTT, a missing antenna and another screen in the middle of a picture; paintings, kept
and received pictures; both boards.

## Calibration

Milestone M3, written 24 December 2026 ([`src/app/txcal.c`](src/app/txcal.c)): the calibrations run as sequences on
core 0, from the console's group `cal` or from the self-test screen. While transmitting, K901 hangs the receiver on
the coupler's tap, 87 to 91 dB below the antenna line, so the radio hears its own transmitter and measures itself
([docs/02](../../docs/02-polar-simulation.md), the self-calibration); a routine that transmits needs `tx arm` and a
dummy load, as every test transmission, and gives the heartbeat itself.

| Routine | What it does |
|---|---|
| `cal polar [w=]` | the polar transmitter: a two-tone with the calibration as it is; a carrier stepped from 0 to full, each step between two at full (the drift of phase and level between the transmitter's clock and the codec's drops out), which gives the stage's output over its supply, magnitude and phase; the Si5351's latency swept with that characteristic inverted, until the distortion has risen 6 dB on both sides of its least (it grows with the square of the latency's error; the centre of the parabola through the points up to 10 dB above the least is the latency, so a flat bottom, where the stage's other distortion sets a floor, does not decide it); the two-tone again. The band keeps the result if it is not worse. About 3 s at the band's power |
| `cal iqtap [w=]` | the receiver's I/Q balance on the own carrier through the tap (1 W, on the 5 W board 0.2 W), as `rx iqcal` does on a signal generator |
| `cal smtap [w=]` | the S-meter of the band through the tap (2 W, on the 5 W board 0.4 W): the tap is a known attenuator, so no signal generator is needed |
| `cal freq <Hz> [apply]` | the crystal against a carrier of known frequency: WWV on 5, 10 or 15 MHz, CHU on 7.85 MHz, RWM on 9.996 or 14.996 MHz (receive only) |
| `cal hold [w=]` | a carrier for the meters, up to 60 s; meanwhile `cal pwr <W>` takes a wattmeter's reading for the power reading and `cal venv [<V>]` a multimeter's reading of V_ENV |
| `cal vin <V>`, `cal ipa` | the input voltage against a multimeter; the zero of the PA's current sensor (receive) |
| `cal stage` | the first power on a band's stage, before the heat sink goes on: is its transistor soldered well, does its driver work? V_ENV stays at 1.9 V at most (0.6–0.8 W, on the 5 W board 0.15 W), where neither a short nor an open joint breaks anything. The current at rest first, then 0.3 V, where a short draws amperes instead of 0.1 A, then 1.9 V: current and forward power against the design. The verdict: "works as designed", "a short", "the transistor does not switch: an open joint (gate, drain, source), or its driver", or current without power (the network, its relay or the low-pass filter) |
| `cal sweep [w=] [n=]` | the check of the windings and the helper for tuning a class E stage: power and efficiency at 3 to 15 frequencies across the band, with a verdict ("as designed", or "low somewhere: check the stage's windings and the low-pass filter") |

Each routine reports its end as the event `cal` and in `cal status`; `cal stop` ends it and its transmission, and
`cal save` keeps the results in the flash. The self-test screen guides through the touch, `iqtap`, `smtap` and
`polar` per band and `freq` once, saving each good result; `cal show` gives `rx_cal`, the receive calibrations done
per band. `osw_tests txcal` runs each routine on the simulated board, whose stage has an AM-AM and AM-PM of its own
and whose Si5351 a latency (`sim pa`, `sim tx`, `sim xtal`), and checks that each finds them; it also gives the stage a
short, an open joint and an open network (`sim stage`). `osw_tests gui` runs the S-meter step from the self-test screen.

What `cal stage` cannot see is a joint that is only poor: the EPC2052 has several bumps for the drain and for the source,
and with one of them open or full of voids the stage gives the same power from the same current. Only its transistor
gets warmer. A thermal camera shows that before the heat sink is on, an X-ray at any time.

### The calibration follows the antenna

`cal polar` is made into a dummy load, and into an antenna that is not 50 Ω the stage bends the phase otherwise: into
SWR 2 the intermodulation of −43 to −50 dBc comes to −29 to −40 dBc at the worst angle
([the calculation](../../sim/pa/README.md#the-calibration-and-the-antenna)). So the calibration follows the antenna
while the radio transmits SSB (29 December 2026; [`src/dsp/pdtrack.c`](src/dsp/pdtrack.c) has the method,
[`src/app/txfollow.c`](src/app/txfollow.c) is its place in the radio). It needs no tone, no pause and no button:

1. Core 1 records 5.4 ms of what it sends, the supply asked for and the phase the Si5351 runs, and what the receiver
   hears of it at the tap.
2. Core 0 finds how much later the tap comes, takes off the 12 kHz between the carrier and the receive LO, and fits the
   stage's characteristic, its output over its supply in 16 points, to the last 40 of these stretches, about a second of
   speech. This is the stage itself, not what the correction in use leaves over: a wrong table does not lead it astray.
   Points that the voice has not reached follow their neighbours.
3. Every third stretch the transmitter gets the predistortion that fits, and the delay of the envelope against the
   phase, which the antenna shifts by some microseconds through the envelope's filter.
4. When the known characteristic suddenly explains less, the antenna is another one: what was learnt before is forgotten
   at once.

In the simulator, with the stages as computed (`sim pa real`) and a voice at the microphone, the third-order
intermodulation of two tones in dBc, at the worst of eight angles (`osw_tests followswr`):

| Board, band | Dummy load | SWR 1.5, calibrated into 50 Ω | ... after 2 s of speech | SWR 2, calibrated into 50 Ω | ... after 2 s of speech |
|---|---|---|---|---|---|
| 25 W, 80 m | −48 | −36 | −47 | −31 | −46 |
| 25 W, 40 m | −49 | −37 | −47 | −32 | −47 |
| 25 W, 20 m | −49 | −42 | −47 | −36 | −46 |
| 25 W, 10 m | −48 | −38 | −46 | −34 | −44 |
| 5 W, 80 m | −47 | −37 | −46 | −34 | −46 |
| 5 W, 40 m | −45 | −38 | −45 | −36 | −44 |
| 5 W, 20 m | −46 | −40 | −44 | −36 | −43 |
| 5 W, 10 m | −44 | −36 | −42 | −33 | −41 |

The [power is held](#the-power-towards-the-antenna) meanwhile. With the V_ENV of the table, and up to 1.9 times the
power, the last column would be up to 1 dB better.

- **What it learns from:** speech from the microphone, the PC or a voice memory in USB, LSB and the data modes, and the
  two-tone. Silence, a whisper, a steady tone (FT8, CW, a carrier), AM and FM teach it nothing and change nothing; nor
  does a stretch that the receiver heard clipped, or one in which it hears something else than the own signal.
- **What stays as it is:** the power and every limit. At full scale the transmitter asks for the supply that the
  protection allows and never for more, whatever has been learnt.
- **How long it is kept:** in RAM, for each band, until the radio is switched off. It starts from the band's
  `cal polar`, and a new one takes its place; without one it starts from an ideal stage and is at −40 dBc or better
  after a second.
- **The console:** `cal follow` says what it has learnt: the stretches used and dropped, what the characteristic leaves
  unexplained of the tap's signal, the tap's delay, and how far the phase and the gain lie off the calibration; `cal
  follow forget` goes back to the calibration, `set follow 0` switches it off.

`osw_tests follow` tries the method on a stage known exactly, then the radio on both boards: at the antenna, with
silence, tones, AM and FM in between, with an antenna that changes while somebody speaks, after a calibration, and
without one. What the simulator cannot tell is how the tap sounds on the board while it transmits; two tones into 75 and
100 Ω will show it there.

## Simulator

The firmware also runs on simulated devices: the same application, console and screens, with a simulated codec whose
receiver hears an invented band ([`platform/host/simband.c`](platform/host/simband.c)). SSB stations talk in overs,
CW sends real Morse, FT8 keeps its 15 s slots by the clock (FT4 its 7.5 s on 40 and 20 m), Q1TV sends SSTV pictures on
80, 40, 20 and 10 m (test pictures in Robot 36, Scottie 1 and Martin 1 in turn, the first one a few seconds after the
receiver has come to its frequency) and sends back a picture that the radio sends there, broadcasters fill 41 m in AM, 11 m has FM and AM; the call signs (Q…) belong to no
country, and the levels on 20 m follow the mockup. What you hear is the firmware's own [receiver](#the-receiver).

- **In the browser:** [technikweber.github.io/OpenShortWave/sim](https://technikweber.github.io/OpenShortWave/sim/),
  compiled to WebAssembly by the workflow `web page and release` on every push and published with the 3D view. The
  mouse is the touch, the wheel or the arrow keys the encoder; BTN1, BTN2 and the encoder's push are buttons below the
  screen, and a console takes every command. The button Sound plays the receiver through the PC's loudspeakers
  (WebAudio, 15.625 kHz), with the radio's volume next to it.
- **On the PC:** `osw_sim --gui`, then for example `gui tap x=340 y=200` (tunes 10 kHz up), `gui key 1` and
  `gui pick 3` (40 m), `gui shot file=screen.png`. An empty line lets 20 ms pass, as every line does, and `--utc <s>`
  sets the clock at the start (Unix seconds): two runs then give the same pictures. `sim mic voice` puts somebody at
  the microphone, `sim mic 1000` a tone.
- **Either board:** the 25 W board, or with `--board 5w`, in the browser with `?board=5w` behind the address, the 5 W
  board: its ID, its stage with its limits, its sensors and its tap. `sim supply 0` pulls the plug of the 13.8 V,
  `sim supply 13.8` puts it back.
- **The antenna:** `sim antenna swr=2 deg=180` hangs one of SWR 2 with that angle of its reflection on the radio, and
  `sim pa real` puts the class E stages in as [sim/pa](../../sim/pa/README.md#the-calibration-and-the-antenna) computes
  them for it, up to SWR 2, with the filter of the envelope. Without it the stage is ideal, whatever hangs on it.
- **In the tests:** `osw_tests gui` draws the screen and checks it pixel by pixel, tunes by tapping and dragging and
  works through the sheets; the CI keeps the screenshots (artifact `osw-sim-report`, folder `screens`). The workflow that
  publishes the page runs its WebAssembly first ([`test/web_smoke.mjs`](test/web_smoke.mjs), for both boards): the
  receive screen, the sound, and a picture painted with the mouse, sent and come back.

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

For example `keys map btn2 short ptt_hold`, then `set save`. Turning the encoder tunes by the step, faster when turned
fast (×2, ×5, ×10). The action `knob_fn` changes what it does: frequency, volume (2 % per detent), filter, RIT (10 Hz
per detent), the band's power (1 W per detent, 0.5 W on the 5 W board; a transmission follows at once), and back; the
line under the frequency says it while it is not the frequency. As the encoder push has a double press, its short
press acts 300 ms after the release (a second push within that is the double press); a radio with saved settings from
before keeps its old map until `keys defaults` and `set save`.

**The knob rests while the display is touched** (the owner's wish of 29 December 2026): the hand that paints a picture
for SSTV or taps lies over the knob, which is sunk into the lid beside the display. From the touch until half a second
after it, turning and pushing do nothing, and nothing comes after; the mark under the tuning step turns grey, and the
line under the frequency says so when somebody turns all the same. The two buttons keep working, and so does everything
that ends a transmission: a push during a transmission counts, and letting go of a PTT on the knob always ends it. A
touch longer than 10 s is no finger (a panel out of order, something that lies on it), and the knob works again. `set
knob_quiet 0` switches it off.

### CB channels

On 11 m, and only there, the knob steps through the CB channels (the owner's wish of 29 December 2026): 1 to 40 on
26.965 to 27.405 MHz, in their own order (channel 23 is 27.255, 24 is 27.235, 25 is 27.245 MHz), then the further German
channels 41 to 80 on 26.565 to 26.955 MHz, and from 80 to 1 again. The channel stands large before its frequency.

- **To the frequency and back:** the box CH switches between the two, a tap on the channel goes to the frequency, and so
  does the push of the knob, which picks the tuning step: on 11 m the channels come after the largest step. The choice
  is a setting (`cb_knob`), kept with `set save`; the channels are the standard.
- **The mode:** from SSB the band begins in FM, which most stations use there; AM, CW and the data modes stay. From the
  channels to another band FM and AM go, and its usual sideband comes back.
- **Beside a channel** the display shows the frequency, and the first detent goes to the nearest channel.
- **A tap or a drag in the spectrum** ends on the nearest channel, and the scan of the band goes from channel to
  channel.
- **The console:** `channel` says on which one the dial is, `channel 19` tunes to one; `freq` and the front panel in the
  browser give it as well.
- **Receiving** works on all 80 channels, always. **Transmitting** has one lock for all of them: with JP203 cut and
  `set tx11 1` the radio transmits on 1 to 80, without both on none. In the simulator `sim jp203 cut` cuts the jumper.

`osw_tests knob` tries both, the knob at rest and the channels, on the simulated radio.

## Settings

`set show` lists them: callsign, locator, language, ITU region, theme, backlight, the board (`board`, 25w or 5w: no
transmitting before it is set, [Two boards](#two-boards)), the fitted PA stages (bit 0 80 m to bit 3 10/11 m; none until
set: no transmitting before that either), 11 m (JP203 must be cut as well), the longest transmission, the power limit
per band (the board's 25 or 5 W at most, 11 m included), the tuning carrier, the controls, the encoder,
the keyer (`keyer` 0 straight, 1 iambic A, 2 iambic B; `wpm`), the key jack as PTT in the voice modes
(`key_as_ptt`, for a foot switch), the transmit audio (`tx_audio`), the microphone's gain (`mic_gain`, dB), the CW
hang (`cw_hang`, ms), the sidetone (`sidetone`, percent of the volume), the monitor (`monitor`, percent of the
volume), the compressor (`comp`, dB), the equaliser (`eq_low`, `eq_mid`, `eq_high`, dB) and VOX (`vox`, `vox_level`,
`anti_vox`, `vox_hang`), the WSPR beacon (`wspr_dbm`, `wspr_pct`) and FT8 and FT4 (`ft8_w`, the power in W; `ft8_hz`,
the audio frequency; `ft8_auto`, the automatic sequence), SSTV (`sstv_w`, the power in W; `sstv_mode`, the mode of a
picture that is sent; `sstv_keep`, the received ones kept by themselves), the calibration that follows the antenna
(`follow`), the CB channels on the knob (`cb_knob`) and the knob at rest while the display is touched (`knob_quiet`);
the CW memories with `cw mem`, the memory channels with `mem store`. The settings screen
(MENU: Settings) shows the same list.
The VFOs, the mode and the memory channels are kept with `set save` too. The calibration is kept apart: `set
defaults` leaves it alone.
