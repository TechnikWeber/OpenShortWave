"""Inductance and loss of the hand-wound toroids of both boards: how many turns, and how far they are pushed together.

A_L times the square of the turns holds for many turns spread evenly over the whole core, as Micrometals measures A_L.
Iron powder for HF has a permeability of only 4 to 10, so much of the flux closes around the single turns through the
air: a winding of few turns, or one pushed together, has more inductance than that, and the least it can have is that
of the winding spread evenly. The turns must therefore be few enough that the coil comes out right or a little low.

Model. The core is a ring of constant permeability, its section as large as the data sheet's; the winding is the real
path of the wire with its leads to the pads (hardware/tools/schgen/toroid3d.py). Biot and Savart give the field of the
wire. The core answers with a magnetic charge on its surface (boundary elements; the ring looks the same from every
angle, so the equations fall apart into a small system for each harmonic around the axis). The inductance is the flux
through the wire: its own in air (Neumann, the current at the wire's surface) and that of the magnetized core, by
reciprocity an integral over the core's surface. The permeability is the one with which the test winding of the data
sheet gives A_L. Under the cores that lie on the board stands the ground plane, as mirror images; under the standing
ones it is left out (it takes 1 % off). The loss of the core follows from the field in it with the formula of the data
sheet, that of the wire from the skin effect and the field of the other turns and the core across it.

Run:  python3 sim/toroids/toroids.py          every winding of both boards: table, figures, results/toroids.json (a
                                              good minute on 8 cores)
      python3 sim/toroids/toroids.py --check  the model against formulas, data sheets and published measurements, and
                                              the turns in both schematics against the results (40 s; the CI runs it)
      python3 sim/toroids/toroids.py --power  power and efficiency of the class E stages with the series inductor as
                                              designed, 3 % off and with the turns that A_L times turns squared gives
                                              (after the first run, adds to its results; two minutes)
      python3 sim/toroids/toroids.py --plot   table and figures again from results/toroids.json
      python3 sim/toroids/toroids.py --one "T68-6 8t" [--wire 0.8] [--loose 0.4]     one winding, its inductance
                                              against the angle; loose: the wire stands so much further off the core [mm]
"""
import argparse
import json
import math
import os
import pathlib
import re
import sys
import time
from multiprocessing import Pool

os.environ.setdefault("OMP_NUM_THREADS", "1")           # the windings run in parallel processes, one thread each
os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import numpy as np                                      # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
OUT = HERE / "results"
sys.path[:0] = [str(HERE.parent), str(HERE.parent / "pa"), str(ROOT / "hardware" / "tools" / "schgen")]
import toroid3d as t3                                   # noqa: E402
from bands import BANDS                                 # noqa: E402

MU0 = 4e-7 * np.pi
# Micrometals data sheets, revision of 24 May 2019: effective section [mm²], smallest hole with the coating [mm]
SECTION = {"T37": 6.40, "T50": 11.2, "T68": 17.9, "T106": 65.9}
HOLE = {"T37": 4.83, "T50": 7.19, "T68": 8.89, "T106": 13.97}
# A_L [nH per turn²], ±5 %, and the test winding, spread evenly: turns, wire [mm]
AL = {"T37-6": (3.0, 25, 0.40), "T50-2": (4.9, 100, 0.20), "T68-2": (5.7, 100, 0.25), "T68-6": (4.7, 100, 0.25),
      "T106-2": (13.5, 100, 0.40), "T106-6": (11.6, 100, 0.40), "T106-17": (5.1, 100, 0.32)}
AL_TOL = (0.95, 1.0, 1.05)
# the least Q of the data sheet: turns, wire [mm], frequency [MHz], Q
Q_LEAST = {"T37-6": (25, 0.40, 11, 190), "T50-2": (100, 0.20, 1.8, 156), "T68-2": (100, 0.25, 2, 166),
           "T68-6": (23, 0.80, 10, 266), "T106-2": (60, 0.50, 1.1, 266), "T106-6": (30, 0.80, 2.5, 308),
           "T106-17": (5, 0.80, 50, 166)}
# core loss [mW/cm³] = f / (a/B³ + b/B^2.3 + c/B^1.65) + d B² f², B in gauss, f in Hz; d depends on the mix
LOSS, EDDY = (4.0e9, 3.0e8, 2.7e6), {"2": 9.6e-16, "6": 8.9e-16, "17": 4.4e-16}
RHO = 1.75e-8                   # copper, a little warm [ohm m]
ENAMELLED = {0.32: 0.352, 0.4: 0.439, 0.5: 0.548, 0.6: 0.654, 0.7: 0.757, 0.8: 0.861, 1.0: 1.068}   # over the enamel [mm]
COATING, SLACK = 0.2, 0.3       # assumptions: the core's coating [mm], and the air under a wire that does not hug it, in
                                # diameters of the wire: a thick one bends in wider arcs
SIZE, PER_TURN = 0.5, 32        # panels of the core's surface [mm], straight pieces of wire in one turn


def overall(d):
    return ENAMELLED.get(round(d, 2), 1.09 * d)


def stand_off(d):
    """Distance of the middle of a wire d [mm] from the bare core [mm]."""
    return COATING + SLACK * d + overall(d) / 2


# --------------------------------------------------------------------------- the core
class Outline:
    """The section of a core or of a turn around it: a rectangle with round corners [mm], by the length along it from the
    middle of the outer side: points (radius, height) and outward normals."""

    def __init__(self, r_in, r_out, h, rc):
        a, w, v, q = h / 2, r_out - r_in - 2 * rc, h - 2 * rc, math.pi / 2 * rc
        self.parts = [(v / 2, (r_out, 0.0), (0, 1)), (q, (r_out - rc, a - rc), 0.0), (w, (r_out - rc, a), (-1, 0)),
                      (q, (r_in + rc, a - rc), 90.0), (v, (r_in, a - rc), (0, -1)), (q, (r_in + rc, rc - a), 180.0),
                      (w, (r_in + rc, -a), (1, 0)), (q, (r_out - rc, rc - a), 270.0), (v / 2, (r_out, rc - a), (0, 1))]
        self.rc, self.length = rc, sum(p[0] for p in self.parts)

    def at(self, s):
        s = np.atleast_1d(np.asarray(s, float)) % self.length
        out, s0 = np.zeros((len(s), 4)), 0.0
        for n, p, way in self.parts:
            m = (s >= s0 - 1e-12) & (s <= s0 + n + 1e-12)
            u = s[m] - s0
            if isinstance(way, tuple):                  # a side; its outward normal is the way turned to the right
                x = [p[0] + u * way[0], p[1] + u * way[1], 0 * u + way[1], 0 * u - way[0]]
            else:                                       # a corner around p
                th = np.radians(way) + u / self.rc
                x = [p[0] + self.rc * np.cos(th), p[1] + self.rc * np.sin(th), np.cos(th), np.sin(th)]
            out[m] = np.stack(x, 1)
            s0 += n
        return out


def corner(core):
    """Radius of the corners that gives the core the section of its data sheet [mm]."""
    od, i_d, h = t3.CORES[core]
    return math.sqrt(((od - i_d) / 2 * h - SECTION[core]) / (4 - math.pi))


