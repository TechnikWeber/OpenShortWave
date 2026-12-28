# Hardware

OpenShortWave comes as two boards, KiCad 10 projects both: one with 5 W, one with 25 W. The receiver, the clocks, the
codec, the controls, the display and the [firmware](../firmware/osw/README.md#two-boards) are the same; the
transmitter behind them differs. Both are kept up: a change of a shared circuit goes into each board with its next
revision. CERN-OHL-P-2.0 ([LICENSE](LICENSE)).

## The two boards

| | [5 W board](osw-5w/README.md) | [25 W board](osw-25w/README.md) |
|---|---|---|
| State | v0.3, routed, with the changes of 28 December 2026, not built yet. **Do not order v0.2** of 15 December: it has faults that v0.3 corrects ([list](osw-5w/README.md#what-changed-from-v02)) | v0.3, routed on 23 December 2026, last changes on 27 December, not built yet. The first one to be ordered |
| Transmits | on 80, 40, 20 and 10 m | on 80, 40, 20 and 10 m; the first build on 20 and 10 m |
| Receives | on the same bands and on 11 m | on the same bands and on 11 m |
| Class E stage | one for all bands: three BS170 behind a 74ACT244; a relay joins the network of the band to the drain | one for each band: an EPC2052 (GaN) with an LMG1020; the relay sits behind the network |
| Envelope converter | a UCC27282 with two IRLML0030 in SOT-23 | a UCC27282 with two PSMN7R5-30YLD |
| Cooling | none | a heat sink on the four transistors |
| Supply | 9–16 V | 9–16 V, for 25 W 13.8 V and 5 A |
| Size | 225 × 120 mm | 275 × 150 mm |
| Surface | HASL lead-free | ENIG |
| Parts | 345, all but five fitted | 409, of which the first build fits 348 |
| Soldering | the finest pitch is 0.5 mm; U107 has a pad underneath (hot air) | besides, eight chip-scale parts that need reflow, four of them in the first build |
| Toroids to wind | 18 ([winding guide](WINDING.md)) | 21, of which the first build needs 17 ([winding guide](WINDING.md)) |
| Documents | [README](osw-5w/README.md), [layout](osw-5w/LAYOUT.md), [build options](osw-5w/BUILD-OPTIONS.md), [procurement](osw-5w/PROCUREMENT.md) | [README](osw-25w/README.md), [layout](osw-25w/LAYOUT.md), [build options](osw-25w/BUILD-OPTIONS.md), [procurement](osw-25w/PROCUREMENT.md) |
| Schematic, parts list | [PDF](osw-5w/osw.pdf), [BOM](osw-5w/osw-bom.csv) | [PDF](osw-25w/osw.pdf), [BOM](osw-25w/osw-bom.csv) |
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

The workflow [`hardware.yml`](../.github/workflows/hardware.yml) runs all of them for both boards on every push that
touches `hardware/`. ERC errors and warnings fail it, and so do DRC errors, parity differences, a schematic that
differs from the scripts, the distance from the front buck to the receiver mixer and the heights. For a routed board
(`routed: "true"` in the workflow) unconnected items and a critical way over its target fail it as well. The PDF of
each schematic comes out as an artifact.

## Fabrication files

[`tools/schgen/fab.py`](tools/schgen/fab.py) writes the files for the board house with kicad-cli into the folder `fab`
of the board (in `hardware/tools/schgen`, with KiCad's Python, KiCad closed):

```sh
python3 fab.py --board 25w          # everything below
python3 fab.py --board 25w --docs   # only the BOM and the schematic as PDF, after a change of the schematic
```

- `fab/gerbers/`: the Gerbers of the four copper layers, solder mask, paste, silkscreen and outline (X2, with the
  job file), the drill files (plated and non-plated holes apart) and the drill map;
- `fab/osw-25w-v0.3-gerbers.zip`: the same files in one zip, for the upload, named after the board and the version in
  its revision (`0.3-draft` gives `v0.3`); `fab.py` removes the zip of an earlier revision;
- `fab/osw-pos.csv`: the position file of the fitted parts (mm, both sides, without the DNP parts);
- the parts list `osw-bom.csv`, exported again.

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
- assembly: none, the first boards are assembled by hand; the position file and the BOM are there for an assembly
  service.

**Cost:** five bare boards of the 5 W version cost 41 $ at JLCPCB in December 2026, plus 12 $ shipping with Global
Standard Direct Line and 15 $ customs for a delivery to Germany, 68 $ in all. The 25 W board is larger and has ENIG. If
the owner orders five, four are to give away: if you want one,
[open an issue](https://github.com/TechnikWeber/OpenShortWave/issues).

[`tools/schgen/layers.py`](tools/schgen/layers.py) draws the four copper layers as pictures for a look over the routing
without KiCad (`images/osw-layer-*.png` and the overview `images/osw-layers.png` of each board).

## Releases

Each board has its own version. A board that is ready is tagged `osw-5w-vX.Y` or `osw-25w-vX.Y` (an annotated tag; its
first line is the title of the release, the rest its text). The workflow
[`release.yml`](../.github/workflows/release.yml) then builds the release from the tagged files in the KiCad container:
it checks that the tag matches the revision of the board and that the ERC and the DRC pass with every item connected,
runs `fab.py`, and attaches the Gerbers as a zip, the BOM, the position file, the schematic and the assembly drawing as
PDFs, the 3D model as STEP and GLB, and `SHA256SUMS`. Versions 0.x come out as pre-releases.

| Release or tag | Board |
|---|---|
| [`osw-v0.2`](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-v0.2) | the 5 W board of December 2026, from before the boards had folders of their own; never built |
| `devboard-v0.1` (tag) | the development board before it, with the hybrid path (last state of 10 December 2026); placed, never routed |
