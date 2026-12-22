"""Heat path of the 25 W stage of board v0.3: from the EPC2052 through the WE-TGF pad into the Fischer SK 04 heat
sink, and through the board, the spacers and the air gap; in steady state and over time, and what the firmware needs
to estimate the junction temperature from a sensor on the board.

Model (finite volumes):
- Pad over the die: the gap filler between the die and the heat sink, axisymmetric (the die as a disc of the same
  area), with the pad hanging beside the die below its top, and a contact resistance on the die and on the heat sink.
- Board and heat sink on one graded grid, as three sheets: the top copper; the inner and bottom copper with the FR4,
  lumped; the base of the heat sink, its fins as a uniform transfer to the room air that gives the maker's thermal
  resistance. FR4 and stitching vias couple the copper sheets, the air gap and the M3 spacers the board and the
  heat sink. The board loses heat to the air inside the case on both sides, except under the heat sink.
- Each of the four dies: a column of twelve extra nodes through the silicon, from the junction at the bumps to the
  die top, which share R_thJC and the heat capacity of the silicon by thickness (layers growing from 4 um, so that
  the junction follows a half-space of silicon over its first milliseconds); junction to the board R_thJB, shared by
  the nine bumps, of which the five source bumps sit on the ground copper and the three drain bumps on the small
  drain track; die top through the pad to the heat sink. The driver of each stage (LMG1020 and gate resistors)
  heats 3 x 2 mm of the top copper beside its die.
- The system is block tridiagonal along x; it is solved directly, the die nodes by bordering. Over time: implicit
  Euler with the heat capacities of the die, the board and the heat sink.

The geometry is that of the placed board v0.3 (hardware/tools/schgen/board.py, 22 December 2026): the four stages
in a row along the 97 mm of the profile, 2 mm inside its rear edge, each driver 2.3 mm right of its die, three
spacers between the stages and two at the front corners. Values marked "assumption" are not in a data sheet.

Run:  python3 sim/pa/heat25.py         after pa25.py, about 15 s on 6 cores; writes results/heat25.json and
                                       fig15_heat25.png
      python3 sim/pa/heat25.py --plot  figure again from results/heat25.json
"""
import argparse
import json
import os
import pathlib
from multiprocessing import Pool

os.environ.setdefault("OMP_NUM_THREADS", "1")           # the variants run in parallel processes, one thread each
os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import numpy as np                                      # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / "results"
MM = 1e-3

# EPC2052 (EPC data sheet, 2022): die 1.5 x 1.5 mm, 685 um above the board, nine solder bumps on 500 um (columns) and
# 450 um (rows); pads 2, 3, 7, 8, 9 source, 4, 5, 6 drain (the middle column), 1 gate. R_thJC 2 K/W, R_thJB 15 K/W.
DIE, DIE_H, R_JC, R_JB = 1.5 * MM, 0.685 * MM, 2.0, 15.0
C_DIE = DIE ** 2 * (DIE_H - 0.2 * MM) * 1.66e6        # silicon above the 200 um bumps [J/K]
# The die is a column of silicon from the junction (at the bumps) to its top, in layers growing from 4 um, so that the
# junction follows a half-space of silicon over its first milliseconds; R_thJC shared by thickness.
Z_DIE = np.concatenate([[0.0], np.cumsum(1.44 ** np.arange(11))])
Z_DIE = Z_DIE / Z_DIE[-1] * (DIE_H - 0.2 * MM)
NL = len(Z_DIE)


def jn(k):
    return k * NL                                   # junction of die k


def cn(k):
    return k * NL + NL - 1                          # top of die k


SOURCE_BUMPS = ((-0.5, 0.0), (-0.5, -0.45), (0.5, -0.45), (0.5, 0.0), (0.5, 0.45))   # mm; gate at (-0.5, 0.45)
R_DRAIN_TRACK = 175.0       # drain track (about 4 mm^2) to the inner ground through 0.21 mm of prepreg [K/W]
T_J_MAX = 125.0             # design limit for a long carrier; the data sheet allows 150 degC
R_EST = 19.0                # the firmware's estimate: junction = U803 + R_EST x the loss of the transistor [K/W]

# Würth WE-TGF 40115005: 0.5 +- 0.06 mm, 5 W/(m K), 35 Shore C, 7 kV/mm, -50 to 150 degC; 10-30 % compression.
# Würth WA-SMSI 9774010360: steel spacer, M3, 1.0 +- 0.1 mm high, 6.0 mm across.
PAD_T, PAD_K = 0.5 * MM, 5.0
SPACER_H, JOINT = 1.0 * MM, 0.06 * MM                 # spacer, and the solder under it (assumption)
RC_DIE, RC_SINK = 0.1e-4, 0.1e-4                      # contact resistance of the pad [K m^2/W] (assumption)
R_SPACER = 1e-3 / (50 * np.pi / 4 * (6.0 ** 2 - 3.0 ** 2) * MM ** 2) + 1.5   # steel ring + contact (assumption)

