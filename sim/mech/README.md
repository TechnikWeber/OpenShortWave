# Bending of the board at the controls

The encoder and the two buttons are pressed from above, through the top plate (docs/01 §4.8). This script computes
how far the radio board gives way under them, held on standoffs at its mounting holes, and why it has six:
H1–H4 in the corners, H5 in the middle and H6 in front of the encoder. The PA25 and the tuner get the same six
holes, so the stack stands on columns of standoffs ([docs/01 §5.3](../../docs/01-architecture.md#53-jacks-at-the-rear-of-the-stack)).

```sh
.venv/bin/python sim/mech/plate.py            # about 20 s; figures and results.json go to results/
.venv/bin/python sim/mech/plate.py --mesh 5   # coarser mesh, for the convergence check
```

## Model

| What | Value | Note |
|---|---|---|
| Board | 225 × 120 × 1.6 mm, FR4, E = 20 GPa, ν = 0.14 | outline, holes and controls read from `osw-devboard.kicad_pcb` |
| Copper | left out | the planes make the real board stiffer: the numbers are on the safe side |
| Encoder SW1001 | 10 N, spread over 12 × 12 mm | a firm push on the knob; the pins and lugs carry it into the board |
| Buttons SW1002, SW1003 | 5 N each, over 6 × 6 mm | |
| Standoff, loose (pinned) | the board held at the centre of the hole, free to tilt | a loose screw, a soft spacer |
| Standoff, tight (clamped) | the board held flat over 5.5 × 5.5 mm | an M3 hex standoff, 5.5 mm across flats, with a tight screw |
| Elements | Kirchhoff plate, ACM rectangles (12 degrees of freedom), 2.5 mm, banded Cholesky in numpy | |

The real board lies between pinned and clamped, nearer to clamped with tight screws on metal standoffs.

**Checks.** A simply supported square plate with a point load in the middle gives w = 0.01161 P a² / D; the Navier
series (Timoshenko and Woinowsky-Krieger, *Theory of Plates and Shells*) gives 0.01160. With elements of 5, 2.5 and
1.25 mm the deflections below agree within about 1 %.

## Results

| Deflection, clamped – pinned | Encoder, 10 N | Button SW1002, 5 N | Button SW1003, 5 N |
|---|---|---|---|
| four corner holes H1–H4 | 1.2–3.0 mm | 0.51–1.3 mm | 0.39–1.1 mm |
| with H5 in the middle | 0.52–1.0 mm | 0.27–0.52 mm | 0.23–0.47 mm |
| with H5 and H6 in front of the encoder | 0.007–0.04 mm | 0.015–0.05 mm | 0.04–0.11 mm |

On the four corner holes alone the board gives 1–3 mm under the encoder: clearly felt at the knob, and every press
bends the solder joints around it. H5 in the middle cuts this by about a factor of 2.5; H6, 10.5 mm in front of the
encoder, brings it down to a few hundredths of a millimetre, the buttons included.

![Deflection of the board when the encoder is pushed, standoffs tight](results/fig1_deflection_map.png)

![Deflection under each control, from clamped to pinned](results/fig2_deflection_at_controls.png)

## What follows for the stack

- Every board of the stack has the six holes at the same places, and the standoffs at all six go down as columns to
  the floor of the case. Otherwise H5 and H6 of the radio stand on the middle of the board below, which bends
  instead.
- H5 sits at x 112.5, y 50 mm in the free field between the synthesizer and the relay driver; H6 at x 135.5,
  y 116 mm, 4 mm from the front edge like the corner holes. The modules keep both places free for the standoff.
