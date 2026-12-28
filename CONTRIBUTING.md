# Contributing to OpenShortWave

OpenShortWave is designed and its two boards, for 5 and 25 W, are placed and routed; nothing is built yet.
Comments on the architecture, the simulation, the schematic and the layout are worth more right now than code. Open an
[issue](https://github.com/TechnikWeber/OpenShortWave/issues/new/choose): its form asks which board you mean
([the two boards compared](hardware/README.md#the-two-boards)). What is open is in [NEXT.md](NEXT.md), what was decided
and why in [HISTORY.md](HISTORY.md).

A change of a circuit that both boards share goes into both ([shared circuits](hardware/README.md#shared-circuits)).

## Numbers

Every IMD, spur or current figure in the documentation comes out of `sim/` and can be re-derived by running it.
Please keep it that way: if you add a claim, add the calculation, and say which script produced it.

Where a figure comes from a datasheet, a measurement or a publication rather than a calculation, cite the document
and its version. A number without a source cannot be rechecked.

## Licences by directory

| Directory | Licence |
|---|---|
| `hardware/` | CERN-OHL-P-2.0 |
| `firmware/`, `sim/` and other code | MIT |
| `docs/`, figures, README text | CC BY 4.0 |

All three are permissive, so code from MIT-licensed projects can be used. Do not copy GPL code, and nothing from
projects under a no-derivatives licence such as CC BY-ND.

## Language

Everything in the repository is in English: documents, code, comments and figures. German is only in the owner's
[blog post](https://technikweber.github.io/2026/openshortwave-erst-gerechnet-dann-gebaut/), outside the repository.

## Voice recordings

Recordings used for simulations are personal data. They stay outside the repository, and `.gitignore` keeps the
common audio formats out.

## Style

Python 3 with numpy and matplotlib in `sim/`, four spaces. Charts follow the style set at the top of
`sim/polar/study.py`: one palette in a fixed order, recessive grid, a legend for two or more series, no dual axes.
