# The case

A case for a 3D printer, for each of the two boards: a bottom, a lid, two buttons and a knob, sunk into the lid. This is
a first draft of 29 December 2026. **Nothing of it has been printed yet:** it is computed and checked against the 3D
models of the boards, so print the small parts first and look at [what the first print has to show](#what-is-open).

**It belongs to the boards as they are here.** On 29 December 2026, after the releases v0.3.1, their encoder moved, for
a larger knob ([25 W](osw-25w/README.md#since-the-release-v031), [5 W](osw-5w/README.md#since-the-release-v031)). A
board out of these releases needs the case out of the same [release](README.md#releases).

![The 25 W board in its case, from the front left](osw-25w/images/osw-3d-case.png)

![The case of the 25 W board pulled apart: bottom, board with display, loudspeaker, buttons, lid and knob](osw-25w/images/osw-3d-case-open.png)

In the browser every part can be shown and hidden on its own: the case of the
[25 W board](https://technikweber.github.io/OpenShortWave/3d/?case) and of the
[5 W board](https://technikweber.github.io/OpenShortWave/3d/?board=5w&case). The same for the 5 W board:

![The 5 W board in its case, from the front left](osw-5w/images/osw-3d-case.png)

![The case of the 5 W board pulled apart](osw-5w/images/osw-3d-case-open.png)

| | 5 W board | 25 W board |
|---|---|---|
| Files | [`osw-5w/case`](osw-5w/case/README.md), [STEP](osw-5w/case/osw-5w-case.step) | [`osw-25w/case`](osw-25w/case/README.md), [STEP](osw-25w/case/osw-25w-case.step) |
| Outside | 231.8 × 126.8 × 39.9 mm; the knob is flush, the buttons stand out by 2 mm | 286.8 × 156.8 × 39.9 mm; the knob is flush, the buttons stand out by 2 mm |
| Printer bed, bottom and lid in one piece | 235 × 235, 250 × 210 or 256 × 256 mm | 300 × 300 mm; too long for 256 × 256, across the corners as well |
| Printer bed, [in halves](#in-halves-for-a-short-bed) (optional) | 180 × 180 mm | 180 × 180 mm |
| Plastic, all parts | 233 cm³, about 300 g of PETG | 318 cm³, about 340 g of ASA or 400 g of PETG |
| Loudspeaker | Visaton K 50 WP, 8 Ω | Visaton K 64 WP, 8 Ω |

## Printing

Every file lies as it is printed, and **no part needs supports**: the lid stands on its top, so that its outside gets
the surface of the bed; the longest bridge is 12.5 mm. The four files, with their sizes, are in the folder `case` of
each board ([25 W](osw-25w/case/README.md), [5 W](osw-5w/case/README.md)) and in its [release](README.md#releases):

| File | Pieces | Notes |
|---|---|---|
| `…-case-bottom.stl` | 1 | |
| `…-case-lid.stl` | 1 | top down |
| `…-case-button.stl` | 2 | the cap up; a colour of its own looks good |
| `…-case-knob.stl` | 1 | hollow up; it sits on the shaft of the encoder. Others to choose from: [sunk or raised](#the-knob-sunk-or-raised) |

- **Material:** PETG for the 5 W board. For the 25 W board rather ASA or ABS: beside the drivers of its GaN stages the
  board reaches 81 °C in a long carrier in a room of 40 °C ([sim/pa](../sim/pa/README.md#heat-path-at-25-w)), and PETG
  gets soft at about 80 °C. No PLA, which does so below 60 °C.
- **Settings:** nozzle 0.4 mm, layers of 0.2 mm. The walls are 2.4 mm thick, six lines, so the filling hardly matters. A
  brim helps the corners of the long parts to stay down.
- **First** a button and the knob, about 12 cm³ together. They show whether the play fits your printer: 0.25 mm on each
  side at the buttons, 0.1 mm between the shaft and the knob.

### The knob, sunk or raised

The knob of the case is sunk into the lid and flush with it (the owner's wish of 29 December 2026): whoever paints a
picture for SSTV or taps on the display has the hand right above the knob, and one that stands out would turn along. It
sits on the shaft of the encoder itself, is 34 mm wide and is turned with a finger tip in its hollow. Round it are
1.25 mm of room, so that it does not rub on the lid.

![The three knobs to choose from, seen from the front left and cut through the axis: sunk into the lid, low on the lid, high on the lid](osw-25w/images/osw-case-knobs.png)

If you would rather have a knob to grip, the folder `optional-raised-knob` has one of 36 mm in two heights, on both
boards the same, and the lid with a small opening that belongs to it:

| File | Pieces | Notes |
|---|---|---|
| `…-case-lid-small-opening.stl` | 1 | in place of the lid above |
| `…-case-coupler.stl` | 1 | joins the shaft of the encoder to the knob |
| `…-case-knob-raised.stl` or `…-case-knob-raised-low.stl` | 1 | 13 or 8 mm high |
| `…-case-ring.stl` | 1 | instead of a second lid: pressed into the opening of the lid above, flush with it, it makes the opening small, also that of the lid in halves |

### In halves, for a short bed

Only if the bed is too short for the bottom and the lid: `optional-halves` in the same folder has both in two halves,
which fit on 180 × 180 mm and are printed lying like the whole parts, without supports as well.

![The halves of the lid and of the bottom of the 25 W board, pulled apart](osw-25w/images/osw-case-halves.png)

Each half has a flange inside; four M3 × 10 screws with nuts pull the two together, and two cones bring them in line.
The seam of the lid runs beside the display and through the opening for the knob, a fine groove outside makes a line of
it, and the bottom is cut at another place, so that no gap goes through the whole case
([the 5 W board](osw-5w/images/osw-case-halves.png)).

Printing the lid standing instead would fit the 25 W board on 256 × 256 mm, across the corners. But then a long wall
hangs free over the bed at a height of 157 mm: that takes a lot of support, leaves rough faces, and the layers run
across the thin top, where it breaks most easily. Two flat halves print better.

## What else it needs

| Part | 5 W | 25 W | For |
|---|---|---|---|
| Heat-set inserts M3 × 5.7, 4.6 mm wide outside (holes 4.0 mm) | 11 | 17 | the bosses under the board and the blocks at the walls |
| Screws M3 × 6 | 6 | 10 | the board on its bosses, from above |
| Screws M3 × 8, countersunk | 5 | 7 | the lid, at the sides and at the rear |
| Rubber feet, 12 mm, self-adhesive | 4 | 4 | the recesses under the floor |
| Loudspeaker, 8 Ω, with 20 cm of two-core wire | K 50 WP | K 64 WP | the terminal J1006, once the loudspeaker amplifier is fitted |
| Screws M3 × 6 with large washers (3.2 × 9 mm) | 4 | 4 | the loudspeaker; they cut their thread into the plastic |
| Only in halves: screws M3 × 10 with nuts | 8 | 8 | the flanges inside |

The loudspeakers are those of Visaton's data sheets ([K 50 WP](https://static.rapidonline.com/pdf/35-2907_v2.pdf),
[K 64 WP](https://www.visaton.de/sites/default/files/dd_product/K%2064%20WP_2918_2919.pdf)). The first build leaves the
loudspeaker amplifier out ([build options](osw-25w/BUILD-OPTIONS.md#options)); the lid closes without a loudspeaker too.

## Putting it together

1. **Halves,** if the case comes in halves: screw them together at the flanges first, the nuts in the pockets.
2. **Inserts** into the bosses from above and into the blocks at the walls from the side, with the soldering iron at
   about 230 °C, until they are flush. The feet into the recesses.
3. **The board:** the standoffs of the display onto it, on the 25 W board the heat sink too, both with their screws from
   below. Then the board onto the bosses and its own screws from above: one of them lies under the display. Only then
   the display. How the board is held: [fastening in the case](osw-25w/README.md#fastening-in-the-case).
4. **The lid** lies on its top: the loudspeaker into its collar, with a thin ring of foam against rattling, held by the
   four screws and washers. The buttons into their guides from inside, the foot of each towards the rear. A strip of
   tape over the caps outside keeps them in place until the lid is on.
5. **The wire** of the loudspeaker into J1006. Neither of its ends may touch ground.
6. **The lid straight down** over the board, until the ridges at the front edge snap in; the countersunk screws at the
   sides and at the rear. There is none in the front.
7. **The knob** through its opening onto the shaft of the encoder, the flat to the flat, down to the end of the shaft:
   then it is flush with the lid. A raised knob comes onto its coupler, and that onto the shaft. The tape off.

To open it: the screws out, the lid up by a few millimetres at the rear, until the ridges at the front let go, and then
straight up. The sunk knob stays on the encoder and passes through its opening; a raised one comes off first.

## What is where

![The lid of the 25 W board from inside and its bottom from above, with labels](osw-25w/images/osw-case-inside.png)

The same picture of the [5 W board](osw-5w/images/osw-case-inside.png).

- **Display:** the opening is the active area and 0.8 mm around it, with an upright edge of 0.6 mm; from there a wedge
  of 45° rises to the top. The lid ends 1 mm above the glass, so that it never presses on the touch.
- **Buttons and knob:** each button is one part, a cap with a hollow and a foot that reaches back onto the switch, as
  the switches sit close to the knob. The knob has a hollow of 12 mm for the finger tip, to turn it with one finger;
  under it is 1 mm of room, as the encoder can be pressed by 0.5 mm. A collar round its opening stiffens the edge of the
  lid there and hides the inside, and the slots beside it end in a bow round it.
- **RESET and BOOTSEL** are holes of 4.5 mm in the top, each with a tube behind it: a thin screwdriver goes straight
  onto the button. To load a firmware onto a radio that no longer answers, hold BOOTSEL, press RESET, let go of RESET
  and then of BOOTSEL; the Pico shows up on the PC as a drive. Otherwise `reboot bootsel` on the
  [console](../firmware/osw/README.md) does the same.
- **Jacks:** microphone, headphones and key at the front, USB at the left, 13.8 V and the antenna at the rear. The
  terminal J102 lies behind a skin of 0.8 mm at the rear: cut it out if the supply comes there.
- **Internal microphone:** seven holes of 1.6 mm in the front wall, left of the microphone jack, stand before the
  electret capsule MK1001. The first build leaves it out; the holes are there for when it comes
  ([build options](osw-25w/BUILD-OPTIONS.md#options)).
- **Accessory port:** a groove in the floor marks its opening. Cut it out once J903 is fitted. The plug then reaches
  about 4 mm below the floor, so the case needs higher feet, 8 mm or more, or the tuner under it.
- **Air:** slots of 2.4 mm over the transmitter, in the floor below it and in the walls. On the 25 W board the fins of
  the heat sink stand in a cutout of the lid, without a grille, and end 1.2 mm below its top; slots in the front wall
  feed them with room air
  ([why](osw-25w/LAYOUT.md#placement-of-v03-22-december-2026)). In the wide gap between the fins hangs a small wall: it
  keeps fingers off the chokes behind the heat sink, which carry RF while the radio transmits.
- **Floor:** 8 mm below the board, for the screws and the solder joints. The bosses carry the board at its own holes; a
  ring under each standoff of the display carries it there, so that a press on the touch does not bend it.

## Changing it

[`case.py`](tools/schgen/case.py) builds the case from the board: the outline, the holes and the places of the jacks,
the display, the encoder and the buttons come from the `osw.kicad_pcb`, everything else from the numbers at the top of
the script and from `CASE` in the `layout.py` of the board (loudspeaker, screws, slots, feet, texts). It needs DRAWEXE
of Open CASCADE (Fedora: `opencascade-draw`, Debian and Ubuntu: `occt-draw`), about a minute for each board:

```sh
.venv/bin/python hardware/tools/schgen/case.py --board 25w            # writes the files in osw-25w/case
.venv/bin/python hardware/tools/schgen/case.py --board 25w --check    # looks at them, without a CAD program
.venv/bin/python hardware/tools/schgen/casepics.py --board 25w        # the three pictures with labels
```

The check looks at the files themselves: that they belong to the board as it is, that every part is one closed body,
lies on the bed and has no bridge over 13.5 mm, and that the lid, the buttons, the knob, the loudspeaker and the bottom
have at least 0.3 mm to every part of the board, also while the lid comes down. For the last one it needs the models
that [`export3d.py`](tools/schgen/README.md) writes. The workflow
[`hardware.yml`](../.github/workflows/hardware.yml) runs it for both boards. After a change also the 3D pictures
(`render3d.py --only osw-3d-case.png` and `osw-3d-case-open.png`); the web page exports its models itself.

To change the case by hand, open the STEP file in a CAD program.

## What is open

- **The first print** has to show: the holes of the inserts, the play of the buttons and of the lid on its rim, the snap
  at the front, the height of the lid over the glass (the display module itself is only known from its drawing), the
  plugs of your cables in the recesses, and how flush the knob lies. It ends 0.6 mm above the shaft of the encoder,
  whose height has a tolerance of its own: a few tenths of a millimetre are normal.
- **Warmth:** how warm the inside of the 25 W board gets in a long carrier. The board measures itself (U803 at the heat
  sink); the computation takes 15 K above the room.
- **Shielding:** plastic has none. If the first board needs it, copper foil inside, joined to the ground of the board.
- **Left out on purpose:** feet that tilt the case; it stands flat on its rubber feet.

Licence: [CERN-OHL-P-2.0](LICENSE), as the boards.
