"""Bending of the radio board, the 25 W and the 5 W one, when the encoder, a button or the touch of the display is
pressed or a cable pulls at a jack, the board screwed down at its mounting holes: on the bosses of the case, or on the
standoffs of the stack (docs/01 §5.3).

The board is a Kirchhoff plate of FR4, held at the holes. Finite elements: ACM rectangles (Adini-Clough-Melosh: w,
dw/dx and dw/dy at each corner, 12 degrees of freedom), solved by a banded Cholesky factorisation in numpy. The
outline, the holes and the controls come from the board file, so the script follows the layout.

Every case is solved twice: with the holes pinned (held at the centre of the hole, free to tilt: a loose screw, a
soft boss) and clamped (held flat over 5.5 × 5.5 mm, the face of an M3 hex standoff or of a boss of that size: a tight
screw). The real board lies between, nearer to clamped when the screws are tight.

Units: mm, N, MPa. Coordinates as on the board: from the rear-left corner, y towards the front edge.

    .venv/bin/python sim/mech/plate.py              # both boards, about 60 s: results.json and two figures each,
                                                    # in results/25w and results/5w
    .venv/bin/python sim/mech/plate.py --board 5w   # one of them
    .venv/bin/python sim/mech/plate.py --mesh 5     # coarser mesh, for the convergence check
"""
import argparse
import itertools
import json
import pathlib
import re
import time

import numpy as np

ROOT = pathlib.Path(__file__).resolve().parents[2]
OUT = pathlib.Path(__file__).resolve().parent / "results"

T = 1.6                                   # board thickness [mm]
E, NU = 20e3, 0.14                        # FR4: flexural modulus [MPa] and Poisson's ratio; the copper is left out
D = E * T ** 3 / (12 * (1 - NU ** 2))     # flexural rigidity [N mm]
DM = D * np.array([[1, NU, 0], [NU, 1, 0], [0, 0, (1 - NU) / 2]])
MESH = 2.5                                # element size [mm]
FACE = 5.5                                # M3 hex standoff across flats [mm]: the area a tight screw clamps
LOADS = {                                 # part: force [N], half width of the area it pushes on [mm], name; a part the
    # board does not have (the heat sink on the 5 W board) is left out
    "SW1001": (10.0, 6.0, "encoder"),     # a firm push on the knob; the pins and lugs spread it over 12 × 12 mm
    "SW1002": (5.0, 3.0, "button SW1002"),
    "SW1003": (5.0, 3.0, "button SW1003"),
    # a firm press on the touch right over a corner of the display: the force goes down that corner's standoff onto
    # the board, spread over its face. The display stands on H3, H5, H7 and H8; H3, H5 and H7 can stand on the case
    # as well, H8 holds only the display.
    "H7": (5.0, FACE / 2, "touch over H7"),
    "H8": (5.0, FACE / 2, "touch over H8"),
    "J901": (20.0, 5.0, "antenna jack"),   # a stiff coaxial cable, or the hand that plugs it: up or down
    "J1002": (10.0, 5.0, "microphone jack"),    # the same at the front, with its thin cable
    "MP805": (5.0, FACE / 2, "heat sink, front right"),     # a push on the heat sink over its spacer in the corner
}


def steps(*rows):
    """The holes added step by step: [(name of the case, all its holes, its short name)]."""
    out, holes = [], []
    for name, more, short in rows:
        holes = holes + more
        out.append((name, holes, short))
    return out


