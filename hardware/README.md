# Hardware

The KiCad 10 projects of OpenShortWave, their library and the scripts that belong to them. CERN-OHL-P-2.0
([LICENSE](LICENSE)).

| Folder | What it holds |
|---|---|
| [`osw-25w/`](osw-25w/README.md) | OSW v0.3, the board with 25 W: the KiCad project (`osw.kicad_pro`), its [README](osw-25w/README.md), [layout guide](osw-25w/LAYOUT.md), [build options](osw-25w/BUILD-OPTIONS.md), [procurement](osw-25w/PROCUREMENT.md) and images |
| [`lib/`](lib/) | the symbols, footprints and 3D models that KiCad does not bring along; the project registers them itself |
| [`tools/schgen/`](tools/schgen/) | the scripts: they draw the schematic, check the board and write its figures and fabrication files |
| [`datasheets/`](datasheets/) | datasheets their makers had not published yet |

The 5 W board, OSW v0.2, is in its
[release](https://github.com/TechnikWeber/OpenShortWave/releases/tag/osw-v0.2) and on the tag `osw-v0.2`.