class Ring:
    """The surface of a core in panels: points, normals, areas [m], and the kernels of a charge on it, potential and
    normal field, as Fourier series around the axis. plane: height of the ground plane under a lying core [mm]."""

    def __init__(self, core, plane=None, size=SIZE):
        od, i_d, h = t3.CORES[core]
        o = Outline(i_d / 2, od / 2, h, corner(core))
        self.ns, self.nphi = int(round(o.length / size)), 16 * math.ceil(math.pi * od / size / 16)
        ds, dphi = o.length / self.ns, 2 * math.pi / self.nphi
        rho, a, nr, na = o.at((np.arange(self.ns) + 0.5) * ds).T
        phi = np.arange(self.nphi) * dphi
        self.area = rho * dphi * ds * 1e-6
        one = np.ones(self.nphi)
        self.x = np.stack([np.outer(rho, np.cos(phi)), np.outer(rho, np.sin(phi)), np.outer(a, one)], -1) * 1e-3
        self.n = np.stack([np.outer(nr, np.cos(phi)), np.outer(nr, np.sin(phi)), np.outer(na, one)], -1)
        pot, fld = np.zeros((2, self.ns, self.ns, self.nphi))
        i, q = np.arange(self.ns), 3
        for image in (False, True) if plane is not None else (False,):
            for u in (np.arange(q) + 0.5) / q - 0.5:
                g = o.at((np.arange(self.ns) + 0.5 + u) * ds)
                z = 2 * plane - g[:, 1] if image else g[:, 1]
                w = (g[:, 0] * dphi * ds / q ** 2)[None, :, None] / (4 * np.pi)
                for v in (np.arange(q) + 0.5) / q - 0.5:
                    dx = rho[:, None, None] - (g[:, 0][:, None] * np.cos(phi + v * dphi))[None]
                    dy = (g[:, 0][:, None] * np.sin(phi + v * dphi))[None]
                    dz = a[:, None, None] - z[None, :, None]
                    d2 = dx * dx + dy * dy + dz * dz
                    if not image:
                        d2[i, i, 0] = np.inf
                    d = np.sqrt(d2)
                    pot += w / d
                    fld -= w * (nr[:, None, None] * dx + na[:, None, None] * dz) / (d2 * d)
            if not image:       # the panel itself: a rectangle's potential, and half of its flux leaves the ring
                b = rho * dphi
                pot[i, i, 0] = (ds * np.arcsinh(b / ds) + b * np.arcsinh(ds / b)) / (2 * np.pi)
                fld[i, i, 0] = -0.5 - np.einsum("i,ijk->j", self.area, fld) / self.area
        self.pot = np.moveaxis(np.fft.rfft(pot, axis=2).real, 2, 0) * 1e-3
        self.fld = np.moveaxis(np.fft.rfft(fld, axis=2).real, 2, 0)

    def answer(self, h, mu):
        """Potential on the surface of the core in the outside field h [A/m], and the charge that makes it."""
        hn = np.einsum("skc,skc->sk", h, self.n)
        lhs = self.fld + np.eye(self.ns) * (mu + 1) / (2 * (mu - 1))
        q = np.linalg.solve(lhs, np.fft.rfft(hn, axis=1).T[..., None])
        back = lambda y: np.fft.irfft(y[..., 0].T, n=self.nphi, axis=1)
        return back(self.pot @ q), back(q)

    def linkage(self, h, a, mu, h2=None):
        """Flux [Vs/A] that the core, magnetized by the field h of 1 A, sends through the winding with the vector
        potential a; h2: the field that magnetizes it when it comes from another winding."""
        phi = self.answer(h, mu)[0]
        k = h if h2 is None else h2
        w = self.area[:, None]
        return (mu - 1) * (np.sum(np.einsum("skc,skc->sk", np.cross(k, self.n), a) * w)
                           - MU0 * np.sum(phi * np.einsum("skc,skc->sk", k, self.n) * w))


_RINGS = {}


def ring(core, plane=None, size=SIZE):
    key = core, plane, size
    if key not in _RINGS:
        _RINGS[key] = Ring(core, plane, size)
    return _RINGS[key]


# --------------------------------------------------------------------------- the wire
def field(p, x, r=0.0, only_a=False):
    """Field [A/m] and vector potential [Vs/m] of 1 A along the polyline p at the points x [m]; r: radius of the wire,
    for points on it."""
    a, b = p[:-1], p[1:]
    ell = np.linalg.norm(b - a, axis=1)
    t = (b - a) / ell[:, None]
    h, pot = np.zeros_like(x), np.zeros_like(x)
    for i in range(0, len(x), 400):
        ra, rb = x[i:i + 400, None] - a[None], x[i:i + 400, None] - b[None]
        da = np.sqrt(np.einsum("ijk,ijk->ij", ra, ra) + r * r)
        db = np.sqrt(np.einsum("ijk,ijk->ij", rb, rb) + r * r)
        s = da + db
        pot[i:i + 400] = 1e-7 * (np.log((s + ell) / (s - ell)) @ t)
        if not only_a:
            den = da * db * (da * db + np.einsum("ijk,ijk->ij", ra, rb))
            h[i:i + 400] = np.einsum("ij,ijk->ik", s / den, np.cross(ra, rb)) / (4 * np.pi)
    return h, pot


def flux(p, along, r=0.0):
    """Flux of 1 A in the polyline p through the polyline along [Vs/A]."""
    a, d, g = along[:-1], np.diff(along, axis=0), 0.5 / math.sqrt(3)
    return sum(0.5 * np.sum(np.einsum("ij,ij->i", field(p, a + d * u, r, True)[1], d)) for u in (0.5 - g, 0.5 + g))


def pad_angle(core, d):
    """Angle of the pads from the lowest point of the core, seen from its axis [°]: where the winding can start."""
    return math.degrees(math.asin(t3.PITCH[core] / 2 / (t3.CORES[core][0] / 2 + stand_off(d))))


def tightest(core, n, d):
    """Angle of n turns that touch each other in the hole [°]."""
    return n * math.degrees(2 * math.asin(overall(d) / (HOLE[core] - overall(d))))


def widest(core, d):
    return 360 - 2 * pad_angle(core, d)


def turn(core, off, per):
    """Points (radius, height) of one turn, its wire off [mm] from the bare core, starting on the outer rim."""
    od, i_d, h = t3.CORES[core]
    o = Outline(i_d / 2 - off, od / 2 + off, h + 2 * off, corner(core) + off)
    return o.at(np.arange(per) * o.length / per)[:, :2]


def around(q):
    """Points [m] in the frame of the core, its axis z, from (radius, height, angle [°] from the lowest point)."""
    w = np.radians(q[:, 2] - 90)
    return np.stack([q[:, 0] * np.cos(w), q[:, 0] * np.sin(w), q[:, 1]], 1) * 1e-3


