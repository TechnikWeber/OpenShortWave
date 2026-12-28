"""Draw how the 25 W board is fastened in the case (figure of its README): from above with every hole, and a section
through the front edge with the three kinds of screws: of the display, of the heat sink and of the board.

    .venv/bin/python hardware/tools/schgen/osw_25w/mounting.py                   # writes images/osw-mounting.png
    .venv/bin/python hardware/tools/schgen/osw_25w/mounting.py --german FILE     # with German labels, to FILE only

Reads the holes from osw.kicad_pcb; the heat sink comes from parts3d.py. Needs matplotlib, not pcbnew.
"""
import argparse
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt                                     # noqa: E402
from matplotlib.patches import Circle, FancyBboxPatch, Polygon, Rectangle    # noqa: E402

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import boards                                                       # noqa: E402
import kisch as k                                                   # noqa: E402
import parts3d                                                      # noqa: E402

BOARD = boards.this("25w")
OUT = BOARD.images / "osw-mounting.png"
W, H = 280.0, 150.0
CASE_HOLES = ("H1", "H2", "H4", "H6", "H9", "H10", "H11", "H12", "H13", "H14")      # they belong to the board alone
SINK, DISPLAY = ("MP801", "MP802", "MP803", "MP804", "MP805"), ("H3", "H5", "H7", "H8")
NEW = ("H12", "H13", "H14")                         # since 28 December 2026: in bold in the German figure, for the owner
INK, MUTED, LINE = "#191919", "#59636e", "#9aa4ae"
GREEN, ORANGE, BLUE = "#0a7d55", "#e0641f", "#257de0"
FR4, ALU, STEEL, CASE = "#cfe3d6", "#dfe3e7", "#b7bfc8", "#c9b79c"
TEXT = {                    # English, German
    "above": ("The board from above", "Die Platine von oben"),
    "rear": ("rear edge", "Rückkante"), "front": ("front edge, with the controls", "Vorderkante mit den Bedienteilen"),
    "sink": ("heat sink", "Kühlkörper"), "display": ("display", "Display"), "jack": ("antenna", "Antenne"),
    "col": ("10 holes of the board: M3 screws from above into the case",
            "10 Löcher der Platine (fett: neu): M3-Schrauben von oben ins Gehäuse"),
    "dis": ("4 holes of the display: its standoffs, screws from below",
            "4 Löcher des Displays: seine Abstandsbolzen, Schrauben von unten"),
    "scr": ("5 screws of the heat sink, from below", "5 Schrauben des Kühlkörpers, von unten"),
    "cut": ("Section along the front edge", "Schnitt entlang der Vorderkante"),
    "a": ("H3, H5, H7, H8:\ndisplay", "H3, H5, H7, H8:\nDisplay"),
    "b": ("MP801–MP805: heat sink,\non rings of 1 mm", "MP801–MP805: Kühlkörper,\nauf Ringen von 1 mm"),
    "c": ("the board’s own ten,\nhere H14", "die zehn der Platine,\nhier H14"),
    "panel": ("display module", "Displaymodul"),
    "post": ("standoff M3 × 17 mm,\nthread at both ends", "Abstandsbolzen M3 × 17 mm,\nInnengewinde an beiden Enden"),
    "pcb": ("board", "Platine"),
    "low": ("screw M3 × 6\nfrom below", "Schraube M3 × 6\nvon unten"),
    "base": ("heat sink, M3 thread cut\ninto its 4 mm base", "Kühlkörper, M3-Gewinde\nim 4 mm dicken Boden"),
    "washer": ("screw M3 × 6 with\na washer, from below", "Schraube M3 × 6 mit\nUnterlegscheibe, von unten"),
    "top": ("screw M3 from above", "Schraube M3 von oben"),
    "boss": ("boss of the case\nwith an M3 thread", "Dom des Gehäuses\nmit M3-Gewinde"),
    "case": ("floor of the case", "Gehäuseboden"),
}


def holes():
    """{designator: (x, y)} of the holes and spacers, in mm from the rear left corner of the board."""
    t, out = k.parse(BOARD.pcb.read_text(encoding="utf-8")), {}
    for fp in k.find(t, "footprint"):
        ref = [str(p[2]) for p in k.find(fp, "property") if p[1] == "Reference"][0]
        if ref in CASE_HOLES + SINK + DISPLAY + ("HS801", "J901"):
            at = k.first(fp, "at")
            out[ref] = float(at[1]) - 60.0, float(at[2]) - 45.0
    return out