# Fischer SK 04: 97 mm wide, 25 mm high, base 4 mm; 2.8 K/W at 37.5 mm, 2.4 K/W at 50 mm (Fischer, RS)
SINK_W, SINK_BASE = 97 * MM, 4 * MM
SINK_R = {37.5: 2.8, 50.0: 2.4}
ORIENT = 1.2                # fins up, base horizontal, against the maker's vertical fins (assumption)
SINK_MASS = 2.2             # profile as heavy as 2.2 times its base (assumption; Fischer gives no weight)

# board: JLCPCB JLC04161H-7628 as in board.py; copper cover of each layer near the stages (assumption)
CU_TOP, CU_IN, CU_BOT, PREPREG, CORE = 35e-6, 15.2e-6, 35e-6, 0.2104 * MM, 1.065 * MM
COVER = dict(top=0.6, in1=0.95, in2=0.6, bot=0.7)
K_CU, K_FR4_Z, K_FR4_XY, K_AL, K_AIR = 390.0, 0.3, 0.8, 200.0, 0.028
VIA_D, VIA_PLATE, VIA_PITCH = 0.3 * MM, 20e-6, 3.0 * MM      # stitching vias in the ground copper (assumption)
VIAS_AT_DIE = 8                                             # vias at the source pads of each die (assumption)
H_TOP, H_BOT, H_RAD = 8.0, 5.0, 5.0     # convection and radiation inside the case [W/(m^2 K)] (assumption)
T_CASE = 15.0                           # air inside the case above the room at full power (assumption)

# layout as placed (board.py, 22 December 2026): the dies 2 mm inside the rear edge of the heat sink, which faces
# the networks; each driver 2.3 mm to the right of its die; three spacers between the stages, two at the front corners.
DIE_X = [x * MM for x in (2.67, 33.17, 63.67, 74.63)]     # board.py: the dies in their lanes, x from the sink's left edge
DIE_Y = 2.0 * MM
DRV_DX, DRV_DY = 2.3 * MM, 0.0                          # the driver beside its die, towards +x
DRV_W, DRV_H = 3.0 * MM, 2.0 * MM                # the LMG1020 with its two gate resistors
BANDS_AT = ("40m", "80m", "10m", "20m")          # the hot stages in the middle


def spacers(length, layout="between"):
    back = [(5 * MM, length - 5 * MM), (92 * MM, length - 5 * MM)]
    if layout == "corners":
        return [(5 * MM, 5 * MM), (92 * MM, 5 * MM)] + back
    return [(x * MM, 4.5 * MM) for x in (20.7, 51.2, 87.0)] + back       # MP801-MP803 (board.py)


# --------------------------------------------------------------------------
# block tridiagonal solver: blocks D (n, m, m) on the diagonal, -diag(g[i]) between block i and i + 1
# --------------------------------------------------------------------------

def bt_factor(D, g):
    Si = np.empty_like(D)
    Si[0] = np.linalg.inv(D[0])
    for i in range(1, len(D)):
        Si[i] = np.linalg.inv(D[i] - g[i - 1][:, None] * Si[i - 1] * g[i - 1][None, :])
    return Si


def bt_solve(Si, g, b):
    """b: (n, m, k)."""
    y = np.empty_like(b)
    y[0] = b[0]
    for i in range(1, len(b)):
        y[i] = b[i] + g[i - 1][:, None] * (Si[i - 1] @ y[i - 1])
    x = np.empty_like(b)
    x[-1] = Si[-1] @ y[-1]
    for i in range(len(b) - 2, -1, -1):
        x[i] = Si[i] @ (y[i] + g[i][:, None] * x[i + 1])
    return x


# --------------------------------------------------------------------------
# the pad between the die and the heat sink
# --------------------------------------------------------------------------

