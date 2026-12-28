#!/usr/bin/env python3
"""Pictures of the places of a board that a reviewer should see, for its REVIEW.md, without KiCad:

    python3 reviewpics.py --board 25w            # or 5w; KiCad's Python (in the container or on Windows)
    python3 reviewpics.py --board 25w stage      # only this one

Writes images/osw-review-NAME.png for every entry of REVIEW in the layout.py of the board: the copper of the named layers
in one colour for each function, the rest grey, with the designators, the notes of the entry and a scale. The zones are
drawn as they are filled in the file: fill them in KiCad (B) or run the DRC before.
"""
import sys

import boards
import pcbnew
from layers import area, font, holes, outlines, small
from PIL import Image, ImageDraw

BOARD = boards.this()
LAYOUT = BOARD.part("layout")
SS = 2                                                  # supersampling, for smooth edges
COLOURS = {"orange": (244, 114, 48), "blue": (37, 125, 224), "green": (0, 184, 148), "dark": (64, 74, 88)}
GROUND, OTHER, BACK, INK, MUTED = (229, 232, 236), (196, 201, 208), (255, 255, 255), (25, 25, 25), (102, 108, 116)
mm = pcbnew.ToMM


class Picture:
    def __init__(self, b, spec):
        self.b, self.spec = b, spec
        (self.x0, self.y0, x1, y1), self.px = spec["box"], spec["px"]
        self.w, self.h = round((x1 - self.x0) * self.px), round((y1 - self.y0) * self.px)
        self.img = Image.new("RGB", (self.w * SS, self.h * SS), BACK)
        self.net = {n: COLOURS[c] for c, _, nets in spec["nets"] for n in nets}

    def at(self, x, y, s=1):
        """A point in mm from the rear left corner of the board, on the picture."""
        return (x - self.x0) * self.px * s, (y - self.y0) * self.px * s

    def fill(self, sps, colour):
        """A polygon set of the board in one colour; each polygon in a mask of its own, so that holes stay holes."""
        sps.Unfracture()
        for outer, inner in outlines(sps):
            if area(outer) < 1e-4:
                continue
            P = [self.at(x - LAYOUT.X0, y - LAYOUT.Y0, SS) for x, y in outer]
            x0, y0 = max(0, int(min(p[0] for p in P)) - 1), max(0, int(min(p[1] for p in P)) - 1)
            x1 = min(self.img.width, int(max(p[0] for p in P)) + 2)
            y1 = min(self.img.height, int(max(p[1] for p in P)) + 2)
            if x1 <= x0 or y1 <= y0:
                continue
            mask = Image.new("L", (x1 - x0, y1 - y0), 0)
            d = ImageDraw.Draw(mask)
            d.polygon([(x - x0, y - y0) for x, y in P], fill=255)
            for hole in inner:
                q = [self.at(x - LAYOUT.X0, y - LAYOUT.Y0, SS) for x, y in hole]
                d.polygon([(x - x0, y - y0) for x, y in q], fill=0)
            self.img.paste(colour, (x0, y0), mask)

    def copper(self):
        """Zones, tracks and pads of the layers, the last layer first; the coloured nets lie over the grey ones."""
        err = pcbnew.FromMM(0.005)
        for name in reversed(self.spec["layers"]):
            layer, items = self.b.GetLayerID(name), []
            for z in self.b.Zones():
                if z.IsOnLayer(layer) and not z.GetIsRuleArea() and self.spec.get("ground", True):
                    items.append((z.GetNetname(), pcbnew.SHAPE_POLY_SET(z.GetFilledPolysList(layer)), 0))
            for kind, group in ((1, self.b.GetTracks()), (2, self.b.GetPads())):
                for i in group:
                    if i.IsOnLayer(layer):
                        sps = pcbnew.SHAPE_POLY_SET()
                        i.TransformShapeToPolygon(sps, layer, 0, err, pcbnew.ERROR_INSIDE)
                        items.append((i.GetNetname(), sps, kind))
            short = [(n.split("/")[-1], sps, kind) for n, sps, kind in items]
            for net, sps, kind in sorted(short, key=lambda i: (i[0] in self.net, i[2])):
                colour = self.net.get(net, GROUND if net == "GND" else OTHER)
                if kind == 2:                           # pads darker than the tracks that end in them
                    colour = tuple(round(v * 0.82) for v in colour)
                self.fill(sps, colour)

    def lines(self):
        """The drilled holes, the outlines of the parts (F.Fab) and the edge of the board."""
        d = ImageDraw.Draw(self.img)
        for x, y, w, h, _ in holes(self.b):
            (cx, cy), r = self.at(x - LAYOUT.X0, y - LAYOUT.Y0, SS), min(w, h) / 2 * self.px * SS
            d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=BACK, outline=MUTED, width=SS)
        for f in self.b.GetFootprints():
            for g in f.GraphicalItems():
                if g.GetClass() == "PCB_SHAPE" and g.GetLayer() == pcbnew.F_Fab:
                    bb = g.GetBoundingBox()
                    if max(mm(bb.GetWidth()), mm(bb.GetHeight())) < self.spec.get("outline", 0):
                        continue
                    sps = pcbnew.SHAPE_POLY_SET()
                    g.SetWidth(pcbnew.FromMM(1.3 / self.px))
                    g.TransformShapeToPolygon(sps, pcbnew.F_Fab, 0, pcbnew.FromMM(0.005), pcbnew.ERROR_INSIDE)
                    self.fill(sps, MUTED)
        edge = pcbnew.SHAPE_POLY_SET()
        self.b.GetBoardPolygonOutlines(edge, False)
        for o, _ in outlines(edge):
            pts = [self.at(x - LAYOUT.X0, y - LAYOUT.Y0, SS) for x, y in o]
            d.line(pts + pts[:1], fill=INK, width=2 * SS)

    def words(self):
        """Designators, notes with their lines, the legend and the scale: at the final size, for sharp letters."""
        self.img = self.img.resize((self.w, self.h), Image.LANCZOS)
        d = ImageDraw.Draw(self.img)
        halo = dict(stroke_width=3, stroke_fill=BACK)
        for ref in self.spec.get("refs", ()):
            f = self.b.FindFootprintByReference(ref)
            c = f.GetCourtyard(pcbnew.F_CrtYd).BBox().GetCenter()
            d.text(self.at(mm(c.x) - LAYOUT.X0, mm(c.y) - LAYOUT.Y0), ref, font=font(17), fill=INK, anchor="mm", **halo)
        for text, (x, y), *targets in self.spec.get("notes", ()):
            f = font(20 if targets else 22)
            box = d.multiline_textbbox(self.at(x, y), text, font=f, anchor="lm", spacing=5)
            for t in targets:
                tx, ty = self.at(*t)
                sx, sy = min(max(tx, box[0]), box[2]), min(max(ty, box[1]), box[3])
                d.line([(sx, sy), (tx, ty)], fill=BACK, width=6)
                d.line([(sx, sy), (tx, ty)], fill=INK, width=2)
                d.ellipse([tx - 4, ty - 4, tx + 4, ty + 4], fill=INK)
            d.rectangle([box[0] - 7, box[1] - 5, box[2] + 7, box[3] + 6], fill=BACK)
            d.multiline_text(self.at(x, y), text, font=f, fill=INK, anchor="lm", spacing=5)
        rows = [(COLOURS[c], t) for c, t, _ in self.spec["nets"]] + (
            [(GROUND, "ground")] if self.spec.get("ground", True) else []) + [(OTHER, "other nets")]
        foot, f = 58, font(20)
        out = Image.new("RGB", (self.w, self.h + foot), BACK)
        out.paste(self.img, (0, 0))
        d, x = ImageDraw.Draw(out), 14
        for colour, text in rows:
            d.rectangle([x, self.h + 18, x + 26, self.h + 40], fill=colour, outline=MUTED)
            d.text((x + 34, self.h + 29), text, font=f, fill=INK, anchor="lm")
            x += 34 + d.textlength(text, font=f) + 26
        bar = self.spec["bar"] * self.px
        d.line([(self.w - 14 - bar, self.h + 40), (self.w - 14, self.h + 40)], fill=INK, width=4)
        d.text((self.w - 14 - bar / 2, self.h + 33), f"{self.spec['bar']} mm", font=f, fill=INK, anchor="mb")
        if x > self.w - 14 - bar:
            print(f"  the legend is {x - self.w + 14 + bar:.0f} px too wide")
        return out


def main():
    names = [a for a in sys.argv[1:] if not a.startswith("-")] or list(LAYOUT.REVIEW)
    for name in names:
        p = Picture(pcbnew.LoadBoard(str(BOARD.pcb)), LAYOUT.REVIEW[name])
        p.copper()
        p.lines()
        out = BOARD.images / f"osw-review-{name}.png"
        pic = p.words()
        small(pic, 96).save(out, optimize=True)
        print(f"{out.relative_to(boards.HW.parent)}: {pic.width} x {pic.height}, {out.stat().st_size / 1024:.0f} kB")


if __name__ == "__main__":
    main()