class Coil:
    """A wound core, with 1 A in its wire. p: polyline of the wire [m]; the last piece only closes the loop on the board.
    board: height of the ground plane under a lying core [mm]."""

    def __init__(self, core, p, d, board=None, size=SIZE, closed=False):
        self.core, self.d, self.p, self.r, self.g = core, d, p, d / 2e3, ring(core, board, size)
        self.image = None if board is None else (1, 1, -1), (0, 0, 2e-3 * (board or 0))
        self.wire = p if closed else p[:-1]
        self.h, self.a = (y.reshape(self.g.x.shape) for y in self.of_wire(self.g.x.reshape(-1, 3)))
        if board is not None:                           # over the plane the closing piece cancels with its image
            self.air = flux(self.wire, self.wire, self.r) - flux(self.mirror(self.wire), self.wire, self.r)
        else:                                           # it is not part of the coil: take its own inductance off
            c = 0 if closed else np.linalg.norm(p[-1] - p[-2])
            self.air = flux(p, p, self.r) - (2e-7 * c * (math.log(2 * c / self.r) - 1) if c else 0.0)

    def mirror(self, x):
        return x * self.image[0] + self.image[1]

    def of_wire(self, x, r=0.0):
        h, a = field(self.p, x, r)
        if self.image[0]:
            h2, a2 = field(self.mirror(self.p), x)
            h, a = h - h2, a - a2
        return h, a

    def of_core(self, x, mu):
        """Field of the magnetized core at points outside of it, or inside without the part of the wire [A/m]."""
        q = (self.g.answer(self.h, mu)[1] * self.g.area[:, None]).reshape(-1) / (4 * np.pi)
        h, y = np.zeros_like(x), self.g.x.reshape(-1, 3)
        for s in (y, self.mirror(y)) if self.image[0] else (y,):
            for i in range(0, len(x), 400):
                r = x[i:i + 400, None] - s[None]
                d2 = np.einsum("ijk,ijk->ij", r, r)
                h[i:i + 400] += np.einsum("ijk,ij->ik", r, q / (d2 * np.sqrt(d2)))
        return h

    def henry(self, mu):
        return self.air + self.g.linkage(self.h, self.a, mu)

    def loss(self, mix, mu, f, i):
        """Loss of the wire and of the core [W] at i ampere rms and f hertz."""
        od, i_d, h = t3.CORES[self.core]
        nr, na, nw = max(round((od - i_d) / 1.6), 3), max(round(h / 0.8), 3), 48
        rho, z, w = np.meshgrid(i_d / 2 + (np.arange(nr) + 0.5) * (od - i_d) / 2 / nr,
                                (np.arange(na) + 0.5) * h / na - h / 2, np.arange(nw) * 360 / nw, indexing="ij")
        x = around(np.stack([rho, z, w], -1).reshape(-1, 3))
        b = np.linalg.norm(self.of_wire(x)[0] + self.of_core(x, mu), axis=1) * MU0 * mu * math.sqrt(2) * i * 1e4
        cm3 = rho.reshape(-1) / rho.sum() * SECTION[self.core] * math.pi * (od + i_d) / 2 * 1e-3
        p = f / (LOSS[0] / b ** 3 + LOSS[1] / b ** 2.3 + LOSS[2] / b ** 1.65) + EDDY[mix] * b * b * f * f
        # The current runs in the skin of the wire; a field across the wire adds eddy currents in the same skin (the
        # proximity effect), damped where the turns stand close, as in Medhurst's measured coils.
        delta, dm = math.sqrt(RHO / (math.pi * f * MU0)), self.d * 1e-3
        mid, t = (self.wire[1:] + self.wire[:-1]) / 2, np.diff(self.wire, axis=0)
        ell = np.linalg.norm(t, axis=1)
        t /= ell[:, None]
        k = self.of_wire(mid, self.r)[0] + self.of_core(mid, mu)
        k = 2 * (math.pi * dm) ** 2 * (np.einsum("ij,ij->i", k, k) - np.einsum("ij,ij->i", k, t) ** 2)
        ohm = RHO / (math.pi * dm * delta) / (1 - math.exp(-dm / 4 / delta))
        return ohm * i * i * float(np.sum((1 + k / (1 + k / 4)) * ell)), float(np.sum(p * cm3)) * 1e-3


def wound(core, n, d, cover, on_board=True, size=SIZE, per=PER_TURN, loose=0.0):
    """n turns of wire d [mm] over the angle cover [°] opposite the pads: from a pad up to the rim, along it to the
    winding, and back the same way on the other side; a T106 lies on the ground plane if it is on the board. loose: how
    much further the wire stands off the core [mm]."""
    off = stand_off(d) + loose
    od, _, h = t3.CORES[core]
    beta, r, q = pad_angle(core, d), od / 2 + off, turn(core, off, per)
    a0, a1 = 180 - cover / 2, 180 + cover / 2
    rim = lambda x, y: [(r, 0.0, w) for w in np.linspace(x, y, max(int((y - x) / 6), 1) + 1)[:-1]] if y > x + 1e-9 else []
    pts = rim(beta, a0) + [(*q[j], a0 + cover * (k + j / per) / n) for k in range(n) for j in range(per)]
    p = around(np.array(pts + rim(a1, 360 - beta) + [(r, 0.0, 360 - beta)]))
    down = p[[0, -1]].copy()
    board = -(h / 2 + off + overall(d) / 2 + 0.05)      # the bottom turns lie on the solder mask over the copper
    if core in t3.LYING:
        down[:, 2] = board * 1e-3
    else:
        down[:, 1] = -(od / 2 + t3.LIFT) * 1e-3
    p = np.vstack([down[0], p, down[1], down[0]])
    return Coil(core, p, d, board if on_board and core in t3.LYING else None, size)


def test_winding(core, n, d):
    """The winding with which the data sheet measures: spread evenly over the whole core."""
    q = np.tile(turn(core, stand_off(d), PER_TURN), (n, 1))
    p = around(np.column_stack([q, np.arange(len(q)) * 360 / len(q)]))
    return Coil(core, np.vstack([p, p[:1]]), d, closed=True)


def permeability(mix):
    """The permeability with which the test winding of the data sheet gives A_L -5 %, A_L and A_L +5 %."""
    al, n, d = AL[mix]
    c, mu = test_winding(mix.split("-")[0], n, d), np.linspace(2.5, 13, 5)
    fit = np.polyfit([c.henry(m) / n ** 2 * 1e9 for m in mu], mu, 3)
    return [float(np.polyval(fit, al * k)) for k in AL_TOL]


# --------------------------------------------------------------------------- the windings of the boards
def wire_for(core, n):
    """Wire of a winding [mm]: as thick as leaves room to push the turns together and fits the holes of the pads (1.0 mm,
    1.2 mm under a T106), and few sizes in all."""
    return {"T37": 0.4 if n > 17 else 0.5, "T50": 0.5, "T68": 0.7, "T106": 1.0}[core]


# How far above the design a core with the largest A_L may stay when its winding is spread as wide as it goes. The power
# of the class E stage hangs on its series inductor, which must be trimmed. The low-pass hardly feels it when its three
# coils, wound on cores of one lot, are all a few percent high.
ABOVE = {"class E network": 1.02, "low-pass": 1.06}


def values(sheet):
    """{reference: value} of the symbols on a sheet of a KiCad schematic. Read from the file itself: design.py would need
    KiCad's symbol library, which the machine of the CI does not have."""
    import kisch
    out = {}
    for s in kisch.find(kisch.parse(sheet.read_text(encoding="utf-8")), "symbol"):
        prop = {p[1]: p[2] for p in kisch.find(s, "property")}
        out[prop["Reference"]] = prop["Value"]
    return out


def positions():
    """The inductors of both boards that have a value to meet: board, parts, band, use, core with mix, turns in the
    schematic, inductance of the design [nH], turns from A_L times turns squared, current at full power [A rms]."""
    import boards
    import pa25
    amps = json.loads((ROOT / "sim" / "pa" / "results" / "parts25.json").read_text(encoding="utf-8"))
    out = []
    for name in boards.NAMES:
        prj = boards.Board(name).prj
        val = values(prj / "pa_net.kicad_sch") | values(prj / "lowpass.kicad_sch")
        for i, (band, b) in enumerate(BANDS.items()):
            ls = pa25.NET[pa25.BEST][band][2] if name == "25w" else b.l_s * 1e9
            for refs, use, role, l_nh in ((f"L11{i}1", "class E network", "series L", ls),
                                          (f"L12{i}1, L12{i}3", "low-pass", "L2", b.lpf[1] * 1e9),
                                          (f"L12{i}2", "low-pass", "L4", b.lpf[3] * 1e9)):
                core, mix, n, _ = t3.winding(val[refs[:5]])
                a = amps[band]["parts"][role]["i_rms_A"]            # 25 W; the 5 W board has the same low-pass, and its
                if name == "5w":                                    # stage works into 16.6 ohm (sim/pa/README.md)
                    a = math.sqrt(5 / 16.6) if role == "series L" else a / math.sqrt(5)
                out.append(dict(board=name, refs=refs, band=band, use=use, mix=f"{core}-{mix}", schematic=n,
                                target=round(l_nh, 1), al_turns=round(math.sqrt(l_nh / AL[f"{core}-{mix}"][0])),
                                amps=round(a, 2)))
    return out