# The holes with a boss of the case under them (in the stack: a column of standoffs), added step by step up to all of
# them; then only those that belong to the board alone, with the display's standoffs hanging free of the case. H8 holds
# only the display on both boards.
CASES = {
    # 280 x 150 mm: H4 sits on the right edge between the low-pass bank and the networks. H9 beside the antenna jack,
    # H10 on the rear edge and H11 between low-pass bank and networks since 27 December 2026; H12 between the microphone
    # and the phones jack, H13 left of the heat sink and H14 in the corner right of it since 28 December (before, the
    # front spacers MP804 and MP805 of the heat sink were to stand on the case). The heat sink's stiffness is left out
    "25w": steps(("three corners and H4 on the right edge", ["H1", "H2", "H3", "H4"], "four holes"),
                 ("with H5 and H7 under the display", ["H5", "H7"], "six holes"),
                 ("with H6 in front of the encoder", ["H6"], "seven holes"),
                 ("with H9, H10 and H11 at the rear", ["H9", "H10", "H11"], "ten holes"),
                 ("with H12 and H13 at the front", ["H12", "H13"], "twelve holes"),
                 ("with H14 in the front right corner: all", ["H14"], "thirteen holes"))
    + [("all but the display's H3, H5 and H7", ["H1", "H2", "H4", "H6", "H9", "H10", "H11", "H12", "H13", "H14"],
        "the board's own ten")],
    # 225 x 120 mm: a hole in every corner; H9 on the rear edge and H10 between the two jacks since 28 December 2026
    "5w": steps(("four corners", ["H1", "H2", "H3", "H4"], "four holes"),
                ("with H5 and H7 under the display", ["H5", "H7"], "six holes"),
                ("with H6 in front of the encoder", ["H6"], "seven holes"),
                ("with H9 at the rear", ["H9"], "eight holes"),
                ("with H10 at the front: all", ["H10"], "nine holes"))
    + [("all but the display's H3, H5 and H7", ["H1", "H2", "H4", "H6", "H9", "H10"], "the board's own six")],
}


# ------------------------------------------------------------------------------------------------------- the board
def board(name):
    """Size of the outline and the positions of all footprints, in board coordinates, from the board file."""
    s = (ROOT / f"hardware/osw-{name}/osw.kicad_pcb").read_text(encoding="utf-8")
    ox, oy = map(float, re.search(r"\(aux_axis_origin ([\d.\-]+) ([\d.\-]+)\)", s).groups())
    pts = []
    for blk in re.findall(r"\n\t\(gr_(?:line|arc)\n(.*?)\n\t\)", s, re.S):
        if '(layer "Edge.Cuts")' in blk:
            pts += [(float(x), float(y)) for x, y in re.findall(r"\((?:start|mid|end) ([\d.\-]+) ([\d.\-]+)\)", blk)]
    xs, ys = zip(*pts)
    assert abs(min(xs) - ox) < 0.01 and abs(min(ys) - oy) < 0.01, "the outline does not start at the origin"
    parts = {}
    for blk in s.split("\n\t(footprint ")[1:]:
        ref = re.search(r'\(property "Reference" "([^"]+)"', blk).group(1)
        at = re.search(r"\n\t\t\(at ([\d.\-]+) ([\d.\-]+)", blk)
        parts[ref] = (round(float(at.group(1)) - ox, 3), round(float(at.group(2)) - oy, 3))
    return max(xs) - ox, max(ys) - oy, parts


# ------------------------------------------------------------------------------------------------------ the element
def basis(x, y):
    return np.array([1, x, y, x * x, x * y, y * y, x ** 3, x * x * y, x * y * y, y ** 3, x ** 3 * y, x * y ** 3])


def basis_dx(x, y):
    return np.array([0, 1, 0, 2 * x, y, 0, 3 * x * x, 2 * x * y, y * y, 0, 3 * x * x * y, y ** 3])


def basis_dy(x, y):
    return np.array([0, 0, 1, 0, x, 2 * y, 0, x * x, 2 * x * y, 3 * y * y, x ** 3, 3 * x * y * y])


def basis_curv(x, y):
    """Rows: w_xx, w_yy, 2 w_xy."""
    return np.array([[0, 0, 0, 2, 0, 0, 6 * x, 2 * y, 0, 0, 6 * x * y, 0],
                     [0, 0, 0, 0, 0, 2, 0, 0, 2 * x, 6 * y, 0, 6 * x * y],
                     [0, 0, 0, 0, 2, 0, 0, 4 * x, 4 * y, 0, 6 * x * x, 6 * y * y]], dtype=float)


