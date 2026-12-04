"""Simple 3D models of the two parts the KiCad library has no model for (VRML 2.0, like toroid3d.py).

    python3 footprints.py       # writes them together with the footprints and the toroid models

- Fuse_1812_4532Metric.wrl: the polyfuse F101, body 4.5 x 3.2 x 1.0 mm with tinned ends.
- Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm.wrl: the TCXO X301, ceramic base 3.2 x 2.5 mm with a metal lid,
  1.0 mm high.

Typical sizes of the packages, not of one part number. board.py gives the two footprints these models.
"""
import toroid3d as t3

FUSE = "Fuse_1812_4532Metric.wrl"
OSC = "Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm.wrl"
TIN = (0.80, 0.80, 0.78)
FUSE_BODY = (0.36, 0.42, 0.30)          # olive, like most polyfuses
CERAMIC = (0.86, 0.84, 0.78)
LID = (0.74, 0.74, 0.76)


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


def write():
    t3.DIR3D.mkdir(parents=True, exist_ok=True)
    for name, parts in ((FUSE, fuse()), (OSC, oscillator())):
        (t3.DIR3D / name).write_text("".join(parts), encoding="utf-8")
    return [FUSE, OSC]


if __name__ == "__main__":
    print(write())
