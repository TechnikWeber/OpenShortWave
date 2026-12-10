"""Simple 3D models of the parts that have no model in the KiCad library or from the maker (VRML 2.0, like
toroid3d.py).

    python3 footprints.py       # writes them together with the footprints and the toroid models

- Fuse_1812_4532Metric.wrl: the polyfuse F101, body 4.5 x 3.2 x 1.0 mm with tinned ends.
- Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm.wrl: the TCXO X301 (the option X302 on v0.1), ceramic base
  3.2 x 2.5 mm with a metal lid, 1.0 mm high.
- Oscillator_SMD_IQD_IQXT-602-4Pin_2.0x1.6mm.wrl: the 2.0 x 1.6 mm TCXO X301 of v0.1 (not used on v0.2), ceramic
  base 2.05 x 1.65 mm with a metal lid, 0.75 mm high.
- TerminalBlock_Wuerth_691253510004_1x04_P5.08mm_Horizontal.wrl: the 4-pin WR-TBL J903, green body 20.32 x 11.35 mm,
  10.5 mm high, with the screw heads on top and the cable entries in front.
- RCA_SameSky_RCJ-01x_Horizontal.wrl: the RCA jack J902, black body 11 x 6.5 x 12 mm, tinned socket 8.3 mm.

Typical sizes of the packages, not of one part number. board.py gives the first two footprints their models; the
others are named in their footprints (footprints.py).
"""
import toroid3d as t3

FUSE = "Fuse_1812_4532Metric.wrl"
OSC = "Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm.wrl"
OSC2016 = "Oscillator_SMD_IQD_IQXT-602-4Pin_2.0x1.6mm.wrl"
TBL4 = "TerminalBlock_Wuerth_691253510004_1x04_P5.08mm_Horizontal.wrl"
RCA = "RCA_SameSky_RCJ-01x_Horizontal.wrl"
TIN = (0.80, 0.80, 0.78)
FUSE_BODY = (0.36, 0.42, 0.30)          # olive, like most polyfuses
CERAMIC = (0.86, 0.84, 0.78)
LID = (0.74, 0.74, 0.76)
TBL_GREEN = (0.16, 0.50, 0.28)
DARK = (0.10, 0.10, 0.10)
METAL = (0.78, 0.78, 0.80)


def box(x0, x1, y0, y1, z0, z1):
    """Cuboid [mm]: vertices and outward quads."""
    v = [(x, y, z) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]
    faces = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    return v, faces


