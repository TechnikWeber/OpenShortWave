"""Check what KiCad's DRC cannot check on the board of OSW v0.2 (hardware/LAYOUT.md):

1. The length of the critical ways against a target. A way is one net, or nets in a row through series resistors.
   As long as a net has no tracks, its length is the shortest tree of straight lines from pad to pad; a track that
   branches between the pads can be up to 13 % shorter than that tree. Once a net has tracks, it is the length of
   its tracks. The targets give the routed tracks room for detours of about half the straight distance of the
   floor plan; the drain node has the budget of LAYOUT.md, spot 2.
2. The distance from the front buck to the receiver mixer: its harmonics must not reach the receiver input.
3. The height of every part under the display: at most board.DISPLAY_MAX_H. The height is that of the part's 3D
   model; its own socket J1005 and its standoffs are left out.

    python3 layoutcheck.py              # the table; exit code 1 if the heights or the distance fail
    python3 layoutcheck.py --strict     # exit code 1 if a way misses its target as well (for the routed board)

Runs with the Python of KiCad (pcbnew), like board.py.
"""
import argparse
import math
import re
import sys
from pathlib import Path

import pcbnew

import board as bd

# name, nets in a row (their short names), target [mm]; the straight way in the floor plan in the comment
WAYS = [
    ("PA drain node", ["DRAIN"], 55),                          # every pF detunes 10 m: ≈ 55 mm of 0.6 mm track
    ("Display SPI, SCK", ["LCD_SCK", "DISP_SCK"], 50),         # Pico GP2 - R209 - J1005, 33 mm
    ("Display SPI, MOSI", ["LCD_MOSI", "DISP_MOSI"], 50),
    ("Display D/C", ["LCD_DC", "DISP_DC"], 50),
    ("I²S BCK", ["I2S_BCK"], 55),                              # Pico GP10-13 - codec, 36 mm
    ("I²S LRCK", ["I2S_LRCK"], 55),
    ("I²S DIN", ["I2S_DIN"], 55),
    ("I²S DOUT", ["I2S_DOUT"], 55),
    ("Codec clock SCKI", ["CODEC_SCKI"], 60),                   # Pico GP21 - codec
    ("Si5351 bus, SDA", ["SI_SDA"], 80),                       # Pico GP18/19 - Si5351, 54 mm, with the pull-up
    ("Si5351 bus, SCL", ["SI_SCL"], 80),
    ("CLK_RX", ["CLK0_RAW", "CLK_RX"], 30),                    # Si5351 CLK0 - R301 - divider U401, 19 mm
    ("CLK_TX", ["CLK2_RAW", "CLK_TX"], 80),                    # Si5351 CLK2 - R303 - PA driver U802, 51 mm
    ("CLK_MON", ["CLK2_RAW", "CLK_MON"], 95),                  # Si5351 CLK2 - R304 - Pico GP20, 62 mm
    ("Envelope PWM, high side", ["ENV_PWM_H"], 60),            # Pico GP14/15 - U701, 41 mm
    ("Envelope PWM, low side", ["ENV_PWM_L"], 60),
    ("Front buck clock", ["CLK_5VF", "SYNC_5VF"], 30),          # Pico GP4 - R220 - U107, 20 mm
]
APART = [("Front buck U107 to the receiver mixer U402", "U107", "U402", 80)]     # at least [mm], centre to centre
EXEMPT = {"J1005", "H3", "H5", "H7", "H8"}       # the display's socket and standoffs


def net_of(b, short):
    names = [n for n in b.GetNetsByName().keys() if str(n) == short or str(n).endswith("/" + short)]
    if len(names) != 1:
        sys.exit(f"net {short}: {len(names)} matches {names}")
    return str(names[0])


def tree(points):
    """Length of the minimum spanning tree through the points (Prim)."""
    if len(points) < 2:
        return 0.0
    inside, rest, total = [points[0]], list(points[1:]), 0.0
    best = [math.dist(points[0], p) for p in rest]
    while rest:
        i = min(range(len(rest)), key=best.__getitem__)
        total += best[i]
        p = rest.pop(i)
        best.pop(i)
        best = [min(d, math.dist(p, q)) for d, q in zip(best, rest)]
    return total


def length(b, net):
    """Length of a net [mm] and how it was measured: straight, tracks, or partly routed (the tracks so far)."""
    pads = [p for f in b.GetFootprints() for p in f.Pads() if p.GetNetname() == net]
    tracks = [t for t in b.GetTracks() if t.GetNetname() == net and t.GetClass() in ("PCB_TRACK", "PCB_ARC")]
    if not tracks:
        return tree([(pcbnew.ToMM(p.GetPosition().x), pcbnew.ToMM(p.GetPosition().y)) for p in pads]), "straight"
    reached = {i.m_Uuid.AsString() for i in b.GetConnectivity().GetConnectedItems(pads[0]) if i.GetClass() == "PAD"}
    joined = all(p is pads[0] or p.m_Uuid.AsString() in reached for p in pads)
    return sum(pcbnew.ToMM(t.GetLength()) for t in tracks), "tracks" if joined else "partly routed"


