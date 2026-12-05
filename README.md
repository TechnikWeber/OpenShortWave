# OpenShortWave — an open SSB transceiver for 80, 40, 20 and 10 m

<p>
  <img alt="Status: research" src="https://img.shields.io/badge/status-research-orange">
  <a href="https://github.com/TechnikWeber/OpenShortWave/actions/workflows/ci.yml"><img alt="tests" src="https://img.shields.io/github/actions/workflow/status/TechnikWeber/OpenShortWave/ci.yml?branch=main&label=tests"></a>
  <a href="https://github.com/TechnikWeber/OpenShortWave/actions/workflows/hardware.yml"><img alt="ERC and DRC" src="https://img.shields.io/github/actions/workflow/status/TechnikWeber/OpenShortWave/hardware.yml?branch=main&label=ERC%20%2B%20DRC"></a>
  <img alt="Platform: RP2350 (Pico 2)" src="https://img.shields.io/badge/platform-RP2350%20%28Pico%202%29-blue">
  <img alt="Bands: 80, 40, 20, 10 m" src="https://img.shields.io/badge/bands-80%20%7C%2040%20%7C%2020%20%7C%2010%20m-blue">
  <a href="#license"><img alt="License: CERN-OHL-P / MIT / CC BY" src="https://img.shields.io/badge/license-CERN--OHL--P%20%2F%20MIT%20%2F%20CC%20BY-green"></a>
</p>

<p>
  <a href="#research-results-as-of-3-december-2026"><b>Research results</b></a> &nbsp;·&nbsp;
  <a href="#development-board-v01"><b>Dev board</b></a> &nbsp;·&nbsp;
  <a href="docs/02-polar-simulation.md"><b>Full report</b></a> &nbsp;·&nbsp;
  <a href="sim/polar/"><b>Simulation</b></a> &nbsp;·&nbsp;
  <a href="firmware/si5351-quicktest/"><b>Si5351 quick test</b></a> &nbsp;·&nbsp;
  <a href="https://technikweber.github.io/OpenShortWave/flash/"><b>Web flasher</b></a> &nbsp;·&nbsp;
  <a href="hardware/"><b>Schematic</b></a> &nbsp;·&nbsp;
  <a href="hardware/LAYOUT.md"><b>Layout</b></a> &nbsp;·&nbsp;
  <a href="#roadmap"><b>Roadmap</b></a>
</p>

**A shortwave SSB transceiver you can build, understand and repair: open hardware, open firmware, discrete parts,
aiming for under 50 €.**

OpenShortWave is a 5 W SSB transceiver for 80, 40, 20 and 10 m, built around a Raspberry Pi Pico 2 (RP2350), an Si5351
synthesizer and parts that stay available for years: 74-series logic, standard op-amps, a 24-bit audio codec, BS170
MOSFETs. There is no single-chip transceiver in it. It works on its own with a display, a knob and a speaker, and
from a computer over USB (audio and CAT). A 25 W amplifier module is developed alongside. The band filters and the
PA networks of all four bands sit on the board and are switched by relays.

The transmitter is a **polar** transmitter: the firmware splits the SSB signal into an envelope and a phase, a
switching PA produces the phase and its supply voltage follows the envelope. That is efficient and needs few parts,
but it only gets clean with careful timing and a self-calibration, so the radio measures its own transmitter through
its own receiver. Most of the quality is in the firmware.

