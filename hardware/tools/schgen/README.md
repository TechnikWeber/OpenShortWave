# The scripts of the boards

They draw the schematics of both boards, check the boards, help with the routing, build the printed case and write the
figures, the 3D views and the fabrication files. Every one of them takes its board from the command line, `--board 5w`
or `--board 25w`; there is no default, because both projects have the same file names and the wrong one would go
unnoticed. How they fit into the work on a board: [hardware/README.md](../../README.md#working-on-a-board).

They run with KiCad's Python, in the KiCad container from the root of the repository

```sh
podman run --rm --userns=keep-id -v "$PWD":/work:Z -w /work/hardware/tools/schgen docker.io/kicad/kicad:10.0.8 \
  python3 layoutcheck.py --board 25w
```

or on Windows with the Python of the KiCad installation; `kisch.py` finds kicad-cli and the KiCad libraries next to it:

```powershell
& "C:\Program Files\KiCad\10.0\bin\python.exe" -X utf8 layoutcheck.py --board 25w
```

`route.py`, `stitch.py`, `case.py`, `casepics.py` and the two floor plans run with an ordinary Python and the packages
of the simulations (numpy, matplotlib, Pillow); `case.py` also needs DRAWEXE of Open CASCADE to build a case.

| File | What it does |
|---|---|
| `boards.py` | the two boards: their folders, and the changes of the shared circuits that a board still lacks; called alone it lists them, and fails if a title block or a text of a board names another version than its revision |
| `design.py` | plain-text list of the parts and connections that both boards share, with the notes of each sheet and the source of every part (`src()`, for resistors and capacitors the table `RC` by footprint and value); `osw_5w/design.py` and `osw_25w/design.py` hold the circuits of one board and its list of sheets |
| `sheets.py` | where each part and wire goes on its sheet; the sheets of one board in `osw_5w/sheets.py` and `osw_25w/sheets.py` |
| `redraw.py` | draws the sheets from both; `--lint` lists estimated overlaps. It refuses to overwrite edits made in KiCad (it keeps stamps of its files in `generated.json` of the board) |
| `check.py` | compares the netlist that KiCad exports with `design.py` |
| `kisch.py`, `draw.py`, `build.py` | what the scripts above need to read KiCad's files and to draw a sheet |
| `symbols.py` | adds the symbols that KiCad does not have to the project library |
| `footprints.py` | draws the footprints of the project library from their datasheets, and writes the 3D models of `toroid3d.py` and `parts3d.py` |
| `toroid3d.py` | 3D model of every toroid with its own number of turns |
| `parts3d.py` | 3D models of the parts that the KiCad library has none for: the fuses, the TCXOs, the DSBGA of the LMG1020, the EPC2052, the heat sink, the WR-TBL terminal, the display socket, the 4″ display module (after its drawing) and its standoffs, and the loudspeakers of the cases |
| `board.py` | what the scripts for the PCB share: the netlist as a new footprint needs it, the 3D model of each part, the text sizes |
| `osw_5w/layout.py`, `osw_25w/layout.py` | the numbers of each layout: outline, display, heat sink, the critical ways and their targets, the regions the router keeps clear, and what each printed case has of its own (`CASE`) |
| `update.py` | takes the changes of the schematic onto the routed board, as F8 does in the PCB editor: values, fields, marks, nets, new and removed parts, and the 3D model of a toroid whose turns changed, which F8 leaves as it was; without `--apply` it only shows them |
| `osw_25w/placement.py` | placed the parts of the 25 W board before it was routed: outline, stack-up, net classes, rules, zones, placement. **Not to be run again:** it would build the board without its routing |
| `layoutcheck.py` | checks a board against its layout guide: the critical ways against their targets, the distance from the front buck to the receiver mixer, the heights under the display, the front plate and the heat sink |
| `lpfcoupling.py` | estimates the coupling around the low-pass bank for `layoutcheck.py` |
| `route.py`, `routeio.py`, `stitch.py` | the [router](#router) and the [ground stitching](#ground-stitching) |
| `floorplan.py` | draws the floor plan figure of the layout guide (`osw_25w/floorplan25.py`: the proposal of 21 December 2026 for the 25 W board) |
| `osw_25w/mounting.py` | how the 25 W board is [fastened in the case](../../osw-25w/README.md#fastening-in-the-case) (`images/osw-mounting.png`): its holes from above, and a section with the three kinds of screws; `--german FILE` writes it with German labels |
| `print1to1.py` | the board at 1:1 on one A4 sheet (`osw-print-1to1.pdf`), to put the parts on before the board is ordered: pads, holes and silkscreen, the parts to check with their numbers, a list to tick off and two scales |
| `reviewpics.py` | the pictures of the papers for reviewers (`images/osw-review-*.png`): the copper of the places in `REVIEW` of the board's `layout.py`, a colour for each function, the rest grey, with notes and a scale |
| `layers.py` | the four copper layers as pictures (`images/osw-layer-*.png` and the overview `osw-layers.png`) |
| `case.py` | the [printed case](../../CASE.md) of a board, built from the places on the board and the numbers at the top of the script: STL files as they are printed, the bottom and the lid also in halves for a short bed (`optional-halves`), a knob that stands on the lid with the lid for it (`optional-raised-knob`), a STEP file, a list of the files and `case.json` in the folder `case` of the board; `--check` looks at these files with `casecheck.py`: one closed body each, no supports, room to every part of the board |
| `occt.py` | the solids for `case.py`: commands for DRAWEXE, the command line of Open CASCADE, run in one go |
| `casepics.py` | the pictures of the case with labels: what is inside, how the halves come together, and the knobs to choose from (`images/osw-case-inside.png`, `osw-case-halves.png` and `osw-case-knobs.png`); `--blog FILE` writes the first one with German labels |
| `case3d.py` | the case for `render3d.py` and `export3d.py`: it reads the STL files and puts the parts in their places |
| `render3d.py` | the 3D images: from above as fitted and with every part fitted, both without the display, with every part and the display from the front left, the firmware's receive screen on it, the right part as fitted straight from the front with the heights of the display glass, the tallest toroid and the heat sink, and the board in its case, closed and pulled apart |
| `screen3d.py` | the screen on the display for `render3d.py`: a second render of the view, with the active area of the display pure green, shows where it is; the picture goes into its four corners through a homography |
| `export3d.py` | the models of the [3D view](https://technikweber.github.io/OpenShortWave/3d/) on the web page (`web/3d`), which shows either board as the first build fits it ("Light") or with every part ("Full"), on request in its case or a half of it: a GLB file each for the bare board, the parts of the first build, the display module and the parts the first build leaves out, and three for the case, its bottom, its lid with the buttons and the knob, and the loudspeaker. With the display go the corners of its active area and every screen of the firmware as that board shows it, which the viewer lays onto it. It merges the parts of KiCad's export into one mesh per colour and compresses it, 2 MB for the parts and 1 MB for the board. The workflow `flasher.yml` exports and publishes them on every change of a board, of a case or of the firmware; they are not in the repository |
| `fab.py` | the files for the board house ([fabrication files](../../README.md#fabrication-files)), with the parts list and the positions for [JLCPCB's assembly](../../README.md#ordering-with-assembly-at-jlcpcb) (`JLCPCB_TURN`: the rotations it counts otherwise than KiCad); with `--docs` only the BOM and the schematic as PDF |

The scripts came with the first draft of December 2026: they created the project and the library, drew the schematic
and placed the parts. Since a board is routed, its `osw.kicad_pcb` is its own source, and the scripts only read it or
take single changes over.

## Router

[`route.py`](route.py) is a grid router that helps with the routing in KiCad; the board file stays the source, and
every result goes through the DRC and `layoutcheck.py --strict` before it is kept. It routes net by net, island by
island (A* on a 0.05 mm raster over F.Cu, In2 and B.Cu), in the widths, vias and clearances of the net classes and the
custom rules, keeps vias off the Pico body and the copper of U101, keeps other nets out of the regions of the
transmitter stages and of the envelope converter (`REGIONS` in the `layout.py` of the board), and away from the RF and
clock copper and from the tracks `layoutcheck.py` checks for a ground reference. [`routeio.py`](routeio.py) is its
KiCad side. With KiCad closed, for the 25 W board:

```sh
# in the container (or with KiCad's Python on Windows), in hardware/tools/schgen
python3 routeio.py export ../../osw-25w/osw.kicad_pcb geom.json
python3 layoutcheck.py --board 25w --strict > layoutcheck.txt
# on the host, with the .venv of the simulations (numpy, Pillow)
python3 route.py --board 25w refnets layoutcheck.txt geom.json refnets.json
python3 route.py --board 25w route geom.json spec.json routes.json --refnets refnets.json
# in the container again: add the tracks and vias (locked), refill the zones
python3 routeio.py apply ../../osw-25w/osw.kicad_pcb routes.json ../../osw-25w/osw.kicad_pcb
python3 routeio.py gndvias ../../osw-25w/osw.kicad_pcb ../../osw-25w/osw.kicad_pcb gndvias.json
```

The spec names the nets in order, the cost of each layer, the cost of a via, pairs of pads to join first (so that
a supply runs through the pad of its capacitor) and pads to leave alone; `route.py` explains the format. Work on a
board that lies next to `osw.kicad_pro`: the net classes come from it. `routeio.py` saves the board without
touching the project file (pcbnew would otherwise write default rules into it). A high via cost (10 to 25, a via
then costs as much as that many millimetres of track) gives ways with few vias. A net routed again goes around the
present ways of all other nets: route several nets one after the other, each on the board with the new ways of the
ones before, or two of them may claim the same free space.

## Ground stitching

[`stitch.py`](stitch.py) places the ground stitching vias, with the same clearances:

```sh
python3 routeio.py fills ../../osw-25w/osw.kicad_pcb fills.json    # KiCad's Python: the ground fill, islands kept
python3 stitch.py --board 25w geom.json refnets.json fills.json stitch.json --png stitch.png    # on the host
python3 routeio.py apply ../../osw-25w/osw.kicad_pcb stitch.json ../../osw-25w/osw.kicad_pcb
```

It puts a ground via beside every via of a reference net, for the return current between the planes (pass 0, within
1.5 mm, 2 mm at the 0.8 mm vias of RF_PWR; `--passes 0` alone during the routing), walks the board edge (a ground
via about every 6 mm), the clock and RF tracks (a ground via within 4 mm of every point) and the ground fill of
F.Cu, In2.Cu and B.Cu (every point within 10 mm of a ground via, measured inside the fill, the pieces KiCad would
remove as islands included), and keeps its vias out of the courtyards (but those of pass 0), from under the Pico
and out of the U101 copper. Run it again after a change of the routing: where nothing is missing it places no via.
