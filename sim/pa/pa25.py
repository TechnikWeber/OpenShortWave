"""25 W class E stage of board v0.3: one EPC2052 with an LMG1020 driver on every band, two CSD19538Q3A for comparison.

Computes power, efficiency, drain peak and loss of a single-ended class E stage at V_ENV <= 11 V with the low-pass
filters of the board (sim/bands.py), its gate driver, the place of the band relays, the envelope converter for
3.5 A, the heat, and the two-tone IMD with and without predistortion. The 10 m stage also transmits on 11 m
(26.965-27.405 MHz, into a dummy load once JP203 is cut), so its band runs from 26.965 to 29.7 MHz here. A class AB
stage with 4 x IRF510 is the comparison. Board v0.2 has none of this; the question came from NEXT.md
(15 December 2026), the decisions of 21 December 2026 made it board v0.3.

The stage is solved for its periodic steady state: 18 state variables, one RF period with a linearly implicit method
of 2nd order (ROS2, L-stable) with fine steps at the edges of the drive, and Newton's method on the state at the
start of the period. All operating points of a sweep run at once as one numpy batch.

Run:  python3 sim/pa/pa25.py                 sweeps, polar model and figures (a few minutes on 10 cores)
      python3 sim/pa/pa25.py --plot          figures again from results/pa25.json
      python3 sim/pa/pa25.py --design        search the networks again (several minutes on 10 cores), print NET
      python3 sim/pa/pa25.py --netlist 10m   the stage with the EPC2052 as an ngspice netlist, as a cross-check
"""
import dataclasses as dc
import json
import os
import pathlib
import sys
import time
from multiprocessing import Pool

os.environ.setdefault("OMP_NUM_THREADS", "1")           # the batches run in parallel processes, one thread each
os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import numpy as np                                      # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.path.insert(0, str(HERE.parent / "polar"))
sys.path.insert(0, str(HERE))
import classe as ce                                     # noqa: E402
from bands import BANDS as _BANDS, RX_ONLY              # noqa: E402

BANDS = {**_BANDS, "10m": dc.replace(_BANDS["10m"], lo=RX_ONLY["11m"][0])}   # one network for 10 m and 11 m

OUT = HERE / "results"
V_MAX = 11.0                # ceiling of V_ENV, as on v0.2: the buck keeps it down to a 12 V battery
P_PEP = 25.0
V_SUPPLY = 13.8
P_LIMIT = 5.0               # loss of the stage the heat path is meant for, continuous [W]; assumption
SWR = (1.5, 2.0, 3.0)
ANG = np.arange(0, 360, 30)
V_CHAR = np.linspace(0, 12.5, 51)


# --------------------------------------------------------------------------
# transistors and driver: typical values read from the curves of the datasheets
# --------------------------------------------------------------------------

@dc.dataclass(frozen=True)
class Fet:
    name: str
    a: float; vth: float; theta: float; rd: float       # I_sat = a u^2 / (1 + theta u), u = V_GS - vth [A, V];
    #                                                     R_DS(on) = rd + 1 / (2 a u) [ohm]
    cgs: float                                          # C_iss - C_rss [pF]
    v: tuple; coss: tuple; crss: tuple                  # C_oss and C_rss against V_DS [V, pF]
    cgd_on: float                                       # C_GD while on, from the gate charge [pF]
    rg: float                                           # internal gate resistance [ohm]
    ld: float; ls: float; lg: float                     # lead inductances [nH]
    v_drive: float; r_drv: float; channels: int         # gate drive [V], warm driver [ohm], its channels per FET
    vds_max: float; rth_jc: float                       # rating [V], junction to case [K/W]
    v_rev: float = 0.75; r_rev: float = 0.1             # reverse conduction with the gate off: knee [V], slope [ohm]
    tr: float = 1.5e-9                                  # edge of the drive [s]
    driver: str = "ISL55110"


CSD = Fet("CSD19538Q3A", 22.8, 4.0, 1.07, 0.047, 337,                                # TI, SON 3.3 x 3.3 mm, 100 V
          (0, 1.5, 4, 6, 6.7, 8, 10, 15, 20, 25, 30, 35, 40, 45, 50, 60, 100),
          (480, 380, 300, 250, 230, 165, 145, 122, 110, 106, 106, 101, 90, 80, 71, 58, 44),
          (48, 40, 31, 25, 22, 13, 12, 11, 10.5, 10.2, 10, 9.6, 9.3, 9, 8.8, 8.5, 7.7), 55,
          4.6, 0.3, 0.5, 1.5, 8.0, 3.2, 1, 100, 5.5)
IRF510 = Fet("IRF510", 1.5, 4.0, 0.5, 0.374, 167,                                    # Vishay, TO-220, 100 V
             (0, 1, 2, 5, 10, 20, 25, 50, 100), (400, 298, 232, 165, 125, 90, 81, 60, 45),
             (140, 92, 62, 38, 25, 17, 15, 12, 10), 350,
             5.0, 4.5, 7.5, 7.5, 10.0, 2.9, 1, 100, 3.5)
# EPC2052 (EPC, bumped die 1.5 x 1.5 mm, 100 V), its gate driven through a Kelvin source connection: the return of
# the driver goes to the source bump next to the gate, so the gate loop shares only 0.05 nH with the drain current.
# r_drv: 2.7 ohm in OUTH and in OUTL of the LMG1020 with its own outputs (0.5 and 0.36 ohm) and the tracks.
# GaN has no body diode: the channel conducts backwards from about 2 V on (V_SD 2.0 V at 0.5 A, typical).
EPC2052 = Fet("EPC2052", 87.7, 2.0, 1.92, 0.0081, 455,
              (0, 5, 10, 12.5, 15, 17.5, 20, 25, 30, 40, 50, 60, 75, 100),
              (470, 450, 395, 340, 285, 258, 245, 230, 221, 207, 196, 190, 187, 185),
              (38, 27, 17, 12, 8, 6.2, 5.4, 4.7, 4.1, 3.4, 3.15, 3.1, 3.1, 3.1), 210,
              0.7, 0.15, 0.05, 1.0, 5.0, 3.3, 1, 100, 2.0, v_rev=2.05, r_rev=0.03, tr=1.0e-9, driver="LMG1020")
HOT = 1.6                   # R_DS(on) of a warm channel (about 100 degC) over 25 degC
VARIANTS = {"1 x EPC2052": (EPC2052, 1), "2 x CSD19538Q3A": (CSD, 2)}
BEST = "1 x EPC2052"


def steps(variant):
    """Time steps of one period: GaN switches faster and needs finer steps around the edges."""
    if VARIANTS[variant][0].driver == "LMG1020":
        return dict(fine=0.05e-9, coarse=0.1e-9)
    return dict(fine=0.1e-9, coarse=0.2e-9)


# network of each band: shunt C at the drain, series C [nF] (a DC block of about 1 ohm), series L [nH], output C [nF].
# Found by --design: least loss with at least 25 W at 11 V across the band, capacitors from E12.
C_SERIES = {"80m": 33.0, "40m": 22.0, "20m": 10.0, "10m": 4.7}
NET = {
    "1 x EPC2052": {"80m": (2.2, 33, 687, 3.3), "40m": (0.82, 22, 388, 1.5), "20m": (0.33, 10, 188, 0.82),
                    "10m": (0.0068, 4.7, 89.3, 0.39)},
    "2 x CSD19538Q3A": {"80m": (2.2, 33, 682, 3.3), "40m": (1.0, 22, 383, 1.5), "20m": (0.39, 10, 185, 0.82),
                        "10m": (0.0082, 4.7, 79.8, 0.47)}}


