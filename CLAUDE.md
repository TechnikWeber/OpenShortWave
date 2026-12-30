# Notes for Claude Code

OpenShortWave: an open-source all-mode HF transceiver (RP2350, Si5351, polar transmitter with a class E PA). The owner writes in
German; answer in German.

**Start every session by reading [NEXT.md](NEXT.md)**: the state of the work, the questions that are still open and the
next tasks. What is done moves from there into [HISTORY.md](HISTORY.md), the newest at the top: search it when a
question needs it.

## Rules from the owner

- **Ask before changing** the schematic, the board, parts or limits, unless the owner has approved it, and before
  tagging. Give proposals and review findings as numbered items; the owner approves them one by one. **The firmware**
  may be changed without asking (the owner, 28 December 2026), as long as no protection and no limit gets looser; the
  report says what changed.
- **Two boards, both kept up:** the 5 W board and the 25 W board. After every change or finding on one of them, check
  whether the other needs it too, and say so in the report.
- **Languages:** everything in the repository is English: the documentation (README.md, docs/*.md, hardware/*.md,
  sim/*/README.md), code, comments and figures. German is only in the owner's blog post (repository
  TechnikWeber/TechnikWeber.github.io, `_posts/2026-12-29-openshortwave-erst-gerechnet-dann-gebaut.md`; read its
  CLAUDE.md first). New results go into the English documents and, where they matter for the story, into the blog
  post. It links into `main` here: after moving a file or renaming a heading, correct its links. Never add German
  documents to the repository. Not documents: the German labels of the 3D view for German browsers.
- **The blog post** (written anew on 29 December 2026) shows the complete radio with the links at the top, then the
  project day by day, and the state, the next steps and the links at the end. Its pictures are copies of the English
  originals from here, as the owner wants it: after a change of one of them,
  `python3 docs/blog_pictures.py ../../TechnikWeber.github.io` copies it again (`--check` only lists them), then commit
  and push there.
- **Documents** of the project are Markdown files in the repository, not Claude Docs or Word files.
- **The README stays short** (29 December 2026): it is the first look for visitors and must not deter them. It presents
  both boards, the design in one page and where to start; everything longer goes into a document behind a link, and
  nothing is lost: `docs/README.md` lists all documents, `docs/06-pictures.md` shows every picture, `sim/README.md`
  every calculation with its result and its diagram. A new document, picture or calculation gets its line there.
- **Pictures of a board** (29 December 2026): wherever a board is shown (README, documents, releases, blog post), it is
  also shown in its printed case: once in the case and once bare, or the case pulled apart (`osw-3d-case-open.png`).
- **Keep what is shown current** (29 December 2026): whenever something is added or changed, a screen, a part, the case,
  update everything that shows it in the same go: the 3D view and its models, the 3D pictures, the overview and the
  animation of the screens, the pictures in the documents, on the main page and in the blog post. Where a check can
  tell, it does: `ui_tour.py --check`, `case.py --check`, `layoutcheck.py`, `blog_pictures.py --check`.
- **Parts** (28 December 2026): a standard part first, well stocked and cheap (Murata, Yageo, Samsung, TDK, KEMET for
  resistors and capacitors), Würth Elektronik first where it counts: antenna jack, DC jack, terminals, encoder, spacers,
  film capacitors and the inductors the boards have its footprints for. Every part has its number, resistors and
  capacitors from the table `RC` in `design.py`. Fields: Manufacturer/MPN, the second source in Manufacturer 2/MPN 2,
  "LCSC Part #" with the part behind it in "LCSC MPN", and "Assembly" (JLCPCB or by hand). C0G is never replaced by X7R.
  The special ICs are bought as originals (Mouser). Toroid cores stay Micrometals/Amidon and Fair-Rite.
- **Privacy:** never put the owner's name or e-mail address into requests to outside services.
- **Git:** committing and pushing to `main` is always allowed (the owner, 28 December 2026), after the checks of what
  changed; tag only when asked. Commit with the identity of the earlier commits
  (`git log -1 --format='%an <%ae>'`), passed with `git -c user.name=… -c user.email=…`, without changing the
  global git config.

## Hardware workflow

- **Two boards, one set of scripts:** `hardware/osw-5w` and `hardware/osw-25w` (both at v0.4) hold the KiCad
  project of each board with its README, LAYOUT, BUILD-OPTIONS, PROCUREMENT and images; what is common is in
  `hardware/README.md` (comparison, working on a board, checks, fabrication files, releases), `hardware/lib/README.md`
  and `hardware/tools/schgen/README.md` (every script, the router). **Every script takes its board from the command
  line, `--board 5w` or `--board 25w`,** without a default; below stands `--board 25w` for either.
