"""Footprints that the project library gained after the first draft, drawn from the datasheet dimensions, copies of
three KiCad footprints whose silkscreen ends at the board edge, of three in the gate loops of the PA without their
silkscreen outlines, of the relay K901 with smaller pads and of the spacer under the heat sink with a ground ring
underneath, and the 3D models of the hand-wound toroids.

    python3 footprints.py       # writes the footprints below into hardware/lib/osw.pretty, the toroid models
                                # (toroid3d.py) and the models of parts3d.py into hardware/lib/osw.3dshapes

Every coordinate comes from the manufacturer's land pattern or hole pattern, as noted next to each footprint.
The uuids are derived from the footprint names (the copies keep KiCad's), so running it again changes nothing. The
STEP models of the Würth parts come from Würth Elektronik (hardware/lib/osw.3dshapes/README.md); the offsets below
put their pins into the holes.
"""
import math
import re
from pathlib import Path

import kisch as k
import parts3d
import toroid3d as t3
from draw import det_uuid
from kisch import Q

LIB = Path(__file__).resolve().parents[2] / "lib" / "osw.pretty"
WE_DS = "https://www.we-online.com/components/products/datasheet/{}.pdf"
# Würth STEP models: offset [mm] and rotation [°] that put their pins into the holes of the footprints below
WE3D = {"bnc_wurth": ((0, 0, 0), (0, 0, 180)), "encoder_wurth": ((0, 0, 6.2), (0, 0, 0))}


