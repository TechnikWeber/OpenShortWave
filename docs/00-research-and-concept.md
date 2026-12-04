# OpenShortWave – Research and architecture concept

> As of 2 December 2026 · Status: **research**; the decisions are in [01-architecture.md](01-architecture.md).
> Working title: project *OpenShortWave*, first radio e.g. *OSW-20* (20 m).
>
> **Superseded:** the copyleft licence proposal (§3) no longer applies; **permissive licences** were decided.
> Polar or linear (summary item 4, §6) was reopened and then decided on 2 December 2026 after a PC simulation of the
> polar chain: **polar, with a hybrid option** ([02-polar-simulation.md](02-polar-simulation.md)).
> The plug-in band modules (summary item 4, §6.4) were replaced on 4 December 2026 by a relay-switched bank for 80,
> 40, 20 and 10 m on the board ([01-architecture.md](01-architecture.md) §4.7).
> German working version: [de/00-recherche-und-konzept.md](de/00-recherche-und-konzept.md).

---

## 0. Summary

1. **There is no HF transceiver chip.** The amateur radio market is too small for one. The modern home-built
   transceivers (uSDX, (tr)uSDX, QMX, uSDR-pico, Pi Pico Rx) all consist of the same mass-market parts: the clock
   generator **Si5351**, an analog switch **74CBT3253** as the mixer (Tayloe detector) and a **microcontroller** for
   the signal processing. That sits exactly between "discrete" and "few parts".
2. **Software replaces parts.** Crystal filter, phasing network, BFO, product detector, AGC, speech compressor and
   almost all alignment points are done by the firmware. What remains is about 8 ICs, a handful of transistors and the
   filters.
3. **SSB without a linear PA works.** uSDX/(tr)uSDX showed that polar modulation (EER) works with a cheap switching
   PA. In 2025 QRP Labs showed with the QMX that it becomes **good** with a 32-bit controller and self-calibration:
   IMD3 ≈ −34 dBc, roughly the level of an Elecraft KX2.
4. **Recommendation:** a "polar SDR" with
   - an **RP2350** (Raspberry Pi Pico 2, availability promised until at least 2045),
   - a **Si5351A or the pin-compatible MS5351M** (two manufacturers),
   - a single-ended Tayloe receive mixer,
   - a 24-bit audio ADC,
   - a BS170 switching PA and a linear amplitude modulator.

   The band-dependent parts go onto a **plug-in band module**: 20 m first, more bands later without a new main board.
   USB audio and CAT are built in, so FT8 runs over a single cable.
5. **What would set us apart:**
   - completely open (hardware and firmware, with clear licences),
   - a modern, long-lived controller instead of the ATmega328,
   - above all **self-test and self-calibration**: the radio measures its own low-pass ("toroid wound correctly?"),
     checks its harmonics and calibrates I/Q balance and SSB predistortion by itself. No trimmers, no alignment, no
     test bench.
6. **FPGA:** technically no problem, because HF is slow for an FPGA. For this goal, though, too expensive, too complex
   and too dependent on scarce chips (the Hermes-Lite 2 stood still because of the chip shortage). Not for version 1.
7. **Cost:** below 50 € for the electronics of a 20 m radio is realistic when buying through LCSC/JLCPCB or a group
   buy. For comparison, the (tr)uSDX group buy came to ≈ 47 € per kit. Buying single parts from German distributors,
   it is more like 50–80 €.
8. **Fork?** (tr)uSDX is licensed CC BY-ND, which forbids modifications. A fork is therefore not allowed. The older
   uSDX firmware and Pi Pico Rx are **MIT** licensed. We may take over their code and algorithms with attribution.
   Proposal: our own repository, our own KiCad hardware, reuse MIT code selectively.
9. **Note:** in Germany 20 m and 40 m are open **only to class A** licensees (AFuV Annex 1).

---

## 1. Goals and constraints (as understood at the start)

| Goal | Remark |
|---|---|
| Open hardware **and** software on GitHub | licence choice see §3 |
| Easy to rebuild | few sources of error, no special tools, good documentation |
| As discrete as possible, no short-lived special chips | available for many years, with second sources |
| As few parts as possible | conflicts with "discrete", see §4.1 |
| Cheap, below 50 € | a single-band radio (20 m) if need be, multiband optional |
| SSB (voice) | further modes open |
| Winding toroids is fine | but: how do you check the winding? How do you calibrate? See §7 |
| The board first, the case later | |

---

## 2. What already exists

