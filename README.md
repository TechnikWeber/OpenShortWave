# OpenShortWave — an open SSB transceiver for 80, 40, 20 and 10 m

<p>
  <img alt="Status: PCB routed, not built yet" src="https://img.shields.io/badge/status-PCB%20routed%2C%20not%20built-orange">
  <a href="https://github.com/TechnikWeber/OpenShortWave/actions/workflows/ci.yml"><img alt="tests" src="https://img.shields.io/github/actions/workflow/status/TechnikWeber/OpenShortWave/ci.yml?branch=main&label=tests"></a>
  <a href="https://github.com/TechnikWeber/OpenShortWave/actions/workflows/hardware.yml"><img alt="ERC and DRC" src="https://img.shields.io/github/actions/workflow/status/TechnikWeber/OpenShortWave/hardware.yml?branch=main&label=ERC%20%2B%20DRC"></a>
  <img alt="Platform: RP2350 (Pico 2)" src="https://img.shields.io/badge/platform-RP2350%20%28Pico%202%29-blue">
  <img alt="Bands: 80, 40, 20, 10 m" src="https://img.shields.io/badge/bands-80%20%7C%2040%20%7C%2020%20%7C%2010%20m-blue">
  <a href="hardware/README.md#fabrication-files"><img alt="PCB: about 8 $ each (5 pcs at JLCPCB, net)" src="https://img.shields.io/badge/PCB-%E2%89%88%208%20%24%20each%20%285%20pcs%2C%20net%29-blue"></a>
  <a href="#license"><img alt="License: CERN-OHL-P / MIT / CC BY" src="https://img.shields.io/badge/license-CERN--OHL--P%20%2F%20MIT%20%2F%20CC%20BY-green"></a>
  <a href="https://hackaday.com/2026/12/08/an-ssb-transceiver-using-polar-modulation/"><img alt="Featured on Hackaday" src="https://img.shields.io/badge/featured%20on-Hackaday-black"></a>
</p>

<p>
  <a href="#research-polar-linear-or-hybrid"><b>Research</b></a> &nbsp;·&nbsp;
  <a href="docs/02-polar-simulation.md"><b>Full report</b></a> &nbsp;·&nbsp;
  <a href="#getting-started-the-si5351-quick-test"><b>Si5351 quick test</b></a> &nbsp;·&nbsp;
  <a href="https://technikweber.github.io/OpenShortWave/flash/"><b>Web flasher</b></a> &nbsp;·&nbsp;
  <a href="https://technikweber.github.io/OpenShortWave/3d/"><b>3D model</b></a> &nbsp;·&nbsp;
  <a href="#the-board-osw-v02"><b>The board</b></a> &nbsp;·&nbsp;
  <a href="hardware/osw/osw.pdf"><b>Schematic</b></a> &nbsp;·&nbsp;
  <a href="hardware/osw/osw-bom.csv"><b>BOM</b></a> &nbsp;·&nbsp;
  <a href="hardware/LAYOUT.md"><b>Layout</b></a> &nbsp;·&nbsp;
  <a href="#production-data"><b>Production data</b></a> &nbsp;·&nbsp;
  <a href="#roadmap"><b>Roadmap</b></a> &nbsp;·&nbsp;
  <a href="https://technikweber.github.io/2026/openshortwave-erst-gerechnet-dann-gebaut/"><b>Blog post (German)</b></a> &nbsp;·&nbsp;
  <a href="#prior-art"><b>Prior art</b></a> &nbsp;·&nbsp;
  <a href="https://hackaday.com/2026/12/08/an-ssb-transceiver-using-polar-modulation/"><b>Hackaday article</b></a>
</p>

<br>