def _job(a):
    mix, n, d, cover, mus, on_board, *loose = a
    c = wound(mix.split("-")[0], n, d, cover, on_board, loose=loose[0] if loose else 0.0)
    return [c.henry(m) * 1e9 for m in mus]


def _heat(a):
    mix, n, d, cover, mu, f, amps = a
    core, m = mix.split("-")
    return wound(core, n, d, cover).loss(m, mu, f, amps)


def smooth(cover, l_nh):
    """The inductance between the computed angles: a cubic of the logarithms, good to 0.1 %."""
    x = np.linspace(cover[0], cover[-1], 200)
    return x, np.exp(np.polyval(np.polyfit(np.log(cover), np.log(l_nh), 3), np.log(x)))


def simulate(pool):
    pos = positions()
    mixes = sorted({p["mix"] for p in pos})
    mu = dict(zip(mixes, pool.map(permeability, mixes, chunksize=1)))
    todo = {}
    for p in pos:                                       # spread evenly: up to three turns fewer than from A_L
        core = p["mix"].split("-")[0]
        for n in range(max(p["al_turns"] - 3, 1), p["al_turns"] + 1):
            d = wire_for(core, n)
            todo[p["mix"], n] = (p["mix"], n, d, widest(core, d), mu[p["mix"]], True)
    even = dict(zip(todo, pool.map(_job, todo.values(), chunksize=1)))
    for p in pos:
        core, n = p["mix"].split("-")[0], p["al_turns"]
        p["al_even"] = [round(x, 1) for x in even[p["mix"], n]]
        # as many turns as leave a core with the largest A_L no further above the design than ABOVE
        while n > 1 and even[p["mix"], n][2] > ABOVE[p["use"]] * p["target"]:
            n -= 1
        p["turns"], p["wire"] = n, wire_for(core, n)
        p["widest"], p["tightest"] = round(widest(core, p["wire"]), 1), round(tightest(core, n, p["wire"]), 1)
    curves = {(p["mix"], p["turns"]): [(p["mix"], p["turns"], p["wire"], c, mu[p["mix"]], True) for c in np.linspace(
        max(p["tightest"], 0.3 * p["widest"]), p["widest"], 5)] for p in pos}
    got = iter(pool.map(_job, [j for c in curves.values() for j in c], chunksize=1))
    curves = {k: ([j[3] for j in c], np.array([next(got) for _ in c])) for k, c in curves.items()}
    for p in pos:
        cover, l_nh = curves[p["mix"], p["turns"]]
        p["cover"], p["L"] = [round(c, 1) for c in cover], np.round(l_nh, 1).tolist()
        # the angle that gives the design, for each A_L: as wide as it goes if the coil stays above it
        p["at_target"] = [round(float(np.interp(p["target"], y[::-1], x[::-1]))) for x, y in (
            smooth(cover, k) for k in l_nh.T)]
        c = wound(p["mix"].split("-")[0], p["turns"], p["wire"], p["at_target"][1])
        p["wire_mm"] = 5 * math.ceil((np.sum(np.linalg.norm(np.diff(c.wire, axis=0), axis=1)) * 1e3 + 40) / 5)
    here = lambda p: (p["mix"], p["turns"], p["wire"], p["at_target"][1])
    air = pool.map(_job, [(*here(p), mu[p["mix"]][1:2], on) for p in pos for on in (True, False)], chunksize=1)
    least = pool.map(_job, [(p["mix"], p["turns"], p["wire"], p["widest"], mu[p["mix"]], False) for p in pos],
                     chunksize=1)
    heat = pool.map(_heat, [(*here(p), mu[p["mix"]][1], BANDS[p["band"]].hi, p["amps"]) for p in pos], chunksize=1)
    for p, on, off, even_, w in zip(pos, air[::2], air[1::2], least, heat):
        p["in_air"] = round(p["target"] * off[0] / on[0], 1)        # what a meter reads before it stands on the board
        p["even_in_air"] = [round(x, 1) for x in even_]
        p["loss_W"] = [round(x, 2) for x in w]
        p["Q"] = round(2e-9 * math.pi * BANDS[p["band"]].hi * p["target"] * p["amps"] ** 2 / sum(w))
    return dict(permeability={m: [round(x, 2) for x in v] for m, v in mu.items()}, positions=pos)


# --------------------------------------------------------------------------- coupling from coil to coil
def mutual(a, b, t, mu_a, mu_b, turn=0):
    """Mutual inductance [H] of two wound cores, b moved by t [m] against a and turned about the vertical of a standing
    core [°]; over the ground plane if they lie on it. The second reflection between the cores is left out."""
    c, s = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    r = np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    to_b = (a.of_wire(b.g.x.reshape(-1, 3) @ r.T + t)[0] @ r).reshape(b.g.x.shape)
    x = (a.g.x.reshape(-1, 3) - t) @ r
    to_a = ((b.of_wire(x)[0] + b.of_core(x, mu_b)) @ r.T).reshape(a.g.x.shape)
    if a.image[0]:
        air = flux(a.wire, b.wire + t) - flux(a.mirror(a.wire), b.wire + t)
    else:
        air = flux(a.p, b.p @ r.T + t)
    return air + b.g.linkage(b.h, b.a, mu_b, to_b) + a.g.linkage(a.h, a.a, mu_a, to_a)


def _pair(a):
    """Coupling factor of two coils (mix, turns, wire, angle, permeability), the second t [mm] away from the first and
    turned [°]."""
    coils, t, turn = a[:2], np.array(a[2]) * 1e-3, a[3]
    lie = coils[0][0].split("-")[0] in t3.LYING         # far apart: coarser panels do
    x, y = (wound(c[0].split("-")[0], *c[1:4], size=0.9 if lie else SIZE, per=24) for c in coils)
    mu = coils[0][4], coils[1][4]
    return mutual(x, y, t, *mu, turn) / math.sqrt(x.henry(mu[0]) * y.henry(mu[1]))


def _there_and_back(a):
    u, v, t, turn = a
    w = math.radians(turn)
    back = (-(t[0] * math.cos(w) - t[2] * math.sin(w)), 0, -(t[0] * math.sin(w) + t[2] * math.cos(w)))
    return _pair(a), _pair((v, u, back, -turn))


# How the coils stand on the boards: from the first to the second [mm], beside it in its plane and along its axis, and
# how far the second is turned. In the low-pass of the 25 W board the three stand behind each other on one axis, the
# middle one turned round; on the 5 W board in one plane, the middle one across.
BANK = {"25w": (((0, 0, 22.04), 0), {"T68": ((0, 0, 11.02), 180)}),
        "5w": (None, {"T50": ((11.79, 0, 0), 90), "T37": ((9.38, 0, 0), 90)})}
LANES = [("25w", "L1111", "L1101", (30.5, 0, 0)), ("25w", "L1101", "L1131", (30.5, 0, 0)),
         ("25w", "L1131", "L1121", (30.5, 0, 0)), ("5w", "L1121", "L1101", (0, 0, 7.85)),
         ("5w", "L1131", "L1121", (12, 0, 10.42)), ("5w", "L1101", "L1111", (-22, 0, 9.6))]


