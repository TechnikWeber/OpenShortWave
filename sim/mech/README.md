# Bending of the board at the controls

The encoder and the two buttons are pressed from above, through the top plate (docs/01 §4.8), and so is the
resistive touch of the 4″ display, which stands on standoffs on the board. At the rear edge a stiff coaxial cable
pulls at the antenna jack, up or down. This script computes how far the radio board gives way there, screwed down at
its mounting holes, for both boards:

- **The 25 W board** (280 × 150 mm) has fourteen holes:
  - ten that belong to it alone: H1 and H2 in the rear corners, H4 on the right edge, H6 in front of the encoder; since
    27 December 2026 H9 beside the antenna jack, H10 on the rear edge and H11 between the low-pass bank and the
    networks; since 28 December H12 between the microphone and the phones jack, H13 left of the heat sink and H14 in the
    corner right of it;
  - H3, H5, H7 and H8, on which the display stands.
- **The 5 W board** (225 × 120 mm) has ten: six of its own, H1, H2 and H4 in three corners, H6 in front of the encoder
  and since 28 December 2026 (v0.3) H9 beside the antenna jack and H10 between the microphone and the phones jack; and
  the same four for the display.

A hole is held by a boss of the case ([figure](../../hardware/osw-25w/README.md#fastening-in-the-case)) or, in a stack
with the tuner, by a standoff ([docs/01 §5.3](../../docs/01-architecture.md#53-jacks-at-the-rear-of-the-stack)): the
calculation is the same. H3, H5 and H7 can stand on the case too, when their bosses let the screws of the display's
standoffs through; the tables show the board with them and without. H8 holds only the display.

```sh
.venv/bin/python sim/mech/plate.py                       # both boards, about a minute; results/25w and results/5w
.venv/bin/python sim/mech/plate.py --board 5w            # one of them
.venv/bin/python sim/mech/plate.py --board 5w --mesh 5   # coarser mesh, for the convergence check
```

## Model

| What | Value | Note |
|---|---|---|
| Board | 280 × 150 mm (25 W) or 225 × 120 mm (5 W), 1.6 mm FR4, E = 20 GPa, ν = 0.14 | outline, holes and controls read from the `osw.kicad_pcb` of the board |
| Copper | left out | the planes make the real board stiffer: the numbers are on the safe side |
| Encoder SW1001 | 10 N, spread over 12 × 12 mm | a firm push on the knob; the pins and lugs carry it into the board |
| Buttons SW1002, SW1003 | 5 N each, over 6 × 6 mm | |
| Touch over H7, over H8 | 5 N each, over the 5.5 × 5.5 mm face of the standoff | a firm press right over a corner of the display: its standoff carries the force into the board. The display itself is left out, which is on the safe side as well |
| Antenna jack J901 | 20 N, over 10 × 10 mm | a stiff coaxial cable, or the hand that plugs it: up or down |
| Microphone jack J1002 | 10 N, over 10 × 10 mm | the same at the front, with its thin cable |
| Heat sink (25 W board) | 5 N over the spacer MP805, 5.5 × 5.5 mm | a push on its front right corner |
| Hole, loose (pinned) | the board held at the centre of the hole, free to tilt | a loose screw, a soft boss |
| Hole, tight (clamped) | the board held flat over 5.5 × 5.5 mm | a boss of the case or an M3 hex standoff of that width, with a tight screw |
| Stiffness of the heat sink | left out | it rests on five spacers and would stiffen the front right corner: on the safe side as well |
| Elements | Kirchhoff plate, ACM rectangles (12 degrees of freedom), 2.5 mm, banded Cholesky in numpy | |

The real board lies between pinned and clamped, nearer to clamped with tight screws on metal bosses.

**Checks.** A simply supported square plate with a point load in the middle gives w = 0.01161 P a² / D; the Navier
series (Timoshenko and Woinowsky-Krieger, *Theory of Plates and Shells*) gives 0.01160. With elements of 1.25 mm the
deflections on all holes and on the board's own ones change by 7 % at most, nearly all of them downwards, those below
0.05 mm by 0.003 mm at most. Elements of 5 mm are too coarse for the microphone jack beside its hole: up to 14 %.

## Results: the 25 W board

| Deflection, clamped – pinned | Encoder, 10 N | Button SW1002, 5 N | Button SW1003, 5 N | Touch over H7, 5 N | Touch over H8, 5 N | Antenna jack, 20 N | Microphone jack, 10 N | Heat sink, front right, 5 N |
|---|---|---|---|---|---|---|---|---|
| three corners and H4 on the right edge | 2.7–5.9 mm | 1.7–3.4 mm | 1.8–3.4 mm | 0.27–0.59 mm | 1.4–3.0 mm | 4.6–11 mm | 0.40–1.5 mm | 2.1–3.0 mm |
| with H5 and H7 under the display | 0.46–0.99 mm | 0.51–0.90 mm | 0.63–1.1 mm | 0 | 0.36–0.73 mm | 3.1–5.8 mm | 0.26–0.65 mm | 1.9–2.7 mm |
| with H6 in front of the encoder | 0.016–0.054 mm | 0.058–0.16 mm | 0.15–0.31 mm | 0 | 0.039–0.12 mm | 3.0–4.8 mm | 0.23–0.56 mm | 1.6–2.1 mm |
| with H9, H10 and H11 at the rear | 0.016–0.051 mm | 0.053–0.14 mm | 0.13–0.26 mm | 0 | 0.039–0.11 mm | 0.052–0.16 mm | 0.23–0.54 mm | 1.5–2.0 mm |
| with H12 and H13 at the front | 0.015–0.049 mm | 0.013–0.035 mm | 0.006–0.024 mm | 0 | 0.031–0.065 mm | 0.052–0.16 mm | 0.013–0.050 mm | 1.1–1.4 mm |
| **with H14 in the front right corner: all** | 0.015–0.049 mm | 0.013–0.034 mm | 0.006–0.024 mm | 0 | 0.031–0.065 mm | 0.052–0.16 mm | 0.013–0.050 mm | 0.005–0.041 mm |
| all but the display's H3, H5 and H7 | 0.020–0.090 mm | 0.014–0.037 mm | 0.006–0.026 mm | 0.45–0.88 mm | 0.032–0.070 mm | 0.052–0.16 mm | 0.023–0.12 mm | 0.005–0.041 mm |

On H1–H4 alone the board gives 3–6 mm under the encoder: clearly felt at the knob, and every press bends the solder
joints around it. H4 sits on the right edge (y 50.5 mm), between the low-pass bank and the networks. H5 and H7 under the
display cut the bending by about a factor of 6; H6, 14.5 mm in front of the encoder, brings it down to a few hundredths
of a millimetre.

On 29 December 2026 the encoder moved 9 mm to the left and 4 mm to the rear on both boards, for a larger knob, and H6
9 mm to the left with it. Its axis then lies 14.5 instead of 10.5 mm behind H6, and 10 N bend the board there by
0.015–0.049 instead of 0.007–0.034 mm, which nobody feels. The touch over H8 gains, as H6 came closer: 0.031–0.065
instead of 0.062–0.10 mm.

The rear: until 27 December 2026 nothing held the board between H1 and H2, 272 mm apart, and the antenna jack sits in
the middle between them. A cable that pulls with 20 N, 2 kg, bent the board there by 3–5 mm, close to the low-pass
toroids and the ceramic capacitors around them. H9, 15.5 mm beside the jack, and H10 between the jack and H1 bring
that down to 0.05–0.16 mm. H11 holds the middle of the right half, where the heavy T106 toroids stand; under these
loads it changes little.

The front: until 28 December 2026 the front spacers of the heat sink, MP804 and MP805, were to carry the board, on hex
standoffs from below. The owner wanted plain holes instead, so that the board lies flat in the case and no part hangs
under it:

- H12, 12 mm beside the microphone jack, takes the push of a plug or a pull at its cable: 0.01–0.05 instead of
  0.23–0.54 mm.
- H13, 13 mm beside the button SW1003, takes both buttons down to 0.006–0.035 mm.
- H14 holds the corner with the heat sink, which weighs most: without it 5 N there bend the board by 1.1–1.4 mm, with it
  by 0.005–0.04 mm. It needs the 5 mm by which the board grew at its right edge.

The touch: a firm press right over a corner of the display goes down its standoff into the board. When H3, H5 and H7
stand on the case, it goes straight down; when the display's standoffs hang free, the board gives 0.45–0.88 mm over
H7, in the middle of the left edge, which is felt but harms nothing. Over H8, between H12 and H6, it gives 0.03–0.07 mm
either way. The encoder, the buttons and the jacks hardly care.

![Deflection of the 25 W board on all thirteen holes, screws tight: encoder, touch over H8, antenna jack](results/25w/fig1_deflection_map.png)

![Deflection under each part of the 25 W board, from clamped to pinned](results/25w/fig2_deflection_at_controls.png)

## Results: the 5 W board

| Deflection, clamped – pinned | Encoder, 10 N | Button SW1002, 5 N | Button SW1003, 5 N | Touch over H7, 5 N | Touch over H8, 5 N | Antenna jack, 20 N | Microphone jack, 10 N |
|---|---|---|---|---|---|---|---|
| four corners | 1.2–3.1 mm | 0.51–1.3 mm | 0.39–1.1 mm | 0.17–0.39 mm | 0.81–1.8 mm | 1.8–4.7 mm | 0.36–1.2 mm |
| with H5 and H7 under the display | 0.33–0.66 mm | 0.23–0.44 mm | 0.21–0.41 mm | 0 | 0.32–0.59 mm | 1.1–2.1 mm | 0.26–0.64 mm |
| with H6 in front of the encoder | 0.016–0.053 mm | 0.040–0.10 mm | 0.072–0.16 mm | 0 | 0.040–0.11 mm | 1.1–2.0 mm | 0.23–0.55 mm |
| with H9 at the rear | 0.016–0.053 mm | 0.039–0.10 mm | 0.072–0.16 mm | 0 | 0.040–0.10 mm | 0.015–0.091 mm | 0.23–0.54 mm |
| **with H10 at the front: all** | 0.016–0.053 mm | 0.039–0.095 mm | 0.072–0.15 mm | 0 | 0.031–0.071 mm | 0.015–0.091 mm | 0.014–0.051 mm |
| all but the display's H3, H5 and H7 | 0.021–0.090 mm | 0.040–0.098 mm | 0.073–0.15 mm | 0.28–0.59 mm | 0.032–0.078 mm | 0.015–0.093 mm | 0.024–0.12 mm |

The board is smaller and has a hole in each corner, so it gives less way; H5, H6 and H7 do the same as on the 25 W
board. At the rear, H1 and H2 stand 217 mm apart with the antenna jack between them, and 20 N at the cable bend the
board there by 1.1–2.0 mm. The place of the hole decides: at (119, 4), the middle between the corners, where it was
planned first, 0.5–0.9 mm would be left; H9 at (153, 4), 9.5 mm beside the jack, leaves 0.02–0.09 mm. For it the
resistor R907 moved to the other side of the jack. H10 does for the microphone jack what H12 does on the 25 W board.

![Deflection of the 5 W board on all nine holes, screws tight: encoder, touch over H8, antenna jack](results/5w/fig1_deflection_map.png)

![Deflection under each part of the 5 W board, from clamped to pinned](results/5w/fig2_deflection_at_controls.png)

## What follows for the case and the stack

- **In a case of its own** the board lies on a boss at each of its own holes, ten or six; bosses under H3, H5 and H7 as
  well make the left edge of the touch stiff.
- **In the stack** every board has the holes of its radio board at the same places, and the standoffs at all of them go
  down as columns to the floor of the case. Otherwise the inner columns of the radio stand on the board below between
  its holes, which bends instead. The modules keep these places free.
- H8 only carries the display's standoff on the radio board; nothing stands under it.

| Hole | 25 W board, x, y [mm] | 5 W board, x, y [mm] | Where |
|---|---|---|---|
| H1, H2 | 4, 4; 276, 4 | 4, 4; 221, 4 | rear corners |
| H4 | 276, 50.5 | 221, 116 | right edge; front right corner |
| H6 | 126.5, 146 | 126.5, 116 | in front of the encoder |
| H9 | 178, 4 | 153, 4 | beside the antenna jack |
| H10 (25 W) | 119, 4 | – | rear edge |
| H11 (25 W) | 216, 52.5 | – | between the low-pass bank and the networks |
| H12; on the 5 W board H10 | 51, 146 | 51, 116 | between the microphone and the phones jack |
| H13 (25 W) | 171.6, 146.6 | – | left of the heat sink |
| H14 (25 W) | 276, 146 | – | front right corner |
| H3, H7 | 4, 146; 4, 91.1 | 4, 116; 4, 61.1 | left corners of the display |
| H5, H8 | 106.04, 91.1; 106.04, 146 | 106.04, 61.1; 106.04, 116 | right corners of the display |