> **Featured on Hackaday:** [An SSB Transceiver Using Polar Modulation](https://hackaday.com/2026/12/08/an-ssb-transceiver-using-polar-modulation/) by Jenny List,
> 8 December 2026: "perhaps one to watch".

> **Branch `osw-25w`: board v0.3 at 25 W, placed, not routed (22 December 2026).** v0.3 puts a 25 W polar
> transmitter inside the radio: one EPC2052 GaN transistor with an LMG1020 driver per band under one heat sink, an
> envelope converter for 3 A, a board of 275 × 150 mm. What changed: [hardware](hardware/README.md#what-changed-from-v02);
> the computation: [sim/pa](sim/pa/README.md#25-w-for-board-v03). The images of this page show v0.3; its text still
> describes v0.2 (5 W), which stays on `main`.

![The board in 3D with its 4″ display on four standoffs over the front left](hardware/images/osw-3d-display.png)

*OSW v0.3 as fitted in the first build (transmitter on 20 m and 11+10 m), with its 4″ display on four 17 mm
standoffs over the front left, its glass above the toroids for a flat front plate, and the heat sink of the 25 W
stages at the front right; placed, not routed (22 December 2026). From above, with every part and without the
display: [hardware](hardware/README.md).*

**[→ Interactive 3D model](https://technikweber.github.io/OpenShortWave/3d/)**: turn the board in the browser, zoom
in, hide the display; on a phone as well. It is published from `main` and shows v0.2 until v0.3 is merged.

**A shortwave SSB transceiver you can build, understand and repair: open hardware, open firmware, discrete parts.**

OpenShortWave is a 5 W SSB transceiver for 80, 40, 20 and 10 m, built around a Raspberry Pi Pico 2 (RP2350), an Si5351
synthesizer and parts that stay available for years: 74-series logic, standard op-amps, a 24-bit audio codec, BS170
MOSFETs. There is no single-chip transceiver in it. It works on its own with a display, a knob and a speaker, and
from a computer over USB (audio and CAT). A 25 W amplifier module is developed alongside, in the outline of the radio:
it stacks under the radio or goes into its own case, and so will an automatic antenna tuner. The band filters and the
PA networks of all four bands sit on the board and are switched by relays.

The transmitter is a **polar** transmitter: the firmware splits the SSB signal into an envelope and a phase, a
switching PA produces the phase and its supply voltage follows the envelope. That is efficient and needs few parts,
but it only gets clean with careful timing and a self-calibration, so the radio measures its own transmitter through
its own receiver. Most of the quality is in the firmware.

> **Status: designed and simulated, the phase source measured on the bench; the board is not built yet.** The
> transmitter principle was chosen by simulation on 2 December 2026. Every curve below is computed and can be re-run:
> in [`sim/polar/`](sim/polar/) with assumed PA data, in [`sim/pa/`](sim/pa/) and [`sim/filters/`](sim/filters/) with
> the component values of the board, the antenna tuner in [`sim/tuner/`](sim/tuner/), the bending of the board in
> [`sim/mech/`](sim/mech/). The schematic of OSW v0.2, the product board, is complete for all four bands with every part
> fitted (ERC clean, 10 December 2026). The board is routed and checked (15 December 2026: DRC and ERC without
> errors or warnings, every critical way within its target), and its Gerbers are ready
> ([the PCB](#the-pcb), [fabrication files](hardware/README.md#fabrication-files)). The biggest risk of the polar
> transmitter is checked on the bench: in the [Si5351 quick test](#getting-started-the-si5351-quick-test) a module
> followed the phase updates on all four bands (18–20 December 2026). The next step is the first board — see
> [the roadmap](#roadmap).

---

## Why this exists

The uSDX, the (tr)uSDX and the QRP Labs QMX showed that a small polar SSB transceiver works, and that it can be
cheap. They are not open in the way that lets others build on them: the QMX firmware is closed and encrypted, and
the (tr)uSDX files are under CC BY-ND, which allows no derivatives. Many projects also lean on single chips that
come and go.

OpenShortWave wants to be the one people can fork:

- **Open under permissive licences** — CERN-OHL-P for the hardware, MIT for the firmware, CC BY for the documents.
  Build it, change it, sell it.
- **Discrete and long-lived parts** — no part that is the only source of a function, and the RP2350 has a
  production commitment until at least 2045.
- **Self-testing and self-calibrating** — the radio measures its own transmitter through its receiver, so a builder
  does not need a lab to get a clean signal.
- **Easy to build** — SMD parts for an assembly service such as JLCPCB, or by hand like the first board; a few
  through-hole parts and toroids by hand.
- **Numbers before solder** — every design decision is backed by a calculation that anyone can re-run.

## Design in one page

**Receiver:** antenna → low-pass → T/R relay → band-pass → Tayloe quadrature sampling detector (74CBT3253C, LO from
the Si5351 through a 74LVC74A) → low-noise op-amps → 24-bit codec → DSP on the RP2350.

![Receiver: the chain, and the Tayloe detector enlarged](docs/figures/receiver.svg)

- The Tayloe detector is a four-way switch. It connects the input in turn to four capacitors, each for a quarter of
  the RF period. A station on the receive frequency charges each capacitor to the same part of its sine wave; one
  1 kHz off makes that part wander, and the capacitor voltages swing at 1 kHz: the signal, mixed down to audio.
- Two differential amplifiers make I from 0° and 180°, and Q from 90° and 270°. With I and Q the software tells
  signals above and below the receive frequency apart and suppresses the unwanted sideband.
- Two cheap logic chips, nothing to wind, low loss, and strong signals do no harm. With the source resistance the
  capacitors also form a narrow filter, ±24 kHz around the receive frequency. Run backwards, the same circuit is a
  QSE, as in the hybrid transmitter of the research below.

**Transmitter (polar):** the RP2350 splits the SSB signal into envelope and phase.
- **Phase:** Si5351 frequency updates over I²C, timed by the PIO → gate driver → class E PA with 3 × BS170 and a
  network per band.
- **Envelope:** center-aligned PWM at 384 kHz → synchronous buck → LC low-pass of order 4 → PA supply.
- **Hybrid** (codec DAC → QSE → limiter as the phase source): an assembly option on dev board v0.1, left out of
  OSW v0.2; the tag `devboard-v0.1` keeps it, in case the Si5351 turns out worse in reality than in the simulation.
- **Output:** T/R relay → low-pass → SWR bridge → antenna.

![Polar transmitter: the receiver measures the radio's own transmitter](docs/figures/polar-block-diagram.svg)

**Bands:** a fixed bank on the board. Each band has a class E network, a 7th-order low-pass and a band-pass, each
behind a relay. 11 m is received through the 10 m filters; transmitting there is locked.

**Self-test and calibration:** a resistive tap from the antenna output feeds the receiver. The radio measures delay,
AM-AM, AM-PM, drive feedthrough and I/Q balance of its own transmitter and corrects them in firmware.

| Topic | Decision |
|---|---|
| Bands | 80, 40, 20 and 10 m on one board, switched by relays, all fitted; 11 m receive only |
| Modes | SSB; CW and digital modes (FT8) over USB; AM and FM later, the hardware is prepared for them |
| Transmitter | polar: class E PA, envelope by a synchronous buck, phase from the Si5351 |
| Power | 5 W in the radio; a 25 W PA module developed alongside, stackable under the radio |
| Antenna tuner | a third module under the radio (concept): L network in binary steps with bistable relays, tuned by the radio, supplied from the accessory port ([computed](#antenna-tuner-concept)) |
| Control | standalone (4″ TFT with touch, encoder, speaker, microphone) and over USB (audio + CAT); remote operation over USB and a computer at the radio |
| Supply | 9–16 V; a battery module (4S LiFePO4) later, the main board is designed for it |
| Build | SMD parts by an assembly service such as JLCPCB, or by hand (the first board); through-hole parts and toroids by hand |
| Cost | parts ≈ 60–80 € with four bands, ≈ 45–65 € with one ([estimate](docs/01-architecture.md#11-cost-updated-rough-estimate-when-buying-from-lcscjlc)) |
| Licences | CERN-OHL-P-2.0 (hardware), MIT (firmware, tools), CC BY 4.0 (documents) |

The documents behind these decisions: [research and concept](docs/00-research-and-concept.md) and
[architecture and decision log](docs/01-architecture.md).

## Research: polar, linear or hybrid

The question of 2 December 2026: how clean can a polar SSB transmitter built from these parts be, which error limits
it, and can open firmware beat the known limit of the QMX class (≈ −34 dBc IMD3)? A complex-baseband simulation
models the Si5351 phase path, the PWM envelope path and a switching PA with AM-AM, AM-PM and drive feedthrough. It is
checked against limiting cases and a closed-form result. The full report with all tables is
[docs/02-polar-simulation.md](docs/02-polar-simulation.md).

### Three ways to an SSB signal

![Three ways to an SSB signal](docs/figures/three-ways.svg)

- **Linear:** the Pico computes the SSB signal as I and Q, the codec DAC puts them out, a QSE mixes them up to RF,
  and every following stage may only make that signal bigger: a pre-amplifier, a driver with two BD139 and a
  push-pull class AB PA with two IRF510. About 50 % efficiency at full power and much less at lower levels, so the PA needs a heat sink; a bias
  current to track, two or three transformers and 40–50 dB of gain on a board that likes to oscillate. Without
  predistortion such a PA reaches −30 to −36 dBc IMD3 (research, not simulated). In return it is broadband.
- **Polar:** the Si5351 delivers a square wave whose edges sit where the sine should cross zero; three BS170 switch
  with it in class E, and a resonant network turns it back into a sine, at 80–85 % efficiency at every level. The
  output amplitude follows the PA supply, so the envelope sets the supply: a 384 kHz PWM, a buck converter and a
  4th-order LC filter make V_ENV from 0 to 11 V. Envelope and phase run apart and must meet within a few
  microseconds, and it only gets clean with a predistortion the radio measures itself.
- **Hybrid:** DAC and QSE make a small, finished SSB signal, and a fast comparator, the limiter, turns it into a
  square wave: the amplitude is gone, the phase stays. It drives the same class E stage; the envelope comes from the
  buck converter as in polar. The phase no longer goes through the Si5351.

| | linear | polar | hybrid |
|---|---|---|---|
| Phase from | QSE | Si5351 | QSE and limiter |
| PA | 2 × IRF510, class AB | 3 × BS170, class E | 3 × BS170, class E |
| Efficiency | ≈ 50 %, less when quiet | 80–85 % | 80–85 % |
| Heat sink | yes | no | no |
| Two-tone IMD3 | −30 to −36 dBc | −43 dBc | −51 dBc |
| The tricky part | oscillation, heat | the Si5351 updates | I/Q balance, feedback into the limiter |

IMD3 of linear from the research, without predistortion; polar and hybrid simulated with predistortion and assumed PA
data (S3 and S4 below).

### The phase path and its bottleneck

The Si5351 knows no phase, only frequencies. The firmware keeps writing new frequencies over I²C, chosen so that the
output reaches the wanted phase at the next update. The standard test of an SSB transmitter shows why that is hard:
two tones of equal level, here 700 and 1900 Hz.

![A two-tone signal split into envelope and phase](docs/figures/two-tone-envelope-phase.svg)

- The envelope falls to zero 1200 times a second, and at every null the phase jumps by 180°. Between two updates
  the Si5351 phase runs linearly, so it turns the jump into a ramp over a whole update interval.

![One envelope null enlarged, at 16 000 updates per second](docs/figures/null-crossing.svg)

- **Null-synchronous updates** (a firmware method of our own) centre an update interval on every envelope null, and
  **projection** lets the envelope follow the phase the Si5351 actually runs. Together they make the error less than
  half as large and move it to where the envelope is smallest.

![IMD3 and adjacent channel over the Si5351 update rate](sim/polar/results/fig1_phase_path.png)

- Every doubling of the update rate gains ≈ 12 dB.
- One update is ≈ 47 I²C clocks: ≈ 8 kS/s at 400 kHz (the datasheet limit), 16–21 kS/s at 1 MHz.
- Projection and null-synchronous updates gain 7–9 dB in the two-tone test and ≈ 2 dB with noise.
- The QSE phase path of the hybrid reaches −78 dBc with a 96 kHz DAC: no longer a bottleneck.

### Tolerances

![IMD over the delay between envelope and phase](sim/polar/results/fig2_delay.png)

- A delay τ between envelope and phase produces all odd orders with the same strength:
  IMD = 20·log(2π(Δf·τ)²), with Δf the tone spacing (1.2 kHz). −60 dBc need τ ≤ 10 µs, which the
  self-calibration finds easily.

![Envelope path: LC low-pass order and cut-off](sim/polar/results/fig3_envelope.png)

- Envelope path: an LC low-pass of order 4 at 30–40 kHz keeps both the envelope distortion and the PWM residue at
  ±384 kHz below −75 dBc. Center-aligned PWM is a must (−80 dBc instead of −53 dBc).

![Si5351 PLL bandwidth and I²C timing jitter](sim/polar/results/fig5_si5351.png)

- The Si5351 PLL bandwidth is uncritical above 30 kHz. The I²C updates need a timing jitter of 0.1–0.3 µs or less,
  so they are clocked by the PIO, not by an interrupt.

### What the calibration has to do

![PA errors: AM-PM and feedthrough](sim/polar/results/fig4_pa.png)

- AM-PM of the PA is the largest single error in the two-tone test: 20° give −39 dBc uncorrected and −58 dBc with a
  PA model that is right to 10 %.
- The radio therefore measures its own PA through the receiver and predistorts. Without that, polar is not clean.

### What the hybrid needs

![Hybrid: image rejection and carrier leak of the QSE](sim/polar/results/fig8_hybrid_iq.png)

- In the hybrid the limiter turns I/Q imbalance and carrier leak into broadband distortion: ≥ 50 dB image rejection
  and ≤ −50 dB carrier leak are needed for ≈ −55 dBc. With a 96 kHz DAC rate a line at ±45 kHz remains at −60 dBc;
  at 192 kHz it drops to −77 dBc.

![Hybrid: feedback from the PA into the limiter input](sim/polar/results/fig10_feedback.png)

- PA output that couples back into the hybrid's limiter acts like an AM-PM proportional to the envelope. The complete
  hybrid tolerates −30 dB relative to the limiter drive (≈ 1 dB loss): at 5 W the limiter input needs ≥ 63 dB of
  isolation from the output. The Si5351 path is ≈ 35 dB less sensitive ([report §4.10](docs/02-polar-simulation.md)).

### Six transmitters compared

All scenarios contain the assumed PA (AM-PM 20°, feedthrough −40 dB, AM-AM 10 %), the PWM envelope and a delay
calibration. dBc are relative to one of the two tones; adjacent-channel power is the worse side, relative to the
wanted channel.

| | Scenario | Two-tone IMD3 | Speech-like noise: adjacent channel | Real voice: adjacent channel |
|---|---|---|---|---|
| S1 | Si5351 12 kS/s, PA uncalibrated | −29.6 dBc | −31.7 dB | −36.7 dB |
| S2 | Si5351 12 kS/s, calibrated (QMX class) | −34.4 dBc | −38.7 dB | −41.6 dB |
| S3 | **OSW polar:** Si5351 16 kS/s, null-synchronous | **−43.3 dBc** | **−43.9 dB** | −42.6 dB |
| S3b | as S3, but 8 kS/s (I²C within the datasheet) | −34.1 dBc | −31.4 dB | −38.0 dB |
| S4 | **OSW hybrid:** QSE phase path, well calibrated | **−51.4 dBc** | **−50.7 dB** | −42.9 dB |
| S4b | OSW hybrid, roughly calibrated | −43.9 dBc | −42.3 dB | −40.2 dB |

![Two-tone IMD3 of the six scenarios](docs/figures/scenarios-imd3.svg)

- The QMX-like scenario S2 gives −34.4 dBc; the QMX measures ≈ −34 dBc. The PA data are assumptions, so this is a
  plausibility check, not a confirmation.
- Null-synchronous updates and 16 kS/s (S3) gain about 9 dB over the QMX class without extra hardware. 16 kS/s need
  the I²C bus at 1 MHz, above the datasheet limit; inside it (S3b, 8 kS/s) the Si5351 path stays at QMX level.
- The hybrid (S4) removes the Si5351 bottleneck and reaches −51 dBc.
- With real, unprocessed speech the well-calibrated variants S2, S3 and S4 all end up at ≈ −42 dB. The reason is
  below.

![Two-tone spectra of four scenarios](sim/polar/results/fig6_spectra_twotone.png)

![Spectra with the speech-like signal](sim/polar/results/fig7_spectra_speech.png)

### Real voice: the PA feedthrough takes over

![Envelope statistics and spectra with a real voice recording](sim/polar/results/fig9_voice.png)

- A 6.8 s recording of unprocessed speech has a peak-to-average ratio of 16.4 dB; the noise model has 8.9 dB. Almost
  half of the time the voice is more than 30 dB below PEP.
- At that level the drive feedthrough of the switching PA dominates. It does not follow the envelope: −40 dB below
  PEP is only −24 dB below the mean power of quiet speech, and a 10 % calibration error leaves ≈ −44 dB.
- With the feedthrough removed, the ranking of the two-tone test returns: QMX class ≈ −45 dB, OSW polar ≈ −50 dB,
  hybrid ≈ −54 dB. Keeping the feedthrough small, in hardware and in the calibration, is therefore a main task for
  the PA. Speech compression helps too.

### Supply current and cost

Estimate for 5 W PEP at 12 V (assumptions in the report, not a simulation):

![Supply current of the transmitter, linear against polar](docs/figures/supply-current.svg)

| Signal | mean output power | linear (class AB) | polar | factor |
|---|---|---|---|---|
| FT8 / CW (constant envelope) | 5.0 W | 0.91 A | 0.56 A | 1.6 |
| Two-tone | 2.5 W | 0.67 A | 0.30 A | 2.3 |
| Speech-like noise, unprocessed | 0.64 W | 0.46 A | 0.10 A | 4.7 |
| Real voice recording, unprocessed | 0.12 W | 0.31 A | 0.04 A | 7.5 |

Parts cost of the transmitter section (rough, ±30 %): linear 7–11 €, polar with Si5351 3–5 €, polar with the hybrid
option 5–9 €. The rest of the radio costs the same in every variant. On 2 December a standalone single-band radio came
to ≈ 43–58 € with the chosen variant; with the four-band bank, the front panel and the assembly the estimate is now
≈ 60–80 € ([architecture §11](docs/01-architecture.md#11-cost-updated-rough-estimate-when-buying-from-lcscjlc)).

### The decision

**Polar, with the Si5351 as the phase source.** Fewer parts, no heat sink, less winding and less RF routing than a
linear transmitter, and a battery lasts longer. Instead of a breadboard prototype, the next step was a development
board with test points and cut points (3 December 2026), with the hybrid parts as an assembly option. The product
board OSW v0.2 (10 December 2026) leaves them out: with real speech the calibrated Si5351 path ends up where the
hybrid does (≈ −42 dB, above), and the DAC is free for the audio. If the Si5351 disappoints on the assembled board,
the tag `devboard-v0.1` has the hybrid.

## Getting started: the Si5351 quick test

The simulation treats the Si5351 as an ideal part. Whether the real chip follows 16 000 updates per second was the
biggest open risk. An evening with a Pico 2, an Si5351 module, a breadboard and five resistors answers it. No
oscilloscope is needed: the Pico plays the I²C updates with fixed timing and samples the Si5351 output at 150 MS/s at
the same time; a PC program turns that into the phase and compares it with the commanded one. It answers four
questions: up to which I²C clock does the Si5351 take updates, does it apply a multi-byte update at once or byte by
byte, how fast does its output follow, and which IMD does the measured phase give?

![Wiring of the Si5351 quick test on a breadboard](docs/figures/quicktest-wiring.svg)

Parts come to about 15–25 €; the [full guide](firmware/si5351-quicktest/) lists them. The two 4.7 kΩ resistors hold
GP4 at half the supply, so modules with an AC-coupled output work too. A Pico 2 W does for this test, but the
board takes the Pico 2 without W.

1. **Firmware:** hold BOOTSEL, plug in the Pico and open the
   [web flasher](https://technikweber.github.io/OpenShortWave/flash/) in Chrome or Edge, or copy the `.uf2` of the
   [release](https://github.com/TechnikWeber/OpenShortWave/releases) onto the Pico's drive.
2. **Run** from the repository root; after a few minutes a report with figures is in `measurements/`:

   ```sh
   python3 -m venv .venv
   .venv/bin/pip install numpy matplotlib pyserial
   .venv/bin/python tools/osw_quicktest.py
   ```

![Computed, not measured: a step across a P1 boundary at 1 MHz I²C](docs/figures/quicktest-p1-step.svg)

The second question is the most interesting one. A frequency step changes several registers. If the chip applies
each byte as soon as it arrives, a wrong intermediate frequency holds for the length of a byte; when the integer
part P1 of the divider changes, it lies 2.3 kHz off in the example above. The analysis tells the cases apart with two steps of the
same size, one within and one across such a boundary. It would not end polar: the firmware can take the
intermediate steps into account.

**Measured on 18–20 December 2026** ([reports](measurements/)). The first module did not lock its PLL. The second one
answered all four questions:

- **I²C clock:** every update read back correctly up to 3.75 MHz, none at 4.286 MHz. The transmitter needs about 1 MHz;
  the datasheet allows 400 kHz.
- **Update:** the chip applies it at once, across a P1 boundary as well.
- **Speed:** the output settles in under 2 µs.
- **IMD3 of the measured phase**, with the envelope from the model: −50.0 dBc at 16 000 updates/s, as simulated, and
  ≈ −57 dBc at 24 000/s on all four bands.

The assembled board has to confirm this with its own bus and reference. The envelope stage under load and the
transmitter's output are still to be measured.

## The board (OSW v0.2)

The board carries the receiver, the polar transmitter, the bank for 80, 40, 20 and 10 m, the display with touch,
the loudspeaker amplifier and the accessory port, with test points ([hardware](hardware/README.md)). Since
10 December 2026 it is OSW v0.2, the product board: every part fitted, no hybrid path, the audio from the codec DAC
and a front supply that switches between the bands ([what changed](hardware/README.md#what-changed-from-v01)); the
development board v0.1 before it is the tag `devboard-v0.1`. Before routing, its class E stage on every band, the
band filters and the envelope filter were simulated with the board's component values
([sim/pa](sim/pa/README.md), [sim/filters](sim/filters/README.md)).

### The class E stage

![Drain voltage and switch current of the class E stage](sim/pa/results/fig1_drain.png)

- Three BS170 in parallel switch at 14.2 MHz. The network behind them turns the square wave back into a sine and is
  tuned so that the drain voltage is back near zero when the transistors switch on again. Voltage and current
  hardly overlap, so the drain efficiency stays at 84–85 % on 20 m from 1 to 14 V.
- At V_ENV = 12 V the stage delivers 6.5 W into 50 Ω. The price is a drain peak of 4.1 × V_ENV, 49.4 V; the BS170
  is rated for 60 V.

![Output power, AM-PM and efficiency against V_ENV](sim/pa/results/fig2_amam_ampm.png)

- The output amplitude follows V_ENV within 0.5 dB from 0.5 to 14 V. This is what polar needs: the envelope only has
  to set the supply.
- AM-PM stays small down to 5 V (−4.7°) and grows below it: −15.3° at 1 V. Below 1 V the gate-drive feedthrough
  dominates; at V_ENV = 0 the output is 45.0 dB below full power (the research results assumed −40 dB).
- Fed into the polar model with an ideal phase path, the simulated stage gives −32.4 dBc IMD3 uncorrected and
  −52.2 dBc with predistortion. The assumed PA gave −32.7 and −52.0 dBc, so the research results stand.

![Drain peak and output power at SWR 2](sim/pa/results/fig4_mismatch.png)

- Into SWR 2 the drain peak depends on the phase of the reflection, that is on the cable length: at V_ENV = 12 V it
  lies between 34.7 and 60.2 V, the output power between 3.8 and 9.5 W. The worst case reaches the 60 V rating,
  hence V_ENV ≤ 11 V, and less as the SWR rises ([mismatch and heat](#mismatch-and-heat)).

### The envelope filter

![Gain and group delay of the envelope filter](sim/pa/results/fig3_envelope_filter.png)

- The LC filter between the envelope buck converter and the PA has to suppress the 384 kHz PWM by more than 80 dB
  and pass the envelope up to 20 kHz unchanged. How flat it stays depends on the load: the PA looks like 16–19 Ω,
  depending on the band, and the first cut, designed for 24 Ω, lost 2 dB at 20 kHz.
- Retuned for 20 Ω: within 0.5 dB up to 20 kHz on 20 m (1.4 dB on 10 m) and −83.9 dB at 384 kHz. That costs at most
  0.5 dB of IMD3. Its group delay of 11.6 µs varies by only 0.9 µs up to 20 kHz (4.4 µs in the first cut) and is
  compensated in firmware by delaying the phase path.
- The center-aligned PWM of the RP2350 counts up and down, so at 150 MHz and 384 kHz it has ≈ 195 steps, not 391.
  With first-order noise shaping the envelope path stays at −80.5 dBc.

### Four bands

![Output power and drain efficiency across each band](sim/pa/results/fig5_bands_power.png)

Each band has its own class E network behind a relay. The transistors see the same 16.6 Ω on every band, and each
network was chosen so that the stage gives at least 5 W at V_ENV = 11 V from one band edge to the other.

| Band | Output power at 11 V | Drain efficiency | IMD3, uncorrected / predistorted |
|---|---|---|---|
| 80 m | 5.0–5.6 W | 80–83 % | −44.4 / −62.9 dBc |
| 40 m | 5.0–6.0 W | 82–83 % | −42.2 / −61.0 dBc |
| 20 m | 5.2–5.6 W | 83–84 % | −32.3 / −52.1 dBc |
| 10 m | 5.4–6.2 W | 81–84 % | −27.6 / −47.2 dBc |

![AM-AM and AM-PM at the centre of each band](sim/pa/results/fig6_bands_amam_ampm.png)

- The lower bands are the more linear ones. The output capacitance of the BS170 changes with the drain voltage,
  and the higher the band, the larger its share of the network: at 1 V the phase turns by 4.5° on 80 m and by 23°
  on 10 m. The gate-drive feedthrough grows likewise, from 52 dB below full power on 80 m to 42 dB on 10 m.
- 10 m is the weakest band: 5 dB above the assumed PA after predistortion, still 53 dB below PEP.
- 11 m is received through the 10 m filters. Transmitting there is locked by a solder jumper and in the firmware;
  both can be opened where 27 MHz is allowed, or for tests into a dummy load.

### Band filters

![Transmission of the four low-pass filters, with the harmonics of each band](sim/filters/results/fig1_tx_lowpass.png)

- **Harmonics:** each band has a 7th-order low-pass with 40–53 dB on the 2nd and 70–86 dB on the 3rd harmonic.
  With the class E network in front of it, the simulated 2nd harmonic at the antenna lies 67 dB or more below the
  carrier on every band. The limit is 50 dB, the project aims at 60 dB. On a real board, the coupling around a
  filter decides more than the filter itself ([sim/filters](sim/filters/README.md)).

![2nd harmonic at the antenna against the coupling around the low-pass](sim/filters/results/fig3_board_coupling.png)

- **Coupling around the filter:** the relay contacts and the copper add a small capacitance from a filter's input
  to its output, past the filter. Up to about 1 pF the 2nd harmonic stays within 3 dB of the filter alone; at
  2 pF it reaches −62 dBc on 10 m. The four relays bring 0.35 pF (Omron's isolation curve), so one relay per filter
  is enough, and the copper gets the rest of the budget.
- **Coupling between the toroids:** the two outer toroids of a filter must couple with a factor below 0.015. Standing
  in one plane with the middle toroid crosswise between them, they reach about 10⁻⁴.

![Receive path of each band: low-pass, band-pass, relays](sim/filters/results/fig2_rx_filters.png)

- **Receive:** a Tayloe detector also mixes at the odd harmonics of its LO. The low-pass of the band and a
  band-pass keep its responses at 3f at least 105 dB and at 5f at least 152 dB down; in the band the signal loses
  0.9–1.4 dB. FM broadcast reaches the 10 m detector 124 dB down; the weakest point is medium wave on 80 m, 37 dB.

### Mismatch and heat

![Drain peak into SWR 2 on each band](sim/pa/results/fig7_bands_mismatch.png)

- At SWR 2 the drain peak depends on the phase of the reflection, that is on the cable length. At V_ENV = 11 V the
  worst case is 59.2 V on 10 m and 59.0 V on 40 m, 1 V below the 60 V rating of the BS170.

![Drain peak, loss per BS170 and allowed V_ENV against the SWR](sim/pa/results/fig8_thermal.png)

- **Voltage limit:** the firmware keeps V_ENV ≤ 11 V (at least 5 W into 50 Ω on every band) and the drain peak
  ≤ 54 V. Full power goes into an SWR of up to 2.0 on 80 m, 1.8 on 20 m, 1.4 on 10 m and 1.3 on 40 m; above that
  V_ENV goes down in proportion, above SWR 3 to about 1 W.
- **No heat sink:** into a matched antenna each BS170 loses at most 0.4 W, and the junction stays near 100 °C at
  40 °C ambient. A long carrier into a mismatch would heat them past 150 °C, so the firmware holds the measured
  stage loss at 1.5 W on average. SSB never reaches it; CW, FT8, AM or FM into a poor antenna do
  ([sim/pa](sim/pa/README.md#heat-and-the-firmware-limits)).

### The PCB

225 × 120 mm, four layers (JLC04161H-7628), routed and checked (15 December 2026): every connection, ground stitching
along the edge, the clock and RF lines and in the fill, the silkscreen clean; ERC and DRC without errors or warnings,
and [`layoutcheck.py --strict`](hardware/tools/schgen/layoutcheck.py) finds every critical way within its target. The
359 footprints sit in the floor plan for the 4″ display (10 December 2026): the display over the front left with
only low parts under it, the Pico right behind it, the receiver at the rear edge, 95 mm from the front buck. Seven
M3 holes, four in the corners, two under the rear corners of the display and one in front of the encoder, sit at
the same places on the PA25 and the tuner: the stack stands on standoffs, and the three extra ones keep the board
from bending when the encoder, a button or the touch is pressed (10 N on the encoder: 0.007–0.04 instead of
1.2–3.0 mm, [sim/mech](sim/mech/)). One more hole holds only the display. All toroids stand on the board, which
saves room: the band bank adds 45 mm to the width of the single-band board.

![The four copper layers of OSW v0.2: F.Cu, the ground plane In1.Cu, In2.Cu with the supplies, and B.Cu](https://github.com/TechnikWeber/OpenShortWave/raw/main/hardware/images/osw-layers.png)

*The four copper layers, each seen from above (the bottom one as well, as through the board), for a look over the
routing without KiCad. In1 is the ground plane under every signal; In2 carries the supplies and slow lines in a
ground fill, never under a clock or RF line on B.Cu. Full size, 3000 px each, on `main`:
[1 F.Cu](https://github.com/TechnikWeber/OpenShortWave/blob/main/hardware/images/osw-layer-1-top.png) ·
[2 In1.Cu](https://github.com/TechnikWeber/OpenShortWave/blob/main/hardware/images/osw-layer-2-in1.png) ·
[3 In2.Cu](https://github.com/TechnikWeber/OpenShortWave/blob/main/hardware/images/osw-layer-3-in2.png) ·
[4 B.Cu](https://github.com/TechnikWeber/OpenShortWave/blob/main/hardware/images/osw-layer-4-bottom.png)
([`layers.py`](hardware/tools/schgen/layers.py)). The Gerbers to order it: [fabrication files](hardware/README.md#fabrication-files).
Found something? An [issue](https://github.com/TechnikWeber/OpenShortWave/issues) is welcome.*

Every 3D model is in the repository, so KiCad's 3D viewer shows the whole board from a fresh clone. The
[BOM](hardware/osw/osw-bom.csv) names Würth Elektronik as the first source wherever they make the part, with the
standard part next to it. Resistors and capacitors without a Würth part stay generic (value, size, rating) and are
chosen when ordering; every other part carries the part number of a standard part. OSW v0.2 fits 327 of the 332
parts in the BOM; the rest belong to two fallbacks ([build options](hardware/BUILD-OPTIONS.md)).

Since 5 December the board also has what the radio needs to work on its own and with a bigger amplifier
([details](hardware/README.md#front-and-accessory-port)):

- a socket for a 4″ SPI TFT (ST7796S, 480 × 320) with resistive touch, which stands on 17 mm standoffs above the
  board, its glass 3.9 mm above the tallest toroids. A flat plate above it, the top of the case, has its window,
  and the encoder (with a shaft extension) and the buttons (with plungers) reach through it; there is no front
  panel board. The touch needs no pin of the Pico: an I²C-SPI bridge on the bus that is already
  there gives it an SPI of its own;
- the audio from the codec DAC, to the headphones and to a class AB loudspeaker amplifier (≈ 0.56 W), which
  plugging in headphones switches off, and an internal electret microphone, in use while none is plugged in;
- a front supply for the loudspeaker and the display: a synchronous buck that the Pico clocks at 2.1429 MHz, so that
  its harmonics fall between the bands;
- an accessory port at the front right for an external PA: a 2 × 5 box header for a ribbon cable with I²C behind a
  protecting buffer, 5 V and the transmit line TR, every signal between two ground wires; the RF goes on its own BNC
  cable. The band data is our own and suits the planned 25 W module and antenna tuner; other amplifiers need a small
  adapter (14 December 2026: the RCA jack for keying is gone);
- a 25 MHz TCXO in 3.2 × 2.5 mm (IQD IQXT-604, Würth 830410011101, ±0.5 ppm) for the Si5351, with the CTS
  525L25010ITR as second source on the same pads.

A review before the routing checked every IC pin against its net, the states at power-up and the envelope stage, and
found two faults there, both fixed: the envelope half bridge is now off at power-up (inverting driver TC4428, both
inputs pulled down), and the Schottky diode D701 catches the filter current if the load drops away while
transmitting ([open points](hardware/README.md#open-points)). Remote operation goes over USB and a computer at the
radio; the board takes the Pico 2 without W, and an area behind the Pico stays free of copper for trying a Pico 2 W.

A second review on 6 December went over the whole repository. The measurement tap was 9–13 dB too strong for the
codec at 5 W; it now lies 85 dB below the antenna line, at least 6.7 dB below the codec's full scale on every band
([level plan](sim/filters/README.md#level-during-the-self-calibration)).
The pull-ups of the Si5351 bus moved to the Si5351's own supply, so USB alone feeds nothing into it, and the
documents got corrected numbers for the 5 V regulator while transmitting and for battery operation. The owner
decided the open points the same evening: R911 = 2.7 Ω, the codec at 93.75 kS/s from a 24 MHz clock out of the USB
PLL, a 16 V TVS at the input, at least 6 cm² of copper for the 5 V regulator, 4S LiFePO4 as the battery, C704 in a
2220 package and a TVS at the keying output. Still open: the noise figure of the receiver on 10 m, which the first
board will show ([open points](hardware/README.md#open-points)).

Ordering the parts on 7 December turned up two that are no longer made. TI discontinued the relay driver ULN2803A
in its 18-pin package; U205 is now a Toshiba TBD62083A on the same footprint. As a DMOS driver it drops ≈ 0.2 V
instead of the Darlington's 0.8–1 V, so the relay coils get ≈ 4.6 V or more, where the ULN2803A left ≈ 4.2 V and
at worst 3.8 V against the 4.0 V the relays need to pull in. Eight 10 kΩ resistors hold its inputs off at power-up.
The Tayloe detector takes the SN74CBT3253C, TI's pin-for-pin replacement of the SN74CBT3253; its
4 pF more at the detector input cost 0.02 dB on 10 m. The Si5351A-B-GTR stays as it is; the
[ordering notes](hardware/README.md#bill-of-materials) list what to watch for the other parts.

![Floor plan of OSW v0.3 with the critical spots](hardware/images/osw-floorplan.png)

The floor plan of v0.3 as placed on 22 December 2026; its left half is that of v0.2 for the 4″ display, approved on
10 December 2026. The dashed boxes are the function groups, dashed outlines the parts that are not fitted, and the
teal frame is the display above the board: the parts under it are 7 mm high at most. The numbers mark the spots
where the layout decides whether the circuit works as simulated, described here for v0.2 (v0.3:
[layout guide](hardware/LAYOUT.md#placement-of-v03-22-december-2026)):

1. **Front buck:** it switches the input voltage at 2.1429 MHz with steep edges, next to a receiver that hears
   microvolts. The clock puts its harmonics between the bands; a tight hot loop, 95 mm from the receiver mixer,
   keeps their level down.
2. **Class E stage and band relays:** at turn-off up to 1.5 A move from the transistors into the shunt capacitance
   within nanoseconds. That loop must be small, and so must the drain node with the four band relays: each square
   centimetre of copper adds about 20 pF, and on 10 m the network tolerates only about 10 pF of strays in all.
3. **Envelope buck:** it switches at 384 kHz with steep edges. Its 37th harmonic, 14.208 MHz, falls inside the
   20 m band, and others fall into 10 and 11 m.
4. **Current shunt:** a Kelvin connection, so that the track resistance is not measured too.
5. **Receiver:** the mixer and the I/Q amplifier work at microvolt levels; clocks and digital lines stay away.
6. **Si5351 and clocks:** the longest clock runs come to 50–85 mm, and at these edge rates they are
   transmission lines: over solid ground, without stubs, never alongside sensitive signals.
7. **Low-pass bank:** four filters in rows, 40–53 dB on the 2nd and 70–86 dB on the 3rd harmonic, but only if
   nothing couples from a filter's input past it to its output: about 1 pF in all, of which the relays take
   0.35 pF (above). The two sides of each relay stay apart, and the return of each filter runs below the ground
   plane.
8. **Power input:** the 5 V regulator dissipates ≈ 1.3 W while receiving and up to ≈ 2.3 W while transmitting on
   10 m, and needs at least 6 cm² of ground copper, partly on the bottom layer.
9. **T/R relay and tap:** while transmitting, the receiver listens through a tap 85 dB below the antenna line for
   the self-calibration. The relay itself lets the PA output through, 1.5–2 dB (10 m) to 19–20 dB (80 m) below the
   tap; that path is linear and the calibration takes it in. The copper must not add another one.

The microphone and key jacks have 1 nF capacitors right at their contacts, which short RF picked up by the cables
to ground.
[hardware/LAYOUT.md](hardware/LAYOUT.md) gives the layout rules for each spot, and
[`layoutcheck.py`](hardware/tools/schgen/layoutcheck.py) checks the lengths of the critical lines against their
targets and the heights under the display.

### Production data

<p>
  <b>OSW v0.2:</b> &nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/raw/main/hardware/fab/osw-v0.2-gerbers.zip"><b>Gerbers and drill files (zip)</b></a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/tree/main/hardware/fab/gerbers">the single files</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/blob/main/hardware/osw/osw-bom.csv">BOM</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/blob/main/hardware/fab/osw-pos.csv">position file</a> &nbsp;·&nbsp;
  <a href="#the-pcb">the four layers</a> &nbsp;·&nbsp;
  <a href="hardware/README.md#fabrication-files"><b>how to order</b></a>
  (JLCPCB: 4 layers, 1.6 mm, stack-up JLC04161H-7628).
</p>

Nothing of it is built or measured yet: order a board to build and test along, not as a finished radio.

## Antenna tuner (concept)

An automatic tuner is planned as a third module of the stack, under the radio or under the 25 W PA
([docs/01 §5.2](docs/01-architecture.md#52-antenna-tuner)): an L network of nine coils and nine capacitors in binary
steps, each switched by a bistable relay, tuned by the radio at about 1 W through its own coupler and supplied from
the accessory port. Computed in [sim/tuner](sim/tuner/), not built.

![Power into the antenna against the SWR, with and without the tuner](sim/tuner/results/fig2_power_vs_swr.png)

- **Worth it at 5 W:** without a tuner the firmware takes the power back as the SWR rises (drain peak ≤ 54 V), to
  about 1 W above SWR 3. With the tuner the stage sees 50 Ω: 2–3 dB more power into the antenna at SWR 2, 4–5 dB at
  SWR 3 and more than 6 dB above, for 0.1 dB of loss into a matched antenna.

![Loads matched to SWR 1.3 on the Smith chart, ATU-100 values against binary steps](sim/tuner/results/fig1_coverage.png)

- **Values:** N7DDC's ATU-100 steps its coils and capacitors by about 2.2 instead of 2. The gaps leave holes (the
  light streaks), and its 8.5 µH stop at ≈ 930 Ω on 80 m. Binary steps (0.035–8.96 µH, 5–1280 pF, 19 relays) match
  every load inside SWR 10 on 80 and 40 m, 99.7 % on 20 m and 94.5 % on 10 m, and end-fed wires of 2–4 kΩ on every
  band.
- **25 W:** under the PA25 the relays carry up to 2.4 A (both contacts of each relay in parallel) and see up to
  177 V peak inside SWR 10, 341 V with an end-fed wire of 2.5 kΩ; the network loses at most 0.8 dB.
- **Supply from the accessory port:** bistable relays switched one at a time draw 20–40 mA for 10 ms each, at most
  30 mA averaged over a tune of about 3 s, and nothing in between. The polyfuse F901 holds 70 mA at 50 °C, and U101
  dissipates 0.2–0.35 W more for those seconds: J903 is enough. Monostable relays would need 0.53 A. Under a PA25 the
  PA25 feeds the tuner from its own supply.

## Repository layout

```
docs/            research, architecture and simulation report; docs/figures/: the diagrams of this README
sim/polar/       polar transmitter simulation: model, validation, study, results
sim/pa/          class E stage on every band and envelope filter of the board, simulated with its component values;
                 also the 25 W stage of board v0.3 (branch osw-25w)
sim/filters/     band filters of the board: low-pass and band-pass of every band
sim/tuner/       antenna tuner concept: values, loss, stress at 25 W, the tuning run, supply from the accessory port
sim/mech/        bending of the board at the controls, on standoffs at its mounting holes
sim/bands.py     band plan and band-dependent values, shared by sim/pa, sim/filters and sim/tuner
firmware/        RP2350 firmware — MIT; si5351-quicktest/: the bench test of the Si5351 phase path
tools/           PC programs: quick-test runner and analysis
measurements/    reports of bench measurements
web/             GitHub Pages: the web flasher and the 3D view of the board (published by .github/workflows/flasher.yml)
hardware/        KiCad 10: OSW v0.3 schematic, PCB (placed, not routed), BOM, the library lib/; fab/ still holds the
                 files of v0.2 to order its board (Gerbers, drill files, positions) — CERN-OHL-P-2.0
```

## Running the simulation

```sh
python3 -m venv .venv
.venv/bin/pip install numpy matplotlib
.venv/bin/python sim/polar/test_polarsim.py              # validation, about 1 s
.venv/bin/python sim/polar/study.py                      # all experiments, a few minutes
.venv/bin/python sim/polar/study.py --voice talk.m4a     # plus your own voice (needs ffmpeg)
.venv/bin/python sim/pa/classe.py                        # board:     class E stage on 20 m, about 4 minutes
.venv/bin/python sim/pa/bands_pa.py                      # board:     the stage on every band, about 20 minutes
.venv/bin/python sim/pa/polar_check.py                   # board:     the simulated stages in the polar model
.venv/bin/python sim/pa/thermal.py                       # board:     heat and SWR limits, about half an hour
.venv/bin/python sim/pa/pa25.py                          # board v0.3: class E stage for 25 W, about 2.5 minutes
.venv/bin/python sim/pa/parts25.py                       # board v0.3: the parts at 25 W, about 3.5 minutes
.venv/bin/python sim/pa/coupler25.py                     # board v0.3: the coupler at 25 W (ngspice), about a minute
.venv/bin/python sim/pa/supply25.py                      # board v0.3: envelope converter and supply at 25 W, a second
.venv/bin/python sim/pa/heat25.py                        # board v0.3: heat path at 25 W, about 15 s
.venv/bin/python sim/pa/limits25.py                      # board v0.3: firmware limits at 25 W, about 15 minutes
.venv/bin/python sim/filters/filters.py                  # board:     band filters and coupling, a few seconds
.venv/bin/python sim/tuner/tuner.py                      # antenna tuner concept, about three minutes
.venv/bin/python sim/mech/plate.py                       # bending of the board at the controls, about 20 s
```

Figures, `results.json` and `summary.md` are written to `sim/polar/results/`, the board simulations write to
their own `results/` folders. Voice recordings are not part of the repository.

## Roadmap

- [x] Research: existing projects, licences, architecture options
- [x] Architecture v1 and decision log
- [x] Polar simulation: model, validation, scenarios, real voice
- [x] Transmitter principle decided: polar with the hybrid option (2 December 2026)
- [x] Si5351 quick test: firmware, analysis and report written and tested on the PC
      ([firmware/si5351-quicktest](firmware/si5351-quicktest/)); release 0.1.0 with a
      [web flasher](https://technikweber.github.io/OpenShortWave/flash/)
- [x] Si5351 quick test on the bench: I²C clock, update behaviour, phase accuracy on all four bands
      (18–20 December 2026, [measurements](measurements/)); to be repeated on the assembled board
- [x] Development board v0.1, schematic draft: receiver, polar transmitter and the hybrid option on one testable
      board, with separable sections and test points (decided 3 December 2026 instead of a breadboard prototype);
      ERC clean ([hardware/](hardware/))
- [x] Development board v0.1: class E stage and envelope filter simulated ([sim/pa](sim/pa/)), PCB prepared:
      stack-up, rules, placement and a [layout guide](hardware/LAYOUT.md)
- [x] Development board v0.1 for 80, 40, 20 and 10 m: a relay-switched bank instead of plug-in band modules, every
      band simulated (4 December 2026); fitted for 20 and 10 m first
- [x] Standing toroids, board 225 × 120 mm, all 3D models in the repository; coupling around the filters and the
      heat in the PA computed, firmware limits for SWR and heat, no heat sink (4 December 2026)
- [x] Development board v0.1: display header, loudspeaker amplifier, front supply option and an accessory port
      for an external PA, part numbers, TCXO (5 December 2026); the display header prepared for capacitive and
      resistive touch, a table of the build options
- [x] Review before routing: pins, power-up states and the envelope stage, two faults fixed; PWM resolution
      corrected to ≈ 195 steps; remote operation over USB, the Pico 2 W as an experiment (5 December 2026)
- [x] Review of the whole repository: calibration level, Si5351 bus pull-ups, the 5 V regulator while transmitting,
      battery numbers, the Si5351 frequency plan for 10 m (6 December 2026)
- [x] Antenna tuner as a third module of the stack: concept, values in binary steps, stress at 25 W and the supply
      from the accessory port computed ([sim/tuner](sim/tuner/), 8 December 2026)
- [x] OSW v0.2, the product board: every part fitted, no hybrid path, the audio from the codec DAC, a front buck
      clocked between the bands, the socket for a 4″ display (10 December 2026)
- [x] OSW v0.2: floor plan for the 4″ display, placed and checked: line lengths, heights under the display, the
      bending of the board under the touch (10 December 2026)
- [x] OSW v0.2: routed, ground stitching, DRC and layout check clean, fabrication files (15 December 2026)
- [x] OSW v0.2: the routing reviewed by hand, the vias out of the pads, the Gerbers ready to order and the four
      layers as pictures (15 December 2026)
- [ ] OSW v0.2: expert review, first build
- [ ] Envelope stage on the bench: into an 18–22 Ω load first, then the two-tone test with the PA
- [ ] Tune all four bands on the first board
- [ ] Receiver: DSP skeleton, SSB reception
- [ ] Transmitter: PA measurements, self-calibration
- [ ] Firmware: SSB, CW and digital modes over USB, self-test and calibration
- [ ] v1.0: test builders, case, battery module, 25 W PA module, antenna tuner
- [ ] Later: AM and FM, a core module others can build on

## Prior art

- **uSDX** (PE1NNZ) — polar SSB with Si5351 phase updates at 4.8 kS/s, PWM amplitude and a class E PA, firmware under
  MIT.
- **(tr)uSDX** (DL2MAN, PE1NNZ) — the compact successor, under CC BY-ND: an inspiration, but nothing is taken over.
- **QMX / QMX+** (QRP Labs) — polar with 12 kS/s phase updates, a linear amplitude modulator and self-calibration;
  IMD3 ≈ −40 dB below PEP; closed firmware.
- **Pi Pico Rx** (Jon Dawson) — a receiver on the RP2040, MIT: a good source for receiver DSP and PIO tricks.
- **L. R. Kahn**, "Single-Sideband Transmission by Envelope Elimination and Restoration", Proc. IRE, July 1952 —
  the principle behind every polar transmitter.
- **K. Meinzer** (DJ4ZC), HELAPS, "High Efficiency Linear Amplification by Parametric Synthesis" — the EER technique
  of the linear transponder of AO-7 ([AMSAT-DL](https://amsat-dl.org/en/helaps/),
  [paper](https://amsat-dl.org/wp-content/uploads/2024/08/Meinzer_Linear_Transponder_For_Amateur_Radio_Satellites.pdf)).
- **M. Vasić et al.**, "High Efficiency Power Amplifier Based on Envelope Elimination and Restoration Technique",
  Universidad Politécnica de Madrid (CEI), 2010 — EER with a fast envelope converter.
- **"The Polar Explorer"**, QEX, March/April 2017 — a polar transmitter for amateur radio.
- **H. Summers** (G0UPL), "Bringing SSB to QMX", FDIM 2025 ([paper](https://qrp-labs.com/images/qmx/fdim/G0UPL.pdf))
  — fast Si5351 phase updates, the linear amplitude modulator and the self-calibration that this project builds on.

**If you want a polar SSB transceiver that works today, get a [QMX](https://qrp-labs.com/qmx.html).** Hans Summers
proved the principle in a radio you can buy. OpenShortWave is for those who want to change everything, down to the
firmware and the PCB; nothing of it is built yet.

Thanks to the readers of the
[Hackaday article](https://hackaday.com/2026/12/08/an-ssb-transceiver-using-polar-modulation/) who pointed to
Meinzer, Vasić and the Polar Explorer.

## Contributing

The board is routed but not built yet. Comments on the simulation, the schematic and the layout are worth more
right now than code. Open an issue. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

- Hardware (`hardware/`): [CERN-OHL-P-2.0](hardware/LICENSE)
- Firmware, simulation and tools: [MIT](LICENSE)
- Documents, figures and this README: [CC BY 4.0](docs/LICENSE)
- Datasheets in [`hardware/datasheets/`](hardware/datasheets/): © their makers, included for reference and not
  covered by these licences
- [three.js](https://threejs.org/) in [`web/3d/lib/three/`](web/3d/lib/three/), which the 3D view uses: © the
  three.js authors, [MIT](web/3d/lib/three/LICENSE)

## Disclaimer

OpenShortWave is a research project: nothing has been built or measured yet, and the numbers come from simulations,
partly with assumed PA data. Transmitting needs an amateur radio licence. Responsibility for lawful operation,
including the limits for spurious emissions, remains with the operator.