def coupling(pool, res):
    """Coupling factors: the series inductors of neighbouring bands; in every low-pass the outer two coils and each of
    them with the middle one, as wide as the design wants them and pushed together as for an A_L -5 %."""
    at = {(p["board"], r): p for p in res["positions"] for r in p["refs"].split(", ")}
    todo, out = [], []

    def add(what, board, a, b, t, turn, i=1):
        u, v = at[board, a], at[board, b]
        out.append(dict(board=board, what=what, refs=f"{a} and {b}", cover=[u["at_target"][i], v["at_target"][i]]))
        todo.append((*((p["mix"], p["turns"], p["wire"], p["at_target"][i], res["permeability"][p["mix"]][1])
                       for p in (u, v)), t, turn))
    for board, a, b, t in LANES:
        add("bands", board, a, b, t, 0)
    for (board, a), p in at.items():
        if p["use"] == "low-pass" and a.endswith("1"):
            outer, near = BANK[board]
            t, turn = near[p["mix"].split("-")[0]]
            for i in (1, 0):
                add("neighbours", board, a, a[:-1] + "2", t, turn, i)
                add("outer", board, a, a[:-1] + "3", *(outer or ((2 * t[0], 0, 0), 0)), i)
    for o, k in zip(out, pool.map(_pair, todo, chunksize=1)):
        o["k"] = round(k, 5)
    return out


# --------------------------------------------------------------------------- what an inductance off its value does
def low_pass(coupled):
    """Loss [dB] and SWR at the input of the low-pass, the worst in each band, with its three coils off their values.
    And the highest harmonic at the antenna [dBc], without and with the largest coupling of either board (coupling()),
    of the worse sign."""
    import dataclasses
    import itertools
    sys.path.insert(0, str(ROOT / "sim" / "filters"))
    import filters
    cases = {"as designed": [(0, 0, 0)], "all three 5 % high": [(5, 5, 5)],
             "each within 2 %": list(itertools.product((-2, 0, 2), repeat=3)),
             "each within 5 %": list(itertools.product((-5, 0, 5), repeat=3))}
    out = []
    for band, b in BANDS.items():
        w, r = 2 * np.pi * np.linspace(b.lo, b.hi, 21), {}
        for name, cs in cases.items():
            worst = []
            for c in cs:
                v = list(b.lpf)
                for i, x in zip((1, 3, 5), c):
                    v[i] *= 1 + x / 100
                m = filters.lowpass(dataclasses.replace(b, lpf=tuple(v)), w)
                z = (m[0, 0] * 50 + m[0, 1]) / (m[1, 0] * 50 + m[1, 1])
                g = np.abs((z - 50) / (z + 50))
                worst.append((-filters.db(filters.s21(m)).min(), ((1 + g) / (1 - g)).max()))
            r[name] = [round(float(x), 2) for x in np.max(worst, axis=0)]
        k = {x: max(abs(c["k"]) for c in coupled if c["what"] == x and c["refs"][3] == f"{len(out)}") for x in (
            "outer", "neighbours")}
        level = lambda *ks: max(filters.worst_harmonic(b, lambda f: filters.tx_coupled(b, f, *ks), h) for h in (2, 3))
        r["dBc"] = [round(float(level(0, 0)), 1), round(float(max(level(i * k["outer"], j * k["neighbours"])
                                                                  for i in (1, -1) for j in (1, -1))), 1)]
        out.append(dict(band=band, **r))
    return out


CASES = ("design", "3 % less", "3 % more", "turns from A_L")       # the series inductor of a stage


def _stage(a):
    """Output power [W] and efficiency of a stage at V_ENV = 11 V, for all pairs of the frequencies f and the series
    inductances l_nh."""
    board, band, f, l_nh = a
    if board == "25w":
        import pa25
        step = pa25.steps(pa25.BEST) if band != "80m" else {}       # 80 m: half as fine, the same to 0.3 %
        r = pa25.solve(pa25.BEST, band, [dict(f=x, ls=y * 1e-9) for x in f for y in l_nh], **step)
    else:
        import dataclasses
        import classe
        st = dataclasses.replace(classe.band_stage(BANDS[band], f[0]), l_s=np.array(l_nh) * 1e-9)
        r = classe.simulate(st, np.full(len(l_nh), 11.0), cycles=int(max(60, 6e-6 * f[0])), steps=400)[0]
    return np.array([r["p_out"], r["eff"]]).reshape(2, len(f), len(l_nh))


def power(pool, res):
    """The stages of both boards at the edges and in the middle of each band. dB: the power against the rated one, as the
    firmware's cal sweep shows it (firmware/osw/src/app/txcal.c)."""
    todo, out = [], []
    for p in res["positions"]:
        if p["use"] == "class E network":
            rated = int(p["board"][:-1])
            b, l_nh = BANDS[p["band"]], [p["target"] * x for x in (1, 0.97, 1.03)] + [p["al_even"][1]]
            f = [b.lo, (b.lo + b.hi) / 2, b.hi]
            lim = json.loads((ROOT / "sim" / "pa" / "results" / f"limits{rated}.json").read_text(encoding="utf-8"))
            v = lim["supply"]["bands"][p["band"]][f"v_env_{rated}W"]    # but for the top of 10 m on the 25 W board
            t = lim["bands"][p["band"]]["table"]
            v = [round(float(np.interp(x / 1e6, t["f_MHz"], t.get("v_env_rated", [v] * 3))), 2) for x in f]
            out.append(dict(board=p["board"], band=p["band"], MHz=[round(x / 1e6, 2) for x in f], rated_W=rated,
                            v_rated=v))
            todo += [(p["board"], p["band"], x, l_nh) for x in ([f] if rated == 25 else [[x] for x in f])]
    # the long runs first: 80 m of the 25 W board, then the 5 W board from the highest frequency down
    order = sorted(range(len(todo)), key=lambda i: (todo[i][:2] != ("25w", "80m"), todo[i][0] == "25w", -todo[i][2][0]))
    got = dict(zip(order, pool.map(_stage, [todo[i] for i in order], chunksize=1)))
    for o in out:
        x = np.concatenate([got[i] for i, j in enumerate(todo) if j[:2] == (o["board"], o["band"])], axis=1)
        db = 10 * np.log10(x[0] / o["rated_W"] * (np.array(o["v_rated"])[:, None] / 11) ** 2)
        o["cases"] = {c: dict(W=np.round(x[0, :, i], 1).tolist(), dB=np.round(db[:, i], 1).tolist(),
                              percent=np.round(100 * x[1, :, i]).astype(int).tolist()) for i, c in enumerate(CASES)}
    return out


# --------------------------------------------------------------------------- checks
# QRP Labs (Hans Summers), "Evaluation of competitor-produced equivalents of Micrometals powdered iron toroidal cores",
# January 2014, https://qrp-labs.com/images/lpfkit/toroid.pdf: T37-6, 0.32 mm wire over 75 % of the core. 11 turns: the
# mean of ten cores (427 ± 10 nH); the others read from its graph (one core, a turn taken off at a time).
QRP_LABS = {10: 360, 11: 427, 12: 485, 13: 575, 14: 670, 15: 765, 16: 885, 18: 1100, 19: 1225, 20: 1330, 21: 1500,
            22: 1635, 23: 1760, 24: 1900, 25: 2010}
# Klaus Solbach, DK3BA, "Measuring and understanding RF coils using a VNA", University of Duisburg-Essen, March 2024:
# 6 turns on a T106-2, 1.01 µH at 3 MHz. Angles of the turns on the rim from its figure 1, wire about 0.8 mm.
DK3BA = (6, 0.8, (36.8, 19.2, 7.2, -3.1, -16.2, -28.8), 1010.0)