> **Status: research — no hardware exists yet.** The transmitter principle was chosen by simulation on
> 2 December 2026. Every simulation result below comes out of [`sim/polar/`](sim/polar/) and can be re-run; the PA
> data in it are assumptions until the first board measures them. The next step is an evening on the bench: the
> [Si5351 quick test](firmware/si5351-quicktest/) checks the biggest risk of the polar transmitter with a Pico 2, an
> Si5351 module and a few resistors; the [web flasher](https://technikweber.github.io/OpenShortWave/flash/) puts its
> firmware on the Pico from the browser. The schematic of the development board v0.1 is drafted in KiCad
> ([hardware/](hardware/)): complete for all four bands and passing the electrical rules check, with first-cut
> values; the first boards are fitted for 20 and 10 m. Its class E stage on every band, the band filters and the envelope
> filter are simulated with their component values ([`sim/pa/`](sim/pa/), [`sim/filters/`](sim/filters/)), and its
> PCB is placed and ready for routing ([layout guide](hardware/LAYOUT.md)) — see [the roadmap](#roadmap).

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
- **Easy to build** — SMD parts assembled by JLCPCB; a few through-hole parts and toroids by hand.
- **Numbers before solder** — every design decision is backed by a calculation that anyone can re-run.

## Design in one page

**Receiver:** antenna → low-pass → T/R relay → band-pass → Tayloe quadrature sampling detector (74CBT3253, LO from
the Si5351 through a 74AC74) → low-noise op-amps → 24-bit codec → DSP on the RP2350.

**Transmitter (polar):** the RP2350 splits the SSB signal into envelope and phase.
- **Phase:** Si5351 frequency updates over I²C, timed by the PIO → gate driver → class E PA with 3 × BS170 and a
  network per band.
- **Envelope:** center-aligned PWM at 384 kHz → synchronous buck → LC low-pass of order 4 → PA supply.
- **Option on the same board ("hybrid"):** codec DAC → QSE → limiter as the phase source instead of the Si5351,
  selected by a multiplexer. Fitted if the Si5351 turns out worse in reality than in the simulation.
- **Output:** T/R relay → low-pass → SWR bridge → antenna.

**Bands:** a fixed bank on the board. Each band has a class E network, a 7th-order low-pass and a band-pass, each
behind a relay. 11 m is received through the 10 m filters; transmitting there is locked.

**Self-test and calibration:** a resistive tap from the antenna output feeds the receiver. The radio measures delay,
AM-AM, AM-PM, drive feedthrough and I/Q balance of its own transmitter and corrects them in firmware.

| Topic | Decision |
|---|---|
| Bands | 80, 40, 20 and 10 m on one board, switched by relays; 11 m receive only. Dev board v0.1 is fitted for 20 and 10 m first |
| Modes | SSB; CW and digital modes (FT8) over USB; AM and FM later, the hardware is prepared for them |
| Transmitter | polar: class E PA, envelope by a synchronous buck, phase from the Si5351; hybrid phase path as an assembly option |
| Power | 5 W in the radio; a 25 W PA module developed alongside |
| Control | standalone (TFT, encoder, speaker, microphone) and over USB (audio + CAT) |
| Supply | 9–16 V; battery module (18650/21700) later, the main board is designed for it |
| Build | SMD assembled by JLCPCB; through-hole parts and toroids by hand |
| Licences | CERN-OHL-P-2.0 (hardware), MIT (firmware, tools), CC BY 4.0 (documents) |

The documents behind these decisions: [research and concept](docs/00-research-and-concept.md) and
[architecture and decision log](docs/01-architecture.md) (German working versions in [docs/de/](docs/de/)).

## Research results (as of 3 December 2026)

The question: how clean can a polar SSB transmitter built from these parts be, which error limits it, and can open
firmware beat the known limit of the QMX class (≈ −34 dBc IMD3)? A complex-baseband simulation models the Si5351
phase path, the PWM envelope path and a switching PA with AM-AM, AM-PM and drive feedthrough. It is checked against
limiting cases and a closed-form result. The full report with all tables is
[docs/02-polar-simulation.md](docs/02-polar-simulation.md).

### Six transmitters compared

All scenarios contain the assumed PA (AM-PM 20°, feedthrough −40 dB, AM-AM 10 %), the PWM envelope and a delay
calibration. dBc are relative to one of the two tones; adjacent-channel power is the worse side, relative to the
wanted channel.

| | Scenario | Two-tone IMD3 | Speech-like noise: adjacent channel | Real voice: adjacent channel |
|---|---|---|---|---|
| S1 | Si5351 12 kS/s, PA uncalibrated | −29.6 dBc | −31.7 dB | −36.7 dB |
| S2 | Si5351 12 kS/s, calibrated (QMX class) | −34.4 dBc | −38.6 dB | −41.6 dB |
| S3 | **OSW polar:** Si5351 16 kS/s, null-synchronous | **−43.3 dBc** | **−43.9 dB** | −42.6 dB |
| S3b | as S3, but 8 kS/s (I²C within the datasheet) | −34.1 dBc | −31.4 dB | −38.0 dB |
| S4 | **OSW hybrid:** QSE phase path, well calibrated | **−51.4 dBc** | **−50.7 dB** | −42.9 dB |
| S4b | OSW hybrid, roughly calibrated | −43.9 dBc | −42.3 dB | −40.2 dB |

- The QMX-like scenario S2 gives −34.4 dBc; the QMX measures ≈ −34 dBc. The PA data are assumptions, so this is a
  plausibility check, not a confirmation.
- Null-synchronous updates (a firmware method of our own) and 16 kS/s (S3) gain about 9 dB over the QMX class
  without extra hardware. 16 kS/s need the I²C bus at 1 MHz, above the datasheet limit; inside it (S3b, 8 kS/s) the
  Si5351 path stays at QMX level.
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

### The bottleneck: the Si5351 phase path

![IMD3 and adjacent channel over the Si5351 update rate](sim/polar/results/fig1_phase_path.png)

- Between two updates the Si5351 phase runs linearly, but the true phase of an SSB signal jumps at every envelope
  null. Every doubling of the update rate gains ≈ 12 dB.
- One update is ≈ 47 I²C clocks: ≈ 8 kS/s at 400 kHz (the datasheet limit), 16–21 kS/s at 1 MHz.
- **Projection** (the envelope follows the phase the Si5351 actually runs) and **null-synchronous updates** (an
  update interval centred on every envelope null) gain 7–9 dB in the two-tone test and ≈ 2 dB with noise.
- The QSE phase path of the hybrid reaches −78 dBc with a 96 kHz DAC: no longer a bottleneck.

### What the calibration has to do

![PA errors: AM-PM and feedthrough](sim/polar/results/fig4_pa.png)

- AM-PM of the PA is the largest single error in the two-tone test: 20° give −39 dBc uncorrected and −58 dBc with a
  PA model that is right to 10 %.
- The radio therefore measures its own PA through the receiver and predistorts. Without that, polar is not clean.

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

![Hybrid: image rejection and carrier leak of the QSE](sim/polar/results/fig8_hybrid_iq.png)

- In the hybrid the limiter turns I/Q imbalance and carrier leak into broadband distortion: ≥ 50 dB image rejection
  and ≤ −50 dB carrier leak are needed for ≈ −55 dBc. With a 96 kHz DAC rate a line at ±45 kHz remains at −60 dBc;
  at 192 kHz it drops to −77 dBc.

![Hybrid: feedback from the PA into the limiter input](sim/polar/results/fig10_feedback.png)

- PA output that couples back into the hybrid's limiter acts like an AM-PM proportional to the envelope. The complete
  hybrid tolerates −30 dB relative to the limiter drive (≈ 1 dB loss): at 5 W the limiter input needs ≥ 63 dB of
  isolation from the output. The Si5351 path is ≈ 35 dB less sensitive ([report §4.10](docs/02-polar-simulation.md)).

### Supply current and cost

Estimate for 5 W PEP at 12 V (assumptions in the report, not a simulation):

| Signal | mean output power | linear (class AB) | polar | factor |
|---|---|---|---|---|
| FT8 / CW (constant envelope) | 5.0 W | 0.91 A | 0.56 A | 1.6 |
| Two-tone | 2.5 W | 0.67 A | 0.30 A | 2.3 |
| Speech-like noise, unprocessed | 0.64 W | 0.46 A | 0.10 A | 4.7 |
| Real voice recording, unprocessed | 0.12 W | 0.31 A | 0.04 A | 7.5 |

Parts cost of the transmitter section (rough, ±30 %): linear 7–11 €, polar with Si5351 3–5 €, polar with the hybrid
option 5–9 €. The rest of the radio costs the same in every variant. A complete standalone 5 W radio comes to
≈ 43–58 € with the chosen variant (polar with the hybrid option) and ≈ 40–55 € without the option.

### The decision

**Polar, with the Si5351 as the standard phase source and the hybrid parts as an assembly option on the same
board.** Fewer parts, no heat sink, less winding and less RF routing than a linear transmitter, and a battery lasts
longer. If the Si5351 disappoints on the bench, the hybrid path is switched on by software without a new board.

## Development board v0.1

The first board carries the receiver, the polar transmitter with the hybrid as an assembly option, the bank for
80, 40, 20 and 10 m, test points and cut points ([hardware](hardware/README.md)). v0.1 is fitted for 20 and 10 m;
80 and 40 m follow once these work. Before routing, its class E stage on every band, the band filters and the envelope
filter were simulated with the board's component values ([sim/pa](sim/pa/README.md),
[sim/filters](sim/filters/README.md)). The PCB is placed and waits for routing ([layout guide](hardware/LAYOUT.md)).

### The class E stage

![Drain voltage and switch current of the class E stage](sim/pa/results/fig1_drain.png)

- Three BS170 in parallel switch at 14.2 MHz. The network behind them turns the square wave back into a sine and is
  tuned so that the drain voltage is back near zero when the transistors switch on again. Voltage and current
  hardly overlap, so the drain efficiency stays at 84–86 % on 20 m.
- At V_ENV = 12 V the stage delivers 6.5 W into 50 Ω. The price is a drain peak of 4.1 × V_ENV, 49.4 V; the BS170
  is rated for 60 V.

![Output power, AM-PM and efficiency against V_ENV](sim/pa/results/fig2_amam_ampm.png)

- The output amplitude follows V_ENV within 0.5 dB from 0.5 to 14 V. This is what polar needs: the envelope only has
  to set the supply.
- AM-PM stays small down to 5 V (−4.7°) and grows below it: −15.3° at 1 V. Below 1 V the gate-drive feedthrough
  dominates; at V_ENV = 0 the output is 45.0 dB below full power (the research results assumed −40 dB).
- Fed into the polar model with an ideal phase path, the simulated stage gives −32.3 dBc IMD3 uncorrected and
  −52.2 dBc with predistortion. The assumed PA gave −32.7 and −51.9 dBc, so the results above stand.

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

- The lower bands are the more linear ones. The output capacitance of the BS170 changes with the drain voltage,
  and the higher the band, the larger its share of the network. 10 m is the weakest band: 5 dB above the assumed
  PA after predistortion, still 53 dB below PEP.
- 11 m is received through the 10 m filters. Transmitting there is locked by a solder jumper and in the firmware;
  both can be opened where 27 MHz is allowed, or for tests into a dummy load.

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
- **Receive:** the low-pass and a band-pass of each band keep the Tayloe detector's responses at 3f and 5f more
  than 105 dB down.

### Mismatch and heat

![Drain peak, loss per BS170 and allowed V_ENV against the SWR](sim/pa/results/fig8_thermal.png)

- At SWR 2 the drain peak depends on the phase of the reflection, that is on the cable length. At V_ENV = 11 V the
  worst case is 59.2 V on 10 m and 59.0 V on 40 m, 1 V below the 60 V rating of the BS170.
- **Voltage limit:** the firmware keeps V_ENV ≤ 11 V (at least 5 W into 50 Ω on every band) and the drain peak
  ≤ 54 V. Full power goes into an SWR of up to 2.0 on 80 m, 1.8 on 20 m, 1.4 on 10 m and 1.3 on 40 m; above that
  V_ENV goes down in proportion, above SWR 3 to about 1 W.
- **No heat sink:** into a matched antenna each BS170 loses at most 0.4 W, and the junction stays near 100 °C at
  40 °C ambient. A long carrier into a mismatch would heat them past 150 °C, so the firmware holds the measured
  stage loss at 1.5 W on average. SSB never reaches it; CW, FT8, AM or FM into a poor antenna do
  ([sim/pa](sim/pa/README.md#heat-and-the-firmware-limits)).

### The envelope filter

![Gain and group delay of the envelope filter](sim/pa/results/fig3_envelope_filter.png)

- The LC filter between the envelope buck converter and the PA has to suppress the 384 kHz PWM by more than 80 dB
  and pass the envelope up to 20 kHz unchanged. How flat it stays depends on the load: the PA looks like 16–19 Ω,
  depending on the band, and the first cut, designed for 24 Ω, lost 2 dB at 20 kHz.
- Retuned for 20 Ω: within 0.5 dB up to 20 kHz on 20 m (1.4 dB on 10 m) and −83.9 dB at 384 kHz. That costs at most
  0.5 dB of IMD3. Its group delay of 11.6 µs is compensated in firmware by delaying the phase path.

### The PCB

![Dev board v0.1 in 3D, placed, not yet routed](hardware/images/devboard-3d.png)

225 × 120 mm, four layers (JLC04161H-7628), all 393 parts placed by function group, net classes and design rules
set up. Routing comes next. The 3D view shows v0.1 as it is fitted, with 20 and 10 m. All toroids stand on the
board, which saves room: the band bank adds 45 mm to the width of the single-band board. With all four bands
fitted:

![Dev board v0.1 in 3D with all four bands fitted](hardware/images/devboard-3d-allbands.png)

Every 3D model is in the repository, so KiCad's 3D viewer shows the whole board from a fresh clone. The
[BOM](hardware/osw-devboard/osw-devboard-bom.csv) names Würth Elektronik as the first source wherever they make the
part, with the standard part next to it. Resistors and capacitors without a Würth part stay generic (value, size,
rating) and are chosen when ordering; every other part carries the part number of a standard part.

Since 5 December the board also has what the radio needs to work on its own and with a bigger amplifier
([details](hardware/README.md#front-and-accessory-port)):

- a 14-pin header for the common SPI TFT displays (ILI9341, ST7789). The display sits on a plate above the board,
  the top of the case, and the encoder and the buttons reach through it; there is no front panel board. The header
  also takes the modules with touch, and neither kind needs a pin of the Pico: the capacitive ones talk I²C, on
  the bus that is already there, and the cheaper resistive ones get an SPI of their own from an I²C-SPI bridge,
  which is not fitted on the first board;
- a class AB loudspeaker amplifier (≈ 0.6 W), switched off by plugging in headphones, and a place for an internal
  electret microphone;
- an accessory port at the rear edge for an external PA: an RCA jack that keys it (contact to ground, as most
  amplifiers expect), and a terminal with I²C behind a protecting buffer and 5 V for band data. Other amplifiers
  can use the keying; the band data is our own and suits the planned 25 W module.

The first board leaves out what its first tests do not need: 80 and 40 m, the display and loudspeaker supply, the
touch, the internal microphone and a few options more. [Build options](hardware/BUILD-OPTIONS.md) says, for each
use case, which parts to fit and which solder jumper to close or open.

![Floor plan of dev board v0.1 with the nine critical spots](hardware/images/devboard-floorplan.png)

The dashed boxes are the function groups, dashed outlines parts that are not fitted. The accessory port sits at
the rear edge next to the DC input, the display header, the loudspeaker amplifier and its supply at the bottom
right, far from the receiver. The numbers mark the spots where the layout decides whether the circuit works as
simulated:

1. **Limiter:** in the hybrid it drives the PA. At 5 W less than 16 mV of the output (22 V peak) may reach its
   input, so it sits at the left edge in the frame of a shield can, 142 mm from the drain node.
2. **Class E stage and band relays:** at turn-off up to 1.5 A move from the transistors into the shunt capacitance
   within nanoseconds. That loop must be small, and so must the drain node with the four band relays: each square
   centimetre of copper adds about 20 pF, and on 10 m the network tolerates only about 10 pF of strays in all.
3. **Envelope buck:** it switches at 384 kHz with steep edges. Its 37th harmonic, 14.208 MHz, falls inside the
   20 m band, and others fall into 10 and 11 m.
4. **Current shunt:** a Kelvin connection, so that the track resistance is not measured too.
5. **Receiver:** the mixer and the I/Q amplifier work at microvolt levels; clocks and digital lines stay away.
6. **Si5351 and clocks:** the longest clock runs come to 115 mm or more, and at these edge rates they are
   transmission lines: over solid ground, without stubs, never alongside sensitive signals.
7. **Low-pass bank:** four filters in rows, 40–53 dB on the 2nd and 70–86 dB on the 3rd harmonic, but only if
   nothing couples from a filter's input past it to its output: about 1 pF in all, of which the relays take
   0.35 pF (above). The two sides of each relay stay apart, and the return of each filter runs below the ground
   plane.
8. **Power input:** the 5 V regulator dissipates up to 1.3 W and needs at least 4 cm² of copper.
9. **T/R relay and tap:** while transmitting, the receiver listens through a tap 65 dB below the antenna line for
   the self-calibration. The relay itself lets the PA output through 1.5–8 dB below the tap, depending on the band;
   that path is linear and the calibration takes it in. The copper must not add another one.

The microphone and key jacks have 1 nF capacitors right at their contacts, which short RF picked up by the cables
to ground.
[hardware/LAYOUT.md](hardware/LAYOUT.md) gives the layout rules for each spot.

## Repository layout

```
docs/            research, architecture and simulation report (English); docs/de/: German working versions
sim/polar/       polar transmitter simulation: model, validation, study, results
sim/pa/          class E stage on every band and envelope filter of the dev board, simulated with its component values
sim/filters/     band filters of the dev board: low-pass and band-pass of every band
sim/bands.py     band plan and band-dependent values, shared by sim/pa and sim/filters
firmware/        RP2350 firmware — MIT; si5351-quicktest/: the bench test of the Si5351 phase path
tools/           PC programs: quick-test runner and analysis
measurements/    reports of bench measurements
web/             GitHub Pages: the web flasher (published by .github/workflows/flasher.yml)
hardware/        KiCad 10: dev board v0.1 schematic (draft), PCB (placed) and the library lib/ — CERN-OHL-P-2.0
```

## Running the simulation

```sh
python3 -m venv .venv
.venv/bin/pip install numpy matplotlib
.venv/bin/python sim/polar/test_polarsim.py              # validation, about 1 s
.venv/bin/python sim/polar/study.py                      # all experiments, a few minutes
.venv/bin/python sim/polar/study.py --voice talk.m4a     # plus your own voice (needs ffmpeg)
.venv/bin/python sim/pa/classe.py                        # dev board: class E stage on 20 m, about 4 minutes
.venv/bin/python sim/pa/bands_pa.py                      # dev board: the stage on every band, about 20 minutes
.venv/bin/python sim/pa/thermal.py                       # dev board: heat and SWR limits, about half an hour
.venv/bin/python sim/filters/filters.py                  # dev board: band filters and coupling, a few seconds
```

Figures, `results.json` and `summary.md` are written to `sim/polar/results/`, the dev board simulations write to
their own `results/` folders. Voice recordings are not part of the repository.

## Roadmap

- [x] Research: existing projects, licences, architecture options
- [x] Architecture v1 and decision log
- [x] Polar simulation: model, validation, scenarios, real voice
- [x] Transmitter principle decided: polar with the hybrid option
- [x] Si5351 quick test: firmware, analysis and report written and tested on the PC
      ([firmware/si5351-quicktest](firmware/si5351-quicktest/)); release 0.1.0 with a
      [web flasher](https://technikweber.github.io/OpenShortWave/flash/)
- [ ] Si5351 quick test on the bench: I²C clock, update behaviour, phase accuracy
- [x] Development board v0.1, schematic draft: receiver, polar transmitter and the hybrid option on one testable
      board, with separable sections and test points (decided 3 December 2026 instead of a breadboard prototype);
      ERC clean, values are first cuts ([hardware/](hardware/))
- [x] Development board v0.1: class E stage and envelope filter simulated ([sim/pa](sim/pa/)), PCB prepared:
      stack-up, rules, placement and a [layout guide](hardware/LAYOUT.md)
- [x] Development board v0.1 for 80, 40, 20 and 10 m: a relay-switched bank instead of plug-in band modules, every
      band simulated (4 December 2026); fitted for 20 and 10 m first
- [x] Standing toroids, board 225 × 120 mm, all 3D models in the repository; coupling around the filters and the
      heat in the PA computed, firmware limits for SWR and heat, no heat sink (4 December 2026)
- [x] Development board v0.1: display header, loudspeaker amplifier, front supply option and an accessory port
      for an external PA, part numbers (5 December 2026); the display header prepared for capacitive and
      resistive touch, a table of the build options
- [ ] Development board v0.1: routing, review, first build
- [ ] Fit and tune 80 and 40 m once 20 and 10 m work
- [ ] Receiver: DSP skeleton, SSB reception, choice of codec
- [ ] Transmitter: class E PA and envelope modulator, PA measurements, self-calibration
- [ ] Boards v0.2: main board with the band bank, front panel
- [ ] Firmware: SSB, CW and digital modes over USB, self-test and calibration
- [ ] v1.0: test builders, case, battery module, 25 W PA module
- [ ] Later: AM and FM, a core module others can build on

## Prior art

- **uSDX** (PE1NNZ) — polar SSB with Si5351 phase updates at 4.8 kS/s, PWM amplitude and a class E PA, firmware under
  MIT.
- **(tr)uSDX** (DL2MAN, PE1NNZ) — the compact successor, under CC BY-ND: an inspiration, but nothing is taken over.
- **QMX / QMX+** (QRP Labs) — polar with 12 kS/s phase updates, a linear amplitude modulator and self-calibration;
  IMD3 ≈ −40 dB below PEP; closed firmware.
- **Pi Pico Rx** (Jon Dawson) — a receiver on the RP2040, MIT: a good source for receiver DSP and PIO tricks.
- **L. R. Kahn**, envelope elimination and restoration (1952) — the principle behind every polar transmitter.

## Contributing

The project is in research. Comments on the simulation and the architecture are worth more right now than code.
Open an issue. See [CONTRIBUTING.md](CONTRIBUTING.md).

## License

- Hardware (`hardware/`): [CERN-OHL-P-2.0](hardware/LICENSE)
- Firmware, simulation and tools: [MIT](LICENSE)
- Documents, figures and this README: [CC BY 4.0](docs/LICENSE)

## Disclaimer

OpenShortWave is a research project: nothing has been built or measured yet, and the numbers come from a simulation
with assumed PA data. Transmitting needs an amateur radio licence. Responsibility for lawful operation, including
the limits for spurious emissions, remains with the operator.