def driver_loss(fet, n, f, p_gate):
    """Power the drive takes [W]: the gates plus the driver itself. LMG1020 (SNOSD45B): 40 mA at 5 V and 30 MHz
    without load, taken in proportion to f. ISL55110 (FN6228): 135 pF at V_H and 10 pF at V_DD = 5 V per channel,
    3.3 mA."""
    if fet.driver == "LMG1020":
        return p_gate + n * fet.channels * 5.0 * 40e-3 * f / 30e6
    return p_gate + n * fet.channels * (135e-12 * fet.v_drive ** 2 * f + 10e-12 * 25 * f + 3.3e-3 * 5)


# --------------------------------------------------------------------------
# periodic steady state of the stage
# --------------------------------------------------------------------------

NS = 18                     # state variables: currents i, voltages v
IC, VD, ID, IG, VGS, VDS, IR, VB, IS, VCS, VO, I8, V2, I9, V3, I10, VOUT, YL = range(NS)
GAMMA = 1 - 1 / np.sqrt(2)
V0, DV, NV = -20.0, 0.05, 3000                          # grid of the capacitance tables


def cap_tables(fet):
    """C_DS and C_GD [F] against V_DS and V_DG on the grid; below 0 V, C_GD rises to its value in the on state."""
    v = V0 + DV * np.arange(NV)
    vp = np.maximum(v, 0)
    cgd = np.exp(np.interp(vp, fet.v, np.log(fet.crss)))
    cds = np.exp(np.interp(vp, fet.v, np.log(np.array(fet.coss, float) - np.array(fet.crss))))
    neg = v < 0
    cgd[neg] = fet.crss[0] + (fet.cgd_on - fet.crss[0]) * (1 - np.exp(v[neg] / 2.0))
    return cds * 1e-12, cgd * 1e-12


def lookup(tab, v):
    """Value and slope of a table at v."""
    x = np.clip((np.nan_to_num(v) - V0) / DV, 0, NV - 1.001)
    i = x.astype(int)
    d = tab[i + 1] - tab[i]
    return tab[i] + d * (x - i), d / DV


def channel(fet, n, hot, vgs, vds, vth=None):
    """Drain current of n transistors and its derivatives to V_GS and V_DS; smooth from cut-off to the on state."""
    x = (vgs - (fet.vth if vth is None else vth)) / 0.12
    u = np.maximum(0.12 * np.logaddexp(0, x), 1e-7)
    du = 1 / (1 + np.exp(-np.clip(x, -60, 60)))
    a = fet.a * n
    den = 1 + fet.theta * u
    i_sat = a * u ** 2 / den
    g = 1 / (fet.rd * hot / n + 1 / (2 * a * u))
    r = g * vds / i_sat
    d = 1 / np.sqrt(1 + r * r)
    gm = d ** 3 * (vds * g * g / (2 * a * u ** 2) + r ** 3 * a * u * (2 + fet.theta * u) / den ** 2) * du
    return g * vds * d, gm, g * d ** 3


def time_grid(f0, fine=0.1e-9, coarse=0.2e-9, pre=2e-9, post=8e-9):
    """Steps of one period at f0 as fractions of it: fine from pre before to post after both edges of the drive."""
    t = 1 / f0

    def seg(length, h):
        k = max(1, int(np.ceil(length / h - 1e-9)))
        return [length / k / t] * k
    if pre + post >= t / 2:
        return np.array(seg(t, fine))
    return np.array(2 * (seg(post, fine) + seg(t / 2 - pre - post, coarse) + seg(pre, fine)))


