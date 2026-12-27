"""Draw the floor plan of the board with its critical spots (figure of hardware/osw-25w/LAYOUT.md).

    .venv/bin/python hardware/tools/schgen/floorplan.py

Reads osw.kicad_pcb: the board outline, the courtyard of every footprint, the floor plan on User.Drawings and the
outline of the display on User.Comments. Writes hardware/osw-25w/images/osw-floorplan.png. Needs matplotlib, not
pcbnew.
"""
import math
import sys
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt                                     # noqa: E402
from matplotlib.patches import Circle, FancyArrowPatch, Polygon, Rectangle   # noqa: E402

sys.path.insert(0, str(Path(__file__).parent))
import kisch as k                                                   # noqa: E402

HW = Path(__file__).resolve().parents[2]
PCB = HW / "osw-25w" / "osw.kicad_pcb"
OUT = HW / "osw-25w" / "images" / "osw-floorplan.png"

# the critical spots of hardware/osw-25w/LAYOUT.md: number, the part the marker sits next to, and at which corner of its
# courtyard ("tl" top left, "tr" top right)
SPOTS = [(1, "U107", "tr"), (2, "Q841", "tl"), (3, "Q702", "tl"), (4, "R703", "tl"), (5, "U402", "tl"),
         (6, "U301", "tl"), (7, "L1222", "tl"), (8, "U101", "tl"), (9, "K901", "tl")]
ISOLATION = ("U107", "U402")        # the distance the figure dimensions: front buck to the receiver mixer

INK, MUTED, GRID = "#1f2328", "#59636e", "#d0d7de"
ACCENT = "#c2410c"
DISPLAY = "#0f766e"


def rot(x, y, a):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return x * c + y * s, -x * s + y * c


def points(e):
    """Corner points of a graphic item in its own coordinates."""
    kind = e[0]
    if kind in ("fp_line", "fp_rect", "gr_line", "gr_rect"):
        a, c = k.first(e, "start"), k.first(e, "end")
        pts = [(float(a[1]), float(a[2])), (float(c[1]), float(c[2]))]
        if kind.endswith("rect"):
            pts += [(pts[0][0], pts[1][1]), (pts[1][0], pts[0][1])]
        return pts
    if kind in ("fp_circle",):
        c, e2 = k.first(e, "center"), k.first(e, "end")
        r = math.hypot(float(e2[1]) - float(c[1]), float(e2[2]) - float(c[2]))
        cx, cy = float(c[1]), float(c[2])
        return [(cx - r, cy - r), (cx + r, cy + r), (cx - r, cy + r), (cx + r, cy - r)]
    if kind in ("fp_arc", "gr_arc"):
        return [(float(p[1]), float(p[2])) for p in (k.first(e, "start"), k.first(e, "mid"), k.first(e, "end"))]
    if kind in ("fp_poly", "gr_poly"):
        return [(float(p[1]), float(p[2])) for p in k.find(k.first(e, "pts"), "xy")]
    return []


def layer(e):
    lay = k.first(e, "layer")
    return str(lay[1]) if lay else ""