def pad_conductance(gap, t0=PAD_T, k=PAD_K, rc_die=RC_DIE, rc_sink=RC_SINK, r_out=3 * MM, n_in=40, dz0=12.5e-6):
    """Conductance [W/K] of the pad from the die (a disc of the die's area, top and the side in the pad) to the heat
    sink; the pad hangs t0 from the heat sink beside the die (no contact with the board)."""
    a = DIE / np.sqrt(np.pi)
    below = t0 - gap                                    # the pad reaches this far below the top of the die
    if below <= 0:
        return 0.0
    na, nb = max(8, round(gap / dz0)), max(2, round(below / dz0))
    dz = np.r_[np.full(nb, below / nb), np.full(na, gap / na)]
    zc = np.r_[-below + (np.arange(nb) + 0.5) * below / nb, (np.arange(na) + 0.5) * gap / na]
    dr = a / n_in
    nr = int(round(r_out / dr))
    rf = np.arange(nr + 1) * dr
    rc = (rf[1:] + rf[:-1]) / 2
    area = np.pi * (rf[1:] ** 2 - rf[:-1] ** 2)
    pad = (zc[None, :] > 0) | (rc[:, None] > a)         # (nr, nz)
    nz = len(dz)
    D = np.zeros((nr, nz, nz))
    b = np.zeros((nr, nz, 1))
    gb = np.zeros((nr, nz))                             # conductance to the die (T = 1)
    for i in range(nr):
        for j in range(nz - 1):                         # links in z
            if pad[i, j] and pad[i, j + 1]:
                G = k * area[i] / ((dz[j] + dz[j + 1]) / 2)
                D[i, j, j] += G; D[i, j + 1, j + 1] += G; D[i, j, j + 1] -= G; D[i, j + 1, j] -= G
        D[i, nz - 1, nz - 1] += 1 / (dz[-1] / 2 / (k * area[i]) + rc_sink / area[i])   # heat sink, T = 0
        if rc[i] < a:                                   # die top under the first row above z = 0
            gb[i, nb] = 1 / (dz[nb] / 2 / (k * area[i]) + rc_die / area[i])
        D[i][~pad[i], ~pad[i]] = 1.0                    # the die itself: dummies
    i0 = n_in                                           # first column beside the die: its side
    for j in range(nb):
        s = 2 * np.pi * a * dz[j]
        gb[i0, j] = 1 / (dr / 2 / (k * s) + rc_die / s)
    for i in range(nr):
        D[i][np.arange(nz), np.arange(nz)] += gb[i]
        b[i, :, 0] = gb[i]
    g = np.where(pad[:-1] & pad[1:], k * 2 * np.pi * rf[1:-1, None] * dz[None, :] / dr, 0.0)
    for i in range(nr - 1):
        D[i][np.arange(nz), np.arange(nz)] += g[i]
        D[i + 1][np.arange(nz), np.arange(nz)] += g[i]
    T = bt_solve(bt_factor(D, g), g, b)[:, :, 0]
    return float(np.sum(gb * (1 - T)))


# --------------------------------------------------------------------------
# board and heat sink
# --------------------------------------------------------------------------

def graded(x0, x1, fine, h0, hmax, slope=0.25):
    """Cell faces from x0 to x1: cells of h0 within the intervals fine, growing with the distance to hmax."""
    f = [x0]
    while f[-1] < x1 - 1e-9:
        x = f[-1]
        d = min(max(a - x, x - b, 0.0) for a, b in fine)
        f.append(min(x + min(hmax, h0 + slope * d), x1))
    if f[-1] - f[-2] < 0.3 * h0:
        f.pop(-2)
    return np.array(f)