def dk3ba():
    """DK3BA's coil: the ends of its wire come out of the hole to the cable in the middle of the ring."""
    n, d, rim, _ = DK3BA
    per, x = 48, np.arange(1, n + 1)
    q, pts = turn("T106", stand_off(d), per), [(0.0, 0.0, 0.0)]
    for k in range(n * per + 1):
        u = 0.5 + k / per                               # starts and ends in the hole; the k-th pass of the rim at u = k
        w = np.interp(u, x, rim) + min(u - 1, 0) * (rim[1] - rim[0]) + max(u - n, 0) * (rim[-1] - rim[-2])
        pts.append((*q[round(u * per) % per], w))
    p = around(np.array(pts + [(0.0, 0.0, 0.0)]))
    return Coil("T106", p, d, closed=True).henry(permeability("T106-2")[1]) * 1e9


def _q(mix):
    n, d, mhz, _ = Q_LEAST[mix]
    core, m = mix.split("-")
    return 2e6 * math.pi * mhz * AL[mix][0] * n * n * 1e-15 / sum(
        test_winding(core, n, d).loss(m, permeability(mix)[1], mhz * 1e6, 1e-3))


def _fine(a):
    core, n, d, cover, mu, kw = a
    return wound(core, n, d, cover, **kw).henry(mu) * 1e9


def check(pool):
    ok = True

    def line(what, got, want, tol, unit=" nH"):
        nonlocal ok
        dev = got / want - 1
        ok &= abs(dev) <= tol
        print(f"{'ok  ' if abs(dev) <= tol else 'FAIL'} {what}: {got:.4g}{unit}, expected {want:.4g} "
              f"({100 * dev:+.1f} %)")
    # the schematics take their turns from the results: neither may change without the other
    kept = {(p["board"], p["refs"]): (p["mix"], p["target"], p["turns"])
            for p in json.loads((OUT / "toroids.json").read_text(encoding="utf-8"))["positions"]}
    pos = positions()
    off = [p for p in pos if kept.get((p["board"], p["refs"])) != (p["mix"], p["target"], p["schematic"])]
    for p in off:
        print(f"FAIL {p['board']} {p['refs']}: {p['schematic']} turns on {p['mix']} for {p['target']} nH in the schematic, "
              f"results/toroids.json has {kept.get((p['board'], p['refs']))}")
    ok &= not off
    print(f"{'FAIL' if off else 'ok  '} {len(pos) - len(off)} of {len(pos)} windings of both schematics as in "
          "results/toroids.json")
    q = pool.map_async(_q, Q_LEAST, chunksize=1)
    dk = pool.apply_async(dk3ba)
    r, w, t = 10.5e-3, 0.5e-3, np.linspace(0, 2 * np.pi, 361)
    loop = np.stack([r * np.cos(t), r * np.sin(t), 0 * t], 1)
    line("a ring of wire in air", flux(loop, loop, w) * 1e9, MU0 * r * (math.log(8 * r / w) - 2) * 1e9, 0.005)
    # at a high permeability all of the flux runs in the core, wherever the turns are
    od, i_d, h = t3.CORES["T50"]
    x = np.linspace(i_d / 2, od / 2, 20001)
    c, x = corner("T50"), (x[1:] + x[:-1]) / 2
    s = np.minimum(x - i_d / 2, od / 2 - x)
    y = np.where(s < c, h - 2 * (c - np.sqrt(np.maximum(c * c - (c - s) ** 2, 0))), h)
    want = 2e-7 * 2000 * np.sum(y / x) * (x[1] - x[0]) * 1e-3 * 30 ** 2 * 1e9
    jobs = [("T50-2", 30, 0.4, cover, [2000.0], False) for cover in (300, 200)]
    for j, l_nh in zip(jobs, pool.map(_job, jobs)):
        line(f"permeability 2000, 30 turns over {j[3]}°, against the ring's formula", l_nh[0], want, 0.02)
    mu = {m: v[1] for m, v in zip(("T37-6", "T68-6", "T106-17"), pool.map(permeability, ["T37-6", "T68-6", "T106-17"]))}
    a, b, c, d = pool.map(_fine, [(core, n, d, w, m, kw) for core, n, d, w, m in (("T68", 8, 0.7, 250, mu["T68-6"]), (
        "T106", 2, 1.0, 215, mu["T106-17"])) for kw in ({}, dict(size=0.25, per=48))], chunksize=1)
    line("8 turns on a T68-6: panels of 0.5 mm against 0.25 mm", a, b, 0.005)
    line("2 turns on a T106-17, over the ground plane: the same", c, d, 0.005)
    pairs = [(("T68-6", 8, 0.7, 200, mu["T68-6"]), ("T68-6", 7, 0.7, 240, mu["T68-6"]), (4, 0, 11), 160),
             (("T106-17", 2, 1.0, 220, mu["T106-17"]), ("T106-17", 3, 1.0, 280, mu["T106-17"]), (30.5, 0, 0), 0)]
    for (a, b, *_), (k, back) in zip(pairs, pool.map(_there_and_back, pairs)):
        line(f"coupling of {a[1]} and {b[1]} turns on {a[0]} (k = {k:.4f}), there and back", back / k, 1.0, 0.02, "")
    # the measured ones: a core's own A_L is known to 5 % only
    jobs, dev = [("T37-6", n, 0.32, 270, [mu["T37-6"]], False) for n in QRP_LABS], []
    for n, l_nh in zip(QRP_LABS, pool.map(_job, jobs, chunksize=1)):
        line(f"QRP Labs, T37-6, {n} turns over 270°, measured", l_nh[0], QRP_LABS[n], 0.05)
        dev.append(l_nh[0] / QRP_LABS[n] - 1)
    al = np.mean([AL["T37-6"][0] * n * n / x - 1 for n, x in QRP_LABS.items()])
    print(f"     on average {100 * np.mean(dev):+.1f} %; A_L times turns squared: {100 * al:+.1f} %")
    line("DK3BA, T106-2, 6 turns over 79°, measured", dk.get(), DK3BA[3], 0.05)
    print("     A_L times turns squared: 486 nH")
    # the loss: the data sheet gives the least Q that a core must reach
    for mix, got in zip(Q_LEAST, q.get()):
        n, d, mhz, least = Q_LEAST[mix]
        line(f"Q of {n} turns of {d} mm on {mix} at {mhz} MHz, against the least of the data sheet", got, least, 0.4, "")
    return ok


# --------------------------------------------------------------------------- output
BOARDS = (("5w", "5 W board"), ("25w", "25 W board"))


def value(l_nh):
    return f"{l_nh / 1000:.2f} µH" if l_nh >= 999.5 else f"{l_nh:.3g} nH"


