# Winding guide

How to wind, trim and fix the hand-wound toroids of both boards: the low-pass coils, the series inductors of the class E
stages, the RF chokes and the coupler T901. The numbers come from [sim/toroids](../sim/toroids/README.md), which
computes the real windings and gives the reasons.

> **Fewer turns than a calculator gives.** A_L × turns² asks for one or two turns more. That is too simple for so few
> turns on these cores: the coils would come out 5 to 64 % too high and could not be trimmed down. The numbers here are
> computed, not measured yet: wind [one coil first](#try-the-numbers-on-one-coil-first).

## The rules

1. **A turn is one pass of the wire through the hole.** With 2 turns the wire goes through the hole twice.
2. **One layer, every turn pulled tight,** the turns evenly spread. A loose turn reads high: 0.4 mm of air under the
   wire is 11 % on a T37 and 4 % on a T68.
3. **Spread evenly from pad to pad, a coil has the least inductance it can have. Pushing its turns together raises it.**
   So with an average core every coil here starts at its value or below it; push the turns together, away from the pads,
   until it is right.
4. **Too high even when spread evenly?** Pull the turns tight. A low-pass coil may stay up to 5 % high if the other two
   of its filter are as high ([below](#low-pass-coils)). Otherwise take one turn off and push the others together.
5. Either direction of winding will do, except on [T901](#the-coupler-t901).

![A coil spread evenly and pushed together, and the coupler T901 with its winding](../sim/toroids/results/fig3_winding.png)

*Left and middle: L1231 of the 25 W board, to scale, the wire dashed where it runs behind the core. The angle is the part
of the core under the winding. Right: T901.*

## What you need

- **Enamelled copper wire,** the solderable kind, whose enamel melts off in the solder:

  | Wire | 5 W board | 25 W board |
  |---|---|---|
  | 0.3 mm | T901: 0.2 m | T901: 0.2 m |
  | 0.4 mm | low-pass of 40 m: 1 m | |
  | 0.5 mm | low-pass of 80, 20 and 10 m, L801: 3 m | |
  | 0.7 mm | L1101, L1111, L1121, L1131: 1.5 m | every low-pass: 4.5 m |
  | 0.8 mm | | RF chokes: 1.1 m, in the full build 2.1 m |
  | 1.0 mm | | L1121, L1131: 0.4 m, in the full build 1 m |

  **Wire of 0.75 mm does for both the 0.7 and the 0.8 mm:** every coil on a T68 meets its value at the same angle,
  within 1°, and the RF chokes read the same (3.1–3.4 µH) and lose 0.02 W more. So two reels do for the 25 W board, one
  of 0.75 and one of 1.0 mm, and for T901 a leftover of any enamelled wire of 0.2 to 0.4 mm.
- **Insulated hook-up wire,** 5 cm with a conductor of 0.5–0.8 mm, for the line through T901.
- **An LC meter** that shows 1 nH (LC100-A, for example) or a NanoVNA. LC meter: short its leads, set it to zero, then
  hold the coil right at its terminals, because 1 cm of lead is about 10 nH. NanoVNA: calibrate where the coil will sit
  and read the inductance in the middle of the coil's band. The low-pass coils have 60–70 Ω there, where it measures
  best. The meter is for them, as the three coils of a band must match; the series inductors the radio measures itself.
- **Neutral-cure silicone.**
- The cores: [5 W board](osw-5w/PROCUREMENT.md), [25 W board](osw-25w/PROCUREMENT.md). Take the three cores of a
  low-pass from one lot.

The tables give the length of wire with 2 cm to spare at each end.

## Low-pass coils

Wind, spread evenly, measure. Push the turns together until the meter shows what the coil must read, within 2 %. Then
solder it in.

What counts is that the three coils of a band deviate alike. All three 5 % high cost less than 0.1 dB; one 5 % high and
the next 5 % low cost 0.3 dB, and the stage sees an SWR of up to 1.9. So if one core sits at the upper end of its
tolerance and its coil stays a few percent high when spread evenly, trim the other two to the same percentage.

**5 W board**

| Band | Part | Core | Turns | Wire, length to cut | It must read | Spread evenly it reads | Then it covers about |
|---|---|---|---|---|---|---|---|
| 80 m | L1201, L1203 | T50-2 | **22** | 0.5 mm, 42 cm | **2.59 µH** | 2.45 to 2.69 µH | 301° (273–306°) |
| 80 m | L1202 | T50-2 | **23** | 0.5 mm, 43 cm | **2.82 µH** | 2.67 to 2.94 µH | 302° (275–306°) |
| 40 m | L1211, L1213 | T37-6 | **21** | 0.4 mm, 31 cm | **1.39 µH** | 1.33 to 1.47 µH | 303° (280–303°) |
| 40 m | L1212 | T37-6 | **22** | 0.4 mm, 32 cm | **1.54 µH** | 1.46 to 1.61 µH | 301° (275–303°) |
| 20 m | L1221, L1223 | T37-6 | **14** | 0.5 mm, 23 cm | **670 nH** | 610 to 671 nH | 278° (256–304°) |
| 20 m | L1222 | T37-6 | **15** | 0.5 mm, 24 cm | **740 nH** | 698 to 767 nH | 297° (272–304°) |
| 10 m | L1231, L1233 | T37-6 | **10** | 0.5 mm, 18 cm | **340 nH** | 322 to 353 nH | 300° (275–304°) |
| 10 m | L1232 | T37-6 | **10** | 0.5 mm, 18 cm | **380 nH** | 322 to 353 nH | 244° (226–263°) |

**25 W board**

| Band | Part | Core | Turns | Wire, length to cut | It must read | Spread evenly it reads | Then it covers about |
|---|---|---|---|---|---|---|---|
| 80 m | L1201, L1203 | T68-2 | **20** | 0.7 mm, 46 cm | **2.59 µH** | 2.35 to 2.58 µH | 283° (260–311°) |
| 80 m | L1202 | T68-2 | **21** | 0.7 mm, 48 cm | **2.82 µH** | 2.59 to 2.84 µH | 289° (265–313°) |
| 40 m | L1211, L1213 | T68-6 | **16** | 0.7 mm, 38 cm | **1.39 µH** | 1.27 to 1.40 µH | 289° (267–313°) |
| 40 m | L1212 | T68-6 | **17** | 0.7 mm, 39 cm | **1.54 µH** | 1.43 to 1.57 µH | 298° (274–313°) |
| 20 m | L1221, L1223 | T68-6 | **11** | 0.7 mm, 27 cm | **670 nH** | 627 to 685 nH | 300° (276–313°) |
| 20 m | L1222 | T68-6 | **11** | 0.7 mm, 28 cm | **740 nH** | 627 to 685 nH | 250° (233–269°) |
| 10 m | L1231, L1233 | T68-6 | **7** | 0.7 mm, 20 cm | **340 nH** | 281 to 304 nH | 234° (218–251°) |
| 10 m | L1232 | T68-6 | **8** | 0.7 mm, 22 cm | **380 nH** | 353 to 384 nH | 294° (272–313°) |

*Spread evenly it reads: from a core with A_L −5 % to one with +5 %. Then it covers: the angle under the winding once it
reads right, for a core with the nominal A_L, in brackets for −5 % and +5 %.*

## Series inductors of the class E stages

They set the output power, and the radio itself measures it. The meter only gives the start; without one, spread the
turns over the angle of the last column. The T106 of the 25 W board read 3 to 12 % more in the hand than on the board,
over whose ground plane they lie. The table allows for that.

**5 W board**

| Band | Part | Core | Turns | Wire, length to cut | It must read | Spread evenly it reads | Then it covers about |
|---|---|---|---|---|---|---|---|
| 80 m | L1101 | T68-6 | **20** | 0.7 mm, 46 cm | **2.27 µH** | 1.97 to 2.16 µH | 262° (244–283°) |
| 40 m | L1111 | T68-6 | **15** | 0.7 mm, 36 cm | **1.36 µH** | 1.13 to 1.23 µH | 243° (227–261°) |
| 20 m | L1121 | T68-6 | **12** | 0.7 mm, 30 cm | **893 nH** | 738 to 807 nH | 240° (223–258°) |
| 10 m | L1131 | T68-6 | **7** | 0.7 mm, 20 cm | **367 nH** | 281 to 304 nH | 204° (191–218°) |

**25 W board** (the first build has 20 m and 10 m)

| Band | Part | Core | Turns | Wire, length to cut | It must read | Spread evenly it reads | Then it covers about |
|---|---|---|---|---|---|---|---|
| 80 m | L1101 | T106-2 | **6** | 1.0 mm, 32 cm | **711 nH** | 567 to 616 nH | 214° (195–235°) |
| 40 m | L1111 | T106-6 | **5** | 1.0 mm, 26 cm | **401 nH** | 372 to 402 nH | 301° (272–330°) |
| 20 m | L1121 | T106-6 | **3** | 1.0 mm, 20 cm | **201 nH** | 182 to 193 nH | 279° (258–301°) |
| 10 m | L1131 | T106-17, or [without a core](#l1131-without-the-t106-17) | **2** | 1.0 mm, 17 cm | **106 nH** | 88 to 91 nH | 222° (212–232°) |

1. Wind the coil, trim it to its reading and solder it in. The T68 of the 5 W board stand; the T106 of the 25 W board
   lie flat on their turns, both ends straight down from the outer rim into the pads.
2. Put a dummy load for the full power on the antenna jack and set the band. In the console `tx arm on`, then
   `cal sweep`; `cal status` shows the result. The step *Windings and the class E stage* on the
   [workshop page](https://technikweber.github.io/OpenShortWave/workshop/) does the same. It takes a fifth of the rated
   power.
3. Compare the power against the design, the column `db`, with the table below.
   - **Low, and lower still towards the upper edge of the band: too much inductance.** Spread the turns.
   - **High, with less efficiency at the lower edge: too little.** Push them together.
   - 1 % of inductance is about 0.7 mm at the outer rim of a T68 and 1–2 mm at that of a T106.
4. **Before you touch the coil:** `tx arm off` and unplug the 13.8 V. RF on the coil burns.
5. Finish with the full power, `cal sweep w=5` or `w=25`. At a fifth of it the column shows up to 0.3 dB less, on 10 m of
   the 25 W board up to 0.6 dB.

| `db` at the lower edge, in the middle, at the upper edge | 80 m | 40 m | 20 m | 10 m |
|---|---|---|---|---|
| 5 W board, as designed | 0.0 / +0.4 / +0.4 | +0.8 / +0.5 / 0.0 | +0.3 / +0.2 / 0.0 | +0.9 / +0.6 / −0.1 |
| 5 W board, 3 % too little | 0.0 / +0.4 / +0.7 | +1.0 / +0.9 / +0.5 | +0.6 / +0.6 / +0.5 | +1.0 / +0.9 / +0.3 |
| 5 W board, 3 % too much | 0.0 / +0.3 / 0.0 | +0.4 / 0.0 / −0.6 | 0.0 / −0.2 / −0.7 | +0.7 / +0.3 / −0.6 |
| 25 W board, as designed | +0.5 / +1.2 / 0.0 | +0.4 / +0.3 / 0.0 | +0.6 / +0.4 / 0.0 | +0.6 / +0.4 / 0.0 |
| 25 W board, 3 % too little | +0.3 / +1.4 / +0.8 | +0.5 / +0.5 / +0.5 | +0.9 / +0.9 / +0.7 | +0.9 / +0.9 / +0.6 |
| 25 W board, 3 % too much | +0.6 / +0.9 / −0.9 | +0.2 / −0.1 / −0.7 | +0.2 / −0.2 / −0.7 | +0.3 / −0.2 / −0.7 |

The column is only as good as the radio's power reading (`cal pwr` against a wattmeter sets it). Without a wattmeter go
by the difference between the two edges of the band: it hardly depends on the reading.

### L1131 without the T106-17

The blue-and-yellow T106-17 is hard to get. **Three turns of the 1.0 mm wire without a core do its work,** in the same two
holes and with the same loss: 0.66 W at 25 W, against 0.63 W with the core
([sim/pa](../sim/pa/README.md#air-core-series-inductors-at-25-w)).

![The air coil in the two holes of L1131, to scale: from the side and along its axis](../sim/pa/results/fig17_aircoil.png)

*To scale, in mm.*

1. Cut 17 cm and wind three turns, close together, on the shank of an 11 mm drill. If the wire springs open to more than
   11 mm inside, take a drill half a millimetre thinner.
2. Pull the turns apart, 2.5 mm from one to the next: the two ends then stand 7.6 mm apart, as far as the holes. Bend
   both ends straight down.
3. Measured right at the coil it reads **98 nH**, on the board 95 nH. Half a millimetre more or less across changes that
   by 6 nH, 0.1 mm more or less from turn to turn by 1.3 nH. **It goes without a meter as well:** wound like this the
   coil is right within about 10 %, and the first `cal sweep`, at 5 W, does the stage no harm even if it is 15 % off
   (1.6 W in the transistor, 20 V at its drain, [sim/pa](../sim/pa/README.md#air-core-series-inductors-at-25-w)). Then
   begin with the turns a little closer, 2.2 mm from one to the next: too much inductance only costs power, too little
   heats the transistor.
4. Solder it in with 1.5 mm of air under the turns; a strip of cardboard 1.5 mm thick holds it there. C1133 and C1138 lie
   under its front side and fit below it.
5. Trim it with `cal sweep` as the others: pull the turns apart when the power is low, push them together when it is
   high and the efficiency falls. 5 % of inductance are about 1 dB. `tx arm off` and the plug out before you touch it.
6. Then a dab of silicone across the turns at the bottom. The coil has nothing else that keeps it in shape, and a touch
   changes its value.

## RF chokes

| Board | Part | Core | Turns | Wire, length to cut | Reads |
|---|---|---|---|---|---|
| 5 W | L801 | FT50-61 | 15 | 0.5 mm, 29 cm | 12–19 µH |
| 25 W | L811 (80 m), L821 (40 m), L831 (20 m), L841 (10 m) | T68-2 | 23 | 0.8 mm, 53 cm | 3.1–3.4 µH |

Spread evenly, nothing to trim. The 23 turns of 0.8 mm almost touch in the hole; with 0.75 mm wire they have a little
more room. The first build has L831 and L841.

## The coupler T901

On an FT37-43, the same on both boards: the line from the low-pass to the antenna is the primary, one straight piece of
insulated wire from pad 1 through the hole to pad 2. The secondary has 10 turns of 0.3 mm wire, 16 cm, spread evenly.

**Here the direction counts.** Look from the front edge of the board, with the controls, to the antenna jack (the picture
above, on the right):

- Pad 1 lies in front of the core, pad 2 behind it, towards the jack. Pad 3 is on the right, with a small tick of the
  silkscreen behind it, pad 4 on the left.
- Start at pad 3. Lead the wire up in front of the core, through the hole to the back, over the outside to the front
  again. Ten times, anticlockwise over the top, down into pad 4.
- The wire then goes through the hole in the same direction as the line from pad 1 to pad 2.

The 3D models of the boards show it the same way. Wound the other way round, the radio takes the forward power for the
reflected power, and the protection stops the first carrier with *forward power missing: drive, stage or relay fault*.
Then swap the two ends of the secondary.

## Fixing the coils

When a coil is trimmed, put a dab of silicone between the core and the board on both sides, under a T106 at three
points, and one on the winding, so that the turns stay where they are. Use silicone that cures neutrally. The kind that
smells of vinegar sets acetic acid free, which attacks the copper. Let it cure for a day and run `cal sweep` once more.

## Try the numbers on one coil first

The turns above rest on a computation that agrees with published measurements on T37-6 and T106-2 cores. None was found
for a few turns on a T106-6. One coil shows whether to trust it, and it is one the 25 W board needs anyway:

- **L1121: 3 turns of 1.0 mm wire on a T106-6.** Spread evenly from pad to pad it should read 182–193 nH in the hand,
  pushed together to 279° its 201 nH. A_L × turns² says 104 nH.
- 9 turns of 0.7 mm wire on a T68-6, for the 5 W board or as a second check: about 454 nH (435–474), not 381 nH.
- If you have a T106-17: 4 turns of 1.0 mm wire, spread evenly, about 165 nH (161–170), not 82 nH.

The readings of the first coils, and photographs of how they are wound, follow here once they are measured.