_elements = {}


def element(a, b):
    """Stiffness matrix of an a × b rectangle; corner values in the order (0, 0), (a, 0), (a, b), (0, b)."""
    key = (round(a, 6), round(b, 6))
    if key not in _elements:
        corners = [(0, 0), (a, 0), (a, b), (0, b)]
        inv = np.linalg.inv(np.vstack([f(x, y) for x, y in corners for f in (basis, basis_dx, basis_dy)]))
        g, wt = np.polynomial.legendre.leggauss(3)          # exact for the quartic integrand
        k = np.zeros((12, 12))
        for (gi, wi), (gj, wj) in itertools.product(zip(g, wt), zip(g, wt)):
            bm = basis_curv((gi + 1) * a / 2, (gj + 1) * b / 2) @ inv
            k += bm.T @ DM @ bm * wi * wj * a * b / 4
        _elements[key] = k
    return _elements[key]


# --------------------------------------------------------------------------------------------- mesh and banded solve
def lines(length, special, step):
    """Grid lines about step apart; the special ones (holes, load centres) always, a regular one only if no special
    line is nearer than step / 3."""
    special = sorted({round(v, 3) for v in special})
    regular = np.linspace(0, length, int(round(length / step)) + 1)
    keep = [v for v in regular if min(abs(v - s) for s in special) >= step / 3]
    return np.array(sorted(set(np.round(keep, 3)) | set(special)))


class Plate:
    """Stiffness of the board on a rectangular grid; nodes numbered along y first, which keeps the band narrow."""

    def __init__(self, w, h, xs, ys):
        self.w, self.h, self.xs, self.ys = w, h, xs, ys
        nx, ny = len(xs), len(ys)
        self.n, self.band = 3 * nx * ny, 3 * ny + 5
        self.a = np.zeros((self.n, self.band + 1))           # lower band by rows: a[i, k] = K(i, i - k)
        for i in range(nx - 1):
            for j in range(ny - 1):
                k = element(xs[i + 1] - xs[i], ys[j + 1] - ys[j])
                dofs = np.array([self.dof(ii, jj) + d for ii, jj in ((i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1))
                                 for d in range(3)])
                r, c = np.meshgrid(dofs, dofs, indexing="ij")
                low = r >= c
                np.add.at(self.a, (r[low], (r - c)[low]), k[low])

    def dof(self, i, j):
        return 3 * (i * len(self.ys) + j)

    def node(self, x, y):
        i, j = int(np.argmin(abs(self.xs - x))), int(np.argmin(abs(self.ys - y)))
        assert abs(self.xs[i] - x) < 1e-6 and abs(self.ys[j] - y) < 1e-6, (x, y)
        return i, j

    def solve(self, fixed, loads):
        """Deflections for the load vectors (columns of loads) with the degrees of freedom in fixed held at zero."""
        a = self.a.copy()
        n, b = self.n, self.band
        for i in fixed:                                          # row and column to zero, diagonal to one
            a[i, 1:] = 0.0
            rows = np.arange(i + 1, min(n, i + b + 1))
            a[rows, rows - i] = 0.0
            a[i, 0] = 1.0
        f = loads.copy()
        f[fixed] = 0.0
        return backsub(cholesky(a), f)


def cholesky(a):
    """Banded Cholesky factor of the symmetric matrix in a (lower band by rows), column by column through a dense
    window that slides down the diagonal. Returns l by columns: l[j, r] = L(j + r, j)."""
    n, b = a.shape[0], a.shape[1] - 1
    win = np.zeros((b + 1, b + 1))
    for p in range(min(b + 1, n)):
        win[p, :p + 1] = a[p, p::-1]
    win = win + np.tril(win, -1).T
    out = np.zeros((n, b + 1))
    for j in range(n):
        d = np.sqrt(win[0, 0])
        col = win[1:, 0] / d
        out[j, 0], out[j, 1:] = d, col
        win[1:, 1:] -= np.outer(col, col)
        win[:-1, :-1] = win[1:, 1:]
        t = j + b + 1                                            # the row that enters the window: K(t, j+1 .. t)
        win[-1, :] = a[t, ::-1] if t < n else 0.0
        win[:, -1] = win[-1, :]
    return out


