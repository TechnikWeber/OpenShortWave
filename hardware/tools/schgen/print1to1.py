#!/usr/bin/env python3
"""A print of a board at 1:1, to put the parts on before the board is ordered:

    python3 print1to1.py --board 25w             # or 5w; KiCad's Python (in the container or on Windows)

Writes osw-print-1to1.pdf into the folder of the board: one A4 sheet, landscape, with the whole board seen from above.
The pads are grey, the holes have their finished size, the silkscreen is as on the board. The large parts, those with a
footprint of this project first of all (CHECK), carry a number and the outline of their body; what to look at stands in
the list below the board. Two scales show whether the printer kept the size. Tracks, vias and zones are left out.

The PDF is written here, without a library: lines, polygons and Helvetica are all it needs.
"""
import math
import zlib

import boards
import pcbnew

BOARD = boards.this()
LAYOUT = BOARD.part("layout")
OUT = BOARD.prj / "osw-print-1to1.pdf"
PAGE = (297.0, 210.0)       # A4, landscape
LEFT, TOP = 11.0, 24.5      # mm from the edges of the sheet to the board: the tube of the BNC jack needs 17.4 mm
PT = 72 / 25.4              # points per mm
GREY, LINE, SILK, INK = (0.84,) * 3, (0.45,) * 3, (0.42,) * 3, (0.0,) * 3
BLUE, TEAL, WHITE = (0.05, 0.27, 0.62), (0.0, 0.45, 0.42), (1.0,) * 3
# what to put on the print: designators or names of footprints, and what to look at
CHECK = (
    (("J901",), "BNC jack: pins and posts, the tube beyond the rear edge"),
    (("J101", "J102"), "DC jack; terminal, its wire entry at the rear edge"),
    (("U201",), "Pico 2: pins, the USB jack at the left edge"),
    (("J1002", "J1003", "J1004"), "audio jacks: fronts flush with the front edge"),
    (("SW1001",), "encoder: five pins and both tabs"),
    (("J1006",), "loudspeaker terminal, its wire entry at the front edge"),
    (("J1005",), "socket 1 × 14, and the display in it: holes over H3, H5, H7, H8"),
    (("HS801",), "heat sink on its spacers MP801–MP805, inside the board"),
    (("K901",), "antenna relay G6K-2P-Y: eight pins"),
    (("J903",), "box header 2 × 5"),
    (("L_Wuerth_HCI-2212", "L_Wuerth_HCI-1890", "C_Rect_L26.5mm_W7.0mm_P22.50mm_MKS4",
      "C_Rect_L18.0mm_W5.0mm_P15.00mm_FKS3_FKP3"), "coils, film capacitors"),
    (("T901",), "coupler on an FT37-43, wound"),
    (("L_Toroid_T37_Vertical",), "T37 core, wound, standing"),
    (("L_Toroid_T50_Vertical",), "T50 core, wound, standing"),
    (("L_Toroid_T68_Vertical",), "T68 core, wound, standing"),
    (("L_Toroid_T106_Horizontal",), "T106 core, wound, lying"),
)

