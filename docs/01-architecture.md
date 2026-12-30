# OpenShortWave – Architecture

> Builds on [00-research-and-concept.md](00-research-and-concept.md) and changes its recommendation in one point: the
> licences are **permissive**. The transmitter is **polar**, chosen by the simulation in
> [02-polar-simulation.md](02-polar-simulation.md).
>
> **There are two boards, one with 5 W and one with 25 W,** and this document describes what they share and why it is
> so. Where they differ, the text names the board. Both are at v0.4 since 29 December 2026; v0.2 was the 5 W board
> before that. Parts, numbers and layout of each board are in its own documents
> ([the two boards compared](../hardware/README.md#the-two-boards)).
>
> Sections 2 and 4 describe the blocks, section 1 the decisions with their dates; section 3 is the comparison from
> before the simulation. What changed when is listed in section 14.

---

## 1. Decisions

| Topic | Decision | Reason / remark |
|---|---|---|
| Bands | **80, 40, 20 and 10 m** on one board (4 December 2026), all four fitted since OSW v0.2 (10 December 2026); the first build of the 25 W board transmits on 20 m and 11+10 m, the stages of 80 and 40 m follow (21 December 2026) | a fixed bank with a class E stage and network, a low-pass and a band-pass per band, switched by relays: no connectors in the RF path and fewer sources of error than plug-in band modules. 11 m receive; transmitting there is locked and opened only for tests into a dummy load (§4.7) |
| Modes v1 | **SSB** required; **CW** and **FT8/digital modes over USB** if they cost no extra effort | all of it firmware |
| AM / FM | later (roadmap); the hardware is designed for them from the start | §7 |
| Transmitter principle | **Polar** (2 December 2026): switching PA with an envelope converter. The Si5351 supplies the carrier. The hybrid parts (QSE, limiter, selector) were an assembly option on v0.1; OSW v0.2 leaves them out (10 December 2026) | less hardware, less winding, quality from software ([02](02-polar-simulation.md) §5); no heat sink at 5 W, one for the four stages at 25 W. Should the Si5351 not carry the phase on the bench, the tag `devboard-v0.1` keeps the hybrid |
| Operation | **standalone** (display, encoder, speaker, microphone) **and over USB** (audio + CAT) | |
| Assembly | the small standard parts and the band relays placed by the board house (JLCPCB), 201 parts of the 25 W board and 190 of the 5 W board; the ICs, the capacitors of the RF path, through-hole parts and coils by hand (28 December 2026) | winding coils is fine; the chip-scale EPC2052 and LMG1020 of the 25 W board need reflow |
| Power | **5 or 25 W, a board for each** (27 December 2026: both stay and are kept up). 25 W in the radio since 21 December 2026: one class E stage per band, an EPC2052 GaN transistor with an LMG1020, under one heat sink. 5 W: one stage of three BS170 for all bands, no heat sink. The separate PA for 25 W (6 December 2026) is gone; 100 W set aside | §4.5, §5.1. A classic version with a linear transmitter stays an idea in case the GaN stages fail on the bench |
| Antenna tuner | an **automatic tuner** as a module under the radio (concept, 8 December 2026): L network in binary steps with bistable relays for 25 W, tuned by the radio, supplied from the accessory port | §5.2 |
| Supply | 9–16 V; the goal is battery operation, recommended 4S LiFePO4 (6 December 2026); the full 25 W need 12.5 V at the input, a power supply of 13.8 V and 5 A; no transmission below 10.5 V or above 16 V | §4.10, §6 |
| Licences | permissive: **CERN-OHL-P-2.0** (hardware), **MIT** (firmware), **CC BY 4.0** (documentation) | MIT code from uSDX and Pi Pico Rx stays usable; **no GPL code** is taken over |
| Audience | radio amateurs worldwide | |
| Documentation language | everything in the repository in **English** (README, documents, code, figures); German only in the [blog post](https://technikweber.github.io/2026/openshortwave-erst-gerechnet-dann-gebaut/) | 2 December 2026. The German working versions in `docs/de/`, translated on 3 December 2026, were removed on 15 December 2026 |
| Repository | **OpenShortWave**, [github.com/TechnikWeber/OpenShortWave](https://github.com/TechnikWeber/OpenShortWave) | 2 December 2026 |
| Next bands, display, battery, form factor | proposals from §13 accepted: 40 m and 10 m as the next bands (since 4 December 2026: 80, 40, 20 and 10 m on the board), TFT, battery as a later module (main board battery-ready), form factor as in §8 | accepted as a whole on 2 December 2026 |
| Band switching | **relays** (G6K-2), one each for the class E network (at 25 W at its output, on the 50 Ω side), the low-pass and the band-pass of a band; no solder-bridge pads for single-band builds (4 December 2026) | one relay per low-pass is enough: ≈ 0.09 pF from contact to contact, the four low-pass relays together ≈ 0.35 pF of the ≈ 1 pF the filters tolerate (§4.7) |
| PA cooling and protection | 25 W: **one heat sink** on the four dies (21 December 2026). The firmware estimates the junction from U803 and the loss and holds it at 125 °C; a trip sets the converter to D = 0; the drive stops only below 0.5 V of V_ENV, and U804 keeps it running through a reset (22 December 2026) | up to SWR 3 the drain stays at 89 V or below, of the rated 100 V: heat sets the limit (§4.5, §4.6). 5 W: no heat sink, the drain peak of the three BS170 ≤ 54 V and the stage loss ≤ 1.5 W (4 December 2026), the same order of drive and supply, U804 since 28 December 2026 |
| Toroids and layout | **standing toroids**, both winding ends on pads under the core (4 December 2026); at 25 W T68 in the low-pass bank and the series inductors of the networks on T106 lying flat; the 25 W board 280 × 150 mm (275 until 28 December 2026), the 5 W board 225 × 120 mm | the bank fits behind the stages; the drain node of each stage stays small: on 11+10 m the output capacitance of the transistor is the whole shunt capacitance |
| Front panel | **no front panel board** (5 December 2026): a plate above the main board, the top of the case, has the window for the display; the encoder and the buttons reach through it. On the main board: a 14-pin socket for SPI TFTs, a class AB loudspeaker amplifier and the place of an internal electret (neither fitted in the first build, 28 December 2026). Since v0.2 (10 December 2026) a 4″ module (ST7796S, 480 × 320) with resistive touch through an I²C-SPI bridge, since 11 December 2026 on 17 mm standoffs and an elevated socket: its glass lies above the toroids, the plate is flat | one board and one ribbon cable less; a class D amplifier would switch next to the receiver (§4.8) |
| Accessory port | **2 × 5 box header for a ribbon cable: I²C behind a TCA4307, +5 V and TR, every signal between two ground wires**, on the bottom of both boards, behind the controls on the 25 W board and at the front right on the 5 W board, and not fitted in the first build (14 December 2026, on the bottom since 28 December; before, an RCA jack for keying and a 4-pin terminal at the rear edge) | one cable to the antenna tuner or an external PA, the RF on its own BNC cable; the band data over I²C is our own (§4.11, §5) |
| Part numbers | **standard parts first, Würth where it counts** (28 December 2026): Yageo, Samsung, Murata, TDK and KEMET for resistors and capacitors, the makers' own parts elsewhere; Würth Elektronik first for the antenna and DC jacks, terminals, encoder, heat sink spacers, film capacitors and the inductors the boards have its footprints for. A second source next to it, the LCSC number of what JLCPCB places. Before (5 December 2026): Würth first wherever they make the part, everything else in resistors and capacitors generic | an estimated 60 to 70 € less for each board, about 40 of it the relays from LCSC; in stock everywhere, and the parts list goes to JLCPCB as it is |
| TCXO | **X301, 3.2 × 2.5 mm: CTS 525L25010ITR**, second source Würth 830410011101 (IQD IQXT-604) (10 December 2026, in this order since 28 December); v0.1 had the 2.0 × 1.6 mm IQXT-602 and the 3.2 × 2.5 mm footprint as an option | Würth's TCXOs come from IQD and have the same data in 2.0 × 1.6, 2.5 × 2.0 and 3.2 × 2.5 mm ([datasheets](../hardware/datasheets/)); IQD gives maximum values only. 3.2 × 2.5 mm is the more common size, with more second sources |
| Prototype | **Development board v0.1** instead of a breadboard prototype and a transmitter test board: receiver, polar transmitter and hybrid option on one testable board with break points and test points; before that, one evening of **Si5351 quick test**. Since 10 December 2026 the board is **OSW v0.2**, the product board: every part fitted, no hybrid path; since 21 December 2026 there is **OSW v0.3 at 25 W** as well, ordered first | 3 and 10 December 2026; quick test: [firmware/si5351-quicktest](../firmware/si5351-quicktest/) |
| Audio | **the codec DAC** drives the headphones and the loudspeaker (10 December 2026), instead of PWM from GP20 | the DAC is free once the hybrid is gone; GP4 clocks the front buck (§4.8) |
| Front supply | **synchronous buck LM63610-Q1** for +5VF, clocked by the Pico at 150 MHz ÷ 70 = 2.1429 MHz (10 December 2026); the linear L78M05 stays as an unfitted fallback | its harmonics fall between the bands; the loudspeaker and the backlight neither load the 5 V of the radio nor heat it (§4.10) |

---

## 2. Overall architecture

```
RECEIVE
  Antenna → coupler → low-pass ──→ T/R relay → band-pass ──→ QSD ─────────→ 2 × op-amp ──→ codec ADC ──→ RP2350
                      (band bank)  (K901)      (band bank)   (74CBT3253C)    (I and Q)      (PCM3060)     (Pico 2)
                                                                ↑ Si5351 CLK0 (4·f) → 74LVC74A ÷4 (0/90/180/270°)

TRANSMIT, POLAR
  RP2350 ── phase over I²C (PIO, ≈ 1 MHz, 16 kS/s) ──→ Si5351 CLK2 (f) → 74AHCT08 gate → LMG1020 → EPC2052 of the band
         ── PWM 384 kHz → UCC27282 → half bridge → LC filter ──→ V_ENV, the supply of the stages
  stage of the band → its class E network → its relay → T/R relay → low-pass → coupler → antenna

TRANSMIT, HYBRID (v0.1 only, as an assembly option)
  codec DAC (I, Q) → QSE (74CBT3253C, Si5351 CLK1 = 4·f) → limiter TLV3501 → selector U801 → the same PA

AROUND IT
  Tap R908–R911  while transmitting the receiver measures the own transmitter: the self-calibration (§9)
  RP2350         USB (audio, CAT, firmware update) · display socket, encoder, buttons, loudspeaker, microphone
                 accessory port (tuner, external PA) · PA current, input voltage, temperature, V_ENV (ADS1115)
  Front supply   LM63610 buck, clocked by the Pico between the bands → +5VF, +3V3F (loudspeaker, display)
  Supply         9–16 V: power supply, battery or USB-C PD power bank
```

The drawing shows the transmitter of the 25 W board. The 5 W board has one class E stage of three BS170 for all bands,
driven by a 74ACT244, with the relays between its drain and the networks; everything else is the same. Before the
simulation the transmitter was linear: codec DAC, QSE, pre-amp, driver and a class AB PA with
2 × IRF510. Section 3 compares the two, and
[02-polar-simulation.md](02-polar-simulation.md) explains why polar won.

---

## 3. Polar and linear compared (before the simulation)

> The simulation in [02-polar-simulation.md](02-polar-simulation.md) has made some points of this table more precise:
> it quantifies each error source of the polar transmitter, and with self-calibration polar reaches −43 to −51 dBc
> IMD3 on paper. Transmitting speech, polar needs only about a fifth of the current by a rough estimate.

| | Polar | Linear |
|---|---|---|
| Extra hardware | amplitude modulator | QSE (second 74CBT3253), I/Q DAC, pre-amp, driver, linear PA (≈ 20 more parts, 2–3 transformers) |
| PA efficiency | ≈ 85 % | ≈ 50 % → small heat sink |
| Calibration | fast phase updates of the Si5351, delay alignment, predistortion | bias current (regulated automatically, no trimmer), I/Q balance (automatic) |
| Failure modes | hard to see through (timing, AM-PM) | classic and measurable, understood by many hams |
| Modes | each needs its own tricks | SSB, CW, AM, FM and digital all run through the same I/Q path |
| 25 W | separate, elaborate envelope stage | just another linear stage |
| Bands | PA tuned per band | PA broadband, only the filters depend on the band |

Extra cost compared with polar using the Si5351: about 4–6 € and a small heat sink (broken down per variant in
[02-polar-simulation.md](02-polar-simulation.md) §5).

---

## 4. Building blocks

### 4.1 Synthesizer
- **Si5351A-B-GTR** (MSOP-10, 3 outputs), **25 MHz TCXO** (X301). Order exactly this part, from an authorised
  distributor: the Si5351A-B-GT in tubes is discontinued, other suffixes are QFN or come programmed. The MS5351M
  clone has the same pins and only stands in if no Si5351 can be had (7 December 2026).
- **CLK0 = 4·f_RX** → 74LVC74A (Johnson counter, ÷4) → control lines of the QSD. The logic makes the phases
  0/90/180/270° exact.
- **CLK1** is not used since v0.2; on v0.1 it clocked the QSE of the hybrid option (4·f_TX through a second
  74LVC74A).
- **CLK2 = f_TX:** the carrier of the polar transmitter. The RP2350 writes its phase over I²C 16 000 times a second
  ([02-polar-simulation.md](02-polar-simulation.md) §4); a branch through 470 Ω (CLK_MON) lets the Pico count it.
- Advantages:
  - Receive and transmit LO are **separate**. That allows split operation, CW offset and calibration with a
    frequency offset.
  - It works on all bands from 160 to 10 m (4·1.8 = 7.2 MHz to 4·29.7 = 118.8 MHz) without VCO tricks.
- The divider is a 74LVC74A, rated for 150 MHz at 3.3 V from −40 to 85 °C (TI datasheet): the 118.8 MHz for 10 m
  are within its rating.
- **Frequency plan** (review of 6 December 2026): the MultiSynth dividers of the Si5351 work fractionally only up
  to 112.5 MHz (divider ≥ 8 at a PLL of at most 900 MHz); above that only the even integer dividers 4 and 6 are
  allowed. The receive LO for 10 m (4 × 28.125–29.7 MHz = 112.5–118.8 MHz) therefore runs with MultiSynth 6 at a
  PLL of 675–712.8 MHz, and the tuning moves the PLL, through its fractional feedback divider (steps of ≈ 1 Hz on
  10 m). The firmware does this on every band: an even integer MultiSynth for CLK0, which also gives the lowest
  jitter, and the tuning on PLL A. CLK2 runs from PLL B. Tuning the receiver then never
  moves the transmitter, and the phase updates of the transmitter never move the receiver, which the
  self-calibration needs as well. A band change sets a new MultiSynth and resets the PLL; the receiver is muted for
  that moment. Nothing changes on the board.
- **Both PLLs always get a valid divider**, also while only one is in use (20 December 2026): an unlocked PLL B makes
  the status bit SYS_INIT pulse every ≈ 10 ms ([measured](../measurements/sys-init-20261220/report.md)). With both
  locked, register 1 of the Si5351, which latches the status bits, shows every real loss of lock.

### 4.2 Receiver
- Band-pass of the band (relay bank, §4.7) → single-ended Tayloe QSD (74CBT3253C) → two low-noise op-amps as
  differential amplifiers for I and Q → codec ADC.
- No transformer at the QSD input, so nothing to wind.
- The switch is the SN74CBT3253C (7 December 2026), TI's pin-for-pin replacement for the discontinued SN74CBT3253.
  Its common port has 14 instead of 10 pF: with the band-pass of 10 m that costs 0.02 dB at 29.7 MHz, and nothing
  on the lower bands (sim/filters model, detector as 50 Ω).
- Baseband at least ±20 kHz wide, so that FM and the spectrum display have room later.

### 4.3 Codec, and what "is the Pico's ADC good enough?" meant
The receiver converts RF down to the audio band. Then the two audio signals I and Q have to be digitised. The
RP2350 has a **built-in ADC** for that (12 bit, 500 000 samples/s), used for example by Pi Pico Rx. It costs nothing,
but delivers only ≈ 9 effective bits, roughly 75 dB of dynamic range in an SSB channel. With a strong station next
to a weak one, the ADC either overloads or the weak signal drowns in noise. An external **24-bit audio converter**
reaches ≈ 95–100 dB and costs 2–4 €.

**With the linear transmitter the question is settled:** we need a **DAC** anyway, to generate I and Q for the QSE
when transmitting. So we take a **codec with ADC and DAC** (this held for the hybrid option of the polar
transmitter as well, whose QSE also needed the DAC; since v0.2 the DAC drives the audio). The Pico's built-in ADC
then measures microphone, voltage, current, SWR and temperature.

Note: the Pico 2 brings out only **three** ADC inputs. Proposal: microphone, SWR forward and SWR reflected directly;
the slow readings (voltage, current, temperature) through an analog multiplexer. Alternatively the microphone
through a codec with a microphone input.

| Codec candidate | What | Package | Remark |
|---|---|---|---|
| PCM1808 + PCM5102A (TI) | ADC 24 bit (≈ 99 dB) + DAC 32 bit (≈ 112 dB) | 2 × TSSOP-20 | two chips, very common, cheap |
| PCM3060 (TI) | ADC and DAC, 24 bit | TSSOP-28 | one chip, simple, no microphone amplifier |
| TLV320AIC3204 (TI) | ADC and DAC, flexible signal routing, microphone amplifier | QFN-32 | frugal (good for the battery), many features |
| WM8731 (Cirrus) | ADC and DAC, microphone and line input | SSOP-28 | on the market for a very long time, easy to drive |

Criteria: dynamic range, 96 kS/s (a DAC with 192 kS/s for a hybrid transmitter, see 02 §4.6), availability, power
consumption, price. **On the board: the PCM3060**, ADC and DAC in one chip on I²C; the microphone,
forward and reflected power go to the three ADC inputs of the Pico, the slow readings to an ADS1115.

**Codec clock** (review of 6 December 2026): the system clock SCKI of the PCM3060 comes from GPIO21, a clock
output of the RP2350. At 150 MHz it can make 256 × 96 kHz = 24.576 MHz only with a fractional divider (150/24.576 =
6.10), whose period alternates between two values: jitter in the ADC. The PLL of the RP2350 cannot reach a
48 kHz-family frequency such as 147.456 MHz from its 12 MHz crystal. The options:

| | System clock | SCKI | Sample rate | Consequence |
|---|---|---|---|---|
| A | 150 MHz | ÷ 7 = 21.43 MHz | 83.7 kS/s | nothing else changes |
| B | 144 MHz (12 MHz × 120 / 10) | ÷ 6 = 24.0 MHz | 93.75 kS/s | envelope PWM ≈ 188 steps at ≈ 383 kHz instead of 195 at 384 kHz; its 37th harmonic moves from 14.208 to ≈ 14.17 MHz; check the envelope simulation again |
| C | 150 MHz | ÷ 6 = 25.0 MHz | 97.66 kS/s | 1.7 % above the 96 kHz the ADC is specified for |
| B′ | 150 MHz | USB PLL 48 MHz ÷ 2 = 24.0 MHz | 93.75 kS/s | nothing else changes; the PCM3060 as I²S master, or the PIO makes BCK as 150 MHz ÷ 25 |

Decided on 6 December 2026: **B′** (first B, the same evening B′). An integer 24 MHz within the datasheet,
93.75 kS/s at 256 fs, from the USB PLL, which runs at 48 MHz anyway. The PCM3060 needs SCKI, BCK and LRCK from one
frequency source, but no phase relation between them (datasheet, "Synchronization with digital audio system"), and
both PLLs of the RP2350 run from its 12 MHz crystal. The system clock stays at 150 MHz and the envelope PWM at 195
steps. The ADC of the PCM3060 is the I²S master and drives BCK (64 fs = 6 MHz) and LRCK, the DAC runs as slave on the
same lines, as in the codec's own hardware mode; the Pico only reads them. The price: the codec's frames and the
envelope PWM come from two PLLs, equal in frequency but in a phase that is new after every start. The hybrid needed
that phase (10 µs between envelope and phase already give IMD at −60 dBc, 02 §4.2); in the polar transmitter
envelope and phase both come from the system clock, and the DAC carries only the audio. The USB PLL must run
whenever the codec does.

### 4.4 Transmitter (exciter)
- **Polar** ([02-polar-simulation.md](02-polar-simulation.md) §5): Si5351 CLK2 makes the carrier and
  carries the phase; the RP2350 updates it over I²C 16 000 times a second, timed by the PIO, with updates centred
  on the nulls of the envelope and a projection (02 §4). The envelope comes from a centre-aligned PWM at 384 kHz
  (≈ 195 steps at 150 MHz) → UCC27282 → half bridge of two N-channel PSMN7R5-30YLD → 4th-order LC filter with film
  capacitors (22 µH, 1.5 µF, 15 µH, 330 nF) → V_ENV, the supply of the stages, for up to 3 A. The filter falls by
  3 dB at 42.5 kHz and by 80–83 dB at 384 kHz and stays within −1.7 and +0.1 dB up to 20 kHz; its group delay of
  10–12 µs is compensated by delaying the phase path
  ([sim/pa](../sim/pa/README.md#envelope-converter-and-supply-at-25-w)). The 5 W board has the same half bridge with two
  IRLML0030 in SOT-23 since 28 December 2026 (v0.2: a TC4428 with a pair of SOT-23 transistors) and a filter of its
  own for ≈ 1 A.
- **Hybrid, on v0.1 only:** codec DAC (I, Q) → op-amp buffers → QSE (its own 74CBT3253C at CLK1) → limiter
  TLV3501 → selector U801 → the same PA, with V_ENV as in polar. The limiter input needs ≥ 63 dB of isolation from
  the PA at 5 W (02 §4.10). OSW v0.2 leaves it out (10 December 2026); the tag `devboard-v0.1` keeps it, should the
  Si5351 not carry the phase well enough.
- The self-calibration measures AM-AM, AM-PM, drive feedthrough and the delay between envelope and phase through
  the receiver (§9), and the firmware predistorts.

### 4.5 PA
- **25 W board, one class E stage per band** (21 December 2026): an EPC2052 (EPC, GaN, 100 V, a bumped die of
  1.5 × 1.5 mm) with its own LMG1020 driver, its own RF choke on a T68-2 and its own network (§4.7). The 74AHCT08
  U802 passes the carrier only to the stage whose network relay is on; U805 makes +5VP for the drivers. At
  V_ENV = 11 V at least 25.2 W on 80, 40 and 20 m and 25–29 W from 26.565 to 28.7 MHz, at 80–91 % drain efficiency,
  with the stages as routed ([sim/pa](../sim/pa/README.md#25-w-for-board-v03)). Above 28.7 MHz the firmware lets V_ENV
  rise to 12.6 V, for 25 W up to 29.7 MHz ([the top of 10 m](../sim/pa/README.md#the-top-of-10-m)).
- **Kelvin source:** each driver returns on a track of its own to the source bump next to the gate. The gate then
  peaks at 5.25 V as routed (rated 6 V); with the source shared with the drain current it overshot to 7.1 V on 80 m.
- **Relays on the 50 Ω side:** the relay of each band sits at the output of its network, not at the drain, where
  12.9 A rms flow at the bottom of 80 m; there it would raise the drain peak from 56 to 69 V.
- **Heat sink:** a Fischer SK 04, 37.5 mm long, on the four dies over Würth WE-TGF gap pads, on five WA-SMST
  spacers of 1 mm; its fins go up through the lid. 20.7–21.5 K/W from the junction to the air: with a 25 W carrier
  at 40 °C the junction reaches 122 °C at 3.5 MHz and 115 °C on CB channel 1, where the transistor loses 3.7 and
  3.2 W; when the room is that warm, the firmware holds a long carrier at 23 W at 3.5 MHz and at 21 W on CB channel 41
  ([heat path](../sim/pa/README.md#heat-path-at-25-w)).
- **First build:** the stages of 20 m and 11+10 m; those of 80 and 40 m are placed but not fitted
  ([build options](../hardware/osw-25w/BUILD-OPTIONS.md)).
- **5 W board:** one stage of three BS170 (TO-92) in parallel for all bands, driven by a 74ACT244, in front of
  relay-switched networks: 5 W on every band at V_ENV = 11 V (4.85 W at 29.7 MHz), no heat sink. Before the simulation
  this was a linear chain: pre-amp, 2 × BD139 driver and 2 × IRF510 in push-pull class AB with a heat sink and
  auto-bias (§3).

### 4.6 T/R switching, SWR, protection, measurement path
- **Relay** for antenna switching: robust and standard. Half duplex is enough for SSB, and for CW with semi break-in.
- **SWR measurement:** a Bruene coupler (T901 on an FT37-43, capacitive divider, two diodes, a 100 µH choke L901 as
  the diodes' DC return since 21 December 2026) → forward and reflected to the Pico ADC → power display and
  protection. For 25 W: R901/R902 24 Ω in 2512, C906 200 pF, 10 kΩ to ground at the ADC inputs; FWD 2.0 V at 25 W,
  full scale at 63–65 W ([coupler](../sim/pa/README.md#coupler-at-25-w)).
- Current and temperature monitoring of the PA.
- **Defined measurement path:** a strongly attenuated, resistive coupling from the antenna output to the receiver
  (R908–R911). Self-test and transmitter calibration run through it. Since the review of 6 December 2026 it lies
  ≈ 85 dB below the antenna line (R911 = 2.7 Ω instead of 51 Ω): at 5 W the detector sees −49 to −45 dBm
  ([sim/filters](../sim/filters/README.md#level-during-the-self-calibration)), 16.5 dB (10 m) to 18.2 dB (80 m) below
  the codec's full scale, where 51 Ω gave 1–2 dB above it
  ([sim/qsd](../sim/qsd/README.md#the-self-calibration)). At 25 W, R908 (4.7 kΩ in
  2512), R909 120 Ω and R911 1.2 Ω put it 91.7 dB below the antenna line, and the levels stay within 1 dB of those
  at 5 W ([board v0.3 at 25 W](../sim/filters/README.md#board-v03-at-25-w)).
- Receiver protection while transmitting (relay and limiter diodes).
- **Power** (29 December 2026): V_ENV is computed for 50 Ω, and an antenna of SWR 2 takes 0.6 to 1.9 times that power.
  The firmware compares FWD with what V_ENV gives into 50 Ω and takes V_ENV back until no more than the power set goes
  towards the antenna ([how](../firmware/osw/README.md#the-power-towards-the-antenna)); it never raises it.
- **Limits at 25 W** (21 and 22 December 2026, [sim/pa](../sim/pa/README.md#firmware-limits-at-25-w)):
  - *Heat:* the firmware estimates the junction as T(U803) plus three low-passes of the loss of the transistor and
    holds it at 125 °C by taking V_ENV back. A long carrier keeps the full power into a matched load (with the room at
    40 °C 23 W at the bottom of 80 m and 21 W on CB channel 41) and, at the worst frequency and phase, 7–18 W at
    SWR 1.5 and 4–10 W at SWR 2. Speech averages an eighth of the carrier and keeps 25 W PEP.
  - *Voltage:* up to SWR 3 the drain stays at 89 V or below, of the rated 100 V. An open or shorted line at 11 V
    drives it to 104–122 V, about the 120 V the EPC2052 allows in pulses (upper estimates: the model hardly damps the
    ringing at the drain), while the transistor loses 51–77 W.
  - *Trip:* the firmware checks every sample of REF; about 35 µs after a line opens it sets the converter to D = 0,
    V_ENV falls to half in 16–30 µs, and the junction stays at 142 °C at most. If FWD falls below half of what V_ENV
    gives into 50 Ω (a lost drive, a shorted transistor), it trips as well.
  - *The drive and V_ENV:* GaN has no avalanche, and a transistor that stops switching takes the current of the RF
    choke into its drain: 119–205 V from a 25 W carrier. The drive therefore stops only below 0.5 V of V_ENV: at the
    end of every transmission, in a trip, before a relay switches and before the Si5351 is set anew. At a reset of
    the RP2350, U804 (a Schmitt trigger behind R805/C806) keeps the drive running 0.38–1.9 ms longer than the
    converter. The 5 W board needs the same, 88–283 V from a 5 W carrier otherwise, and has U804 since 28 December
    2026.
  - *Supply:* 25 W on every band from 12.5 V on; the firmware caps V_ENV by VIN_SENSE and does not transmit below
    10.5 V or above 16 V.
  - *Power-up and faults* (review of 5 December 2026): without power, in reset and while the Pico boots, both FETs
    of the envelope half bridge stay off (the UCC27282 with both inputs pulled down). If the load drops away while transmitting, the Schottky diode D701 clamps V_ENV to the input voltage.
    Transmit on: relays, 5 ms, PA_EN_N low, then the envelope; off in the reverse order, the drive only once V_ENV
    is below 0.5 V.
- **Limits at 5 W** (4 December 2026, [sim/pa](../sim/pa/README.md#firmware-limits-at-5-w)): the drain peak
  ≤ 54 V, 90 % of the 60 V of the BS170, by a V_ENV limit per band from the measured SWR, and the stage loss
  ≤ 1.5 W on average; no heat sink.

### 4.7 Band bank (on the board)

Decided on 4 December 2026 instead of plug-in band modules: 80, 40, 20 and 10 m sit on the board, switched by
relays. There are no connectors in the RF path and no module that can sit badly, and every band can be tested on
the same board. All toroids stand on the board, both winding ends on pads under the core.

- **Per band:** a class E network (shunt C, series C, series L, output C; the series L at 25 W on a T106 lying flat,
  at 5 W on a T68-6), at 25 W with a stage of its own, a 7th-order Chebyshev low-pass (T68 cores and C0G 200 V at 25 W;
  T37-6 and, on 80 m, T50-2 at 5 W) and a receive band-pass (two Würth SMD inductors). Each sits behind its own G6K-2
  relay, the network's at its output (at 5 W at the common drain): twelve relays plus the T/R relay K901. One relay per filter is enough: its contacts couple
  ≈ 0.09 pF from the filter's input to its output, and the four low-pass relays together take ≈ 0.35 pF of the
  ≈ 1 pF the filters tolerate ([sim/filters](../sim/filters/README.md#coupling-around-the-low-pass)).
- **Control:** TCA9555 → TBD62083A → relays. The relays are monostable: without power every band is off. The relay
  of the class E network is energised only while transmitting; the low-pass and band-pass of the band stay on in
  receive, because the receive path runs through both.
- **Relay driver (7 December 2026):** TI discontinued the ULN2803A in SOIC-18; the Toshiba TBD62083A has its pins
  and package. As a DMOS driver it drops ≈ 0.2 V instead of 0.8–1 V, so the 5 V coils get ≈ 4.6 V or more; the
  G6K-2 needs 4.0 V to operate, a little more with a warm coil, and the Darlington left ≈ 4.2 V, at worst 3.8 V.
  Its inputs need a pull-down: R212–R219 (10 kΩ) hold them at 0.3 V against the 100 kΩ pull-ups of the TCA9555
  at power-up.
- **No hot switching:** relays switch only while V_ENV is 0 and the drive is off (PA_EN_N high, held there by R205
  from reset).
- **11 m** is received through the 10 m filters (0.86 dB loss). Transmitting there is locked: JP203 ties TX11_EN to
  ground, and the firmware refuses. For tests into a dummy load JP203 is cut (it can be soldered closed again) and
  11 m enabled in the settings; the stage of 11+10 m gives 26.6–29.3 W there, its network weighted to 11 m and
  28.0–28.5 MHz. The knob steps through the [CB channels](../firmware/osw/README.md#cb-channels), 1 to 80, from 26.565
  to 27.405 MHz: all are received, and the one lock holds for all of them.
- **Harmonics:** the class E network delivers the 2nd harmonic 25–30 dB down, and the low-pass adds 40–57 dB. In
  the simulation at 25 W the 2nd harmonic at the load lies 72 dB or more below the carrier on every band and the
  3rd 86 dB or more (limit 50 dB, goal 60 dB).
- **Self-test:** the nominal curve of each filter is stored in the firmware (§9), no longer in an EEPROM on a band
  module.

The table and the curves are those of the 25 W board; the 5 W stage gives 5 W or more from edge to edge, only above
29.5 MHz a little less, 4.85 W at 29.7 MHz ([sim/pa](../sim/pa/README.md#results-on-every-band)).

| Band | Class E network: shunt C, series L | Output at V_ENV = 11 V | Low-pass: cut-off, 2nd / 3rd harmonic | Band-pass: loss, response at 3f |
|---|---|---|---|---|
| 80 m | 2.7 nF, 680 nH | 25.9–34.4 W | 4.45 MHz, ≥ 40 / ≥ 70 dB | 1.4 dB, ≥ 105 dB |
| 40 m | 820 pF, 388 nH | 26.1–28.6 W | 8.1 MHz, ≥ 48 / ≥ 77 dB | 1.4 dB, ≥ 115 dB |
| 20 m | 330 pF, 188 nH | 25.2–28.9 W | 17 MHz, ≥ 45 / ≥ 76 dB | 1.3 dB, ≥ 112 dB |
| 11 and 10 m | C_oss of the transistor and 4.7 pF, 94.7 nH | 18.9–29.3 W | 31.5 MHz, ≥ 52 / ≥ 84 dB | 1.2 dB, ≥ 123 dB |

![Output power and drain efficiency across each band](../sim/pa/results/fig9_pa25_bands.png)

Each band has its own stage and network. 40 m and 20 m were searched for the least loss with at least 25 W at
V_ENV = 11 V from edge to edge; the networks of 80 m and of 11+10 m are weighted to the segments used most, the bottom
of 80 m with CW and FT8, 11 m and 28.0–28.5 MHz, so 29.0 MHz gives 23 W and 29.7 MHz 19 W at 11 V
([where the bands are used](../sim/pa/README.md#where-the-bands-are-used)); there V_ENV may rise to 12.6 V, for 25 W up to
the end of the band (§4.5). The series inductor sets the power and is
tuned on the bench.

Two-tone IMD3 (ideal phase path, relative to one tone), uncorrected / predistorted, at 25 W: 80 m −44.8 / −62.4 dBc,
40 m −37.4 / −57.3 dBc, 20 m −31.0 / −51.0 dBc, 11+10 m −30.1 / −49.8 dBc at 27.185 MHz and −26.9 / −47.1 dBc at
28.25 MHz; at 5 W 2.5–7 dB lower. The higher the band, the larger the share of the transistor's voltage-dependent
output capacitance in the network, and with it the AM-PM. On the 5 W board (three BS170) the predistorted values are
−62.9, −61.0, −52.1 and −47.1 dBc.

![Transmission of the four low-pass filters, with the harmonics of each band](../sim/filters/results/fig1_tx_lowpass.png)

Harmonics that land in other bands: those of 80 m in 40, 20 and 17 m, those of 40 m in 20, 15 and 10 m, the 2nd of
20 m in 10 m, and those of 10 m in FM broadcast, the air band and 2 m. On the receive side the envelope buck's
harmonics (384 kHz) fall into 20, 10 and 11 m, not into 80 or 40 m.

![Long carrier against SWR, time to 150 °C after a sudden mismatch, the junction during a trip, and the drain when the drive stops](../sim/pa/results/fig16_limits25.png)

**Mismatch and heat:** the loss of the transistor depends on the phase of the reflection, that is on the cable
length; the drain stays at 89 V or below up to SWR 3. The firmware therefore limits V_ENV by the estimated junction
(§4.6).

Details: [sim/filters](../sim/filters/README.md) and [sim/pa](../sim/pa/README.md).

### 4.8 Front panel
- **No front panel board** (5 December 2026). The display stands on standoffs on the main board; a plate above it,
  the top of the case, has its window. Since 11 December 2026 the plate is flat: the display stands so high that its
  glass lies above the tallest toroids (below). The encoder and the two buttons sit lower and reach through the
  plate, each button with a plunger and a cap. The knob sits on the shaft of the encoder, since 29 December 2026 sunk
  into the plate and flush with it, so that a hand on the touch does not turn it. The jacks stay in the front edge of
  the main board. Standoffs at H5 and H7 under the rear corners of the display and H6 in front of the
  encoder (§5.3) keep the board from bending when the controls or the touch are pressed.
- Display: SPI TFT with spectrum and waterfall, since v0.2 a 4″ module (ST7796S, 480 × 320, MSP4021) that plugs
  into a 14-pin socket in the pin order of the common red modules and stands on standoffs at H3, H5, H7 and H8,
  over the front left of the board; the parts below it are 7 mm high at most
  ([layout guide](../hardware/osw-25w/LAYOUT.md#display-loudspeaker-and-accessory-port)). The socket is an elevated one
  (Samtec ESW-114-23, 13.59 mm) and the standoffs are 17 mm long (Würth 970170321): the glass lies 22.65 mm above
  the board, 3.9 mm above the T68 toroids of the low-pass bank (≈ 18.8 mm with their winding), and a 2 mm plate
  that holds the display flush still keeps 1.9 mm from them. The terminals J102 and J1006 are 8.5 mm high
  (WR-TBL series 2141). Its resistive
  touch (XPT2046 on SPI) gets an SPI of its own from an I²C-SPI bridge (NXP SC18IS606, at 0x28 on I2C1); the
  display SPI and the pins of the Pico stay as they are, and the firmware polls the touch. Capacitive touch on I²C
  and the OLED header of v0.1 are gone. Which modules fit:
  [build options](../hardware/osw-25w/BUILD-OPTIONS.md#display-modules).
- Encoder with push button and two buttons; the buttons and the push sit on the I²C port expander.
- Audio from the codec DAC (since v0.2; before, PWM from GP20) to the headphone buffer and the loudspeaker
  amplifier LM4871, class AB with bridged outputs, ≈ 0.56 W into 8 Ω at a gain of 3: a class D amplifier would put
  its switching edges next to the receiver. Plugging in headphones turns it off through the switching contact of the
  jack.
- Jacks for microphone (electret, with PTT), headphones and key/paddle. The switching contact of the microphone jack has
  the place of an internal electret, in use while no microphone is plugged in. It would sit at the front edge under the
  display, behind a sound hole in the front of the case.
- Both boards fit all of it but the internal electret, which was fitted from 10 to 28 December 2026
  ([build options](../hardware/osw-25w/BUILD-OPTIONS.md#options)).

### 4.9 USB
- USB audio (UAC2, 48 kHz) and a virtual serial port (CAT, e.g. compatible with the Kenwood TS-480): FT8 with WSJT-X
  over a single cable.
- Remote operation goes over USB as well: a small computer at the radio, a Raspberry Pi for example, carries audio
  and CAT to the network. A Pico 2 W would bring WLAN into the radio, but its 2.4 GHz transmitter would sit next to
  the receiver. It stays an experiment: the board keeps copper away from its antenna
  ([layout rules](../hardware/osw-25w/LAYOUT.md#general-rules)).
- Firmware update by drag and drop (UF2 bootloader of the RP2350), triggered from a menu item.
- The Pico 2 has micro-USB. There are two ways to a USB-C socket on the case: bring USB out through the test points
  of the soldered-on Pico, or take a Pico-2-compatible board with USB-C. Still to decide.

### 4.10 Power supply
- Input 9–16 V: 3S Li-ion, 4S LiFePO4, 12 V battery, 13.8 V power supply or USB-C PD power bank with 12/15 V.
  25 W need 12.5 V or more; a power supply of 13.8 V and 5 A is enough (§6).
- Reverse-polarity and overcurrent protection: at 25 W the P-channel MOSFET Q101 (IPD50P04P4L-11; 0.11 W at 3 A,
  where the Schottky diode of the 5 W board would lose 1.5 W), the polyfuse F101 (5 A, 2920) and the TVS D102 at the
  input ([supply](../sim/pa/README.md#envelope-converter-and-supply-at-25-w)); at 5 W the SSA34 D101, a polyfuse for
  1.5 A and the same TVS.
- 5 V from a linear regulator (U101, L78M05): the harmonics of a free-running buck converter would cover the
  bands. The receiver, the codec and the synthesizer have their own regulators
  (+5VA, +3.3VA), the Pico makes +3V3 for the logic. The envelope converter makes the PA's supply from the input.
- U101 dissipates ≈ 1.3 W at 13.8 V while receiving (review of 6 December 2026). At 25 W the gate drivers get a 5 V
  rail of their own, +5VP from U805 (L78M05): on 11+10 m they draw ≈ 120 mA, which would take U101 to 3.3 W; U805
  dissipates ≈ 1.1 W while transmitting there. On the 5 W board U101 reaches ≈ 2.3 W while transmitting on 10 m, and its
  tab has 23 thermal vias and 6.59 cm² of local ground copper on the outer layers, including 5.33 cm² on the bottom; the
  25 W board gives it the same ≥ 6 cm² ([LAYOUT.md](../hardware/osw-25w/LAYOUT.md) spot 8).
- Optionally a **USB-C PD trigger IC**: then the radio runs from any common power bank at 15 V.
- The GPIO count (codec, synthesizer, TFT, encoder, PTT, key, relays, bias, band bank, accessory socket) is tight
  for the Pico 2. Relays, keys and band control therefore go through an I²C port expander. Every GPIO of the Pico
  is in use; the T/R line and the encoder push sit on the port expander, and GP4 clocks the front buck.
- Front rails (5 December 2026): +5VF for the loudspeaker amplifier and +3V3F for the display, so the loudspeaker
  and the backlight do not heat the 5 V regulator of the radio. Since v0.2 (10 December 2026) +5VF comes from a
  synchronous buck, the LM63610-Q1, which the Pico clocks on its SYNC input at 150 MHz ÷ 70 = 2.1429 MHz: in forced
  PWM its harmonics fall between the bands (on 10 m 143 kHz below the band, 300 kHz above). An LDO makes +3V3F
  from it. A linear L78M05 on the same rail stays as an unfitted fallback
  ([hardware](../hardware/osw-25w/README.md#front-and-accessory-port)).

### 4.11 Accessory port
On the bottom of both boards, on the 25 W board behind the controls (22 December 2026), on the 5 W board at the front
right (28 December 2026; on the top from 14 December on, before that at the rear edge): a 2 × 5 box header for a ribbon
cable to the antenna tuner or an external PA, straight down to the module under the radio. The RF goes on its own BNC
cable. The first build leaves the port out on both boards: it is optional, and nothing else on the board needs it.
- **Pins:** 1 +5 V, 3 SDA, 5 SCL, 7 TR, 9 free, the even pins ground: every signal wire lies between two ground
  wires. The key of the header lets the plug in one way only.
- **Band data, I²C:** a TCA4307 separates the cable from the I²C bus of the radio: a short or a stuck device on the
  cable cannot block the radio, and the buffer frees a stuck bus. TVS diodes and series resistors protect the lines.
- **+5 V** through a polyfuse: at most 50 mA for good, because U101 already runs warm; F901 holds 70 mA at 50 °C,
  enough for the relay pulses of the tuner (§5.2).
- **TR:** the transmit line as a 3.3 V logic level, high while transmitting, through 1 kΩ with 1 nF to ground
  against RF. The PA keys itself from it: the firmware raises TR first, drives the PA only after its relay has
  switched, and drops TR after the drive.
- **Other amplifiers:** most amplifiers expect a contact to ground for keying; a transistor or a relay on TR makes
  it (older tube amplifiers can carry a high voltage, a negative voltage or a large current on that line: a relay).
  The band data is our own: amplifiers from other makers switch their filters by RF sensing or by hand, or expect
  Yaesu's BCD lines, Icom's band voltage or Elecraft's serial data. An adapter on the ribbon can make those.
- **Antenna tuner:** the tuner of §5.2 takes I²C and +5 V from the same header: 20–40 mA in relay pulses while it
  tunes, nothing in between.
- **Until 14 December 2026** the port sat at the rear edge: keying on an RCA jack (a MOSFET to ground, open drain,
  up to 24 V, with a TVS diode) and I²C and +5 V on a 4-pin terminal. The owner chose the minimal way: one ribbon
  cable.

---

## 5. Under the radio: PA25 and antenna tuner

Since 21 December 2026 the radio transmits 25 W itself (§4.5): the PA25 module of §5.1 is no longer
planned, and §5.1 stays as the concept of 6 December 2026. The automatic antenna tuner (§5.2, concept of
8 December 2026) stacks under the radio or goes into its own case; §5.3 places its jacks. Where §5.2 and §5.3 still
name the PA25, they describe the stack as planned before that.

### 5.1 25 W PA "PA25"

> **Superseded on 21 December 2026:** the 25 W board puts the 25 W into the radio as a polar transmitter (§4.5), so this
> module is no longer planned. What follows is the concept of 6 December 2026.

**Basic idea:** the main radio is complete with 5 W. The 25 W PA is a self-contained amplifier with its own
low-pass, its own relay and its own protection. The same board sits **under the radio** (stacked, see below) or goes
into **its own case**.

**Why not 25 W in the main radio right away?** Heat sink, ≈ 4 A of current, case size and price would stand in the
way of the small portable radio. The 5 W stage is at the same time the ideal driver for the big PA.

**Stacked under the radio (decided on 6 December 2026).** The PA25 board gets the outline of the radio board,
225 × 120 mm, with the seven mounting holes in the same places (§5.3). It sits under the radio on standoffs of
≈ 25–30 mm, which makes the case ≈ 30–35 mm taller, or it goes into its own case. Elecraft built the K2/100 this way:
its 100 W module KPA100 replaced the top cover of the QRP K2.

- **Jacks** at the rear edge, under those of the radio. The RF input sits under the BNC jack J901, and a BNC cable of
  10–15 cm joins the two; the antenna jack sits ≈ 25 mm to its right, as on the tuner (§5.3). Receiving, the PA's
  relay passes the antenna through to the radio. Without the PA the antenna goes to J901 as before.
- **Control** over the accessory port (§4.11): a ribbon cable from J903 (I²C, 5 V, TR); a second header on the
  PA25 passes I²C and TR on to the tuner and feeds its 5 V from the PA25's own supply (§5.3). Nothing changes on the
  radio board.
- **Supply:** the PA board is the power entry, with its own jack and fuse, and feeds the radio through J102. F101 in
  the radio holds 1.5 A; the PA needs ≈ 4 A.
- **Heat:** the heat sink sits on the rear panel or the case floor, so the heat does not rise into the radio board.
- **Coupling:** the output stage, the low-pass and the antenna jack go under the right rear of the radio, under J901
  and its low-pass bank, ≈ 15 cm from where the limiter of v0.1 sat. At 25 W that limiter would have needed ≈ 70 dB of
  isolation from the output ([02-polar-simulation.md](02-polar-simulation.md) §4.10); the Si5351 path of v0.2 is
  ≈ 35 dB less sensitive. The solid ground plane In1 of the radio lies
  between, and the PA board gets closed ground copper or a metal sheet on its top. Elecraft later offered a shield
  kit for the KPA100 against coupling into the K2's RF board at high SWR.

**100 W was considered and set aside** (6 December 2026) as too complex: 15–20 A at 13.8 V; a load line of ≈ 3 Ω
drain to drain instead of 12.5 Ω, which needs an output transformer with very little leakage and is hard on 10 m;
few suitable transistors; a heat sink with fan for up to ≈ 100 W of loss; ≈ 76 dB of isolation for the limiter;
roughly 100–150 € instead of 25–40 €.

| Stage | Proposal (developed in phase 2b) |
|---|---|
| Input | 50 Ω, driven with 1–2 W. The main radio detects the PA and adjusts its power. A switchable attenuator for other radios with 5 W |
| PA | push-pull class AB, **2 × IRF530N or 4 × IRF510** (2 per side); decided after simulation and measurement. Negative feedback for a flat frequency response and stability |
| Output transformer | impedance 1:4 (12.5 Ω ↔ 50 Ω), binocular core BN-43-3312 or similar, or a transmission-line transformer |
| Bias current | regulated automatically as in the main radio, temperature-compensated |
| Low-pass | 7th order for 25 W (toroids T68-6/T80-6, capacitors ≥ 500 V); later a relay filter bank for several bands |
| T/R | power relay with sequencing: switch first, then RF |
| Protection | SWR (tandem match), temperature, current. **Local, in hardware**, so the PA stays safe without the control cable |
| Cooling | SSB at 25 W PEP: ≈ 8–12 W dissipation. FT8/FM continuous carrier: ≈ 25 W dissipation → large heat sink or fan. Digital modes better at reduced power |
| Supply | 13.8 V, up to ≈ 4 A |
| Control | the accessory port of the radio (§4.11): one ribbon cable with TR for keying; the band information, and back from the PA its forward and reflected power and temperature, over I²C. There is no analog ALC line: the PA reports over I²C, and the radio sets its drive |

**Power by rule of thumb (push-pull):** P ≈ (2·(U_B − U_sat))² / (2·R_DD). With R_DD = 12.5 Ω and U_sat ≈ 1.5–2 V:

| Supply | Power |
|---|---|
| 13.8 V | ≈ 22–24 W |
| 12.6 V (full 3S battery) | ≈ 18 W |
| 11 V (3S battery, nominal) | ≈ 13 W |

**So 25 W need 13.8 V** (power supply or 4S LiFePO4).

**Under the radio or external?** Both work with the same board:
- **under the radio**, stacked as above, as a base station;
- **external** as its own box, then also usable with other QRP radios. That needs the attenuator and manual band
  selection, later perhaps its own small controller with a frequency counter.

### 5.2 Antenna tuner

**Concept of 8 December 2026,** after the question whether a tuner like N7DDC's ATU-100 makes sense at 5 W;
computed the same day in [sim/tuner](../sim/tuner/README.md).

**Worth it at 5 W?** Yes, with this PA in particular. The firmware takes the power back as the SWR rises, so that the
drain peak stays ≤ 54 V (§4.6): full power only up to SWR 2.0 on 80 m, 1.8 on 20 m, 1.5 on 10 m and 1.3 on 40 m,
about 1 W above SWR 3, and long carriers into a mismatch also meet the heat limit. A tuner gives the stage 50 Ω on
every band: at SWR 2 that is 2–3 dB more power into the antenna, at SWR 3 4–5 dB, above it more than 6 dB, for
0.1 dB of loss into a matched antenna. Portable antennas (end-fed and random wires, verticals with short radials, a
doublet on ladder line) are rarely 50 Ω on all four bands, and tuners for QRP are common, such as N7DDC's ATU-10 and
the Elecraft T1. What a tuner at the radio cannot do: it matches the line, not the antenna, so the loss of a coax at
high SWR stays (10 m of RG-58 at SWR 10: 1–2 dB more); a wire fed right at the tuner has no such loss.

**Model:** the ATU-100 (open source, 100 W) is an L network of seven coils and seven capacitors, ≈ 8.5 µH and
≈ 1.87 nF in all, each switched by a relay, and one more relay that puts the capacitors at the input or at the
output. Its values step by about 2.2 instead of 2, which leaves gaps: loads that need a value inside a gap stay above
SWR 1.3. Its QRP version, the ATU-10, has bistable relays that draw current only while switching.

| Part | Concept (computed in [sim/tuner](../sim/tuner/README.md); network, relays and supply decided on 8 December 2026) |
|---|---|
| Network | L network in **binary steps**: nine coils of 0.035–8.96 µH (17.9 µH in all, toroids) and nine capacitors of 5–1280 pF (2.56 nF), a relay for the side of the capacitors, 19 relays; with every relay reset the tuner passes straight through. Inside SWR 10 it brings 100 % of the loads to SWR ≤ 1.3 on 80 and 40 m, 99.7 % on 20 m and 94.5 % on 10 m (the ATU-100's values: 97, 98, 97 and 88 %), and end-fed wires of 2–4 kΩ on every band; the ATU-100's 8.5 µH stop at ≈ 930 Ω on 80 m |
| Rating | **25 W**, the power of the 25 W board (planned first for the PA25). Inside SWR 10 at 25 W: up to 2.4 A through a relay and 177 V peak across an open contact; an end-fed wire of 2.5 kΩ puts 341 V peak on the capacitors and the open contacts, 4 kΩ 428 V. Loss at most 0.8 dB, 4 W at 25 W. Capacitors C0G 1 kV. At 5 W everything is 0.45 times as much |
| Relays | **bistable**, as in the ATU-10: they hold their state without current, make no heat in the stack, and the tuner draws almost nothing from a battery. Chosen: TE Axicom IM42CGR, 4.5 V coil on the 5 V rail, high-dielectric version (1500 V rms across open contacts, ≤ 1 pF, 2 A per contact), both contacts in parallel. It has one coil, so each relay gets two push-pull outputs (74LVC244A at 5 V) behind TCA9555 port expanders. The fallback with two coils is the Panasonic TQ2-L2 on TBD62083A drivers, as in the radio: twice the coil current, 1 A switching current, 750 V rms |
| Tuning | **by the radio**; the tuner has no processor and no bridge of its own. The radio measures with its own coupler (§4.6), which then sees the tuner's input; a PA25 in the stack stays in bypass, its relay in the receive position. The radio tunes at ≈ 1 W, takes the envelope to zero while relays switch, so that they never switch under RF, and stores the setting per band and frequency range. It knows its frequency, so the tuner needs no counter. A coarse grid and a local search take ≈ 90 steps and ≈ 190 relay pulses of 10 ms, ≈ 3 s; a stored setting is back in 0.19 s |
| Control and supply | I²C and +5 V from the accessory port (§4.11). **J903 is enough:** one coil at a time draws 20–40 mA for 10 ms, at most 30 mA on average over a tune, against the 70 mA F901 holds at 50 °C; U101 dissipates 0.2–0.35 W more for those seconds and nothing in between. Monostable relays would need up to 0.53 A for as long as a setting holds. The port expanders run at 3.3 V from a small LDO, like the accessory bus. Under a PA25 the PA25 feeds the tuner's 5 V from its own supply (§5.3) |
| Coupling | as with the PA25 (§5.1): network and antenna jack under the right rear, closed ground copper on top of the board. At a high-impedance load the output carries more voltage than the 50 Ω line: 5 W into 2.5 kΩ are ≈ 110 V rms, 17 dB above the 15.8 V at 50 Ω |

**Open:** the cores of the large coils for 25 W; trimming the small coils and capacitors, which keep the steps free of
gaps only within ≈ ±17 nH and ±2.5 pF; the I²C addresses on the accessory bus, together with the PA25; the search in the
firmware (in 4–7 % of the loads the simple search stops above SWR 1.3); use with other radios, which would need a bridge
and a small controller of its own, as for the PA25 in its own case.

### 5.3 Jacks at the rear of the stack

> **Since 21 December 2026** there is no PA25: the stack is the radio and the tuner. J903 sits on the bottom, so that its
> ribbon goes straight down to the tuner: on the 25 W board behind the controls (22 December 2026), on the 5 W board at
> the front right (28 December 2026). Alone in its case the radio lies flat on bosses and is screwed down from above
> ([figure](../hardware/osw-25w/README.md#fastening-in-the-case)); in the stack the standoffs stand at the same holes:
> on the 25 W board its own ten, H1, H2, H4, H6 and H9–H14, on the 5 W board its own six, H1, H2, H4, H6, H9 and H10,
> and H3, H5 and H7 of the display on both ([sim/mech](../sim/mech/README.md)). The table and the list below keep the
> plan of 8 and 15 December 2026.

**Proposal of 8 December 2026.** From the top: radio, PA25, tuner, in the order of the RF path; each module also goes
alone under the radio. Both modules place their jacks by one rule, so that one short BNC cable fits every link:

| x from the left board edge, seen from above | Radio | PA25 | Tuner |
|---|---|---|---|
| RF input | – | 162.5 mm, under J901 | 162.5 mm, under J901 |
| RF output, antenna | J901, 162.5 mm | ≈ 187.5 mm | ≈ 187.5 mm |
| Control | not at the rear: a ribbon cable from the box header J903 at the front right (I²C, +5 V, TR), inside the case | a box header for the ribbon, and a second one that passes I²C and TR on and supplies +5 V | a box header for the ribbon |
| Supply | J101 15 mm, J102 26 mm | power entry with its own jack and fuse, feeds the radio through J102 | none: +5 V from the ribbon; under a PA25 from the PA25 |

- **Radio + PA25 or radio + tuner:** a BNC cable from J901 straight down to the input of the module. **Radio + PA25 +
  tuner:** another one from the output of the PA25 one level down and 25 mm to the left, to the input of the tuner.
  A cable of ≈ 15 cm does both.
- The antenna goes to the output of the lowest module (without modules to J901).
- **Control, a chain of ribbon cables (decided on 15 December 2026):** each cable joins two neighbours, from J903
  to the PA25 and from its second box header to the tuner; without a PA25 from J903 straight to the tuner. The
  stacking header proposed before is not needed.
  - **The same pins everywhere:** every box header of the modules has the pins of J903 (1 +5 V, 3 SDA, 5 SCL, 7 TR,
    9 free, the even pins ground), so one kind of cable fits every link.
  - **TR on to the tuner:** the PA25 passes TR on as well, and the tuner holds its relays while TR is high. It then
    never switches under RF, even if the firmware errs.
  - **Its own 5 V for the tuner:** behind a PA25 the tuner's +5 V comes from the PA25's regulator, not from J903.
    One cable with three IDC sockets, a bus, was set aside: every module would hang on the +5 V of J903 (F901,
    50 mA for good), where the IM42 of the tuner keeps its set voltage with only 0.03 V to spare
    ([sim/tuner](../sim/tuner/README.md#supply-from-the-accessory-port)), and the PA25 could not feed pin 1, which
    the radio drives.
  - **Protected inputs:** every module protects its end of the cable as the radio does: series resistors and TVS
    diodes on SDA and SCL, 1 nF on TR.
  - **The cable:** Würth WR-BHD IDC sockets 61201023021 (2 × 5, with strain relief) on the WR-CAB flat cable
    63911015521CAB (10 wires, 1.27 mm), pressed in a vice, or a ready-made cable of the same kind.
- **Mounting holes:** every board of the stack has the same seven M3 holes on GND (8 December 2026, H7 since
  10 December): H1–H4 in the corners, 4 mm from both edges, H5 at x = 106 mm, 61.1 mm from the rear edge, under the
  rear right corner of the display (until 10 December 2026 at x = 112.5 mm, 50 mm from the rear edge), H6 at
  x = 135.5 mm (since 29 December 2026 126.5 mm), 4 mm from the front edge, in front of the encoder, and H7 at
  x = 4 mm, 61.1 mm from the rear edge, under the rear left corner of the display. The standoffs at all seven go
  down as columns to the floor of the case. H5 and H6 carry the radio board when the encoder or a button is pressed:
  10 N on the encoder bend it by 1.2–3.1 mm on the corner holes alone (screws tight to loose), by 0.33–0.66 mm with
  H5 and H7 and by 0.016–0.053 mm with H6 as well ([sim/mech](../sim/mech/README.md)). H7 carries a press on the
  touch over the rear left corner of the display, which bends the board by 0.17–0.39 mm without it. The radio board has
  one more hole, H8, which holds only the display; nothing stands under it, and 5 N on the touch over H8 bend the
  board by 0.03–0.07 mm. The modules keep the place of every hole free for the standoff.

---

## 6. Battery and power supply

| Option | Voltage | Energy (example) | Suitability |
|---|---|---|---|
| 3S Li-ion 18650 | 9–12.6 V (nominal 10.8 V) | 1P ≈ 35 Wh, 2P ≈ 70 Wh | ≈ 3.7–3.9 W at the nominal 10.8–11.1 V, 5 W only when nearly full; 25 W only ≈ 13–18 W |
| 3S Li-ion 21700 | 9–12.6 V | 1P ≈ 50–54 Wh | as 18650: ≈ 3.7–3.9 W at the nominal voltage; compact, the most energy per weight |
| **4S LiFePO4** (18650, 26650 or 32700 LFP) | 10–14.6 V (nominal 12.8 V) | ≈ 20 Wh (18650) to ≈ 75 Wh (32700) | **recommended:** full 5 W over its plateau of ≈ 13 V, made for 13.8 V equipment, a safer chemistry; heavier for the same energy |
| USB-C PD power bank (15 V) | 15 V | 40–100 Wh depending on the bank | no battery electronics of our own needed |

The PA gets the full power from an input of ≈ 12.5 V up: the envelope converter needs some headroom above the 11 V of
V_ENV. Below that the power falls with the square of the voltage. At 25 W: the full power on every band from 12.5 V on
(at the top of 10 m, where V_ENV goes up to 12.6 V, from 12.9 V at 29.0 and 13.7 V at 29.7 MHz), 24.6–25 W at 12.0 V,
20.6–21.9 W at 11 V and 18.8–19.9 W at 10.5 V, below which it does not transmit; a 25 W carrier draws 2.1–2.3 A from
13.8 V ([sim/pa](../sim/pa/README.md#envelope-converter-and-supply-at-25-w)). The table above and the running times
below are those of the 5 W board.

**Rough running time** with ≈ 50 Wh (corrected on 6 December 2026). The receiver draws ≈ 0.2 A at any input voltage,
because its regulators are linear: ≈ 2.4 W at 12 V without the display and the loudspeaker, ≈ 0.28 A with the
display dimmed at room volume. The transmit currents are those of [02-polar-simulation.md](02-polar-simulation.md)
§4.9 at 12 V.

| Operation | Running time |
|---|---|
| Receive, without the display and the loudspeaker (≈ 2.4 W) | ≈ 21 h |
| Receive with the display dimmed and the loudspeaker at room volume (≈ 3.4 W) | ≈ 15 h |
| SSB, 20 % transmit time (polar) | ≈ 19 h |
| FT8, 50 % transmit time at 5 W | ≈ 8–9 h |

**What goes with it:**
- a BMS (protection against overcharge, deep discharge and overcurrent, cell balancing);
- charging over USB-C PD with a charger for the chemistry (4S LiFePO4: 14.4–14.6 V at the end of charge);
- only brand-name cells from reputable dealers (for Li-ion e.g. Samsung, Molicel, LG, Murata), because counterfeits
  are common;
- the 100 Wh limit for air travel.

**Recommendation:**
- The main board is designed from the start for 9–16 V and frugal operation.
- **4S LiFePO4** is the recommended battery (decided on 6 December 2026): its plateau of ≈ 13 V gives the
  full 5 W until it is nearly empty. A 3S Li-ion pack carries more energy per weight, but gives only ≈ 3.7–3.9 W at
  its nominal voltage.
- The battery comes as a **separate module** (holder, BMS, USB-C charging) together with the case in phase 5. Until
  then, external batteries or a PD power bank.
- 25 W preferably from 4S LiFePO4 or a power supply.

The polar decision changes the numbers in favour of the battery: by the estimate in
[02-polar-simulation.md](02-polar-simulation.md), polar draws about 40 % less current with FT8 and about a fifth with
speech.

---

## 7. AM and FM (roadmap)

**Implementation status:** The firmware now demodulates and transmits both AM and FM.
The receiver also supports synchronous AM. The host tests exercise both signal paths.
Measurements on the assembled boards are still pending. The table below describes the design targets.

**Make the hardware fit from the start** (costs next to nothing):
- sample rate 48/96 kS/s and a baseband of at least ±20 kHz;
- design the PA and cooling for continuous carrier (FT8 needs that anyway);
- 10 m (FM) and 80/40 m (AM) are on the board since v0.1.

**Firmware structure:** one shared I/Q signal chain; each mode is a module of a demodulator (receive) and a
modulator (transmit). New modes are new modules, without touching the rest.

| | Receive | Transmit |
|---|---|---|
| **AM** | envelope or synchronous AM (SAM, less distortion with fading) | carrier plus audio in the I channel. Carrier power at most ¼ of the peak power, so 6.25 W at 25 W |
| **FM** | phase demodulator, squelch, de-emphasis, CTCSS detection | phase accumulation, I/Q = cos/sin with a constant envelope, pre-emphasis, CTCSS tone |

**Where it makes sense:** on shortwave, FM is common practically only on 10 m (29.5–29.7 MHz, repeaters and simplex),
AM mainly on 80 and 40 m. On 20 m neither plays a real role.

**Original rollout proposal (superseded by the firmware implementation above)**

| Version | Content |
|---|---|
| v1.0 | SSB, CW, digital |
| v1.1 | AM and FM receive |
| v1.2 | AM and FM transmit (FM on 10 m, AM on 80 and 40 m) |

---

## 8. Form factor: shield, dev-board socket or SOM?

| Variant | Advantages | Disadvantages | Verdict |
|---|---|---|---|
| **One main board** (with the band bank, plus the front panel) | cheapest, short signal paths, few connectors, easy to order | less reusable | **v1** |
| **Pico 2 socket** (dev board soldered on or plugged in) | controller replaceable and repairable, available everywhere (until 2040), no fine-pitch controller assembly, Pico 2 W (Wi-Fi/Bluetooth) as an option | some height; digital noise close to the RF (manageable). The dev board takes the Pico 2 without W: its GPIO23 sets the Pico's converter to PWM mode, on the W that pin powers the radio chip (there only through the radio chip, or with U202) | **yes, part of v1** |
| **Socket for several dev boards** (Pico, ESP32, STM32, Teensy, Arduino) | users take "their" board | firmware per platform (PIO exists only on the RP2xxx; I²S, ADC and USB audio differ everywhere), the test effort multiplies | **no** |
| **Raspberry Pi HAT** (Linux) | lots of computing power, large displays, FT8 decoder in the radio | power consumption (bad for the battery), boot time, SD card, board availability fluctuated in 2021–23 | not for v1 |
| **SOM / core module** (Pico, synthesizer, mixers, codec as a finished module) | others build their own radios around it (nothing like it exists on HF yet; on VHF there is e.g. the SA818), fine SMD parts only on the small module, carrier boards hobbyist-friendly, the core is testable on its own | extra connectors or a castellated edge, receiver input in the µV range across the module boundary (shielding), the interface (pins and software API) has to be maintained as stable, 2–5 € extra | **v2, once v1 works** |

**Recommendation:**
- v1 consists of the main board with a Pico 2 socket, the band bank, the display header and the loudspeaker amplifier,
  an accessory port for the antenna tuner, and later a battery module. Since 5 December 2026 there is no front panel
  board: the display sits on the top of the case (§4.8).
- We lay out the **core area** (Pico, synthesizer, mixers, codec) as one contiguous, shielded block with clearly
  defined signals at its boundary. That way it becomes the core module "OSW-Core" in v2 without a redesign, if the
  community wants it.

---

## 9. Self-test and calibration (adapted)

Remains a core feature. In the polar transmitter the transmitter itself is the test signal: while transmitting, the
receiver listens through the tap (§4.6), with its own LO on the other PLL of the Si5351 (§4.1).

| What | How |
|---|---|
| I/Q balance, receive | test tone from the own transmitter at low power through the tap, with the receive LO offset; measure the image frequency, store the corrections |
| I/Q balance and carrier, transmit | transmit into the dummy load, offset the receive LO (thanks to separate LOs), measure the opposite sideband and the carrier, correct; goal ≥ 50 dB |
| PA bias current | none: the class E stages need no bias (only the linear PA25 of §5.1 would have) |
| Filters (winding errors) | sweep a weak carrier through the measurement path, compare with the nominal curve of the band stored in the firmware |
| Harmonics | at full power set the receive LO to 2f or 3f; goal ≥ 50 dB |
| Linearity | measure the two-tone IMD of the own PA |
| later, optional | digital predistortion (the "PureSignal" principle), not needed for the basic function |

With the polar transmitter the self-calibration also measures AM-AM, AM-PM, feedthrough and the delay between
envelope and phase ([02-polar-simulation.md](02-polar-simulation.md) §4). Made into a dummy load it fits only there, so
since 29 December 2026 it [follows the antenna](../firmware/osw/README.md#the-calibration-follows-the-antenna) while the
radio sends speech.

---

## 10. Test equipment: the existing spectrum analyser

- **Which model?** Then we can judge what it can do.
- **Protect the input:** never connect it directly to the transmitter. Put a power attenuator (e.g. 40 dB, ≥ 30 W)
  or a coupler at the dummy load in between. Mind the maximum input level (often +20 to +30 dBm). It measures best
  at about −20 to −30 dBm at the input.
- **Recognise its own distortion:** if a harmonic gets smaller relative to the carrier when 10 dB of attenuation are
  switched in, it is created in the analyser itself.
- **Check the level:** measure a sine at 50 Ω with the oscilloscope (632 mV peak-to-peak = 0 dBm) and compare with the
  analyser's reading.
- **Check the frequency:** against a TCXO or GPS reference, or a known station.
- **What we need:**

  | Measurement | typical value |
  |---|---|
  | Harmonics | −50 to −60 dBc |
  | Two-tone IMD | −30 to −40 dBc |
  | Carrier and sideband suppression | ≈ −50 dB |

  About 70 dB of dynamic range is enough for that. Older lab instruments usually manage it.

---

## 11. Cost (updated, rough estimate when buying from LCSC/JLC)

| Block | Cost |
|---|---|
| Main board (Pico 2, synthesizer, 2 mixers, codec, op-amps, exciter, 5 W PA, T/R, SWR, supply) | 30–40 € |
| Band bank, all four bands (12 relays, driver, network, low-pass and band-pass per band) | ≈ 18–25 € (the G6K-2 costs about 1–1.5 € at LCSC); one band alone ≈ 5–7 € |
| Front panel (TFT, encoder, keys, audio amplifier, jacks) | 7–10 € |
| Assembly at JLC (setup costs shared over 5–10 boards) | 3–8 € |
| **Radio, 5 W, standalone** | **≈ 60–80 € with four bands, ≈ 45–65 € with one** |
| USB only (without front panel) | ≈ 50–70 € with four bands |
| 25 W PA (incl. heat sink, low-pass, relay) | ≈ 25–40 € |
| Battery module (4S LiFePO4, BMS, charging) | ≈ 25–40 € |

To be honest: with a linear transmitter and a full front panel we end up closer to 50–60 €. Four bands on the
board cost ≈ 15–20 € more than one; a single-band radio stays near the old estimate. Below 50 € stays within
reach with a group buy, JLC basic parts and a lean front panel (OLED instead of TFT). The chosen polar variant with
the hybrid option comes to ≈ 43–58 € for the whole radio ([02-polar-simulation.md](02-polar-simulation.md) §5).
OSW v0.2 leaves the hybrid parts out (10 December 2026); its 4″ display is not yet in these numbers. These are the
numbers of the 5 W radio: the 25 W board adds four GaN stages with their drivers, the heat sink and a converter for
3 A, and drops the PA25.

A single radio costs more than one of a small series. The order lists of 28 December 2026, at distributor prices with
spares and without VAT, come to about 195 € for the [5 W board](../hardware/osw-5w/PROCUREMENT.md#the-order-list) and
230 € for the [25 W board](../hardware/osw-25w/PROCUREMENT.md#the-order-list), plus the boards with their small parts
from [JLCPCB](../hardware/README.md#ordering-with-assembly-at-jlcpcb).

---

## 12. Roadmap (updated)

| Phase | Content |
|---|---|
| **1** | Si5351 quick test (one evening, Pico 2, Si5351 module, breadboard): I²C clock, how multi-byte updates are taken (at once or byte by byte), delay and settling, phase accuracy and IMD of the measured phase (the biggest polar risk): [firmware/si5351-quicktest](../firmware/si5351-quicktest/), [web flasher](https://technikweber.github.io/OpenShortWave/flash/). Done on the bench on 18–20 December 2026: updates taken at once, IMD3 of the measured phase −50 dBc at 16 000 and ≈ −57 dBc at 24 000 updates/s ([measurements](../measurements/)); to be repeated on the assembled board |
| **2a** | Development board v0.1: receiver (74LVC74A, 74CBT3253C, op-amps, codec), polar transmitter (switching PA 3 × BS170, envelope converter) and hybrid option, with break points and test points. Codec comparison, DSP skeleton (SSB receive). Measurements: AM-AM, AM-PM, feedthrough, IMD after calibration, harmonics |
| **2b** | in parallel: design and simulate the PA25 (jacks as in §5.3), first build |
| **3** | OSW v0.2, the product board (schematic of 10 December 2026): every part fitted, the 4″ display on the board; floor plan (placed on 10 December 2026), routed (15 December 2026); not built, kept as the release `osw-v0.2`. OSW v0.3 at 25 W (schematic of 21, placed on 22, routed on 23 December 2026): expert review, first build. Since 27 December 2026 both boards are kept up; OSW v0.3 at 5 W (28 December 2026) brings the 5 W board to the same state |
| **4** | Firmware: SSB, CW, AM, FM, built-in digital modes and USB audio, operation, self-test and calibration |
| **5** | v1.0, test builders, case, battery module, antenna tuner (§5.2) |
| after that | possibly the core module (SOM), possibly digital predistortion |

---

## 13. Open points

1. ~~Next bands~~ → accepted (§1), extended on 4 December 2026: 80, 40, 20 and 10 m on the board (§4.7). **Bands
   after 20 m?** Proposal: 40 m (very popular) and 10 m (brings FM along).
2. ~~Display~~ → accepted (§1). **Display:** 2″ TFT with waterfall, or OLED (cheaper, more frugal)? Proposal: TFT.
3. ~~Battery~~ → accepted (§1). **Battery:** built into the first case, or a later module? Proposal: later; the main
   board is designed to be battery-ready.
4. **Spectrum analyser:** which model?
5. ~~Documentation language~~ → decided (§1). **Documentation language:** public in English, working documents in
   German? Proposal: yes. Since 15 December 2026 everything in the repository is in English, German only in the blog.
6. ~~Form factor~~ → accepted (§1). **Form factor:** agree with §8 (main board with Pico 2 socket, band module, front
   panel; core module later)? Since 4 December 2026 the band bank sits on the main board.
7. ~~Repository~~ → created (§1). **Repository skeleton:** create README, licence files, folder structure and Git
   now? Keep the name "OpenShortWave"?
8. ~~Transmitter principle~~ → decided: polar with the hybrid option (§1); OSW v0.2 leaves the hybrid out
   (10 December 2026).
9. ~~Development board~~ → decided (§1, 3 December 2026). **A development board right away** instead of a breadboard
   prototype and a transmitter test board? Proposal: yes, as a testable development board v0.1 (break points between
   the blocks, test points, hybrid option), preceded by one evening of Si5351 quick test with a Pico 2 and a Si5351
   module; plan a second board round v0.2 from the start.
10. **Schematic review:** others review the schematics and the boards, the 25 W board first; still open (both boards are
    routed). The papers for them: [25 W board](../hardware/osw-25w/REVIEW.md),
    [5 W board](../hardware/osw-5w/REVIEW.md).
11. ~~TCXO X301~~ → decided (5 December 2026): X301 in 2.0 × 1.6 mm with Würth 830410004801 (IQD IQXT-602),
    second source Epson TG2016SMN; X302 in 3.2 × 2.5 mm as the not-fitted option, R306/R309 at pin 1. Since
    8 December 2026 X302 is Würth 830410011101 (IQD IQXT-604), second source CTS, and C304 is 100 nF (Si5351
    datasheet, Figure 14). Samples of both Würth parts and typical phase-noise values are requested from Würth.
    Since 10 December 2026 X301 is the 3.2 × 2.5 mm part alone: Würth 830410011101, second source CTS
    525L25010ITR.
12. ~~Touch~~ → prepared (5 December 2026): the capacitive modules on I2C1, the resistive ones through an I²C-SPI
    bridge, no pin of the Pico (§4.8). Since v0.2 resistive only, through the bridge.
13. ~~Encoder shaft~~ → decided (11 December 2026): a flat front plate over the display, whose glass lies 22.65 mm
    above the board, above the T68 toroids (≈ 18.8 mm). The encoder gets a shaft extension with a knob (its shaft
    ends 26.6 mm above the board), each button a plunger with a cap (§4.8). Since 29 December 2026 the knob sits on
    the shaft itself, sunk into the lid of the [case](../hardware/CASE.md#the-knob-sunk-or-raised).

---

## 14. What changed when

- **Transmitter principle decided (2 December 2026): polar**, based on
  [02-polar-simulation.md](02-polar-simulation.md).
- **Bands (4 December 2026): 80, 40, 20 and 10 m on the board**, in a relay-switched bank instead of plug-in band
  modules (§4.7).
- **Front and accessory port (5 December 2026):** no front panel board; display header, loudspeaker amplifier and an
  accessory port for an external PA on the main board (§4.8, §4.11).
- **Review (6 December 2026):** the measurement tap 14 dB lower (§4.6), the Si5351 frequency plan for 10 m (§4.1), the
  codec clock (§4.3, open), the 5 V regulator while transmitting (§4.10), the battery numbers (§6).
- **Parts check (7 December 2026):** the relay driver is a TBD62083A instead of the discontinued ULN2803A (§4.7), the
  QSD and the QSE take the SN74CBT3253C (§4.2), the Si5351A-B-GTR stays (§4.1); ordering notes in
  [README](../hardware/osw-25w/README.md#bill-of-materials) of the board.
- **TCXO and first build (8 December 2026):** X302 takes Würth's IQXT-604, C304 is 100 nF (§1); the first board leaves
  out the hybrid, the display and loudspeaker circuits and the accessory port (§4.4, §4.8, §4.11).
- **Antenna tuner (8 December 2026):** an automatic tuner as a third module of the stack, concept in §5.2 and §5.3,
  computed in [sim/tuner](../sim/tuner/README.md): binary steps, bistable relays, supplied from the accessory port.
- **OSW v0.2 (10 December 2026):** the product board fits every part. The hybrid path is left out (the tag
  `devboard-v0.1` keeps it), the codec DAC drives the audio, a synchronous buck clocked by the Pico between the bands
  feeds the front rails, the display is a 4″ module with resistive touch in a socket, and X301 is the 3.2 × 2.5 mm TCXO
  (§1, §4.4, §4.8, §4.10).
- **Accessory port (14 December 2026):** a 2 × 5 box header at the front right for a ribbon cable to an external PA
  (+5 V, I²C, TR); the RCA jack for keying and the terminal at the rear edge are gone (§4.11, §5.1, §5.3).
- **Routed (15 December 2026):** OSW v0.2 was routed and checked, its Gerbers ready to order; it was never built. The
  release [OSW v0.2](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-v0.2) keeps its files.
- **OSW v0.3 (21 and 22 December 2026):** the 25 W of the PA25 (§5.1) move into the radio as a polar transmitter: one
  EPC2052 with an LMG1020 per band under one heat sink, the networks with a relay at each output, an envelope converter
  for 3 A, a board of 275 × 150 mm (280 since 28 December); routed on 23 December. The owner decided it in 36 numbered
  points and orders v0.3 first (§1, §4.4–§4.7, §4.10, §4.11, §5; [what
  changed](../hardware/osw-25w/README.md#what-changed-from-v02)).
- **Accessory port (22 December 2026):** on the bottom of the board, behind the controls, so that its ribbon goes
  straight down to the tuner; not fitted in the first build (§4.11, §5.3).
- **Two boards (27 December 2026):** the 5 W and the 25 W board stand side by side in one repository, with one
  firmware; a change of a circuit they share goes into both ([hardware](../hardware/README.md)).
- **OSW v0.3 at 5 W (28 December 2026):** the 5 W board takes over what the 25 W board has ahead of it: the drive that
  outlasts a reset, the half bridge with the UCC27282, the resistors of the receive amplifier, C906 for the coupler and
  a hole beside the antenna jack; routed and checked, v0.2 is not ordered
  (§4.4, §4.6, §5.3; [what changed](../hardware/osw-5w/README.md#what-changed-from-v02)).
- **Case (29 December 2026):** a first draft for a 3D printer for both boards, built by a script from the places on the
  board: bottom, lid, buttons, the knob and a place for the loudspeaker (§4.8; [hardware/CASE.md](../hardware/CASE.md)).
- **OSW v0.4, a larger knob sunk into the lid (29 December 2026):** the encoder 9 mm to the left and 4 mm to the rear
  on both boards, the terminal of the loudspeaker out of its way behind or beside the display; no part changed
  ([25 W](../hardware/osw-25w/README.md#what-changed-from-v03),
  [5 W](../hardware/osw-5w/README.md#what-changed-from-v03)).