def backsub(l, f):
    n, b = l.shape[0], l.shape[1] - 1
    x = f.astype(float).copy()
    for j in range(n):
        x[j] /= l[j, 0]
        r = min(b, n - 1 - j)
        x[j + 1:j + 1 + r] -= np.outer(l[j, 1:1 + r], x[j])
    for j in range(n - 1, -1, -1):
        r = min(b, n - 1 - j)
        x[j] = (x[j] - l[j, 1:1 + r] @ x[j + 1:j + 1 + r]) / l[j, 0]
    return x


# --------------------------------------------------------------------------------------------------------- checks
def check(step):
    """Simply supported square plate with a point load in the middle: w = alpha P a^2 / D. The Navier series gives
    alpha = 0.01160 (Timoshenko and Woinowsky-Krieger, Theory of Plates and Shells, 1959)."""
    side = 100.0
    xs = ys = lines(side, [0, side / 2, side], step)
    p = Plate(side, side, xs, ys)
    fixed = []
    for i, j in itertools.product(range(len(xs)), range(len(ys))):
        if i in (0, len(xs) - 1):
            fixed += [p.dof(i, j), p.dof(i, j) + 2]              # w and the slope along the edge
        elif j in (0, len(ys) - 1):
            fixed += [p.dof(i, j), p.dof(i, j) + 1]
    f = np.zeros((p.n, 1))
    f[p.dof(*p.node(side / 2, side / 2)), 0] = 1.0
    w = p.solve(sorted(set(fixed)), f)[p.dof(*p.node(side / 2, side / 2)), 0]
    odd = np.arange(1, 4000, 2)
    m, k = np.meshgrid(odd, odd)
    return w * D / side ** 2, 4 / np.pi ** 4 * np.sum(1.0 / (m ** 2 + k ** 2) ** 2)


# ----------------------------------------------------------------------------------------------------------- main
def run(name, step):
    w, h, parts = board(name)
    refs = {r for _, holes, _ in CASES[name] for r in holes} | {r for r in LOADS if r.startswith("H")}
    holes = {r: parts[r] for r in sorted(refs, key=lambda r: int(r[1:]))}
    loads = {r: parts[r] for r in LOADS if r in parts}
    xs = lines(w, [0, w] + [p[0] + d for p in holes.values() for d in (-FACE / 2, 0, FACE / 2)]
               + [p[0] for p in loads.values()], step)
    ys = lines(h, [0, h] + [p[1] + d for p in holes.values() for d in (-FACE / 2, 0, FACE / 2)]
               + [p[1] for p in loads.values()], step)
    plate = Plate(w, h, xs, ys)
    f = np.zeros((plate.n, len(loads)))
    for col, (ref, (cx, cy)) in enumerate(loads.items()):
        force, half, _ = LOADS[ref]
        inside = [(i, j) for i, j in itertools.product(range(len(xs)), range(len(ys)))
                  if abs(xs[i] - cx) <= half + 1e-6 and abs(ys[j] - cy) <= half + 1e-6]
        for i, j in inside:                                      # the force shared by the nodes it pushes on
            f[plate.dof(i, j), col] = force / len(inside)
    print(f"{name}: board {w:g} × {h:g} mm, mesh {step:g} mm: {len(xs)} × {len(ys)} nodes, {plate.n} unknowns, "
          f"band {plate.band}, smallest element {min(np.diff(xs).min(), np.diff(ys).min()):.2f} mm")
    res, maps = {}, {}
    for case, refs, _ in CASES[name]:
        res[case] = {}
        for support in ("pinned", "clamped"):
            t0 = time.time()
            fixed = []
            for r in refs:
                hx, hy = holes[r]
                if support == "pinned":
                    fixed.append(plate.dof(*plate.node(hx, hy)))
                    continue
                for i, j in itertools.product(range(len(xs)), range(len(ys))):
                    if abs(xs[i] - hx) <= FACE / 2 + 1e-6 and abs(ys[j] - hy) <= FACE / 2 + 1e-6:
                        fixed += [plate.dof(i, j) + d for d in range(3)]
            u = plate.solve(fixed, f)
            for col, ref in enumerate(loads):
                res[case].setdefault(ref, {})[support] = round(float(u[plate.dof(*plate.node(*loads[ref])), col]), 4)
            maps[(case, support)] = [u[0::3, col].reshape(len(xs), len(ys)).T for col in range(len(loads))]
            print(f"  {case:40s} {support:8s} " + "  ".join(
                f"{LOADS[r][2]} {res[case][r][support]:.3f} mm" for r in loads) + f"   ({time.time() - t0:.1f} s)")
    return w, h, holes, loads, xs, ys, res, maps


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--board", choices=list(CASES), help="one board; without it both, one after the other")
    ap.add_argument("--mesh", type=float, default=MESH, help=f"element size in mm (default {MESH})")
    args = ap.parse_args()
    alpha, navier = check(args.mesh)
    print(f"check, simply supported square plate with a point load in the middle: alpha = {alpha:.5f}, "
          f"Navier series {navier:.5f} ({(alpha / navier - 1) * 100:+.2f} %)")
    for name in [args.board] if args.board else CASES:
        result = run(name, args.mesh)
        if args.mesh == MESH:
            save(name, alpha, navier, *result)