def above(ax, at, t, new=()):
    ax.set(xlim=(-4, W + 18), ylim=(H + 34, -15), aspect="equal", anchor="NW")
    ax.axis("off")
    ax.set_title(t("above"), loc="left", fontsize=12, fontweight="bold", color=INK)
    ax.add_patch(FancyBboxPatch((3, 3), W - 6, H - 6, boxstyle="round,pad=3", fc=FR4, ec=LINE, lw=1.2))
    x0, x1, y0, y1 = at["H7"][0] - 3, at["H5"][0] + 3, at["H7"][1] - 3, at["H3"][1] + 3
    ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, fill=False, ec=MUTED, lw=1, ls=(0, (5, 3))))
    ax.text((x0 + x1) / 2, (y0 + y1) / 2, t("display"), ha="center", va="center", fontsize=10, color=MUTED)
    (sx, sy), (w, d, *_) = at["HS801"], parts3d.SK04_SIZE
    ax.add_patch(Rectangle((sx - w / 2, sy - d / 2), w, d, fc=ALU, ec=MUTED, lw=1))
    for x, *_ in parts3d.SK04_FINS:
        for s in ((x,) if abs(x - w / 2) < 1 else (x, w - x)):
            ax.plot([sx - w / 2 + s] * 2, [sy - d / 2, sy + d / 2], color="#b9c0c7", lw=2, solid_capstyle="butt")
    ax.text(sx, sy + 6, t("sink"), ha="center", va="center", fontsize=10, color=INK,
            bbox=dict(fc=ALU, ec="none", pad=1.5))
    jx = at["J901"][0]
    ax.add_patch(Rectangle((jx - 6, -9), 12, 14, fc=STEEL, ec=MUTED, lw=1))
    ax.text(jx + 8, -5, t("jack"), ha="left", va="center", fontsize=9, color=MUTED)
    ax.text(0, -5, t("rear"), ha="left", va="center", fontsize=9, color=MUTED)
    ax.text(0, H + 5, t("front"), ha="left", va="center", fontsize=9, color=MUTED)
    for refs, c in ((CASE_HOLES, GREEN), (DISPLAY, BLUE), (SINK, ORANGE)):
        for r in refs:
            x, y = at[r]
            ax.add_patch(Circle((x, y), 3.1 if refs is not SINK else 2.4, fc=c, ec="white", lw=1.5, zorder=5))
            ax.add_patch(Circle((x, y), 1.6 if refs is not SINK else 1.1, fc="white", ec="none", zorder=6))
            if refs is SINK:
                continue
            left = r in ("H8", "H13")                       # the names of the right edge stand outside
            ax.text(x + (-5.6 if left else 7 if x > W - 20 else 5.6), y, r, ha="right" if left else "left", va="center",
                    zorder=6, fontsize=9 if r in new else 8, fontweight="bold" if r in new else "normal", color=INK,
                    bbox=dict(fc="white", ec="none", pad=1, alpha=0.8))
    for n, (c, key) in enumerate(((GREEN, "col"), (BLUE, "dis"), (ORANGE, "scr"))):
        ax.add_patch(Circle((3, H + 14 + 8.5 * n), 2.6, fc=c, ec="none"))
        ax.text(9, H + 14 + 8.5 * n, t(key), va="center", fontsize=10, color=INK)