| Project | Principle | Bands / power | SSB transmit | Price | Openness |
|---|---|---|---|---|---|
| **uSDX** (PE1NNZ, 2019–21) | Tayloe QSD, DSP in the ATmega328P | 160–10 m, up to 5 W PEP | polar/EER: phase through the Si5351 (4.8 kS/s), amplitude by PWM, class E PA. Own figure: IMD3 −33 dBc | many Chinese clones | firmware **MIT** (according to the source header), schematic published |
| **(tr)uSDX** (DL2MAN + PE1NNZ) | like uSDX, compact, two boards | 80/60/40/30/20 m, ≈ 5 W at 13.8 V, PA efficiency ≈ 85 % | like uSDX | ≈ 47 €/kit (group buy, without case) | **CC BY-ND 4.0** (no modifications), firmware as a personalised hex file |
| **QMX / QMX+** (QRP Labs, G0UPL) | embedded SDR, 24-bit ADC PCM1804, STM32 (Cortex-M4, 168 MHz) | 80–20 m and others, or 160–6 m, 5 W | polar: MS5351M at 12 kS/s, linear amplitude modulator, self-calibration. IMD3 ≈ −40 dB below PEP (≈ −34 dBc) | commercial | **closed**, firmware encrypted |
| **uSDR-pico** (A. te Marvelde) | Si5351 → QSD/QSE, RP2040 with internal ADC, several module boards | "highly experimental" | QSE and linear PA | home-built | own wording ("free for non-commercial use, commercial with a reference"), no standard licence |
| **Pi Pico Rx** (J. Dawson) | Tayloe QSD, **LO directly from the RP2040's PIO**, internal ADC | receive 0–30 MHz | experiments only (branch `xcvr`) | very cheap | **MIT** |
| **Hermes-Lite 2** | direct sampling: FPGA + AD9866 (12-bit ADC/DAC) | 160–10 m, 5 W | linear, in the FPGA | several hundred € | open; production stalled because of the chip shortage |
| **zBitx** (HF Signals, VU2ESE) | SDR based on a Raspberry Pi (Linux) | 80–10 m, 5 W | linear | 149–199 $, v2 (2026) 269 $ | schematic, board and software under **GPL-3.0** |
| **BITX20/40, uBITX** (VU2ESE) | classic superhet with crystal filter and bidirectional stages | 20 m, 40 m or 80–10 m | analog, linear PA | the BITX40 cost 59 $ at the time | circuits openly published |
| **ADX** (WB2CBA) | ATmega328 + Si5351 + BS170 | 4 bands | **no SSB**, only FT8 and similar | very cheap | ADX UnO V1.3 "fully open source" |
| **RP2040 minimal transceiver** (Riyas, 2026) | receiver chip Si4732, Si5351 as the transmitter, RP2040 | 2 bands | **no SSB**, only FT8/WSPR/CW | home-built | "non-commercial" only |

### What we learn from it

- **Polar/EER with a switching PA is the route to SSB with the fewest parts.** The quality depends on the computing
  power and on the calibration, not on the hardware. The uSDX hardware is minimal, but with the 8-bit controller the
  signal quality stays limited: at 4.8 kS/s the modulation bandwidth is too small. The QMX uses the same principle with
  12 kS/s, a 32-bit controller and self-calibration and reaches IMD3 ≈ −34 dBc. Rule of thumb (G0UPL, M0JTS): the phase
  and amplitude paths need at least **five times** the audio bandwidth to keep IMD3 below −30 dBc.
- **Self-calibration through the own receiver is proven.** While transmitting, the QMX listens through the open T/R
  switch, measures its intermodulation and sets the timing between phase and amplitude and the phase predistortion
  automatically, separately per band and sideband.
- **The Si5351 beats PIO-generated transmit carriers.** In Dawson's transmitter experiments the path QSE + Si5351 was
  the cleanest. Polar with the Si5351 was better than with the internal NCO. QSE with a PIO-generated LO was no good.
  For **receiving**, on the other hand, a PIO LO is enough (Pi Pico Rx).
- **A Pico receiver needs very little hardware.** Pi Pico Rx consists of the Pico, an analog switch and op-amps. The
  internal ADC is enough for a simple receiver; for more dynamic range you take an audio ADC.
- **Receiver chips (Si4732) do not solve SSB transmission.** That is why the minimal transceiver of 2026 can only do
  digital modes.
- **FPGA concepts are powerful but vulnerable in the supply chain** (Hermes-Lite 2).
- **Licences are a real differentiator.** The most popular minimal radio, the (tr)uSDX, may not be modified. A truly
  open alternative is missing.

---

## 3. Licences: what may we take over?