- **Shared circuits are written once,** in `hardware/tools/schgen/design.py` and `sheets.py`; what only one board has is
  in `osw_5w/` and `osw_25w/` there (`design.py`, `sheets.py`, `layout.py` with the numbers of its layout,
  `generated.json`). A change of a shared circuit that a board does not have yet is an entry in `CHANGES` of
  `boards.py`, and `design.py` draws the old variant for that board until its next revision takes the change;
  `python3 boards.py` lists what is missing.
- **The board file is the source of the PCB:** changes go into the board's `osw.kicad_pcb`, in KiCad or with
  `route.py`, `routeio.py` and `stitch.py` (hardware/README.md, Working on a board). Do not run
  `osw_25w/placement.py`, which placed the 25 W board: it would build it without the routing, so it refuses, and
  `--force` would override that. A footprint added in KiCad gets the owner's text sizes by hand (`REF_SILK`,
  `VALUE_FAB`, `REF_FAB` in `board.py`, the module that `update.py`, `layoutcheck.py` and `render3d.py` share).
- **The schematic is drawn from `design.py` and `sheets.py`** with `redraw.py`. F8 in the PCB editor takes its changes
  onto the board, or without KiCad `update.py` (alone it lists them, `--apply` takes them over). Then
  `fab.py --board 25w --docs` writes the BOM and the schematic PDF again; without `--docs` it writes the Gerbers too, with
  the parts list and the positions for an order with assembly at JLCPCB (hardware/README.md). If `redraw.py` refuses
  because the schematic was edited in KiCad, show the owner what was edited.
- Never use `--force`, with either script (`redraw.py`, `osw_25w/placement.py`). Both refuse while KiCad has the
  project open (its lock files `~*.lck` next to the project).
- KiCad 10 runs in a container (podman; with docker use `-u $(id -u):$(id -g)` instead of `--userns=keep-id`,
  and drop `:Z`):

  ```sh
  podman run --rm --userns=keep-id -v "$PWD":/work:Z -w /work/hardware/tools/schgen docker.io/kicad/kicad:10.0.8 \
    sh -c 'python3 footprints.py && python3 redraw.py --board 25w --lint'
  ```

  On Windows the scripts run with the Python of the KiCad 10.0.8 installation, in `hardware\tools\schgen`;
  `kisch.py` finds kicad-cli and the KiCad libraries next to it, and `-X utf8` keeps the console output safe:

  ```powershell
  $py = "C:\Program Files\KiCad\10.0\bin\python.exe"
  & $py -X utf8 footprints.py; if ($?) { & $py -X utf8 redraw.py --board 25w --lint }
  ```

  The files come out as under Linux (read as UTF-8, written with LF; the stamps in `generated.json` ignore the CRLF
  of a Windows checkout).

  For `kicad-cli` (ERC, DRC with `--schematic-parity` as in hardware/README.md, Checks) and for
  `check.py` (netlist against design.py) set `HOME=/tmp/home` in the container and copy
  `/usr/share/kicad/template/*-lib-table` to `$HOME/.config/kicad/10.0/` first.
- Every 3D model the boards use is in the repository: copies of the KiCad models in `hardware/lib/kicad-3dmodels`
  (from the KiCad 10.0.8 3D library), the own and Würth models in `hardware/lib/osw.3dshapes`. No download and no
  `KICAD10_3DMODEL_DIR` are needed. For a new part, copy its model with its folder from the host's KiCad 10.0.8
  installation (`/usr/share/kicad/3dmodels`, on Fedora the package kicad-packages3d, on Windows
  `C:\Program Files\KiCad\10.0\share\kicad\3dmodels`; the `kicad/kicad` container image has no 3D models) into
  `kicad-3dmodels`, and set the path of the model in its footprint to `${KIPRJMOD}/../lib/kicad-3dmodels/…`.
