# The printed case of the 5 W board

A first draft, not printed yet. How to print it, what else it needs and how to put it together:
[hardware/CASE.md](../../CASE.md). [`case.py`](../../tools/schgen/case.py) writes these files, this one too.

![The board in its case](../images/osw-3d-case.png)

## The case

Every file lies as it is printed and needs no supports. The bottom and the lid need a bed of 235 × 130 mm.

| File | Pieces | Size as printed | Plastic |
|---|---|---|---|
| [`osw-5w-case-bottom.stl`](osw-5w-case-bottom.stl) | 1 | 232 × 127 × 18 mm | 95 cm³ |
| [`osw-5w-case-lid.stl`](osw-5w-case-lid.stl) | 1 | 232 × 127 × 36 mm | 115 cm³ |
| [`osw-5w-case-button.stl`](osw-5w-case-button.stl) | 2 | 8 × 12 × 24 mm | 2 cm³ |
| [`osw-5w-case-knob.stl`](osw-5w-case-knob.stl) | 1 | 28 × 28 × 13 mm | 7 cm³ |
| [`osw-5w-case-coupler.stl`](osw-5w-case-coupler.stl) | 1 | 9 × 10 × 21 mm | 1 cm³ |

For a CAD program, all parts in their places: [`osw-5w-case.step`](osw-5w-case.step).

## Optional: bottom and lid in halves

Only for a printer whose bed is too short: they fit on 180 × 180 mm and replace the bottom and the lid above. Screws
hold the halves together inside ([CASE.md](../../CASE.md#printing)).

| File | Pieces | Size as printed | Plastic |
|---|---|---|---|
| [`osw-5w-case-bottom-left.stl`](optional-halves/osw-5w-case-bottom-left.stl) | 1 | 149 × 127 × 15 mm | 65 cm³ |
| [`osw-5w-case-bottom-right.stl`](optional-halves/osw-5w-case-bottom-right.stl) | 1 | 84 × 127 × 18 mm | 36 cm³ |
| [`osw-5w-case-lid-left.stl`](optional-halves/osw-5w-case-lid-left.stl) | 1 | 120 × 127 × 36 mm | 57 cm³ |
| [`osw-5w-case-lid-right.stl`](optional-halves/osw-5w-case-lid-right.stl) | 1 | 113 × 127 × 36 mm | 64 cm³ |
