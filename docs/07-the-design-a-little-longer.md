# The design, a little longer

The [main page](../README.md#design-in-one-page) has it in one page; this is the longer version, with the decisions and
the history of the two boards. Every block in detail: [architecture](01-architecture.md).

## Receiver

Antenna → low-pass → T/R relay → band-pass → Tayloe quadrature sampling detector (74CBT3253C, LO from
the Si5351 through a 74LVC74A) → low-noise op-amps → 24-bit codec → DSP on the RP2350.

![Receiver: the chain, and the Tayloe detector enlarged](figures/receiver.svg)

- The Tayloe detector is a four-way switch. It connects the input in turn to four capacitors, each for a quarter of
  the RF period. A station on the receive frequency charges each capacitor to the same part of its sine wave; one
  1 kHz off makes that part wander, and the capacitor voltages swing at 1 kHz: the signal, mixed down to audio.
- Two differential amplifiers make I from 0° and 180°, and Q from 90° and 270°. With I and Q the software tells
  signals above and below the receive frequency apart and suppresses the unwanted sideband.
- Two cheap logic chips, nothing to wind, low loss, and strong signals do no harm. With the source resistance the
  capacitors also form a narrow filter, ±24 kHz around the receive frequency. Run backwards, the same circuit is a
  QSE, as in the hybrid transmitter of the [research](03-polar-linear-or-hybrid.md).

## Transmitter

It is polar: the RP2350 splits the SSB signal into envelope and phase.

- **Phase:** Si5351 frequency updates over I²C, timed by the PIO → clock gate → a class E stage. The 25 W board has one
  for each band, an EPC2052 GaN transistor with its LMG1020 driver and its network, all under one heat sink; the 5 W
  board has one for all bands, three BS170 behind a 74ACT244, and a relay picks the network of the band.
- **Envelope:** center-aligned PWM at 384 kHz → synchronous buck (a half bridge for 3 A) → LC low-pass of order 4 →
  PA supply.
- **Hybrid** (codec DAC → QSE → limiter as the phase source): an assembly option on dev board v0.1, left out since
  OSW v0.2; the tag `devboard-v0.1` keeps it, in case the Si5351 turns out worse in reality than in the simulation.
- **Output:** T/R relay → low-pass → SWR bridge → antenna.

![Polar transmitter: the receiver measures the radio's own transmitter](figures/polar-block-diagram.svg)

## Bands

A fixed bank on the board. Each band has its own class E network (at 25 W a stage of its own), a 7th-order low-pass and
a band-pass, each behind a relay. 11 m is received through the 10 m filters, with the CB channels on the knob;
transmitting there is locked, and opened only for tests into a dummy load.

## Self-test and calibration

A resistive tap from the antenna output feeds the receiver. The radio measures delay,
AM-AM, AM-PM, drive feedthrough and I/Q balance of its own transmitter and corrects them in firmware. While somebody
speaks it goes on measuring and [follows the antenna](../firmware/osw/README.md#the-calibration-follows-the-antenna).

## The decisions

| Topic | Decision |
|---|---|
| Bands | 80, 40, 20 and 10 m on one board, switched by relays; the first build with 25 W transmits on 20 and 10 m, the stages of 80 and 40 m are fitted later; 11 m receive, transmit only into a dummy load |
| Modes | SSB (USB/LSB), CW, AM and FM for transmit and receive, SAM for receive, built-in FT8, FT4, WSPR beacon and SSTV, plus USB audio and CAT |
| Transmitter | polar: a class E stage per band at 25 W (EPC2052 GaN with an LMG1020), one for all bands at 5 W (three BS170), envelope by a synchronous buck, phase from the Si5351 |
| Power | 25 W or 5 W, a board for each; at 25 W the four stages sit under one heat sink |
| Antenna tuner | a third module under the radio (concept): L network in binary steps with bistable relays, tuned by the radio, supplied from the accessory port ([computed](../sim/tuner/README.md)) |
| Control | standalone (4″ TFT with touch, encoder, speaker, microphone) and over USB (audio + CAT); remote operation over USB and a computer at the radio |
| Supply | 9–16 V; to transmit 25 W a power supply of 13.8 V and 5 A (25 W from 12.5 V on, at the top of 10 m from 13.7 V); a battery module (4S LiFePO4) later, the main board is designed for it |
| Build | the small parts, relays included, placed by JLCPCB, 201 of the 25 W board and 190 of the 5 W board ([ordering](../hardware/README.md#ordering-with-assembly-at-jlcpcb)); ICs, RF capacitors, through-hole parts and toroids by hand |
| Cost | to buy for a single radio, with spares and without VAT: parts for about 195 € ([5 W](../hardware/osw-5w/PROCUREMENT.md#the-order-list)) or 230 € ([25 W](../hardware/osw-25w/PROCUREMENT.md#the-order-list)), plus the boards from JLCPCB; the parts of a small series were [estimated](01-architecture.md#11-cost-updated-rough-estimate-when-buying-from-lcscjlc) at 60–80 € for 5 W |
| Licences | CERN-OHL-P-2.0 (hardware), MIT (firmware, tools), CC BY 4.0 (documents) |

The documents behind these decisions: [research and concept](00-research-and-concept.md) and
[architecture and decision log](01-architecture.md).

## How the two boards came about

The radio began with 5 W, and the board stays: 225 × 120 mm, without a heat sink and without chip-scale parts
([hardware](../hardware/osw-5w/README.md)). Three BS170 in parallel form one class E stage for all bands; a relay joins
the network of the band to their drain ([sim/pa](../sim/pa/README.md#results-on-every-band)). Everything else is that of
the 25 W board, and so is the firmware, which brings limits of its own for this stage
([computed](../sim/pa/README.md#firmware-limits-at-5-w)).

v0.2 (10 to 21 December 2026) was routed and never built, and the work on the 25 W board found faults that it had too.
v0.3 of 28 December 2026 corrects them ([what changed](../hardware/osw-5w/README.md#what-changed-from-v02)): the drive
now outlasts a reset of the Pico until the supply of the stage has fallen, the envelope converter has the half bridge of
the 25 W board, which a surge at the input cannot break, the receiver hears 10 dB more, and a ninth mounting hole takes
the pull of the antenna cable. v0.3 is routed and passes every check; **v0.2 is not to be ordered**. The development
board v0.1 before it is the tag `devboard-v0.1`.

The [25 W board](04-the-25w-board.md) followed on 21 December 2026, and the owner chose to build it first. Since 28
December 2026 both boards are at the same state, in one repository and with one firmware; v0.4 of the next day has the
encoder in another place, for a larger knob. A classic version with a
linear transmitter is only an idea for the case that the GaN stages fail on the bench; nothing of it is drawn.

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