class Sheet:
    """One page of a PDF, drawn in mm from its top left corner."""

    def __init__(self):
        self.ops = [f"{PT:.6f} 0 0 {-PT:.6f} 0 {PAGE[1] * PT:.4f} cm 1 J 1 j"]

    def path(self, loops, close=True):
        for pts in loops:
            self.ops.append(" ".join(f"{x:.2f} {y:.2f} {'l' if i else 'm'}" for i, (x, y) in enumerate(pts))
                            + (" h" if close else ""))

    def fill(self, loops, colour, edge=None, width=0.0):
        """Closed loops filled, the holes in them left out; edge: a line of this colour around them."""
        self.ops.append("%.2f %.2f %.2f rg" % colour)
        if edge:
            self.ops.append("%.2f %.2f %.2f RG %.2f w [] 0 d" % (*edge, width))
        self.path(loops)
        self.ops.append("B*" if edge else "f*")

    def line(self, loops, colour, width, close=False, dash=None):
        self.ops.append("%.2f %.2f %.2f RG %.2f w [%s] 0 d" % (*colour, width, " ".join(map(str, dash or ()))))
        self.path(loops, close)
        self.ops.append("S")

    def text(self, x, y, s, size, colour=INK, bold=False, turn=False):
        """Text with its baseline at y, from x to the right (turn: from y upwards)."""
        s = s.encode("cp1252").replace(b"\\", b"\\\\").replace(b"(", b"\\(").replace(b")", b"\\)").decode("latin-1")
        m = "0 -1 -1 0" if turn else "1 0 0 -1"
        self.ops.append("BT %.2f %.2f %.2f rg /F%d %.2f Tf %s %.2f %.2f Tm (%s) Tj ET"
                        % (*colour, 2 if bold else 1, size, m, x, y, s))

    def save(self, path, title):
        font = "<< /Type /Font /Subtype /Type1 /BaseFont /Helvetica%s /Encoding /WinAnsiEncoding >>"
        body = zlib.compress("\n".join(self.ops).encode("latin-1"), 9)
        objs = [b"<< /Type /Catalog /Pages 2 0 R /ViewerPreferences << /PrintScaling /None >> >>",
                b"<< /Type /Pages /Kids [3 0 R] /Count 1 >>",
                (f"<< /Type /Page /Parent 2 0 R /MediaBox [0 0 {PAGE[0] * PT:.4f} {PAGE[1] * PT:.4f}] /Contents 4 0 R"
                 " /Resources << /Font << /F1 5 0 R /F2 6 0 R >> >> >>").encode(),
                b"<< /Length %d /Filter /FlateDecode >>\nstream\n" % len(body) + body + b"\nendstream",
                (font % "").encode(), (font % "-Bold").encode(), f"<< /Title ({title}) >>".encode()]
        out, at = bytearray(b"%PDF-1.6\n%\xe2\xe3\xcf\xd3\n"), []
        for i, o in enumerate(objs, 1):
            at.append(len(out))
            out += b"%d 0 obj\n" % i + o + b"\nendobj\n"
        xref = len(out)
        out += b"xref\n0 %d\n0000000000 65535 f \n" % (len(objs) + 1) + b"".join(b"%010d 00000 n \n" % a for a in at)
        out += b"trailer\n<< /Size %d /Root 1 0 R /Info %d 0 R >>\nstartxref\n%d\n%%%%EOF\n" % (len(objs) + 1, len(objs),
                                                                                              xref)
        path.write_bytes(out)


def circle(x, y, r, n=48):
    return [(x + r * math.cos(2 * math.pi * i / n), y + r * math.sin(2 * math.pi * i / n)) for i in range(n)]


def slot(x, y, w, h, angle):
    """The outline of an oval hole."""
    r, half = min(w, h) / 2, abs(w - h) / 2
    a = math.radians(-angle + (0 if w > h else 90))
    ends = ((half, -90), (-half, 90))
    pts = [(d + r * math.cos(math.radians(s + 7.5 * i)), r * math.sin(math.radians(s + 7.5 * i)))
           for d, s in ends for i in range(25)]
    return [(x + u * math.cos(a) - v * math.sin(a), y + u * math.sin(a) + v * math.cos(a)) for u, v in pts]