- 3D images: `python3 render3d.py --board 25w` in the container (with `HOME=/tmp/home`), or with KiCad's Python on
  Windows, writes into the `images` of the board `osw-3d.png` (as fitted; KiCad leaves DNP parts out) and
  `osw-3d-allbands.png` (a temporary copy without DNP marks), both from above without the display module,
  `osw-3d-display.png` (with every part, as `osw-3d-allbands.png`, and the display on its standoffs, from the front
  left; one of the pictures at the top of the README; the display shows the firmware's receive screen,
  `receive.png` in `firmware/osw/docs/ui/25w` or `5w`: `screen3d.py` finds the screen in a second
  render with the active area pure green, `parts3d.display(key=True)`; `--only NAME` renders one image) and
  `osw-3d-front.png` (as fitted, the right part
  straight from the front without perspective, with lines at the top of the display glass and of the tallest toroid),
  `osw-3d-case.png` and `osw-3d-case-open.png` (every part and the display in the printed case, closed and pulled apart;
  about 4 minutes each, three can run side by side). `--blog FILE` also writes the front view with German labels (the
  blog post no longer needs it). KiCad's raytracer is not deterministic: every run changes the pixels of every image a
  little, so commit only the images whose view has changed. The module and its standoffs are models of
  `parts3d.py` that `board.py` stands on J1005 and on H3, H5, H7 and H8 (`MOUNTED3D`).
- The printed case of each board (`hardware/CASE.md`, a first draft of 29 December 2026, not printed yet; the owner
  likes its look): `.venv/bin/python hardware/tools/schgen/case.py --board 25w` builds the STL files, the STEP file, a
  README and `case.json` in the folder `case` of the board, a minute, with DRAWEXE of Open CASCADE (Fedora:
  `opencascade-draw`; so far only under Linux). The bottom and the lid are in one piece; in halves for a short bed they
  are an option, in `case/optional-halves` (the owner, 29 December 2026). The knob is sunk into the lid and flush with
  it, so that a hand on the touch does not turn it; a raised one in two heights, with a lid with a small opening, is an
  option in `case/optional-raised-knob` (the owner, 29 December 2026). It takes the outline, the holes and the places of
  the jacks, the display, the encoder, the buttons and the microphone from the board file, the rest from the numbers at
  its top and from `CASE` in the board's `layout.py`. Run it after moving one of them, then `export3d.py` and
  `case.py --board 25w --check` (numpy only; hardware.yml runs it), then the two pictures and
  `casepics.py --board 25w` (numpy and Pillow, seconds: the case from inside, the halves and the knobs, with labels;
  `--blog FILE` the inside with German ones). The case follows the board: if it needs a change of the board, ask the
  owner.
- 3D view on the web page (https://technikweber.github.io/OpenShortWave/3d/, `web/3d`, three.js 0.187.0 in
  `web/3d/lib/three`, no CDN) has few controls, as the owner wants it (29 December 2026): four buttons, 25 W and 5 W,
  each "Full" (every part) or "Light" (the first build); three checkboxes, the case, its bottom, its lid (with buttons,
  knob and loudspeaker); the view; and a button for every screen of the firmware. The address says what is shown:
  `?board=5w`, `&build=light`, `&case` (or `case=bottom`, `case=lid`), `&screen=ft8`, `&lang=de`. `python3 export3d.py
  --board 25w` and `--board 5w`, run like `render3d.py`, write the models to `web/3d/models/25w` and `web/3d/models/5w`
  (gzip-compressed GLB files, one per object, and `models.json`; not in the repository). `models.json` also gives the
  corners of the display's active area and the screens of the board (copied from `firmware/osw/docs/ui`, named in its
  `screens.json`), which the viewer lays onto the display. The workflow flasher.yml exports and publishes them on
  every push to main that changes a board, a case, `hardware/lib`, `web/` or `firmware/osw` (it also builds the
  simulator, below); such runs keep the firmware of the latest release in the web flasher. To look at the page locally:
  `python3 -m http.server -d web`, then http://localhost:8000/3d/. A new object (the antenna tuner, say) is a new entry
  in `OBJECTS` of `export3d.py`, in the frame of the board.