| Source | Licence | What it means for us |
|---|---|---|
| uSDX firmware (threeme3/usdx, v1.02) | MIT | taking over allowed, keep the copyright notice |
| Pi Pico Rx | MIT | likewise; a good source for receiver DSP, PIO and user interface on the RP2xxx |
| (tr)uSDX (software, schematics, layouts) | CC BY-ND 4.0 | pass on unchanged only: **no fork**, no derived files |
| uSDR-pico | own wording, no licence file | use ideas only, copy no code |
| zBitx | GPL-3.0 | code taken over makes our firmware GPL (no problem if we chose GPL anyway) |
| QMX | proprietary | only the published method (paper); ideas are free, there is no code |

**Important:** copyright protects **files and texts** (schematic drawing, layout, source code), not the **circuit
principle**. We may draw a Tayloe mixer or a BS170 PA anew ourselves. Patents: Tayloe's patent (US 6 230 000, filed
1998) expired around 2018, and EER (Kahn) dates from 1952.

**Proposal for our project** (superseded, see the note at the top: decided are CERN-OHL-P-2.0, MIT and CC BY 4.0):

- Hardware: **CERN-OHL-S-2.0**. Strong copyleft: derivatives must stay open, selling is allowed.
- Firmware: **GPL-3.0-or-later**. MIT code from uSDX and Pi Pico Rx may be included.
- Documentation: **CC BY-SA 4.0**.
- If maximum spread matters more than staying open: CERN-OHL-P, MIT and CC BY 4.0.
- Avoid NC ("non-commercial") licences. They do not count as open source and prevent, for example, anyone from
  offering kits.

---

## 4. Basic questions

### 4.1 "Discrete" and "few parts": how does that fit together?

My reading of the wish: we avoid **special chips** that only one manufacturer makes and that make sense only in this
one niche. We gladly use **mass-market parts** instead, which sit in millions of other devices and have second sources
or successors. What used to take many special parts is done by software. The "abstraction" therefore happens in code,
not in silicon.

| Avoid | Gladly use |
|---|---|
| AD9866 (Hermes-Lite 2): being phased out, expensive | RP2350: mass-market controller, availability promised until 2045 |
| Si4732/Si4735: receive only, SSB only with a binary patch | Si5351A / MS5351M: de-facto standard with two sources |
| RF power transistors of the RD series: scarce, many counterfeits | BS170 / 2N7000: penny parts, many manufacturers |
| integrated SDR chips (AD936x, LMS7002M): only from ~70 MHz or weak on HF, expensive | 74CBT3253, 74ACT logic, standard op-amps, PCM1808 |

Result: about 8 ICs (the Pico 2 counts as one), 5–8 transistors and a good 100 passive parts. That is fewer than in
any analog SSB concept, although everything consists of standard parts.

### 4.2 FPGA: does that work with HF?

**Yes.** For an FPGA shortwave is slow: 3–30 MHz of signal against 100–400 MHz of logic clock. There are two ways:

1. **Direct sampling** (Hermes-Lite 2, OpenHPSDR, Red Pitaya): anti-alias filter → fast ADC (60–125 MS/s, 12–16 bit)
   → in the FPGA NCO, mixer and decimation → data to the PC. Transmission mirrors this through a DAC. The best in
   performance.
2. **FPGA as the logic for a zero-IF receiver:** LO generation, I²S and DSP. An RP2350 with its PIO blocks (small
   programmable state machines) does that just as well, for about 1 €.

**Why not for us:**
- **Cost:** FPGA, fast ADC/DAC, low-noise clock and usually a 4-layer board with BGA/QFN.
- **Supply chain:** production of the Hermes-Lite 2 stalled in 2021–23 on the FPGAs, and the AD9866 is regarded as
  being phased out.
- **Effort:** gateware and a toolchain come on top, and operation is usually by PC only.

Our "FPGA light" is the combination of the Tayloe mixer and the RP2350's PIO. The analog switch converts RF straight
to the audio band; after that a cheap microcontroller is enough. As a research topic for a version 2, an FPGA remains
conceivable, for example an ECP5 or Gowin with an open toolchain.

### 4.3 Are there RF chips that take work off our hands?

| Chip | Function | Verdict |
|---|---|---|
| **Si5351A** (Skyworks) / **MS5351M** (Ruimeng) | 3 clock outputs, ~8 kHz–160 MHz, I²C | ✔ de-facto standard; pin-compatible, same I²C address; QRP Labs now fits only the MS5351M |
| **74CBT3253** / FST3253 / 74CBTLV3253 | dual 4:1 analog switch, i.e. the Tayloe mixer | ✔ several manufacturers (TI, onsemi, Nexperia, Diodes …) |
| **PCM1808** (TI), PCM1804 | audio ADC, 24 bit | ✔ cheap and common; alternatively the internal ADC |
| Si4732 / Si4735 | complete AM/FM/SW receiver | ✘ cannot transmit, SSB only with a binary patch |
| AD9866 | ADC/DAC front end (Hermes-Lite 2) | ✘ supply risk, expensive |
| AD936x, LMS7002M | integrated SDR transceivers | ✘ only from ~70 MHz or on HF only with extra effort, expensive |
| SA612 / NE612 | Gilbert-cell mixer with oscillator | ○ only needed in the superhet concept |

