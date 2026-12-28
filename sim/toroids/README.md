# Inductance of the hand-wound toroids

The series inductors of the class E stages and the coils of the low-pass filters are wound by hand on iron powder
cores. Until 28 December 2026 their turns came from A_L × turns². That holds for many turns spread evenly over the
whole core, as Micrometals measures A_L. These coils have 2 to 24 turns on cores with a permeability of only 4 to 10,
and much of the flux closes around the single turns through the air. They would have come out 5 to 64 % above the design
even spread as wide as they go. Trimming does not bring them down either: pushing the turns together only raises the
inductance. The 20 m stage of the 25 W board would have given 4 W.

`toroids.py` computes the real windings: how many turns each coil needs, how far pushing the turns together trims it,
what a deviation costs, the loss, and the coupling from coil to coil. The
[winding guide](../../hardware/WINDING.md) takes its numbers from here.

Since 28 December 2026 the schematics, the parts lists and the 3D models of both boards have the turns computed here, one
or two fewer. No coil is wound yet: the [first ones](../../hardware/WINDING.md#try-the-numbers-on-one-coil-first) will
be measured against these numbers.

```sh
.venv/bin/python sim/toroids/toroids.py                      # every winding of both boards, a good minute
.venv/bin/python sim/toroids/toroids.py --check              # the model against formulas and measurements, 40 s
.venv/bin/python sim/toroids/toroids.py --power              # what it does to the class E stages, two minutes
.venv/bin/python sim/toroids/toroids.py --one "T68-6 8t"     # a winding of your own: [--wire 0.8] [--loose 0.4]
```

The tables and figures go to `results/`; `--power` adds to the results of the first command, so it comes after it.

## Model

- **Core:** a ring with the outer and inner diameter, the height and the section of the data sheet, of constant
  permeability. It answers the field of the wire with a magnetic charge on its surface (boundary elements, panels of
  0.5 mm). The ring looks the same from every angle, so the equations fall apart into a small system for each harmonic
  around the axis.
- **Wire:** its real path, turn by turn, with its ends to the pads
  ([toroid3d.py](../../hardware/tools/schgen/toroid3d.py) has the cores and the pads). Biot and Savart give its field.
  The inductance is the flux through the wire's own path: its own in air, plus that of the magnetized core.
- **Permeability:** for each core the one with which the test winding of its data sheet, 25 or 100 turns spread evenly
  over the whole core, gives A_L: 10.1–10.5 for mix 2, 7.5–8.6 for mix 6, 3.7 for mix 17 (Micrometals names 10, 8.5 and
  4). The same for A_L −5 % and +5 %, the tolerance.
- **Assumptions:** the core's coating is 0.2 mm thick, and the wire stands 0.3 of its diameter off it, because it bends
  around the edges in an arc.
- **Ground plane:** under the T106, which lie on the board, as mirror images. It takes 3 to 11 % off. Under the
  standing cores it takes 1 % off and is left out.
- **Loss:** of the core from the field in it, with the formula of the data sheet; of the wire from the skin effect and
  the field of the other turns and the core across it.

## Checks

| `--check` | Model | Expected |
|---|---|---|
| Ring of wire in air | 41.25 nH | 41.22 nH, formula |
| Permeability 2000, 30 turns over 300° and over 200° | 807.5 and 810.8 µH | 805.6 µH, the ring's formula: the flux stays in the core |
| Panels half as large | 413.9 nH | 414.0 nH |
| Coupling, computed from either coil | | 0.2 % apart |
| 15 windings of 10 to 25 turns on a T37-6, measured by [QRP Labs](https://qrp-labs.com/images/lpfkit/toroid.pdf) | on average +0.7 %, each within 4 % | A_L × turns² is 11.5 % too low on average |
| 6 turns pushed together to 79° on a T106-2, measured by [DK3BA](https://www.uni-due.de/imperia/md/content/hft/papers/measuring_and_understanding_rf_coils_using_a_vna.pdf) | 1.04 µH | 1.01 µH; A_L × turns² gives 0.49 µH |
| Q of the data sheets' windings | 0.8 to 1.3 times | the least Q of the data sheet |

![Left the model against 15 measured windings on a T37-6, right the inductance over A_L times turns squared against the angle of the winding](results/fig1_model.png)

## Turns

As many turns as leave a core with the largest A_L of its tolerance at most 2 % above the design when they are spread
evenly, 6 % in the low-pass, which hardly feels it ([below](#how-exact-a-coil-must-be)). Then every core reaches its
value by pushing the turns together. "They give" runs from spread evenly to touching each other.

**5 W board**

| Band | Part | Core | Design | Turns from A_L | They give at least | Turns | They give | Wire and core at full power | Q |
|---|---|---|---|---|---|---|---|---|---|
| 80 m | L1101 | T68-6 | 2.27 µH | 22 | 2.48 µH, +9 % | **20** | −9 % to +14 % | 0.05 + 0.04 W | 175 |
| 80 m | L1201, L1203 | T50-2 | 2.59 µH | 23 | 2.81 µH, +8 % | **22** | −1 % to +22 % | 0.04 + 0.04 W | 142 |
| 80 m | L1202 | T50-2 | 2.82 µH | 24 | 3.05 µH, +8 % | **23** | 0 % to +19 % | 0.04 + 0.05 W | 141 |
| 40 m | L1111 | T68-6 | 1.36 µH | 17 | 1.50 µH, +11 % | **15** | −13 % to +29 % | 0.05 + 0.06 W | 176 |
| 40 m | L1211, L1213 | T37-6 | 1.39 µH | 22 | 1.54 µH, +10 % | **21** | +1 % to +15 % | 0.05 + 0.04 W | 132 |
| 40 m | L1212 | T37-6 | 1.54 µH | 23 | 1.68 µH, +9 % | **22** | 0 % to +10 % | 0.06 + 0.05 W | 133 |
| 20 m | L1121 | T68-6 | 893 nH | 14 | 1.03 µH, +16 % | **12** | −14 % to +45 % | 0.05 + 0.11 W | 149 |
| 20 m | L1221, L1223 | T37-6 | 670 nH | 15 | 732 nH, +9 % | **14** | −4 % to +19 % | 0.04 + 0.05 W | 131 |
| 20 m | L1222 | T37-6 | 740 nH | 16 | 830 nH, +12 % | **15** | −1 % to +19 % | 0.04 + 0.05 W | 131 |
| 10 m | L1131 | T68-6 | 367 nH | 9 | 454 nH, +24 % | **7** | −20 % to +50 % | 0.04 + 0.16 W | 104 |
| 10 m | L1231, L1233 | T37-6 | 340 nH | 11 | 404 nH, +19 % | **10** | −1 % to +50 % | 0.04 + 0.10 W | 100 |
| 10 m | L1232 | T37-6 | 380 nH | 11 | 404 nH, +6 % | **10** | −11 % to +34 % | 0.05 + 0.14 W | 102 |

**25 W board**

| Band | Part | Core | Design | Turns from A_L | They give at least | Turns | They give | Wire and core at full power | Q |
|---|---|---|---|---|---|---|---|---|---|
| 80 m | L1101 | T106-2 | 680 nH | 7 | 763 nH, +12 % | **6** | −15 % to +36 % | 0.55 + 0.61 W | 160 |
| 80 m | L1201, L1203 | T68-2 | 2.59 µH | 21 | 2.72 µH, +5 % | **20** | −5 % to +17 % | 0.16 + 0.24 W | 147 |
| 80 m | L1202 | T68-2 | 2.82 µH | 22 | 2.98 µH, +6 % | **21** | −4 % to +15 % | 0.17 + 0.26 W | 147 |
| 40 m | L1111 | T106-6 | 388 nH | 6 | 511 nH, +32 % | **5** | −3 % to +56 % | 0.46 + 0.49 W | 166 |
| 40 m | L1211, L1213 | T68-6 | 1.39 µH | 17 | 1.50 µH, +8 % | **16** | −4 % to +38 % | 0.15 + 0.22 W | 161 |
| 40 m | L1212 | T68-6 | 1.54 µH | 18 | 1.68 µH, +9 % | **17** | −2 % to +35 % | 0.17 + 0.27 W | 160 |
| 20 m | L1121 | T106-6 | 188 nH | 4 | 265 nH, +41 % | **3** | −6 % to +45 % | 0.48 + 0.62 W | 147 |
| 20 m | L1221, L1223 | T68-6 | 670 nH | 12 | 772 nH, +15 % | **11** | −2 % to +71 % | 0.12 + 0.30 W | 138 |
| 20 m | L1222 | T68-6 | 740 nH | 13 | 898 nH, +21 % | **11** | −11 % to +55 % | 0.12 + 0.29 W | 141 |
| 10 m | L1131 | T106-17 | 94.7 nH | 4 | 155 nH, +64 % | **2** | −16 % to +28 % | 0.51 + 0.12 W | 237 |
| 10 m | L1231, L1233 | T68-6 | 340 nH | 9 | 454 nH, +34 % | **7** | −14 % to +62 % | 0.13 + 0.58 W | 99 |
| 10 m | L1232 | T68-6 | 380 nH | 9 | 454 nH, +20 % | **8** | −3 % to +85 % | 0.17 + 0.85 W | 95 |

![Both boards: what the turns of the winding guide can give, against the design, and the least that the turns from A_L give](results/fig2_boards.png)

## What the turns from A_L would do

The output power with the series inductor as designed, and with the turns from A_L spread as wide as they go, at V_ENV
= 11 V and at the lower edge, in the middle and at the upper edge of the band:

| Band | 5 W board: as designed | turns from A_L | 25 W board: as designed | turns from A_L |
|---|---|---|---|---|
| 80 m | 5.0 / 5.5 / 5.5 W | 4.8 / 4.9 / 4.1 W | 29.3 / 34.4 / 25.9 W | 27.0 / 20.8 / 12.0 W |
| 40 m | 6.0 / 5.6 / 5.0 W | 4.1 / 3.6 / 3.1 W | 28.6 / 28.1 / 26.1 W | 7.7 / 6.4 / 5.3 W |
| 20 m | 5.6 / 5.5 / 5.2 W | 2.9 / 2.6 / 2.3 W | 28.9 / 27.7 / 25.2 W | 4.6 / 4.0 / 3.5 W |
| 10 m | 6.1 / 5.7 / 4.9 W | 3.2 / 2.4 / 1.9 W | 28.9 / 24.3 / 18.9 W | 2.7 / 2.1 / 1.8 W |

The stages keep their efficiency on most bands and simply give less: a builder would find a radio that works and does
not come up to power, and could spread the turns no further.

## How exact a coil must be

- **Series inductor:** 3 % more takes 0.4 to 0.9 dB off at the upper edge of the band, 3 % less adds 0.3 to 0.8 dB and
  costs 1 to 4 points of efficiency at the lower edge. It is trimmed on the board, by the power (`cal sweep`, the
  winding guide has the table).
- **Low-pass:** what counts is that the three coils of a filter deviate alike.

  | Loss in the band, SWR at the input, at most | 80 m | 40 m | 20 m | 10 m |
  |---|---|---|---|---|
  | as designed | 0.33 dB, 1.31 | 0.32 dB, 1.35 | 0.26 dB, 1.25 | 0.30 dB, 1.10 |
  | all three 5 % high | 0.39 dB, 1.39 | 0.36 dB, 1.40 | 0.31 dB, 1.35 | 0.40 dB, 1.23 |
  | each within 2 % | 0.43 dB, 1.49 | 0.42 dB, 1.54 | 0.34 dB, 1.42 | 0.34 dB, 1.26 |
  | each within 5 % | 0.63 dB, 1.80 | 0.65 dB, 1.87 | 0.53 dB, 1.73 | 0.49 dB, 1.54 |

- **The wire must lie tight.** 0.4 mm further off the core (`--loose 0.4`) means 11 % more on a T37 (21 turns), 4 % on a
  T68 (7 turns), 3 % on the T106-17 and nothing on the T106-6.
- **Trimming:** 1 % is 4 to 6° of the winding's angle on the standing cores and 4 to 8° on the T106: 0.4–0.5 mm at the
  outer rim of a T37, 0.7–0.9 mm on a T50 or T68, 1–2 mm on a T106.

## Coupling between the coils

Outside its core a winding acts like one turn around it, whatever the core. With many turns that is little; with two or
three turns it is not. Largest coupling factors, as the coils stand on the boards:

| | 5 W board | 25 W board |
|---|---|---|
| The outer two coils of a low-pass | 0.0014 (in one plane, the middle one across) | 0.0016 (behind each other on one axis, 22 mm) |
| Each of them with the middle one | 0.0083 | 0.0085 (11 mm) |
| Series inductors of neighbouring bands | 0.018 (L1131 and L1121; L1121 and L1101) | 0.012 (L1131 and L1121) |

- **In the low-pass** all of them together, with the worse sign, lift the highest harmonic by 1.6 to 2.3 dB: to −63.7 dBc
  on 80 m, −71.4 on 40 m, −68.7 on 20 m and −74.8 on 10 m (`tx_coupled()` in [sim/filters](../filters/README.md)).
- **Between the bands** it does no harm: the relays of the idle network are open. A 25 W carrier on 10 m induces 0.9 V
  in L1121. The T106 with its two or three turns therefore does not hold its field any better than the air coils of
  [sim/pa](../pa/README.md#air-core-series-inductors-at-25-w), whose k is 0.008.

## Loss

Fewer turns do not heat the cores more: at the same current the field in the core falls with the turns. A T37 sheds
0.18 W, a T68 0.53 W and a T106 1.38 W for 25 K of rise in free air (`parts25.py`). Every coil stays within that (L1232 of
the 5 W board comes to 26 K), except those of the 10 m low-pass of the 25 W board: 0.71 and 1.02 W, 32 and 43 K in a long
carrier of 25 W at 29.7 MHz, an eighth of that power in speech.

The Q of 150 that [sim/pa](../pa/README.md) and [sim/filters](../filters/README.md) assume is about right on 80, 40 and
20 m (131–176). On 10 m the coils of mix 6 have about 100, which costs the low-pass another 0.1 dB; the formula of the
core loss may be 1.2 to 1.5 times too high there, going by the data sheets' least Q.

## Limits

- Only one published measurement covers a T106, none a T106-6 or a mix 17 core with few turns. The first coil will show
  it, L1121 of the 25 W board: 3 turns of 1 mm wire on a T106-6, spread evenly from pad to pad, should read 182 to
  193 nH in the hand. A_L × turns² says 104 nH.
- The permeability is the same everywhere in the core.
- The winding's own capacitance is left out. With 2 pF a coil of 340 nH reads 2 % more at 28 MHz than at a low
  frequency.
- The cores influence each other only once in the coupling.
