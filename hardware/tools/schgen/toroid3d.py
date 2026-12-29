"""Simple 3D models of the hand-wound toroids: the core with its winding, standing on the board or lying on it
(VRML 2.0).

    python3 footprints.py       # writes the footprints and, through this module, the models

The core stands in the x-z plane of its footprint, its axis along y, LIFT above the board. The winding covers the
core except a gap at the bottom; its two ends go straight down to the pads under the core, through the board. The
cores of LYING (the T106 of the series inductors, board v0.3) lie flat on their bottom turns instead, the gap of the
winding towards footprint +y, where both ends go straight down from the outer rim into their pads (lying_pad).
footprints.py gives every toroid footprint a default model, and board.py gives every part the model of its own
winding (core, mix and turns from the part value, such as "0.67µ T37-6 14t" or "FT37-43 1:10").

Core sizes from the Micrometals (T) and Fair-Rite (FT) datasheets; the colours follow the coatings (iron powder
mix 2 red, mix 6 yellow, mix 17 blue; ferrite uncoated, dark grey). The wire sizes are those of the models, not a winding
instruction. KiCad reads VRML in units of 0.1 inch.
"""
import math
import re
from pathlib import Path

DIR3D = Path(__file__).resolve().parents[2] / "lib" / "osw.3dshapes"
PATH3D = "${KIPRJMOD}/../lib/osw.3dshapes"
UNIT = 2.54                 # mm per VRML unit
LIFT = 0.4                  # the core stands this far above the board, on a dab of glue [mm]
LEAD_END = -2.4             # the wire ends below the board (1.6 mm thick) [mm]

# core: outer diameter, inner diameter, height [mm]
CORES = {"T37": (9.53, 5.21, 3.25), "T50": (12.70, 7.70, 4.83), "FT50": (12.70, 7.15, 4.90),
         "T68": (17.53, 9.40, 4.83), "FT37": (9.53, 4.75, 3.18), "T106": (26.92, 14.48, 11.10)}
EDGE = 0.4                  # edge radius of the cores [mm]
MIX = {"2": (0.72, 0.14, 0.11), "6": (0.86, 0.74, 0.20), "17": (0.16, 0.36, 0.72), "61": (0.26, 0.26, 0.28),
       "43": (0.22, 0.22, 0.24)}
COPPER = (0.78, 0.44, 0.22)
INSULATION = (0.92, 0.92, 0.90)             # the primary of the coupler: insulated wire
WIRE = {"T37": 0.5, "T50": 0.6, "FT50": 0.5, "T68": 0.8, "FT37": 0.3, "T106": 1.0}
# pitch of the two winding pads under the core [mm]
PITCH = {"T37": 5.08, "T50": 6.35, "FT50": 6.35, "T68": 7.62, "FT37": 5.08, "T106": 7.62}
LYING = ("T106",)           # cores that lie flat
PRIMARY_Y = 3.81            # coupler: the pads of the primary sit in front of and behind the core [mm]
PRIMARY_WIRE = 1.0          # coupler primary, over its insulation [mm]


def winding(value):
    """(core, mix, turns, coupler) of a part value: '0.67µ T37-6 14t' or 'FT37-43 1:10' (coupler, 10 turns)."""
    m = re.search(r"\b(F?T\d+)-(\d+)\b", value)
    if not m:
        raise ValueError(f"no toroid in the value {value!r}")
    t, c = re.search(r"\b(\d+)t\b", value), re.search(r"\b1:(\d+)\b", value)
    if not (t or c):
        raise ValueError(f"no number of turns in the value {value!r}")
    return m.group(1), m.group(2), int(t.group(1) if t else c.group(1)), c is not None


def lying_pad(core):
    """(x, y) of pad 2 of a lying core in its footprint (pad 1 at -x): the end of the winding on the outer rim, which
    goes straight down from there."""
    r_o = CORES[core][0] / 2 + WIRE[core] / 2 + 0.05
    return PITCH[core] / 2, math.sqrt(r_o ** 2 - (PITCH[core] / 2) ** 2)


def model_name(value):
    core, mix, turns, coupler = winding(value)
    return f"{core}-{mix}_{'coupler_' if coupler else ''}{turns}t.wrl"


# --------------------------------------------------------------------------- geometry (plain Python)
def add(a, b):
    return tuple(x + y for x, y in zip(a, b))


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def mul(a, s):
    return tuple(x * s for x in a)