class Fp:
    def __init__(self, name, descr, tags):
        self.name, self.n = name, 0
        self.items = [["footprint", Q(name), ["version", 20260206], ["generator", Q("pcbnew")],
                       ["generator_version", Q("10.0")], ["layer", Q("F.Cu")], ["descr", Q(descr)], ["tags", Q(tags)]]]
        self.body, self.models = [], []
        self.attr = "through_hole"

    def model(self, name, offset=(0, 0, 0), rotate=(0, 0, 0)):
        """3D model from hardware/lib/osw.3dshapes, offset [mm] and rotation [°] as in the footprint editor."""
        self.models.append(["model", Q(f"{t3.PATH3D}/{name}"), ["offset", ["xyz", *offset]],
                            ["scale", ["xyz", 1, 1, 1]], ["rotate", ["xyz", *rotate]]])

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

    def arc(self, start, mid, end, layer, width):
        self.body.append(["fp_arc", ["start", *start], ["mid", *mid], ["end", *end], self.stroke(width),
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

    def smd(self, num, x, y, w, h, ratio=0.25):
        """Surface-mount pad, rounded rectangle w x h [mm]."""
        self.attr = "smd"
        self.body.append(["pad", Q(num), "smd", "roundrect", ["at", x, y], ["size", w, h],
                          ["layers", Q("F.Cu"), Q("F.Mask"), Q("F.Paste")], ["roundrect_rratio", ratio], self.uid()])

    def write(self):
        doc = self.items[0] + [["attr", self.attr]] + self.body + [["embedded_fonts", "no"]] + self.models
        (LIB / f"{self.name}.kicad_mod").write_text(k.dump(doc) + "\n", encoding="utf-8", newline="\n")


def toroid_vertical(core, cores, default):
    """Toroid standing on its edge, the core in the x-z plane: both winding ends go down to the two pads under the
    core, toroid3d.PITCH apart, and the winding leaves a gap at the bottom between them. The outline is the core
    of cores with the largest size (Micrometals, Fair-Rite datasheets), wound with wire up to 0.8 mm."""
    od = max(t3.CORES[c][0] for c in cores)
    h = max(t3.CORES[c][2] for c in cores)
    bx, by, p = od / 2 + 0.8, h / 2 + 0.8, t3.PITCH[core] / 2
    names = " or ".join(cores)
    f = Fp(f"L_Toroid_{core}_Vertical", f"Toroid {names} ({od:g} mm) standing, both winding ends at the pads under "
           f"the core, pitch {2 * p:g} mm", f"toroid {' '.join(cores)} inductor vertical")
    f.text("Reference", "REF**", 0, -by - 1.4, "F.SilkS")
    f.text("Value", f.name, 0, by + 1.4, "F.Fab")
    f.rect(-bx, -by, bx, by, "F.Fab", 0.1)                     # wound core, seen from above
    f.rect(-od / 2, -h / 2, od / 2, h / 2, "F.Fab", 0.1)        # bare core
    f.rect(-bx - 0.1, -by - 0.1, bx + 0.1, by + 0.1, "F.SilkS", 0.12)
    f.rect(-bx - 0.25, -by - 0.25, bx + 0.25, by + 0.25, "F.CrtYd", 0.05)
    f.pad("1", -p, 0, 1.8, 1.0)
    f.pad("2", p, 0, 1.8, 1.0)
    f.model(t3.model_name(default))
    f.write()


def toroid_horizontal(core, default):
    """Toroid lying flat (the series inductors of the PA networks on v0.3, T106): both winding ends side by side at
    the gap of the winding, straight down from the outer rim into two pads toroid3d.PITCH apart on the +y side, so the
    winding starts and ends at the same place (toroid3d.lying_pad). Outline: the core (Micrometals) and its winding
    of wire up to toroid3d.WIRE; the silkscreen leaves the pads free, the courtyard is a circle around winding and
    pads, about 30 mm across like the lanes of the networks."""
    od, id_, _ = t3.CORES[core]
    rw = od / 2 + 0.05 + t3.WIRE[core]                         # outer edge of the winding
    xp, yp = t3.lying_pad(core)
    pad, drill = 2.0, 1.2
    rc = max(rw + 0.25, math.hypot(xp, yp) + pad / 2 + 0.05)
    f = Fp(f"L_Toroid_{core}_Horizontal", f"Toroid {core} ({od:g} mm) lying flat, both winding ends at the gap of the "
           f"winding, pads {2 * xp:g} mm apart at the outer rim", f"toroid {core} inductor horizontal lying")
    f.text("Reference", "REF**", 0, -rc - 1.0, "F.SilkS")
    f.text("Value", f.name, 0, 0, "F.Fab")
    f.circle(0, 0, od / 2, "F.Fab", 0.1)
    f.circle(0, 0, id_ / 2, "F.Fab", 0.1)
    f.circle(0, 0, rw, "F.Fab", 0.1)
    rs, gap = rw + 0.15, math.degrees(math.atan2(xp, yp) + math.asin((pad / 2 + 0.25) / (rw + 0.15)))
    pt = [(round(rs * math.cos(math.radians(a)), 4), round(rs * math.sin(math.radians(a)), 4))
          for a in (90 + gap, 270, 90 - gap)]
    f.arc(*pt, "F.SilkS", 0.12)                                # around the core, open at the pads
    f.circle(0, 0, rc, "F.CrtYd", 0.05)
    f.pad("1", -xp, yp, pad, drill)
    f.pad("2", xp, yp, pad, drill)
    f.model(t3.model_name(default))
    f.write()


def epc2052():
    """EPC2052, a die of 1.5 x 1.5 mm on nine solder bumps (EPC data sheet, recommended land pattern, top view): copper
    pads of 0.23 mm in three columns 0.5 mm and three rows 0.45 mm apart, the solder mask 0.01 mm inside them as on
    KiCad's EPC footprints; stencil openings 0.30 x 0.25 mm with a corner radius of 0.06 mm (100 µm stencil). Pad 1
    gate at the top left, 2 and 3 source below it (2: the Kelvin source of the symbol), 4-6 drain in the middle
    column, 7-9 source in the right column. Courtyard 0.13 mm around the die. Silkscreen as on KiCad's EPC footprints
    without the left and the bottom side, which crossed the pads of the driver's supply capacitors in the gate loops
    (the die sits turned by 180°, NEXT.md S1): the pin-1 corner, the top and the right side."""
    f = Fp("EPC2052", "EPC2052 eGaN transistor, die 1.5 x 1.5 mm, 9 solder bumps, land pattern of the EPC data sheet, "
           "https://epc-co.com/epc/Portals/0/epc/documents/datasheets/EPC2052_datasheet.pdf", "EPC GaN BGA-9 EPC2052")
    f.attr = "smd"
    a, s = 0.75, 0.87
    f.text("Reference", "REF**", 0, -1.8, "F.SilkS")
    f.text("Value", "EPC2052", 0, 1.8, "F.Fab")
    f.rect(-a, -a, a, a, "F.Fab", 0.1)
    for x0, y0, x1, y1 in ((-0.45, -s, s, -s), (s, -s, s, s)):
        f.line(x0, y0, x1, y1, "F.SilkS", 0.12)
    f.line(-s - 0.25, -s + 0.15, -s + 0.15, -s - 0.25, "F.SilkS", 0.12)      # pin 1 corner
    f.rect(-a - 0.13, -a - 0.13, a + 0.13, a + 0.13, "F.CrtYd", 0.05)
    pads = {"1": (-0.5, -0.45), "2": (-0.5, 0.0), "3": (-0.5, 0.45), "4": (0.0, -0.45), "5": (0.0, 0.0),
            "6": (0.0, 0.45), "7": (0.5, -0.45), "8": (0.5, 0.0), "9": (0.5, 0.45)}
    for num, (x, y) in pads.items():
        f.body.append(["pad", Q(num), "smd", "circle", ["at", x, y], ["size", 0.23, 0.23], ["property", "pad_prop_bga"],
                       ["layers", Q("F.Cu"), Q("F.Mask")], ["solder_mask_margin", -0.01], f.uid()])
        f.body.append(["pad", Q(""), "smd", "roundrect", ["at", x, y], ["size", 0.30, 0.25], ["layers", Q("F.Paste")],
                       ["roundrect_rratio", 0.24], f.uid()])
    f.model(parts3d.EPC2052)
    f.write()


# The back edge of HS801 runs over the 1 µF capacitors C8x2 of the four stages, at these x from its middle (board.py,
# pa_stages): the silkscreen leaves SINK_GAP free on either side of each, off their pads (NEXT.md S1).
SINK_C2_X = (-44.37, -13.87, 16.63, 27.59)
SINK_GAP = 1.05


def heatsink_sk04():
    """Fischer Elektronik SK 04, 37.5 mm long (HS801 on the four EPC2052): the outline of its base, 97 x 37.5 mm, origin
    at its middle, the fins along y. No pads and no courtyard: the flat parts under it (dies, drivers, 0402, 0603)
    would overlap a courtyard. Silkscreen on the back and the two ends only, the back broken at C8x2 (SINK_C2_X); the
    front (+y) lies at the board edge. The base rests parts3d.SINK_Z above the board on the spacers MP801-MP805."""
    w, ln = parts3d.SK04_SIZE[:2]
    f = Fp("Heatsink_Fischer_SK04_37.5mm", "Fischer Elektronik SK 04 heat sink, 97 x 25 mm profile cut to 37.5 mm, on "
           "five WA-SMST spacers of 1 mm, outline only, https://katalog.fischerelektronik.de/web_fischer/en_GB/heatsinks/"
           "A01/Standard%20extruded%20heatsinks/PR/SK04_/index.xhtml", "heatsink Fischer SK04")
    f.attr = "through_hole exclude_from_pos_files allow_missing_courtyard"
    f.text("Reference", "REF**", -w / 2 + 6, -ln / 2 - 1.4, "F.SilkS")
    f.text("Value", f.name, 0, 0, "F.Fab")
    f.rect(-w / 2, -ln / 2, w / 2, ln / 2, "F.Fab", 0.1)
    g = 0.1
    xs = [-w / 2 - g] + [round(c + d, 4) for c in sorted(SINK_C2_X) for d in (-SINK_GAP, SINK_GAP)] + [w / 2 + g]
    back = [(xs[i], -ln / 2 - g, xs[i + 1], -ln / 2 - g) for i in range(0, len(xs), 2)]
    for x0, y0, x1, y1 in ((-w / 2 - g, ln / 2 - 2, -w / 2 - g, -ln / 2 - g), *back,
                           (w / 2 + g, -ln / 2 - g, w / 2 + g, ln / 2 - 2)):
        f.line(x0, y0, x1, y1, "F.SilkS", 0.12)
    f.model(parts3d.SK04)
    f.write()


SMST = "Mounting_Wuerth_WA-SMST-3.3mm_H1mm_9774010960"
SMST_GND = "Mounting_Wuerth_WA-SMST-3.3mm_H1mm_GND"


def spacer_smst_gnd():
    """KiCad's Mounting_Wuerth:Mounting_Wuerth_WA-SMST-3.3mm_H1mm_9774010960 (Würth WA-SMST 9774010960, 1.0 mm high,
    3.3 mm through hole: MP801-MP805 under the heat sink) with a copy of its pad ring on the bottom side, B.Cu and
    B.Mask, 4.4 to 7.4 mm across: the washer of the M3 screw from below lies on it and puts the heat sink at ground.
    Everything else is KiCad's."""
    doc = k.parse((k.FPDIR / "Mounting_Wuerth.pretty" / f"{SMST}.kicad_mod").read_text(encoding="utf-8"))
    out = [doc[0], Q(SMST_GND)]
    for e in doc[2:]:
        if isinstance(e, list) and e[0] == "descr":
            e = ["descr", Q(f"{e[1]} (with the pad ring on the bottom as well, for the washer of the screw from below, "
                            "OpenShortWave)")]
        elif isinstance(e, list) and e[0] == "property" and e[1] == "Value":
            e = [e[0], e[1], Q(SMST_GND)] + e[3:]
        elif isinstance(e, list) and e[0] == "model":
            e = ["model", Q(e[1].replace(KICAD3D, REPO3D))] + e[2:]
        elif isinstance(e, list) and e[0] == "pad" and e[2] == "smd" and e[3] == "custom" and \
                k.first(e, "layers")[1:] == ["F.Cu", "F.Mask"]:
            out.append(e)
            e = [["layers", Q("B.Cu"), Q("B.Mask")] if isinstance(x, list) and x[0] == "layers" else
                 ["uuid", Q(det_uuid(f"osw-fp:{SMST_GND}:bottom"))] if isinstance(x, list) and x[0] == "uuid" else x
                 for x in e]
        out.append(e)
    (LIB / f"{SMST_GND}.kicad_mod").write_text(k.dump(out) + "\n", encoding="utf-8", newline="\n")


def coupler_vertical():
    """FT37 standing (Bruene coupler T901): the line through the core is the 1-turn primary, a bow of insulated wire
    from pad 1 in front of the core through the hole to pad 2 behind it; the secondary (3-4) ends at the pads under
    the core like a toroid winding."""
    od, _, h = t3.CORES["FT37"]
    bx, by, py, p = od / 2 + 0.5, h / 2 + 0.5, t3.PRIMARY_Y, t3.PITCH["FT37"] / 2
    f = Fp("T_Toroid_FT37_Coupler_Vertical", "Toroid FT37 standing: line through the core as the 1-turn primary "
           "(pads 1-2, in front of and behind the core), secondary winding (pads 3-4, under the core)",
           "toroid FT37 transformer coupler vertical")
    f.text("Reference", "REF**", 0, -py - 2.3, "F.SilkS")
    f.text("Value", f.name, 0, py + 2.3, "F.Fab")
    f.rect(-bx, -by, bx, by, "F.Fab", 0.1)
    f.line(0, -py, 0, py, "F.Fab", 0.1)                        # the primary
    f.rect(-bx - 0.1, -by - 0.1, bx + 0.1, by + 0.1, "F.SilkS", 0.12)
    f.line(-p, by + 0.4, -p, by + 1.0, "F.SilkS", 0.12)        # pad 3: start of the secondary
    f.rect(-bx - 0.25, -py - 1.15, bx + 0.25, py + 1.15, "F.CrtYd", 0.05)
    f.pad("1", 0, -py, 1.8, 1.0)
    f.pad("2", 0, py, 1.8, 1.0)
    f.pad("3", -p, 0, 1.8, 1.0)
    f.pad("4", p, 0, 1.8, 1.0)
    f.model(t3.model_name("FT37-43 1:10"))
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
    f.model("BNC_Wurth_60711002241501_Horizontal.step", offset=WE3D["bnc_wurth"][0], rotate=WE3D["bnc_wurth"][1])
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
    f.model("RotaryEncoder_Wurth_WS-ENTV-Switch_Vertical_H20mm.step", offset=WE3D["encoder_wurth"][0], rotate=WE3D["encoder_wurth"][1])
    f.write()


def terminal_wurth(order):
    """WR-TBL terminal with the cable entry parallel to the board, after its Würth datasheet (parts3d.TBL): series
    2141 (691214110002, J102 and J1006). Pins along +x from pin 1, the cable entry ahead of them (towards -y); holes
    from the recommended hole pattern, pads 2.4 mm at 3.50 mm pitch and 2.0 mm at 2.54 mm. Model from parts3d.py."""
    series, pins, pitch, length, front, back, h, _, drill, head, _ = parts3d.TBL[order]
    name = parts3d.tbl_name(order)
    f = Fp(name, f"Wurth WR-TBL series {series} terminal block, {pins} pins, pitch {pitch:.2f} mm, horizontal cable "
           f"entry towards -y, rising cage clamp, {h:g} mm high, drill {drill:g} mm, " + WE_DS.format(order),
           f"terminal block Wurth WR-TBL {series} horizontal")
    x0 = ((pins - 1) * pitch - length) / 2
    x1 = x0 + length
    xm, pad = (x0 + x1) / 2, 2.4 if pitch > 3 else 2.0
    f.text("Reference", "REF**", xm, back + 1.4, "F.SilkS")
    f.text("Value", f.name, xm, back + 2.8, "F.Fab")
    f.rect(x0, -front, x1, back, "F.Fab", 0.1)
    f.line(x0, -front + 1.0, x1, -front + 1.0, "F.Fab", 0.1)   # cable entry openings in front of this line
    for i in range(pins):
        f.circle(i * pitch, (back - front) / 2, head / 2, "F.Fab", 0.1)     # screw heads
    f.rect(x0 - 0.11, -front - 0.11, x1 + 0.11, back + 0.11, "F.SilkS", 0.12)
    f.rect(x0 - 0.5, -front - 0.5, x1 + 0.5, back + 0.5, "F.CrtYd", 0.05)
    f.pad("1", 0, 0, pad, drill, shape="rect")
    for i in range(1, pins):
        f.pad(str(i + 1), i * pitch, 0, pad, drill)
    f.model(name + ".wrl")
    f.write()


def socket_esw():
    """Samtec ESW-114-23 elevated socket strip, 1 x 14, 2.54 mm (catalog F-226 and print ESW-1XX-XX-X-X-XX-XX-MKT
    rev. BL: body 2.41 x 36.07 mm, 13.59 mm high, tails 0.41 x 0.79 mm, 4.83 mm long; recommended PCB layout rev. B:
    holes 1.04 mm). Pin 1 at the origin and the row towards +y like the KiCad pin sockets; pads 1.7 mm as there."""
    w, ln = parts3d.ESW_SIZE
    over = (ln - 14 * 2.54) / 2 + 1.27
    y0, y1 = -over, 13 * 2.54 + over
    f = Fp("Samtec_ESW-114-23-x-S_1x14_P2.54mm_Vertical",
           "Samtec ESW elevated socket strip, 1x14, pitch 2.54 mm, body 13.59 mm high (lead style -23), THT, "
           "https://suddendocs.samtec.com/catalog_english/esw_th.pdf", "connector socket strip elevated Samtec ESW 1x14")
    f.text("Reference", "REF**", 0, y0 - 1.3, "F.SilkS")
    f.text("Value", f.name, 0, y1 + 1.3, "F.Fab")
    c = 0.6                                                   # pin 1 corner of the body
    for xa, ya, xb, yb in ((-w / 2, y0 + c, -w / 2 + c, y0), (-w / 2 + c, y0, w / 2, y0), (w / 2, y0, w / 2, y1),
                           (w / 2, y1, -w / 2, y1), (-w / 2, y1, -w / 2, y0 + c)):
        f.line(xa, ya, xb, yb, "F.Fab", 0.1)
    f.rect(-w / 2 - 0.11, y0 - 0.11, w / 2 + 0.11, y1 + 0.11, "F.SilkS", 0.12)
    f.line(-w / 2 - 0.4, y0 - 0.4, -w / 2 - 0.4, y0 + 1.0, "F.SilkS", 0.12)     # pin 1
    f.rect(-w / 2 - 0.5, y0 - 0.5, w / 2 + 0.5, y1 + 0.5, "F.CrtYd", 0.05)
    f.pad("1", 0, 0, 1.7, 1.04, shape="rect")
    for i in range(1, 14):
        f.pad(str(i + 1), 0, i * 2.54, 1.7, 1.04)
    f.model(parts3d.ESW)
    f.write()


def tcxo_2016():
    """IQD IQXT-602, TCXO 2.0 x 1.6 mm (datasheet model revision 4, recommended land pattern): pads 0.63 x 0.83 mm,
    1.20 mm apart across and 0.40 mm apart along, so their centres sit at +-0.915 / +-0.615 mm. Package
    2.05 x 1.65 mm. Pads 1 NC, 2 GND, 3 output, 4 +Vs, pad 1 bottom left (top view). The Epson TG2016SMN has the
    same pins and the same gaps between its terminals (1.2 and 0.4 mm) and sits on these pads as well. Silk and
    courtyard like the KiCad oscillator footprints (silk 0.2 mm clear of the pads, an L at pin 1)."""
    f = Fp("Oscillator_SMD_IQD_IQXT-602-4Pin_2.0x1.6mm",
           "IQD IQXT-602 TCXO, clipped sine, 2.0x1.6mm package, SMD, land pattern from the IQD datasheet; the Epson "
           "TG2016SMN fits as well, https://portal.iqdfrequencyproducts.com/products/details/iqxt-602.pdf",
           "TCXO oscillator IQD IQXT-602 Epson TG2016SMN 2016")
    f.text("Reference", "REF**", 0, -2.3, "F.SilkS")
    f.text("Value", f.name, 0, 2.3, "F.Fab")
    a, b, c = 1.025, 0.825, 0.41                                 # package half sizes, pin 1 chamfer
    for xa, ya, xb, yb in ((-a, -b, a, -b), (a, -b, a, b), (a, b, -a + c, b), (-a + c, b, -a, b - c), (-a, b - c, -a, -b)):
        f.line(xa, ya, xb, yb, "F.Fab", 0.1)
    f.line(-1.49, -1.29, -1.49, 1.29, "F.SilkS", 0.12)          # L at the pin 1 corner
    f.line(-1.49, 1.29, 1.49, 1.29, "F.SilkS", 0.12)
    f.rect(-1.65, -1.45, 1.65, 1.45, "F.CrtYd", 0.05)
    for num, x, y in (("1", -0.915, 0.615), ("2", 0.915, 0.615), ("3", 0.915, -0.615), ("4", -0.915, -0.615)):
        f.smd(num, x, y, 0.63, 0.83)
    f.model(parts3d.OSC2016)
    f.write()


# KiCad footprints of parts that reach over the board edge, copied with their silkscreen cut back (15 December
# 2026): the 3.5 mm jacks outline their whole body, over the notch their own Edge.Cuts cut into the front edge and
# beyond the edge, and the DC jack J101 outlines its front beyond the rear edge. A board house clips silkscreen off
# the board anyway, and the DRC warns about it; the copies end every line EDGE_GAP (line edge) inside the edge, and
# the body over the edge stays on F.Fab, as in bnc_wurth(). Everything else is KiCad's footprint, with the 3D model
# board.py gives it. (library, name, local y of the board edge, notch: half width and local y of its top, or None,
# own model of lib/osw.3dshapes with its offset, or None for the copy in lib/kicad-3dmodels)
EDGE_GAP = 0.25
EDGE_PARTS = (
    ("Connector_Audio", "Jack_3.5mm_CUI_SJ1-3524N_Horizontal", 4.5, (2.2, 3.1), None),
    ("Connector_Audio", "Jack_3.5mm_CUI_SJ1-3523N_Horizontal", 4.5, (2.2, 3.1), None),
    ("Connector_BarrelJack", "BarrelJack_Wuerth_6941xx301002", 13.5, None,
     ("BarrelJack_Wuerth_6941xx301002.step", (0, -9.9, 5.35))),       # J101 at the rear edge, turned by 180°
)
KICAD3D, REPO3D = "${KICAD10_3DMODEL_DIR}/", "${KIPRJMOD}/../lib/kicad-3dmodels/"   # as in board.py


def edge_part(lib, name, edge_y, notch, own3d):
    """Copy of the KiCad footprint lib:name whose silkscreen lines end EDGE_GAP inside the board edge (at local
    y = edge_y) and outside the notch (|x| < notch[0], y > notch[1]). The lines of these footprints are axis-parallel."""
    doc = k.parse((k.FPDIR / f"{lib}.pretty" / f"{name}.kicad_mod").read_text(encoding="utf-8"))
    out, n = [], 0
    for e in doc:
        if isinstance(e, list) and e[0] == "descr":
            e = ["descr", Q(f"{e[1]} (silkscreen cut back {EDGE_GAP} mm inside the board edge, OpenShortWave)")]
        elif isinstance(e, list) and e[0] == "attr":
            e = [x for x in e if x != "exclude_from_bom"]              # a bought part, in the BOM (board.py)
        elif isinstance(e, list) and e[0] == "model":
            if own3d:
                e = ["model", Q(f"{t3.PATH3D}/{own3d[0]}"), ["offset", ["xyz", *own3d[1]]], ["scale", ["xyz", 1, 1, 1]],
                     ["rotate", ["xyz", 0, 0, 0]]]
            else:
                e = ["model", Q(e[1].replace(KICAD3D, REPO3D))] + e[2:]
        elif isinstance(e, list) and e[0] == "fp_line" and k.first(e, "layer")[1] == "F.SilkS":
            g = EDGE_GAP + float(k.first(k.first(e, "stroke"), "width")[1]) / 2
            (x0, y0), (x1, y1) = (tuple(map(float, k.first(e, key)[1:3])) for key in ("start", "end"))
            if x0 != x1 and y0 != y1:
                raise SystemExit(f"{name}: slanted silkscreen line, cut it by hand")
            if y0 == y1:                                               # across: gone beyond the edge, split at the notch
                keep = [(min(x0, x1), max(x0, x1))] if y0 <= edge_y - g else []
                if keep and notch and y0 > notch[1] - g:
                    a, b = keep[0]
                    keep = [(a, min(b, -notch[0] - g)), (max(a, notch[0] + g), b)]
                pieces = [((p, y0), (q, y0)) if x0 < x1 else ((q, y0), (p, y0)) for p, q in keep if q - p >= 0.2]
            else:                                                      # along: cut at the edge or at the notch
                top = edge_y - g
                if notch and abs(x0) < notch[0] + g:
                    top = min(top, notch[1] - g)
                a, b = min(y0, y1), round(min(max(y0, y1), top), 4)
                pieces = [((x0, a), (x0, b)) if y0 < y1 else ((x0, b), (x0, a))] if b - a >= 0.2 else []
            for i, (p, q) in enumerate(pieces):                        # the start and end in their old direction
                piece = [["start", *p] if isinstance(x, list) and x[0] == "start" else
                         ["end", *q] if isinstance(x, list) and x[0] == "end" else x for x in e]
                if i:
                    n += 1
                    piece = [["uuid", Q(det_uuid(f"osw-fp:{name}:cut:{n}"))] if isinstance(x, list) and x[0] == "uuid"
                             else x for x in piece]
                out.append(piece)
            continue
        out.append(e)
    (LIB / f"{name}.kicad_mod").write_text(k.dump(out) + "\n", encoding="utf-8", newline="\n")


# KiCad footprints of the gate loops, copied without their silkscreen outlines (24 December 2026, NEXT.md S1): the
# driver, its supply capacitors and its gate resistors sit 0.15-0.2 mm apart (board.py, pa_stages), closer than their
# outlines allow, which crossed the pads of their neighbours and each other. The LMG1020 keeps a pin-1 mark, smaller
# than KiCad's and beside its ball A1 instead of above it, where the capacitor C8x1 leaves room. Everything else is
# KiCad's footprint, with the 3D model board.py gives it. (library, name, the corners of the pin-1 mark or None, own
# model of lib/osw.3dshapes or None for the copy in lib/kicad-3dmodels)
NO_OUTLINE = "_NoOutline"
GATE_LOOP_PARTS = (
    ("Package_BGA", "Texas_DSBGA-6_0.855x1.255mm_Layout2x3_P0.4mm_LevelC", ((-0.55, -0.6), (-0.85, -0.6), (-0.55, -0.3)),
     parts3d.LMG1020),
    ("Capacitor_SMD", "C_0402_1005Metric", None, None),
    ("Resistor_SMD", "R_0603_1608Metric", None, None),
)


def no_outline(lib, name, pin1, own3d):
    """Copy of the KiCad footprint lib:name, named name + NO_OUTLINE, without its silkscreen lines and polygons; pin1
    gives the corners of a filled triangle that takes the place of the polygon."""
    doc = k.parse((k.FPDIR / f"{lib}.pretty" / f"{name}.kicad_mod").read_text(encoding="utf-8"))
    new = name + NO_OUTLINE
    out = [doc[0], Q(new)]
    for e in doc[2:]:
        if isinstance(e, list) and e[0] == "descr":
            e = ["descr", Q(f"{e[1]} (without the silkscreen outline, for the gate loops of the PA, OpenShortWave)")]
        elif isinstance(e, list) and e[0] == "property" and e[1] == "Value":
            e = [e[0], e[1], Q(new)] + e[3:]
        elif isinstance(e, list) and e[0] == "model":
            e = ["model", Q(f"{t3.PATH3D}/{own3d}" if own3d else e[1].replace(KICAD3D, REPO3D))] + e[2:]
        elif isinstance(e, list) and e[0] in ("fp_line", "fp_arc", "fp_poly", "fp_rect", "fp_circle") and \
                k.first(e, "layer")[1] == "F.SilkS":
            if not (pin1 and e[0] == "fp_poly"):
                continue
            e = [["pts", *(["xy", x, y] for x, y in pin1)] if isinstance(x, list) and x[0] == "pts" else x for x in e]
        out.append(e)
    (LIB / f"{new}.kicad_mod").write_text(k.dump(out) + "\n", encoding="utf-8", newline="\n")


G6K_Y = "Relay_DPDT_Omron_G6K-2P-Y_Pad1.6mm"


def relay_g6k_y():
    """K901: copy of KiCad's Relay_THT:Relay_DPDT_Omron_G6K-2P-Y with its six contact pads 1.6 mm instead of 1.7 mm.
    The -Y has its contacts at a 2.2 mm pitch: 1.6 mm pads leave the 0.6 mm of the net class RF_PWR between them
    (IPC-2221 B2, 31-150 V), 1.7 mm only 0.5 mm. Omron gives the holes alone (eight, 0.85 mm; datasheet G6K, PCB
    mounting holes of the -Y), so the annular ring is 0.375 mm. Coil pads, holes, lines and uuids are KiCad's."""
    doc = k.parse((k.FPDIR / "Relay_THT.pretty" / "Relay_DPDT_Omron_G6K-2P-Y.kicad_mod").read_text(encoding="utf-8"))
    out = [doc[0], Q(G6K_Y)]
    for e in doc[2:]:
        if isinstance(e, list) and e[0] == "descr":
            e = ["descr", Q(f"{e[1]} (contact pads 1.6 mm: 0.6 mm between them, OpenShortWave)")]
        elif isinstance(e, list) and e[0] == "property" and e[1] == "Value":
            e = [e[0], e[1], Q(G6K_Y)] + e[3:]
        elif isinstance(e, list) and e[0] == "model":
            e = ["model", Q(e[1].replace(KICAD3D, REPO3D))] + e[2:]
        elif isinstance(e, list) and e[0] == "pad" and e[1] not in ("A1", "A2"):
            assert k.first(e, "size")[1:] == ["1.7", "1.7"], e[1]
            e = [["size", 1.6, 1.6] if isinstance(x, list) and x[0] == "size" else x for x in e]
        out.append(e)
    (LIB / f"{G6K_Y}.kicad_mod").write_text(k.dump(out) + "\n", encoding="utf-8", newline="\n")


# footprints and models replaced: the lying toroids by the standing ones, the tall WR-TBL 2535 terminals (the 2-pin
# one 18 mm) by the 8.5 mm ones of series 2141 and 2109 (11 December 2026), the 11 mm standoffs by the 17 mm ones;
# the RCA jack and the 4-pin terminal of the accessory port went on 14 December 2026 (box header J903); the 1812
# polyfuse on 21 December 2026 (v0.3: 2920); the standing T37 and T50 of v0.2 on 22 December 2026 (v0.3: T68, T106)
RETIRED = ("L_Toroid_T37_Horizontal", "L_Toroid_FT50_Horizontal", "L_Toroid_T68_Horizontal", "T_Toroid_FT37_Coupler",
           "L_Toroid_T37_Vertical", "L_Toroid_T50_Vertical",
           "TerminalBlock_Wuerth_691253510002_1x02_P5.08mm_Horizontal",
           "TerminalBlock_Wuerth_691253510004_1x04_P5.08mm_Horizontal", "RCA_SameSky_RCJ-01x_Horizontal",
           "TerminalBlock_Wuerth_691210910004_1x04_P2.54mm_Horizontal")
RETIRED3D = ("Fuse_1812_4532Metric.wrl", "TerminalBlock_Wuerth_691253510002_1x02_P5.08mm_Horizontal.step",
             "TerminalBlock_Wuerth_691253510004_1x04_P5.08mm_Horizontal.wrl", "Standoff_M3_Hex5.5_L11mm.wrl",
             "RCA_SameSky_RCJ-01x_Horizontal.wrl", "TerminalBlock_Wuerth_691210910004_1x04_P2.54mm_Horizontal.wrl")
TOROIDS = ("osw:L_Toroid_T68_Vertical", "osw:L_Toroid_T106_Horizontal", "osw:T_Toroid_FT37_Coupler_Vertical")


def main():
    toroid_vertical("T68", ("T68",), "3µ T68-2 23t")
    toroid_horizontal("T106", "0.19µ T106-6 4t")
    coupler_vertical()
    for make in (bnc_wurth, encoder_wurth, tcxo_2016, socket_esw, epc2052, heatsink_sk04, spacer_smst_gnd):
        make()
    for order in parts3d.TBL:
        terminal_wurth(order)
    for part in EDGE_PARTS:
        edge_part(*part)
    for part in GATE_LOOP_PARTS:
        no_outline(*part)
    relay_g6k_y()
    for name in RETIRED:
        (LIB / f"{name}.kicad_mod").unlink(missing_ok=True)
    for name in RETIRED3D:
        (t3.DIR3D / name).unlink(missing_ok=True)
    k.EXTRA_LIBS["osw"] = LIB.parent / "osw.kicad_sym"
    from design import SHEETS
    windings = sorted({p.value for s in SHEETS for p in s.parts() if p.fp in TOROIDS})
    for old in t3.DIR3D.glob("*.wrl"):                  # earlier toroid models (the Würth models are STEP)
        if re.fullmatch(r"F?T\d+-\d+_(coupler_)?\d+t\.wrl", old.name):
            old.unlink()
    print("toroid models:", ", ".join(t3.write(v) for v in windings))
    print("part models:", ", ".join(parts3d.write()))


if __name__ == "__main__":
    main()
