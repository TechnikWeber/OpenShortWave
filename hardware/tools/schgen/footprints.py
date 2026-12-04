"""Footprints that the project library gained after the first draft, drawn from the datasheet dimensions.

    python3 footprints.py       # writes the footprints below into hardware/lib/osw.pretty

Every coordinate comes from the manufacturer's land pattern or hole pattern, as noted next to each footprint.
The uuids are derived from the footprint names, so running it again changes nothing.
"""
from pathlib import Path

import kisch as k
from draw import det_uuid
from kisch import Q

LIB = Path(__file__).resolve().parents[2] / "lib" / "osw.pretty"
WE_DS = "https://www.we-online.com/components/products/datasheet/{}.pdf"


class Fp:
    def __init__(self, name, descr, tags):
        self.name, self.n = name, 0
        self.items = [["footprint", Q(name), ["version", 20260206], ["generator", Q("pcbnew")],
                       ["generator_version", Q("10.0")], ["layer", Q("F.Cu")], ["descr", Q(descr)], ["tags", Q(tags)]]]
        self.body = []

    def uid(self):
        self.n += 1
        return ["uuid", Q(det_uuid(f"osw-fp:{self.name}:{self.n}"))]

    def text(self, kind, value, x, y, layer, angle=0):
        self.items[0].append(["property", Q(kind), Q(value), ["at", x, y, angle], ["layer", Q(layer)], self.uid(),
                              ["effects", ["font", ["size", 1, 1], ["thickness", 0.15]]]])

    @staticmethod
    def stroke(width):
        return ["stroke", ["width", width], ["type", "solid"]]

    def line(self, x0, y0, x1, y1, layer, width):
        self.body.append(["fp_line", ["start", x0, y0], ["end", x1, y1], self.stroke(width), ["layer", Q(layer)],
                          self.uid()])

    def rect(self, x0, y0, x1, y1, layer, width):
        self.body.append(["fp_rect", ["start", x0, y0], ["end", x1, y1], self.stroke(width), ["fill", "no"],
                          ["layer", Q(layer)], self.uid()])

    def circle(self, x, y, r, layer, width):
        self.body.append(["fp_circle", ["center", x, y], ["end", x + r, y], self.stroke(width), ["fill", "no"],
                          ["layer", Q(layer)], self.uid()])

    def pad(self, num, x, y, size, drill, shape="circle"):
        """Plated hole: size and drill are a number (round) or a pair (oval or slot, width x height)."""
        sx, sy = size if isinstance(size, tuple) else (size, size)
        dr = ["drill", "oval", drill[0], drill[1]] if isinstance(drill, tuple) else ["drill", drill]
        self.body.append(["pad", Q(num), "thru_hole", shape, ["at", x, y], ["size", sx, sy], dr,
                          ["layers", Q("*.Cu"), Q("*.Mask")], ["remove_unused_layers", "no"], self.uid()])

    def write(self):
        doc = self.items[0] + [["attr", "through_hole"]] + self.body + [["embedded_fonts", "no"]]
        (LIB / f"{self.name}.kicad_mod").write_text(k.dump(doc) + "\n", encoding="utf-8")


def toroid_ft50():
    """FT50 / T50 core (OD 12.7, ID 7.1 mm) lying flat; the winding ends leave on opposite sides. 15 turns of
    0.5 mm wire stay inside r = 6.9 mm, so the holes sit 1.35 mm outside the winding."""
    f = Fp("L_Toroid_FT50_Horizontal", "Toroid FT50 or T50 (12.7 mm) lying flat, winding ends on opposite sides",
           "toroid FT50 T50 inductor")
    f.text("Reference", "REF**", 0, -9.0, "F.SilkS")
    f.text("Value", f.name, 0, 11.0, "F.Fab")
    f.circle(0, 0, 6.5, "F.SilkS", 0.12)
    f.circle(0, 0, 3.45, "F.SilkS", 0.12)
    f.circle(0, 0, 6.35, "F.Fab", 0.1)
    f.circle(0, 0, 9.75, "F.CrtYd", 0.05)
    f.pad("1", -8.255, 0, 1.8, 1.0)
    f.pad("2", 8.255, 0, 1.8, 1.0)
    f.write()


def toroid_t68():
    """T68 core (OD 17.5, ID 9.4 mm) lying flat; the winding ends leave on opposite sides. 34 turns of 0.5 mm wire
    (L1101, 80 m) stay inside r = 9.3 mm, so the holes sit 1.5 mm outside the winding."""
    f = Fp("L_Toroid_T68_Horizontal", "Toroid T68 (17.5 mm) lying flat, winding ends on opposite sides",
           "toroid T68 inductor")
    f.text("Reference", "REF**", 0, -12.5, "F.SilkS")
    f.text("Value", f.name, 0, 14.0, "F.Fab")
    f.circle(0, 0, 8.9, "F.SilkS", 0.12)
    f.circle(0, 0, 4.6, "F.SilkS", 0.12)
    f.circle(0, 0, 8.75, "F.Fab", 0.1)
    f.circle(0, 0, 12.3, "F.CrtYd", 0.05)
    f.pad("1", -10.795, 0, 1.8, 1.0)
    f.pad("2", 10.795, 0, 1.8, 1.0)
    f.write()


