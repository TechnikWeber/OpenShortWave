> [!IMPORTANT]
> **Help build the first OpenShortWave prototypes**<br>
> I’m looking for people to review the design, build and test the boards, or [help cover PCB and component costs](https://ko-fi.com/technikweber).
> [Chat on Discord](https://discord.gg/3g5RCQpu8F) · [GitHub Discussions](https://github.com/TechnikWeber/OpenShortWave/discussions) · [How to contribute](CONTRIBUTING.md)

# OpenShortWave — Open-Source All-Mode HF Transceiver (5 W and 25 W Versions)

<a name="openshortwave--open-ssb-transceiver-5-w-or-25-w"></a>

<p>
  <img alt="Status: PCB routed, not built yet" src="https://img.shields.io/badge/status-PCB%20routed%2C%20not%20built-orange">
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases"><img alt="Downloads" src="https://img.shields.io/github/downloads/TechnikWeber/OpenShortWave/total?color=blue"></a>
  <a href="https://github.com/TechnikWeber/OpenShortWave/stargazers"><img alt="Stars" src="https://img.shields.io/github/stars/TechnikWeber/OpenShortWave?style=flat&color=yellow"></a>
  <a href="https://github.com/TechnikWeber/OpenShortWave/actions/workflows/ci.yml"><img alt="tests" src="https://img.shields.io/github/actions/workflow/status/TechnikWeber/OpenShortWave/ci.yml?branch=main&label=tests"></a>
  <a href="https://github.com/TechnikWeber/OpenShortWave/actions/workflows/hardware.yml"><img alt="ERC and DRC" src="https://img.shields.io/github/actions/workflow/status/TechnikWeber/OpenShortWave/hardware.yml?branch=main&label=ERC%20%2B%20DRC"></a>
  <img alt="Platform: RP2350 (Pico 2)" src="https://img.shields.io/badge/platform-RP2350%20%28Pico%202%29-blue">
  <img alt="Bands: 80, 40, 20, 10 m" src="https://img.shields.io/badge/bands-80%20%7C%2040%20%7C%2020%20%7C%2010%20m-blue">
  <img alt="Modes: SSB, CW, AM, FM, FT8, FT4, WSPR, SSTV" src="https://img.shields.io/badge/modes-SSB%20%7C%20CW%20%7C%20AM%20%7C%20FM%20%7C%20FT8%20%7C%20FT4%20%7C%20WSPR%20%7C%20SSTV-blue">
  <a href="#license"><img alt="License: CERN-OHL-P / MIT / CC BY" src="https://img.shields.io/badge/license-CERN--OHL--P%20%2F%20MIT%20%2F%20CC%20BY-green"></a>
  <a href="https://hackaday.com/2026/12/08/an-ssb-transceiver-using-polar-modulation/"><img alt="Featured on Hackaday" src="https://img.shields.io/badge/featured%20on-Hackaday-black"></a>
  <a href="https://ko-fi.com/technikweber"><img alt="Support OpenShortWave on Ko-fi" src="https://img.shields.io/badge/Ko--fi-Support_OpenShortWave-FF5E5B?logo=kofi&logoColor=white"></a>
  <a href="https://discord.gg/3g5RCQpu8F"><img alt="Join TechnikWeber on Discord" src="https://img.shields.io/badge/Discord-TechnikWeber-5865F2?logo=discord&amp;logoColor=white"></a>
</p>

<p>
  <b>Try it:</b> &nbsp;
  <a href="https://technikweber.github.io/OpenShortWave/3d/"><b>3D model</b></a> &nbsp;·&nbsp;
  <a href="https://technikweber.github.io/OpenShortWave/sim/"><b>Simulator</b></a> &nbsp;·&nbsp;
  <a href="https://technikweber.github.io/OpenShortWave/flash/"><b>Web flasher</b></a>
  <br>
  <b>Build it:</b> &nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-25w-v0.4"><b>Production data 25 W</b></a> &nbsp;·&nbsp;
  <a href="https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-5w-v0.4"><b>Production data 5 W</b></a> &nbsp;·&nbsp;
  <a href="hardware/CASE.md"><b>Case for a 3D printer</b></a>
  <br>
  <b>Read on:</b> &nbsp;
  <a href="docs/README.md"><b>All documents</b></a> &nbsp;·&nbsp;
  <a href="https://technikweber.github.io/2026/openshortwave-erst-gerechnet-dann-gebaut/"><b>Blog post (German)</b></a> &nbsp;·&nbsp;
  <a href="https://hackaday.com/2026/12/08/an-ssb-transceiver-using-polar-modulation/"><b>Hackaday article</b></a>
</p>

**OpenShortWave is a radio you can build, understand and repair.** Both versions cover 80, 40, 20 and 10 m
and use a Raspberry Pi Pico 2 and an Si5351 synthesizer. The hardware and firmware are open.
Use the radio on its own or over USB.

| 25 W | 5 W |
|---|---|
| [![The 25 W board in its printed case](hardware/osw-25w/images/osw-3d-case.png)](https://technikweber.github.io/OpenShortWave/3d/?case) | [![The 5 W board in its printed case](hardware/osw-5w/images/osw-3d-case.png)](https://technikweber.github.io/OpenShortWave/3d/?board=5w&case) |
| [![The bare 25 W board with its display](hardware/osw-25w/images/osw-3d-display.png)](https://technikweber.github.io/OpenShortWave/3d/) | [![The bare 5 W board with its display](hardware/osw-5w/images/osw-3d-display.png)](https://technikweber.github.io/OpenShortWave/3d/?board=5w) |

*Both boards in their printed case and bare, with every part and the 4″ display. A click turns them in the browser;
[more pictures](docs/06-pictures.md).*

> **Status: designed, simulated and routed, but not built yet.** The riskiest part, the phase of the signal through the
> Si5351, [is measured on the bench](firmware/si5351-quicktest/README.md#the-result) and works. The next step is the
> first 25 W board ([roadmap](docs/05-roadmap.md)).

## Two boards, one radio

The receiver, the display, the controls and the [firmware](firmware/osw/README.md) are the same. The transmitter makes
the difference:

| | [**25 W**](hardware/osw-25w/README.md) | [**5 W**](hardware/osw-5w/README.md) |
|---|---|---|
| Transmitter | a GaN stage for each band, under one heat sink | three BS170 for all bands, no heat sink |
| Transmits on | 80, 40, 20 and 10 m; the first build on 20 and 10 m | 80, 40, 20 and 10 m |
| Supply | 9–16 V; 13.8 V and 5 A for the full 25 W | 9–16 V |
| Size of the board | 280 × 150 mm | 225 × 120 mm |
| Soldering | JLCPCB places 201 small parts; the GaN parts need hot air | JLCPCB places 190 small parts; the easier one to build |
| Parts to buy for one, without VAT | about 230 €, plus the boards from JLCPCB ([list](hardware/osw-25w/PROCUREMENT.md#the-order-list)) | about 195 €, plus the boards from JLCPCB ([list](hardware/osw-5w/PROCUREMENT.md#the-order-list)) |
| Look inside | [schematic](hardware/osw-25w/osw.pdf), [BOM](hardware/osw-25w/osw-bom.csv), [layout](hardware/osw-25w/LAYOUT.md), [explained](docs/04-the-25w-board.md) | [schematic](hardware/osw-5w/osw.pdf), [BOM](hardware/osw-5w/osw-bom.csv), [layout](hardware/osw-5w/LAYOUT.md) |
| **Production data** | [**release v0.4**](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-25w-v0.4) | [**release v0.4**](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-5w-v0.4) |

A release holds everything for one radio: Gerbers, parts list, the two files for an
[order at JLCPCB](hardware/README.md#ordering-with-assembly-at-jlcpcb), schematic, 3D model and the case. Nothing of it
has been built yet: order a board to build and test along, not as a finished radio.

## On the display

![The screens of the radio, one after the other: receive, transmit, CW, FT8, a picture painted, sent and received in SSTV, the antenna analyser and more](firmware/osw/docs/ui/osw-ui.gif)

Use the touchscreen or the knob and two buttons to switch between SSB, CW, AM and FM.
You can also work FT8 without a PC or draw an SSTV picture on the display and send it. The
[simulator](https://technikweber.github.io/OpenShortWave/sim/) runs the same firmware in the browser, and
[the firmware's page](firmware/osw/README.md#the-display) explains every screen:

![Every screen of the radio on one page](firmware/osw/docs/ui/osw-ui.png)

## Design in one page

**Receiver:** antenna → low-pass → relay → band-pass → Tayloe detector → low-noise op-amps → 24-bit codec → Pico 2.

![Receiver: the chain, and the Tayloe detector enlarged](docs/figures/receiver.svg)

The Tayloe detector is a switch that connects the antenna in turn to four capacitors, each for a quarter of the RF
period. What they hold is the signal, mixed down to audio: two cheap logic chips, nothing to wind. The rest is software.

**Transmitter:** it is *polar*. The firmware splits the SSB signal into its phase and its envelope. The phase goes into
the Si5351, whose square wave switches an efficient class E stage; the envelope sets the supply voltage of that stage.

![Polar transmitter: the receiver measures the radio's own transmitter](docs/figures/polar-block-diagram.svg)

That needs few parts and little power, but it only gets clean with exact timing and a calibration. So a tap at the
antenna jack leads back into the receiver, and the radio measures and corrects its own transmitter, at your antenna too,
while you speak. No lab needed.

Only the output stage differs: the 25 W board has a GaN stage for each band, the 5 W board one stage of three BS170 for
all of them.

- **Bands:** each has its own filters on the board, switched by relays. 11 m is there to listen, with the CB channels 1
  to 80 on the knob; transmitting there is locked by a solder jumper.
- **Modes:** The firmware supports SSB (USB/LSB), CW, AM and FM for both transmit and receive, plus synchronous
  AM reception (SAM). FT8, FT4, WSPR beaconing and SSTV run without a PC. USB audio and CAT let you use
  additional modes with a computer. Try the firmware on the [simulated radio](https://technikweber.github.io/OpenShortWave/sim/).
- **Control:** a 4″ touch display, a knob and two buttons, or over USB, as a sound card with CAT.
- **Parts:** 74-series logic, standard op-amps, second sources; only the GaN transistor comes from a single maker.

[The design, a little longer](docs/07-the-design-a-little-longer.md) ·
[Why polar and not linear?](docs/03-polar-linear-or-hybrid.md) ·
[Every block and every decision](docs/01-architecture.md)

## Computed before it is soldered

| Question | Answer |
|---|---|
| How clean is the signal? | two-tone IMD3 of −43 dBc into 50 Ω and −41 dBc into SWR 2, where the radio [follows the antenna](firmware/osw/README.md#the-calibration-follows-the-antenna); the QMX measures −34 dBc |
| How strong? | 25 W on every band, at 80–91 % drain efficiency; 5 W with the small board |
| How sensitive is the receiver? | noise figure 14–17 dB at the antenna |
| What if the antenna falls off? | the firmware switches off after about 35 µs, before the transistor gets too hot |

Heat, harmonics, every coil, even the bending of the board: [all calculations with their diagrams](sim/README.md), and
anyone can run them again.

## Where to start

- **An evening and a breadboard:** the [Si5351 quick test](firmware/si5351-quicktest/README.md) shows whether your
  Si5351 module can do it. A Pico 2, a module and a few resistors, firmware from the
  [web flasher](https://technikweber.github.io/OpenShortWave/flash/).
- **No hardware:** the [simulator](https://technikweber.github.io/OpenShortWave/sim/) runs the firmware in the browser.
- **A whole radio:** [order the board](hardware/README.md#ordering-with-assembly-at-jlcpcb),
  [wind the toroids](hardware/WINDING.md), [print the case](hardware/CASE.md).
- **A good eye:** both boards look for reviewers ([25 W](hardware/osw-25w/REVIEW.md), [5 W](hardware/osw-5w/REVIEW.md)).
  Comments are worth more than code right now: open an
  [issue](https://github.com/TechnikWeber/OpenShortWave/issues/new/choose), or read
  [how to contribute](CONTRIBUTING.md).

## Why this exists

The uSDX, the (tr)uSDX and the QRP Labs QMX showed that a small polar SSB transceiver works, and that it can be cheap.
But the firmware of the QMX is closed, and the (tr)uSDX allows no derivatives. OpenShortWave wants to be the one people
can fork: permissive licences, parts that stay available for years, a radio that calibrates itself, and a calculation
behind every decision.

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
firmware and the PCB.

Thanks to Jenny List for the
[article on Hackaday](https://hackaday.com/2026/12/08/an-ssb-transceiver-using-polar-modulation/) ("perhaps one to
watch"), and to its readers, who pointed to Meinzer, Vasić and the Polar Explorer.

## Community and support

Ask questions, suggest changes or share your experiments in
[GitHub Discussions](https://github.com/TechnikWeber/OpenShortWave/discussions).

If you'd like to help cover prototype PCBs and components, you can
[buy me a coffee on Ko-fi](https://ko-fi.com/technikweber).
[More ways to support OpenShortWave](DONATE.md).

73 de Philipp, DL4PW

## License

Hardware [CERN-OHL-P-2.0](hardware/LICENSE) · firmware, simulation and tools [MIT](LICENSE) · documents and figures
[CC BY 4.0](docs/LICENSE). The libraries and fonts in the firmware and on the web pages have permissive licences of
their own: [THIRD_PARTY_NOTICES.txt](THIRD_PARTY_NOTICES.txt), [three.js](web/3d/lib/three/LICENSE). The data sheets in
[`hardware/datasheets/`](hardware/datasheets/) belong to their makers.

## Disclaimer

OpenShortWave is a research project; its numbers come from simulations, partly with assumed data. Transmitting needs an
amateur radio licence. Responsibility for lawful operation, including the limits for spurious emissions, remains with
the operator.
