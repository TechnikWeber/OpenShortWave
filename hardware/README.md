# Hardware

**Development board v0.1: schematic draft of 3 December 2026.** Every section of the radio is drawn and the
electrical rules check passes. The connections were checked against the design description. The values are first
cuts and nobody has reviewed the schematic yet. There is no PCB yet. Do not order anything from it.

<p>
  <a href="osw-devboard/osw-devboard.pdf"><b>Schematic (PDF)</b></a> &nbsp;·&nbsp;
  <a href="#libraries"><b>Libraries</b></a> &nbsp;·&nbsp;
  <a href="#open-points-before-the-layout"><b>Open points</b></a>
</p>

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
| Power | Input 9–16 V with polyfuse, reverse-polarity diode and TVS. 5 V buck converter, with a linear regulator as an assembly option. Analog LDOs for +5VA and +3.3VA |
| MCU | Raspberry Pi Pico 2, I²C port expander (TCA9555), housekeeping ADC (ADS1115) for PA current, input voltage, PA temperature and envelope voltage |
| Synthesizer | Si5351A with a 25 MHz TCXO, or a crystal as the alternative |
| Receiver | 20 m band-pass with diode clamp, Tayloe detector with a Johnson-counter divider, I/Q difference amplifiers |
| Codec | PCM3060: 24-bit ADC for receive I/Q, DAC for the hybrid option |
| Hybrid | Hybrid option: DAC buffers, QSE with its own divider, limiter. J3 brings the QSE signal out for a linear PA (not fitted) |
| Envelope | Envelope modulator: synchronous buck converter, 4th-order LC filter, current sense |
| PA | Drive selector (Si5351 or limiter), 74ACT244 gate drive, class E stage with 3 × BS170, temperature sensor |
| RF out | T/R relay, 7th-order low-pass filter, Bruene coupler, measurement tap for the self-calibration |
| Front | Encoder, two buttons, OLED connector, microphone with PTT, key jack, headphones |

How to read it:

- **Signals between sheets** run through sheet pins. The net label next to each pin on the overview names the
  signal.
- **Power rails are global**:
  - `+VIN`: protected input;
  - `+5V`: buck converter;
  - `+5VA` and `+3.3VA`: analog LDOs;
  - `+3V3`: the Pico's own regulator.
- **Names ending in `_N`** are active low.
- **Parts that are not fitted** are marked DNP. They stay off the BOM.
- **Notes on each sheet** explain the choices. The [architecture](../docs/01-architecture.md) and the
  [simulation report](../docs/02-polar-simulation.md) give the reasons behind them.

## Libraries

What this project does:

- **KiCad's standard libraries come first.** Almost every part uses a symbol and footprint that ship with KiCad.
- **The project library [`lib/`](lib/) holds the rest:**
  - `osw.kicad_sym` has three symbols:
    - `RaspberryPi_Pico_2`, a copy of the Pico symbol (the Pico 2 has the same pinout);
    - `LT6231`, with the standard dual op-amp pinout;
    - the `+VIN` power symbol.
  - `osw.pretty` has two footprints: `L_Toroid_T37_Horizontal` and `T_Toroid_FT37_Coupler`.
  - The project registers both in its own `sym-lib-table` and `fp-lib-table`, as `${KIPRJMOD}/../lib/...`. That
    path works wherever the repository is cloned. Nothing has to go into the global library tables.
- **The project files keep copies.** The schematic stores a copy of every symbol it uses, and the board will store
  every footprint. The project therefore opens complete even if a library changes or is missing. Taking a library
  change into the project is a deliberate step: Tools → Update Symbols from Library, or Update Footprints from
  Library.

When you add a part:

- **Not in KiCad's libraries?** Put it into `lib/` with Save As in the Symbol Editor or the Footprint Editor, and
  choose the library `osw`. Never point the project at a personal or global library: nobody else has it.
- **3D models** go into `lib/osw.3dshapes/` and are referenced as `${KIPRJMOD}/../lib/osw.3dshapes/...`.
- **Name parts after what they are** (package, size, pin count), like KiCad's own libraries.

## Checks

- **Electrical rules check:**

  ```sh
  kicad-cli sch erc --severity-all hardware/osw-devboard/osw-devboard.kicad_sch
  ```

  The workflow [`hardware.yml`](../.github/workflows/hardware.yml) runs it on every push that touches
  `hardware/`, and exports the PDF as an artifact.
- **How the draft was made:** a script generated the first version from
  [`tools/schgen/design.py`](tools/schgen/design.py), a plain-text list of every part and connection.
  `tools/schgen/check.py` then compared the netlist that KiCad exports with that list: 143 nets, no difference.
  From now on the KiCad files are the source. `gen.py` refuses to overwrite them.

## Open points before the layout

1. **TLV3501:** check the SHDN polarity. The draft assumes high means shutdown.
2. **TCXO:** pin 1 is VC, EN or NC depending on the part (R15 and R16 on the Synthesizer sheet).
3. **Buck converter:** its 1.1 MHz harmonics land near 14 MHz. Measure them. The linear regulator U2 with JP1 is
   the fallback.
4. **Class E stage and envelope filter:** the values are first cuts. Simulate them together with the RF choke.
5. **Codec:** the PCM3060 runs at 96 kS/s with shared clocks. Running the DAC at 192 kS/s needs separate DAC
   clocks, which means two more GPIOs (v0.2).
6. **Relay:** check the isolation of the G6K-2 at 14 MHz, while the receiver hangs on the measurement tap during
   transmit.
7. **Toroid footprints:** compare them with wound parts.
8. **Layout:** the limiter input needs ≥ 63 dB isolation from the PA output at 5 W
   ([report §4.10](../docs/02-polar-simulation.md)).

Licence: [CERN-OHL-P-2.0](LICENSE), a permissive open hardware licence.
