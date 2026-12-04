# Hardware

**Development board v0.1: schematic draft and prepared PCB of 4 December 2026.** Every section of the radio is
drawn and the electrical rules check passes. The connections were checked against the design description. The
class E stage and the envelope filter are simulated with their component values ([sim/pa](../sim/pa/README.md)).
The PCB is placed but not routed yet. The values are first cuts and nobody has reviewed the schematic yet. Do not
order anything from it.

<p>
  <a href="osw-devboard/osw-devboard.pdf"><b>Schematic (PDF)</b></a> &nbsp;·&nbsp;
  <a href="LAYOUT.md"><b>Layout guide</b></a> &nbsp;·&nbsp;
  <a href="#bill-of-materials"><b>BOM</b></a> &nbsp;·&nbsp;
  <a href="#libraries"><b>Libraries</b></a> &nbsp;·&nbsp;
  <a href="#open-points"><b>Open points</b></a>
</p>

![3D view of the placed board](images/devboard-3d.png)

The 3D view still shows the connectors, the encoder and the shield can planned before the switch to Würth parts.
The new footprints of the BNC jack, the encoder and the screw terminal have no 3D models yet.

## Open it

1. Install KiCad 10 or newer.
2. Clone the repository.
3. Open `hardware/osw-devboard/osw-devboard.kicad_pro`.

No library setup is needed. Every part comes from KiCad's standard libraries or from the project library in
[`lib/`](lib/), which the project registers itself.

If you don't have KiCad, read the [PDF](osw-devboard/osw-devboard.pdf). After a change, export it again with
File → Plot in the schematic editor, or with `kicad-cli sch export pdf`.

## Sheets

| Sheet | Content |
|---|---|
| Power | Input 9–16 V with polyfuse, reverse-polarity diode and TVS. 5 V linear regulator, with a buck converter as an assembly option (not fitted). Analog LDOs for +5VA and +3.3VA |
| MCU | Raspberry Pi Pico 2, I²C port expander (TCA9555), housekeeping ADC (ADS1115) for PA current, input voltage, PA temperature and envelope voltage |
| Synthesizer | Si5351A with a 25 MHz TCXO, or a crystal as the alternative |
| Receiver | 20 m band-pass with diode clamp, Tayloe detector with a Johnson-counter divider, I/Q difference amplifiers |
| Codec | PCM3060: 24-bit ADC for receive I/Q, DAC for the hybrid option |
| Hybrid | Hybrid option: DAC buffers, QSE with its own divider, limiter. J601 brings the QSE signal out for a linear PA (not fitted) |
| Envelope | Envelope modulator: synchronous buck converter, 4th-order LC filter, current sense |
| PA | Drive selector (Si5351 or limiter), 74ACT244 gate drive, class E stage with 3 × BS170, temperature sensor |
| RF out | T/R relay, 7th-order low-pass filter, Bruene coupler, measurement tap for the self-calibration |
| Front | Encoder, two buttons, OLED connector, microphone with PTT, key jack, headphones |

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

## Libraries

What this project does:

- **KiCad's standard libraries come first.** Almost every part uses a symbol and footprint that ship with KiCad.
- **The project library [`lib/`](lib/) holds the rest:**
  - `osw.kicad_sym` has four symbols:
    - `RaspberryPi_Pico_2`, a copy of the Pico symbol (the Pico 2 has the same pinout);
    - `LT6231`, with the standard dual op-amp pinout;
    - `TCXO_4pin`, a 3.2 × 2.5 mm TCXO whose pin 1 is N/C or VC;
    - the `+VIN` power symbol.
  - `osw.pretty` has six footprints:
    - `L_Toroid_T37_Horizontal`, `L_Toroid_FT50_Horizontal` and `T_Toroid_FT37_Coupler` for the toroids;
    - `BNC_Wurth_60711002241501_Horizontal`, `RotaryEncoder_Wurth_WS-ENTV-Switch_Vertical_H20mm` and
      `TerminalBlock_Wuerth_691253510002_1x02_P5.08mm_Horizontal`, drawn from the Würth datasheets.
  - The project registers both in its own `sym-lib-table` and `fp-lib-table`, as `${KIPRJMOD}/../lib/...`. That
    path works wherever the repository is cloned. Nothing has to go into the global library tables.
