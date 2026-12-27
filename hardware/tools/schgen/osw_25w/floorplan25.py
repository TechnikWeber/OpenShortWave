"""Draw the proposed floor plan of board v0.3 at 25 W (figure of hardware/osw-25w/LAYOUT.md, Floor plan of v0.3).

    .venv/bin/python hardware/tools/schgen/osw_25w/floorplan25.py

A proposal of 21 December 2026, before any part moved: the blocks of v0.2 where they stay, the new transmitter part to the
right and the tall parts to scale (heat sink, toroids, converter inductors, display). Writes
hardware/osw-25w/images/osw-v03-floorplan.png. Needs matplotlib, not pcbnew.
"""
from pathlib import Path

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt                                     # noqa: E402
from matplotlib.patches import Circle, Rectangle                    # noqa: E402

HW = Path(__file__).resolve().parents[3]
OUT = HW / "osw-25w" / "images" / "osw-v03-floorplan.png"

W, H = 275.0, 150.0                 # proposed board [mm]; v0.2: 225 x 120
W2, H2 = 225.0, 120.0
SHIFT = H - H2                      # the front blocks of v0.2 move to the front by this much
DISPLAY = (1.0, H - 4 - 58.32, 108.04, 61.74)   # as in layout.py: 4 mm from the front edge
SINK = (175.0, 112.0, 97.0, 37.5)   # Fischer SK 04, 37.5 mm: the four dies along its rear edge, 3 mm from the
#                                     right edge, so that the controls keep their 48 mm
LANES = ("40 m", "80 m", "11 + 10 m", "20 m")   # from left to right, the hot stages in the middle (heat25.py)
LANE_X0, LANE_W = 155.0, 30.0       # four lanes of 30 mm: a T106 lying flat is 30 mm wide with its winding

# blocks: name, (x0, y0, x1, y1) [mm, y from the rear edge], whether v0.3 changes it (LAYOUT.md, Floor plan of v0.3)
BLOCKS = [
    ("Power", (0, 0, 46, 31), True),
    ("MCU", (0, 31, 64, 57), False),
    ("Receiver", (72, 0, 122, 33), False),
    ("Codec", (64, 33, 84, 57), False),
    ("Synthesizer", (84, 33, 104, 57), False),
    ("Port exp.", (104, 33, 122, 57), False),
    ("Band-pass", (122, 0, 150, 40), False),
    ("Relay driver", (122, 40, 150, 52), True),
    ("RF out", (150, 0, 175, 56), True),
    ("Low-pass", (175, 0, W, 56), True),
    ("PA\nnetworks", (LANE_X0, 56, W, 112), True),
    ("Envelope", (122, 56, 155, 112), True),
    ("Accessory", (122, 112, 155, 122), False),
    ("Free: 122 × 30 mm", (0, 57, 122, DISPLAY[1] - 1), True),
    ("Socket", (6, 62 + SHIFT, 16, 90 + SHIFT), False),
    ("Front supply", (16, 60 + SHIFT, 44, 90 + SHIFT), False),
    ("Speaker", (44, 60 + SHIFT, 72, 90 + SHIFT), False),
    ("Touch", (6, 92 + SHIFT, 23, 110 + SHIFT), False),
    ("Mic, phones, key", (24, H - 28, 94, H), False),
    ("J1006", (109, 96 + SHIFT, 122, H - 2), False),
    ("Controls", (124, H - 28, 172, H), False),
]

INK, MUTED, GRID = "#1f2328", "#59636e", "#d0d7de"
NEW = "#c2410c"
DISPLAY_C = "#0f766e"
SINK_C = "#6e7781"
CORE = "#8c6d46"


def box(ax, x0, y0, x1, y1, **kw):
    ax.add_patch(Rectangle((x0, y0), x1 - x0, y1 - y0, **kw))