def steady(fet, n, lpf, p, frac, newton=12, warm=2, tol=1e-5, wave=False):
    """Periodic steady state for a batch of operating points.

    p: arrays or scalars: f, v (V_ENV) and the network csh, cs, ls, cp; optional the keys below. The shunt
    capacitor csh sits behind lr, rr, the connection from the drain: a short track, or the relay of the band."""
    d = dict(lr=0.3e-9, rr=0.002, c_drain=20e-12,       # connection to the network, strays at the drain
             l_rfc=3e-6, r_rfc=0.01, rp_rfc=6e3,        # RF choke with its core loss
             ql=150.0, z=50.0 + 0j, tr=fet.tr,          # Q of the inductors, load, edge of the drive
             hot=HOT, vg=fet.v_drive, vth=fet.vth, coss=1.0, r_drv=fet.r_drv)
    d.update(p)
    keys = list(d)
    arr = np.broadcast_arrays(*[np.atleast_1d(np.asarray(d[k], complex if k == "z" else float)) for k in keys])
    P = {k: np.ravel(x).copy() for k, x in zip(keys, arr)}
    c1, l2, c3, l4, c5, l6, c7 = lpf
    f, v = P["f"], P["v"]
    B, w, T = f.size, 2 * np.pi * f, 1 / f
    steps = frac.size
    tk = np.concatenate([[0.0], np.cumsum(frac)])[:-1]
    wt = ((frac + np.roll(frac, 1)) / 2)[:, None]       # trapezoidal rule over the period
    ld, ls, lg = fet.ld * 1e-9 / n, fet.ls * 1e-9 / n, fet.lg * 1e-9 / n
    rg = (fet.rg + P["r_drv"]) / n
    det = (ld + ls) * (lg + ls) - ls ** 2               # drain and gate loop share the source inductance
    li = np.array([[(lg + ls) / det, -ls / det], [-ls / det, (ld + ls) / det]])
    rl, xl = P["z"].real, P["z"].imag                   # load: R, with a series L or C
    ind, cap = xl > 1e-9, xl < -1e-9
    l_ld = np.where(ind, xl / w, 1.0)
    c_ld = np.where(cap, -1 / (w * np.where(cap, xl, -1.0)), 1.0)

    A, b = np.zeros((B, NS, NS)), np.zeros((B, NS))     # the linear part: y' = A y + b + transistor and drive
    A[:, IC, VD] = -1 / P["l_rfc"]
    A[:, IC, IC] = -P["r_rfc"] / P["l_rfc"]
    b[:, IC] = v / P["l_rfc"]
    cd = P["c_drain"]
    A[:, VD, IC], A[:, VD, ID], A[:, VD, IR] = 1 / cd, -1 / cd, -1 / cd
    A[:, VD, VD] = -1 / P["rp_rfc"] / cd
    b[:, VD] = v / P["rp_rfc"] / cd
    for r, row in ((ID, 0), (IG, 1)):
        A[:, r, VD], A[:, r, VDS] = li[row, 0], -li[row, 0]
        A[:, r, VGS] = -li[row, 1]
        A[:, r, IG] += -li[row, 1] * rg
    A[:, IR, VD], A[:, IR, VB], A[:, IR, IR] = 1 / P["lr"], -1 / P["lr"], -P["rr"] / P["lr"]
    A[:, VB, IR], A[:, VB, IS] = 1 / P["csh"], -1 / P["csh"]
    A[:, IS, VB], A[:, IS, VCS], A[:, IS, VO] = 1 / P["ls"], -1 / P["ls"], -1 / P["ls"]
    A[:, IS, IS] = -w / P["ql"]
    A[:, VCS, IS] = 1 / P["cs"]
    co = P["cp"] + c1
    A[:, VO, IS], A[:, VO, I8] = 1 / co, -1 / co
    for i, l, v1, v2 in ((I8, l2, VO, V2), (I9, l4, V2, V3), (I10, l6, V3, VOUT)):
        A[:, i, v1], A[:, i, v2], A[:, i, i] = 1 / l, -1 / l, -w / P["ql"]
    A[:, V2, I8], A[:, V2, I9] = 1 / c3, -1 / c3
    A[:, V3, I9], A[:, V3, I10] = 1 / c5, -1 / c5
    A[:, VOUT, I10] = 1 / c7
    A[:, VOUT, VOUT] = np.where(ind, 0, -1 / rl) / c7
    A[:, VOUT, YL] = np.where(ind, -1 / c7, np.where(cap, 1 / rl / c7, 0))      # YL: current of the series L or
    A[:, YL, VOUT] = np.where(ind, 1 / l_ld, np.where(cap, 1 / rl / c_ld, 0))   # voltage of the series C
    A[:, YL, YL] = np.where(ind, -rl / l_ld, np.where(cap, -1 / rl / c_ld, -w))

    cds_t, cgd_t = cap_tables(fet)
    cgs, gd = fet.cgs * 1e-12 * n, n / fet.r_rev        # reverse conduction: knee v_rev, r_rev per transistor
    tr, vg, vth = P["tr"], P["vg"], P["vth"]

    def drive(t):
        tm = np.mod(t + tr / 2, T)
        return vg * (np.clip(tm / tr, 0, 1) - np.clip((tm - T / 2) / tr, 0, 1))

    def transistor(y):
        """Current, its derivatives, the inverse of the capacitance matrix of V_GS and V_DS, and the slopes of C."""
        vgs, vds = y[:, VGS], y[:, VDS]
        i, gm, gds = channel(fet, n, P["hot"], vgs, vds, vth)
        x = (-vds - fet.v_rev) / 0.15
        i = i - gd * 0.15 * np.logaddexp(0, x)
        gds = gds + gd / (1 + np.exp(-np.clip(x, -60, 60)))
        (cgd, dgd), (cds, dds) = lookup(cgd_t, vds - vgs), lookup(cds_t, vds)
        cgd, cds = n * cgd, n * cds * P["coss"]
        c11, c22 = cgs + cgd, cds + cgd
        dt = c11 * c22 - cgd ** 2
        return i, gm, gds, c22 / dt, cgd / dt, c11 / dt, n * dgd, n * dds * P["coss"]

    def rhs(y, vdr, tra):
        i, _, _, k11, k12, k22 = tra[:6]
        r = np.matmul(A, y[:, :, None])[:, :, 0] + b
        r[:, ID] += li[0, 1] * vdr
        r[:, IG] += li[1, 1] * vdr
        net = y[:, ID] - i
        r[:, VGS] = k11 * y[:, IG] + k12 * net
        r[:, VDS] = k12 * y[:, IG] + k22 * net
        return r

    eye = np.eye(NS)[None]

    def period(y, sens=False, rec=None):
        """State after one period and, with sens, its derivative to the state at the start."""
        S = np.broadcast_to(np.eye(NS), (B, NS, NS)).copy() if sens else None
        for k in range(steps):
            h = T * frac[k]
            t = tk[k] * T
            vdr, tra = drive(t), transistor(y)
            i, gm, gds, k11, k12, k22, dgd, dds = tra
            if rec is not None:
                rec(k, y, vdr, i)
            dy = rhs(y, vdr, tra)
            m = dgd * (dy[:, VGS] - dy[:, VDS])         # what the slopes of C_GD and C_DS add to the Jacobian
            q = dds * dy[:, VDS] - m
            J = A.copy()
            J[:, VGS, IG], J[:, VGS, ID], J[:, VDS, IG], J[:, VDS, ID] = k11, k12, k12, k22
            J[:, VGS, VGS], J[:, VDS, VGS] = -k12 * gm + m * (k11 - k12), -k22 * gm + m * (k12 - k22)
            J[:, VGS, VDS], J[:, VDS, VDS] = -k12 * gds - k11 * m - k12 * q, -k22 * gds - k12 * m - k22 * q
            W = np.linalg.inv(eye - (GAMMA * h)[:, None, None] * J)
            s1 = np.matmul(W, dy[:, :, None])[:, :, 0]
            y1 = y + h[:, None] * s1
            s2 = np.matmul(W, (rhs(y1, drive(t + h), transistor(y1)) - 2 * s1)[:, :, None])[:, :, 0]
            y = y + h[:, None] * (1.5 * s1 + 0.5 * s2)
            if sens:
                Q = (W - eye) / GAMMA
                S = S + np.matmul(Q, S + (0.5 - GAMMA) * np.matmul(Q, S))
        return y, S

    y = np.zeros((B, NS))
    y[:, IC], y[:, VCS] = v / 4.0, v
    scale = np.maximum(np.abs(v), 0.5)
    with np.errstate(all="ignore"):
        for _ in range(warm):
            y, _ = period(y)
        best, e_best, step, k = y.copy(), np.full(B, np.inf), np.zeros((B, NS)), np.ones(B)
        for _ in range(newton):                         # Newton; a step that does not help is tried again at a quarter
            y1, S = period(y, sens=True)
            res = y1 - y
            e = np.nan_to_num(np.abs(res).max(axis=1) / scale, nan=np.inf)
            ok = np.flatnonzero(e < e_best)
            if ok.size:
                best[ok], e_best[ok] = y[ok], e[ok]
                d = np.linalg.solve(eye - S[ok], res[ok][:, :, None])[:, :, 0]
                d = np.where(np.isfinite(d).all(axis=1)[:, None], d, res[ok])
                step[ok] = d * np.minimum(1.0, 8.0 * scale[ok] / np.maximum(np.abs(d).max(axis=1), 1e-12))[:, None]
            k = np.where(e <= e_best, 1.0, k / 4)
            if e_best.max() < tol:
                break
            y = best + k[:, None] * step
        y = best
        rows = (("vd", VD), ("vds", VDS), ("vgs", VGS), ("ig", IG), ("ir", IR), ("is", IS), ("vout", VOUT),
                ("yl", YL), ("ic", IC), ("vb", VB), ("vcs", VCS), ("vo", VO), ("i8", I8), ("v2", V2), ("i9", I9),
                ("v3", V3), ("i10", I10))
        R = {k: np.zeros((steps, B)) for k in [name for name, _ in rows] + ["i", "vdr"]}

        def rec(k, y, vdr, i):
            for name, j in rows:
                R[name][k] = y[:, j]
            R["i"][k], R["vdr"][k] = i, vdr
        y2, _ = period(y, rec=rec)

    def mean(x):
        return np.sum(x * wt, axis=0)
    e1 = np.exp(-2j * np.pi * tk)[:, None]
    i_l = np.where(ind, R["yl"], np.where(cap, (R["vout"] - R["yl"]) / rl, R["vout"] / rl))
    harm = [2 * mean(rl * i_l * e1 ** k) for k in (1, 2, 3)]
    i_dc = mean(R["ic"])
    out = dict(err=np.nan_to_num(np.abs(y2 - y).max(axis=1) / scale, nan=1e9), c=harm[0],
               p_out=np.abs(harm[0]) ** 2 / (2 * rl), i_dc=i_dc, p_dc=v * i_dc,
               vds_peak=R["vds"].max(axis=0), vgs_max=R["vgs"].max(axis=0), vgs_min=R["vgs"].min(axis=0),
               i_drain=np.sqrt(mean(R["ir"] ** 2)), i_series=np.sqrt(mean(R["is"] ** 2)),
               i_fet_peak=R["i"].max(axis=0), p_fet=mean(R["vds"] * R["i"]), p_gate=mean(R["vdr"] * R["ig"]),
               p_rg=mean(R["ig"] ** 2) * fet.rg / n,
               h2=20 * np.log10(np.maximum(np.abs(harm[1]), 1e-9) / np.maximum(np.abs(harm[0]), 1e-9)),
               h3=20 * np.log10(np.maximum(np.abs(harm[2]), 1e-9) / np.maximum(np.abs(harm[0]), 1e-9)))
    out["eff"] = out["p_out"] / np.maximum(out["p_dc"], 1e-9)
    if wave:
        out["wave"] = {"t": tk, **R}
    return out