def table(res):
    """The tables of README.md (first) and of hardware/WINDING.md, and the numbers behind the text."""
    triple = lambda v, form="+.1f": " / ".join(f"{x + 0.0:{form}}".replace("-", "−").replace("+0.0", "0.0") for x in v)
    part = lambda p: f"| {p['band'][:-1]} m | {p['refs']} | {p['mix']} "
    for board, name in BOARDS:
        print(f"\n{name}\n\n| Band | Part | Core | Design | Turns from A_L | they give at least | Turns | "
              "they give | Wire + core at full power | Q |\n|" + "---|" * 10)
        for p in (p for p in res["positions"] if p["board"] == board):
            off = lambda x: f"{round(100 * (x / p['target'] - 1)):+d} %".replace("-", "−").replace("+0", "0")
            print(f"{part(p)}| {value(p['target'])} | {p['al_turns']} | {value(p['al_even'][1])}, {off(p['al_even'][1])} "
                  f"| {p['turns']} | {off(p['L'][-1][1])} to {off(p['L'][0][1])} "
                  f"| {p['loss_W'][0]:.2f} + {p['loss_W'][1]:.2f} W | {p['Q']} |")
    for board, name in BOARDS:
        print(f"\n{name}, winding guide\n\n| Band | Part | Core | Turns | Wire, length to cut | It must read | "
              "Spread evenly it reads | Then it covers about |\n|" + "---|" * 8)
        for p in (p for p in res["positions"] if p["board"] == board):
            at, even = p["at_target"], p["even_in_air"]
            print(f"{part(p)}| {p['turns']} | {p['wire']} mm, {p['wire_mm']} mm | {value(p['in_air'])} "
                  f"| {value(even[0])} to {value(even[2])} | {at[1]}° ({at[0]}–{at[2]}°) |")
    for p in res["positions"]:
        if p["turns"] != p["schematic"]:
            print(f"{p['board']} {p['refs']}: {p['schematic']} turns in the schematic, {p['turns']} here")
    if "power" in res:
        print("\n| Board | Band | Case | Power at 11 V: lower edge, middle, upper edge | cal sweep | Efficiency |\n|"
              + "---|" * 6)
        for c in res["power"]:
            for k, v in c["cases"].items():
                print(f"| {c['board']} | {c['band']} | {k} | {triple(v['W'], '.1f')} W | {triple(v['dB'])} dB | "
                      f"{triple(v['percent'], '.0f')} % |")
    for c in res["low_pass"]:
        print(f"low-pass {c['band']}, loss and SWR at the input up to: " + "; ".join(
            f"{k} {v[0]:.2f} dB, {v[1]:.2f}" for k, v in c.items() if k not in ("band", "dBc"))
            + f"; harmonics {c['dBc'][0]} dBc, {c['dBc'][1]} dBc with the coupling")
    for c in res["coupling"]:
        print(f"coupling {c['board']} {c['what']} {c['refs']}, over {c['cover'][0]:.0f}° and {c['cover'][1]:.0f}°: "
              f"k = {c['k']:+.5f}")