- Floor plan: `.venv/bin/python hardware/tools/schgen/floorplan.py --board 25w` (matplotlib, no container); the four
  layers as pictures: `layers.py --board 25w` (container); the print at 1:1 for putting the parts on
  (`osw-print-1to1.pdf` of the board): `print1to1.py --board 25w` (container), after a change of the placement; the
  pictures of the paper for reviewers (`REVIEW.md` of the board): `reviewpics.py --board 25w` (container, places and
  notes in `REVIEW` of the board's `layout.py`), after a change of the copper shown there; how the 25 W board is fastened
  in the case: `.venv/bin/python hardware/tools/schgen/osw_25w/mounting.py`, after moving a hole or a spacer of the heat
  sink (`--german FILE` with German labels, for the owner). The board lies flat in the case, screwed down from above at
  its own holes; the owner wants no hex standoffs from below (28 December 2026).
- The screens of the firmware: `.venv/bin/python firmware/osw/tools/ui_tour.py` (the host build of the simulator, numpy
  and Pillow; a minute) uses the simulated radio of both boards and writes `firmware/osw/docs/ui`: every screen in `25w`
  and `5w`, `screens.json`, the overview `osw-ui.png`, the animation `osw-ui.gif` (both on the main page and in the blog
  post) and `osw-ui-sstv.png`. Run it after every change of a screen; a new screen is a line in its `SCREENS` and its
  steps in a scene. The CI runs it with `--check` and fails if a picture is out of date or an entry of the menu is
  missing. If the receive screen has changed visibly, render the three pictures with the display again
  (`render3d.py --only`: `osw-3d-display.png`, `osw-3d-case.png`, `osw-3d-case-open.png`, both boards).
  `ui_mockup.py` draws the plan of 23 December 2026 (`osw-ui-mockup.png`), a record.
- The fonts of the firmware's display: `.venv/bin/python firmware/osw/tools/gen_fonts.py` (the same fonts) writes
  `firmware/osw/src/gui/fonts.c` and `fonts.h`; rerun it after adding a size or a character to it.
- One firmware for both boards: all that differs between them is in `firmware/osw/src/core/boards.c` and
  `limits_tab.c`, chosen by the board ID (firmware/osw/README.md, Two boards). The tests and the simulator run for
  both (`osw_sim --board 5w`); a new number that depends on the board goes into `boards.c`, never into the code.
- The firmware simulator (firmware/osw/README.md, Simulator): `osw_sim --gui` in the host build; the browser
  version at https://technikweber.github.io/OpenShortWave/sim/ (`web/sim`, built with Emscripten 7.0.5 and published
  by flasher.yml). `osw_tests gui` checks the drawn screen and writes PNG screenshots when `OSW_SHOT_DIR` is set; the
  CI keeps them in the artifact `osw-sim-report`.
- Layout check: `python3 layoutcheck.py --board 25w --strict` in `hardware/tools/schgen` (container or KiCad's Python on
  Windows; `--strict` needs numpy, which the container image lacks), after every change of a board. The workflow
  hardware.yml runs ERC, DRC, the comparison of the schematic with the scripts, the layout check and the check of the
  printed case for both boards and fails on unconnected items (`routed: "true"` of the board; `"false"` is for a board
  that is placed but not routed yet).
- Releases: each board has its own version. A board that is ready gets an annotated tag `osw-5w-vX.Y` or
  `osw-25w-vX.Y` (first line the title, one line per paragraph, as GitHub keeps line breaks), matching its revision
  `X.Y` or `X.Y-…`; the workflow release.yml then checks it and publishes the Gerbers, BOM, positions, schematic and
  assembly PDFs, STEP and GLB, the printed case as a zip, and the pictures in the case and bare. A third number, as in
  v0.3.1, releases the same board again with something new around it, the case, say; then the links on the main page and
  the table in hardware/README.md move to it. Tag only when the owner asks. The first 5 W board of December 2026 (v0.2,
  never built) is kept as the tag and release `osw-v0.2`; change nothing there.

## Two machines: Windows and Linux

The owner works on Windows and on Linux, one after the other and never on both at once: git cannot merge two
versions of the KiCad files, and no script can write the routed board again.

1. **`git pull` before working; commit and push before continuing on the other machine.**
2. **The same KiCad on both sides, 10.0.8**, also in the container image and the CI: an update on one side can
   change the libraries and the file format, and with them every generated file. Update all of them together.
3. **If KiCad has only added its defaults to `osw.kicad_pro`** (it does on opening the project), discard that before
   pulling: `git checkout -- hardware/osw-25w/osw.kicad_pro` (or osw-5w). Keep a deliberate change to the net classes
   (`osw.kicad_pro`) or the rules (`osw.kicad_dru`): these files are their source.
4. **A conflict in the KiCad files:** for the schematic, merge `design.py` and `sheets.py` and run `redraw.py`. No
   script can write the routed board again: ask the owner which side of `osw.kicad_pcb` stays; the edits of the
   other side are made again on it.

## Simulations

```sh
python3 -m venv .venv && .venv/bin/pip install numpy matplotlib
```