def solve(variant, band, pts, net=None, fine=0.1e-9, coarse=0.2e-9, **kw):
    """Steady state of a list of operating points (dicts of keys of steady(); f and v default to the band centre
    and V_MAX). Points that Newton does not settle from a cold start get 60 periods of run-in."""
    fet, n = VARIANTS[variant]
    b = BANDS[band]
    net = NET[variant][band] if net is None else net
    base = dict(f=(b.lo + b.hi) / 2, v=V_MAX, csh=net[0] * 1e-9, cs=net[1] * 1e-9, ls=net[2] * 1e-9, cp=net[3] * 1e-9)
    keys = {k for p in pts for k in p}
    default = {**dict(lr=0.3e-9, rr=0.002, c_drain=20e-12, ql=150.0, z=50.0 + 0j, tr=fet.tr, hot=HOT, coss=1.0,
                      vg=fet.v_drive, vth=fet.vth, r_drv=fet.r_drv), **base}
    col = {k: np.array([p.get(k, default[k]) for p in pts]) for k in sorted(keys | set(base))}
    grid = time_grid((b.lo + b.hi) / 2, fine, coarse)
    r = steady(fet, n, b.lpf, col, grid, **kw)
    bad = np.flatnonzero(r["err"] > 1e-3)
    if bad.size and not kw:
        r2 = steady(fet, n, b.lpf, {k: x[bad] for k, x in col.items()}, grid, newton=25, warm=60)
        for k in r:
            r[k][bad] = r2[k]
    return r


# --------------------------------------------------------------------------
# search for the networks
# --------------------------------------------------------------------------

E12 = np.array([1.0, 1.2, 1.5, 1.8, 2.2, 2.7, 3.3, 3.9, 4.7, 5.6, 6.8, 8.2])


def e12_near(x, k=3):
    """The k values of E12 nearest to x."""
    s = np.concatenate([E12 * 10.0 ** d for d in range(-4, 3)])
    return np.sort(s[np.argsort(np.abs(np.log(s / x)))[:k]])


def network(x, b, cs):
    """(R_E, X_excess / R_E, external shunt C over 0.1836 / (w R_E)) -> csh, cs, ls, cp [nF, nF, nH, nF]."""
    re, kx, kc = x.T
    w = np.pi * (b.lo + b.hi)
    q = np.sqrt(50 / re - 1)                            # L match from 50 ohm down to R_E
    return np.stack([np.maximum(kc * 0.1836 / (w * re), 3e-12) * 1e9, np.full_like(re, cs),
                     (q * re + kx * re + 1 / (w * cs * 1e-9)) / w * 1e9,
                     np.maximum(q / (w * 50) - b.lpf[0], 5e-12) * 1e9], axis=1)


def cost(variant, band, nets):
    """Worst loss across the band [W], with penalties below 25.2 W and above 33 W and 55 V of drain peak."""
    b = BANDS[band]
    fs = (b.lo, (b.lo + b.hi) / 2, b.hi)
    pts = [dict(f=f, csh=c[0] * 1e-9, cs=c[1] * 1e-9, ls=c[2] * 1e-9, cp=c[3] * 1e-9) for c in nets for f in fs]
    fine = steps(variant)["fine"]                       # coarser steps between the edges for the search
    r = solve(variant, band, pts, net=nets[0], fine=fine, coarse=0.1e-9 if fine < 0.1e-9 else 0.35e-9, newton=7,
              warm=1, tol=3e-4)
    g = {k: r[k].reshape(len(nets), 3) for k in ("p_out", "p_dc", "err", "vds_peak")}
    c = ((g["p_dc"] - g["p_out"]).max(axis=1) + 5 * np.maximum(0, 25.2 - g["p_out"].min(axis=1))
         + 0.5 * np.maximum(0, g["p_out"].max(axis=1) - 33) + 0.3 * np.maximum(0, g["vds_peak"].max(axis=1) - 55))
    return np.where(np.isfinite(c) & (g["err"].max(axis=1) < 5e-3), c, 1e3), g


def design(job):
    """Differential evolution, then the E12 capacitors around the optimum with a finely stepped series L."""
    variant, band = job
    b, cs, rng, size = BANDS[band], C_SERIES[band], np.random.default_rng(7), 24
    lo, hi = np.array([1.8, 0.8, 0.02]), np.array([3.6, 3.0, 1.3])
    x = lo + (hi - lo) * rng.random((size, 3))
    c, _ = cost(variant, band, network(x, b, cs))
    for _ in range(12):
        i1, i2 = rng.integers(0, size, size), rng.integers(0, size, size)
        best = x[np.argsort(c)[:4]][rng.integers(0, 4, size)]
        k = rng.uniform(0.4, 0.9, (size, 1))
        v = x + k * (best - x) + k * (x[i1] - x[i2])
        u = np.clip(np.where(rng.random((size, 3)) < 0.85, v, x), lo, hi)
        cu, _ = cost(variant, band, network(u, b, cs))
        x[cu < c], c[cu < c] = u[cu < c], cu[cu < c]
    opt = network(x[np.argmin(c)][None], b, cs)[0]
    nets = np.array([(csh, cs, ls, cp) for csh in e12_near(opt[0]) for cp in e12_near(opt[3])
                     for ls in opt[2] * np.linspace(0.88, 1.12, 13)])
    c, g = cost(variant, band, nets)
    i = int(np.argmin(c))
    print(f"{variant:16s} {band}: found {np.round(opt, 4).tolist()}, E12 {np.round(nets[i], 4).tolist()}, cost "
          f"{c[i]:.2f}, P {np.round(g['p_out'][i], 1)} W, loss {np.round(g['p_dc'][i] - g['p_out'][i], 1)} W, "
          f"V_DS {np.round(g['vds_peak'][i])} V", flush=True)
    return variant, band, [float(f"{y:.3g}") for y in nets[i]]


# --------------------------------------------------------------------------
# sweeps of the stage
# --------------------------------------------------------------------------

TOLERANCES = {              # recommended stage: changes one at a time
    "warm transistors (nominal)": {}, "cold transistors": dict(hot=1.0),
    "gate drive 4.75 V": dict(vg=4.75), "gate drive 5.25 V": dict(vg=5.25),
    "threshold +1.1 V (maximum of the datasheet)": dict(vth=EPC2052.vth + 1.1),
    "threshold −0.6 V (minimum of the datasheet)": dict(vth=EPC2052.vth - 0.6),
    "C_oss × 1.5 (maximum of the datasheet)": dict(coss=1.5), "edges 2 ns instead of 1 ns": dict(tr=2e-9),
    "gate loop 2 ohm": dict(r_drv=2.0), "gate loop 4.5 ohm": dict(r_drv=4.5),
    "inductor Q 100 instead of 150": dict(ql=100.0),
    "series L −5 %": dict(k_ls=0.95), "series L +5 %": dict(k_ls=1.05), "shunt C +10 %": dict(k_csh=1.1)}
RELAY = dict(lr=8e-9, rr=0.03, c_drain=35e-12)          # both contacts of a telecom relay, and four relays of strays
KEEP = ("p_out", "eff", "p_dc", "i_dc", "vds_peak", "vgs_max", "vgs_min", "i_drain", "i_series", "i_fet_peak",
        "p_fet", "p_gate", "p_rg", "h2", "h3", "err")