A chip that does "everything" does not exist. The combination **Si5351 + 74CBT3253 + RP2350** does 80 % of the work,
though, for about 3 € together in quantity.

### 4.4 Availability and second sources

| Part | Manufacturer / second source | Assessment |
|---|---|---|
| RP2350 | Raspberry Pi; production "until at least January 2045" (Pico 2 board: 2040, RP2040: 2041) | very good |
| Si5351A / MS5351M | Skyworks and Ruimeng, pin-compatible | good |
| 74CBT3253 and relatives | TI, onsemi, Nexperia, Diodes | very good |
| PCM1808 | TI only; other I²S ADCs do not fit the same footprint | medium; the fallback is the internal ADC |
| BS170 / 2N7000, standard op-amps | many manufacturers | very good |
| Toroids (Micrometals/Amidon T37/T50) | few dealers, counterfeits occur | medium; check SMD inductors as an alternative |

---

## 5. Architecture variants

**A – Classic superhet (BITX principle).** Crystal ladder filter, bidirectional transistor stages, Si5351 as VFO/BFO,
the controller only for operation. Very discrete and instructive, but many parts, several transformers to wind,
crystals have to be measured, several alignment points. Digital modes only with an external sound card.

**B – SDR with QSE and a linear PA.** Same receiver as C. Transmit: the controller generates I/Q audio, a Tayloe
exciter (QSE) converts it to RF, followed by a linear chain (e.g. 2N3904 → BD139 → BS170 or IRF510). The cleanest
signal and simpler firmware, but more hardware, bias alignment, heat, transformers to wind.

**C – SDR with polar modulation and a switching PA (recommendation).** The receiver is as in B. When transmitting,
the controller splits the SSB signal into phase and amplitude:

- the phase controls the Si5351, which drives the PA;
- the amplitude sets the supply voltage of the PA.

The PA works as a switch with ≈ 85 % efficiency, needs no heat sink and no bias alignment. The difficulty lies in the
firmware.

**D – FPGA direct sampling (Hermes-Lite 2 principle).** Highest performance, see §4.2: too expensive and too risky
for us.

**E – Everything in the RP2350, without a Si5351.** LO and transmit carrier come from the PIO or HSTX. That is
minimal, but the spectral purity when transmitting is unproven (Dawson: "moderate, unverified"). Exciting as an
experiment, not as a basis.

| Criterion | A superhet | B QSE + linear PA | **C polar** | D FPGA | E RP2350 only |
|---|---|---|---|---|---|
| Part count | −− | o | **++** | o | ++ |
| Winding / alignment | −− | o | **++** | + | ++ |
| Transmit signal | + | ++ | **+** (≈ QMX) | ++ | − |
| Cost | o | o | **++** | −− | ++ |
| Supply-chain risk | + | + | **+** | −− | ++ |
| Development effort | o | + | **−** (firmware) | −− | − |
| Extensible (bands, modes) | − | ++ | **++** | ++ | + |

---

## 6. Recommendation: polar SDR on the RP2350

### 6.1 Block diagram

```
   Antenna (BNC)
        |
 +------+------------------------------+
 | Band module 20 m (plug-in)          |   7th-order low-pass + PA matching
 +------+------------------------^-----+   (later 40/30/17/15/10 m)
        | RX                     | TX
 +------+-------+        +-------+------------+
 | T/R switch-  |        | Switching PA       |<--- supply 0 … 12 V
 | ing, also    |        | 2–4 × BS170        |     = envelope from the
 | measurement  |        +-------^------------+       amplitude modulator
 | path         |                | TX carrier, phase-modulated
 +------+-------+        +-------+------------------+
        |           LO   | Si5351A / MS5351M + TCXO |
 +------+--------+<------+ CLK0/1: RX LO 0°/90°     |
 | QSD 74CBT3253 |       | CLK2:   TX carrier       |
 | + 2 × op-amp  |       +-------^------------------+
 +------+--------+               | I²C 1 MHz (phase, ~12 000 updates/s)
        | I/Q (audio)    +-------+--------------------------+
 +------+--------+  I²S  | RP2350 (Raspberry Pi Pico 2)     |---> PWM → amplitude modulator
 | ADC PCM1808   +------>| DSP, polar SSB, self-test        |<--- microphone
 | 24 bit        |       | USB: audio + CAT (FT8 on the PC) |---> audio → speaker
 +---------------+       +-------^--------------------------+
                                 | display, encoder, keys (optional)
```