def save(name, alpha, navier, w, h, holes, loads, xs, ys, res, maps):
    (OUT / name).mkdir(parents=True, exist_ok=True)
    out = {"board_mm": [w, h], "thickness_mm": T, "flexural_modulus_MPa": E, "poisson": NU,
           "flexural_rigidity_Nmm": round(D, 1), "mesh_mm": MESH, "clamped_face_mm": FACE,
           "check": {"alpha_fem": round(alpha, 6), "alpha_navier": round(navier, 6)},
           "holes": holes, "loads": {r: {"at": loads[r], "force_N": LOADS[r][0], "area_mm": 2 * LOADS[r][1],
                                         "name": LOADS[r][2]} for r in loads},
           "cases": {c: {"holes": refs, "deflection_mm": res[c]} for c, refs, _ in CASES[name]}}
    (OUT / name / "results.json").write_text(json.dumps(out, indent=1, ensure_ascii=False) + "\n", encoding="utf-8")
    plot(name, w, h, holes, loads, xs, ys, res, maps)


# ---------------------------------------------------------------------------------------------------------- figures
def plot(name, w, h, holes, loads, xs, ys, res, maps):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    import matplotlib.ticker
    from matplotlib.colors import BoundaryNorm, LinearSegmentedColormap
    from matplotlib.lines import Line2D
    from matplotlib.patches import Circle, Rectangle
    C = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"]
    INK, INK2, GRID, AXIS = "#191919", "#666666", "#e7e7e7", "#c2c2c2"
    plt.rcParams.update({
        "figure.dpi": 100, "savefig.dpi": 150, "font.size": 10, "font.family": "sans-serif", "text.color": INK,
        "axes.edgecolor": AXIS, "axes.labelcolor": INK2, "axes.titlecolor": INK, "axes.titlesize": 11,
        "axes.titleweight": "bold", "axes.titlelocation": "left", "axes.spines.top": False,
        "axes.spines.right": False, "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.8,
        "xtick.color": INK2, "ytick.color": INK2, "legend.frameon": False, "legend.fontsize": 9,
        "legend.labelcolor": INK, "lines.linewidth": 2.0})
    shown = ["SW1001", "H8", "J901"]
    full, held, count = max(CASES[name], key=lambda c: len(c[1]))          # the case with all holes, their number

    # figure 1: where the board bends on all its holes, screws tight: encoder, touch over H8, jack
    levels = [0.0, 0.01, 0.02, 0.05, 0.1, 0.2, 0.5, 1.0, 1.5, 2.0]
    cmap = LinearSegmentedColormap.from_list("blue", ["#ffffff", "#cfe2f8", "#257de0", "#0b3a72"])
    norm = BoundaryNorm(levels, cmap.N, extend="both")
    fig, axs = plt.subplots(len(shown), 1, figsize=(8.2, 3.75 * len(shown)), gridspec_kw={"hspace": 0.32})
    for k, (ax, ref) in enumerate(zip(axs, shown)):
        z = maps[(full, "clamped")][list(loads).index(ref)]
        cs = ax.contourf(xs, ys, z, levels=levels, cmap=cmap, norm=norm, extend="both")
        cl = ax.contour(xs, ys, z, levels=[0.02, 0.05, 0.1, 0.2, 0.5, 1.0], colors=INK2, linewidths=0.7)
        rear = loads[ref][1] < 30                          # at the rear edge the arrow comes from below
        for t in [] if rear else ax.clabel(cl, [0.05, 0.2, 1.0], fmt=lambda v: f"{v:g} mm", fontsize=8,
                                           inline_spacing=3):
            t.set_color(INK)
            t.set_bbox({"facecolor": "white", "edgecolor": "none", "pad": 0.8, "alpha": 0.85})
        ax.add_patch(Rectangle((0, 0), w, h, fill=False, edgecolor=INK2, lw=1.0))
        for r in holes:
            ax.add_patch(Circle(holes[r], 3.2, facecolor=INK if r in held else "white", edgecolor="white" if r in held
                                else INK, lw=1.2, zorder=4))
            edge = holes[r][0] > w - 30                   # the name beside the hole: outside at the right edge, away
            left = not edge and (any(                     # from a part and from the next hole
                0 < loads[q][0] - LOADS[q][1] - holes[r][0] < 14 and abs(loads[q][1] - holes[r][1]) < LOADS[q][1] + 3
                for q in loads if not q.startswith("H"))
                or any(0 < x - holes[r][0] < 24 and abs(y - holes[r][1]) < 3 for x, y in holes.values()))
            ax.annotate(r, holes[r], xytext=(-8 if left else 8, 0), textcoords="offset points",
                        ha="right" if left else "left", va="center", fontsize=8.5, color=INK, zorder=5)
        for r in loads:
            if r.startswith("H"):
                continue
            half = LOADS[r][1]
            ax.add_patch(Rectangle((loads[r][0] - half, loads[r][1] - half), 2 * half, 2 * half,
                                   facecolor="none", edgecolor=C[1] if r == ref else INK,
                                   lw=1.8 if r == ref else 1.0, zorder=4))
        ax.annotate(f"{LOADS[ref][0]:g} N", loads[ref], xytext=(0, -26 if rear else 26), textcoords="offset points",
                    ha="center", va="top" if rear else "bottom", fontsize=9, color=INK, zorder=6,
                    bbox={"facecolor": "white", "edgecolor": "none", "pad": 0.8, "alpha": 0.85},
                    arrowprops={"arrowstyle": "-|>", "color": C[1], "lw": 1.5, "shrinkA": 0, "shrinkB": 9})
        v = res[full][ref]["clamped"]
        part = LOADS[ref][2]
        ax.set_title(f"{part[0].upper() + part[1:]}, {LOADS[ref][0]:g} N: {v:.2g} mm there", pad=6)
        ax.set_xlim(-2, w + 2)
        ax.set_ylim(h + 2, -2)
        ax.set_aspect("equal")
        ax.grid(False)
        ax.set_xticks(np.arange(0, w + 1, 25))
        ax.set_yticks(np.arange(0, h + 1, 20))
        ax.set_ylabel("y [mm]")
        if k == len(shown) - 1:
            ax.set_xlabel("x [mm]; the rear edge at the top, the front edge with the jacks and controls at the bottom")
    handles = [Line2D([], [], ls="", marker="o", ms=8, color=INK, mec="white", label="screwed to the case"),
               Line2D([], [], ls="", marker="o", ms=8, mfc="white", mec=INK, label="display only (H8)"),
               Line2D([], [], ls="", marker="s", ms=9, mfc="none", mec=C[1], mew=1.8, label="pushed"),
               Line2D([], [], ls="", marker="s", ms=6, mfc="none", mec=INK, mew=1.0, label="the other places")]
    axs[0].legend(handles=handles, loc="lower center", bbox_to_anchor=(0.5, 1.1), ncol=4, handletextpad=0.4,
                  columnspacing=1.4)
    bar = fig.colorbar(cs, ax=axs, orientation="horizontal", fraction=0.018, pad=0.065, aspect=60,
                       ticks=levels, spacing="uniform", format=matplotlib.ticker.FuncFormatter(lambda v, _: f"{v:g}"))
    bar.set_label(f"Deflection [mm] on {count}, screws tight (clamped)", color=INK)
    bar.outline.set_edgecolor(AXIS)
    fig.savefig(OUT / name / "fig1_deflection_map.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)

    # figure 2: deflection under each control, from clamped to pinned
    fig, ax = plt.subplots(figsize=(9.0, 1.15 * len(loads) + 0.6))
    names = [f"{LOADS[r][2][0].upper() + LOADS[r][2][1:]} ({LOADS[r][0]:g} N)" for r in loads]
    for k, (case, _, short) in enumerate(CASES[name]):
        for i, r in enumerate(loads):
            y = i + (k - (len(CASES[name]) - 1) / 2) * 0.13
            lo, hi = res[case][r]["clamped"], res[case][r]["pinned"]
            if hi <= 1e-6:                                       # the load stands right on a hole
                ax.text(0.0033, y, "0: on a hole", va="center", fontsize=7.5, color=INK2)
                continue
            ax.plot([lo, hi], [y, y], color=C[k], lw=2.0, solid_capstyle="round", zorder=3)
            ax.plot([lo], [y], "o", ms=7, color=C[k], mec="white", mew=1.5, zorder=4)
            ax.plot([hi], [y], "o", ms=7, color="white", mec=C[k], mew=2.0, zorder=4)
            if i == 0:
                ax.text(hi * 1.18, y, f"{short}: {lo:#.2g}–{hi:#.2g} mm", va="center", fontsize=8.5, color=INK)
    handles = [Line2D([], [], color=C[k], lw=2.0, label=case[0].upper() + case[1:])
               for k, (case, _, _) in enumerate(CASES[name])]
    handles.insert(1, Line2D([], [], ls="", marker="o", ms=8, color=INK2, mec="white",
                             label="filled: screws tight (clamped)"))
    handles.insert(3, Line2D([], [], ls="", marker="o", ms=8, color="white", mec=INK2, mew=2.0,
                             label="open: loose (pinned)"))
    ax.set_xscale("log")
    ax.set_xlim(0.003, 12)
    ax.set_xticks([0.003, 0.01, 0.03, 0.1, 0.3, 1, 3, 10])
    ax.set_xticklabels(["0.003", "0.01", "0.03", "0.1", "0.3", "1", "3", "10"])
    ax.minorticks_off()
    ax.set_yticks(range(len(loads)))
    ax.set_yticklabels(names)
    ax.set_ylim(len(loads) - 0.5, -0.5)
    ax.grid(axis="y", visible=False)
    ax.set_xlabel("Deflection under the part [mm], log scale")
    ax.legend(handles=handles, loc="lower center", bbox_to_anchor=(0.45, 1.0), ncol=3, handlelength=1.6,
              columnspacing=1.4, fontsize=8.5)
    fig.savefig(OUT / name / "fig2_deflection_at_controls.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)


if __name__ == "__main__":
    main()