def main():
    fig, ax = plt.subplots(figsize=(13.5, 8.2))
    ax.set_aspect("equal")
    ax.set_xlim(-4, W + 4)
    ax.set_ylim(H + 16, -14)
    ax.axis("off")
    box(ax, 0, 0, W, H, fc="#f6f8fa", ec=INK, lw=1.6, zorder=0)
    box(ax, 0, 0, W2, H2, fc="none", ec=MUTED, lw=1.0, ls=(0, (2, 3)), zorder=5)

    for name, (x0, y0, x1, y1), new in BLOCKS:
        box(ax, x0 + 0.6, y0 + 0.6, x1 - 0.6, y1 - 0.6, fc="white" if new else "#eef1f4",
            ec=NEW if new else MUTED, lw=1.3 if new else 0.8, ls="-" if new else (0, (4, 2)), zorder=1)
        if x1 - x0 < 14:                                # narrow: the name along the block
            ax.text((x0 + x1) / 2, y0 + 2, name, ha="left", va="center", rotation=-90, rotation_mode="anchor",
                    fontsize=8.5, fontweight="bold", color=INK, zorder=7)
        else:
            ax.text(x0 + 2, y0 + 2, name, ha="left", va="top", fontsize=8.5, fontweight="bold", color=INK, zorder=7)

    # display above the board; under it, where the envelope converter of v0.2 sat, room is free
    x, y, w, h = DISPLAY
    box(ax, x, y, x + w, y + h, fc=DISPLAY_C, alpha=0.06, ec=DISPLAY_C, lw=2.0, ls=(0, (6, 3)), zorder=3)
    ax.text(90.5, 105, "4″ display\nabove the board:\nparts below\nat most 7 mm", ha="center", va="center",
            fontsize=8.5, color=DISPLAY_C, fontweight="bold", zorder=7)

    # the four lanes, from the drain at the heat sink to the rear: RF choke (T68 standing), series inductor (T106
    # lying flat), the band's relay K11x1 on PA_OUT, which runs to K901 as on v0.2
    for k, band in enumerate(LANES):
        x0 = LANE_X0 + k * LANE_W
        box(ax, x0 + 1, 57, x0 + LANE_W - 1, 111, fc="none", ec=MUTED, lw=0.6, ls=(0, (1, 2)), zorder=2)
        ax.add_patch(Circle((x0 + LANE_W / 2, 79), 14.5, fc=CORE, alpha=0.25, ec=CORE, lw=1.0, zorder=4))
        ax.add_patch(Circle((x0 + LANE_W / 2, 79), 7.0, fc="#f6f8fa", ec=CORE, lw=0.8, zorder=4))
        box(ax, x0 + 5, 95.5, x0 + 25, 105.5, fc=CORE, alpha=0.35, ec=CORE, lw=1.0, zorder=4)
        box(ax, x0 + 18, 57.5, x0 + 28, 64, fc="#d8dee4", ec=MUTED, lw=0.8, zorder=4)
        ax.text(x0 + LANE_W / 2, 100.5, "T68", ha="center", va="center", fontsize=6.5, color=INK, zorder=7)
        ax.text(x0 + LANE_W / 2, 79, "T106", ha="center", va="center", fontsize=6.5, color=INK, zorder=7)
        ax.text(x0 + LANE_W / 2, 108.8, band, ha="center", va="center", fontsize=7.5, fontweight="bold",
                color=INK, zorder=7)
    ax.plot([LANE_X0 + 3 * LANE_W + 28, 161, 161], [57.3, 57.3, 51.5], color=NEW, lw=1.6, zorder=5,
            solid_capstyle="butt")
    ax.text(159.5, 54, "PA_OUT", ha="right", va="center", fontsize=6.5, color=INK, zorder=7)
    box(ax, 156, 45, 166, 51.5, fc="#d8dee4", ec=MUTED, lw=0.8, zorder=4)
    ax.text(161, 48.25, "K901", ha="center", va="center", fontsize=6.5, color=INK, zorder=7)
    # low-pass rows: three T68 standing in each, 10 m along the rear edge, 80 m in front
    for r, band in enumerate(("10 m", "20 m", "40 m", "80 m")):
        y0 = 5 + r * 12.6
        box(ax, 178, y0 + 2, 188, y0 + 11, fc="#d8dee4", ec=MUTED, lw=0.8, zorder=4)
        for j in range(3):
            xc = 200 + j * 25
            box(ax, xc - 10, y0 + 2, xc + 10, y0 + 11.5, fc=CORE, alpha=0.35, ec=CORE, lw=0.8, zorder=4)
        ax.text(W - 2, y0 + 7, band, ha="right", va="center", fontsize=7, color=INK, zorder=7)

    # converter inductors (Würth WE-HCI) and the heat sink with the dies
    for (cx, cy, s, t) in ((138.5, 72, 22.5, "22 µH"), (138.5, 97, 18.3, "15 µH")):
        box(ax, cx - s / 2, cy - s / 2, cx + s / 2, cy + s / 2, fc=SINK_C, alpha=0.25, ec=SINK_C, lw=1.0, zorder=4)
        ax.text(cx, cy, t, ha="center", va="center", fontsize=7, color=INK, zorder=7)
    x, y, w, h = SINK
    box(ax, x, y, x + w, y + h, fc=SINK_C, alpha=0.35, ec=INK, lw=1.4, hatch="||", zorder=4)
    ax.text(x + w / 2, y + h / 2 + 4, "heat sink SK 04, 97 × 37.5 mm, fins up through the lid\n"
            "over the four transistors and drivers", ha="center", va="center", fontsize=8, color=INK,
            fontweight="bold", zorder=7, bbox=dict(fc="white", ec="none", alpha=0.8, pad=1.5))
    for k in range(4):
        dx = x + w * (k + 0.5) / 4
        box(ax, dx - 1.5, y + 0.5, dx + 1.5, y + 3.5, fc=NEW, ec=NEW, zorder=6)

    # connectors at the edges (J901 and J101 where they are on v0.2)
    box(ax, 157, -5, 168, 0, fc=INK, ec=INK, zorder=6)
    ax.text(162.5, -6, "BNC", ha="center", va="bottom", fontsize=7.5, color=INK)
    box(ax, 9, -5, 21, 0, fc=INK, ec=INK, zorder=6)
    ax.text(15, -6, "DC in", ha="center", va="bottom", fontsize=7.5, color=INK)

    ax.text(0, -12, f"Proposal for v0.3: {W:g} × {H:g} mm. Rear edge: DC input, antenna. Orange: blocks that change; "
            f"dotted line: the outline of v0.2, {W2:g} × {H2:g} mm", ha="left", va="bottom", fontsize=9, color=MUTED)
    ax.text(0, H + 12, "Front edge: jacks under the display, speaker terminal, encoder and buttons; the heat sink "
            "at the front right corner", ha="left", va="bottom", fontsize=9, color=MUTED)
    fig.tight_layout()
    OUT.parent.mkdir(exist_ok=True)
    fig.savefig(OUT, dpi=150)
    plt.close(fig)
    print("wrote", OUT)


if __name__ == "__main__":
    main()