def dot(a, b):
    return sum(x * y for x, y in zip(a, b))


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def unit(a):
    return mul(a, 1 / math.sqrt(dot(a, a)))


def loop(r_i, r_o, h, rc, n=None, n_arc=5):
    """Closed path around the core's cross-section in (rho, a), counter-clockwise, starting in the middle of the
    outer surface towards +a. With n: n points evenly spaced along the path, else the corner points."""
    a = h / 2
    pts = [(r_o, 0.0)]
    for cx, ca, t0 in ((r_o - rc, a - rc, 0), (r_i + rc, a - rc, 90), (r_i + rc, -a + rc, 180),
                       (r_o - rc, -a + rc, 270)):
        for k in range(n_arc + 1):
            t = math.radians(t0 + 90 * k / n_arc)
            pts.append((cx + rc * math.cos(t), ca + rc * math.sin(t)))
    pts.append((r_o, 0.0))
    if n is None:
        return pts[:-1]
    s = [0.0]
    for p, q in zip(pts, pts[1:]):
        s.append(s[-1] + math.dist(p, q))
    out, i = [], 0
    for k in range(n):
        u = k * s[-1] / n
        while s[i + 1] < u:
            i += 1
        x = (u - s[i]) / (s[i + 1] - s[i]) if s[i + 1] > s[i] else 0.0
        out.append(add(pts[i], mul(sub(pts[i + 1], pts[i]), x)))
    return out


def revolve(prof, zc, n_phi=72):
    """Surface of revolution about the y axis (through z = zc) of the closed profile prof (rho, a)."""
    ns = len(prof)
    v = [(rho * math.cos(2 * math.pi * j / n_phi), a, zc + rho * math.sin(2 * math.pi * j / n_phi))
         for rho, a in prof for j in range(n_phi)]
    faces = [(i * n_phi + j, (i + 1) % ns * n_phi + j, (i + 1) % ns * n_phi + (j + 1) % n_phi,
              i * n_phi + (j + 1) % n_phi) for i in range(ns) for j in range(n_phi)]
    return v, faces


def tube(path, r, sides=6):
    """Tube of radius r along the polyline path (parallel-transport frames); faces point outwards."""
    p = [tuple(map(float, q)) for q in path]
    m = len(p)
    t = [unit(sub(p[min(k + 1, m - 1)], p[max(k - 1, 0)])) for k in range(m)]
    ref = (0.0, 0.0, 1.0) if abs(t[0][2]) < 0.9 else (1.0, 0.0, 0.0)
    n = unit(cross(t[0], ref))
    v = []
    for k in range(m):
        n = unit(sub(n, mul(t[k], dot(n, t[k]))))
        b = cross(t[k], n)
        for j in range(sides):
            th = 2 * math.pi * j / sides
            v.append(add(p[k], add(mul(n, r * math.cos(th)), mul(b, r * math.sin(th)))))
    faces = [(i * sides + j, i * sides + (j + 1) % sides, (i + 1) * sides + (j + 1) % sides, (i + 1) * sides + j)
             for i in range(m - 1) for j in range(sides)]
    return v, faces


def bend(points, radius, n=6):
    """Polyline through the corner points, every corner rounded with the given radius."""
    p = [tuple(map(float, q)) for q in points]
    out = [p[0]]
    for a, b, c in zip(p, p[1:], p[2:]):
        s, e = add(b, mul(unit(sub(a, b)), radius)), add(b, mul(unit(sub(c, b)), radius))
        for k in range(n + 1):                     # quadratic Bezier between the two tangent points
            x = k / n
            out.append(add(add(mul(s, (1 - x) ** 2), mul(b, 2 * x * (1 - x))), mul(e, x ** 2)))
    out.append(p[-1])
    return out


def core_shape(core):
    od, id_, h = CORES[core]
    return revolve(loop(id_ / 2, od / 2, h, EDGE), od / 2 + LIFT)