def pick(r, s, keys=KEEP):
    return {k: [float(f"{x:.5g}") for x in r[k][s]] for k in keys}


def sweep(job):
    """Every operating point of one transistor type on one band."""
    variant, band = job
    b, (fet, n), t0 = BANDS[band], VARIANTS[variant], time.time()
    mid = (b.lo + b.hi) / 2
    fs, f3 = np.linspace(b.lo, b.hi, 7), [b.lo, mid, b.hi]
    gam = [((s - 1) / (s + 1)) * np.exp(1j * np.deg2rad(a)) for s in SWR for a in ANG]
    pts = ([dict(f=f) for f in fs] + [dict(f=f, hot=1.0) for f in f3] + [dict(v=v) for v in V_CHAR]
           + [dict(f=f, z=50 * (1 + g) / (1 - g)) for f in f3 for g in gam])
    r = solve(variant, band, pts, **steps(variant))
    i = np.cumsum([0, len(fs), 3, len(V_CHAR), 3 * len(gam)])
    s = [slice(x, y) for x, y in zip(i, i[1:])]
    c = r["c"][s[2]].round(5)
    char = dict(v=V_CHAR.tolist(), re=c.real.tolist(), im=c.imag.tolist(),
                **pick(r, s[2], ("p_out", "eff", "i_dc", "p_fet")))
    out = dict(variant=variant, band=band, f=fs.tolist(), hot=pick(r, s[0]), cold=pick(r, s[1]), char=char, swr={})
    for k in ("vds_peak", "p_fet", "p_out", "i_dc", "i_series", "err"):
        g = r[k][s[3]].reshape(3, len(SWR), len(ANG))
        out["swr"][k + "_max"] = [float(f"{x:.4g}") for x in g.max(axis=(0, 2))]
        out["swr"][k + "_min"] = [float(f"{x:.4g}") for x in g.min(axis=(0, 2))]
    edge = [0, 3, 6]
    v25 = V_MAX * np.sqrt(P_PEP / r["p_out"][edge])                      # a carrier of 25 W; P goes with V_ENV^2
    pts = [dict(f=f, v=v) for f, v in zip(f3, v25)]
    if variant == BEST:
        csh, _, ls, _ = NET[variant][band]
        for c in TOLERANCES.values():
            c = dict(c)
            c.update(ls=ls * 1e-9 * c.pop("k_ls", 1.0), csh=csh * 1e-9 * c.pop("k_csh", 1.0))
            pts += [dict(f=f, **c) for f in f3]
    r = solve(variant, band, pts, **steps(variant))
    out["at25"] = dict(v=v25.round(3).tolist(), **pick(r, slice(0, 3)),
                       p_drive=[float(driver_loss(fet, n, f, g)) for f, g in zip(f3, r["p_gate"][:3])])
    if variant == BEST:
        out["tolerances"] = {c: {"p_out_min": float(r["p_out"][3 * k + 3:3 * k + 6].min()),
                                 "eff": [float(x) for x in r["eff"][3 * k + 3:3 * k + 6]],
                                 "vds_peak_max": float(r["vds_peak"][3 * k + 3:3 * k + 6].max()),
                                 "p_fet_max": float(r["p_fet"][3 * k + 3:3 * k + 6].max())}
                             for k, c in enumerate(TOLERANCES)}
        st = steps(variant)                         # the relay rings with the transistor: finer steps
        r = solve(variant, band, [dict(f=f, ls=ls * 1e-9 - RELAY["lr"], **RELAY) for f in f3],
                  fine=0.7 * st["fine"], coarse=0.7 * st["coarse"])
        out["relay_at_drain"] = pick(r, slice(0, 3), ("p_out", "eff", "vds_peak", "p_fet", "i_drain", "err"))
    res = max(max(out[k]["err"]) for k in ("hot", "cold", "at25"))
    print(f"{variant:16s} {band}  {time.time() - t0:3.0f} s, residual {res:.0e}", flush=True)
    return out


# --------------------------------------------------------------------------
# class AB for comparison, envelope converter, IMD
# --------------------------------------------------------------------------

def class_ab(i_q=0.1, n=2, r_dd=12.5, eta_out=0.94):
    """Push-pull class AB with n x IRF510 per side at 13.8 V and a 1:4 transformer, quasi-static: no capacitances, so
    no AM-PM, and power and efficiency are upper limits. i_q: bias per transistor [A]; eta_out: transformer and
    low-pass (assumption)."""
    def bisect(g, lo, hi):
        for _ in range(50):
            m = (lo + hi) / 2
            up = g(m) < 0
            lo, hi = np.where(up, m, lo), np.where(up, hi, m)
        return (lo + hi) / 2
    v = V_SUPPLY
    vb = float(bisect(lambda x: channel(IRF510, n, HOT, x, np.array(v))[0] - n * i_q, np.array(0.0), np.array(10.0)))
    a = np.linspace(0, 9, 181)[:, None]
    cos = np.cos(2 * np.pi * (np.arange(256) + 0.5) / 256)[None]
    sides = lambda u: (channel(IRF510, n, HOT, vb + a * cos, v - u)[0], channel(IRF510, n, HOT, vb - a * cos, v + u)[0])
    u = bisect(lambda x: x - r_dd / 4 * np.subtract(*sides(x)), np.full((181, 256), -v), np.full((181, 256), v))
    u1 = 2 * np.mean(u * cos, axis=1)
    return dict(a=a[:, 0], y=u1, p_out=eta_out * u1 ** 2 / (2 * r_dd / 4), p_dc=v * np.mean(sum(sides(u)), axis=1),
                v_bias=vb)


def envelopes():
    """Envelope of a carrier, a two-tone signal and the speech-like noise of sim/polar, as a fraction of the peak."""
    import polarsim as ps
    import study as st
    x = np.abs(ps.simulate(dc.replace(st.SPEECH, seed=1)).x0)
    return {"carrier": np.ones(1), "two-tone": np.cos(np.linspace(0, np.pi / 2, 2001)), "speech": x / x.max()}


def heat_by_signal(amp, total, drive):
    """Mean heat [W] at 25 W PEP: class AB from its characteristic, the class E stage (total at a carrier, of which
    drive does not depend on the signal) in proportion to the power."""
    y25, out = np.interp(P_PEP, amp["p_out"], amp["y"]), {}
    for k, e in envelopes().items():
        p_dc = np.interp(e * y25, amp["y"], amp["p_dc"])
        m = float(np.mean(e ** 2))
        out[k] = {"mean_power_W": round(P_PEP * m, 1), "class_ab_W": round(float(np.mean(p_dc)) - P_PEP * m, 1),
                  "class_e_W": {b: round(drive[b] + (total[b] - drive[b]) * m, 1) for b in total}}
    return out


def two_tone(s):
    """IMD3, IMD5 and IMD7 [dBc] of a static characteristic s(A), A in 0..1, driven with two equal tones."""
    ph = 2 * np.pi * (np.arange(4096) + 0.5) / 4096
    y = np.sign(np.cos(ph)) * s(np.abs(np.cos(ph)))
    c = [abs(np.mean(y * np.cos(k * ph))) for k in (1, 3, 5, 7)]
    return [round(float(20 * np.log10(x / c[0])), 1) for x in c[1:]]


