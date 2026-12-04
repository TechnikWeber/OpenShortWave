# Hardware

**Development board v0.1: schematic draft and prepared PCB of 4 December 2026.** Every section of the radio is
drawn for 80, 40, 20 and 10 m, and the electrical rules check passes. The first boards are fitted for 20 and
10 m; the parts of 80 and 40 m are placed and marked DNP ([bands](#bands)). The connections were checked against the
design description. The class E stage of every band, the band filters and the envelope filter are simulated with
their component values ([sim/pa](../sim/pa/README.md), [sim/filters](../sim/filters/README.md)). The PCB is placed
but not routed yet. The values are first cuts and nobody has reviewed the schematic yet. Do not order anything
from it.

<p>
  <a href="osw-devboard/osw-devboard.pdf"><b>Schematic (PDF)</b></a> &nbsp;·&nbsp;
  <a href="LAYOUT.md"><b>Layout guide</b></a> &nbsp;·&nbsp;
  <a href="#bands"><b>Bands</b></a> &nbsp;·&nbsp;
  <a href="#bill-of-materials"><b>BOM</b></a> &nbsp;·&nbsp;
  <a href="#libraries"><b>Libraries</b></a> &nbsp;·&nbsp;
  <a href="#open-points"><b>Open points</b></a>
</p>

![3D view of the placed board](images/devboard-3d.png)

The 3D view shows v0.1 as it is fitted, with 20 and 10 m; KiCad leaves out the parts marked DNP. With all four
bands fitted:

![3D view with all four bands fitted](images/devboard-3d-allbands.png)

All toroids stand on the board. Every 3D model is in the repository, so the 3D viewer shows the whole board from a
fresh clone ([Libraries](#libraries)).

## Open it

1. Install KiCad 10 or newer.
2. Clone the repository.
3. Open `hardware/osw-devboard/osw-devboard.kicad_pro`.

No library setup is needed. Every part comes from KiCad's standard libraries or from the project library in
[`lib/`](lib/), which the project registers itself. The 3D models are in `lib/` as well.

If you don't have KiCad, read the [PDF](osw-devboard/osw-devboard.pdf). After a change, export it again with
File → Plot in the schematic editor, or with `kicad-cli sch export pdf`.

## Sheets

| Sheet | Content |
|---|---|
| Power | Input 9–16 V with polyfuse, reverse-polarity diode and TVS. 5 V linear regulator, with a buck converter as an assembly option (not fitted). Analog LDOs for +5VA and +3.3VA |
| MCU | Raspberry Pi Pico 2, I²C port expander (TCA9555), housekeeping ADC (ADS1115) for PA current, input voltage, PA temperature and envelope voltage. Relay driver ULN2803A for the band relays, 11 m transmit lock JP203 |
| Synthesizer | Si5351A with a 25 MHz TCXO, or a crystal as the alternative |
| Receiver | Diode clamp behind the band-pass bank, Tayloe detector with a Johnson-counter divider, I/Q difference amplifiers |
| Codec | PCM3060: 24-bit ADC for receive I/Q, DAC for the hybrid option |
| Hybrid | Hybrid option: DAC buffers, QSE with its own divider, limiter. J601 brings the QSE signal out for a linear PA (not fitted) |
| Envelope | Envelope modulator: synchronous buck converter, 4th-order LC filter, current sense |
| PA | Drive selector (Si5351 or limiter), 74ACT244 gate drive, class E stage with 3 × BS170 and the shunt capacitor C805 shared by all bands, temperature sensor |
| RF out | T/R relay, Bruene coupler, measurement tap for the self-calibration |
| Front | Encoder, two buttons, OLED connector, microphone with PTT, key jack, headphones |
| PA networks | Class E network of each band behind its relay K11x1: shunt C, series C, series L on a T68-6, output C |
| Low-pass | 7th-order Chebyshev low-pass of each band behind its relay K12x1, in the transmit and the receive path |
| Band-pass | Receive band-pass of each band behind its relay K13x1; the 10 m filter also covers 11 m |

How to read it:

- **Signals between sheets** run through sheet pins. The net label next to each pin on the overview names the
  signal.
- **Power rails are global**:
  - `+VIN`: protected input;
  - `+5V`: linear regulator (or the buck option);
  - `+5VA` and `+3.3VA`: analog LDOs;
  - `+3V3`: the Pico's own regulator.
- **Names ending in `_N`** are active low.
- **Parts that are not fitted** are marked DNP. The BOM lists them in rows of their own, marked DNP.
- **Notes on each sheet** explain the choices. The [architecture](../docs/01-architecture.md) and the
  [simulation report](../docs/02-polar-simulation.md) give the reasons behind them.

## Bands

| Band | Relays | Fitted on v0.1 | Class E network | Low-pass cut-off |
|---|---|---|---|---|
| 80 m (3.5–3.8 MHz) | K1101, K1201, K1301 | no | f0 3.80 MHz, L1101 22 turns on T68-6 | 4.45 MHz, T50-2 |
| 40 m (7.0–7.2 MHz) | K1111, K1211, K1311 | no | f0 7.15 MHz, L1111 17 turns | 8.1 MHz, T37-6 |
| 20 m (14.0–14.35 MHz) | K1121, K1221, K1321 | **yes** | f0 14.26 MHz, L1121 14 turns | 17 MHz, T37-6 |
| 10 m (28.0–29.7 MHz) | K1131, K1231, K1331 | **yes** | f0 29.7 MHz, L1131 9 turns | 33 MHz, T37-6 |
| 11 m (26.965–27.405 MHz) | those of 10 m | receive only | 10 m network, transmit locked | 10 m filters |

- **Switching:** the TCA9555 drives a ULN2803A, which switches monostable G6K-2 relays. BAND80…BAND10 select the
  low-pass and the band-pass of a band, in transmit and receive. PAN80…PAN10 connect the class E network of a band
  to the drain and are energised only while transmitting.
- **No hot switching:** the firmware switches relays only while PA_EN_N is high, so the PA is off. R205 holds it
  off from reset until the firmware runs. For transmit: band relays set, K901 and PAN of the band on, wait for the
  contacts to settle (G6K-2: 3 ms), then the PA on. Back to receive in the reverse order.
- **11 m transmit lock:** JP203 ties TX11_EN to ground, and the firmware refuses to transmit on 11 m. Where 27 MHz
  is allowed, or for tests into a dummy load: cut JP203 (it can be soldered closed again), and enable 11 m in the
  firmware settings as well. The 10 m network gives 5.8 W there ([sim/pa](../sim/pa/README.md)).
- **SWR and heat:** the firmware keeps V_ENV ≤ 11 V and the drain peak ≤ 54 V, 90 % of the 60 V of the BS170.
  Full power goes into an SWR of up to 2.0 on 80 m, 1.8 on 20 m, 1.4 on 10 m and 1.3 on 40 m; above that V_ENV
  goes down in proportion, above SWR 3 to ≈ 1 W. A second limit holds the measured stage loss (supply power minus
  output power) at ≤ 1.5 W on average, 0.5 W per transistor. SSB never reaches it, a long carrier into a mismatch
  does. The transistors need no heat sink ([sim/pa](../sim/pa/README.md#heat-and-the-firmware-limits)).
- **Fitting another band:** its three relays, its network, low-pass and band-pass. Then tune its L11x1 to 5 W at
  V_ENV = 11 V across the band by spreading the turns.

## Libraries

What this project does:

- **KiCad's standard libraries come first.** Almost every part uses a symbol and footprint that ship with KiCad.
- **The project library [`lib/`](lib/) holds the rest:**
  - `osw.kicad_sym` has four symbols:
    - `RaspberryPi_Pico_2`, a copy of the Pico symbol (the Pico 2 has the same pinout);
    - `LT6231`, with the standard dual op-amp pinout;
    - `TCXO_4pin`, a 3.2 × 2.5 mm TCXO whose pin 1 is N/C or VC;
    - the `+VIN` power symbol.
  - `osw.pretty` has seven footprints:
    - `L_Toroid_T37_Vertical`, `L_Toroid_T50_Vertical` (T50 and FT50 cores), `L_Toroid_T68_Vertical` and
      `T_Toroid_FT37_Coupler_Vertical` for the toroids, which stand on the board;
    - `BNC_Wurth_60711002241501_Horizontal`, `RotaryEncoder_Wurth_WS-ENTV-Switch_Vertical_H20mm` and
      `TerminalBlock_Wuerth_691253510002_1x02_P5.08mm_Horizontal`, drawn from the Würth datasheets.
  - `osw.3dshapes` has the 3D models of these footprints (the toroids with their windings, Würth STEP models) and
    of the five library footprints that KiCad has no model for ([README](lib/osw.3dshapes/README.md)).
  - `kicad-3dmodels` holds copies of the KiCad 3D models the board uses ([README](lib/kicad-3dmodels/README.md)),
    so the 3D view needs no KiCad 3D library.
  - The project registers both in its own `sym-lib-table` and `fp-lib-table`, as `${KIPRJMOD}/../lib/...`. That
    path works wherever the repository is cloned. Nothing has to go into the global library tables.
- **The project files keep copies.** The schematic stores a copy of every symbol it uses, and the board stores
  every footprint. The project therefore opens complete even if a library changes or is missing. Taking a library
  change into the project is a deliberate step: Tools → Update Symbols from Library, or Update Footprints from
  Library.

When you add a part:

- **Not in KiCad's libraries?** Put it into `lib/` with Save As in the Symbol Editor or the Footprint Editor, and
  choose the library `osw`. Never point the project at a personal or global library: nobody else has it.
- **3D models** go into `lib/osw.3dshapes/` (own parts) or `lib/kicad-3dmodels/` (a copy of the KiCad model) and
  are referenced as `${KIPRJMOD}/../lib/...`.
- **Name parts after what they are** (package, size, pin count), like KiCad's own libraries.

## Bill of materials

[`osw-devboard/osw-devboard-bom.csv`](osw-devboard/osw-devboard-bom.csv) lists every part, grouped by value and
part number. The sources are fields of each symbol:

- **Manufacturer, MPN:** the first source. Würth Elektronik wherever they make the part: resistors, ceramic and
  electrolytic capacitors, inductors and ferrite beads, connectors, switches, the shield can and the TVS diode.
- **Manufacturer 2, MPN 2:** a second source where the part is specific, such as the part planned before the switch
  to Würth, or the Amidon name of a core.
- **No MPN:** any part that matches the Value field fits. For a resistor or capacitor that means a value Würth does
  not make in that size and rating, such as C805 (6.8 pF C0G, 200 V). ICs, transistors, diodes and the relay carry
  their part name as the Value.

The toroid cores are not from Würth. Würth has no counterpart for the iron-powder and #61 cores, so T901 stays an
FT37-43 as well: all cores come from Micrometals/Amidon and Fair-Rite, the sources the winding data refer to.

Export it again after a change:

```sh
kicad-cli sch export bom -o hardware/osw-devboard/osw-devboard-bom.csv \
  --fields 'Reference,Value,Footprint,${QUANTITY},Manufacturer,MPN,Manufacturer 2,MPN 2,${DNP}' \
  --labels 'Reference,Value,Footprint,Qty,Manufacturer,MPN,Manufacturer 2,MPN 2,DNP' \
  --group-by 'Value,Footprint,MPN,${DNP}' --ref-range-delimiter '' hardware/osw-devboard/osw-devboard.kicad_sch
```

## PCB

Four layers, 225 × 120 mm, all parts placed in functional groups, net classes and design rules set up, not routed.
The [layout guide](LAYOUT.md) explains the floor plan, the stack-up and the rules, and where the layout is
critical: above all the isolation of the limiter input from the PA (≥ 63 dB at 5 W), the drain node with the four
band relays, the low-pass bank, the envelope buck and the clock lines.

## Checks

- **Electrical rules check:**

  ```sh
  kicad-cli sch erc --severity-all hardware/osw-devboard/osw-devboard.kicad_sch
  ```

- **Design rules check of the board,** with parity against the schematic:

  ```sh
  kicad-cli pcb drc --schematic-parity --severity-all hardware/osw-devboard/osw-devboard.kicad_pcb
  ```

- The workflow [`hardware.yml`](../.github/workflows/hardware.yml) runs both on every push that touches
  `hardware/`. ERC errors and warnings fail it, and so do DRC errors and parity differences. Unconnected nets are
  only counted while the board is not routed. The schematic PDF comes out as an artifact.

## How the draft was made

Scripts in [`tools/schgen/`](tools/schgen/) generated the first version:

| File | What it does |
|---|---|
| `gen.py` | created the project and the project library; the footprints come from `footprints.py` |
| `design.py` | plain-text list of every part and connection, with the notes of each sheet |
| `sheets.py` | where each part and wire goes on its sheet |
| `redraw.py` | draws the sheets from both; `--lint` lists estimated overlaps |
| `check.py` | compares the netlist that KiCad exports with `design.py`: 199 nets, no difference |
| `board.py` | prepared the PCB: outline, stack-up, net classes, rules, zones, placement |
| `floorplan.py` | draws the floor plan figure of the layout guide |
| `footprints.py` | draws the standing toroid footprints and the Würth BNC jack, encoder and screw terminal from their datasheets, and writes the 3D models of `toroid3d.py` and `parts3d.py` |
| `toroid3d.py` | 3D model of every toroid with its own number of turns |
| `parts3d.py` | 3D models of the fuse and the TCXO, which the KiCad library has none for |
| `render3d.py` | the two 3D images: as fitted, and with all bands fitted |

From now on the KiCad files are the source. The scripts refuse to overwrite files that were edited in KiCad.

## Open points

Before ordering:

1. **Relays:** computed from Omron's isolation curve (66 dB at 10 MHz, 50 dB at 56 MHz, ≈ 0.09 pF from contact to
   contact); measure both couplings on the first board. The four low-pass relays add ≈ 0.35 pF across the
   low-pass, within its budget of ≈ 1 pF, so one relay per filter is enough
   ([sim/filters](../sim/filters/README.md#coupling-around-the-low-pass), [LAYOUT.md](LAYOUT.md) spot 7). K901 lets
   the PA output reach the receiver 7–8 dB (20 m) to 1.5–2 dB (10 m) below the measurement tap; that is linear, and
   the calibration takes it in ([sim/filters](../sim/filters/README.md#k901-while-transmitting), spot 9).
2. **Footprints drawn from datasheets:** the standing toroids (T37, T50/FT50, T68, the FT37 coupler) and the
   Würth BNC jack, encoder and screw terminal. Print them at 1:1 and put the parts on them.
3. **Review:** nobody has checked the schematic yet.

On the board:

1. **Isolation of the limiter input:** the layout follows the rules in [LAYOUT.md](LAYOUT.md). Measure the actual
   coupling and its phase ([report §4.10](../docs/02-polar-simulation.md)).
2. **Class E stage:** tune L1121 and L1131 to the output power and measure AM-AM and AM-PM through the receiver.
3. **Drain strays:** measure the capacitance of the drain node. The 10 m network assumes 7 pF; up to 10 pF are
   taken up by leaving C1131 out.
4. **Heat:** a long carrier into a dummy load and into SWR 2; compare the temperature at U803 with the computed
   loss ([sim/pa](../sim/pa/README.md#heat-and-the-firmware-limits)).
5. **Buck option:** if U102 gets fitted for efficiency tests, measure its harmonics on 20 and 10 m.
6. **Codec:** the PCM3060 runs at 96 kS/s with shared clocks. Running the DAC at 192 kS/s needs separate DAC
   clocks, which means two more GPIOs (v0.2).

Resolved:

- **Würth parts:** Würth Elektronik is the first source wherever they make the part, the part planned before the
  second ([BOM](#bill-of-materials)). The RF choke L801 is an FT50-61 with 15 turns instead of an FT37-43: the #43
  material is lossy at 14 MHz and nears saturation at the 0.6 A DC of the PA.
- **RF at the jacks:** 1 nF C0G from each microphone and key line to ground, directly at the jack (C1012–C1015).
- **TLV3501:** SHDN high shuts it down. R610 holds it low, so the limiter runs from power-up.
- **TCXO pin 1:** pin 1 is N/C, VC or an enable input, depending on the part. R306 (not fitted) pulls an enable
  input high, and R307/R308 adapt clipped-sine and CMOS outputs (notes on the Synthesizer sheet).
- **5 V supply:** a linear regulator (U101) by default, because the buck converter's harmonics cover the whole 20 m
  band. The buck (U102, JP101) stays as a not-fitted option.
- **Class E stage and envelope filter:** simulated with their component values on every band: at least 5 W at
  V_ENV = 11 V across 80, 40, 20 and 10 m, at 80–84 % drain efficiency. The envelope filter, retuned for 20 Ω, also
  works with the 16–19 Ω of the band networks ([sim/pa](../sim/pa/README.md)).
- **Bands (4 December 2026):** 80, 40, 20 and 10 m on the board, in a relay-switched bank, instead of plug-in band
  modules: no connectors in the RF path, and fewer sources of error. 11 m is received through the 10 m filters.
  v0.1 is fitted for 20 and 10 m: 10 m is the most demanding band and should be tested first.
- **Standing toroids (4 December 2026):** both winding ends on pads under the core; the board shrank from 250 × 130
  to 225 × 120 mm.
- **One relay per filter:** its contact-to-contact coupling stays within the budget of the low-pass (Open points,
  item 1).
- **Heat and SWR:** no heat sink. The firmware limits the drain peak per band and the average loss of the stage
  ([Bands](#bands)).

Licence: [CERN-OHL-P-2.0](LICENSE), a permissive open hardware licence.
