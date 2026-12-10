# Bending of the board at the controls

The encoder and the two buttons are pressed from above, through the top plate (docs/01 §4.8), and so is the
resistive touch of the 4″ display, which stands on standoffs on the board. This script computes how far the radio
board gives way under them, held on standoffs at its mounting holes, and why the stack has seven: H1–H4 in the
corners, H5 and H7 under the rear corners of the display and H6 in front of the encoder. The PA25 and the tuner get
the same seven holes, so the stack stands on columns of standoffs ([docs/01 §5.3](../../docs/01-architecture.md#53-jacks-at-the-rear-of-the-stack)).
H8 holds only the display, which stands on H3, H5, H7 and H8.

```sh
.venv/bin/python sim/mech/plate.py            # about 20 s; figures and results.json go to results/
.venv/bin/python sim/mech/plate.py --mesh 5   # coarser mesh, for the convergence check
```

## Model

| What | Value | Note |
|---|---|---|
| Board | 225 × 120 × 1.6 mm, FR4, E = 20 GPa, ν = 0.14 | outline, holes and controls read from `osw.kicad_pcb` |
| Copper | left out | the planes make the real board stiffer: the numbers are on the safe side |
| Encoder SW1001 | 10 N, spread over 12 × 12 mm | a firm push on the knob; the pins and lugs carry it into the board |
| Buttons SW1002, SW1003 | 5 N each, over 6 × 6 mm | |
| Touch over H7, over H8 | 5 N each, over the 5.5 × 5.5 mm face of the standoff | a firm press right over a corner of the display: its standoff carries the force into the board. The display itself is left out, which is on the safe side as well |
| Standoff, loose (pinned) | the board held at the centre of the hole, free to tilt | a loose screw, a soft spacer |
| Standoff, tight (clamped) | the board held flat over 5.5 × 5.5 mm | an M3 hex standoff, 5.5 mm across flats, with a tight screw |
| Elements | Kirchhoff plate, ACM rectangles (12 degrees of freedom), 2.5 mm, banded Cholesky in numpy | |

The real board lies between pinned and clamped, nearer to clamped with tight screws on metal standoffs.

**Checks.** A simply supported square plate with a point load in the middle gives w = 0.01161 P a² / D; the Navier
series (Timoshenko and Woinowsky-Krieger, *Theory of Plates and Shells*) gives 0.01160. With elements of 5, 2.5 and
1.25 mm the deflections below agree within about 1 %.

## Results

| Deflection, clamped – pinned | Encoder, 10 N | Button SW1002, 5 N | Button SW1003, 5 N | Touch over H7, 5 N | Touch over H8, 5 N |
|---|---|---|---|---|---|
| four corner holes H1–H4 | 1.2–3.0 mm | 0.51–1.3 mm | 0.39–1.1 mm | 0.18–0.39 mm | 0.81–1.8 mm |
| with H5 under the display | 0.42–0.81 mm | 0.23–0.45 mm | 0.21–0.42 mm | 0.17–0.38 mm | 0.32–0.60 mm |
| with H5 and H6 in front of the encoder | 0.007–0.04 mm | 0.015–0.055 mm | 0.04–0.11 mm | 0.17–0.37 mm | 0.08–0.18 mm |
| with H7 under the display as well (the stack) | 0.007–0.04 mm | 0.015–0.055 mm | 0.04–0.11 mm | 0 | 0.08–0.18 mm |

On the four corner holes alone the board gives 1–3 mm under the encoder: clearly felt at the knob, and every press
bends the solder joints around it. H5 under the display cuts this by about a factor of 3; H6, 10.5 mm in front of
the encoder, brings it down to a few hundredths of a millimetre, the buttons included. Until 10 December 2026 H5 sat
at x 112.5, y 50 mm, where it gave 0.52–1.0 mm under the encoder; with H6 the two places give the same.

The touch: a firm press right over a corner of the display goes down its standoff into the board. Over H7, in the
middle of the left edge, the board gave 0.17–0.37 mm on six holes, the same as on four: no column is near, the next
ones are H3 and H1, 55 and 57 mm away. So H7 became the seventh column on 10 December 2026: a press over it goes
straight down the column, and the other numbers stay as they are. Over H8, at the front edge between H3 and H6, the
board gives 0.08–0.18 mm on the seven columns; a column under H8 as well would take that to zero too, but is hardly
needed.

![Deflection of the board on the seven columns, standoffs tight: encoder, touch over H8](results/fig1_deflection_map.png)

![Deflection under each control, from clamped to pinned](results/fig2_deflection_at_controls.png)

## What follows for the stack

- Every board of the stack has the seven holes at the same places, and the standoffs at all seven go down as
  columns to the floor of the case. Otherwise H5, H6 and H7 of the radio stand on the board below between its
  holes, which bends instead.
- H5 sits at x 106, y 61.1 mm under the rear right corner of the display, H7 at x 4, y 61.1 mm under its rear left
  corner; both also hold the display. H6 sits at x 135.5, y 116 mm, 4 mm from the front edge like the corner holes.
  The modules keep the three places free for the standoff.
- H8 (x 106, y 116 mm) only carries the display's standoff on the radio board; nothing stands under it.