def main():
    t = k.parse(PCB.read_text(encoding="utf-8"))
    edge = [p for e in t if isinstance(e, list) and e and e[0].startswith("gr_") and layer(e) == "Edge.Cuts"
            for p in points(e)]
    ox, oy = min(p[0] for p in edge), min(p[1] for p in edge)
    w, h = max(p[0] for p in edge) - ox, max(p[1] for p in edge) - oy

    parts = {}
    for fp in k.find(t, "footprint"):
        at = k.first(fp, "at")
        x, y, a = float(at[1]) - ox, float(at[2]) - oy, float(at[3]) if len(at) > 3 else 0.0
        ref = [str(p[2]) for p in k.find(fp, "property") if p[1] == "Reference"][0]
        loc = [p for e in fp if isinstance(e, list) and e and e[0].startswith("fp_") and layer(e) == "F.CrtYd"
               for p in points(e)]
        if not loc:
            continue
        x0, y0 = min(p[0] for p in loc), min(p[1] for p in loc)
        x1, y1 = max(p[0] for p in loc), max(p[1] for p in loc)
        corners = [rot(px, py, a) for px, py in ((x0, y0), (x1, y0), (x1, y1), (x0, y1))]
        dnp = k.first(fp, "attr") is not None and "dnp" in k.first(fp, "attr")
        parts[ref] = ([(x + cx, y + cy) for cx, cy in corners], (x, y), dnp)

    fig, ax = plt.subplots(figsize=(14, 14 * (h + 17) / (w + 6)), dpi=150)
    ax.add_patch(Rectangle((0, 0), w, h, facecolor="#f6f8fa", edgecolor=INK, linewidth=1.2))
    for poly, _, dnp in parts.values():
        ax.add_patch(Polygon(poly, closed=True, facecolor="none" if dnp else "#dde3e9",
                             edgecolor="#9aa5b1", linewidth=0.5, linestyle=(0, (2, 1.5)) if dnp else "solid"))
    for e in t:
        if not (isinstance(e, list) and e and layer(e) == "Dwgs.User"):
            continue
        if e[0] == "gr_rect":
            (x0, y0), (x1, y1) = points(e)[:2]
            ax.add_patch(Rectangle((x0 - ox, y0 - oy), x1 - x0, y1 - y0, facecolor="none", edgecolor=MUTED,
                                   linewidth=0.8, linestyle=(0, (4, 2))))
        elif e[0] == "gr_text":
            at = k.first(e, "at")
            ax.text(float(at[1]) - ox, float(at[2]) - oy, str(e[1]), fontsize=8.5, color=INK, va="top",
                    ha="left", fontweight="bold", linespacing=1.25)
    for e in t:                       # the display above the board
        if isinstance(e, list) and e and layer(e) == "Cmts.User" and e[0] == "gr_rect":
            (x0, y0), (x1, y1) = points(e)[:2]
            ax.add_patch(Rectangle((x0 - ox, y0 - oy), x1 - x0, y1 - y0, facecolor=DISPLAY, alpha=0.06,
                                   edgecolor="none", zorder=1))
            ax.add_patch(Rectangle((x0 - ox, y0 - oy), x1 - x0, y1 - y0, facecolor="none", edgecolor=DISPLAY,
                                   linewidth=2.0, linestyle=(0, (6, 3)), zorder=4))
            ax.text(x1 - ox - 1, y0 - oy - 0.8, "4″ display above the board: parts below ≤ 7 mm", fontsize=8.5,
                    color=DISPLAY, ha="right", va="bottom", fontweight="bold", zorder=6,
                    bbox=dict(boxstyle="round,pad=0.2", facecolor="white", edgecolor="none", alpha=0.9))

    (a_poly, a_c, _), (b_poly, b_c, _) = parts[ISOLATION[0]], parts[ISOLATION[1]]
    dist = math.hypot(b_c[0] - a_c[0], b_c[1] - a_c[1])
    ax.add_patch(FancyArrowPatch(a_c, b_c, arrowstyle="<|-|>", mutation_scale=12, color=ACCENT, linewidth=1.4,
                                 shrinkA=4, shrinkB=4))
    mx, my = a_c[0] + 0.3 * (b_c[0] - a_c[0]), a_c[1] + 0.3 * (b_c[1] - a_c[1])     # clear of the group names
    ax.text(mx, my - 1.5, f"front buck to receiver: {dist:.0f} mm", fontsize=9, color=INK, ha="center",
            va="bottom", rotation=-math.degrees(math.atan2(b_c[1] - a_c[1], b_c[0] - a_c[0])),
            rotation_mode="anchor", bbox=dict(boxstyle="round,pad=0.25", facecolor="white", edgecolor="none"))

    for n, ref, corner in SPOTS:
        poly = parts[ref][0]
        x = max(p[0] for p in poly) if corner == "tr" else min(p[0] for p in poly)
        y = min(p[1] for p in poly)
        ax.add_patch(Circle((x, y), 2.6, facecolor=ACCENT, edgecolor="white", linewidth=1.2, zorder=5))
        ax.text(x, y, str(n), fontsize=9, color="white", ha="center", va="center", fontweight="bold", zorder=6)

    ax.text(0, h + 4, "Front edge: internal microphone, microphone, phones and key jacks (under the display), "
            "encoder, buttons, accessory header     ·     the display socket J1005 at the left edge", fontsize=8.5,
            color=MUTED, va="top")
    ax.text(0, -2.5, "Rear edge: DC input, antenna (BNC)     ·     "
            "left edge: USB of the Pico 2", fontsize=8.5, color=MUTED, va="bottom")
    ax.set_xlim(-3, w + 3)
    ax.set_ylim(h + 9, -8)
    ax.set_aspect("equal")
    ax.axis("off")
    fig.tight_layout(pad=0.4)
    OUT.parent.mkdir(parents=True, exist_ok=True)
    fig.savefig(OUT, facecolor="white")
    print(f"{OUT.relative_to(HW.parent)}: {len(parts)} footprints, {ISOLATION[0]} to {ISOLATION[1]} {dist:.0f} mm")


if __name__ == "__main__":
    main()