### 6.2 Building blocks

| Block | Proposal | Alternative / second source | Remark |
|---|---|---|---|
| Control + DSP | **Raspberry Pi Pico 2** (RP2350: 2 × Cortex-M33 with FPU, 150 MHz, 520 KB RAM, 12 PIO state machines, USB) | RP2350 directly on the board; RP2040 only as a stopgap (no FPU) | the module is replaceable and saves design risk |
| Clock generator | **Si5351A-B-GT** or **MS5351M**, 25 MHz TCXO | a finished Si5351 module; then a crystal instead of the TCXO, so frequency calibration is needed | CLK0/1 = receive LO 0°/90° (by phase offset, down to about 4.7 MHz), CLK2 = transmit carrier |
| Receive mixer | **single-ended Tayloe QSD** with 74CBT3253 (SOIC-16) | FST3253, 74CBTLV3253 … | no input transformer, so nothing to wind. The second half of the switch stays free for a later QSE option |
| I/Q pre-amplifier | 2 × low-noise dual op-amp as an instrumentation amplifier | many types | sets the sensitivity |
| I/Q ADC | **PCM1808** (24 bit, 99 dB) over I²S by PIO | the RP2350's internal ADC (saves ≈ 1.5 €, much less dynamic range) | measure and decide in phase 1 |
| Microphone | electret → op-amp → internal ADC (oversampled, as in the QMX) | | |
| Audio output | PWM → RC filter → small class D amplifier | I²S DAC (e.g. PCM5102A) | |
| PA | **switching PA (class D/E) with 2–4 × BS170** (TO-92), driver from 74ACT gates | 2N7000; later IRF510 for more power | ≈ 5 W at 12 V, no heat sink |
| Amplitude modulator | **linear series regulator:** P-MOSFET with transistor or op-amp feedback, driven by filtered PWM or a small DAC | | as in the QMX: the linearity is created in the audio range, where it is easy to get |
| T/R switching | semiconductor switch (BS170 + diodes) | small-signal relay | defined residual coupling from transmitter to receiver = measurement path for the self-calibration |
| Band module 20 m | 7th-order low-pass (toroids T37/T50-6 or SMD inductors) and PA matching | | plug-in, also testable on its own with a NanoVNA |
| Operation | 1.3″ OLED or 2″ TFT (with waterfall), encoder, 2–3 push buttons | no controls at all: operation over USB from a PC/phone | |
| Supply | 9–15 V, reverse-polarity protection, 5 V switching regulator + 3.3 V LDO | | |

### 6.3 How SSB is created the polar way

1. The microphone signal is band-limited digitally (300–2700 Hz), compressed (optionally CESSB after W9GER) and turned
   into a complex signal I + jQ by a Hilbert transform.
2. Conversion to polar coordinates: amplitude A = √(I² + Q²), phase φ = atan2(Q, I).
3. **Phase:** each phase change per sample step becomes a short frequency offset of the Si5351 (Δf = Δφ / (2π·T)).
   The QMX writes four registers for this over I²C at 1 MHz and manages at most about 16 000 updates/s. It works at
   12 kS/s, and the synthesizer settles in about 1 µs.
4. **Amplitude:** it is interpolated to a higher rate and sets the supply voltage of the PA through the linear
   regulator.
5. **Calibration (automatic, with a dummy load):**
   - the time alignment of phase and amplitude: with wrong timing IMD3 is only ≈ −15 dBc;
   - the phase predistortion, i.e. a phase rotation of the PA that depends on the amplitude.

   The radio measures both through its own receiver.

For us this means: with two Cortex-M33 (FPU) at 150 MHz the RP2350 has at least as much computing power as the STM32
in the QMX. The limit is the I²C update rate of the Si5351, not the controller. Later we can investigate whether HSTX
or PIO make it faster (Dawson is experimenting with that).

### 6.4 A platform instead of a single radio

- **The main board does not depend on the band.** Si5351 and QSD cover 1.8–30 MHz (below ≈ 4.7 MHz with a small
  trick, e.g. a 74AC74 divider or a VCO operated differently, still to decide).
- **The band module** carries the low-pass and the PA matching. 20 m comes first. More bands mean only another small
  module, later perhaps a filter bank with relays for multiband operation.
- **The QSE option** (second half of the 74CBT3253 brought out to solder pads) keeps a linear variant open in case
  polar is not good enough.