def winding_path(core, turns, wire, pitch, per_turn=24, sense=1):
    """Centre line of the winding, from pad 2 (4 of the coupler) to the other one. It starts and ends on the outer
    surface right above the two pads. The sense matters only on the coupler, which needs -1: from pad 3 to pad 4 its
    wire goes through the hole the way the line goes from pad 1 to pad 2, so that pad 3 gives the forward power."""
    od, id_, h = CORES[core]
    off = wire / 2 + 0.05
    r_o, r_i, hh = od / 2 + off, id_ / 2 - off, h + 2 * off
    gap = 2 * math.asin(pitch / 2 / r_o)
    zc = od / 2 + LIFT
    step = (2 * math.pi - gap) / turns
    prof = loop(r_i, r_o, hh, EDGE + off, n=per_turn)
    pts = []
    for k in range(turns):
        for j, (rho, a) in enumerate(prof):
            phi = -math.pi / 2 + gap / 2 + (k + j / per_turn) * step
            pts.append((rho * math.cos(phi), sense * a, zc + rho * math.sin(phi)))
    phi = -math.pi / 2 + gap / 2 + turns * step
    pts.append((r_o * math.cos(phi), 0.0, zc + r_o * math.sin(phi)))
    return pts


def wire_size(core, turns):
    """The model's wire, thinner where the turns would touch inside the core."""
    od, id_, h = CORES[core]
    d = WIRE[core]
    r_i = id_ / 2 - d / 2 - 0.05
    gap = 2 * math.asin(PITCH[core] / 2 / (od / 2 + d / 2 + 0.05))
    return min(d, 0.9 * r_i * (2 * math.pi - gap) / turns)


# --------------------------------------------------------------------------- VRML
def shape(v, faces, colour, spec=0.2, shine=0.3, crease=0.9):
    pts = ",".join(f"{x / UNIT:.3f} {y / UNIT:.3f} {z / UNIT:.3f}" for x, y, z in v)
    idx = ",".join(" ".join(str(i) for i in f) + " -1" for f in faces)
    r, g, b = colour
    return ("Shape {\n appearance Appearance { material Material { diffuseColor %.3f %.3f %.3f "
            "specularColor %.2f %.2f %.2f shininess %.2f } }\n geometry IndexedFaceSet { creaseAngle %.1f\n"
            "  coord Coordinate { point [%s] }\n  coordIndex [%s] }\n}\n"
            % (r, g, b, spec, spec, spec, shine, crease, pts, idx))


def merge(parts):
    v, f = [], []
    for pv, pf in parts:
        f += [tuple(i + len(v) for i in face) for face in pf]
        v += pv
    return v, f


def model(value):
    """VRML text of the toroid of a part value."""
    core, mix, turns, coupler = winding(value)
    d = wire_size(core, turns)
    pitch = PITCH[core]
    path = winding_path(core, turns, d, pitch, sense=-1 if coupler else 1)
    body = core_shape(core)
    if core in LYING:            # turned about x: the axis from y to z, the gap of the winding towards -y (footprint +y)
        zc, zl = CORES[core][0] / 2 + LIFT, CORES[core][2] / 2 + d + 0.15

        def turn(v):
            return [(x, z - zc, zl - y) for x, y, z in v]
        path, body = turn(path), (turn(body[0]), body[1])
        wires = [tube(path, d / 2)] + [tube([end, (end[0], end[1], LEAD_END)], d / 2) for end in (path[0], path[-1])]
    else:
        wires = [tube(path, d / 2)]
        for end in (path[0], path[-1]):                 # both ends straight down through the board
            wires.append(tube([add(end, (0, 0, d / 2)), (end[0], 0.0, LEAD_END)], d / 2))
    out = ["#VRML V2.0 utf8\n", f"# {core}-{mix} toroid, {turns} turns, {'lying' if core in LYING else 'standing'} "
           "(hardware/tools/schgen/toroid3d.py)\n",
           shape(*body, MIX[mix], spec=0.1, shine=0.15),
           shape(*merge(wires), COPPER, spec=0.5, shine=0.5)]
    if coupler:                                         # the line through the core: a bow of insulated wire
        zc = CORES[core][0] / 2 + LIFT
        bow = bend([(0, -PRIMARY_Y, LEAD_END), (0, -PRIMARY_Y, zc), (0, PRIMARY_Y, zc), (0, PRIMARY_Y, LEAD_END)],
                   radius=1.2)
        out.append(shape(*tube(bow, PRIMARY_WIRE / 2, sides=8), INSULATION, spec=0.1, shine=0.2))
    return "".join(out)


def write(value):
    DIR3D.mkdir(parents=True, exist_ok=True)
    name = model_name(value)
    (DIR3D / name).write_text(model(value), encoding="utf-8", newline="\n")
    return name
