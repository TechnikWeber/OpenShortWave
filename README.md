# OpenShortWave — an open SSB transceiver for 80, 40, 20 and 10 m

<p>
  <img alt="Status: PCB routed, not built yet" src="https://img.shields.io/badge/status-PCB%20routed%2C%20not%20built-orange">
  <a href="https://github.com/TechnikWeber/OpenShortWave/actions/workflows/ci.yml"><img alt="tests" src="https://img.shields.io/github/actions/workflow/status/TechnikWeber/OpenShortWave/ci.yml?branch=main&label=tests"></a>
  <a href="https://github.com/TechnikWeber/OpenShortWave/actions/workflows/hardware.yml"><img alt="ERC and DRC" src="https://img.shields.io/github/actions/workflow/status/TechnikWeber/OpenShortWave/hardware.yml?branch=main&label=ERC%20%2B%20DRC"></a>
  <img alt="Platform: RP2350 (Pico 2)" src="https://img.shields.io/badge/platform-RP2350%20%28Pico%202%29-blue">
  <img alt="Bands: 80, 40, 20, 10 m" src="https://img.shields.io/badge/bands-80%20%7C%2040%20%7C%2020%20%7C%2010%20m-blue">
  <a href="#license"><img alt="License: CERN-OHL-P / MIT / CC BY" src="https://img.shields.io/badge/license-CERN--OHL--P%20%2F%20MIT%20%2F%20CC%20BY-green"></a>
  <a href="https://hackaday.com/2026/12/08/an-ssb-transceiver-using-polar-modulation/"><img alt="Featured on Hackaday" src="https://img.shields.io/badge/featured%20on-Hackaday-black"></a>
</p>

<p>
  <a href="#research-polar-linear-or-hybrid"><b>Research</b></a> &nbsp;·&nbsp;
  <a href="docs/02-polar-simulation.md"><b>Full report</b></a> &nbsp;·&nbsp;
  <a href="#getting-started-the-si5351-quick-test"><b>Si5351 quick test</b></a> &nbsp;·&nbsp;
  <a href="https://technikweber.github.io/OpenShortWave/flash/"><b>Web flasher</b></a> &nbsp;·&nbsp;
  <a href="https://technikweber.github.io/OpenShortWave/3d/"><b>3D model</b></a> &nbsp;·&nbsp;
  <a href="https://technikweber.github.io/OpenShortWave/sim/"><b>Simulator</b></a> &nbsp;·&nbsp;
  <a href="hardware/README.md#the-two-boards"><b>The two boards</b></a> &nbsp;·&nbsp;
  <a href="#the-25-w-board"><b>25 W</b></a> &nbsp;·&nbsp;
  <a href="#the-5-w-board"><b>5 W</b></a> &nbsp;·&nbsp;
  <a href="#production-data"><b>Production data</b></a> &nbsp;·&nbsp;
  <a href="hardware/CASE.md"><b>Case</b></a> &nbsp;·&nbsp;
  <a href="#roadmap"><b>Roadmap</b></a> &nbsp;·&nbsp;
  <a href="https://technikweber.github.io/2026/openshortwave-erst-gerechnet-dann-gebaut/"><b>Blog post (German)</b></a> &nbsp;·&nbsp;
  <a href="#prior-art"><b>Prior art</b></a> &nbsp;·&nbsp;
  <a href="https://hackaday.com/2026/12/08/an-ssb-transceiver-using-polar-modulation/"><b>Hackaday article</b></a>
</p>

<br>

