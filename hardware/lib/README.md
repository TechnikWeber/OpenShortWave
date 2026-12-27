# The project library

What the two boards need besides KiCad's own libraries:

- **KiCad's standard libraries come first.** Almost every part uses a symbol and footprint that ship with KiCad.
- **`osw.kicad_sym` has thirteen symbols:**
  - `RaspberryPi_Pico_2`, a copy of the Pico symbol (the Pico 2 has the same pinout);
  - `LT6231`, with the standard dual op-amp pinout;
  - `TCXO_4pin`, a four-pad TCXO whose pin 1 is N/C or VC;
  - `LM4871`, `LM63610`, `TCA4307`, `TBD62083A`, `UCC27282` and `EPC2052`, which KiCad's libraries do not have; the
    TBD62083A is a copy of the ULN2803A, whose pins it shares; the EPC2052 has a pin SK of its own for the source bump
    next to the gate, the Kelvin source of the driver;
  - `TCA9555PWR_ID`, the TCA9555 with P00, P01 and P15 as inputs, for the board ID at U203;
  - the power symbols `+VIN`, `+5VF` and `+3V3F`.

  [`tools/schgen/symbols.py`](../tools/schgen/symbols.py) writes most of them.
- **`osw.pretty` has 20 footprints,** which [`tools/schgen/footprints.py`](../tools/schgen/footprints.py) draws or
  adapts:
  - `L_Toroid_T68_Vertical` and `T_Toroid_FT37_Coupler_Vertical` for the toroids that stand on both boards;
    `L_Toroid_T37_Vertical` and `L_Toroid_T50_Vertical` (T50 and FT50 cores) for those of the 5 W board;
    `L_Toroid_T106_Horizontal` for the series inductors of the 25 W board, which lie flat with both winding ends side
    by side at the gap of the winding;
  - `EPC2052`, the land pattern of the die after EPC's data sheet; `Heatsink_Fischer_SK04_37.5mm`, the outline of the
    heat sink on the silkscreen and the fabrication layer, without copper or courtyard, so that the flat parts under it
    pass the DRC; `Mounting_Wuerth_WA-SMST-3.3mm_H1mm_GND`, KiCad's footprint of the WA-SMST spacer with its pad on GND
    (all three 25 W board);
  - `C_0402_1005Metric_NoOutline`, `R_0603_1608Metric_NoOutline` and
    `Texas_DSBGA-6_0.855x1.255mm_Layout2x3_P0.4mm_LevelC_NoOutline`, KiCad's footprints without the outline on the
    silkscreen, for the gate loops of the 25 W board, whose parts stand 0.15 to 0.2 mm apart;
  - `Relay_DPDT_Omron_G6K-2P-Y_Pad1.6mm`, KiCad's footprint of the G6K-2P-Y with contact pads of 1.6 mm instead of
    1.7 mm, so that 0.6 mm stay between them for the net class RF_PWR (K901);
  - `BNC_Wurth_60711002241501_Horizontal`, `RotaryEncoder_Wurth_WS-ENTV-Switch_Vertical_H20mm` and
    `TerminalBlock_Wuerth_691214110002_1x02_P3.50mm_Horizontal`, drawn from the Würth datasheets;
  - `Samtec_ESW-114-23-x-S_1x14_P2.54mm_Vertical`, the elevated display socket, drawn from the Samtec drawing and its
    recommended PCB layout;
  - `Oscillator_SMD_IQD_IQXT-602-4Pin_2.0x1.6mm`, the 2.0 × 1.6 mm TCXO of v0.1, drawn from the
    [IQD datasheet](../datasheets/830410004801_IQXT-602.pdf); neither board uses it;
  - `Jack_3.5mm_CUI_SJ1-3523N_Horizontal`, `Jack_3.5mm_CUI_SJ1-3524N_Horizontal` and
    `BarrelJack_Wuerth_6941xx301002`, copies of the KiCad footprints of the jacks that reach over the board edge. Their
    silkscreen ends 0.25 mm inside the edge and beside the notch of the 3.5 mm jacks; the body beyond the edge stays on
    F.Fab.
- **`osw.3dshapes` has the 3D models** of these footprints (the toroids with their windings, Würth STEP models,
  simple models of the other parts), of the library footprints that KiCad has no model for, and of the display module
  and its standoffs ([README](osw.3dshapes/README.md)).
- **`kicad-3dmodels` holds copies of the KiCad 3D models** the boards use ([README](kicad-3dmodels/README.md)), so the
  3D view needs no KiCad 3D library.

Each project registers the library in its own `sym-lib-table` and `fp-lib-table`, as `${KIPRJMOD}/../lib/...`. That path
works wherever the repository is cloned. Nothing has to go into the global library tables.

**The project files keep copies.** The schematic stores a copy of every symbol it uses, and the board stores every
footprint. A project therefore opens complete even if a library changes or is missing. Taking a library change into a
project is a deliberate step: Tools → Update Symbols from Library, or Update Footprints from Library.

## When you add a part

- **Not in KiCad's libraries?** Put it into this folder with Save As in the Symbol Editor or the Footprint Editor, and
  choose the library `osw`. Never point the project at a personal or global library: nobody else has it.
- **3D models** go into `osw.3dshapes/` (own parts) or `kicad-3dmodels/` (a copy of the KiCad model) and are referenced
  as `${KIPRJMOD}/../lib/...`.
- **Name parts after what they are** (package, size, pin count), like KiCad's own libraries.