def section(ax, t):
    """Heights in mm above the underside of the board, to scale except for the gap in the middle; the boss 8 mm high."""
    ax.set(xlim=(-23, 71), ylim=(-17, 30), aspect="equal", anchor="NW")
    ax.axis("off")
    ax.set_title(t("cut"), loc="left", fontsize=12, fontweight="bold", color=INK)
    floor, z = -8.0, 1.6
    box = lambda x, y, w, h, c, **kw: ax.add_patch(Rectangle((x, y), w, h, fc=c, ec=INK, lw=0.7, **kw))   # noqa: E731
    shift = 232.0                                           # what the gap leaves out: x of the board to x of the figure
    d, s, b, edge = 4.0, 267.0 - shift, 276.0 - shift, W - shift
    box(-3, floor - 2, edge + 6, 2, CASE)
    box(b - 3.5, floor, 7, -floor, CASE)                    # the boss under H14
    box(0, 0, edge, z, FR4)
    base, sink = z + parts3d.SINK_Z, parts3d.SK04_SIZE[2]   # the heat sink, its last fins cut off at the top
    end, left, top = 272.0 - shift, 252.0 - shift, base + sink + 6.0
    ax.add_patch(Polygon([(left, base), (end, base), (end, top), (end - 1.8, top + 0.8), (end - 1.8, base + sink),
                          (end - 7.6, base + sink), (end - 7.8, top + 0.8), (end - 9.4, top), (end - 9.6, base + sink),
                          (left, base + sink)], closed=True, fc=ALU, ec=INK, lw=0.7))
    # the display's standoff on H3, its module above, the screw from below
    ax.add_patch(Rectangle((d - 1.6, 0), 3.2, z, fc="white", ec=INK, lw=0.5))
    box(d - 2.75, z, 5.5, 17, BLUE)
    ax.add_patch(Rectangle((d - 1.25, z), 2.5, 6.5, fc="white", ec=INK, lw=0.5))
    ax.add_patch(Rectangle((d - 1.25, z + 10.5), 2.5, 6.5, fc="white", ec=INK, lw=0.5))
    box(1, z + 17, 13, 1.6, FR4)
    box(6.7, z + 18.6, 7.3, 4.05, "#3b434b")
    box(d - 1.5, 0, 3, 6, STEEL)
    box(d - 2.75, -2.4, 5.5, 2.4, STEEL)
    # the heat sink's spacer MP805: the hole of 4.4 mm, the ring with its collar in it, the screw with a washer
    ax.add_patch(Rectangle((s - 2.2, 0), 4.4, z, fc="white", ec=INK, lw=0.5))
    for q in (-1, 1):
        box(s + (1.65 if q > 0 else -3.0), z, 1.35, 1.0, STEEL)
        box(s + (1.65 if q > 0 else -2.15), 0.2, 0.5, z - 0.2, STEEL)
    box(s - 1.5, -0.5, 3, 6.0, ORANGE)
    box(s - 3.5, -0.5, 7, 0.5, STEEL)
    box(s - 2.75, -2.9, 5.5, 2.4, ORANGE)
    # H14: the screw from above through the board into the boss
    ax.add_patch(Rectangle((b - 1.6, 0), 3.2, z, fc="white", ec=INK, lw=0.5))
    box(b - 1.5, z - 6, 3, 6, GREEN)
    box(b - 2.75, z, 5.5, 2.4, GREEN)
    ax.add_patch(Polygon([(16.5, floor - 3.2), (15.5, floor + 1), (16.5, z - 3), (15.5, z + 1.8), (17.5, z + 1.8),
                          (18.5, z - 3), (17.5, floor + 1), (18.5, floor - 3.2)], fc="white", ec="none", zorder=7))
    for x, y, key, c in ((7.5, 27.4, "a", BLUE), (s - 5, 18.2, "b", ORANGE), (b + 13, 18.2, "c", GREEN)):
        ax.text(x, y, t(key), ha="center", va="center", fontsize=9.5, fontweight="bold", color=c)
    ax.annotate("", (22.5, 0), (22.5, floor),
                arrowprops=dict(arrowstyle="<->", color=INK, lw=0.8, shrinkA=0, shrinkB=0))
    ax.text(23.4, floor / 2, "≥ 5 mm", ha="left", va="center", fontsize=9, color=INK)

    def note(key, x, y, px, py, ha):
        ax.annotate(t(key), (px, py), (x, y), ha=ha, va="center", fontsize=9.5, color=INK, zorder=9,
                    arrowprops=dict(arrowstyle="-", color=INK, lw=0.8, shrinkA=2, shrinkB=0))
        ax.add_patch(Circle((px, py), 0.28, fc=INK, ec="none", zorder=10))
    note("panel", -3.5, 19.6, 1.8, z + 17.8, "right")
    note("post", -3.5, 11.5, d - 2.2, 10.2, "right")
    note("pcb", -3.5, 4.2, 0.8, 1.0, "right")
    note("low", -3.5, -3.2, d - 2.2, -1.2, "right")
    note("top", edge + 4, 8.0, b + 2.2, z + 1.6, "left")
    note("boss", edge + 4, -4.0, b + 2.9, -4.6, "left")
    note("case", edge + 4, floor - 3.6, edge + 1, floor - 1, "left")
    note("base", edge + 4, 13.0, end - 5, base + 2.6, "left")
    note("washer", s - 1, floor - 5.6, s - 1, -2.2, "center")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--german", type=Path, metavar="FILE", help="write the figure with German labels to FILE instead")
    args = ap.parse_args()
    out = args.german or OUT
    t = lambda key: TEXT[key][1 if args.german else 0]      # noqa: E731
    fig, (l, r) = plt.subplots(1, 2, figsize=(16.5, 6.2), width_ratios=(1.02, 1))
    above(l, holes(), t, NEW if args.german else ())
    section(r, t)
    fig.tight_layout(w_pad=1.5)
    fig.savefig(out, dpi=110, facecolor="white", bbox_inches="tight", pad_inches=0.1)
    print(out)


if __name__ == "__main__":
    main()