def bnc_wurth():
    """WR-BNC 60711002241501, right angle: centre pin hole 1.30, four posts 2.00 on a 6.50 mm square, block
    9.5 x 9.5 mm centred on the pin, bayonet 22.85 mm ahead of the pin (front towards -y)."""
    f = Fp("BNC_Wurth_60711002241501_Horizontal",
           "Wurth WR-BNC 60711002241501, BNC jack, right angle, THT, 50 Ohm, front towards -y, "
           + WE_DS.format("60711002241501"), "BNC coaxial connector Wurth WR-BNC right angle")
    f.text("Reference", "REF**", 0, 6.4, "F.SilkS")
    f.text("Value", f.name, 0, -25.0, "F.Fab")
    f.rect(-4.75, -4.75, 4.75, 4.75, "F.Fab", 0.1)             # block
    f.rect(-4.8, -22.85, 4.8, -4.75, "F.Fab", 0.1)             # tube and bayonet, over the board edge
    f.rect(-4.95, -4.95, 4.95, 4.95, "F.SilkS", 0.12)
    f.rect(-5.3, -23.35, 5.3, 5.25, "F.CrtYd", 0.05)
    f.pad("1", 0, 0, 2.4, 1.3)
    for x, y in ((-3.25, -3.25), (3.25, -3.25), (-3.25, 3.25), (3.25, 3.25)):
        f.pad("2", x, y, 3.0, 2.0)
    f.write()


def encoder_wurth():
    """WS-ENTV encoder with push switch, 11.7 x 13.75 mm (482009514001, 482016514001, 482020514001): holes 1.0 for
    A/C/B 7.5 mm right of the shaft and the switch 7.0 mm left, 2.5 mm pitch; slots 2.6 x 1.8 for the legs, 11.1 mm
    over both. Not the Alps EC11E pattern: the legs sit 0.95 mm further in."""
    f = Fp("RotaryEncoder_Wurth_WS-ENTV-Switch_Vertical_H20mm",
           "Wurth WS-ENTV mechanical incremental encoder with push switch, 11.7 x 13.75 mm, vertical shaft, origin "
           "at the shaft, " + WE_DS.format("482020514001"), "rotary encoder switch Wurth WS-ENTV")
    f.text("Reference", "REF**", 0, -7.6, "F.SilkS")
    f.text("Value", f.name, 0, 7.7, "F.Fab")
    f.rect(-6.5, -5.85, 6.5, 5.85, "F.Fab", 0.1)
    f.circle(0, 0, 5.0, "F.Fab", 0.1)                         # bushing
    f.circle(0, 0, 3.0, "F.Fab", 0.1)                         # shaft
    for y in (-6.0, 6.0):                                     # silk along the long sides, clear of the leg slots
        f.line(-6.0, y, -1.95, y, "F.SilkS", 0.12)
        f.line(1.95, y, 6.0, y, "F.SilkS", 0.12)
    f.line(9.0, 2.5, 9.0, 3.5, "F.SilkS", 0.12)               # pin A
    f.rect(-8.4, -6.45, 8.9, 6.45, "F.CrtYd", 0.05)
    f.pad("A", 7.5, 2.5, 1.8, 1.0, shape="rect")
    f.pad("C", 7.5, 0, 1.8, 1.0)
    f.pad("B", 7.5, -2.5, 1.8, 1.0)
    f.pad("S1", -7.0, 2.5, 1.8, 1.0)
    f.pad("S2", -7.0, -2.5, 1.8, 1.0)
    f.pad("MP", 0, -4.65, (3.4, 2.6), (2.6, 1.8), shape="oval")
    f.pad("MP", 0, 4.65, (3.4, 2.6), (2.6, 1.8), shape="oval")
    f.write()


def terminal_wurth():
    """WR-TBL series 2535 (691253510002), 2 pins at 5.08 mm, holes 1.5; body 10.16 x 11.2 mm, the cable entry
    5.85 mm ahead of the pins (towards -y), the back 5.5 mm behind them."""
    f = Fp("TerminalBlock_Wuerth_691253510002_1x02_P5.08mm_Horizontal",
           "Wurth WR-TBL series 2535 terminal block, 2 pins, pitch 5.08 mm, horizontal cable entry towards -y, rising "
           "cage clamp (M3 screw), drill 1.5 mm, " + WE_DS.format("691253510002"),
           "terminal block Wurth WR-TBL 2535 horizontal")
    f.text("Reference", "REF**", 2.54, 7.0, "F.SilkS")
    f.text("Value", f.name, 2.54, 8.4, "F.Fab")
    f.rect(-2.54, -5.85, 7.62, 5.5, "F.Fab", 0.1)
    f.line(-2.54, -3.3, 7.62, -3.3, "F.Fab", 0.1)             # cable entry openings in front of this line
    for x in (0, 5.08):
        f.circle(x, 0, 1.5, "F.Fab", 0.1)                     # screw heads
    f.rect(-2.65, -5.96, 7.73, 5.61, "F.SilkS", 0.12)
    f.rect(-3.04, -6.35, 8.12, 6.0, "F.CrtYd", 0.05)
    f.pad("1", 0, 0, 3.0, 1.5, shape="rect")
    f.pad("2", 5.08, 0, 3.0, 1.5)
    f.write()


if __name__ == "__main__":
    for make in (toroid_ft50, toroid_t68, bnc_wurth, encoder_wurth, terminal_wurth):
        make()
