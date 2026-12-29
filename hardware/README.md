# Hardware

OpenShortWave comes as two boards, KiCad 10 projects both: one with 5 W, one with 25 W. The receiver, the clocks, the
codec, the controls, the display and the [firmware](../firmware/osw/README.md#two-boards) are the same; the
transmitter behind them differs. Both are kept up: a change of a shared circuit goes into each board with its next
revision. CERN-OHL-P-2.0 ([LICENSE](LICENSE)).

| 25 W | 5 W |
|---|---|
| ![The 25 W board in its printed case](osw-25w/images/osw-3d-case.png) | ![The 5 W board in its printed case](osw-5w/images/osw-3d-case.png) |
| ![The bare 25 W board with its display](osw-25w/images/osw-3d-display.png) | ![The bare 5 W board with its display](osw-5w/images/osw-3d-display.png) |

*Both boards in their [printed case](CASE.md) and bare; [more pictures](../docs/06-pictures.md).*

**To build one,** take the files of a [release](#releases): Gerbers, parts lists, the files for
[JLCPCB](#ordering-with-assembly-at-jlcpcb), schematic and case, all of the same board.

## The two boards

| | [5 W board](osw-5w/README.md) | [25 W board](osw-25w/README.md) |
|---|---|---|
| State | v0.4 of 29 December 2026, routed, not built yet. **Do not order v0.2** of 15 December: it has faults that v0.3 corrected ([list](osw-5w/README.md#what-changed-from-v02)) | v0.4 of 29 December 2026, routed, not built yet. The first one to be ordered |
| Transmits | on 80, 40, 20 and 10 m | on 80, 40, 20 and 10 m; the first build on 20 and 10 m |
| Receives | on the same bands and on 11 m | on the same bands and on 11 m |
| Class E stage | one for all bands: three BS170 behind a 74ACT244; a relay joins the network of the band to the drain | one for each band: an EPC2052 (GaN) with an LMG1020; the relay sits behind the network |
| Envelope converter | a UCC27282 with two IRLML0030 in SOT-23 | a UCC27282 with two PSMN7R5-30YLD |
| Cooling | none | a heat sink on the four transistors |
| Supply | 9–16 V | 9–16 V, for 25 W 13.8 V and 5 A |
| Size | 225 × 120 mm | 280 × 150 mm |
| Surface | HASL lead-free | ENIG |
| Parts | 345, of which the first build fits 313 | 409, of which the first build fits 336 |
| Soldering | JLCPCB places 190 parts, the band relays among them, 123 are soldered by hand ([ordering](#ordering-with-assembly-at-jlcpcb)); the finest pitch is 0.5 mm, U107 has a pad underneath (hot air) | the first build: 201 parts at JLCPCB, 135 by hand; besides, eight chip-scale parts that need reflow, four of them in the first build |
| Toroids to wind | 18 ([winding guide](WINDING.md)) | 21, of which the first build needs 17 ([winding guide](WINDING.md)), one of them [with or without a core](WINDING.md#l1131-without-the-t106-17) |
| Documents | [README](osw-5w/README.md), [layout](osw-5w/LAYOUT.md), [build options](osw-5w/BUILD-OPTIONS.md), [procurement](osw-5w/PROCUREMENT.md) | [README](osw-25w/README.md), [layout](osw-25w/LAYOUT.md), [build options](osw-25w/BUILD-OPTIONS.md), [procurement](osw-25w/PROCUREMENT.md) |
| Schematic, parts list | [PDF](osw-5w/osw.pdf), [BOM](osw-5w/osw-bom.csv) | [PDF](osw-25w/osw.pdf), [BOM](osw-25w/osw-bom.csv) |
| Print at 1:1, to put the parts on | [PDF](osw-5w/osw-print-1to1.pdf) | [PDF](osw-25w/osw-print-1to1.pdf) |
| For reviewers: what the board is, its critical points, a walk through it in KiCad | [REVIEW](osw-5w/REVIEW.md) | [REVIEW](osw-25w/REVIEW.md) |
| [Case for a 3D printer](CASE.md), a first draft | [files](osw-5w/case/README.md), [pulled apart](osw-5w/images/osw-3d-case-open.png), [inside](osw-5w/images/osw-case-inside.png), [the knobs](osw-5w/images/osw-case-knobs.png) | [files](osw-25w/case/README.md), [pulled apart](osw-25w/images/osw-3d-case-open.png), [inside](osw-25w/images/osw-case-inside.png), [the knobs](osw-25w/images/osw-case-knobs.png) |
| Pictures | [3D](osw-5w/images/osw-3d-display.png), [layers](osw-5w/images/osw-layers.png), [3D model in the browser](https://technikweber.github.io/OpenShortWave/3d/?board=5w) | [3D](osw-25w/images/osw-3d-display.png), [layers](osw-25w/images/osw-layers.png), [3D model in the browser](https://technikweber.github.io/OpenShortWave/3d/) |

The firmware tells the boards apart by a board ID at the port expander U203 and brings the table and the limits of
the one it finds.

| Folder | What it holds |
|---|---|
| [`osw-5w/`](osw-5w/README.md), [`osw-25w/`](osw-25w/README.md) | the KiCad project of each board (`osw.kicad_pro`) with its documents and images |
| [`lib/`](lib/README.md) | the symbols, footprints and 3D models that KiCad does not bring along; the projects register them themselves |
| [`tools/schgen/`](tools/schgen/README.md) | the scripts: they draw the schematics, check the boards and write their figures and fabrication files |
| [`datasheets/`](datasheets/) | datasheets their makers had not published yet |

## Open it

1. Install KiCad 10 or newer. The files come from KiCad 10.0.8.
2. Clone the repository.
3. Open `hardware/osw-5w/osw.kicad_pro` or `hardware/osw-25w/osw.kicad_pro`.

No library setup is needed. Every part comes from KiCad's standard libraries or from the project library in
[`lib/`](lib/README.md), which the projects register themselves. The 3D models are in `lib/` as well.

If you don't have KiCad, read the PDF of the schematic (table above).

## Shared circuits

The scripts draw both schematics. What the boards share is written once, in
[`tools/schgen/design.py`](tools/schgen/design.py); what only one of them has is in the folder of that board next to
it.

| Sheet | 5 W and 25 W board |
|---|---|
| Synthesizer, Receiver, Codec, Band-pass, MCU, Front | the same circuit |
| Power | the same regulators and front rails; the fuse and the protection against reverse polarity differ |
| Low-pass | the same filter values; T37 and T50 cores with 5 W, T68 cores and 200 V capacitors with 25 W |
| Envelope | the same half bridge with its driver; transistors, filter and current shunt for 1 A or 5 A |
| PA, PA networks, RF out | circuits of their own; the delay at the end of the drive is the same |

A change of a shared circuit is written there as soon as it is decided, and goes into a board with the next revision
of that board. Until then [`boards.py`](tools/schgen/boards.py) lists what the board still lacks (since 28 December 2026
nothing):

```sh
python3 hardware/tools/schgen/boards.py
```

## Working on a board

The routed board is its own source: changes go into its `osw.kicad_pcb`, in KiCad or with the
[router](tools/schgen/README.md#router). The schematic is drawn by the [scripts](tools/schgen/README.md). Close KiCad
before running one of them. Each script takes its board from the command line, `--board 5w` or `--board 25w`.

1. **Schematic changes** go into `design.py` (parts, nets) and `sheets.py` (drawing), into the shared ones or those of
   the board, and `redraw.py` writes the sheets again; it refuses if a sheet was edited in KiCad. In the PCB editor,
   Tools → Update PCB from Schematic (F8) takes the changes over, or without KiCad `update.py`: called alone it lists
   what the board lacks, with `--apply` it takes it over, refills the zones and saves. A new part needs its place there
   (`--apply H9=178,4`), in mm from the rear left corner as in the layout guides; new connections are routed
   afterwards. New turns of a toroid need `footprints.py` first, which draws the model with that winding; F8 keeps the
   old model on the board, `update.py` changes it. Then `fab.py --docs` writes the BOM and the schematic as PDF again.
2. **Do not run the placement generator of the 25 W board** (`osw_25w/placement.py`). It would build the board without
   the routing, so it refuses to overwrite one with moved footprints or tracks; `--force` would throw the routing away.
3. **Before every commit:** refill the zones (Edit → Fill All Zones, `B`) and run the [checks](#checks).
4. **The other board:** does the change concern it too?

## Checks

In the repository, `BOARD` standing for `osw-5w` or `osw-25w`:

- **Electrical rules check:**

  ```sh
  kicad-cli sch erc --severity-all hardware/BOARD/osw.kicad_sch
  ```

- **Design rules check of the board,** with parity against the schematic:

  ```sh
  kicad-cli pcb drc --schematic-parity --severity-all hardware/BOARD/osw.kicad_pcb
  ```

- **Layout check,** what the DRC cannot check: the critical ways against their targets (straight from pad to pad
  until a net has tracks, then its tracks), the distance from the front buck to the receiver mixer, and the heights
  under the display, under the front plate and under the heat sink of the 25 W board. In `hardware/tools/schgen`, with
  KiCad's Python; `--strict` also fails on a way longer than its target, for a routed board:

  ```sh
  python3 layoutcheck.py --board 25w --strict
  ```

- **Schematic against the scripts:** `redraw.py` draws the sheets exactly as they are in the repository, and
  `check.py` compares the netlist that KiCad exports with `design.py`.
- **The printed case** against the board, `case.py --check` ([what it looks at](CASE.md#changing-it)): a moved hole,
  jack or button needs a new case.

The workflow [`hardware.yml`](../.github/workflows/hardware.yml) runs all of them for both boards on every push that
touches `hardware/`. ERC errors and warnings fail it, and so do DRC errors, parity differences, a schematic that
differs from the scripts, the distance from the front buck to the receiver mixer, the heights and a case that no longer
fits. For a routed board (`routed: "true"` in the workflow) unconnected items and a critical way over its target fail it
as well. The PDF of each schematic comes out as an artifact.

## Fabrication files

[`tools/schgen/fab.py`](tools/schgen/fab.py) writes the files for the board house with kicad-cli into the folder `fab`
of the board (in `hardware/tools/schgen`, with KiCad's Python, KiCad closed):

```sh
python3 fab.py --board 25w          # everything below
python3 fab.py --board 25w --docs   # only the BOM and the schematic as PDF, after a change of the schematic
```

- `fab/gerbers/`: the Gerbers of the four copper layers, solder mask, paste, silkscreen and outline (X2, with the
  job file), the drill files (plated and non-plated holes apart) and the drill map;
- `fab/osw-25w-v0.4-gerbers.zip`: the same files in one zip, for the upload, named after the board and the version in
  its revision (`0.4-draft` gives `v0.4`); `fab.py` removes the zip of an earlier revision;
- `fab/osw-pos.csv`: the position file of the fitted parts (mm, both sides, without the DNP parts);
- the parts list `osw-bom.csv`, exported again;
- `fab/osw-25w-v0.4-jlcpcb-bom.csv` and `fab/osw-25w-v0.4-jlcpcb-cpl.csv`: the parts JLCPCB places and their positions,
  [below](#ordering-with-assembly-at-jlcpcb).

kicad-cli runs in English there, whatever the language of the KiCad installed (a temporary KiCad configuration that
sets only the language; the user's own settings stay untouched), so Windows and Linux write the same files. The
repository holds no `fab/` as long as a board is not ordered; its [release](#releases) has the files. Write them again
after every change of the board, and look at them in KiCad's Gerber viewer or the board house's preview before
ordering.

To order a board, upload its zip and choose, at JLCPCB for example:

- **4 layers, 1.6 mm, stack-up JLC04161H-7628:** the track widths are computed for it
  ([stack-up](osw-25w/LAYOUT.md#stack-up-and-layers)); the job file names the same stack-up;
- **the surface finish** of the table above, as in the board setup: the 25 W board needs the flat pads of ENIG for the
  bumps of the EPC2052 and the LMG1020; outer copper 1 oz, inner 0.5 oz (the standard);
- **vias tented** (the Gerbers cover them with solder mask), no via-in-pad filling needed: no via hole lies in an
  SMD pad except the thermal vias in the pads of U101 and U107 and one in the large pad of D101 (5 W board);
- the smallest hole 0.3 mm, the narrowest track and gap 0.15 mm, the slots of the jacks in the drill file:
  all in JLCPCB's standard range;
- the assembly: [the next section](#ordering-with-assembly-at-jlcpcb), or none.

**Cost:** five bare boards of the 5 W version, the smallest order, cost 41 $ at JLCPCB in December 2026, plus 12 $
shipping with Global Standard Direct Line and 15 $ customs for a delivery to Germany, 68 $ in all. The 25 W board is
larger and has ENIG. If the owner orders five, four are to give away: if you want one, [open an
issue](https://github.com/TechnikWeber/OpenShortWave/issues).

### Ordering with assembly at JLCPCB

JLCPCB places the small standard parts and the band relays, 201 parts of the 25 W board and 190 of the 5 W board; the
rest is soldered by hand, with originals from a distributor. The fields of the symbols say which: "Assembly" who places
the part, "LCSC Part #" the number JLCPCB knows it by (the columns of the [parts
list](osw-25w/README.md#bill-of-materials)). From them `fab.py` writes two files for each board:

- `…-jlcpcb-bom.csv`, the parts list, one line for each LCSC number (Comment, Designator, Footprint, JLCPCB Part #);
- `…-jlcpcb-cpl.csv`, the positions (Designator, Mid X, Mid Y, Layer, Rotation). JLCPCB counts the rotation of some
  packages from another position than KiCad: a SOT-23 is turned by 180° and the relay by 270°, as the plugins for KiCad
  do it (`JLCPCB_TURN` in `fab.py`). A package that is not listed there stops the script.

The way of an order:

1. Upload the zip with the Gerbers and choose the options above, then PCB assembly: Economic, the top side, two boards or
   more.
2. Upload the two files.
3. Go through the parts one by one: the part, its stock, its class. Only the class Extended costs a fee for each type;
   most of the resistors and capacitors are Basic or Preferred. Another part has to have the same value, size and
   tolerance and at least the same voltage. **Never take an X7R capacitor in place of a C0G one:** the description of the
   part names the dielectric.
4. Look at the preview of the placement: pin 1 of the relays, the three SOT-23 (D401, Q901, Q1001) and the cathodes of
   the diodes (25 W board: D102, D103, D104, D701, D901; 5 W board: D101, D102, D103, D701, D901). A part that lies wrong
   is turned there, and `JLCPCB_TURN` gets the correction.

JLCPCB prints solder paste only on the pads of the parts it places; the others come back blank, ready for a dispenser or
an iron.

To move a part to JLCPCB or away from it, give its line in [`design.py`](tools/schgen/design.py) the LCSC number and
`jlc=True`, or take `jlc=True` away; then `redraw.py`, `update.py --apply` (or F8) and `fab.py`.

**Cost,** estimated on 28 December 2026 from JLCPCB's price list of October 2026 and the prices of the parts that day: on
top of the bare boards two boards with their parts come to about 66 $ (25 W board) or 64 $ (5 W board), of which the
relays make up 25 to 28 $; five boards to about 128 $. JLCPCB has the other C0G capacitors as well, but each type is
Extended, at 3 $ a type: placing them all would add 63 to 84 $ to two boards.

**The relays in the oven:** JLCPCB gives 255 °C ± 5 °C for its Economic oven and 240 °C ± 5 °C for the Standard one; Omron
allows the G6K 250 °C at the terminals and 255 °C on top of the case. JLCPCB offers the relay for Economic, and a board
stays cooler than its oven, so a small risk is left. Standard rules it out for about 17 $ more; it wants edge rails and
fiducials.

### The parts soldered by hand

Without an oven and a stencil: with a rework station that heats from below too, a dispenser for the solder paste and an
iron. To buy as well: SAC305 paste, flux and flux cleaner, Kapton tape. What needs the most heat comes first, what
stands highest comes last.

1. **Look and measure.** Under a magnifier: pin 1 of the relays, the SOT-23, the bars of the diodes. Then the ohmmeter
   from +VIN, V_ENV, +5V, +5VA, +3.3VA, +3V3, +5VF and +3V3F to ground: none may be a short circuit. Measure again
   after every step below, so that a new short circuit can only come from the parts of that step.
2. **25 W board: the GaN stages,** while everything around them is still low: Q831 and Q841 with their drivers U831
   and U841 and the small parts of the gate loops.
   - EPC describes it in [How to manually assemble an eGaN
     FET](https://epc-co.com/epc/Portals/0/epc/documents/application-notes/How2AppNote003%20Assembly.pdf): paste about
     0.1 mm thick on the clean pads, the die laid on by its mark and not pushed about; the board at 150 °C from below;
     a nozzle slightly larger than the die, the lowest air flow, 1.5 mm above the die for 45 to 90 seconds. A grounded
     mat and a wrist strap are a must.
   - **SAC305 paste** (melts at 217 to 220 °C). The paste with bismuth that EPC names as well melts at 138 °C, and the
     junction may reach 125 °C in this radio.
   - **The relays K1131 and K1121** begin 12 and 20 mm behind the dies: cover them with Kapton tape, and heat from
     below no longer than needed. So clean the flux off with flux cleaner once the board is cold, and do not cure it
     for 30 minutes at 150 °C, the other way EPC gives.
   - Then under the magnifier: the die lies flat, the bumps are round, nothing is left between them. Drain to source
     and gate to source are no short circuit. Practise on spare dies first, on one of the boards that JLCPCB sends
     without parts (it makes at least five and assembles two of them, if you want no more).
3. **Parts on large copper:** U107 with its pad underneath, U101 (25 W board: Q101, U805, Q701, Q702 and the spacers
   MP801 to MP805 as well) and the inductors L701 and L702. Paste from the dispenser, heat from below, hot air from
   above.
4. **ICs, the finest pins first:** U204 and U301 (0.5 mm), then U203, U501, U1003 (0.65 mm), then the SOIC and the
   SOT. Flux and an iron; look for bridges after each one.
5. **The small parts that are left,** above all the C0G capacitors. They carry no print: open one bag, solder all of
   its parts, then the next. The [print at 1:1](#the-two-boards) and the 3D view help to find the places.
6. **A first test,** before the tall parts cover the test points. Two of the wired parts go in for it: the Pico 2 and
   the terminal J102. The Pico comes without pins: solder it in on two pin headers of 1 × 20, as the 3D view shows it,
   or on two socket strips, if it should come off again; its USB jack then sits 6 mm higher. Test with USB alone first,
   then with a supply that limits the current, both times with `tools/osw.py check` or the workshop page.
   - **What only the display needs can wait** until the board has passed: U107, U106 and L102, U1003 and the socket
     J1005, about 13 €, and the display itself. The receiver, the microphone and the headphones run without them; the
     self-test then reports `touch_bridge` as missing. U107 comes off the list of step 3 for it and goes in here.
7. **The other wired parts, the lowest first:** K901, the jacks and terminals, the encoder and the buttons, the film
   capacitors, the socket of the display, last the toroids, each measured before it goes in ([winding
   guide](WINDING.md)). The posts of the BNC jack sit in the ground: a broad tip and heat from below.
8. **The first power on the PA stage,** on the 25 W board while its heat sink is still off: a dummy load at the antenna
   jack, a band the board transmits on, in the console `tx arm on` and `cal stage`, for each of these bands (step *First
   power on the PA stage* of the [workshop page](https://technikweber.github.io/OpenShortWave/workshop/)). The radio
   gives the stage 0.3 V, then at most 1.9 V, less than a watt, and compares the current and the power with the design: it
   finds a bridge under a die, an open joint and a dead driver before anything can burn
   ([calibration](../firmware/osw/README.md#calibration)). It does not find a poor joint among several good ones. A
   thermal camera may, at this step: the two dies and their surroundings should warm alike.
9. **25 W board: the heat sink,** once every stage has passed that test: a piece of gap pad of 4 × 4 mm on each die, the
   heat sink screwed onto its spacers. The spacers must stand 0.35 to 0.45 mm higher than the dies; measure it before
   ([heat path](../sim/pa/README.md#heat-path-at-25-w)). Nothing but `cal stage` transmits without the heat sink.

[`tools/schgen/layers.py`](tools/schgen/layers.py) draws the four copper layers as pictures for a look over the routing
without KiCad (`images/osw-layer-*.png` and the overview `images/osw-layers.png` of each board).

## Releases

Everything for one radio in one place: take the files of one board from the same release, they belong together.

Each board has its own version. A board that is ready is tagged `osw-5w-vX.Y` or `osw-25w-vX.Y` (an annotated tag; its
first line is the title of the release, the rest its text). The workflow
[`release.yml`](../.github/workflows/release.yml) then builds the release from the tagged files in the KiCad container:
it checks that the tag matches the revision of the board and that the ERC and the DRC pass with every item connected,
runs `fab.py`, and attaches the Gerbers as a zip, the BOM, the position file, the two files for the assembly at JLCPCB,
the schematic and the assembly drawing as PDFs, the 3D model as STEP and GLB, the [printed case](CASE.md) as a zip, and
`SHA256SUMS`. Versions 0.x come out as pre-releases.

A released board stays as it is: the next change of it raises the version, in the title block and on the silkscreen. A
third number, as in v0.3.1, releases the same board again, with a new case or other files around it: whoever has the
board of v0.3 has the board of v0.3.1.

**The case follows the board,** so take both out of the same release: on v0.4 the encoder and the terminal of the
loudspeaker stand elsewhere than on v0.3, for a larger knob ([25 W](osw-25w/README.md#what-changed-from-v03),
[5 W](osw-5w/README.md#what-changed-from-v03)), and the case of the one does not fit the other.

| Release or tag | Board |
|---|---|
| [**`osw-25w-v0.4`**](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-25w-v0.4) | the 25 W board with its printed case and the larger knob, 29 December 2026: routed and checked, not built yet |
| [**`osw-5w-v0.4`**](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-5w-v0.4) | the 5 W board with its printed case and the larger knob, 29 December 2026: routed and checked, not built yet |
| [`osw-25w-v0.3.1`](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-25w-v0.3.1), [`osw-5w-v0.3.1`](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-5w-v0.3.1) | the boards v0.3 with the first draft of their case, 29 December 2026 |
| [`osw-25w-v0.3`](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-25w-v0.3), [`osw-5w-v0.3`](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-5w-v0.3) | the boards v0.3 without the case, 29 December 2026 |
| [`osw-v0.2`](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-v0.2) | the 5 W board of December 2026, from before the boards had folders of their own; never built |
| `devboard-v0.1` (tag) | the development board before it, with the hybrid path (last state of 10 December 2026); placed, never routed |