FILTER = ce.EnvFilter(l1=22e-6, r1=0.03, c2=1.8e-6, l3=15e-6, r3=0.025, c4=390e-9, r_sh=0.02, c69=10e-9,
                      l_rfc=3e-6, r_rfc=0.01)           # the filter of v0.2 scaled from 20 to 3.7 ohm; film capacitors
BUCK = dict(r_on=0.015, t_overlap=20e-9, q_sw=20e-9, q_gate=20e-9)      # ordinary 30 V FETs, warm; assumptions


def converter_loss(v, i):
    """Loss of the synchronous buck with its filter [W] at v, i from 13.8 V."""
    r = BUCK["r_on"] + FILTER.r1 + FILTER.r3 + FILTER.r_sh
    sw = (V_SUPPLY * i * BUCK["t_overlap"] + V_SUPPLY * BUCK["q_sw"] / 2 + V_SUPPLY * BUCK["q_gate"]) * FILTER.fsw
    return i ** 2 * r + sw


def converter(r_dc):
    """Response of the envelope filter into the DC load of the stage."""
    f = np.linspace(1, 60e3, 6000)
    h = ce.env_response(FILTER, f, r_dc)
    g = 20 * np.log10(np.abs(h / h[0]))
    gd = ce.group_delay(f, h)
    low = f <= 20e3
    return {"r_dc": round(float(r_dc), 2), "f3_kHz": round(float(f[np.argmax(g < -3)]) / 1e3, 1),
            "gain_20k_dB": [round(float(g[low].min()), 2), round(float(g[low].max()), 2)],
            "delay_us": round(float(gd[0]) * 1e6, 1), "delay_var_us": round(float(np.ptp(gd[low])) * 1e6, 1),
            "att_pwm_dB": round(float(20 * np.log10(abs(ce.env_response(FILTER, [FILTER.fsw], r_dc)[0] / h[0]))), 1)}


def imd(job):
    """Two-tone IMD of one characteristic in the polar model, as in polar_check.py: ideal phase path, 384 kHz PWM,
    the envelope filter into the DC load of the stage; 25 W PEP at V_ENV = 11 V."""
    import polarsim as ps
    import study as st
    variant, band, v, c, r_dc = job
    v, c = np.array(v) / V_MAX, np.array(c)
    c = c / (np.interp(1.0, v, c.real) + 1j * np.interp(1.0, v, c.imag))
    h0 = abs(ce.env_response(FILTER, [1e-3], r_dc)[0])
    env = dc.replace(st.ENV_PWM, lc_h=lambda f: ce.env_response(FILTER, np.maximum(f, 1e-3), r_dc) / h0)
    out = {}
    for name, pa in (("uncorrected", ps.PA(table=(v, c))),
                     ("predistorted", ps.PA(table=(v, c), predist="full", cal_err=0.1))):
        m = st.tt_avg(ph=ps.Phase(), env=env, pa=pa, n=4)
        out[name] = [round(float(m[k]), 1) for k in ("imd3", "imd5", "imd7")]
    print(f"{variant:16s} {band}  IMD3 {out['uncorrected'][0]} dBc, predistorted {out['predistorted'][0]} dBc",
          flush=True)
    return variant, band, out


# --------------------------------------------------------------------------
# netlist for the cross-check with ngspice
# --------------------------------------------------------------------------

def netlist(variant, band, cycles=160):
    """The stage at the band centre as an ngspice netlist: the same transistor model and capacitance tables."""
    (fet, n), b = VARIANTS[variant], BANDS[band]
    csh, cs, ls, cp = NET[variant][band]
    f = (b.lo + b.hi) / 2
    t, c1, l2, c3, l4, c5, l6, c7 = 1 / f, *b.lpf
    r = lambda l: 2 * np.pi * f * l / 150               # series resistance for Q = 150
    grid = V0 + DV * np.arange(NV)

    def charge(c):
        q = np.concatenate([[0], np.cumsum((c[1:] + c[:-1]) / 2 * DV)])
        q -= np.interp(0, grid, q)
        at = np.concatenate([np.arange(-15, 12, 0.25), np.arange(12, 60, 1.0), np.arange(60, 125, 5.0)])
        return ",".join(f"{x:g},{y * 1e12 * n:.6g}" for x, y in zip(at, np.interp(at, grid, q)))
    cds, cgd = cap_tables(fet)
    return "\n".join([
        f"* {variant}, class E stage of pa25.py on {band}, {f / 1e6:.3f} MHz", f"Vdd vdd 0 {V_MAX}",
        f"Lc vdd c1 3u IC={V_MAX / 4}", "Rc c1 d 0.01", "Rp vdd d 6k", "Cb d 0 20p",
        f"Vdr dr 0 PULSE(0 {fet.v_drive} {t / 2 - fet.tr / 2} {fet.tr} {fet.tr} {t / 2 - fet.tr} {t})",
        f"Rg dr g0 {(fet.rg + fet.r_drv) / n}", f"Lg g0 g {fet.lg / n}n", f"Ld d x {fet.ld / n}n",
        f"Ls s 0 {fet.ls / n}n",
        f"Bu u 0 V = max(0.12*ln(1+exp(min((V(g,s)-{fet.vth})/0.12,200))),1e-7)",
        f"Bis is 0 V = {fet.a * n}*V(u)*V(u)/(1+{fet.theta}*V(u))",
        f"Bgo go 0 V = 1/({fet.rd * HOT / n}+1/(2*{fet.a * n}*V(u)))",
        "Bch x s I = V(go)*V(x,s)/sqrt(1+(V(go)*V(x,s)/V(is))^2)",
        f"Bdi s x I = {n / fet.r_rev * 0.15}*ln(1+exp(min((-V(x,s)-{fet.v_rev})/0.15,200)))",
        f"Cgs g s {fet.cgs * n}p", f"Cds x s Q='1e-12*pwl(V(x,s),{charge(cds)})'",
        f"Cgd x g Q='1e-12*pwl(V(x,g),{charge(cgd)})'", "Lr d b1 0.3n", "Rr b1 b 2m", f"Csh b 0 {csh}n",
        f"Cs b m {cs}n IC={V_MAX}", f"Lss m m1 {ls}n", f"Rss m1 o {r(ls * 1e-9)}", f"Cp o 0 {cp * 1e-9 + c1}",
        f"L2 o o1 {l2}", f"R2 o1 p {r(l2)}", f"C3 p 0 {c3}", f"L4 p o2 {l4}", f"R4 o2 q {r(l4)}", f"C5 q 0 {c5}",
        f"L6 q o3 {l6}", f"R6 o3 out {r(l6)}", f"C7 out 0 {c7}", "Rl out 0 50",
        ".options method=gear maxord=2 reltol=1e-4 abstol=1e-9 vntol=1e-6",
        f".tran {t / 400} {cycles * t} {(cycles - 4) * t} {t / 400} UIC", ".end"])


# --------------------------------------------------------------------------
# summary, figures
# --------------------------------------------------------------------------

