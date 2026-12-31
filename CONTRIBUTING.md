# Contributing to OpenShortWave

## Help build the first prototypes

I’m Philipp, DL4PW. Both PCB layouts are ready, and I plan to build the 25 W version first.
If you’d like to join in, [join the OpenShortWave chat on Discord](https://discord.gg/3g5RCQpu8F)
or [say hello in GitHub Discussions](https://github.com/TechnikWeber/OpenShortWave/discussions).
Tell me which board interests you and what you’d like to try.

We’re also looking for donors to help pay for the first prototype PCBs and components.
If you’d like to help, you can [donate on Ko-fi](https://ko-fi.com/technikweber).
Donations are voluntary and don’t reserve a radio or kit. [How donations are used](DONATE.md)

- **Review a circuit.** Pick one section of the [25 W](hardware/osw-25w/REVIEW.md) or
  [5 W](hardware/osw-5w/REVIEW.md) design and check the schematic, layout or simulation.
  If you spot a problem, [open an issue](https://github.com/TechnikWeber/OpenShortWave/issues/new/choose)
  with the board version and component references.
- **Build and test.** If you can help assemble a board or measure a filter response, let me know
  what equipment you have so we can plan the first tests together.

See [NEXT.md](NEXT.md) for open tasks, [HISTORY.md](HISTORY.md) for past decisions and
[the board comparison](hardware/README.md#the-two-boards) for differences between versions.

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
