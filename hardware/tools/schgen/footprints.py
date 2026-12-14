"""Footprints that the project library gained after the first draft, drawn from the datasheet dimensions, and
the 3D models of the hand-wound toroids.

    python3 footprints.py       # writes the footprints below into hardware/lib/osw.pretty, the toroid models
                                # (toroid3d.py) and the models of parts3d.py into hardware/lib/osw.3dshapes

Every coordinate comes from the manufacturer's land pattern or hole pattern, as noted next to each footprint.
The uuids are derived from the footprint names, so running it again changes nothing. The STEP models of the
Würth parts come from Würth Elektronik (hardware/lib/osw.3dshapes/README.md); the offsets below put their pins
into the holes.
"""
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
    2141 (691214110002, J102 and J1006) and, as the 2141 has no 4-pin part, series 2109 (691210910004, the former
    accessory terminal; not used on v0.2 since 14 December 2026). Pins along +x from pin 1, the cable entry ahead of
    them (towards -y); holes from the recommended hole pattern, pads 2.4 mm at 3.50 mm pitch and 2.0 mm at 2.54 mm.
    Model from parts3d.py."""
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


def rca_jack():
    """Same Sky RCJ-01x (RCJ-011 black), RCA jack, right angle (datasheet rcj-01, recommended PCB layout, top view):
    two shell legs (holes 2.6) 10.0 mm apart, between them a 1.7 mm hole, and 4.5 mm towards the socket a 2.6 mm
    hole for the centre contact. Pads 1 = centre contact (both middle holes), 2 = shell. Body 11.0 wide, 6.5 deep,
    12.0 high, its front 5.25 mm ahead of the leg row; the socket (8.3 mm, axis 6.6 mm above the board) reaches
    8.0 mm further, over the board edge (front towards -y). Not used on v0.2 since 14 December 2026 (the keying
    output went)."""
    f = Fp("RCA_SameSky_RCJ-01x_Horizontal",
           "Same Sky RCJ-01x RCA (Cinch) jack, right angle, THT, front towards -y, socket over the board edge, "
           "https://www.sameskydevices.com/product/resource/rcj-01.pdf", "RCA Cinch phono jack right angle Same Sky RCJ-01")
    f.text("Reference", "REF**", 0, 3.4, "F.SilkS")
    f.text("Value", f.name, 0, -14.6, "F.Fab")
    f.rect(-5.5, -5.25, 5.5, 1.25, "F.Fab", 0.1)                # body
    f.rect(-4.15, -13.25, 4.15, -5.25, "F.Fab", 0.1)            # socket, over the board edge
    for x0, x1 in ((-5.65, -2.1), (2.1, 5.65)):                 # silk around the body, clear of the pads
        f.line(x0, -5.4, x1, -5.4, "F.SilkS", 0.12)
    for x in (-5.65, 5.65):
        f.line(x, -5.4, x, -2.2, "F.SilkS", 0.12)
    f.line(-3.0, 1.4, 3.0, 1.4, "F.SilkS", 0.12)
    crt = [(-6.95, 2.05), (6.95, 2.05), (6.95, -6.45), (4.4, -6.45), (4.4, -13.5), (-4.4, -13.5), (-4.4, -6.45),
           (-6.95, -6.45)]
    for (xa, ya), (xb, yb) in zip(crt, crt[1:] + crt[:1]):
        f.line(xa, ya, xb, yb, "F.CrtYd", 0.05)
    f.pad("1", 0, -4.5, 3.6, 2.6, shape="rect")
    f.pad("1", 0, 0, 2.6, 1.7)
    f.pad("2", -5.0, 0, 3.6, 2.6)
    f.pad("2", 5.0, 0, 3.6, 2.6)
    f.model(parts3d.RCA)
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


# footprints and models replaced: the lying toroids by the standing ones, the tall WR-TBL 2535 terminals (the 2-pin
# one 18 mm) by the 8.5 mm ones of series 2141 and 2109 (11 December 2026), the 11 mm standoffs by the 17 mm ones
RETIRED = ("L_Toroid_T37_Horizontal", "L_Toroid_FT50_Horizontal", "L_Toroid_T68_Horizontal", "T_Toroid_FT37_Coupler",
           "TerminalBlock_Wuerth_691253510002_1x02_P5.08mm_Horizontal",
           "TerminalBlock_Wuerth_691253510004_1x04_P5.08mm_Horizontal")
RETIRED3D = ("TerminalBlock_Wuerth_691253510002_1x02_P5.08mm_Horizontal.step",
             "TerminalBlock_Wuerth_691253510004_1x04_P5.08mm_Horizontal.wrl", "Standoff_M3_Hex5.5_L11mm.wrl")
TOROIDS = ("osw:L_Toroid_T37_Vertical", "osw:L_Toroid_T50_Vertical", "osw:L_Toroid_T68_Vertical",
           "osw:T_Toroid_FT37_Coupler_Vertical")


def main():
    toroid_vertical("T37", ("T37",), "0.67µ T37-6 15t")
    toroid_vertical("T50", ("T50", "FT50"), "2.6µ T50-2 23t")
    toroid_vertical("T68", ("T68",), "0.89µ T68-6 14t")
    coupler_vertical()
    for make in (bnc_wurth, encoder_wurth, rca_jack, tcxo_2016, socket_esw):
        make()
    for order in parts3d.TBL:
        terminal_wurth(order)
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