def summarise(runs, amp, imds):
    """The numbers of README.md from the raw sweeps."""
    i25 = int(np.argmax(amp["p_out"] >= P_PEP))
    frac = (P_PEP - amp["p_out"][i25 - 1]) / (amp["p_out"][i25] - amp["p_out"][i25 - 1])
    p_dc = float(amp["p_dc"][i25 - 1] + frac * (amp["p_dc"][i25] - amp["p_dc"][i25 - 1]))
    comp = amp["y"] / amp["a"].clip(1e-9) / np.max((amp["y"] / amp["a"].clip(1e-9))[2:])
    k1 = int(np.flatnonzero(comp[2:] >= 10 ** (-1 / 20))[-1]) + 2
    out = {"class_ab": {"p_max_W": round(float(amp["p_out"].max()), 1), "p_1dB_W": round(float(amp["p_out"][k1]), 1),
                        "p_dc_at_25W": round(p_dc, 1), "heat_at_25W": round(p_dc - P_PEP, 1),
                        "bias_A": 0.4, "imd": amp["imd"]}, "stages": {}}
    tot, drv = {}, {}
    for r in runs:
        variant, band = r["variant"], r["band"]
        fet, n = VARIANTS[variant]
        a = r["at25"]
        conv = [converter_loss(v, i) for v, i in zip(a["v"], a["i_dc"])]
        heat = {"transistors": a["p_fet"], "driver": a["p_drive"],
                "network and low-pass": [d - o - t for d, o, t in zip(a["p_dc"], a["p_out"], a["p_fet"])],
                "envelope converter": conv}
        total = np.sum([heat[k] for k in heat], axis=0)
        w = int(np.argmax(total))
        vpk = r["swr"]["vds_peak_max"]
        s = {"net_nF_nH": NET[variant][band], "p_out_W": [min(r["hot"]["p_out"]), max(r["hot"]["p_out"])],
             "eff": [min(r["hot"]["eff"]), max(r["hot"]["eff"])], "r_dc": round(V_MAX / r["hot"]["i_dc"][3], 2),
             "i_dc_A": max(r["hot"]["i_dc"]), "vds_peak_V": max(r["hot"]["vds_peak"]),
             "gate_V": [min(r["hot"]["vgs_min"]), max(r["hot"]["vgs_max"])], "i_series_A": max(r["hot"]["i_series"]),
             "i_drain_A": max(r["hot"]["i_drain"]), "h2_h3_dBc": [max(r["hot"]["h2"]), max(r["hot"]["h3"])],
             "residual": max(max(r["hot"]["err"]), max(r["swr"]["err_max"])),
             "at_25W": {"v_env": a["v"], "worst_point": ("lower edge", "centre", "upper edge")[w],
                        "heat_W": {k: round(float(x[w]), 2) for k, x in heat.items()},
                        "total_W": round(float(total[w]), 1), "total_centre_W": round(float(total[1]), 1),
                        "per_fet_W": round(max(a["p_fet"]) / n, 2),
                        "rth_ja_max_K_per_W": round((125 - 40) / (max(a["p_fet"]) / n), 0),
                        "i_supply_A": round(float((P_PEP + total[w]) / V_SUPPLY), 2)},
             "swr": {"swr": list(SWR), "vds_peak_V": vpk,
                     "v_env_drain_limit": [round(min(V_MAX, V_MAX * 0.9 * fet.vds_max / v), 1) for v in vpk],
                     "v_env_loss_limit": [round(float(min(V_MAX, V_MAX * np.sqrt(P_LIMIT / x))), 1)
                                          for x in r["swr"]["p_fet_max"]],
                     "p_fet_W": r["swr"]["p_fet_max"], "p_out_W": [r["swr"]["p_out_min"], r["swr"]["p_out_max"]]},
             "ampm_1V_deg": round(float(np.rad2deg(np.angle((r["char"]["re"][4] + 1j * r["char"]["im"][4])
                                                            / (r["char"]["re"][44] + 1j * r["char"]["im"][44])))), 1),
             "feedthrough_dB": round(20 * np.log10(abs(r["char"]["re"][0] + 1j * r["char"]["im"][0])
                                                   / abs(r["char"]["re"][44] + 1j * r["char"]["im"][44])), 1),
             "imd": imds.get((variant, band))}
        for k in ("tolerances", "relay_at_drain"):
            if k in r:
                s[k] = r[k]
        if variant == BEST:
            s["envelope_filter"] = converter(V_MAX / r["hot"]["i_dc"][3])
            tot[band], drv[band] = float(total[w]), float(heat["driver"][w])
        out["stages"].setdefault(variant, {})[band] = json.loads(json.dumps(s),
                                                                 parse_float=lambda x: float(f"{float(x):.4g}"))
    out["heat_by_signal"] = heat_by_signal(amp, tot, drv)
    return out


def report(s):
    for variant, bands in s["stages"].items():
        print(f"\n{variant}\nband   P at 11 V [W]  eff [%]     V_DS  gate [V]    I_DC  "
              "25 W: FET  drive  net   conv  = heat    supply  IMD3 raw/predistorted")
        for band, r in bands.items():
            p, e, g, h, m = r["p_out_W"], r["eff"], r["gate_V"], r["at_25W"], r["imd"]
            print(f"{band:5s}  {p[0]:5.1f}-{p[1]:4.1f}   {100 * e[0]:5.1f}-{100 * e[1]:4.1f}  {r['vds_peak_V']:5.1f}  "
                  f"{g[0]:4.1f}..{g[1]:4.1f}  {r['i_dc_A']:5.2f}  "
                  + " ".join(f"{x:6.2f}" for x in h["heat_W"].values())
                  + f" = {h['total_W']:5.1f} W  {h['i_supply_A']:.2f} A  "
                  f"{m['uncorrected'][0]} / {m['predistorted'][0]} dBc")
    c = s["class_ab"]
    print(f"\nclass AB, 4 x IRF510 at {V_SUPPLY} V: up to {c['p_max_W']} W, 1 dB compression at {c['p_1dB_W']} W, "
          f"heat at 25 W {c['heat_at_25W']} W, IMD {c['imd']}\nheat by signal: {s['heat_by_signal']}")