> **Featured on Hackaday:** [An SSB Transceiver Using Polar Modulation](https://hackaday.com/2026/12/08/an-ssb-transceiver-using-polar-modulation/) by Jenny List,
> 8 December 2026: "perhaps one to watch".

**Two boards, one radio:** the receiver, the display and the firmware are the same, the transmitter comes with 5 or
25 W. Both boards are routed, neither is built yet
([compared in detail](hardware/README.md#the-two-boards)).

| Board | State | Transmitter | Size | Files |
|---|---|---|---|---|
| [**25 W**](hardware/osw-25w/README.md) | **v0.3**, routed (23 December 2026), [released](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-25w-v0.3) (29 December 2026), to be ordered first | a GaN stage for each band under one heat sink; the first build transmits on 20 and 10 m | 280 × 150 mm | [schematic](hardware/osw-25w/osw.pdf), [BOM](hardware/osw-25w/osw-bom.csv), [layout](hardware/osw-25w/LAYOUT.md), [layers](hardware/osw-25w/images/osw-layers.png), [3D](https://technikweber.github.io/OpenShortWave/3d/) |
| [**5 W**](hardware/osw-5w/README.md) | **v0.3**, routed (28 December 2026), [released](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-5w-v0.3) (29 December 2026); it corrects [the faults of v0.2](hardware/osw-5w/README.md#what-changed-from-v02), which is not to be ordered | one stage of three BS170 for all bands, no heat sink | 225 × 120 mm | [schematic](hardware/osw-5w/osw.pdf), [BOM](hardware/osw-5w/osw-bom.csv), [layout](hardware/osw-5w/LAYOUT.md), [layers](hardware/osw-5w/images/osw-layers.png), [3D](hardware/osw-5w/images/osw-3d-display.png) |

A classic version with a linear transmitter is only an idea for the case that the GaN stages fail on the bench; nothing
of it is drawn. The [firmware](firmware/osw/README.md) for both boards receives, transmits, calibrates itself and does
FT8, FT4, CW, WSPR and SSTV on a [simulated radio](https://technikweber.github.io/OpenShortWave/sim/); on real hardware
its base has run on a bare Pico 2 so far.

![The board in 3D with every band fitted and its 4″ display on four standoffs over the front left, showing the planned receive screen](hardware/osw-25w/images/osw-3d-display.png)

*The 25 W board with every band fitted, with its 4″ display on four 17 mm standoffs over the front left, its glass above the
toroids for a flat front plate, and the heat sink of the 25 W stages at the front right; routed (23 December
2026). The first build leaves out the transmitter stages of 80 and 40 m and the accessory port
([osw-3d.png](hardware/osw-25w/images/osw-3d.png)). From above, with every part and without the display:
[hardware](hardware/osw-25w/README.md). The display shows the planned receive screen, a mockup
([the six planned screens](firmware/osw/README.md#the-display)); the firmware draws the first of them in its
[simulator](https://technikweber.github.io/OpenShortWave/sim/).*

**[→ Interactive 3D model](https://technikweber.github.io/OpenShortWave/3d/)** of the 25 W board and of the
[5 W board](https://technikweber.github.io/OpenShortWave/3d/?board=5w): turn them in the browser, zoom in, show or hide
the bare board, its parts, the display, the heat sink over the four stages, the parts the first build leaves out (above
all the stages of 80 and 40 m) and the accessory port, which is hidden at the start, and switch the display between the
six planned screens; on a phone as well.

Each board also has a **[case for a 3D printer](hardware/CASE.md)**, a first draft: bottom, lid, buttons, knob and
loudspeaker can be shown and hidden one by one on the same page
([25 W](https://technikweber.github.io/OpenShortWave/3d/?case),
[5 W](https://technikweber.github.io/OpenShortWave/3d/?board=5w&case)).

![The 25 W board in its printed case, a first draft](hardware/osw-25w/images/osw-3d-case.png)

**A shortwave SSB transceiver you can build, understand and repair: open hardware, open firmware, discrete parts.**

OpenShortWave is an SSB transceiver for 80, 40, 20 and 10 m with 5 or 25 W, built around a Raspberry Pi Pico 2
(RP2350), an Si5351 synthesizer and parts that stay available for years: 74-series logic, standard op-amps, a 24-bit
audio codec. There is no single-chip transceiver in it. It works on its own with a display, a knob and a speaker, and
from a computer over USB (audio and CAT). Each band has its own filters on the board, switched by relays; with 25 W it
also has a transmitter stage of its own, a GaN transistor under a common heat sink. An automatic antenna tuner is
developed alongside, in the outline of the radio: it stacks under it.

The transmitter is a **polar** transmitter: the firmware splits the SSB signal into an envelope and a phase, a
switching PA produces the phase and its supply voltage follows the envelope. That is efficient and needs few parts,
but it only gets clean with careful timing and a self-calibration, so the radio measures its own transmitter through
its own receiver. Most of the quality is in the firmware.

> **Status: designed and simulated, the phase source measured on the bench; the boards are routed, not built yet.** The
> transmitter principle was chosen by simulation on 2 December 2026. Every curve below is computed and can be re-run: in
> [`sim/polar/`](sim/polar/) with assumed PA data, in [`sim/pa/`](sim/pa/) and [`sim/filters/`](sim/filters/) with the
> component values of the boards, the antenna tuner in [`sim/tuner/`](sim/tuner/), the bending of the board in
> [`sim/mech/`](sim/mech/), the noise of the receiver in [`sim/qsd/`](sim/qsd/). Both boards pass every check: ERC, DRC
> without errors and without unconnected items, the schematic parity, every critical way within its target. The PA of
> the 25 W board is computed with the inductances of its copper as routed ([the PCB](#the-pcb)). The 5 W board came
> first; the owner then chose to build the one with 25 W first. Since 28 December 2026 both are at the same state, v0.3,
> in one repository and with one firmware. The biggest risk of the
> polar transmitter is checked on the bench: in the [Si5351 quick test](#getting-started-the-si5351-quick-test) a module
> followed the phase updates on all four bands (18–20 December 2026). The next step is the first board — see [the
> roadmap](#roadmap).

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
  production commitment until at least 2045. The exception is the GaN transistor of the 25 W stages, which only EPC
  makes.
- **Self-testing and self-calibrating** — the radio measures its own transmitter through its receiver, so a builder
  does not need a lab to get a clean signal.
- **Easy to build** — JLCPCB places the small parts and the relays, with files made for its order; the ICs, the
  through-hole parts and the toroids by hand. The chip-scale GaN transistors and their drivers need reflow.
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
- **Phase:** Si5351 frequency updates over I²C, timed by the PIO → clock gate → the class E stage of the band: an
  EPC2052 GaN transistor with its LMG1020 driver and its own network.
- **Envelope:** center-aligned PWM at 384 kHz → synchronous buck (a half bridge for 3 A) → LC low-pass of order 4 →
  PA supply.
- **Hybrid** (codec DAC → QSE → limiter as the phase source): an assembly option on dev board v0.1, left out since
  OSW v0.2; the tag `devboard-v0.1` keeps it, in case the Si5351 turns out worse in reality than in the simulation.
- **Output:** T/R relay → low-pass → SWR bridge → antenna.

![Polar transmitter: the receiver measures the radio's own transmitter](docs/figures/polar-block-diagram.svg)

**Bands:** a fixed bank on the board. Each band has its own class E stage with its network, a 7th-order low-pass and
a band-pass, each behind a relay. 11 m is received through the 10 m filters; transmitting there is locked, and
opened only for tests into a dummy load.

**Self-test and calibration:** a resistive tap from the antenna output feeds the receiver. The radio measures delay,
AM-AM, AM-PM, drive feedthrough and I/Q balance of its own transmitter and corrects them in firmware.

| Topic | Decision |
|---|---|
| Bands | 80, 40, 20 and 10 m on one board, switched by relays; the first build with 25 W transmits on 20 and 10 m, the stages of 80 and 40 m are fitted later; 11 m receive, transmit only into a dummy load |
| Modes | SSB; CW and digital modes (FT8) over USB; AM and FM later, the hardware is prepared for them |
| Transmitter | polar: a class E stage per band at 25 W (EPC2052 GaN with an LMG1020), one for all bands at 5 W (three BS170), envelope by a synchronous buck, phase from the Si5351 |
| Power | 25 W or 5 W, a board for each; at 25 W the four stages sit under one heat sink |
| Antenna tuner | a third module under the radio (concept): L network in binary steps with bistable relays, tuned by the radio, supplied from the accessory port ([computed](#antenna-tuner-concept)) |
| Control | standalone (4″ TFT with touch, encoder, speaker, microphone) and over USB (audio + CAT); remote operation over USB and a computer at the radio |
| Supply | 9–16 V; to transmit 25 W a power supply of 13.8 V and 5 A (25 W from 12.5 V on, at the top of 10 m from 13.7 V); a battery module (4S LiFePO4) later, the main board is designed for it |
| Build | 201 small parts of each board, relays included, placed by JLCPCB ([ordering](hardware/README.md#ordering-with-assembly-at-jlcpcb)); ICs, RF capacitors, through-hole parts and toroids by hand |
| Cost | parts of the 5 W board ≈ 60–80 € with four bands, ≈ 45–65 € with one ([estimate](docs/01-architecture.md#11-cost-updated-rough-estimate-when-buying-from-lcscjlc)); the 25 W board adds its stages, the heat sink and the converter for 3 A, not estimated yet |
| Licences | CERN-OHL-P-2.0 (hardware), MIT (firmware, tools), CC BY 4.0 (documents) |

The documents behind these decisions: [research and concept](docs/00-research-and-concept.md) and
[architecture and decision log](docs/01-architecture.md).

## Research: polar, linear or hybrid

The question of 2 December 2026: how clean can a polar SSB transmitter built from these parts be, which error limits
it, and can open firmware beat the known limit of the QMX class (≈ −34 dBc IMD3)? A complex-baseband simulation
models the Si5351 phase path, the PWM envelope path and a switching PA with AM-AM, AM-PM and drive feedthrough. It is
checked against limiting cases and a closed-form result. The full report with all tables is
[docs/02-polar-simulation.md](docs/02-polar-simulation.md).

This research was done for 5 W with three BS170 in class E, the stage of the [5 W board](#the-5-w-board). The 25 W board
keeps its result, polar with the Si5351, and its method, but transmits with one EPC2052 per band under one heat
sink ([the 25 W board](#the-25-w-board)).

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
data (S3 and S4 below). All at 5 W: at 25 W the polar stages need a heat sink too, one for the four, for at
most 7 W of heat at a 25 W carrier; a linear PA at 50 % would make about 25 W.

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

**Polar, with the Si5351 as the phase source.** Fewer parts, no heat sink at 5 W, less winding and less RF routing than
a linear transmitter, and a battery lasts longer. Instead of a breadboard prototype, the next step was a development
board with test points and cut points (3 December 2026), with the hybrid parts as an assembly option. The product board
OSW v0.2 (10 December 2026) leaves them out: with real speech the calibrated Si5351 path ends up where the hybrid does
(≈ −42 dB, above), and the DAC is free for the audio. If the Si5351 disappoints on the assembled board, the tag
`devboard-v0.1` has the hybrid. The 25 W board (21 December 2026) takes the transmitter to 25 W, still polar: one GaN
transistor per band, and now one heat sink for the four ([the 25 W board](#the-25-w-board)).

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

## The 25 W board

The board carries the receiver, the polar transmitter for 25 W, the bank for 80, 40, 20 and 10 m, the display with
touch, the loudspeaker amplifier and the accessory port, with test points ([hardware](hardware/osw-25w/README.md)).
It took the 25 W into the radio on 21 and 22 December 2026; the owner decided it in 36 numbered points. The
receiver, the clocks, the MCU, the display and the front are those of the [5 W board](#the-5-w-board)
([what changed](hardware/osw-25w/README.md#what-changed-from-v02)). Before routing, the stages, networks, filters, the
coupler, the envelope converter, the heat path and the firmware limits were computed at 25 W with the board's component
values
([sim/pa](sim/pa/README.md#25-w-for-board-v03), [sim/filters](sim/filters/README.md#board-v03-at-25-w)).

The first build receives on every band and transmits on 20 m and on 11+10 m; the stages of 80 and 40 m are drawn and
placed but not fitted ([build options](hardware/osw-25w/BUILD-OPTIONS.md)). 11 m is for tests into a dummy load: transmitting
there is locked by the solder jumper JP203 and in the firmware.

### The transmitter at 25 W

![Output power and drain efficiency across each band](sim/pa/results/fig9_pa25_bands.png)

- **One stage per band:** an EPC2052 (EPC, gallium nitride, 100 V) with its own LMG1020 driver switches in class E,
  and its own network turns the square wave back into a sine. The relay of the band sits at the network's output, on
  the 50 Ω side: at the drain it would carry 12.9 A rms at the bottom of 80 m and raise the drain peak from 56 to
  69 V.
- **Kelvin source:** the driver's return runs on a track of its own to the source bump next to the gate, so the gate
  loop shares almost no inductance with the drain current. Without it the gate overshot to 7.1 V on 80 m (rated
  6 V); with it, as routed, the gate peaks at 5.25 V.
- **Power:** at V_ENV = 11 V at least 25.2 W on 80, 40 and 20 m and 25–29 W from 26.965 to 28.7 MHz, at 81–91 % drain
  efficiency. At the top of 10 m V_ENV may rise to 12.6 V, for 25 W up to 29.7 MHz
  ([how](sim/pa/README.md#the-top-of-10-m); with 11 V it would be 19 W). The networks of 80 m and of 11+10 m are
  weighted to the segments used most: the bottom of 80 m with CW and FT8, 11 m, and 28.0–28.5 MHz ([where the bands are
  used](sim/pa/README.md#where-the-bands-are-used)).

| Band | Output power at 11 V | Drain efficiency | Drain peak, 50 Ω / SWR 3 | IMD3 uncorrected / predistorted |
|---|---|---|---|---|
| 80 m | 25.9–34.4 W | 80.6–90.1 % | 56.0 / 77.4 V | −44.8 / −62.4 dBc |
| 40 m | 26.1–28.6 W | 87.9–90.0 % | 63.6 / 88.5 V | −37.4 / −57.3 dBc |
| 20 m | 25.2–28.9 W | 90.3–90.7 % | 50.8 / 74.5 V | −31.0 / −51.0 dBc |
| 11 m and 10 m | 18.9–29.3 W | 82.7–89.9 % | 45.9 / 67.0 V | −30.1 / −49.8 dBc |

With the stages as routed; IMD3 at 3.55, 7.1, 14.175 and 27.185 MHz, at 28.25 MHz −26.9 / −47.1 dBc.

![AM-AM, AM-PM, drain peak and loss of the stage](sim/pa/results/fig11_pa25_stage.png)

- **Linearity:** the lower bands are the more linear ones. The output capacitance of the transistor changes with the
  drain voltage, and the higher the band, the larger its share of the network. At 5 W IMD3 after predistortion is
  2.5–7 dB lower than at 25 W.
- **Heat:** with a 25 W carrier the whole transmitter (transistor, driver, network with low-pass, envelope converter)
  makes at most 7.4 W on 80 m and 7.1 W on 11+10 m, each at the lower edge, and 4.7 and 4.1 W on 40 and 20 m; of it
  the transistor loses 3.7, 3.2, 1.1 and 0.5 W.

### The envelope converter

- A half bridge of two N-channel MOSFETs (PSMN7R5-30YLD) with the UCC27282 driver switches the input voltage at
  384 kHz; an LC low-pass of order 4 (22 µH, 1.5 µF, 15 µH, 330 nF) turns it into V_ENV, the supply of the stage that
  follows the envelope. Its capacitors are film capacitors: the capacitance of X7R ceramics falls with the voltage and
  would distort the envelope.
- The filter falls by 3 dB at 42.5 kHz and by 80–83 dB at 384 kHz, and stays within −1.7 and +0.1 dB up to 20 kHz.
  Its group delay of 10–12 µs is compensated in firmware by delaying the phase path.
- At a 25 W carrier the stage draws about 3 A, and the converter loses 0.73–0.84 W from 13.8 V
  ([converter](sim/pa/README.md#envelope-converter-and-supply-at-25-w)). The center-aligned PWM of the RP2350 counts
  up and down, so at 150 MHz and 384 kHz it has ≈ 195 steps; first-order noise shaping makes up for it (−80.5 dBc,
  computed for the 5 W board).

### Heat and the limits of the firmware

![Junction against the loss of the transistor, and its rise after a step of the loss](sim/pa/results/fig15_heat25.png)

- **Heat sink:** a Fischer SK 04, 37.5 mm long, lies on the four dies over pieces of Würth WE-TGF gap pad, on five
  Würth WA-SMST spacers of 1 mm; its fins go up through a cutout in the lid. On a square inch of copper alone EPC
  gives 74 K/W; the stage may have 23–26 K/W, and with the heat sink the board reaches 20.7–21.5 K/W. With a 25 W
  carrier and the room at 40 °C the junction would reach 122 °C at the bottom of 80 m, so the firmware holds a long
  carrier there at 23 W; at the lower edge of 11 m it reaches 115 °C, on 40 and 20 m 69 and 57 °C
  ([heat path](sim/pa/README.md#heat-path-at-25-w)).
- **Mismatch:** heat is the limit, not voltage. Up to SWR 3 the drain stays at 89 V or below, of the rated 100 V,
  but the transistor loses more. The firmware estimates the junction from the sensor U803 in front of the heat sink
  and from the loss, and holds it at 125 °C by taking V_ENV back: a long carrier keeps 25 W into a matched load (23 W
  at the bottom of 80 m with the room at 40 °C) and, at the worst frequency and phase, 7–18 W at SWR 1.5 and 4–10 W
  at SWR 2. Speech averages an eighth of the carrier and
  keeps 25 W PEP.

![Long carrier against SWR, time to 150 °C after a sudden mismatch, the junction during a trip, and the drain when the drive stops](sim/pa/results/fig16_limits25.png)

- **An open or shorted antenna line:** at full drive the transistor would lose 51–76 W, and from a long 25 W carrier
  its junction reaches 150 °C after 0.12 ms on 80 m and 0.17 ms on 11 m. So the firmware checks every sample of the
  reflected power and trips through the converter: about 35 µs after the line opens it sets D = 0, V_ENV falls to
  half in 16–28 µs, and the junction stays at 138 °C at most. A comparator is not needed
  ([firmware limits](sim/pa/README.md#firmware-limits-at-25-w)).
- **The drive must not stop while V_ENV is up:** GaN has no avalanche, and the RF choke drives its current on into a
  transistor that stays off: 119–205 V at the drain from a 25 W carrier, against the rated 100 V. So the drive stops
  only below 0.5 V of V_ENV, and at a reset of the RP2350 the delay U804 keeps it running for at least 0.38 ms while
  V_ENV decays.
- **Supply:** a power supply of 13.8 V and 5 A. 25 W on every band from 12.5 V on; below 10.5 V and above 16 V the radio
  does not transmit. A 25 W carrier draws 2.7 A from 13.8 V and 3.0 A from 12 V; the DC jack is rated for 5 A, the screw
  terminal for 10 A, and the plug on the cable must be for 5 A as well (many are for 3 A). Against reverse polarity the
  P-channel MOSFET Q101 loses 0.12 W at 3 A, where a diode would lose 1.5 W; the polyfuse F101 holds 5 A.

### Band filters

![Transmission of the four low-pass filters, with the harmonics of each band](sim/filters/results/fig1_tx_lowpass.png)

- **Harmonics:** each band has a 7th-order low-pass with 40–57 dB on the 2nd and 70–89 dB on the 3rd harmonic. With the
  stage and its network in front of it, the simulated 2nd harmonic at the load lies 72 dB or more below the carrier on
  every band, the 3rd 86 dB or more. The limit is 50 dB, the project aims at 60 dB. At 25 W the toroids are T68 and the
  capacitors C0G 200 V: the inductors lose 0.4–0.5 W, those of 10 m up to 1 W, and up to 151 V stand on the capacitors
  into SWR 3. On a real board, the coupling around a filter decides more than the filter itself
  ([sim/filters](sim/filters/README.md)).

![2nd harmonic at the antenna against the coupling around the low-pass](sim/filters/results/fig3_board_coupling.png)

- **Coupling around the filter:** the relay contacts and the copper add a small capacitance from a filter's input
  to its output, past the filter. Up to about 1 pF the 2nd harmonic stays at −65 dBc or lower on every band; at
  2 pF it reaches −64 dBc on 10 m. The four relays bring 0.35 pF (Omron's isolation curve), so one relay per filter
  is enough, and the copper gets the rest of the budget (`layoutcheck.py --strict` estimates it on the routed board).
- **Coupling between the toroids:** the two outer toroids of a filter must couple with a factor below 0.015. As they are
  wound and placed they reach 0.0016 at most, and each of them 0.009 with the middle one; together that lifts the
  highest harmonic by 2.3 dB at most ([sim/toroids](sim/toroids/README.md)).

![Receive path of each band: low-pass, band-pass, relays](sim/filters/results/fig2_rx_filters.png)

- **Receive:** a Tayloe detector also mixes at the odd harmonics of its LO. The low-pass of the band and a
  band-pass keep its responses at 3f at least 105 dB and at 5f at least 152 dB down; in the band the signal loses
  0.9–1.4 dB. FM broadcast reaches the 10 m detector 127 dB down; the weakest point is medium wave on 80 m, 37 dB.
- **Measurement tap at 25 W:** R908 (4.7 kΩ in 2512) and R911 (1.2 Ω) put the tap 91.7 dB below the antenna line
  (on the 5 W board: 85 dB), so the codec gets within 0.8 dB of what it gets at 5 W, 16–18 dB below its full scale
  ([board v0.3 at 25 W](sim/filters/README.md#board-v03-at-25-w)).
- **Noise figure of the receiver:** 14–17 dB at the antenna, since the resistors at the I/Q amplifiers went from
  4.7 kΩ and 470 kΩ (24–27 dB) to 470 Ω and 47 kΩ on 27 December 2026, a hint by KL7NA
  ([sim/qsd](sim/qsd/)).

### The PCB

280 × 150 mm, four layers (JLC04161H-7628), ENIG for the flat pads of the chip-scale GaN parts; placed on 22 December
2026 and routed on 23 December 2026. The 446 footprints sit in the floor plan the owner approved on 21 December 2026:
the left half as on the 5 W board, with the 4″ display over the front left and only low parts under it, the Pico right
behind it and the receiver at the rear edge, 114 mm from the front buck; at the front right the four stages under the
heat sink, their networks in lanes behind it, the low-pass bank at the rear right and the envelope converter between the
relay driver and the controls. ERC clean, the netlist equal to the design description, DRC without errors, warnings and
unconnected items, and [`layoutcheck.py`](hardware/tools/schgen/layoutcheck.py) finds every critical way within its
target, measured on the routed copper. Under the heat sink sit only parts lower than 0.9 mm. Ten M3 holes belong to the
board alone: in the corners, along the edges and one in the middle of its right half; it lies flat on bosses of the case
and is screwed down from above ([how](hardware/osw-25w/README.md#fastening-in-the-case)). Four more carry the display.
10 N on the encoder bend the board by 0.008–0.052 mm, 20 N at the antenna jack by 0.05–0.16 mm ([sim/mech](sim/mech/)).

Every 3D model is in the repository, so KiCad's 3D viewer shows the whole board from a fresh clone. The
[BOM](hardware/osw-25w/osw-bom.csv) names a standard part for every line, Würth Elektronik first where it counts (jacks,
terminals, encoder, inductors), a second source next to it, and the LCSC number of what JLCPCB places. The first build
fits 336 of the 409 parts in the BOM; the other 73 are the stages of 80 and 40 m (39 parts), the accessory port (15),
the loudspeaker amplifier (10), the internal microphone (2), a snubber (2) and two fallbacks (5)
([build options](hardware/osw-25w/BUILD-OPTIONS.md)).
The EPC2052 and the LMG1020 are chip-scale parts: they need reflow, not an iron.

Since 5 December the board also has what the radio needs to work on its own
([details](hardware/osw-25w/README.md#front-and-accessory-port)):

- a socket for a 4″ SPI TFT (ST7796S, 480 × 320) with resistive touch, which stands on 17 mm standoffs above the
  board, its glass 3.9 mm above the tallest toroids. A flat plate above it, the top of the case, has its window,
  and the encoder (with a shaft extension) and the buttons (with plungers) reach through it; there is no front
  panel board. The touch needs no pin of the Pico: an I²C-SPI bridge on the bus that is already
  there gives it an SPI of its own;
- the audio from the codec DAC, to the headphones and to a class AB loudspeaker amplifier (≈ 0.56 W), which
  plugging in headphones switches off; the places of the loudspeaker amplifier and of an internal electret microphone
  stay empty in the first build;
- a front supply for the loudspeaker and the display: a synchronous buck that the Pico clocks at 2.1429 MHz, so that
  its harmonics fall between the bands;
- an accessory port behind the controls for the antenna tuner or an external PA: a 2 × 5 box header for a ribbon
  cable with I²C behind a protecting buffer, 5 V and the transmit line TR, every signal between two ground wires; the
  RF goes on its own BNC cable. The band data is our own and suits the planned antenna tuner; other amplifiers need a
  small adapter;
- a 25 MHz TCXO in 3.2 × 2.5 mm for the Si5351, the CTS 525L25010ITR (±1 ppm), with the IQD IQXT-604 (Würth
  830410011101, ±0.5 ppm) as second source on the same pads.

A review before the routing of v0.2 checked every IC pin against its net, the states at power-up and the envelope
stage, and found two faults there, both fixed: the envelope half bridge is off at power-up (today the UCC27282
with both inputs pulled down), and the Schottky diode D701 catches the filter current if the load drops away while
transmitting ([open points](hardware/osw-25w/README.md#open-points)). Remote operation goes over USB and a computer at the
radio; the board takes the Pico 2 without W, and an area behind the Pico stays free of copper for trying a Pico 2 W.

A second review on 6 December went over the whole repository. The measurement tap was too strong for the codec
at 5 W; the 5 W board has it 85 dB below the antenna line, the 25 W board 91.7 dB
([level plan](sim/filters/README.md#level-during-the-self-calibration)). The pull-ups of the Si5351 bus moved to the
Si5351's own supply, so USB alone feeds nothing into it, and the documents got corrected numbers for the 5 V regulator
while transmitting and for battery operation. The owner decided the open points the same evening: R911 = 2.7 Ω (1.2 Ω at
25 W), the codec at 93.75 kS/s from a 24 MHz clock out of the USB PLL, a 16 V TVS at the input, at least 6 cm² of copper
for the 5 V regulator, 4S LiFePO4 as the battery, C704 in a 2220 package (film capacitors at 25 W) and a TVS at the
keying output. Still open then: the noise figure of the receiver on 10 m, computed since and lowered by 10 dB with
other resistors ([sim/qsd](sim/qsd/)); the first board will show it.

Ordering the parts on 7 December turned up two that are no longer made. TI discontinued the relay driver ULN2803A
in its 18-pin package; U205 is now a Toshiba TBD62083A on the same footprint. As a DMOS driver it drops ≈ 0.2 V
instead of the Darlington's 0.8–1 V, so the relay coils get ≈ 4.6 V or more, where the ULN2803A left ≈ 4.2 V and
at worst 3.8 V against the 4.0 V the relays need to pull in. Eight 10 kΩ resistors hold its inputs off at power-up.
The Tayloe detector takes the SN74CBT3253C, TI's pin-for-pin replacement of the SN74CBT3253; its
4 pF more at the detector input cost 0.02 dB on 10 m. The Si5351A-B-GTR stays as it is; the
[ordering notes](hardware/osw-25w/README.md#bill-of-materials) list what to watch for the other parts.

![Floor plan of the 25 W board with the critical spots](hardware/osw-25w/images/osw-floorplan.png)

The floor plan of the 25 W board as placed on 22 December 2026; its left half is that of the 5 W board for the 4″
display, approved on 10 December 2026. The dashed boxes are the function groups, dashed outlines the parts that are not fitted, and the
teal frame is the display above the board: the parts under it are 7 mm high at most. The numbers mark the spots
where the layout decides whether the circuit works as simulated
([layout guide](hardware/osw-25w/LAYOUT.md#placement-of-v03-22-december-2026)):

1. **Front buck:** it switches the input voltage at 2.1429 MHz with steep edges, next to a receiver that hears
   microvolts. The clock puts its harmonics between the bands; a tight hot loop, 114 mm from the receiver mixer,
   keeps their level down.
2. **Class E stages:** each EPC2052 switches with edges of about a nanosecond, and at the bottom of 80 m 12.9 A rms
   flow between its drain and its network. Its gate loop with the Kelvin source and its drain node with the shunt
   capacitors and the choke must be small: on 11+10 m the output capacitance of the transistor, its tracks and the
   heat sink are the whole shunt capacitance.
3. **Envelope converter:** it switches the input voltage at 384 kHz with steep edges and about 3 A. Its 37th
   harmonic, 14.208 MHz, falls inside the 20 m band, and others fall into 10 and 11 m.
4. **Current shunt:** R703, 20 mΩ, with a Kelvin connection, so that the track resistance is not measured too.
5. **Receiver:** the mixer and the I/Q amplifier work at microvolt levels; clocks and digital lines stay away.
6. **Si5351 and clocks:** CLK_TX runs from the synthesizer around the envelope converter to the clock gate U802
   (102 mm in a straight line, 135 mm at most), and from there the clocks of the four drivers run 23–93 mm, under the
   heat sink. At these edge rates they are transmission lines:
   over solid ground, without stubs, never alongside sensitive signals.
7. **Low-pass bank:** four filters, two side by side in each row, 40–57 dB on the 2nd and 70–89 dB on the 3rd
   harmonic, but only if nothing couples from a filter's input past it to its output: about 1 pF in all, of which the
   relays take 0.35 pF (above). The two sides of each relay stay apart, and the return of each filter runs below the
   ground plane.
8. **Power input:** up to 5 A through F101 and Q101. The 5 V regulator dissipates ≈ 1.3 W while receiving and needs
   at least 6 cm² of ground copper, partly on the bottom layer.
9. **T/R relay and tap:** while transmitting, the receiver listens through a tap 91.7 dB below the antenna line for the
   self-calibration. The relay itself lets the PA output through, 2.1–2.8 dB (10 m) to 19–20 dB (80 m) below the tap;
   that path is linear and the calibration takes it in. The copper must not add another one.

The microphone and key jacks have 1 nF capacitors right at their contacts, which short RF picked up by the cables
to ground.
[LAYOUT.md](hardware/osw-25w/LAYOUT.md) gives the layout rules for each spot, and
[`layoutcheck.py`](hardware/tools/schgen/layoutcheck.py) checks the lengths of the critical lines against their
targets and the heights under the display and the heat sink.

## The 5 W board

![The 5 W board in 3D, its 4″ display on four standoffs over the front left](hardware/osw-5w/images/osw-3d-display.png)

The radio began with 5 W, and the board stays: 225 × 120 mm, without a heat sink and without chip-scale parts
([hardware](hardware/osw-5w/README.md)). Three BS170 in parallel form one class E stage for all bands; a relay joins the
network of the band to their drain ([sim/pa](sim/pa/README.md#results-on-every-band)). Everything else is that of
the 25 W board, and so is the firmware, which brings limits of its own for this stage
([computed](sim/pa/README.md#firmware-limits-at-5-w)).

v0.2 (10 to 21 December 2026) was routed and never built, and the work on the 25 W board found faults that it had too.
v0.3 of 28 December 2026 corrects them ([what changed](hardware/osw-5w/README.md#what-changed-from-v02)): the drive now
outlasts a reset of the Pico until the supply of the stage has fallen, the envelope converter has the half bridge of the
25 W board, which a surge at the input cannot break, the receiver hears 10 dB more, and a ninth mounting hole takes the
pull of the antenna cable. v0.3 is routed and passes every check; **v0.2 is not to be ordered**. The development board
v0.1 before it is the tag `devboard-v0.1`.

## Production data

Both boards are released as v0.3 (29 December 2026), each with the Gerbers, the BOM, the two files for an order with
assembly at JLCPCB, the schematic, the assembly drawing and the 3D model ([what is in a
release](hardware/README.md#releases), [how to order](hardware/README.md#ordering-with-assembly-at-jlcpcb)). The files
of one release belong together: always take the Gerbers, the parts list and the positions from the same one.

<p>
  <b>OSW v0.3, 25 W:</b> &nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-25w-v0.3"><b>release with all files</b></a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-25w-v0.3/osw-25w-v0.3-gerbers.zip">Gerbers and drill files (zip)</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-25w-v0.3/osw-25w-v0.3-jlcpcb-bom.csv">parts list for JLCPCB</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-25w-v0.3/osw-25w-v0.3-jlcpcb-cpl.csv">positions for JLCPCB</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-25w-v0.3/osw-25w-v0.3-bom.csv">whole BOM</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-25w-v0.3/osw-25w-v0.3-schematic.pdf">schematic</a>
</p>

<p>
  <b>OSW v0.3, 5 W:</b> &nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-5w-v0.3"><b>release with all files</b></a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-5w-v0.3/osw-5w-v0.3-gerbers.zip">Gerbers and drill files (zip)</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-5w-v0.3/osw-5w-v0.3-jlcpcb-bom.csv">parts list for JLCPCB</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-5w-v0.3/osw-5w-v0.3-jlcpcb-cpl.csv">positions for JLCPCB</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-5w-v0.3/osw-5w-v0.3-bom.csv">whole BOM</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-5w-v0.3/osw-5w-v0.3-schematic.pdf">schematic</a>
</p>

<p>
  <b>OSW v0.2 (5 W, never built, not to be ordered):</b> &nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-v0.2"><b>release with all files</b></a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-v0.2/osw-v0.2-gerbers.zip">Gerbers and drill files (zip)</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/download/osw-v0.2/osw-v0.2-bom.csv">BOM</a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/blob/osw-v0.2/hardware/images/osw-layers.png">the four layers</a>
</p>

Nothing of it is built or measured yet, and the reviews by others are still coming in: order a board to build and test
along, not as a finished radio. A change that comes out of the reviews or of the first board makes a new version with a
release of its own.

## Antenna tuner (concept)

An automatic tuner is planned as a module of the stack, under the radio
([docs/01 §5.2](docs/01-architecture.md#52-antenna-tuner)): an L network of nine coils and nine capacitors in binary
steps, each switched by a bistable relay, tuned by the radio at about 1 W through its own coupler and supplied from
the accessory port. Computed in [sim/tuner](sim/tuner/), not built.

![Power into the antenna against the SWR, with and without the tuner](sim/tuner/results/fig2_power_vs_swr.png)

- **Worth it:** without a tuner the firmware takes the power back as the SWR rises. With the tuner the stage sees
  50 Ω: computed for the 5 W board, whose drain peak sets the limit, 2–3 dB more power into the antenna at SWR 2,
  4–5 dB at SWR 3 and more than 6 dB above, for 0.1 dB of loss into a matched antenna. At 25 W the heat of the
  transistor sets the limit from SWR 1.2 on (a long carrier keeps 4–9 W at SWR 2), so the tuner gains more.

![Loads matched to SWR 1.3 on the Smith chart, ATU-100 values against binary steps](sim/tuner/results/fig1_coverage.png)

- **Values:** N7DDC's ATU-100 steps its coils and capacitors by about 2.2 instead of 2. The gaps leave holes (the
  light streaks), and its 8.5 µH stop at ≈ 930 Ω on 80 m. Binary steps (0.035–8.96 µH, 5–1280 pF, 19 relays) match
  every load inside SWR 10 on 80 and 40 m, 99.7 % on 20 m and 94.5 % on 10 m, and end-fed wires of 2–4 kΩ on every
  band.
- **25 W:** the relays carry up to 2.4 A (both contacts of each relay in parallel) and see up to
  177 V peak inside SWR 10, 341 V with an end-fed wire of 2.5 kΩ; the network loses at most 0.8 dB.
- **Supply from the accessory port:** bistable relays switched one at a time draw 20–40 mA for 10 ms each, at most
  30 mA averaged over a tune of about 3 s, and nothing in between. The polyfuse F901 holds 70 mA at 50 °C, and U101
  dissipates 0.2–0.35 W more for those seconds: J903 is enough. Monostable relays would need 0.53 A.

## Repository layout

```
docs/            research, architecture and simulation report; docs/figures/: the diagrams of this README
sim/polar/       polar transmitter simulation: model, validation, study, results
sim/pa/          the transmitters of the boards, simulated with their component values: the stages of the 25 W board
                 (pa25.py and the scripts after it) and the stage of the 5 W board
sim/filters/     band filters of the boards: low-pass and band-pass of every band
sim/qsd/         receive detector and its amplifiers: noise figure, sensitivity, image
sim/toroids/     the hand-wound toroids of the boards: turns, trimming, loss and coupling
sim/tuner/       antenna tuner concept: values, loss, stress at 25 W, the tuning run, supply from the accessory port
sim/mech/        bending of the boards at the controls and the antenna jack, on standoffs at their mounting holes
sim/bands.py     band plan and band-dependent values, shared by sim/pa, sim/filters and sim/tuner
firmware/        RP2350 firmware — MIT; si5351-quicktest/: the bench test of the Si5351 phase path
tools/           PC programs: quick-test runner and analysis
measurements/    reports of bench measurements
web/             GitHub Pages: the web flasher, the 3D view of both boards, the firmware's simulator, the front panel
                 and the workshop (published by .github/workflows/flasher.yml)
hardware/        KiCad 10: osw-25w/ and osw-5w/ hold the boards (schematic, routed PCB, BOM, documents, images, the
                 case for a 3D printer), lib/ the library, tools/ the scripts for both, WINDING.md how to wind the
                 toroids, CASE.md how to print and to put together the case — CERN-OHL-P-2.0
NEXT.md          what is open, in its order; HISTORY.md: what was done and decided, and why
```

## Running the simulation

```sh
python3 -m venv .venv
.venv/bin/pip install numpy matplotlib
.venv/bin/python sim/polar/test_polarsim.py              # validation, about 1 s
.venv/bin/python sim/polar/study.py                      # all experiments, a few minutes
.venv/bin/python sim/polar/study.py --voice talk.m4a     # plus your own voice (needs ffmpeg)
.venv/bin/python sim/pa/pa25.py                          # 25 W board: its class E stages, about 2.5 minutes
.venv/bin/python sim/pa/parts25.py                       # 25 W board: the parts at full power, about 3.5 minutes
.venv/bin/python sim/pa/coupler25.py                     # 25 W board: the coupler (ngspice), about a minute
.venv/bin/python sim/pa/supply25.py                      # 25 W board: envelope converter and supply, a second
.venv/bin/python sim/pa/heat25.py                        # 25 W board: heat path, about 15 s
.venv/bin/python sim/pa/limits25.py                      # 25 W board: firmware limits, about 15 minutes
.venv/bin/python sim/pa/classe.py                        # 5 W board: class E stage on 20 m, about 4 minutes
.venv/bin/python sim/pa/bands_pa.py                      # 5 W board: the stage on every band, about 20 minutes
.venv/bin/python sim/pa/limits5.py                       # 5 W board: firmware limits, about 8 minutes (ngspice)
.venv/bin/python sim/pa/polar_check.py                   # 5 W board: the simulated stages in the polar model
.venv/bin/python sim/pa/thermal.py                       # 5 W board: heat and SWR limits, about half an hour
.venv/bin/python sim/filters/filters.py                  # band filters and coupling, a few seconds
.venv/bin/python sim/qsd/qsd.py                          # receive detector: noise and image, a few seconds
.venv/bin/python sim/toroids/toroids.py                  # hand-wound toroids of both boards, a good minute
.venv/bin/python sim/tuner/tuner.py                      # antenna tuner concept, about three minutes
.venv/bin/python sim/mech/plate.py                       # bending of both boards, about a minute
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
      stack-up, rules, placement and a [layout guide](hardware/osw-25w/LAYOUT.md)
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
- [x] The 25 W board, OSW v0.3: decided in 36 numbered points, every stage, the converter, the heat path and the firmware
      limits computed, the board placed (21–22 December 2026); v0.2 archived as the release `osw-v0.2`, not built
- [x] The 25 W board: routed, ground stitching, DRC and layout check clean, the PA computed with the inductances of its
      copper, the four layers as pictures (23 December 2026)
- [x] Firmware, milestone M0: console and CAT over USB, the transmit protection as tested logic, freely
      assignable buttons with PTT, settings in flash, a simulator on the PC and a test program
      ([firmware/osw](firmware/osw/), 23 December 2026)
- [x] Firmware, milestones M1 to M3 and part of M4, written and tested on a simulated board: the display,
      the receiver with its DSP, the USB sound card, transmitting behind the protection, the calibrations through the
      coupler's tap, the guided self-test, voice memories, memory channels, the CW decoder and SAM; a front panel and
      a workshop in the browser ([firmware/osw](firmware/osw/), 24 December 2026)
- [x] Firmware, FT8 and FT4 without a PC, with the QSO sequence and the log, a WSPR beacon and an antenna analyser,
      written and tested on a simulated board ([firmware/osw](firmware/osw/README.md#ft8-in-the-radio),
      24 December 2026)
- [x] One firmware for the 25 W and the 5 W board, each with its own computed limits, found by a board ID; the display,
      the codec and the clocks start with the 13.8 V ([firmware/osw](firmware/osw/README.md#two-boards),
      27 December 2026)
- [x] One repository for both boards, with one set of scripts that writes the shared circuits once; the CI checks both
      ([hardware](hardware/README.md), 28 December 2026)
- [x] The 5 W board, OSW v0.3: a new revision without the faults of v0.2, with the receiver, the converter and the drive
      delay of the 25 W board, routed and checked ([what changed](hardware/osw-5w/README.md#what-changed-from-v02),
      28 December 2026)
- [x] Firmware, SSTV in the radio: pictures received, painted on the touch screen, kept and sent, in five modes, written
      and tested on a simulated board ([firmware/osw](firmware/osw/README.md#sstv-in-the-radio), 28 December 2026)
- [x] Both boards released as v0.3, with the parts list and the positions for an order with assembly at JLCPCB
      ([production data](#production-data), 29 December 2026)
- [x] A case for a 3D printer for each of the two boards, a first draft, not printed yet
      ([hardware/CASE.md](hardware/CASE.md), 29 December 2026)
- [ ] The 25 W board: expert review, first build (transmitting on 20 m and 11+10 m first)
- [ ] Envelope stage on the bench: into a load of about 4 Ω (≥ 50 W) first, then the two-tone test with the PA
- [ ] Tune all four bands on the first board
- [ ] Receiver on the board: the DSP's load on core 1, SSB reception
- [ ] Transmitter on the board: PA measurements, the self-calibration
- [ ] Firmware: everything that so far ran on the simulated board tried on the real one
- [ ] v1.0: test builders, the case printed and tried, battery module, antenna tuner
- [ ] Later: a core module others can build on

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

The board is routed, and nothing is built yet. Comments on the simulation, the schematic and the layout are worth
more right now than code. Open an issue. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

- Hardware (`hardware/`): [CERN-OHL-P-2.0](hardware/LICENSE)
- Firmware, simulation and tools: [MIT](LICENSE)
- Documents, figures and this README: [CC BY 4.0](docs/LICENSE)
- Datasheets in [`hardware/datasheets/`](hardware/datasheets/): © their makers, included for reference and not
  covered by these licences
- [three.js](https://threejs.org/) in [`web/3d/lib/three/`](web/3d/lib/three/), which the 3D view uses: © the
  three.js authors, [MIT](web/3d/lib/three/LICENSE)
- The libraries and fonts in the firmware and on the web pages (the Pico SDK, TinyUSB, LVGL, the fonts, three.js
  and others), each under its own permissive licence: [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt), which
  the releases carry and the firmware prints with the console command `licences`

## Disclaimer

OpenShortWave is a research project: nothing has been built or measured yet, and the numbers come from simulations,
partly with assumed PA data. Transmitting needs an amateur radio licence. Responsibility for lawful operation,
including the limits for spurious emissions, remains with the operator.