# ------------------------------------------------------------------------------------------- heights of 3D models
POINT_STEP = re.compile(r"CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-0-9.Ee+]+)\s*,\s*([-0-9.Ee+]+)\s*,"
                        r"\s*([-0-9.Ee+]+)")
_points = {}


def model_points(path):
    """The points of a STEP or VRML model in mm (KiCad reads VRML in units of 0.1 inch)."""
    if path not in _points:
        text = path.read_text(encoding="latin-1", errors="replace")
        if path.suffix.lower() in (".step", ".stp"):
            pts = [tuple(map(float, m.groups())) for m in POINT_STEP.finditer(text)]
        else:
            pts = []
            for block in re.findall(r"point\s*\[([^\]]*)\]", text):
                v = [float(x) for x in re.findall(r"[-0-9.Ee+]+", block)]
                pts += [(v[i] * 2.54, v[i + 1] * 2.54, v[i + 2] * 2.54) for i in range(0, len(v) - 2, 3)]
        _points[path] = pts
    return _points[path]


def resolve(name):
    for var, base in (("${KIPRJMOD}", bd.PRJ), ("${KICAD10_3DMODEL_DIR}", bd.LIB3D)):
        if name.startswith(var):
            p = (base / name[len(var):].lstrip("/")).resolve()
            return p if p.exists() else None
    p = Path(name)
    return p if p.exists() else None


def rotate(p, rot):
    """KiCad turns a model about x, then y, then z, each by minus the angle given."""
    x, y, z = p
    for axis, a in zip("xyz", rot):
        if not a:
            continue
        c, s = math.cos(math.radians(-a)), math.sin(math.radians(-a))
        if axis == "x":
            y, z = y * c - z * s, y * s + z * c
        elif axis == "y":
            x, z = x * c + z * s, -x * s + z * c
        else:
            x, y = x * c - y * s, x * s + y * c
    return x, y, z


def height(f):
    """Height of the shown 3D models of a footprint above the board [mm]; None if a model file is missing."""
    top = 0.0
    for m in f.Models():
        if not m.m_Show:
            continue
        path = resolve(m.m_Filename)
        if path is None:
            return None
        sc, rot = (m.m_Scale.x, m.m_Scale.y, m.m_Scale.z), (m.m_Rotation.x, m.m_Rotation.y, m.m_Rotation.z)
        zs = [rotate((p[0] * sc[0], p[1] * sc[1], p[2] * sc[2]), rot)[2] for p in model_points(path)]
        if zs:
            top = max(top, max(zs) + m.m_Offset.z)
    return top


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--strict", action="store_true", help="fail on a way longer than its target as well")
    args = ap.parse_args()
    b = pcbnew.LoadBoard(str(bd.PCB))
    b.BuildConnectivity()
    failed = []

    print(f"{'Way':28s} {'length':>8s} {'target':>7s}")
    for name, nets, target in WAYS:
        parts = [length(b, net_of(b, n)) for n in nets]
        total = sum(v for v, _ in parts)
        kinds = {k for _, k in parts}
        kind = kinds.pop() if len(kinds) == 1 else "partly routed"
        ok = total <= target
        print(f"{name:28s} {total:6.1f} mm {target:4d} mm  {'ok' if ok else 'TOO LONG'}  ({kind})")
        if not ok and args.strict:
            failed.append(name)

    fps = {f.GetReference(): f for f in b.GetFootprints()}
    for name, a, c, least in APART:
        pa, pc = fps[a].GetPosition(), fps[c].GetPosition()
        d = pcbnew.ToMM(math.hypot(pa.x - pc.x, pa.y - pc.y))
        ok = d >= least
        print(f"{name}: {d:.0f} mm, at least {least} mm  {'ok' if ok else 'TOO CLOSE'}")
        if not ok:
            failed.append(name)

    x0, y0 = bd.X0 + bd.DISPLAY_AT[0], bd.Y0 + bd.DISPLAY_AT[1]
    x1, y1 = x0 + bd.DISPLAY_SIZE[0], y0 + bd.DISPLAY_SIZE[1]
    under, high = [], []
    for ref, f in sorted(fps.items()):
        crt = f.GetCourtyard(pcbnew.F_CrtYd)
        if ref in EXEMPT or not crt.OutlineCount():
            continue
        bb = crt.BBox()
        if pcbnew.ToMM(bb.GetRight()) <= x0 or pcbnew.ToMM(bb.GetLeft()) >= x1 or \
                pcbnew.ToMM(bb.GetBottom()) <= y0 or pcbnew.ToMM(bb.GetTop()) >= y1:
            continue
        h = height(f)
        under.append((ref, h))
        if h is None or h > bd.DISPLAY_MAX_H:
            high.append(f"{ref} {'without a 3D model file' if h is None else f'{h:.1f} mm'}")
    tallest = max((h for _, h in under if h is not None), default=0.0)
    print(f"Under the display: {len(under)} parts, the tallest {tallest:.1f} mm, at most {bd.DISPLAY_MAX_H:g} mm  "
          f"{'ok' if not high else 'TOO HIGH: ' + ', '.join(high)}")
    if high:
        failed.append("heights under the display")
    if failed:
        sys.exit("failed: " + "; ".join(failed))


if __name__ == "__main__":
    main()
