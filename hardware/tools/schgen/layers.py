#!/usr/bin/env python3
"""Pictures of the four copper layers of the board, for a look over the routing without KiCad:

    python3 layers.py                    # KiCad's Python (in the container or on Windows), in hardware/tools/schgen
    python3 layers.py --blog DIR         # also the overview with German labels, for the blog post (DIR/NAME.jpg)

- hardware/osw-25w/images/osw-layer-1-top.png, -2-in1.png, -3-in2.png, -4-bottom.png: one layer each, 3000 px wide
  (13.3 px/mm), in the colours of KiCad's layers on its dark background: the copper of the zones, tracks, pads and
  vias, the holes light, and the outline of the board. Every layer is seen from above, the bottom one as well (as
  through the board, not mirrored), so that the four lie on top of each other.
- hardware/osw-25w/images/osw-layers.png: the four side by side, 2 x 2, 1600 px wide, with their names.
The zones are drawn as they are filled in the file: fill them in KiCad (B) or run the DRC before.
"""
import argparse
import math
from pathlib import Path

import pcbnew
from PIL import Image, ImageDraw, ImageFont

HW = Path(__file__).resolve().parents[2]
PCB = HW / "osw-25w" / "osw.kicad_pcb"
IMG = HW / "osw-25w" / "images"
PX = 3000 / 225.0           # px per mm of the single pictures (the board is 225 mm wide)
SS = 2                      # supersampling, for smooth edges
MARGIN = 2.0                # mm around the board
BACK = (0, 16, 35)          # KiCad's background
EDGE = (208, 210, 205)      # Edge.Cuts
HOLE = (232, 232, 232)
LAYERS = (                  # layer, file, KiCad colour, label (en, de)
    (pcbnew.F_Cu, "osw-layer-1-top.png", (200, 52, 52), ("1  F.Cu, top", "1  F.Cu, oben")),
    (pcbnew.In1_Cu, "osw-layer-2-in1.png", (127, 200, 127), ("2  In1.Cu, ground plane", "2  In1.Cu, Massefläche")),
    (pcbnew.In2_Cu, "osw-layer-3-in2.png", (206, 125, 44), ("3  In2.Cu, supplies and ground",
                                                            "3  In2.Cu, Versorgungen und Masse")),
    (pcbnew.B_Cu, "osw-layer-4-bottom.png", (77, 127, 196), ("4  B.Cu, bottom, seen from above",
                                                            "4  B.Cu, unten, von oben gesehen")),
)
FONTS = ("DejaVuSans-Bold.ttf", "NotoSans-Bold.ttf", "LiberationSans-Bold.ttf", "arialbd.ttf")


def font(size):
    for name in FONTS:
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            pass
    return ImageFont.load_default(size)


def outlines(sps):
    """Each outline of a polygon set with its holes, as lists of (x, y) in mm."""
    mm = pcbnew.ToMM
    for i in range(sps.OutlineCount()):
        o = sps.Outline(i)
        yield ([(mm(o.CPoint(j).x), mm(o.CPoint(j).y)) for j in range(o.PointCount())],
               [[(mm(h.CPoint(j).x), mm(h.CPoint(j).y)) for j in range(h.PointCount())]
                for h in (sps.Hole(i, k) for k in range(sps.HoleCount(i)))])


def area(pts):
    """Area of a polygon in mm² (shoelace)."""
    if len(pts) < 3:
        return 0.0
    return abs(sum(x0 * y1 - x1 * y0 for (x0, y0), (x1, y1) in zip(pts, pts[1:] + pts[:1]))) / 2


def holes(b):
    """Every drilled hole: (x, y, width, height, angle) in mm."""
    mm = pcbnew.ToMM
    out = []
    for t in b.GetTracks():
        if t.Type() == pcbnew.PCB_VIA_T:
            d = mm(t.GetDrillValue())
            out.append((mm(t.GetPosition().x), mm(t.GetPosition().y), d, d, 0.0))
    for p in b.GetPads():
        if p.GetDrillSizeX() > 0:
            out.append((mm(p.GetPosition().x), mm(p.GetPosition().y), mm(p.GetDrillSizeX()), mm(p.GetDrillSizeY()),
                        p.GetOrientationDegrees()))
    return out


