"""Draw how the 25 W board is fastened in the case (figure of its README): from above with every hole, and a section
through the front edge of the heat sink, where two spacers hold the heat sink and the board.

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
W, H = 275.0, 150.0
COLUMNS = ("H1", "H2", "H3", "H4", "H5", "H6", "H7", "H9", "H10", "H11", "MP804", "MP805")
SCREWS, DISPLAY = ("MP801", "MP802", "MP803"), ("H3", "H5", "H7", "H8")
INK, MUTED, LINE = "#191919", "#59636e", "#9aa4ae"
GREEN, ORANGE, GREY, FR4, ALU, STEEL, CASE = "#0a7d55", "#e0641f", "#8b949e", "#cfe3d6", "#dfe3e7", "#b7bfc8", "#c9b79c"
TEXT = {                    # English, German
    "above": ("The board from above", "Die Platine von oben"),
    "rear": ("rear edge", "Rückkante"), "front": ("front edge, with the controls", "Vorderkante mit den Bedienteilen"),
    "sink": ("heat sink", "Kühlkörper"), "display": ("display", "Display"), "jack": ("antenna", "Antenne"),
    "col": ("12 columns: standoffs down to the floor of the case", "12 Säulen: Abstandsbolzen bis auf den Gehäuseboden"),
    "scr": ("3 screws M3 × 6 from below: only the heat sink", "3 Schrauben M3 × 6 von unten: nur der Kühlkörper"),
    "dis": ("H8: only the display on top", "H8: nur das Display darüber"),
    "cut": ("Section through the heat sink and two of its spacers", "Schnitt durch den Kühlkörper und zwei seiner Distanzringe"),
    "a": ("MP801, MP802,\nMP803", "MP801, MP802,\nMP803"), "b": ("MP804, MP805\nat the front", "MP804, MP805\nvorn"),
    "base": ("heat sink: M3 thread\ncut into its 4 mm base", "Kühlkörper: M3-Gewinde\nim 4 mm dicken Boden"),
    "ring": ("spacer ring, 1 mm,\nsoldered to the board", "Distanzring, 1 mm,\nauf der Platine angelötet"),
    "pcb": ("board", "Platine"),
    "screw": ("screw M3 × 6\nwith a washer:\nends at the board", "Schraube M3 × 6 mit\nUnterlegscheibe:\nendet an der Platine"),
    "bolt": ("hex standoff M3 in place\nof the screw: thread of\n6 mm at the top, a nut\nthread at the bottom",
             "Sechskant-Abstandsbolzen\nM3 statt der Schraube:\noben 6 mm Außengewinde,\nunten Innengewinde"),
    "case": ("floor of the case", "Gehäuseboden"), "from": ("screw M3 from outside", "Schraube M3 von außen"),
    "gap": ("length: set by the case", "Länge: je nach Gehäuse"),
}


def holes():
    """{designator: (x, y)} of the holes and spacers, in mm from the rear left corner of the board."""
    t, out = k.parse(BOARD.pcb.read_text(encoding="utf-8")), {}
    for fp in k.find(t, "footprint"):
        ref = [str(p[2]) for p in k.find(fp, "property") if p[1] == "Reference"][0]
        if ref in COLUMNS + SCREWS + DISPLAY + ("HS801", "J901"):
            at = k.first(fp, "at")
            out[ref] = float(at[1]) - 60.0, float(at[2]) - 45.0
    return out


def above(ax, at, t):
    ax.set(xlim=(-4, W + 4), ylim=(H + 34, -15), aspect="equal")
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
    for refs, c in ((COLUMNS, GREEN), (SCREWS, ORANGE), (("H8",), GREY)):
        for r in refs:
            big = r in ("MP804", "MP805")
            ax.add_patch(Circle(at[r], 4.2 if big else 3.1, fc=c, ec="white", lw=1.5, zorder=5))
            ax.add_patch(Circle(at[r], 1.6, fc="white", ec="none", zorder=6))
            if r in SCREWS:
                ax.text(at[r][0], at[r][1] + 6.6, r, ha="center", va="center", fontsize=8, color=INK, zorder=6,
                        bbox=dict(fc="white", ec="none", pad=1, alpha=0.8))
                continue
            left = at[r][0] > W - 20 or r == "H8"
            ax.text(at[r][0] + (-5.6 if left else 5.6), at[r][1], r, ha="right" if left else "left", va="center", zorder=6,
                    fontsize=9 if big else 8, fontweight="bold" if big else "normal", color=INK,
                    bbox=dict(fc="white", ec="none", pad=1, alpha=0.8))
    for n, (c, key) in enumerate(((GREEN, "col"), (ORANGE, "scr"), (GREY, "dis"))):
        ax.add_patch(Circle((3, H + 14 + 8.5 * n), 2.6, fc=c, ec="none"))
        ax.text(9, H + 14 + 8.5 * n, t(key), va="center", fontsize=10, color=INK)


def section(ax, t):
    """Heights in mm above the underside of the board; the standoff is cut short, as its length is still open."""
    ax.set(xlim=(-20.5, 37.5), ylim=(-21.5, 16.5), aspect="equal")
    ax.axis("off")
    ax.set_title(t("cut"), loc="left", fontsize=12, fontweight="bold", color=INK)
    x0, x1, a, b, floor = -9.0, 22.0, 0.0, 14.0, -15.0
    box = lambda x, y, w, h, c, **kw: ax.add_patch(Rectangle((x, y), w, h, fc=c, ec=INK, lw=0.7, **kw))   # noqa: E731
    base, sink = 1.6 + parts3d.SINK_Z, parts3d.SK04_SIZE[2]
    top = base + sink + 5.0
    outline = [(x0, base), (x1, base), (x1, base + sink)]
    for f in (17.4, 10.6, 3.6, -3.4):                       # a few fins, cut off at the top
        outline += [(f + 1.1, base + sink), (f + 0.9, top), (f - 0.9, top + 0.8), (f - 1.1, base + sink)]
    ax.add_patch(Polygon(outline + [(x0, base + sink)], closed=True, fc=ALU, ec=INK, lw=0.7))
    box(x0, 0, x1 - x0, 1.6, FR4)
    box(x0, floor - 2, x1 - x0, 2, CASE)
    for x in (a, b):                                        # the hole of 4.4 mm, the ring with its collar in it
        ax.add_patch(Rectangle((x - 2.2, 0), 4.4, 1.6, fc="white", ec=INK, lw=0.5))
        for s in (-1, 1):
            box(x + (1.65 if s > 0 else -3.0), 1.6, 1.35, 1.0, STEEL)
            box(x + (1.65 if s > 0 else -2.15), 0.2, 0.5, 1.4, STEEL)
    box(a - 1.5, -0.5, 3, 6.0, ORANGE)                      # M3 × 6: 0.5 mm of washer, board, ring, 2.9 mm of thread
    box(a - 3.5, -0.5, 7, 0.5, STEEL)
    box(a - 2.75, -2.9, 5.5, 2.4, ORANGE)
    box(b - 1.5, 0, 3, 6.0, GREEN)                          # the standoff: 6 mm of thread, its body on the ground ring
    box(b - 2.75, floor, 5.5, -floor, GREEN)
    ax.add_patch(Rectangle((b - 1.5, floor), 3, 6.5, fc="white", ec=INK, lw=0.6))
    box(b - 1.5, floor - 2, 3, 7.0, STEEL)
    box(b - 2.75, floor - 4.4, 5.5, 2.4, STEEL)
    for y in (-5.2, -6.2):                                  # the cut through the standoff
        ax.plot((b - 3.6, b - 1, b + 1, b + 3.6), (y - 0.4, y + 0.4, y - 0.4, y + 0.4), color="white" if y > -6 else INK, lw=1)
    ax.add_patch(Polygon([(b - 3.6, -5.6), (b - 1, -4.8), (b + 1, -5.6), (b + 3.6, -4.8), (b + 3.6, -5.8), (b + 1, -6.6),
                          (b - 1, -5.8), (b - 3.6, -6.6)], fc="white", ec="none", zorder=3))
    ax.text(a, 14.6, t("a"), ha="center", va="center", fontsize=10, fontweight="bold", color=ORANGE)
    ax.text(b, 14.6, t("b"), ha="center", va="center", fontsize=10, fontweight="bold", color=GREEN)

    def note(key, x, y, px, py, ha):
        ax.annotate(t(key), (px, py), (x, y), ha=ha, va="center", fontsize=9.5, color=INK, zorder=7,
                    arrowprops=dict(arrowstyle="-", color=INK, lw=0.8, shrinkA=2, shrinkB=0))
        ax.add_patch(Circle((px, py), 0.28, fc=INK, ec="none", zorder=8))
    note("base", 24.5, 8.6, 20.5, base + 2, "left")
    note("ring", 24.5, 3.6, b + 2.4, 2.1, "left")
    note("pcb", 24.5, 0.4, 20.5, 0.8, "left")
    note("bolt", 24.5, -5.4, b + 2.2, -2.6, "left")
    note("gap", 24.5, -11.4, b + 2.2, -10.5, "left")
    note("case", 24.5, floor - 1, 20.5, floor - 1, "left")
    note("from", 24.5, floor - 4.6, b + 2.2, floor - 3.2, "left")
    note("screw", -11, -4.5, a - 2.2, -1.7, "right")


def main():
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--german", type=Path, metavar="FILE", help="write the figure with German labels to FILE instead")
    args = ap.parse_args()
    out = args.german or OUT
    t = lambda key: TEXT[key][1 if args.german else 0]      # noqa: E731
    fig, (l, r) = plt.subplots(1, 2, figsize=(15.5, 6.2), width_ratios=(1.12, 1))
    above(l, holes(), t)
    section(r, t)
    fig.tight_layout(w_pad=1.5)
    fig.savefig(out, dpi=110, facecolor="white", bbox_inches="tight", pad_inches=0.1)
    print(out)


if __name__ == "__main__":
    main()