- **The controls are detachable.** The base board works on its own over USB. A front panel with display, encoder and
  speaker is optional.

### 6.5 What would be new compared with (tr)uSDX and QMX?

| | (tr)uSDX | QMX | **OpenShortWave** |
|---|---|---|---|
| Hardware open and modifiable | no (ND) | no | **yes** |
| Firmware open | old uSDX version (MIT) | no | **yes** |
| Controller | ATmega328P, 8 bit | STM32, 32 bit | **RP2350, 32 bit, available until 2045** |
| SSB quality | limited | good | goal: QMX level |
| Self-test / self-calibration | basic diagnostics | SSB calibration | **central feature, including filter and harmonics checks** |
| Bands | fixed assembly | fixed set | **plug-in band modules** |
| USB audio + CAT | CAT, audio limited | yes | **yes** |

### 6.6 Assembly variants

| Variant | Advantages | Disadvantages |
|---|---|---|
| **Modules on pin headers** (Pico 2, Si5351 breakout, ADC module), the rest through-hole or SOIC | solderable even for beginners | modules vary in quality, crystal instead of TCXO, larger board |
| **Hand-soldered SMD** (SOIC, 0805/1206) | compact, one design | MSOP-10 (Si5351) and TSSOP (PCM1808) need practice |
| **SMD pre-assembled at JLCPCB**; only toroids, jacks and controls soldered by hand | fewest sources of error, cheap from ≈ 5 boards | "less home-building" |

Proposal: design for JLC assembly, but with hand-solderable packages (0805, SOIC), so that both ways work.

---

## 7. Toroids, testing and calibration

### 7.1 Less winding

- **Single-ended QSD:** the trifilar input transformer disappears, the dreaded T1 of the QCX.
- **Receive filters with SMD inductors:** without power their Q is easily enough.
- **Power low-pass with 3 inductors**, two options:
  - toroid T37-6/T50-6 (Q > 150),
  - SMD wire-wound inductors (Q ≈ 40–60). By estimate that gives ≈ 0.5 dB of loss at 7th order. Whether the heating
    at 5 W is acceptable, we find out by experiment.
- **No trimmers:** fixed C0G capacitors with 2–5 % tolerance. The circuit has to tolerate these tolerances without
  alignment.

### 7.2 Self-test: the radio checks itself

All it takes is a 50 Ω dummy load. The plan is as follows; phase 2 has to show that it is feasible:

| Test | Procedure | What it finds |
|---|---|---|
| **Power-on diagnostics** | check voltages, I²C devices, ADC offsets and LO (as in the uSDX) | solder faults, wrong or missing ICs |
| **Filter sweep** | PA at ≈ 1 V supply, sweep the transmit carrier from 5 to 50 MHz; the receiver measures through the measurement path | pass band of the low-pass and the matching network, compared with the nominal curve. Example message: "cut-off frequency 1.2 MHz too low, L2 probably has one turn too many" |
| **Harmonics check** | at full power set the receive LO to 2f or 3f | level of H2/H3 relative to the carrier (goal ≥ 50 dB) |
| **PA current** | shunt in the PA supply | efficiency, mismatch, defective FETs |
| **Polar calibration** | transmit a two-tone, measure the intermodulation, set timing and predistortion | part spread of the PA |
| **I/Q balance (receive)** | test tone from CLK2, measure the image frequency, store the corrections | tolerances of op-amps and capacitors |

The physics behind it: a Tayloe mixer converts only signals at multiples of its LO frequency to baseband. With the LO
at 28 MHz, the 14 MHz carrier does not disturb the measurement of the 2nd harmonic. It does not land in baseband and
does not overload the ADC.

### 7.3 Calibrations at a glance

| Quantity | Without measures | Our solution |
|---|---|---|
| Frequency | crystal with ±10–30 ppm, i.e. up to ±400 Hz on 20 m | **TCXO** (±0.5–2.5 ppm, ≤ 35 Hz): no calibration needed. Optional alignment to RWM 14 996 kHz or CHU 14 670 kHz |
| Image rejection, receive | typically 25–35 dB uncalibrated | automatic with a test tone, goal 50–60 dB |
| Polar timing and predistortion | IMD3 up to −15 dBc with wrong timing | automatic through the measurement path (as in the QMX) |
| S-meter / power | | against a known reference (level, shunt), ±2 dB is enough |
| Filters (winding errors) | | self-test sweep, see 7.2 |

### 7.4 If test equipment after all, then this

- **NanoVNA** (≈ 50–80 €): measures the low-pass and band module directly (S21/S11). For that the band module gets
  test pads or SMA footprints.