class Print:
    def __init__(self):
        self.b, self.s = pcbnew.LoadBoard(str(BOARD.pcb)), Sheet()
        edge = pcbnew.SHAPE_POLY_SET()
        self.b.GetBoardPolygonOutlines(edge, False)
        self.edge = [[(pcbnew.ToMM(p.x), pcbnew.ToMM(p.y)) for p in self.points(c)]
                     for i in range(edge.OutlineCount())
                     for c in [edge.Outline(i)] + [edge.Hole(i, k) for k in range(edge.HoleCount(i))]]
        xs, ys = zip(*self.edge[0])
        self.x0, self.y0, self.w, self.h = min(xs), min(ys), max(xs) - min(xs), max(ys) - min(ys)
        self.dx, self.dy = LEFT - self.x0, TOP - self.y0
        self.busy = []                                                  # boxes a number must not cover

    @staticmethod
    def points(chain):
        return [chain.CPoint(i) for i in range(chain.PointCount())]

    def at(self, p):
        return pcbnew.ToMM(p.x) + self.dx, pcbnew.ToMM(p.y) + self.dy

    def loops(self, sps):
        """Every outline of a polygon set with its holes, on the sheet, to 0.01 mm."""
        sps.Simplify()
        sps.SimplifyOutlines(pcbnew.FromMM(0.01))
        return [[self.at(p) for p in self.points(c)] for i in range(sps.OutlineCount())
                for c in [sps.Outline(i)] + [sps.Hole(i, k) for k in range(sps.HoleCount(i))]]

    def board(self):
        err = pcbnew.FromMM(0.005)
        for pad in self.b.GetPads():
            layer = pcbnew.F_Cu if pad.IsOnLayer(pcbnew.F_Cu) else pcbnew.B_Cu
            if pad.IsOnLayer(layer) and (layer == pcbnew.F_Cu or pad.GetDrillSizeX()):
                sps = pcbnew.SHAPE_POLY_SET()
                pad.TransformShapeToPolygon(sps, layer, 0, err, pcbnew.ERROR_INSIDE)
                if sps.OutlineCount():
                    self.s.fill(self.loops(sps), GREY, LINE, 0.04)
            bb = pad.GetBoundingBox()
            self.busy.append((*self.at(bb.GetOrigin()), *self.at(bb.GetEnd())))
        silk = pcbnew.SHAPE_POLY_SET()
        self.b.ConvertBrdLayerToPolygonalContours(pcbnew.F_SilkS, silk)
        self.s.fill(self.loops(silk), SILK)
        for pad in self.b.GetPads():
            w, h = pcbnew.ToMM(pad.GetDrillSizeX()), pcbnew.ToMM(pad.GetDrillSizeY())
            if w > 0:
                x, y = self.at(pad.GetPosition())
                o = circle(x, y, w / 2) if abs(w - h) < 1e-6 else slot(x, y, w, h, pad.GetOrientationDegrees())
                self.s.fill([o], WHITE, INK, 0.08)
        self.s.line([[(x + self.dx, y + self.dy) for x, y in c] for c in self.edge], INK, 0.2, close=True)

    def body(self, f):
        """The outline of a part from its fabrication layer, drawn; gives back its box."""
        layer = pcbnew.B_Fab if f.IsFlipped() else pcbnew.F_Fab
        box = []
        for g in f.GraphicalItems():
            if g.GetClass() == "PCB_SHAPE" and g.GetLayer() == layer:
                sps = pcbnew.SHAPE_POLY_SET()
                g.TransformShapeToPolygon(sps, layer, 0, pcbnew.FromMM(0.005), pcbnew.ERROR_INSIDE)
                loops = self.loops(sps)
                self.s.fill(loops, BLUE)
                box += sum(loops, [])
        xs, ys = zip(*box)
        return min(xs), min(ys), max(xs), max(ys)

    def number(self, n, box):
        """The number of a part, in the middle of its body or as near as no pad and no other number is covered."""
        r, cx, cy = 1.75, (box[0] + box[2]) / 2, (box[1] + box[3]) / 2
        spots = sorted(((math.hypot(i, j) / 2, cx + i / 2, cy + j / 2) for i in range(-60, 61) for j in range(-60, 61)))
        for _, x, y in spots:
            if all(math.hypot(max(b[0] - x, 0, x - b[2]), max(b[1] - y, 0, y - b[3])) > r + 0.15 for b in self.busy):
                break
        self.busy.append((x - r, y - r, x + r, y + r))
        self.s.fill([circle(x, y, r)], BLUE)
        size = 2.5 if n < 10 else 2.2
        self.s.text(x - len(str(n)) * 0.278 * size, y + 0.36 * size, str(n), size, WHITE, bold=True)

    def parts(self):
        """Numbers the parts of CHECK that the board has, and gives back the lines of the list."""
        lines, todo = [], []
        for what, text in CHECK:
            fps = sorted((f for f in self.b.GetFootprints()
                          if f.GetReference() in what or str(f.GetFPID().GetLibItemName()) in what),
                         key=lambda f: f.GetReference())
            if not fps:
                continue
            n = len(lines) + 1
            refs = ", ".join(f.GetReference() for f in fps) if len(fps) <= 4 else f"{len(fps)} places"
            lines.append((n, refs, text + (" (sits on the bottom side)" if fps[0].IsFlipped() else "")))
            todo += [(n, self.body(f)) for f in fps]
        for n, box in todo:                                             # after every outline, so that they lie on top
            self.number(n, box)
        return lines

    def display(self):
        """The outline of the display module above the board, from User.Comments."""
        for d in self.b.GetDrawings():
            if d.GetLayer() == pcbnew.Cmts_User and d.GetClass() == "PCB_SHAPE":
                bb = d.GetBoundingBox()
                (x0, y0), (x1, y1) = self.at(bb.GetOrigin()), self.at(bb.GetEnd())
                self.s.line([[(x0, y0), (x1, y0), (x1, y1), (x0, y1)]], TEAL, 0.25, close=True, dash=(2, 1.2))
                self.s.text(x1 - 40, y0 - 0.8, "display module, above the parts", 2.2, TEAL)

    def scales(self):
        """100 mm across and 100 mm up, with a tick for every millimetre."""
        x, y = PAGE[0] - LEFT - 100, TOP - 6.5
        # up: right of the board, or left of it when a printer would cut it off there (the last 5 mm of the sheet)
        foot, right = TOP + self.h - 2, LEFT + self.w + 6.0 <= PAGE[0] - 5.0
        up, out = (LEFT + self.w + 2.5, 1) if right else (LEFT - 2.5, -1)
        marks = [(i, 3.0 if i % 10 == 0 else 2.2 if i % 5 == 0 else 1.4) for i in range(101)]
        self.s.line([[(x, y), (x + 100, y)]] + [[(x + i, y), (x + i, y - t)] for i, t in marks], INK, 0.1)
        self.s.line([[(up, foot), (up, foot - 100)]] + [[(up, foot - i), (up + out * t, foot - i)] for i, t in marks],
                    INK, 0.1)
        self.s.text(x, y - 4, "0", 2.4)
        self.s.text(x + 91.8, y - 4, "100 mm", 2.4)
        self.s.text(up + 3 if right else up, foot - 103.5, "100 mm", 2.4, turn=True)

    def draw(self):
        s = self.s
        rev = self.b.GetTitleBlock().GetRevision()
        self.board()
        lines = self.parts()
        self.display()
        self.scales()
        s.text(LEFT, 9.5, f"OpenShortWave, {BOARD.name[:-1]} W board v{rev}, from above, 1:1", 4.2, bold=True)
        s.text(LEFT, 14.0, "Print it on A4 at 100 % (actual size), not fitted to the page. The outline must measure "
                           f"{self.w:.1f} × {self.h:.1f} mm, each scale 100.0 mm.", 2.4)
        s.text(LEFT, 17.6, "Grey: pads. Circles: holes in their finished size. Blue: the body of a part as its footprint "
                           "has it. Tracks and vias are left out.", 2.4)
        rows = math.ceil(len(lines) / 3)
        y0 = TOP + self.h + 6.5
        for i, (n, name, text) in enumerate(lines):
            x, y = LEFT + (i // rows) * (PAGE[0] - 2 * LEFT) / 3, y0 + (i % rows) * 5.0
            s.line([[(x, y - 2.2), (x + 2.6, y - 2.2), (x + 2.6, y + 0.4), (x, y + 0.4)]], INK, 0.15, close=True)
            s.text(x + 4.0, y, str(n), 2.5, BLUE, bold=True)
            s.text(x + 8.0, y, f"{name}: {text}", 2.3)
        s.save(OUT, f"OpenShortWave {BOARD.name} v{rev}, print at 1:1")
        print(f"{OUT.relative_to(boards.HW.parent)}: board {self.w:.2f} x {self.h:.2f} mm, {len(lines)} lines to check, "
              f"{OUT.stat().st_size / 1024:.0f} kB")


if __name__ == "__main__":
    Print().draw()