- `sim/bands.py` holds the band-dependent values of the 5 W board used by `sim/pa` and `sim/filters`; it stays
  with them (the owner's decision of 22 December 2026). The class E networks of the 25 W board are `NET` in
  `sim/pa/pa25.py`: keep `PA_NET` in `hardware/tools/schgen/osw_25w/design.py` equal to them (the series C of the board,
  30, 20, 9.4 and 4.4 nF from two 1206 each, stand for 33, 22, 10 and 4.7 nF: the turns of the series inductor take
  up the difference). Keep `LPF` of both boards (`osw_5w/design.py`, `osw_25w/design.py`) and `BPF` (`design.py`) equal
  to `sim/bands.py` (the 25 W board winds the low-pass inductors on T68).
- The 25 W board: `sim/pa/pa25.py`, `parts25.py`, `coupler25.py`, `supply25.py`, `heat25.py`, `limits25.py`,
  `aircoil25.py` and `clamp25.py`, in that order (run times in sim/pa/README.md). `heat25.py` holds the positions of
  the dies, the drivers and the spacers under the heat sink (`DIE_X`, `DRV_DX`, the spacers): update them and rerun
  it, then `limits25.py --summary`, after moving the stages, the heat sink or its spacers.
- The 10 m stage of both boards is computed from CB channel 41 (26.565 MHz) on: `RX_ONLY` in `sim/bands.py`, as the
  firmware transmits on all 80 channels with one lock. The network is still weighted to channel 1 and up (`SEGMENTS`
  in `pa25.py`). The firmware draws straight lines between the three frequencies of its table, so both limit scripts
  also compute the loss at `LINE_F` in between.
- `sim/pa/bands_pa.py`: the class E stage on every band, about 20 minutes on 3 cores; `--only 80m` reruns one band,
  `--plot` redraws the figures. Then `sim/pa/polar_check.py`.
- `sim/pa/thermal.py`: loss in the BS170 and drain peak into SWR 1–3 on every band, where the limits of the 5 W board come
  from; about half an hour on 3 cores, `--plot` redraws the figure.
- `sim/pa/limits5.py`: the firmware limits of the 5 W board, as `limits25.py` gives those of the 25 W board; about
  15 minutes on 10 cores (ngspice, as `coupler25.py`), `--summary` a second. After either of them
  `python3 firmware/osw/tools/gen_limits.py` writes both boards' limits into `firmware/osw/src/core/limits_tab.c`
  (the CI checks that it is current).
- `sim/pa/antenna.py`: what the predistortion is worth when the antenna is not the dummy load it was calibrated into,
  both boards; about 6 minutes on 8 cores, `--only 25w:20m` one band again, `--plot` the table and the figure. Rerun
  it after a change of a class E network, of a low-pass or of the envelope filter, and take its table over into
  sim/pa/README.md. Then `--curves` (4 minutes) and `python3 firmware/osw/tools/gen_simpa.py`, which writes the stages
  of the firmware's simulator (`sim pa real`; the CI checks that they are current), and `osw_tests followswr` and
  `osw_tests holdswr` (half a minute each) for the tables in firmware/osw/README.md, The calibration follows the
  antenna and The power towards the antenna.
- `sim/pa/classe.py` (20 m in detail) and `sim/filters/filters.py` (band filters and the coupling around them).
- `sim/qsd/qsd.py`: noise figure, full scale and image of the receive detector with its amplifiers, and the level of
  the self-calibration; a few seconds. Rerun it after a change of `BPF` or `LPF`, of the sampling capacitors, of the
  resistors at U403 or of the tap R908–R911, and take its full scale over into `RX_DBM_FS` of
  `firmware/osw/src/app/rx.h` and its tap levels into `tap_db` of `firmware/osw/src/core/boards.c`.
- `sim/toroids/toroids.py`: the hand-wound toroids of both boards (turns, trimming, loss, coupling); a good minute, then
  `--power` (two minutes). It takes the cores and turns from both boards' schematics and the values from `sim/bands.py`
  and `sim/pa/pa25.py`: rerun it after a change there and take its tables over into its README and
  `hardware/WINDING.md`. The turns in both `design.py` are its results; `--check` compares the schematics with them, and
  the model with formulas and published measurements.
- `sim/tuner/tuner.py`: the antenna tuner (values, loss and stress at 25 W, the tuning run, the supply from J903);
  about three minutes. It reads `sim/pa/results/thermal_raw.json`, so rerun it after `thermal.py`.
- `sim/mech/plate.py`: the bending of the board at the controls, the jacks and the heat sink on its mounting holes; both
  boards about a minute, or one with `--board 5w`. It reads the holes and the controls from the `.kicad_pcb`, so rerun
  it after moving them.
- The CI runs `sim/polar/test_polarsim.py`, `sim/polar/study.py --quick`, `sim/pa/classe.py --quick`,
  `sim/pa/polar_check.py` and `sim/toroids/toroids.py --check`.
