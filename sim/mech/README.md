# Bending of the board at the controls

The encoder and the two buttons are pressed from above, through the top plate (docs/01 §4.8), and so is the
resistive touch of the 4″ display, which stands on standoffs on the board. At the rear edge a stiff coaxial cable
pulls at the antenna jack, up or down. This script computes how far the radio board gives way there, held on
standoffs at its mounting holes, and why board v0.3 (275 × 150 mm, 25 W) stands on twelve columns:

- H1–H3 in three corners and H4 on the right edge;
- H5 and H7 under the rear corners of the display, H6 in front of the encoder;
- the spacers MP804 and MP805 at the front corners of the heat sink, which take the heat sink's screws from below and
  stand on the case with a male-female M3 hex spacer;
- since 27 December 2026 H9 beside the antenna jack, H10 on the rear edge and H11 between the low-pass bank and the
  networks. The owner had asked where the board is screwed down now that the heat sink takes its front right corner;
  the calculation then showed the weak place at the rear.

The tuner of the stack gets the same holes, so the stack stands on columns of standoffs
([docs/01 §5.3](../../docs/01-architecture.md#53-jacks-at-the-rear-of-the-stack)). H8 holds only the display, which
stands on H3, H5, H7 and H8. v0.2 (225 × 120 mm) had seven columns; its version of this page is on the tag `osw-v0.2`.

```sh
.venv/bin/python sim/mech/plate.py            # about 40 s; figures and results.json go to results/
.venv/bin/python sim/mech/plate.py --mesh 5   # coarser mesh, for the convergence check
```

## Model

| What | Value | Note |
|---|---|---|
| Board | 275 × 150 × 1.6 mm, FR4, E = 20 GPa, ν = 0.14 | outline, holes and controls read from `osw.kicad_pcb` |
| Copper | left out | the planes make the real board stiffer: the numbers are on the safe side |
| Encoder SW1001 | 10 N, spread over 12 × 12 mm | a firm push on the knob; the pins and lugs carry it into the board |
| Buttons SW1002, SW1003 | 5 N each, over 6 × 6 mm | |
| Touch over H7, over H8 | 5 N each, over the 5.5 × 5.5 mm face of the standoff | a firm press right over a corner of the display: its standoff carries the force into the board. The display itself is left out, which is on the safe side as well |
| Antenna jack J901 | 20 N, over 10 × 10 mm | a stiff coaxial cable, or the hand that plugs it: up or down |
| Standoff, loose (pinned) | the board held at the centre of the hole, free to tilt | a loose screw, a soft spacer |
| Standoff, tight (clamped) | the board held flat over 5.5 × 5.5 mm | an M3 hex standoff, 5.5 mm across flats, with a tight screw |
| Heat sink | left out | it rests on five spacers and would stiffen the front right corner: on the safe side as well |
| Elements | Kirchhoff plate, ACM rectangles (12 degrees of freedom), 2.5 mm, banded Cholesky in numpy | |

The real board lies between pinned and clamped, nearer to clamped with tight screws on metal standoffs.

**Checks.** A simply supported square plate with a point load in the middle gives w = 0.01161 P a² / D; the Navier
series (Timoshenko and Woinowsky-Krieger, *Theory of Plates and Shells*) gives 0.01160. With elements of 5 and 1.25 mm
the deflections below change by 3 % at most, those below 0.05 mm by 0.002 mm at most.

## Results

| Deflection, clamped – pinned | Encoder, 10 N | Button SW1002, 5 N | Button SW1003, 5 N | Touch over H7, 5 N | Touch over H8, 5 N | Antenna jack, 20 N |
|---|---|---|---|---|---|---|
| three corners and H4 on the right edge | 3.0–6.2 mm | 1.7–3.3 mm | 1.7–3.3 mm | 0.27–0.59 mm | 1.4–2.9 mm | 4.3–10.4 mm |
| with H5 under the display | 0.69–1.4 mm | 0.51–0.94 mm | 0.63–1.1 mm | 0.26–0.57 mm | 0.37–0.76 mm | 3.0–5.7 mm |
| with H5 and H6 in front of the encoder | 0.007–0.037 mm | 0.019–0.078 mm | 0.078–0.20 mm | 0.26–0.54 mm | 0.085–0.19 mm | 2.9–4.9 mm |
| with H7 under the display as well | 0.007–0.037 mm | 0.019–0.078 mm | 0.078–0.20 mm | 0 | 0.084–0.19 mm | 2.9–4.8 mm |
| with MP804 and MP805 under the heat sink | 0.006–0.033 mm | 0.009–0.027 mm | 0.010–0.027 mm | 0 | 0.084–0.16 mm | 2.9–4.5 mm |
| **with H9, H10 and H11 at the rear (the stack)** | 0.006–0.032 mm | 0.009–0.026 mm | 0.010–0.027 mm | 0 | 0.084–0.15 mm | 0.05–0.16 mm |

On H1–H4 alone the board gives 3–6 mm under the encoder: clearly felt at the knob, and every press bends the solder
joints around it. The board of v0.3 is larger than that of v0.2, and H4 sits on the right edge (x 271, y 50.5 mm),
between the low-pass bank and the networks, because the heat sink takes the front right corner. H5 under the display
cuts the bending by about a factor of 4; H6, 10.5 mm in front of the encoder, brings it down to a few hundredths of a
millimetre. The buttons sit 14.5 and 26.5 mm to the right of the encoder, towards the heat sink: on seven columns
SW1003 still gives 0.08–0.20 mm. MP804 and MP805, at the front corners of the heat sink, stand on the case as columns
as well, and take both buttons down to 0.01–0.03 mm.

The touch: a firm press right over a corner of the display goes down its standoff into the board. Over H7, in the
middle of the left edge, the board gives 0.26–0.54 mm on six holes: no column is near. H7 is a column, so a press
over it goes straight down, and the other numbers stay as they are. Over H8, at the front edge between H3 and H6, the
board gives 0.08–0.15 mm; a column under H8 as well would take that to zero too, but is hardly needed.

The rear: until 27 December 2026 no column stood between H1 and H2, 267 mm apart, and the antenna jack sits in the
middle between them. A cable that pulls with 20 N, 2 kg, bent the board there by 3–5 mm, close to the low-pass
toroids and the ceramic capacitors around them. H9, 15.5 mm beside the jack, and H10 between the jack and H1 bring
that down to 0.05–0.16 mm. H11 holds the middle of the right half, where the heavy T106 toroids stand; under these
loads it changes little.

![Deflection of the board on the twelve columns, standoffs tight: encoder, touch over H8, antenna jack](results/fig1_deflection_map.png)

![Deflection under each control, from clamped to pinned](results/fig2_deflection_at_controls.png)

## What follows for the stack

- Every board of the stack has these holes at the same places, and the standoffs at all of them go down as
  columns to the floor of the case. Otherwise the inner columns of the radio, H5–H7, H9–H11, MP804 and MP805, stand
  on the board below between its holes, which bends instead.
- H5 sits at x 106, y 91.1 mm under the rear right corner of the display, H7 at x 4, y 91.1 mm under its rear left
  corner; both also hold the display. H6 sits at x 135.5, y 146 mm, 4 mm from the front edge like the corner holes.
  MP804 (x 180, y 140.5 mm) and MP805 (x 267, y 140.5 mm) are the front spacers of the heat sink: a male-female M3
  hex spacer screws into the heat sink through the board and stands on the case.
- H9 sits at x 178, y 4 mm beside the antenna jack, H10 at x 119, y 4 mm on the rear edge, H11 at x 216, y 52.5 mm.
  The modules keep all these places free for the standoff.
- H8 (x 106, y 146 mm) only carries the display's standoff on the radio board; nothing stands under it.