def picture(b, layer, colour, box, hole_list, board_outline):
    x0, y0, x1, y1 = box
    s = PX * SS
    W, H = round((x1 - x0) * s), round((y1 - y0) * s)
    img = Image.new("RGB", (W, H), BACK)
    d = ImageDraw.Draw(img)
    P = lambda pts: [((x - x0) * s, (y - y0) * s) for x, y in pts]
    sps = pcbnew.SHAPE_POLY_SET()
    b.ConvertBrdLayerToPolygonalContours(layer, sps)
    # KiCad gives the filled zones fractured: each hole joined to the outline by a cut of zero width, which PIL would
    # draw as a hairline across the copper. Unfractured, each polygon is an outline with holes; drawn into a mask of
    # its own and added to the layer's mask, the holes of one polygon cannot erase the copper of another
    sps.Unfracture()
    mask = Image.new("L", (W, H), 0)
    for outer, inner in outlines(sps):
        if area(outer) < 1e-4:
            continue
        pts = P(outer)
        bx0, by0 = max(0, int(min(x for x, _ in pts)) - 1), max(0, int(min(y for _, y in pts)) - 1)
        bx1, by1 = min(W, int(max(x for x, _ in pts)) + 2), min(H, int(max(y for _, y in pts)) + 2)
        if bx1 <= bx0 or by1 <= by0:
            continue
        local = Image.new("L", (bx1 - bx0, by1 - by0), 0)
        ld = ImageDraw.Draw(local)
        ld.polygon([(x - bx0, y - by0) for x, y in pts], fill=255)
        for h in inner:
            if area(h) > 1e-4:
                ld.polygon([(x - bx0, y - by0) for x, y in P(h)], fill=0)
        mask.paste(255, (bx0, by0), local)
    img.paste(colour, (0, 0), mask)
    for x, y, w, h, a in hole_list:
        if abs(w - h) < 1e-6:
            r = w / 2 * s
            cx, cy = (x - x0) * s, (y - y0) * s
            d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=HOLE)
        else:                   # a slot: a thick line between the centres of its round ends, turned with the pad
            ln, wd = max(w, h) - min(w, h), min(w, h)
            ang = math.radians(-a + (0 if w > h else 90))
            dx, dy = math.cos(ang) * ln / 2, math.sin(ang) * ln / 2
            a_, b_ = ((x - dx - x0) * s, (y - dy - y0) * s), ((x + dx - x0) * s, (y + dy - y0) * s)
            d.line([a_, b_], fill=HOLE, width=max(1, round(wd * s)))
            for cx, cy in (a_, b_):
                r = wd / 2 * s
                d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=HOLE)
    for o, _ in board_outline:
        d.line(P(o + o[:1]), fill=EDGE, width=max(1, round(0.15 * s)))
    return img.resize((W // SS, H // SS), Image.LANCZOS)


def small(img, colors=48):
    """Fewer colours: the pictures are flat, a palette keeps the files small (the overview, with four layer colours
    and their edges, needs more, or the edges of one layer take the colour of another)."""
    return img.quantize(colors=colors, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)


def overview(pics, labels, width=1600):
    gap = 16
    w = (width - gap) // 2
    h = round(pics[0].height * w / pics[0].width)
    f = font(30)
    lh = 46
    out = Image.new("RGB", (width, 2 * (h + lh) + gap), (255, 255, 255))
    d = ImageDraw.Draw(out)
    for k, (pic, label) in enumerate(zip(pics, labels)):
        x, y = (k % 2) * (w + gap), (k // 2) * (h + lh + gap)
        d.text((x + 4, y + lh // 2), label, font=f, fill=(40, 40, 40), anchor="lm")
        out.paste(pic.resize((w, h), Image.LANCZOS), (x, y + lh))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--blog", type=Path, metavar="DIR", help="also write the overview with German labels to DIR")
    args = ap.parse_args()
    b = pcbnew.LoadBoard(str(PCB))
    edge = pcbnew.SHAPE_POLY_SET()
    b.GetBoardPolygonOutlines(edge, False)
    board_outline = list(outlines(edge))
    xs = [x for o, _ in board_outline for x, _ in o]
    ys = [y for o, _ in board_outline for _, y in o]
    box = (min(xs) - MARGIN, min(ys) - MARGIN, max(xs) + MARGIN, max(ys) + MARGIN)
    hole_list = holes(b)
    pics = []
    for layer, name, colour, _ in LAYERS:
        pic = picture(b, layer, colour, box, hole_list, board_outline)
        small(pic).save(IMG / name, optimize=True)
        pics.append(pic)
        print(f"{(IMG / name).relative_to(HW.parent)}: {pic.width} x {pic.height}")
    small(overview(pics, [lab[0] for *_, lab in LAYERS]), 192).save(IMG / "osw-layers.png", optimize=True)
    print(f"{(IMG / 'osw-layers.png').relative_to(HW.parent)}: the four, 2 x 2")
    if args.blog:
        args.blog.mkdir(parents=True, exist_ok=True)
        out = args.blog / "lagen.jpg"
        overview(pics, [lab[1] for *_, lab in LAYERS]).save(out, quality=88)
        print(f"{out}: the same with German labels")


if __name__ == "__main__":
    main()
