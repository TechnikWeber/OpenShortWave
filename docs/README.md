# All documents

The [main page](../README.md) says in a few minutes what OpenShortWave is. Everything else is listed here.

## The idea and the research

| Document | What is in it |
|---|---|
| [Polar, linear or hybrid?](03-polar-linear-or-hybrid.md) | the research behind the transmitter, in short and in pictures |
| [The 25 W board, explained](04-the-25w-board.md) | how the 25 W transmitter works: stages, converter, heat, filters, layout |
| [The design, a little longer](07-the-design-a-little-longer.md) | the blocks, the main decisions, how the two boards came about |
| [Architecture](01-architecture.md) | every block of the radio, and the log of all decisions with their reasons |
| [Polar simulation](02-polar-simulation.md) | the full report with all tables: how clean a polar transmitter can be |
| [Research and concept](00-research-and-concept.md) | how it began: existing projects, parts, licences |
| [What has been computed](../sim/README.md) | every calculation with its result and its diagrams, and how to run it again |

## The boards

| | 25 W | 5 W |
|---|---|---|
| About the board | [README](../hardware/osw-25w/README.md) | [README](../hardware/osw-5w/README.md) |
| Schematic and parts list | [PDF](../hardware/osw-25w/osw.pdf), [BOM](../hardware/osw-25w/osw-bom.csv) | [PDF](../hardware/osw-5w/osw.pdf), [BOM](../hardware/osw-5w/osw-bom.csv) |
| Layout guide | [LAYOUT](../hardware/osw-25w/LAYOUT.md) | [LAYOUT](../hardware/osw-5w/LAYOUT.md) |
| What the first build fits, and the options | [BUILD-OPTIONS](../hardware/osw-25w/BUILD-OPTIONS.md) | [BUILD-OPTIONS](../hardware/osw-5w/BUILD-OPTIONS.md) |
| Where to buy the parts | [PROCUREMENT](../hardware/osw-25w/PROCUREMENT.md) | [PROCUREMENT](../hardware/osw-5w/PROCUREMENT.md) |
| For reviewers: what it is and where it is critical | [REVIEW](../hardware/osw-25w/REVIEW.md) | [REVIEW](../hardware/osw-5w/REVIEW.md) |
| Printed case | [files](../hardware/osw-25w/case/README.md) | [files](../hardware/osw-5w/case/README.md) |

| Document | What is in it |
|---|---|
| [The boards in pictures](06-pictures.md) | in the case and bare, floor plans, all layers, every screen |
| [Hardware](../hardware/README.md) | both boards compared, ordering at JLCPCB, soldering, checks, releases |
| [Winding guide](../hardware/WINDING.md) | the toroids, one by one |
| [The case](../hardware/CASE.md) | printing it and putting it together |
| [Library](../hardware/lib/README.md), [scripts](../hardware/tools/schgen/README.md) | for those who change the boards |

## Firmware and measurements

| Document | What is in it |
|---|---|
| [Firmware](../firmware/osw/README.md) | what it does, every screen, the calibrations, the console, the simulator |
| [Si5351 quick test](../firmware/si5351-quicktest/README.md) | the measurement you can repeat with a breadboard in one evening |
| [Measurements](../measurements/README.md) | the reports of every run on the bench |
| [Antenna tuner](../sim/tuner/README.md) | the concept of the tuner that goes under the radio, computed |

## In the browser

[3D model](https://technikweber.github.io/OpenShortWave/3d/) ·
[simulator](https://technikweber.github.io/OpenShortWave/sim/) ·
[web flasher](https://technikweber.github.io/OpenShortWave/flash/) ·
[front panel for the PC](https://technikweber.github.io/OpenShortWave/panel/) ·
[workshop with the guided checks](https://technikweber.github.io/OpenShortWave/workshop/)

## The state of the work

[Roadmap](05-roadmap.md) · [open tasks](../NEXT.md) · [history and decisions](../HISTORY.md) ·
[contributing](../CONTRIBUTING.md)

## Where things are in the repository

| Folder | What it holds |
|---|---|
| [`docs/`](.) | the documents above and their figures |
| [`hardware/`](../hardware/README.md) | both boards as KiCad 10 projects, the library, the scripts, the cases; CERN-OHL-P-2.0 |
| [`sim/`](../sim/README.md) | the calculations: polar transmitter, output stages, filters, receiver, toroids, tuner, mechanics |
| [`firmware/`](../firmware/README.md) | the firmware of the radio and the quick test, for the RP2350; MIT |
| [`tools/`](../tools/) | programs for the PC: quick test, bring-up |
| [`measurements/`](../measurements/README.md) | reports of the bench measurements |
| [`web/`](../web/) | the web pages: 3D model, simulator, web flasher, front panel, workshop |
