# Bending of the board at the controls

The encoder and the two buttons are pressed from above, through the top plate (docs/01 §4.8), and so is the
resistive touch of the 4″ display, which stands on standoffs on the board. At the rear edge a stiff coaxial cable
pulls at the antenna jack, up or down. This script computes how far the radio board gives way there, held on
standoffs at its mounting holes, for both boards:

- **The 25 W board** (275 × 150 mm) stands on twelve columns:
  - H1–H3 in three corners and H4 on the right edge;
  - H5 and H7 under the rear corners of the display, H6 in front of the encoder;
  - the spacers MP804 and MP805 at the front corners of the heat sink, which take the heat sink's screws from below and
    stand on the case with a male-female M3 hex spacer;
  - since 27 December 2026 H9 beside the antenna jack, H10 on the rear edge and H11 between the low-pass bank and the
    networks. The owner had asked where the board is screwed down now that the heat sink takes its front right corner;
    the calculation then showed the weak place at the rear.
- **The 5 W board** (225 × 120 mm) stands on eight: H1–H4 in the corners, H5, H6 and H7 as above, and since
  28 December 2026 (v0.3) H9 beside the antenna jack.

The tuner of the stack gets the same holes as its radio board, so the stack stands on columns of standoffs
([docs/01 §5.3](../../docs/01-architecture.md#53-jacks-at-the-rear-of-the-stack)). H8 holds only the display, which
stands on H3, H5, H7 and H8.

```sh
.venv/bin/python sim/mech/plate.py                       # both boards, about a minute; results/25w and results/5w
.venv/bin/python sim/mech/plate.py --board 5w            # one of them
.venv/bin/python sim/mech/plate.py --board 5w --mesh 5   # coarser mesh, for the convergence check
```

## Model

| What | Value | Note |
|---|---|---|
| Board | 275 × 150 mm (25 W) or 225 × 120 mm (5 W), 1.6 mm FR4, E = 20 GPa, ν = 0.14 | outline, holes and controls read from the `osw.kicad_pcb` of the board |
| Copper | left out | the planes make the real board stiffer: the numbers are on the safe side |
| Encoder SW1001 | 10 N, spread over 12 × 12 mm | a firm push on the knob; the pins and lugs carry it into the board |
| Buttons SW1002, SW1003 | 5 N each, over 6 × 6 mm | |
| Touch over H7, over H8 | 5 N each, over the 5.5 × 5.5 mm face of the standoff | a firm press right over a corner of the display: its standoff carries the force into the board. The display itself is left out, which is on the safe side as well |
| Antenna jack J901 | 20 N, over 10 × 10 mm | a stiff coaxial cable, or the hand that plugs it: up or down |
| Standoff, loose (pinned) | the board held at the centre of the hole, free to tilt | a loose screw, a soft spacer |
| Standoff, tight (clamped) | the board held flat over 5.5 × 5.5 mm | an M3 hex standoff, 5.5 mm across flats, with a tight screw |
| Heat sink (25 W board) | left out | it rests on five spacers and would stiffen the front right corner: on the safe side as well |
| Elements | Kirchhoff plate, ACM rectangles (12 degrees of freedom), 2.5 mm, banded Cholesky in numpy | |

The real board lies between pinned and clamped, nearer to clamped with tight screws on metal standoffs.

**Checks.** A simply supported square plate with a point load in the middle gives w = 0.01161 P a² / D; the Navier
series (Timoshenko and Woinowsky-Krieger, *Theory of Plates and Shells*) gives 0.01160. With elements of 5 and 1.25 mm
the deflections below change by 3 % at most, those below 0.05 mm by 0.002 mm at most.

## Results: the 25 W board

| Deflection, clamped – pinned | Encoder, 10 N | Button SW1002, 5 N | Button SW1003, 5 N | Touch over H7, 5 N | Touch over H8, 5 N | Antenna jack, 20 N |
|---|---|---|---|---|---|---|
| three corners and H4 on the right edge | 3.0–6.2 mm | 1.7–3.3 mm | 1.7–3.3 mm | 0.27–0.59 mm | 1.4–2.9 mm | 4.3–10.4 mm |
| with H5 under the display | 0.69–1.4 mm | 0.51–0.94 mm | 0.63–1.1 mm | 0.26–0.57 mm | 0.37–0.76 mm | 3.0–5.7 mm |
| with H5 and H6 in front of the encoder | 0.007–0.037 mm | 0.019–0.078 mm | 0.078–0.20 mm | 0.26–0.54 mm | 0.085–0.19 mm | 2.9–4.9 mm |
| with H7 under the display as well | 0.007–0.037 mm | 0.019–0.078 mm | 0.078–0.20 mm | 0 | 0.084–0.19 mm | 2.9–4.8 mm |
| with MP804 and MP805 under the heat sink | 0.006–0.033 mm | 0.009–0.027 mm | 0.010–0.027 mm | 0 | 0.084–0.16 mm | 2.9–4.5 mm |
| **with H9, H10 and H11 at the rear (the stack)** | 0.006–0.032 mm | 0.009–0.026 mm | 0.010–0.027 mm | 0 | 0.084–0.15 mm | 0.05–0.16 mm |

On H1–H4 alone the board gives 3–6 mm under the encoder: clearly felt at the knob, and every press bends the solder
joints around it. H4 sits on the right edge (x 271, y 50.5 mm), between the low-pass bank and the networks, because the
heat sink takes the front right corner. H5 under the display cuts the bending by about a factor of 4; H6, 10.5 mm in
front of the encoder, brings it down to a few hundredths of a millimetre. The buttons sit 14.5 and 26.5 mm to the right
of the encoder, towards the heat sink: on seven columns SW1003 still gives 0.08–0.20 mm. MP804 and MP805, at the front
corners of the heat sink, stand on the case as columns as well, and take both buttons down to 0.01–0.03 mm.

The touch: a firm press right over a corner of the display goes down its standoff into the board. Over H7, in the
middle of the left edge, the board gives 0.26–0.54 mm on six holes: no column is near. H7 is a column, so a press
over it goes straight down, and the other numbers stay as they are. Over H8, at the front edge between H3 and H6, the
board gives 0.08–0.15 mm; a column under H8 as well would take that to zero too, but is hardly needed.

The rear: until 27 December 2026 no column stood between H1 and H2, 267 mm apart, and the antenna jack sits in the
middle between them. A cable that pulls with 20 N, 2 kg, bent the board there by 3–5 mm, close to the low-pass
toroids and the ceramic capacitors around them. H9, 15.5 mm beside the jack, and H10 between the jack and H1 bring
that down to 0.05–0.16 mm. H11 holds the middle of the right half, where the heavy T106 toroids stand; under these
loads it changes little.

![Deflection of the 25 W board on the twelve columns, standoffs tight: encoder, touch over H8, antenna jack](results/25w/fig1_deflection_map.png)

![Deflection under each control of the 25 W board, from clamped to pinned](results/25w/fig2_deflection_at_controls.png)

## Results: the 5 W board

| Deflection, clamped – pinned | Encoder, 10 N | Button SW1002, 5 N | Button SW1003, 5 N | Touch over H7, 5 N | Touch over H8, 5 N | Antenna jack, 20 N |
|---|---|---|---|---|---|---|
| four corners | 1.2–3.0 mm | 0.51–1.3 mm | 0.39–1.1 mm | 0.17–0.39 mm | 0.81–1.8 mm | 1.8–4.7 mm |
| with H5 under the display | 0.42–0.81 mm | 0.23–0.45 mm | 0.21–0.42 mm | 0.17–0.38 mm | 0.32–0.60 mm | 1.1–2.1 mm |
| with H5 and H6 in front of the encoder | 0.007–0.037 mm | 0.015–0.056 mm | 0.045–0.11 mm | 0.17–0.37 mm | 0.084–0.18 mm | 1.1–2.0 mm |
| with H7 under the display as well (v0.2) | 0.007–0.037 mm | 0.015–0.056 mm | 0.045–0.11 mm | 0 | 0.084–0.18 mm | 1.1–2.0 mm |
| **with H9 beside the antenna jack (the stack)** | 0.007–0.037 mm | 0.015–0.055 mm | 0.044–0.11 mm | 0 | 0.084–0.17 mm | 0.015–0.091 mm |

The board is smaller and has a column in each corner, so it gives less way; H5, H6 and H7 do the same as on the 25 W
board. At the rear, H1 and H2 stand 217 mm apart with the antenna jack between them, and 20 N at the cable bend the
board there by 1.1–2.0 mm. The place of the hole decides: at (119, 4), the middle between the corners, where it was
planned first, 0.5–0.9 mm would be left; H9 at (153, 4), 9.5 mm beside the jack, leaves 0.02–0.09 mm. For it the
resistor R907 moved to the other side of the jack.

![Deflection of the 5 W board on the eight columns, standoffs tight: encoder, touch over H8, antenna jack](results/5w/fig1_deflection_map.png)

![Deflection under each control of the 5 W board, from clamped to pinned](results/5w/fig2_deflection_at_controls.png)

## What follows for the stack

- Every board of the stack has the holes of its radio board at the same places, and the standoffs at all of them go down
  as columns to the floor of the case. Otherwise the inner columns of the radio stand on the board below between its
  holes, which bends instead.

On the 25 W board:

- H5 sits at x 106, y 91.1 mm under the rear right corner of the display, H7 at x 4, y 91.1 mm under its rear left
  corner; both also hold the display. H6 sits at x 135.5, y 146 mm, 4 mm from the front edge like the corner holes.
  MP804 (x 180, y 140.5 mm) and MP805 (x 267, y 140.5 mm) are the front spacers of the heat sink: a male-female M3
  hex spacer screws into the heat sink through the board and stands on the case.
- H9 sits at x 178, y 4 mm beside the antenna jack, H10 at x 119, y 4 mm on the rear edge, H11 at x 216, y 52.5 mm.
  The modules keep all these places free for the standoff.
- H8 (x 106, y 146 mm) only carries the display's standoff on the radio board; nothing stands under it.

On the 5 W board:

- H5 sits at x 106, y 61.1 mm and H7 at x 4, y 61.1 mm under the rear corners of the display, H6 at x 135.5, y 116 mm in
  front of the encoder, H9 at x 153, y 4 mm beside the antenna jack.
- H8 (x 106, y 116 mm) only carries the display's standoff.