def picture(plt, res):
    """The windings to scale: L1231 of the 25 W board spread evenly and pushed together, and T901 with the sense in which
    its secondary must be wound."""
    ink, ink2, copper, pale = "#191919", "#666666", "#b8682f", "#dfb692"
    p = next(p for p in res["positions"] if p["board"] == "25w" and p["refs"].startswith("L1231"))
    fig, axs = plt.subplots(1, 3, figsize=(13, 5.0), gridspec_kw=dict(wspace=0.04))
    half = 12.6
    for ax in axs:
        ax.set(xlim=(-half, half), ylim=(-15.2, 12.2), aspect="equal")
        ax.axis("off")
    fig.canvas.draw()
    scale = axs[0].get_window_extent().width / (2 * half) * 72 / fig.dpi          # points per mm
    circle = lambda r, a, b: r * np.array([np.sin(np.radians(np.linspace(a, b, 181))),
                                           -np.cos(np.radians(np.linspace(a, b, 181)))])

    def core(ax, name, colour, zoom=1.0):
        od, i_d = (zoom * x for x in t3.CORES[name][:2])
        ax.fill(*np.hstack([circle(od / 2, 0, 360), circle(i_d / 2, 360, 0)]), color=colour, lw=0, zorder=2)
        floor = -(od / 2 + zoom * t3.LIFT)
        ax.plot([-10.5, 10.5], [floor, floor], color=ink2, lw=1.2, zorder=0.5)
        return floor

    def wire(ax, q, d):         # q: to the right, up, towards the viewer [mm]: solid in front, dashed behind the core
        front = (q[1:, 2] + q[:-1, 2]) / 2 > -1e-6
        cuts = [0, *(np.flatnonzero(np.diff(front)) + 1), len(front)]
        for i, j in zip(cuts, cuts[1:]):
            x, y, lw = q[i:j + 1, 0], q[i:j + 1, 1], d * scale
            if front[i]:
                ax.plot(x, y, color="white", lw=lw + 1.6, zorder=4, solid_capstyle="butt")
                ax.plot(x, y, color=copper, lw=lw, zorder=4.1, solid_capstyle="round")
            else:
                ax.plot(x, y, color=pale, lw=lw, zorder=1, solid_capstyle="round")
                ax.plot(x, y, color=copper, lw=1, ls=(0, (2, 2)), zorder=3)

    title = dict(loc="left", fontsize=11, fontweight="bold", color=ink)
    for ax, cover, l_nh, text in ((axs[0], p["widest"], p["L"][-1][1], "Spread evenly: the least"),
                                  (axs[1], p["at_target"][1], p["target"], "Pushed together: more")):
        core(ax, "T68", "#ecd98a")
        wire(ax, wound("T68", p["turns"], p["wire"], cover).wire * 1e3, p["wire"])
        ax.plot(*circle(10.7, 180 - cover / 2, 180 + cover / 2), color=ink2, lw=1, zorder=0.6)
        ax.text(0, 11.0, f"{cover:.0f}°", ha="center", va="bottom", fontsize=9.5, color=ink2)
        ax.text(0, 0, f"{l_nh:.0f} nH", ha="center", va="center", fontsize=13, fontweight="bold", color=ink)
        ax.set_title(text, **title)
    # T901 from the front edge of either board, where it is turned by 180°: pad 1 in front, pad 3 on the right
    ax, zoom, small = axs[2], 1.55, dict(fontsize=9, color=ink, va="top")
    floor = core(ax, "FT37", "#c9ccd2", zoom)
    q = np.array(t3.winding_path("FT37", 10, 0.3, t3.PITCH["FT37"], sense=-1))
    q = zoom * np.stack([-q[:, 0], q[:, 2] - t3.CORES["FT37"][0] / 2 - t3.LIFT, q[:, 1]], 1)[::-1]
    wire(ax, np.vstack([[q[0, 0], floor, 0], q, [q[-1, 0], floor, 0]]), 0.63)
    for colour, lw in ((ink2, zoom * scale + 1.6), ("#f4f4f1", zoom * scale)):
        ax.plot([0, 0], [floor - 1.6, 0], color=colour, lw=lw, solid_capstyle="round", zorder=6)
    ax.plot([0], [0], "o", ms=13, mfc="white", mec=ink, mew=1.4, zorder=7)
    ax.plot([0], [0], "x", ms=8, color=ink, mew=1.4, zorder=8)
    ax.text(q[0, 0] + 1.2, floor - 0.6, "pad 3: start", ha="left", **small)
    ax.text(q[-1, 0] - 1.2, floor - 0.6, "pad 4: end", ha="right", **small)
    ax.text(0, floor - 2.9, "pad 1: from the low-pass,\nthrough the core\nto pad 2 behind it", ha="center", **small)
    ax.set_title("T901, from the front edge of the board", **title)
    fig.savefig(OUT / "fig3_winding.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)


def plot(res):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    col = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac"]
    ink, ink2, grid, axis = "#191919", "#666666", "#e7e7e7", "#c2c2c2"
    plt.rcParams.update({
        "figure.dpi": 100, "savefig.dpi": 150, "font.size": 10, "font.family": "sans-serif", "text.color": ink,
        "axes.edgecolor": axis, "axes.labelcolor": ink2, "axes.titlecolor": ink, "axes.titlesize": 11,
        "axes.titleweight": "bold", "axes.titlelocation": "left", "axes.spines.top": False,
        "axes.spines.right": False, "axes.grid": True, "grid.color": grid, "grid.linewidth": 0.8,
        "xtick.color": ink2, "ytick.color": ink2, "legend.frameon": False, "legend.fontsize": 9,
        "legend.labelcolor": ink, "lines.linewidth": 2.0})
    dash, dot = dict(color=ink2, lw=1.5, ls=(0, (4, 2.7))), dict(ms=8, mec="white", mew=1.5)
    fig, (ax, bx) = plt.subplots(1, 2, figsize=(13, 4.6), gridspec_kw=dict(wspace=0.2))
    n, m = np.array(list(QRP_LABS)), np.array(res["qrp_labs"])
    ax.fill_between(n, 0.95 * m, 1.05 * m, color=col[0], alpha=0.12, lw=0, label="±5 %, the tolerance of A_L")
    ax.plot(n, m, color=col[0], label="model")
    ax.plot(n, [QRP_LABS[k] / (AL["T37-6"][0] * k * k) for k in QRP_LABS], "o", color=ink,
            label="measured (QRP Labs, 2014)", **dot)
    ax.axhline(1, **dash)
    ax.text(25, 0.992, "A_L × turns²", color=ink2, fontsize=9, ha="right", va="top")
    ax.set(ylim=(0.9, 1.35), title="The model against 15 measured windings", ylabel="inductance over A_L × turns²",
           xlabel="turns of 0.32 mm wire over 75 % of a T37-6")
    ax.legend(loc="upper right")
    seen = {(p["mix"], p["turns"]): p for p in res["positions"]}
    show = [k for k in (("T106-17", 2), ("T106-6", 3), ("T106-2", 6), ("T68-6", 8), ("T68-2", 20)) if k in seen]
    for c, (mix, k) in zip(col, show):
        p = seen[mix, k]
        x, y = smooth(p["cover"], np.array(p["L"])[:, 1])
        bx.plot(x, y / (AL[mix][0] * k * k), color=c, label=f"{k} turns on {mix}")
    bx.plot([79], [DK3BA[3] / (13.5 * 36)], "o", color=ink, zorder=5,
            label="measured: 6 turns, T106-2 (DK3BA)", **dot)
    bx.axhline(1, **dash)
    bx.text(336, 0.97, "A_L × turns²", color=ink2, fontsize=9, ha="right", va="top")
    bx.set(xlim=(60, 340), ylim=(0.6, 7.7), xlabel="angle of the core under the winding [°]",
           title="Few turns, or pushed together: above A_L × turns²")
    bx.legend(loc="upper right", ncols=2, columnspacing=1.2, handlelength=1.6)
    fig.savefig(OUT / "fig1_model.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)
    fig, axs = plt.subplots(1, 2, figsize=(13, 4.9), sharex=True, gridspec_kw=dict(wspace=0.55))
    for bx, (board, name) in zip(axs, BOARDS):
        pos = [p for p in res["positions"] if p["board"] == board][::-1]
        for i, p in enumerate(pos):
            t = p["target"]
            lo, hi = p["L"][-1][1] / t, min(p["L"][0][1] / t, 1.7)
            bx.plot([lo, hi], [i, i], color=col[0], lw=7, alpha=0.4, solid_capstyle="butt", zorder=2,
                    label="turns of the winding guide, from spread evenly to pushed together" if i == 0 else None)
            bx.plot([lo, lo], [i - 0.28, i + 0.28], color=col[0], lw=2.5, zorder=3)
            bx.plot([p["al_even"][1] / t], [i], "o", color=col[1], zorder=4,
                    label="turns from A_L × turns², spread evenly: the least they give" if i == 0 else None, **dot)
        bx.axvline(1, zorder=1, **dash)
        bx.set_yticks(range(len(pos)), [f"{p['band'][:-1]} m  {p['refs']}   {p['al_turns']} → {p['turns']} on {p['mix']}"
                                        for p in pos], fontsize=9)
        bx.set(xlim=(0.75, 1.72), ylim=(-0.7, len(pos) - 0.3), xlabel="inductance against the design value", title=name)
        bx.xaxis.set_major_formatter(lambda x, _: f"{100 * (x - 1):+.0f} %" if abs(x - 1) > 1e-9 else "design")
        bx.grid(axis="y", visible=False)
    fig.legend(*axs[0].get_legend_handles_labels(), loc="lower center", bbox_to_anchor=(0.5, -0.09), ncols=2)
    fig.savefig(OUT / "fig2_boards.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)
    picture(plt, res)


def one(pool, text, wire, loose):
    if not re.fullmatch(r"\s*T\d+-\d+\s+\d+t\s*", text) or text.split()[0] not in AL:
        sys.exit(f"{text!r}: a winding such as \"T68-6 8t\", on one of {', '.join(AL)}")
    core, mix, n, _ = t3.winding(text)
    mix, d = f"{core}-{mix}", wire or wire_for(core, n)
    mu, lo, hi = permeability(mix), tightest(core, n, d), widest(core, d)
    if lo > hi:
        sys.exit(f"{n} turns of {d} mm do not fit on a {core} in one layer: they need {lo:.0f}° in the hole")
    print(f"{n} turns of {d} mm on {mix}: A_L times turns squared = {AL[mix][0] * n * n:.4g} nH"
          + (f"; the wire {loose} mm further off the core" if loose else ""))
    cover = np.linspace(hi, max(lo, 0.2 * hi), 7)
    todo = [(mix, n, d, c, mu, on, loose) for c in cover for on in (False, True)]
    got = pool.map(_job, todo, chunksize=1)
    for c, l_nh, on in zip(cover, got[::2], got[1::2]):
        print(f"  over {c:3.0f}°: {l_nh[1]:7.1f} nH in air (A_L -5 %: {l_nh[0]:.1f}, +5 %: {l_nh[2]:.1f})"
              + (f", {on[1]:.1f} nH lying on the board" if core in t3.LYING else ""))


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("--check", action="store_true", help="the model against formulas, data sheets and measurements")
    ap.add_argument("--power", action="store_true", help="output power with the turns from A_L times turns squared")
    ap.add_argument("--plot", action="store_true", help="table and figures again from results/toroids.json")
    ap.add_argument("--one", metavar="WINDING", help='one winding, such as "T68-6 8t"')
    ap.add_argument("--wire", type=float, help="its wire [mm]")
    ap.add_argument("--loose", type=float, default=0.0, help="how much further than usual it stands off the core [mm]")
    ap.add_argument("--jobs", type=int, default=max((os.cpu_count() or 2) - 1, 1))
    a = ap.parse_args()
    t0, file = time.time(), OUT / "toroids.json"
    with Pool(a.jobs) as pool:
        if a.check:
            ok = check(pool)
            print(f"{'all checks passed' if ok else 'A CHECK FAILED'}, {time.time() - t0:.0f} s")
            sys.exit(0 if ok else 1)
        if a.one:
            return one(pool, a.one, a.wire, a.loose)
        if a.plot or a.power:
            res = json.loads(file.read_text(encoding="utf-8"))
            if a.power:
                res["power"] = power(pool, res)
        else:
            res = simulate(pool)
            res["coupling"] = coupling(pool, res)
            res["low_pass"] = low_pass(res["coupling"])
            mu = [res["permeability"]["T37-6"][1]]
            res["qrp_labs"] = [round(x[0] / (AL["T37-6"][0] * n * n), 4) for n, x in zip(QRP_LABS, pool.map(
                _job, [("T37-6", n, 0.32, 270, mu, False) for n in QRP_LABS], chunksize=1))]
    OUT.mkdir(exist_ok=True)
    file.write_text(json.dumps(res, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    table(res)
    plot(res)
    print(f"{time.time() - t0:.0f} s")
    return None


if __name__ == "__main__":
    main()