def fuse():
    ln, w, h, cap = 4.5, 3.2, 1.0, 0.5
    body = box(-ln / 2 + cap, ln / 2 - cap, -w / 2, w / 2, 0.0, h)
    ends = t3.merge([box(-ln / 2, -ln / 2 + cap, -w / 2 - 0.02, w / 2 + 0.02, 0.0, h + 0.02),
                     box(ln / 2 - cap, ln / 2, -w / 2 - 0.02, w / 2 + 0.02, 0.0, h + 0.02)])
    return ["#VRML V2.0 utf8\n", "# polyfuse 1812 (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*body, FUSE_BODY, spec=0.1, shine=0.2), t3.shape(*ends, TIN, spec=0.5, shine=0.5)]


def oscillator():
    ln, w, base, h, rim = 3.2, 2.5, 0.35, 1.0, 0.15
    pads = t3.merge([box(sx * 1.05 - 0.45, sx * 1.05 + 0.45, sy * 0.825 - 0.35, sy * 0.825 + 0.35, 0.0, 0.03)
                     for sx in (-1, 1) for sy in (-1, 1)])
    return ["#VRML V2.0 utf8\n", "# TCXO 3.2 x 2.5 mm (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*box(-ln / 2, ln / 2, -w / 2, w / 2, 0.03, base), CERAMIC, spec=0.1, shine=0.2),
            t3.shape(*box(-ln / 2 + rim, ln / 2 - rim, -w / 2 + rim, w / 2 - rim, base, h), LID, spec=0.6, shine=0.6),
            t3.shape(*pads, TIN, spec=0.5, shine=0.5)]


def oscillator2016():
    """IQD IQXT-602: terminals 0.43 x 0.63 mm in the corners, 1.20 and 0.40 mm apart."""
    ln, w, base, h, rim = 2.05, 1.65, 0.3, 0.75, 0.12
    pads = t3.merge([box(sx * 0.815 - 0.215, sx * 0.815 + 0.215, sy * 0.515 - 0.315, sy * 0.515 + 0.315, 0.0, 0.03)
                     for sx in (-1, 1) for sy in (-1, 1)])
    return ["#VRML V2.0 utf8\n", "# TCXO 2.0 x 1.6 mm (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*box(-ln / 2, ln / 2, -w / 2, w / 2, 0.03, base), CERAMIC, spec=0.1, shine=0.2),
            t3.shape(*box(-ln / 2 + rim, ln / 2 - rim, -w / 2 + rim, w / 2 - rim, base, h), LID, spec=0.6, shine=0.6),
            t3.shape(*pads, TIN, spec=0.5, shine=0.5)]


def terminal4():
    """Pins along x at 0, 5.08, 10.16, 15.24 (footprint origin at pin 1). VRML y points up the footprint, so the
    cable entry (footprint -y) lies at +y here."""
    x0, x1, h = -2.54, 17.78, 10.5
    v, f = t3.revolve([(0.0, 0.0), (1.5, 0.0), (1.5, 0.3), (0.0, 0.3)], 0.0, 24)   # disc, axis along y
    # screw heads on top of the body: the disc turned upright (axis vertical), 0.3 mm proud of the top face
    heads = [([(x + i * 5.08, z + 1.0, h + 0.3 - y) for x, y, z in v], f) for i in range(4)]
    entries = t3.merge([box(i * 5.08 - 1.6, i * 5.08 + 1.6, 5.35, 5.87, 2.0, 5.5) for i in range(4)])
    pins = t3.merge([box(i * 5.08 - 0.5, i * 5.08 + 0.5, -0.5, 0.5, -3.5, 0.0) for i in range(4)])
    return ["#VRML V2.0 utf8\n", "# WR-TBL 2535, 4 pins (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*box(x0, x1, -5.5, 5.85, 0.0, h), TBL_GREEN, spec=0.1, shine=0.2),
            t3.shape(*t3.merge(heads), METAL, spec=0.6, shine=0.5),
            t3.shape(*entries, DARK, spec=0.1, shine=0.1), t3.shape(*pins, TIN, spec=0.5, shine=0.5)]


def rca():
    """Footprint origin at the leg row. VRML y points up the footprint: the body spans y -1.25..5.25, the socket
    (footprint -y, over the board edge) reaches y = 13.25, its axis 6.6 mm above the board."""
    body = box(-5.5, 5.5, -1.25, 5.25, 0.0, 12.0)
    zc = 6.6
    # revolve() turns a profile (radius, y) about the y axis through z = zc
    shell = t3.revolve([(3.1, 5.25), (4.15, 5.25), (4.15, 13.25), (3.1, 13.25)], zc)
    insert = t3.revolve([(1.0, 5.25), (3.1, 5.25), (3.1, 13.0), (1.0, 13.0)], zc)
    pin = t3.revolve([(0.0, 5.25), (1.0, 5.25), (1.0, 12.5), (0.0, 12.5)], zc, 24)
    legs = t3.merge([box(x - 0.2, x + 0.2, -1.2, 1.2, -3.5, 0.5) for x in (-5.0, 5.0)] +
                    [box(-0.65, 0.65, 4.35, 4.65, -3.5, 0.5), box(-0.4, 0.4, -0.4, 0.4, -3.5, 0.5)])
    return ["#VRML V2.0 utf8\n", "# RCA jack RCJ-01x (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*body, DARK, spec=0.1, shine=0.2), t3.shape(*shell, METAL, spec=0.6, shine=0.6),
            t3.shape(*insert, DARK, spec=0.1, shine=0.1), t3.shape(*pin, METAL, spec=0.6, shine=0.6),
            t3.shape(*legs, TIN, spec=0.5, shine=0.5)]


def write():
    t3.DIR3D.mkdir(parents=True, exist_ok=True)
    models = ((FUSE, fuse()), (OSC, oscillator()), (OSC2016, oscillator2016()), (TBL4, terminal4()), (RCA, rca()))
    for name, parts in models:
        (t3.DIR3D / name).write_text("".join(parts), encoding="utf-8", newline="\n")
    return [name for name, _ in models]


if __name__ == "__main__":
    print(write())