- **The project files keep copies.** The schematic stores a copy of every symbol it uses, and the board stores
  every footprint. The project therefore opens complete even if a library changes or is missing. Taking a library
  change into the project is a deliberate step: Tools → Update Symbols from Library, or Update Footprints from
  Library.

When you add a part:

- **Not in KiCad's libraries?** Put it into `lib/` with Save As in the Symbol Editor or the Footprint Editor, and
  choose the library `osw`. Never point the project at a personal or global library: nobody else has it.
- **3D models** go into `lib/osw.3dshapes/` and are referenced as `${KIPRJMOD}/../lib/osw.3dshapes/...`.
- **Name parts after what they are** (package, size, pin count), like KiCad's own libraries.

## Bill of materials

[`osw-devboard/osw-devboard-bom.csv`](osw-devboard/osw-devboard-bom.csv) lists every part, grouped by value and
part number. The sources are fields of each symbol:

- **Manufacturer, MPN:** the first source. Würth Elektronik wherever they make the part: resistors, ceramic and
  electrolytic capacitors, inductors and ferrite beads, connectors, switches, the shield can and the TVS diode.
- **Manufacturer 2, MPN 2:** a second source where the part is specific, such as the part planned before the switch
  to Würth, or the Amidon name of a core.
- **No MPN:** any part that matches the Value field fits. For a resistor or capacitor that means a value Würth does
  not make in that size and rating, such as C806 (130 pF C0G, 200 V). ICs, transistors, diodes and the relay carry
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

Four layers, 180 × 120 mm, all parts placed in functional groups, net classes and design rules set up, not routed.
The [layout guide](LAYOUT.md) explains the floor plan, the stack-up and the rules, and where the layout is
critical: above all the isolation of the limiter input from the PA (≥ 63 dB at 5 W), the class E stage, the envelope
buck and the clock lines.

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
| `gen.py` | created the project, the project library and its first footprints |
| `design.py` | plain-text list of every part and connection, with the notes of each sheet |
| `sheets.py` | where each part and wire goes on its sheet |
| `redraw.py` | draws the sheets from both; `--lint` lists estimated overlaps |
| `check.py` | compares the netlist that KiCad exports with `design.py`: 146 nets, no difference |
| `board.py` | prepared the PCB: outline, stack-up, net classes, rules, zones, placement |
| `floorplan.py` | draws the floor plan figure of the layout guide |
| `footprints.py` | draws the FT50 core and the Würth BNC jack, encoder and screw terminal from their datasheets |

From now on the KiCad files are the source. The scripts refuse to overwrite files that were edited in KiCad.

## Open points

Before ordering:

1. **Relay:** check the isolation of the G6K-2 at 14 MHz, while the receiver hangs on the measurement tap during
   transmit.
2. **Footprints drawn from datasheets:** the toroids and the Würth BNC jack, encoder and screw terminal. Print
   them at 1:1 and put the parts on them.
3. **Review:** nobody has checked the schematic yet.

On the board:

1. **Isolation of the limiter input:** the layout follows the rules in [LAYOUT.md](LAYOUT.md). Measure the actual
   coupling and its phase ([report §4.10](../docs/02-polar-simulation.md)).
2. **Class E stage:** tune L802 to the output power and measure AM-AM and AM-PM through the receiver.
3. **Buck option:** if U102 gets fitted for efficiency tests, measure its harmonics on 20 m.
4. **Codec:** the PCM3060 runs at 96 kS/s with shared clocks. Running the DAC at 192 kS/s needs separate DAC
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
- **Class E stage and envelope filter:** simulated with their component values, 6.0 W at 82.5 % drain
  efficiency. The envelope filter was retuned for the simulated load of 20 Ω ([sim/pa](../sim/pa/README.md)).

Licence: [CERN-OHL-P-2.0](LICENSE), a permissive open hardware licence.