class Board:
    """Steady and transient temperatures of board, heat sink and dies for one set of parameters."""

    def __init__(self, length=37.5, layout="between", gap=None, rc_die=RC_DIE, cu_top=CU_TOP, sink=True,
                 pad=True):
        self.length = L = length * MM
        self.sink = sink
        gap = SPACER_H + JOINT - DIE_H if gap is None else gap
        self.gap = gap
        self.g_pad = pad_conductance(gap, rc_die=rc_die) if (sink and pad) else 0.0
        fx = [(x - 2.5 * MM, x + 2.5 * MM) for x in DIE_X]
        fy = [(DIE_Y - 2.5 * MM, DIE_Y + 7 * MM)]
        self.xf = xf = graded(-20 * MM, SINK_W + 20 * MM, fx, 0.25 * MM, 2 * MM)
        self.yf = yf = graded(-25 * MM, L + 25 * MM, fy, 0.25 * MM, 2 * MM)
        xc, yc = (xf[1:] + xf[:-1]) / 2, (yf[1:] + yf[:-1]) / 2
        dx, dy = np.diff(xf), np.diff(yf)
        self.xc, self.yc = xc, yc
        nx, ny = len(dx), len(dy)
        self.nx, self.ny, self.m = nx, ny, 3 * ny
        area = dx[:, None] * dy[None, :]
        under = ((xc[:, None] > 0) & (xc[:, None] < SINK_W) & (yc[None, :] > 0) & (yc[None, :] < L)) & sink
        self.under = under
        k0 = K_CU * cu_top * COVER["top"] + K_FR4_XY * PREPREG
        k1 = K_CU * (CU_IN * (COVER["in1"] + COVER["in2"]) + CU_BOT * COVER["bot"]) + K_FR4_XY * (CORE + PREPREG)
        K = np.stack([np.full((nx, ny), k0), np.full((nx, ny), k1), np.where(under, K_AL * SINK_BASE, 0.0)])
        g_via = K_CU * np.pi * VIA_D * VIA_PLATE / PREPREG
        h01 = K_FR4_Z / PREPREG + g_via / VIA_PITCH ** 2
        h02 = K_AIR / (SPACER_H + JOINT) + H_RAD
        r_sa = SINK_R[length] * ORIENT
        h_fin = 1 / (r_sa * SINK_W * L)
        self.r_sa = r_sa
        # capacities per area [J/(m^2 K)]
        c0 = cu_top * COVER["top"] * 3.45e6 + PREPREG * 1.9e6
        c1 = (CU_IN * (COVER["in1"] + COVER["in2"]) + CU_BOT * COVER["bot"]) * 3.45e6 + (CORE + PREPREG) * 1.9e6
        c2 = SINK_BASE * SINK_MASS * 2.42e6
        self.cap = np.stack([c0 * area, c1 * area, np.where(under, c2 * area, 0.0)])   # (3, nx, ny)

        m = self.m
        D = np.zeros((nx, m, m))
        amb_in = np.zeros((3, nx, ny))                  # conductance to the air in the case
        amb_room = np.zeros((3, nx, ny))                # conductance to the room (fins)
        amb_in[0] = np.where(under, 0.0, H_TOP * area)
        amb_in[1] = H_BOT * area
        amb_room[2] = np.where(under, h_fin * area, 0.0)
        idx = lambda s, j: s * ny + j                   # noqa: E731
        ii = np.arange(nx)
        for s in range(3):                              # links in y
            Ks = K[s]
            with np.errstate(divide="ignore", invalid="ignore"):
                G = dx[:, None] / (dy[None, :-1] / (2 * Ks[:, :-1]) + dy[None, 1:] / (2 * Ks[:, 1:]))
            G = np.nan_to_num(np.where((Ks[:, :-1] > 0) & (Ks[:, 1:] > 0), G, 0.0))
            j = np.arange(ny - 1)
            p, q = idx(s, j), idx(s, j + 1)
            D[:, p, p] += G; D[:, q, q] += G; D[:, p, q] -= G; D[:, q, p] -= G
        j = np.arange(ny)
        V = [(0, 1, h01 * area), (0, 2, np.where(under, h02 * area, 0.0))]
        sp = np.zeros((nx, ny))                         # spacers: between the top copper and the heat sink
        if sink:
            for (x, y) in spacers(L, layout):
                ring = (xc[:, None] - x) ** 2 + (yc[None, :] - y) ** 2 <= (3 * MM) ** 2
                sp += ring * (area / np.sum(area[ring])) / R_SPACER
        V.append((0, 2, sp))
        gv = np.zeros((nx, ny))                         # vias at the source pads of each die
        for x in DIE_X:
            for sx in (-1, 1):
                for yy in np.linspace(-0.6, 0.6, VIAS_AT_DIE // 2):
                    i, jj = self.cell(x + sx * 1.25 * MM, DIE_Y + yy * MM)
                    gv[i, jj] += g_via
        V.append((0, 1, gv))
        for s1, s2, G in V:
            p, q = idx(s1, j), idx(s2, j)
            D[:, p, p] += G; D[:, q, q] += G; D[:, p, q] -= G; D[:, q, p] -= G
        for s in range(3):
            p = idx(s, j)
            D[:, p, p] += amb_in[s] + amb_room[s]
            dummy = (K[s] == 0) & (amb_room[s] == 0) & (amb_in[s] == 0)
            for i in np.flatnonzero(dummy.any(axis=1)):
                jj = np.flatnonzero(dummy[i])
                D[i, idx(s, jj), idx(s, jj)] = 1.0
        with np.errstate(divide="ignore", invalid="ignore"):   # links in x
            gx = dy[None, None, :] / (dx[None, :-1, None] / (2 * K[:, :-1]) + dx[None, 1:, None] / (2 * K[:, 1:]))
        gx = np.nan_to_num(np.where((K[:, :-1] > 0) & (K[:, 1:] > 0), gx, 0.0))       # (3, nx-1, ny)
        g = np.transpose(gx, (1, 0, 2)).reshape(nx - 1, m)
        for i in range(nx - 1):
            D[i][np.arange(m), np.arange(m)] += g[i]
            D[i + 1][np.arange(m), np.arange(m)] += g[i]
        self.D, self.g = D, g
        self.amb_in, self.amb_room = amb_in, amb_room

        # die nodes: junction jn(k) to die top cn(k); links to the grid (node, extra, G)
        self.ne = ne = 4 * NL
        links, De = [], np.zeros((ne, ne))
        dz = np.diff(Z_DIE)
        wz = np.zeros(NL)
        wz[:-1] += dz / 2
        wz[1:] += dz / 2
        self.cape = np.tile(C_DIE * wz / Z_DIE[-1], 4)
        for k, x in enumerate(DIE_X):
            J, C = jn(k), cn(k)
            for bx, by in SOURCE_BUMPS:
                i, jj = self.cell(x + bx * MM, DIE_Y + by * MM)
                links.append((self.node(i, 0, jj), J, 1 / (9 * R_JB)))
            i, jj = self.cell(x, DIE_Y)
            links.append((self.node(i, 1, jj), J, 1 / (3 * R_JB + R_DRAIN_TRACK)))   # three drain bumps
            for n in range(NL - 1):
                G, a, b = Z_DIE[-1] / (R_JC * dz[n]), J + n, J + n + 1
                De[a, a] += G; De[b, b] += G; De[a, b] -= G; De[b, a] -= G
            if self.g_pad > 0:
                disc = ((xc[:, None] - x) ** 2 + (yc[None, :] - DIE_Y) ** 2 <= (1.5 * MM) ** 2) & under
                w = area * disc / np.sum(area[disc])
                for i, jj in zip(*np.nonzero(disc)):
                    links.append((self.node(i, 2, jj), C, self.g_pad * w[i, jj]))
            else:
                De[C, C] += 1e-9
        self.links = links
        self.Bm = np.zeros((nx * m, ne))
        for n, e, G in links:
            self.Bm[n, e] += G
            De[e, e] += G
            i, r = divmod(n, m)
            D[i, r, r] += G
        self.De = De
        self.Si = bt_factor(D, g)

    def cell(self, x, y):
        return int(np.searchsorted(self.xf, x) - 1), int(np.searchsorted(self.yf, y) - 1)

    def node(self, i, s, j):
        return i * self.m + s * self.ny + j

    def patch(self, x, y, w=DRV_W, h=DRV_H):
        """Weights of the cells within a rectangle w x h centred at x, y, by area."""
        sel = (np.abs(self.xc[:, None] - x) <= w / 2) & (np.abs(self.yc[None, :] - y) <= h / 2)
        a = np.diff(self.xf)[:, None] * np.diff(self.yf)[None, :] * sel
        return a / a.sum()

    def solve(self, b, f, Si=None, D_e=None):
        """Grid right-hand sides b (N, k) and die right-hand sides f (ne, k)."""
        Si = self.Si if Si is None else Si
        D_e = self.De if D_e is None else D_e
        k = b.shape[1]
        rhs = np.concatenate([b, self.Bm], axis=1).reshape(self.nx, self.m, k + self.ne)
        X = bt_solve(Si, self.g, rhs).reshape(-1, k + self.ne)
        X0, XB = X[:, :k], X[:, k:]
        e = np.linalg.solve(D_e - self.Bm.T @ XB, f + self.Bm.T @ X0)
        return X0 + XB @ e, e

    def top(self, w):
        """Grid vector of the top copper with the weights w (nx, ny)."""
        v = np.zeros((self.nx, 3, self.ny))
        v[:, 0, :] = w
        return v.reshape(-1)

    def responses(self):
        """Temperature rises for unit inputs: 1 W in each die, 1 W in each driver, 1 K of case air, 1 K of room."""
        N = self.nx * self.m
        b, f, names = [], [], []
        for k in range(4):
            ff = np.zeros(self.ne)
            ff[jn(k)] = 1.0
            b.append(np.zeros(N)); f.append(ff); names.append(f"die{k}")
        for k, x in enumerate(DIE_X):
            b.append(self.top(self.patch(x + DRV_DX, DIE_Y + DRV_DY))); f.append(np.zeros(self.ne)); names.append(f"drv{k}")
        for name, amb in (("case", self.amb_in), ("room", self.amb_room)):
            b.append(np.transpose(amb, (1, 0, 2)).reshape(-1).copy()); f.append(np.zeros(self.ne))
            names.append(name)
        x, e = self.solve(np.array(b).T, np.array(f).T)
        return {n: (x[:, c].reshape(self.nx, 3, self.ny), e[:, c]) for c, n in enumerate(names)}

    def step(self, ks, t_out, sensor):
        """Rise of the junction, of the die top, of the heat sink under the die and of the sensor after a step of 1 W
        in die k, for each k of ks, at the times t_out: implicit Euler, 18 steps a decade, one factorisation each."""
        N, m, nk = self.nx * self.m, self.m, len(ks)
        capg = np.transpose(self.cap, (1, 0, 2)).reshape(-1)
        cape, ne = self.cape, self.ne
        x, e, f = np.zeros((N, nk)), np.zeros((ne, nk)), np.zeros((ne, nk))
        for c, k in enumerate(ks):
            f[jn(k), c] = 1.0
        si, sj = self.cell(*sensor)
        under = [self.cell(DIE_X[k], DIE_Y) for k in ks]
        rec_t, rec, t = [], [], 0.0
        for dt, count in [(2.5e-7, 4)] + [(10.0 ** n / 2, 18) for n in range(-6, 4)]:
            D = self.D.copy()
            D[:, np.arange(m), np.arange(m)] += capg.reshape(self.nx, m) / dt
            Si = bt_factor(D, self.g)
            del D
            XB = bt_solve(Si, self.g, self.Bm.reshape(self.nx, m, ne)).reshape(N, ne)
            S = np.linalg.inv(self.De + np.diag(cape / dt) - self.Bm.T @ XB)
            for _ in range(count):
                X0 = bt_solve(Si, self.g, (capg[:, None] / dt * x).reshape(self.nx, m, nk)).reshape(N, nk)
                e = S @ (f + cape[:, None] / dt * e + self.Bm.T @ X0)
                x = X0 + XB @ e
                t += dt
                g = x.reshape(self.nx, 3, self.ny, nk)
                rec_t.append(t)
                rec.append([(e[jn(k), c], e[cn(k), c], g[under[c][0], 2, under[c][1], c], g[si, 0, sj, c])
                            for c, k in enumerate(ks)])
        rec, lt = np.array(rec), np.log10(rec_t)
        return np.array([[np.interp(np.log10(t_out), lt, rec[:, c, q]) for q in range(4)]
                         for c in range(nk)]).transpose(2, 0, 1)           # (times, ks, 4)


def drive_split(band, drive, f_mhz):
    """The gate drive of a band [W] shared out: the LMG1020 itself (40 mA at 5 V and 30 MHz, and its outputs), each
    2.7 ohm gate resistor, the gate resistance inside the transistor (0.7 ohm of 4 ohm in the loop)."""
    own = 5.0 * 40e-3 * f_mhz / 30
    gate = max(drive - own, 0.0)
    return dict(lmg1020_W=round(own + gate * 0.6 / 4.0, 3), resistor_each_W=round(gate * 2.7 / 4.0 / 2, 3),
                in_die_W=round(gate * 0.7 / 4.0, 3))


def summary(bd, resp, sensors):
    """Per position: rises per watt of the die, of the driver, per kelvin of case air and of room."""
    pos = []
    for k in range(4):
        x, e = resp[f"die{k}"]
        xd, ed = resp[f"drv{k}"]
        xc, ec = resp["case"]
        xr, er = resp["room"]
        i, j = bd.cell(DIE_X[k], DIE_Y)
        w = bd.patch(DIE_X[k] + DRV_DX, DIE_Y + DRV_DY)
        row = dict(band=BANDS_AT[k], x_mm=round(DIE_X[k] / MM, 2), theta_ja=round(float(e[jn(k)]), 2),
                   theta_j_sink=round(float(e[jn(k)] - x[i, 2, j]), 2) if bd.sink else None,
                   sink_under_die=round(float(x[i, 2, j]), 2) if bd.sink else None,
                   pad_share=round(float((e[jn(k)] - e[cn(k)]) / R_JC), 3),
                   driver_to_junction=round(float(ed[jn(k)]), 2),
                   driver_to_driver=round(float(np.sum(w * xd[:, 0, :])), 2),
                   die_to_driver=round(float(np.sum(w * x[:, 0, :])), 2),
                   case_to_junction=round(float(ec[jn(k)]), 3), room_to_junction=round(float(er[jn(k)]), 3),
                   case_to_driver=round(float(np.sum(w * xc[:, 0, :])), 3),
                   room_to_driver=round(float(np.sum(w * xr[:, 0, :])), 3))
        for s, (sx, sy) in sensors.items():
            si, sj = bd.cell(sx, sy)
            row.update({f"die_to_sensor_{s}": round(float(x[si, 0, sj]), 2),
                        f"driver_to_sensor_{s}": round(float(xd[si, 0, sj]), 2),
                        f"case_to_sensor_{s}": round(float(xc[si, 0, sj]), 3),
                        f"room_to_sensor_{s}": round(float(xr[si, 0, sj]), 3)})
        pos.append(row)
    return pos


def operate(pos, heat, t_room, sensor="back"):
    """With a 25 W carrier: junction, board under the driver, sensor; and the loss of the transistor that keeps the
    junction at T_J_MAX."""
    rows = {}
    for p in pos:
        fet, drv = heat[p["band"]]
        t_case = t_room + T_CASE

        def at(kind):
            return (t_case * p[f"case_to_{kind}"] + t_room * p[f"room_to_{kind}"] + fet * p[f"die_to_{kind}"]
                    + drv * p[f"driver_to_{kind}"])
        base = t_case * p["case_to_junction"] + t_room * p["room_to_junction"] + drv * p["driver_to_junction"]
        rows[p["band"]] = dict(p_fet_W=fet, p_drive_W=drv, t_junction=round(base + fet * p["theta_ja"], 1),
                               t_driver_board=round(at("driver") if "die_to_driver" in p else 0.0, 1),
                               t_sensor=round(at(f"sensor_{sensor}"), 1),
                               t_estimate=round(at(f"sensor_{sensor}") + R_EST * fet, 1),
                               p_fet_limit_W=round((T_J_MAX - base) / p["theta_ja"], 2))
    return rows


VARIANTS = {
    "proposed": dict(),
    "SK 04, 50 mm": dict(length=50.0),
    "spacers only at the corners": dict(layout="corners"),
    "gap 0.35 mm (30 % compression)": dict(gap=0.35 * MM),
    "gap 0.45 mm (10 % compression)": dict(gap=0.45 * MM),
    "pad contact 0.3 K cm2/W": dict(rc_die=0.3e-4),
    "outer copper 2 oz": dict(cu_top=70e-6),
    "no pad on the dies": dict(pad=False),
    "no heat sink": dict(sink=False),
}


def sensors_for(length):
    return {"front": (48.5 * MM, -2.0 * MM), "back": (48.5 * MM, length * MM + 2.0 * MM)}


def variant(item):
    name, heat = item
    kw = VARIANTS[name]
    bd = Board(**kw)
    pos = summary(bd, bd.responses(), sensors_for(kw.get("length", 37.5)))
    return name, dict(positions=pos, pad_K_per_W=round(1 / bd.g_pad, 2) if bd.g_pad else None, r_sa=round(bd.r_sa, 2),
                      at_25=operate(pos, heat, 25.0), at_40=operate(pos, heat, 40.0))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--plot", action="store_true")
    args = ap.parse_args()
    if args.plot:
        plot(json.loads((OUT / "heat25.json").read_text(encoding="utf-8")))
        return
    pa = json.loads((OUT / "pa25.json").read_text(encoding="utf-8"))["summary"]["stages"]["1 x EPC2052"]
    heat = {b: (pa[b]["at_25W"]["heat_W"]["transistors"], pa[b]["at_25W"]["heat_W"]["driver"]) for b in BANDS_AT}
    gap0 = SPACER_H + JOINT - DIE_H
    res = {"gap_mm": round(gap0 / MM, 3), "compression": round(1 - gap0 / PAD_T, 3), "pad_K_per_W": {},
           "pad_1d_K_per_W": round(gap0 / (PAD_K * DIE ** 2), 2), "r_spacer": round(R_SPACER, 2),
           "heat_at_25W": heat, "gate_drive": {b: drive_split(b, heat[b][1], pa[b]["at_25W"]["worst_point_MHz"])
                                               for b in BANDS_AT}}
    for gap in (0.35 * MM, gap0, 0.45 * MM):
        for rc in (0.0, RC_DIE, 0.3e-4):
            res["pad_K_per_W"][f"gap {gap / MM:.3f} mm, contact {rc * 1e4:g} K cm2/W"] = round(
                1 / pad_conductance(gap, rc_die=rc, rc_sink=rc), 2)
    t_out = np.logspace(-5, 4, 37)
    with Pool(min(5, len(VARIANTS))) as pool:
        job = pool.map_async(variant, [(n, heat) for n in VARIANTS])
        bd = Board()
        st = bd.step((1, 2), t_out, sensors_for(37.5)["back"])
        res["variants"] = dict(job.get())
    res["step_1W"] = {"t_s": t_out.tolist(),
                      **{BANDS_AT[k]: {q: st[:, c, n].round(3).tolist() for n, q in
                                       enumerate(("junction", "die_top", "sink", "sensor"))}
                         for c, k in enumerate((1, 2))}}
    for band in ("80m", "10m"):                 # the estimate against the junction after a step of the loss
        x = res["step_1W"][band]
        x["estimate_margin"] = round(float(min(R_EST + np.array(x["sensor"]) - np.array(x["junction"]))), 2)
    base = res["variants"]["proposed"]
    res["p_limit_W"] = float(np.floor(min(r["p_fet_limit_W"] for r in base["at_40"].values()) * 2) / 2)
    res["p_limit_25_W"] = float(np.floor(min(r["p_fet_limit_W"] for r in base["at_25"].values()) * 2) / 2)
    OUT.mkdir(exist_ok=True)
    (OUT / "heat25.json").write_text(json.dumps(res, indent=1, ensure_ascii=False) + "\n", encoding="utf-8",
                                     newline="\n")
    report(res)
    plot(res)


def report(res):
    print(f"pad: gap {res['gap_mm']} mm ({res['compression']:.0%} compression), 1-D {res['pad_1d_K_per_W']} K/W")
    for k, v in res["pad_K_per_W"].items():
        print(f"  {k}: {v} K/W")
    for name, v in res["variants"].items():
        print(f"{name:32s} theta_JA", [p["theta_ja"] for p in v["positions"]], "pad",
              [p["pad_share"] for p in v["positions"]], "limit 40/25 degC",
              [r["p_fet_limit_W"] for r in v["at_40"].values()], [r["p_fet_limit_W"] for r in v["at_25"].values()])
    b = res["variants"]["proposed"]
    for p in b["positions"]:
        print(" ", p)
    for t in ("at_25", "at_40"):
        print(t, b[t])
    print("gate drive:", res["gate_drive"])
    print("P_LIMIT", res["p_limit_W"], "W at 40 degC,", res["p_limit_25_W"], "W at 25 degC")
    print("estimate above the junction:", {t: {k: round(r["t_estimate"] - r["t_junction"], 1) for k, r in b[t].items()}
                                           for t in ("at_25", "at_40")},
          "after a step, at least", {k: res["step_1W"][k]["estimate_margin"] for k in ("80m", "10m")}, "K/W")
    st = res["step_1W"]
    for band in ("80m", "10m"):
        print(band, "step 1 W:", [(f"{t:.1e}", j, s) for t, j, s in
                                  zip(st["t_s"][::4], st[band]["junction"][::4], st[band]["sensor"][::4])])


def plot(res):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    C2 = ["#257de0", "#f47230", "#00b894", "#f2a600", "#8e5cd9"]
    INK, INK2, GRID, AXIS = "#191919", "#666666", "#e7e7e7", "#c2c2c2"
    plt.rcParams.update({
        "figure.dpi": 100, "savefig.dpi": 150, "font.size": 10, "font.family": "sans-serif", "text.color": INK,
        "axes.edgecolor": AXIS, "axes.labelcolor": INK2, "axes.titlecolor": INK, "axes.titlesize": 11,
        "axes.titleweight": "bold", "axes.titlelocation": "left", "axes.spines.top": False,
        "axes.spines.right": False, "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.8,
        "axes.axisbelow": True, "xtick.color": INK2, "ytick.color": INK2, "legend.frameon": False, "legend.fontsize": 9,
        "legend.labelcolor": INK})
    fig, axs = plt.subplots(1, 2, figsize=(13, 4.9))
    b = res["variants"]["proposed"]
    ax = axs[0]
    p = np.linspace(0, 6, 61)
    names = {"80m": "80 m", "10m": "11 m + 10 m", "40m": "40 m", "20m": "20 m"}
    for band, c in (("80m", C2[0]), ("10m", C2[1]), ("40m", C2[2]), ("20m", C2[3])):
        r = b["at_40"][band]
        pos = next(x for x in b["positions"] if x["band"] == band)
        base = r["t_junction"] - r["p_fet_W"] * pos["theta_ja"]
        ax.plot(p, base + p * pos["theta_ja"], color=c, lw=2, label=f"{names[band]}: {pos['theta_ja']:.1f} K/W")
        ax.plot([r["p_fet_W"]], [r["t_junction"]], "o", color=c, ms=7, mec="white", mew=1.5)
    ax.axhline(T_J_MAX, color=INK2, lw=1.2, ls=(0, (6, 3)))
    ax.text(0.1, T_J_MAX + 2, f"design limit {T_J_MAX:.0f} °C (rated 150 °C)", color=INK2, fontsize=9)
    ax.axvline(res["p_limit_W"], color=INK2, lw=1.2, ls=(0, (1, 2)))
    ax.text(res["p_limit_W"] - 0.08, 152, f"P_LIMIT {res['p_limit_W']:g} W", color=INK2, fontsize=9, ha="right")
    ax.set(title="Junction in a long carrier, room at 40 °C, case air at 55 °C", xlabel="loss of the transistor [W]",
           ylabel="junction [°C]", xlim=(0, 6), ylim=(40, 160))
    ax.legend(loc="lower right", title="dots: 25 W carrier", title_fontsize=9)
    ax = axs[1]
    st = res["step_1W"]
    t = np.array(st["t_s"])
    s = st["80m"]
    for key, c, name in (("junction", C2[0], "junction"), ("sink", C2[4], "heat sink under the die"),
                         ("sensor", C2[3], "sensor behind the heat sink")):
        ax.plot(t, s[key], color=c, lw=2, label=name)
    ax.set_xscale("log")
    ax.set(title="After a step of 1 W in the 80 m transistor", xlabel="time [s]", ylabel="rise [K]",
           xlim=(1e-5, 1e4), ylim=(0, None))
    ax.legend(loc="upper left")
    fig.tight_layout()
    fig.savefig(OUT / "fig15_heat25.png")
    plt.close(fig)


if __name__ == "__main__":
    main()