- **LC meter** (e.g. LC100-A, ≈ 15 €): checks the inductance of each toroid before soldering it in.
- **tinySA** (≈ 60–130 €): spectrum and harmonics. Useful for development, not needed by builders thanks to the
  self-test.

---

## 8. Cost (rough estimate, electronics of a 20 m radio without case, microphone and speaker)

| Item | LCSC / JLC / AliExpress | Single purchase in Germany |
|---|---|---|
| Raspberry Pi Pico 2 | 5 € | 5–6 € |
| Si5351A/MS5351M + TCXO | 1–2 € | 3–5 € |
| 74CBT3253, 2 × op-amp, PCM1808 | 2–4 € | 6–10 € |
| PA (3 × BS170, 74ACT08) + amplitude modulator | 1–2 € | 3–5 € |
| T/R switching, protection | 0.5–1 € | 2–3 € |
| Band module 20 m (3 toroids or SMD inductors, C0G capacitors) | 2–4 € | 5–8 € |
| Voltage regulators, reverse-polarity protection | 1 € | 2–4 € |
| Display 1.3″ OLED, encoder, push buttons | 4–5 € | 8–12 € |
| Audio amplifier, jacks, BNC, DC jack | 3–4 € | 6–10 € |
| Small passive parts (≈ 120 pieces) | 2–3 € | 6–12 € |
| Circuit boards (share incl. shipping) | 3–6 € | 3–6 € |
| **Total** | **≈ 25–40 €** | **≈ 50–80 €** |

With a group buy or JLC assembly the 50 € are well within reach. For comparison, the (tr)uSDX group buy with 50 sets
came to ≈ 47 € per kit, for five bands and without a case.

---

## 9. Legal

- **Bands by licence class (AFuV Annex 1, 2024 version):**
  - 20 m (14.000–14.350 MHz) and 40 m (7.0–7.2 MHz) **class A** only (750 W PEP).
  - Class E on HF: 160 m, 80 m (100 W PEP), 15 m and 10 m (100 W PEP).
  - Class N: 10 m only (10 W ERP), 2 m and 70 cm.

  For class E licensees a 15 m or 80 m band module would be interesting.
- **Spurious emissions:** the AFuV requires in § 16 (4): *"Unwanted amateur radio emissions are to be limited to the
  lowest possible level."* The BNetzA publishes the concrete limits in its official gazette; we still have to look
  them up. For orientation: the FCC requires at least 43 dB of suppression below 30 MHz, and the (tr)uSDX states
  "better than −43 dB". **Our goal: ≥ 50 dB.**
- **CE and the Radio Equipment Directive (RED):** kits for radio amateurs are not "made available on the market" under
  Annex I of the RED, so home-building and kits are uncritical. Selling assembled radios would be a different matter.
- **Project name:** avoid trademarks, so no "Pico" (Raspberry Pi) and no "SDX" in the name.

---

## 10. Project structure and tools

```
OpenShortWaveProject/
├── hardware/
│   ├── mainboard/        KiCad project of the main board
│   ├── bandmodule-20m/   KiCad project of the band module
│   └── lib/              shared symbols and footprints
├── firmware/             C/C++ with the Raspberry Pi Pico SDK and TinyUSB
├── docs/                 concept, assembly guide, test and calibration
├── sim/                  filter and circuit simulation (ngspice/Qucs-S, Python)
├── tools/                PC helper programs (filter calculator, measurement evaluation)
└── LICENSE…              separate for hardware, firmware and documentation
```

- **KiCad 9** (open source), plus KiBot in GitHub Actions: ERC/DRC, Gerbers, bill of materials and placement file
  automatically with every release.
- **Pico SDK** (C/C++), **TinyUSB** for USB audio and CAT, CI build of the firmware.
- **Python/scipy and Qucs-S** for filter design and tolerance analysis (Monte Carlo: does the low-pass hold with 5 %
  parts?).

The repository now uses KiCad 10; the layout of `hardware/` is described in [hardware/README.md](../hardware/README.md).

---

## 11. Roadmap

| Phase | Content | Result |
|---|---|---|
| **0** | Pin down the requirements (now) | list of decisions |
| **1** | Receiver prototype: Pico 2, Si5351 module, 74CBT3253 and op-amps on perfboard or a small board | reception on 20 m, internal ADC compared with PCM1808, DSP skeleton |
| **2** | Transmitter experiments: BS170 PA, amplitude modulator, phase modulation through the Si5351 | two-tone measurement, calibration algorithms, feasibility of the self-test |
| **3** | First board v0.1 (main board + band module 20 m), ordered from JLCPCB | a working radio |
| **4** | Firmware: self-test, USB audio/CAT, operation; assembly guide | release candidate |
| **5** | Test builders, v1.0, more band modules, case (3D print) | version 1.0 |