def plot(d):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    C = ["#257de0", "#f47230", "#00b894", "#f2a600"]
    INK, INK2, GRID, AXIS = "#191919", "#666666", "#e7e7e7", "#c2c2c2"
    plt.rcParams.update({
        "figure.dpi": 100, "savefig.dpi": 150, "font.size": 10, "font.family": "sans-serif", "text.color": INK,
        "axes.edgecolor": AXIS, "axes.labelcolor": INK2, "axes.titlecolor": INK, "axes.titlesize": 11,
        "axes.titleweight": "bold", "axes.titlelocation": "left", "axes.spines.top": False,
        "axes.spines.right": False, "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.8,
        "axes.axisbelow": True, "xtick.color": INK2, "ytick.color": INK2, "legend.frameon": False, "legend.fontsize": 9,
        "legend.labelcolor": INK, "lines.linewidth": 2.0, "lines.markersize": 6,
        "lines.solid_capstyle": "round", "lines.solid_joinstyle": "round",
        "lines.markeredgecolor": "white", "lines.markeredgewidth": 1.2})
    runs, stages = d["runs"], d["summary"]["stages"]
    get = lambda v, b: next((r for r in runs if r["variant"] == v and r["band"] == b), None)
    label = lambda v: v.replace(" x ", " × ")
    title = lambda b: "11 m and 10 m" if b == "10m" else b.replace("m", " m")

    # power and efficiency across each band
    fig, axs = plt.subplots(2, 4, figsize=(14, 6), sharey="row")
    for k, band in enumerate(BANDS):
        for i, variant in enumerate(VARIANTS):
            r = get(variant, band)
            if r is None:
                continue
            f = np.array(r["f"]) / 1e6
            axs[0, k].plot(f, r["hot"]["p_out"], color=C[i], label=label(variant))
            axs[1, k].plot(f, 100 * np.array(r["hot"]["eff"]), color=C[i])
        axs[0, k].axhline(P_PEP, color=INK2, lw=1.5, ls=(0, (6, 4)))
        axs[0, k].set(title=title(band), ylim=(0, 40))
        if band == "10m":                               # 11 m: TX into a dummy load once JP203 is cut
            lo, hi = (x / 1e6 for x in RX_ONLY["11m"][:2])
            for ax in axs[:, k]:
                ax.axvspan(lo, hi, color=GRID, lw=0)
            axs[0, k].text((lo + hi) / 2, 1.0, "11 m", color=INK2, fontsize=9, ha="center")
        axs[1, k].set(xlabel="MHz", ylim=(60, 100))
    axs[0, 0].text(BANDS["80m"].lo / 1e6, P_PEP - 0.7, "target 25 W", color=INK2, fontsize=9, va="top")
    axs[0, 0].set_ylabel("Output power at V_ENV = 11 V [W]")
    axs[1, 0].set_ylabel("Drain efficiency [%]")
    h, l = axs[0, 0].get_legend_handles_labels()
    fig.legend(h, l, loc="upper center", ncol=3, bbox_to_anchor=(0.5, 1.0))
    fig.tight_layout(rect=(0, 0, 1, 0.95))
    fig.savefig(OUT / "fig9_pa25_bands.png")
    plt.close(fig)

    # heat with a 25 W carrier, worst point of the band
    parts = ("transistors", "driver", "network and low-pass", "envelope converter")
    fig, axs = plt.subplots(1, 4, figsize=(14, 3.6), sharex=True, sharey=True)
    rows = [*VARIANTS, "class AB"]
    name = {**{v: label(v) for v in VARIANTS}, "class AB": "class AB, 4 × IRF510,\nbest case"}
    ab = d["summary"]["class_ab"]
    for ax, band in zip(axs, BANDS):
        for y, variant in enumerate(rows):
            if variant == "class AB":
                out = P_PEP * (1 / 0.94 - 1)            # transformer and low-pass, as in class_ab()
                heat = {"transistors": ab["heat_at_25W"] - out, "network and low-pass": out}
            elif band in stages.get(variant, {}):
                heat = stages[variant][band]["at_25W"]["heat_W"]
            else:
                ax.text(0.3, y, "does not reach 25 W", va="center", color=INK2, fontsize=9,
                        bbox=dict(facecolor="white", edgecolor="none", pad=2))
                continue
            x = 0.0
            for i, part in enumerate(parts):
                w = heat.get(part, 0.0)
                ax.barh(y, w, left=x, height=0.5, color=C[i], edgecolor="white", linewidth=1.5,
                        label=part if y == 0 else None)
                x += w
            ax.text(x + 0.3, y, f"{x:.0f} W", va="center", color=INK, fontsize=9)
        ax.set(title=title(band), xlabel="Heat at 25 W [W]", xlim=(0, 21))
        ax.set_yticks(range(len(rows)), [name[v] for v in rows])
        ax.grid(axis="y", visible=False)
        ax.tick_params(axis="y", length=0, labelcolor=INK)
    axs[0].invert_yaxis()
    h, l = axs[0].get_legend_handles_labels()
    fig.legend(h, l, loc="upper center", ncol=4, bbox_to_anchor=(0.5, 1.01))
    fig.tight_layout(rect=(0, 0, 1, 0.92))
    fig.savefig(OUT / "fig10_pa25_heat.png")
    plt.close(fig)

    # the recommended stage: AM-AM, AM-PM, drain peak and loss into a mismatch
    fig, axs = plt.subplots(1, 4, figsize=(14, 3.9))
    for i, band in enumerate(BANDS):
        r = get(BEST, band)
        v = np.array(r["char"]["v"])
        c = np.array(r["char"]["re"]) + 1j * np.array(r["char"]["im"])
        k = int(np.argmin(np.abs(v - V_MAX)))
        lb = title(band)
        axs[0].plot(v, 100 * (np.abs(c) / abs(c[k]) - v / v[k]), color=C[i], label=lb)
        axs[1].plot(v[2:], np.rad2deg(np.unwrap(np.angle(c / c[k]))[2:]), color=C[i], label=lb)
        s = r["swr"]
        axs[2].plot((1.0, *SWR), [max(r["hot"]["vds_peak"]), *s["vds_peak_max"]], color=C[i], marker="o", label=lb)
        axs[3].plot((1.0, *SWR), [max(r["hot"]["p_fet"]), *s["p_fet_max"]], color=C[i], marker="o", label=lb)
    axs[0].set(title="AM-AM: off a straight line", xlabel="V_ENV [V]", ylabel="% of the amplitude at 11 V")
    axs[1].set(title="AM-PM", xlabel="V_ENV [V]", ylabel="degrees, 0 at 11 V")
    axs[2].axhline(100, color=INK2, lw=1.5, ls=(0, (6, 4)))
    axs[2].text(1.0, 101, "rating 100 V", color=INK2, fontsize=9, va="bottom")
    axs[2].set(title="Drain peak", xlabel="SWR, worst phase", ylabel="V at V_ENV = 11 V", ylim=(0, 115))
    axs[3].axhline(P_LIMIT, color=INK2, lw=1.5, ls=(0, (6, 4)))
    axs[3].text(3.0, P_LIMIT - 0.4, "continuous: 5 W", color=INK2, fontsize=9, ha="right", va="top")
    axs[3].set(title="Loss of the transistor", xlabel="SWR, worst phase", ylabel="W at V_ENV = 11 V",
               ylim=(0, None))
    h, l = axs[0].get_legend_handles_labels()
    fig.legend(h, l, loc="upper center", ncol=4, bbox_to_anchor=(0.5, 1.01))
    fig.tight_layout(rect=(0, 0, 1, 0.92))
    fig.savefig(OUT / "fig11_pa25_stage.png")
    plt.close(fig)


def main():
    if "--plot" in sys.argv:
        d = json.loads((OUT / "pa25.json").read_text(encoding="utf-8"))
        report(d["summary"])
        return plot(d)
    if "--netlist" in sys.argv:
        return print(netlist(BEST, sys.argv[sys.argv.index("--netlist") + 1]))
    jobs = [(v, b) for b in BANDS for v in VARIANTS]     # the long runs first
    with Pool(max(1, min(10, (os.cpu_count() or 4) - 2))) as pool:
        if "--design" in sys.argv:
            for v, b, n in pool.imap_unordered(design, jobs):
                print(f"    {v!r}, {b!r}: {tuple(n)}", flush=True)
            return None
        runs = pool.map(sweep, [(v, b) for v, b in jobs if b in NET[v]], chunksize=1)
        imds = {(v, b): x for v, b, x in pool.imap_unordered(imd, [
            (r["variant"], r["band"], r["char"]["v"], [complex(x, y) for x, y in zip(r["char"]["re"], r["char"]["im"])],
             V_MAX / r["hot"]["i_dc"][3]) for r in runs])}
    amp = class_ab()
    import polarsim as ps
    a25, y25 = (float(np.interp(P_PEP, amp["p_out"], amp[k])) for k in ("a", "y"))
    pa = ps.PA(table=(amp["a"] / a25, amp["y"] / y25 + 0j))
    pre = ps.Predistorter(dc.replace(pa, predist="full", cal_err=0.1))
    amp["imd"] = {"uncorrected": two_tone(lambda x: ps.pa_char(x, pa)),
                  "predistorted": two_tone(lambda x: ps.pa_char(pre(x)[0], pa))}
    d = {"summary": summarise(runs, amp, imds), "runs": runs}
    OUT.mkdir(exist_ok=True)
    (OUT / "pa25.json").write_text(json.dumps(d, separators=(",", ":")).replace('{"variant"', '\n{"variant"') + "\n",
                                   encoding="utf-8", newline="\n")
    report(d["summary"])
    return plot(d)


if __name__ == "__main__":
    main()