The updated roadmap is in [01-architecture.md](01-architecture.md) §12.

---

## 12. Risks

| Risk | Countermeasure |
|---|---|
| Polar SSB firmware is demanding: for the QMX it cost even G0UPL nine months | published approach (G0UPL paper, M0JTS), MIT code from uSDX, measure early; QSE option as the fallback |
| The I²C update rate of the Si5351 limits the phase bandwidth | 12 kS/s are enough for ≈ −34 dBc; HSTX/PIO as a research topic |
| BS170s die at bad SWR | PA current measurement, limiting, protection diodes; SWR measurement (tandem match with two small toroids, or an alternative) still to decide |
| The internal ADC has too little dynamic range | plan for the PCM1808; decide after measurement in phase 1 |
| The measurement path is too inaccurate for the self-test | resistive coupling with a flat frequency response, calibration against the Si5351 level; a NanoVNA guide in an emergency |
| Toroids hard to get or counterfeit | test SMD inductors as an alternative, the self-test detects deviations |

---

## 13. Open questions

All of them were answered on 2 December 2026; the answers are in [01-architecture.md](01-architecture.md) §1.

1. **Licence class:** do you have class A? Otherwise 15 m or 80 m would be the first band module.
2. **Modes:** SSB only, or also CW and FT8/digital modes over USB? The latter costs almost nothing extra in this
   concept.
3. **Operation:** standalone with display, encoder and speaker, only over USB from a PC/phone, or both?
4. **Assembly:** modules on pin headers, hand-soldered SMD or pre-assembled SMD (see 6.6)?
5. **Power:** are ≈ 5 W enough (QRP, BS170), or should it be 10 W and more (different PA, heat sink)?
6. **Audience and licence model:** for you and a few people, or a community project with kits? Copyleft or
   permissive?
7. **Test equipment:** what is available for the development (oscilloscope, NanoVNA, tinySA or spectrum analyser,
   dummy load, lab power supply)?
8. **Architecture:** is polar (few parts, efficient, demanding firmware) fine, or is the cleanest signal (QSE + linear
   PA, more hardware) more important to you?

---

## 14. Sources

- uSDX (firmware, data, MIT licence in the source): https://github.com/threeme3/usdx
- (tr)uSDX, licence CC BY-ND 4.0, group buy, data: https://dl2man.de/ · https://dl2man.de/1-trusdx-group-buy/ · https://dl2man.de/3b-trusdx-firmware/
- Hans Summers G0UPL, "Bringing SSB to QMX" (FDIM 2025): https://qrp-labs.com/images/qmx/fdim/G0UPL.pdf · https://qrp-labs.com/qmx/fdim2025.html
- QMX SSB beta page (measurements, calibration): https://qrp-labs.com/qmxp/ssbbeta.html
- Dave M0JTS on polar modulation: https://daveshacks.blogspot.com/2025/02
- MS5351M as a replacement for the Si5351A (QRP Labs): https://www.qrp-labs.com/synth/ms5351m.html
- Pi Pico Rx (MIT): https://github.com/dawsonjon/PicoRX · transmitter experiments: https://101-things.readthedocs.io/en/latest/transmitter_experiments.html
- uSDR-pico: https://github.com/ArjanteMarvelde/uSDR-pico
- Hermes-Lite 2, supply problems: https://groups.google.com/g/hermes-lite/c/F4k6NsQ-eZ0/m/p-a1aprCAwAJ
- zBitx (GPL-3.0, prices): https://www.hfsignals.com/index.php/zbitx/ · https://www.amateurradio.com/zbitx-from-hf-signals/
- RP2040 minimal transceiver (Hackaday, 09/2026): https://hackaday.com/2026/09/03/a-thoroughly-modern-minimalist-transceiver/
- ADX (WB2CBA): https://github.com/WB2CBA/ADX-UnO-V1.3
- RP2350 product brief (availability until at least 01/2045): https://datasheets.raspberrypi.com/rp2350/rp2350-product-brief.pdf
- Raspberry Pi longevity (RP2040: 2041, Pico 2: 2040): https://pip-assets.raspberrypi.com/categories/1258-marketing-material/documents/RP-008008-MM-2-250304%20Raspberry%20Pi%20Longevity%20Marketing%20Doc.pdf
- AFuV Annex 1: https://www.gesetze-im-internet.de/afuv_2005/anlage_1.html · AFuV § 16: https://www.gesetze-im-internet.de/afuv_2005/__16.html
- Expiry of the Tayloe patent (discussion): https://www.eevblog.com/forum/rf-microwave/patent-expiration-tayloe-mixer-quadrature-sampling-detector/
