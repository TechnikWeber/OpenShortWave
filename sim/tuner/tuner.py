"""Automatic antenna tuner under the radio (docs/01-architecture.md §5.2): an L network of binary-stepped coils and
capacitors, each switched by a bistable relay, and one relay that puts the capacitors at the input or at the output.
The radio tunes it at about 1 W with its own coupler; the tuner takes I²C and +5 V from the accessory port J903.

Per transmit band (80, 40, 20, 10 m, sim/bands.py) at the band centre:

- coverage: the best SWR the network reaches for every load of the Smith chart, with the values of N7DDC's ATU-100
  (seven coils, 8.5 µH; seven capacitors, 1.87 nF) and with two extensions: an eighth coil of 9 µH, and an eighth
  capacitor of 2.2 nF on top of it;
- loss of the network (toroid Q, relay contacts, capacitor ESR) and the stress at 5 W and at 25 W: current in the
  series branch, voltage at the capacitors and across open relay contacts;
- power into the antenna against the SWR, without the tuner (firmware limits from sim/pa/results/thermal_raw.json)
  and with it;
- the tuning run of the radio on random loads: coarse grid, then a local search; steps, relay pulses and time;
- the supply from J903: relay pulses against the polyfuse F901 and the 5 V regulator U101;
- the extra loss of a coax at high SWR, which a tuner at the radio cannot take away.

The model and its assumptions are in sim/tuner/README.md.

Run:  python3 sim/tuner/tuner.py      (about three minutes; figures and results.json go to sim/tuner/results/)
"""
import json
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
from bands import BANDS                     # noqa: E402

OUT = HERE / "results"
PA_RAW = HERE.parent / "pa" / "results" / "thermal_raw.json"
R0 = 50.0

# ---------------------------------------------------------------------------------------------- the network
ATU100_L = (0.05e-6, 0.1e-6, 0.22e-6, 0.45e-6, 1.0e-6, 2.2e-6, 4.5e-6)      # N7DDC ATU-100, 7 x 7 version
ATU100_C = (10e-12, 22e-12, 47e-12, 100e-12, 220e-12, 470e-12, 1000e-12)
BIN_L = tuple(0.035e-6 * 2 ** k for k in range(9))      # 0.035 ... 8.96 µH, 17.9 µH in all
BIN_C = tuple(5e-12 * 2 ** k for k in range(9))         # 5 ... 1280 pF, 2.56 nF in all
VARIANTS = {                # name: coils, capacitors
    "ATU-100 values (7 L, 7 C)": (ATU100_L, ATU100_C),
    "ATU-100 and a 9 µH coil (8 L, 7 C)": (ATU100_L + (9.0e-6,), ATU100_C),
    "binary steps (9 L, 9 C)": (BIN_L, BIN_C),
}
PROPOSAL = "binary steps (9 L, 9 C)"

Q_L = 120.0                 # toroids, as the low-pass of 80 m in sim/filters; assumption
C_WIND = 2e-12              # winding capacitance of a toroid; assumption, as in sim/filters
C_OPEN = 1e-12              # across an open relay contact: TE Axicom IM, max. 1 pF (datasheet)
L_CONTACT = 10e-9           # a closed relay contact with its pads; assumption, as in sim/filters
R_CONTACT = 0.1             # ohm, a closed contact at RF (IM: < 50 mOhm at DC, datasheet); assumption
ESL_C = 1.5e-9              # a 1 kV C0G capacitor (1206/1812) with its via; assumption
Q_C = 1000.0                # C0G; assumption
C_STRAY = 5e-12             # at the input and at the output: jack, tracks, the side relay; assumption

SWR_OK = 1.3                # tuning target: full power of the 5 W stage on every band (40 m: up to SWR 1.27)
SWR_STOP = 1.1              # the local search stops here
SWR_REGION = 10.0           # the part of the Smith chart the coverage is counted in

# ---------------------------------------------------------------------------------------------- relays, supply
RELAYS = {                  # bistable relays; coil data from the datasheets, the drivers are assumptions
    "TE IM43, 5 V coil, one coil": {"coil_ohm": 250.0, "set_V": 3.75, "coils": 1,
                                    "drive": "two push-pull outputs, 74LVC244A at 5 V", "r_drive": (20.0, 50.0)},
    "TE IM42, 4.5 V coil on 5 V, one coil": {"coil_ohm": 203.0, "set_V": 3.38, "coils": 1,
                                             "drive": "two push-pull outputs, 74LVC244A at 5 V",
                                             "r_drive": (20.0, 50.0)},
    "Panasonic TQ2-L2-5V, two coils": {"coil_ohm": 125.0, "set_V": 3.75, "coils": 2,
                                       "drive": "one channel of a TBD62083A", "r_drive": (3.3, 5.0)},
}
MONOSTABLE_MA = 28.0        # TE IM03, 5 V, 178 ohm, 140 mW: what one relay would draw all the time
T_PULSE = 10e-3             # set or reset pulse per relay; assumption (operate time of the IM: max. 3 ms)
T_SETTLE = 5e-3             # bounce, IM max. 5 ms
T_MEASURE = 3e-3            # envelope up to about 1 W, FWD and REF averaged, envelope down
U101_IN = 13.8
F901_HOLD = {23: 0.10, 40: 0.08, 50: 0.07, 60: 0.06, 70: 0.05}  # A, Bourns MF-NSMF010 derating table
F901_R = (1.35, 15.0)       # ohm, Rmin and R1max (after a trip), Bourns
I_LOGIC = 2e-3              # two TCA9555 and the 3.3 V LDO, busy; under 0.1 mA idle
ACC_CONTINUOUS = 0.05       # A, what J903 may draw for good: U101 already runs warm (design.py)


def f_centre(b):
    return (b.lo + b.hi) / 2


# Codes: bit k of the coil code puts coil k into the series branch (its relay opens), bit k of the capacitor code
# connects capacitor k (its relay closes). Code 0, side 0 is the straight path.
def coil_bank(ls, f):
    """Series impedance of the coil bank for every code."""
    w = 2 * np.pi * f
    zk_in = []
    for l in ls:
        z_l = w * l / Q_L + 1j * w * l
        zk_in.append(1 / (1 / z_l + 1j * w * (C_WIND + C_OPEN)))
    zk_in = np.array(zk_in)
    z_closed = R_CONTACT + 1j * w * L_CONTACT
    codes = np.arange(2 ** len(ls))
    bits = (codes[:, None] >> np.arange(len(ls))) & 1
    return np.where(bits == 1, zk_in[None, :], z_closed).sum(axis=1), bits, zk_in


def cap_bank(cs, f):
    """Shunt admittance of the capacitor bank for every code, and per capacitor when connected."""
    w = 2 * np.pi * f
    yk_on, yk_off = [], []
    for c in cs:
        z_c = 1 / (w * c * Q_C) + 1j * w * (ESL_C + L_CONTACT) + R_CONTACT + 1 / (1j * w * c)
        yk_on.append(1 / z_c)
        yk_off.append(1 / (z_c + 1 / (1j * w * C_OPEN)))
    yk_on, yk_off = np.array(yk_on), np.array(yk_off)
    codes = np.arange(2 ** len(cs))
    bits = (codes[:, None] >> np.arange(len(cs))) & 1
    return np.where(bits == 1, yk_on[None, :], yk_off[None, :]).sum(axis=1), bits, yk_on


class Network:
    def __init__(self, ls, cs, f):
        self.f, self.ls, self.cs = f, ls, cs
        self.zl, self.lbits, self.zk = coil_bank(ls, f)
        self.yc, self.cbits, self.yk = cap_bank(cs, f)
        self.ys = 1j * 2 * np.pi * f * C_STRAY

    def z_in(self, l, c, side, z_load):
        """Input impedance; side 0: capacitors at the input (loads below 50 ohm), 1: at the output (above)."""
        yl = 1 / z_load + self.ys
        if side == 0:
            z = 1 / (1 / (self.zl[l] + 1 / yl) + self.yc[c] + self.ys)
        else:
            z = 1 / (1 / (self.zl[l] + 1 / (yl + self.yc[c])) + self.ys)
        return z

    def gamma(self, l, c, side, z_load):
        z = self.z_in(l, c, side, z_load)
        return np.abs((z - R0) / (z + R0))

    def best(self, z_load):
        """Best |gamma| and its codes for an array of loads: for every coil code the capacitor code that cancels
        the reactance (side 0), for every capacitor code the coil code (side 1); both by a sorted search."""
        z_load = np.atleast_1d(np.asarray(z_load, complex))
        yl = 1 / z_load + self.ys
        out_g = np.full(z_load.shape, np.inf)
        out_codes = np.zeros(z_load.shape + (3,), int)
        nl, nc = len(self.zl), len(self.yc)
        # side 0: y_in = yc + ys + 1/(zl + 1/yl); choose c so that Im(y_in) is nearest to 0
        order = np.argsort(self.yc.imag)
        b_sorted = self.yc.imag[order]
        for l in range(nl):
            y1 = 1 / (self.zl[l] + 1 / yl) + self.ys
            k = np.searchsorted(b_sorted, -y1.imag)
            for kk in (np.clip(k - 1, 0, nc - 1), np.clip(k, 0, nc - 1)):
                c = order[kk]
                z = 1 / (y1 + self.yc[c])
                g = np.abs((z - R0) / (z + R0))
                m = g < out_g
                out_g[m] = g[m]
                out_codes[m] = np.stack([np.full(m.sum(), l), c[m], np.zeros(m.sum(), int)], axis=-1)
        # side 1: z_in = 1/(1/(zl + z2) + ys), z2 = 1/(yl + yc); choose l so that Im(zl + z2) is nearest to 0
        order = np.argsort(self.zl.imag)
        x_sorted = self.zl.imag[order]
        for c in range(nc):
            z2 = 1 / (yl + self.yc[c])
            k = np.searchsorted(x_sorted, -z2.imag)
            for kk in (np.clip(k - 1, 0, nl - 1), np.clip(k, 0, nl - 1)):
                l = order[kk]
                z = 1 / (1 / (self.zl[l] + z2) + self.ys)
                g = np.abs((z - R0) / (z + R0))
                m = g < out_g
                out_g[m] = g[m]
                out_codes[m] = np.stack([l[m], np.full(m.sum(), c), np.ones(m.sum(), int)], axis=-1)
        return out_g, out_codes

    def stress(self, l, c, side, z_load, p_in):
        """Efficiency and stress for p_in into the tuner, one load and one setting; voltages and currents rms.
        Open relay contacts: across a coil in the series branch its voltage; in the capacitor bank the node voltage
        (1 pF against >= 10 pF); at the side relay the voltage across the whole coil bank."""
        yl = 1 / complex(z_load) + self.ys
        z_in = self.z_in(l, c, side, z_load)
        v_in = np.sqrt(p_in / np.real(1 / z_in))
        i_in = v_in / z_in
        if side == 0:
            i_s = i_in - v_in * (self.yc[c] + self.ys)          # into the coil bank
            v_out = v_in - i_s * self.zl[l]
            v_cap = v_in
        else:
            i_s = i_in - v_in * self.ys
            v_out = v_in - i_s * self.zl[l]
            v_cap = v_out
        p_out = abs(v_out) ** 2 * np.real(yl - self.ys)
        v_coil = abs(i_s) * np.abs(self.zk) * self.lbits[l]
        i_cap = abs(v_cap) * np.abs(self.yk) * self.cbits[c]
        return {"eff": p_out / p_in, "i_series": abs(i_s), "v_cap": abs(v_cap),
                "v_open_coil": float(v_coil.max()), "v_side_open": abs(v_in - v_out),
                "i_cap_relay": float(i_cap.max()), "i_side": abs(v_cap * self.yc[c])}

    def v_relay_max(self, st):
        return max(st["v_cap"], st["v_open_coil"], st["v_side_open"])


# ---------------------------------------------------------------------------------------------- loads
def smith_grid(n=241, g_max=0.985):
    x = np.linspace(-1, 1, n)
    gx, gy = np.meshgrid(x, x)
    g = gx + 1j * gy
    inside = np.abs(g) <= g_max
    return g, inside


def z_of(g):
    return R0 * (1 + g) / (1 - g)


def swr_of(g):
    g = np.abs(g)
    return (1 + g) / np.maximum(1 - g, 1e-12)


def coverage(net):
    g, inside = smith_grid()
    best = np.full(g.shape, np.inf)
    codes = np.zeros(g.shape + (3,), int)
    gb, cb = net.best(z_of(g[inside]))
    best[inside], codes[inside] = gb, cb
    region = inside & (np.abs(g) <= (SWR_REGION - 1) / (SWR_REGION + 1))
    share = float(np.mean(swr_of(best[region]) <= SWR_OK))
    return g, best, codes, share


def resistive_range(net, r=np.logspace(0, 4, 1601)):
    """Resistive loads from 1 ohm to 10 kohm brought to SWR_OK: the range without a hole around 50 ohm, and every
    matched segment."""
    gb, codes = net.best(r.astype(complex))
    ok = swr_of(gb) <= SWR_OK
    i50 = np.argmin(np.abs(r - R0))
    lo = i50
    while lo > 0 and ok[lo - 1]:
        lo -= 1
    hi = i50
    while hi < len(r) - 1 and ok[hi + 1]:
        hi += 1
    edges = np.flatnonzero(np.diff(np.concatenate([[0], ok.astype(int), [0]])))
    segments = [[float(r[a]), float(r[b - 1])] for a, b in zip(edges[::2], edges[1::2])]
    return r, gb, codes, (float(r[lo]), float(r[hi])), segments


# ---------------------------------------------------------------------------------------------- the PA without a tuner
def pa_without_tuner():
    """Power into the load against the SWR from the runs of sim/pa/thermal.py, with the firmware limits:
    voltage (V_ENV,max from the worst drain peak over phase and frequency at that SWR) for SSB, and in addition
    the heat (0.5 W per BS170, hot R_on) for a long carrier. Worst phase and frequency of each band."""
    raw = json.loads(PA_RAW.read_text())["runs"]
    out = {}
    for name in BANDS:
        runs = [x for x in raw if x["band"] == name]
        swrs = ["1.0", "1.25", "1.5", "2", "3"]
        res = {"swr": [float(s) for s in swrs], "ssb_W": [], "carrier_W": [], "matched_W": None}
        for s in swrs:
            sel = [(x, i) for x in runs for i, (ss, v) in enumerate(zip(x["swr"], x["venv"])) if ss == s and v == 11.0]
            vd_worst = max(x["vd_peak"][i] for x, i in sel)
            v_lim = min(11.0, 11.0 * 54.0 / vd_worst)
            p_norm = [x["p_out"][i] for x, i in sel if x["ron"] == 2.2]
            res["ssb_W"].append(round(min(p_norm) * (v_lim / 11.0) ** 2, 2))
            p_hot = []
            for x, i in sel:
                if x["ron"] != 3.3:
                    continue
                v_th = min(v_lim, 11.0 * np.sqrt(0.5 / x["p_fet"][i]))
                p_hot.append(x["p_out"][i] * (v_th / 11.0) ** 2)
            res["carrier_W"].append(round(min(p_hot), 2))
            if s == "1.0":
                res["matched_W"] = round(min(p_norm), 2)
        out[name] = res
    return out


# ---------------------------------------------------------------------------------------------- tuning run
def tune(net, z_load):
    """The radio's search: bypass; per side a coarse grid of the codes 2^k - 1 for every second k, in serpentine
    order (two relays per step); then a local search with halving steps around the best point, until SWR 1.1.
    Returns steps, relay pulses, the SWR and the setting."""
    nl, nc = len(net.ls), len(net.cs)
    state = (0, 0, 0)
    log = {"steps": 0, "pulses": 0}
    seen = {}

    def flips(a, b):
        return bin(a[0] ^ b[0]).count("1") + bin(a[1] ^ b[1]).count("1") + (a[2] != b[2])

    def visit(s):
        nonlocal state
        if s in seen:
            return seen[s]
        log["pulses"] += flips(state, s)
        log["steps"] += 1
        state = s
        seen[s] = float(net.gamma(s[0], s[1], s[2], z_load))
        return seen[s]

    if swr_of(visit((0, 0, 0))) <= SWR_OK:
        return log, swr_of(seen[(0, 0, 0)]), state
    lc = [2 ** k - 1 for k in range(0, nl + 1, 2)] + ([2 ** nl - 1] if nl % 2 else [])
    cc = [2 ** k - 1 for k in range(0, nc + 1, 2)] + ([2 ** nc - 1] if nc % 2 else [])
    for side in (0, 1):
        for i, c in enumerate(cc):
            for l in (lc if i % 2 == 0 else lc[::-1]):
                visit((l, c, side))
    best = min(seen, key=seen.get)
    step = 2 ** max(nl, nc) // 4
    while step >= 1:
        moved = True
        while moved and swr_of(seen[best]) > SWR_STOP:
            moved = False
            for dl, dc in ((step, 0), (-step, 0), (0, step), (0, -step)):
                s = (best[0] + dl, best[1] + dc, best[2])
                if 0 <= s[0] < 2 ** nl and 0 <= s[1] < 2 ** nc and visit(s) < seen[best]:
                    best, moved = s, True
                    break
        step //= 2
    log["pulses"] += flips(state, best)                 # back to the best setting, no new measurement
    return log, swr_of(seen[best]), best


def tuning_runs(net, n=200, seed=1):
    rng = np.random.default_rng(seed)
    g_r = (SWR_REGION - 1) / (SWR_REGION + 1)
    loads = []
    while len(loads) < n:
        g = complex(rng.uniform(-1, 1), rng.uniform(-1, 1))
        if abs(g) <= g_r:
            z = z_of(g)
            if swr_of(net.best(z)[0][0]) <= SWR_OK:          # only loads the network can match
                loads.append(z)
    steps, pulses, t, swr = [], [], [], []
    for z in loads:
        log, s, _ = tune(net, z)
        steps.append(log["steps"])
        pulses.append(log["pulses"])
        t.append(log["pulses"] * T_PULSE + log["steps"] * (T_SETTLE + T_MEASURE))
        swr.append(s)
    return np.array(steps), np.array(pulses), np.array(t), np.array(swr)


# ---------------------------------------------------------------------------------------------- supply, coax
def supply_budget(pulses_95, t_95, n_relays):
    """Current from J903 per relay type: one coil at a time. Coil voltage typical (5.0 V, F901 3 ohm, typical
    driver) and worst case (4.8 V from U101, F901 at R1max after a trip, worst driver), against the set voltage at
    40 °C in the case (the coil resistance rises 0.4 %/K, the set voltage with it)."""
    out = {}
    set_factor = 1 + 0.004 * (40 - 23)
    for name, r in RELAYS.items():
        rc = r["coil_ohm"]
        v_typ = 5.0 * rc / (rc + 3.0 + r["r_drive"][0])
        v_worst = 4.8 * rc / (rc + F901_R[1] + r["r_drive"][1])
        i_coil = v_typ / rc
        out[name] = {"drive": r["drive"], "pulse_mA": round(i_coil * 1e3, 1),
                     "peak_mA": round((i_coil + I_LOGIC) * 1e3, 1),
                     "charge_mC_per_tune_95": round(pulses_95 * T_PULSE * i_coil * 1e3, 1),
                     "avg_mA_while_tuning": round((pulses_95 * T_PULSE * i_coil / t_95 + I_LOGIC) * 1e3, 1),
                     "u101_extra_W_during_pulse": round((U101_IN - 5.0) * (i_coil + I_LOGIC), 2),
                     "coil_V_typical": round(v_typ, 2), "coil_V_worst": round(v_worst, 2),
                     "set_V_23C": r["set_V"], "set_V_40C": round(r["set_V"] * set_factor, 2),
                     "margin_worst_V": round(v_worst - r["set_V"] * set_factor, 2)}
    out["monostable, all relays held"] = {"relays": n_relays, "peak_mA": n_relays * MONOSTABLE_MA,
                                          "u101_extra_W": round((U101_IN - 5.0) * n_relays * MONOSTABLE_MA / 1e3, 2)}
    out["F901 hold [A] by ambient [°C]"] = F901_HOLD
    return out


def coax_extra_loss(db_matched, swr):
    """Extra loss of a line with matched loss db_matched at a load SWR (the usual formula, e.g. ARRL Handbook)."""
    a = 10 ** (db_matched / 10)
    g2 = ((swr - 1) / (swr + 1)) ** 2
    return 10 * np.log10((a * a - g2) / (a * (1 - g2))) - db_matched


RG58_DB_PER_100M_10MHZ = 4.6   # typical; scales with sqrt(f)


# ---------------------------------------------------------------------------------------------- main
def main():
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    from matplotlib.patches import Polygon
    C = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"]
    INK, INK2, GRID, AXIS = "#191919", "#666666", "#e7e7e7", "#c2c2c2"
    plt.rcParams.update({
        "figure.dpi": 100, "savefig.dpi": 150, "font.size": 10, "font.family": "sans-serif", "text.color": INK,
        "axes.edgecolor": AXIS, "axes.labelcolor": INK2, "axes.titlecolor": INK, "axes.titlesize": 11,
        "axes.titleweight": "bold", "axes.titlelocation": "left", "axes.spines.top": False,
        "axes.spines.right": False, "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.8,
        "xtick.color": INK2, "ytick.color": INK2, "legend.frameon": False, "legend.fontsize": 9,
        "legend.labelcolor": INK, "lines.linewidth": 2.0})
    OUT.mkdir(exist_ok=True)
    res = {"assumptions": {"q_coil": Q_L, "winding_pF": C_WIND * 1e12, "open_contact_pF": C_OPEN * 1e12,
                           "closed_contact_nH": L_CONTACT * 1e9, "closed_contact_ohm": R_CONTACT,
                           "capacitor_esl_nH": ESL_C * 1e9, "capacitor_q": Q_C, "stray_pF": C_STRAY * 1e12,
                           "swr_target": SWR_OK, "coverage_region_swr": SWR_REGION,
                           "pulse_ms": T_PULSE * 1e3, "settle_ms": T_SETTLE * 1e3, "measure_ms": T_MEASURE * 1e3},
           "variants": {k: {"coils_uH": [round(x * 1e6, 3) for x in v[0]],
                            "caps_pF": [round(x * 1e12, 1) for x in v[1]],
                            "total_uH": round(sum(v[0]) * 1e6, 2), "total_pF": round(sum(v[1]) * 1e12, 0)}
                        for k, v in VARIANTS.items()},
           "bands": {}}
    nets = {(name, v): Network(*VARIANTS[v], f_centre(b)) for name, b in BANDS.items() for v in VARIANTS}

    # ---- coverage and the resistive range
    cov = {}
    for name, b in BANDS.items():
        r_b = res["bands"].setdefault(name, {"f_MHz": round(f_centre(b) / 1e6, 3)})
        for v in VARIANTS:
            net = nets[(name, v)]
            g, best, codes, share = coverage(net)
            r, gb, rcodes, (r_lo, r_hi), segments = resistive_range(net)
            efhw = {f"{int(x)} ohm": round(float(swr_of(net.best(complex(x))[0][0])), 2) for x in (2000, 3000, 4000)}
            cov[(name, v)] = (g, best)
            r_b.setdefault("coverage", {})[v] = {
                "share_of_swr10_disk": round(share, 3), "resistive_range_ohm": [round(r_lo, 1), round(r_hi, 0)],
                "resistive_segments_ohm": [[round(a, 1), round(b, 0)] for a, b in segments],
                "best_swr_end_fed": efhw}
            print(f"{name} {v:40s} SWR<={SWR_OK} on {share:6.1%} of the SWR-10 disk, "
                  f"resistive {r_lo:6.1f}-{r_hi:6.0f} ohm, end-fed 2/3/4 k: {list(efhw.values())}")

    # ---- loss and stress along the resistive axis, and the worst case inside the SWR-10 disk, at 25 W
    r_axis = np.logspace(np.log10(2), np.log10(5000), 300)
    keys = ("eff", "i_series", "v_cap", "v_open_coil", "v_side_open", "i_cap_relay", "i_side")
    loss_r, stress_r = {}, {}
    for name, b in BANDS.items():
        net = nets[(name, PROPOSAL)]
        gb, codes = net.best(r_axis.astype(complex))
        ok = swr_of(gb) <= SWR_OK
        st = {k: np.full(r_axis.shape, np.nan) for k in keys + ("v_relay",)}
        for i, (l, c, side) in enumerate(codes):
            if ok[i]:
                s1 = net.stress(l, c, side, r_axis[i], 25.0)
                for k in keys:
                    st[k][i] = s1[k]
                st["v_relay"][i] = net.v_relay_max(s1)
        loss_r[name] = -10 * np.log10(st["eff"])
        stress_r[name] = st
        g, best = cov[(name, PROPOSAL)]
        _, inside = smith_grid()
        m = inside & (np.abs(g) <= (SWR_REGION - 1) / (SWR_REGION + 1)) & (swr_of(best) <= SWR_OK)
        zs = z_of(g[m])
        _, codes2 = net.best(zs)
        worst = dict.fromkeys(("i_series", "v_cap", "v_open_coil", "v_side_open", "i_cap_relay", "i_side",
                               "loss_db"), 0.0)
        for z, (l, c, side) in zip(zs, codes2):
            s1 = net.stress(l, c, side, z, 25.0)
            s1["loss_db"] = -10 * np.log10(s1["eff"])
            for k in worst:
                worst[k] = max(worst[k], float(s1[k]))
        rb = res["bands"][name]
        pk = np.sqrt(2)
        rb["stress_25W_swr10_worst"] = {
            "i_series_A": round(worst["i_series"], 2), "v_cap_peak_V": round(worst["v_cap"] * pk),
            "v_open_coil_relay_peak_V": round(worst["v_open_coil"] * pk),
            "v_side_relay_open_peak_V": round(worst["v_side_open"] * pk),
            "i_cap_relay_A": round(worst["i_cap_relay"], 2), "i_side_relay_A": round(worst["i_side"], 2),
            "loss_db_max": round(worst["loss_db"], 2),
            "loss_W_max": round(25.0 * (1 - 10 ** (-worst["loss_db"] / 10)), 1)}
        rb["resistive_25W"] = {}
        for x in (5, 12.5, 25, 100, 250, 500, 1000, 2500, 4000):
            gx, cx = net.best(np.array([complex(x)]))
            if swr_of(gx[0]) > SWR_OK:
                continue
            s1 = net.stress(*cx[0], x, 25.0)
            rb["resistive_25W"][f"{x:g} ohm"] = {
                "loss_db": round(float(-10 * np.log10(s1["eff"])), 2), "i_series_A": round(s1["i_series"], 2),
                "v_relay_max_peak_V": round(net.v_relay_max(s1) * pk), "v_cap_peak_V": round(s1["v_cap"] * pk),
                "v_open_coil_peak_V": round(s1["v_open_coil"] * pk),
                "v_side_open_peak_V": round(s1["v_side_open"] * pk)}
        print(f"{name} worst at 25 W inside SWR 10: {rb['stress_25W_swr10_worst']}")

    # ---- power into the antenna
    pa = pa_without_tuner()
    swr_axis = np.array([1.0, 1.25, 1.5, 2.0, 3.0, 4.0, 6.0, 10.0])
    for name in BANDS:
        net = nets[(name, PROPOSAL)]
        eff = []
        for s in swr_axis:
            e = []
            for r in (R0 * s, R0 / s):
                gb, codes = net.best(complex(r))
                l, c, side = codes[0]
                e.append(float(net.stress(l, c, side, r, 1.0)["eff"]))
            eff.append(min(e))
        p_tuner = pa[name]["matched_W"] * np.array(eff)
        res["bands"][name]["pa"] = {**pa[name], "with_tuner_swr": swr_axis.tolist(),
                                    "with_tuner_W": np.round(p_tuner, 2).tolist()}

    # ---- tuning runs
    runs = {}
    for name in BANDS:
        steps, pulses, t, swr = tuning_runs(nets[(name, PROPOSAL)])
        runs[name] = (steps, pulses, t, swr)
        res["bands"][name]["tuning"] = {
            "loads": len(t), "steps_median": int(np.median(steps)), "steps_95": int(np.percentile(steps, 95)),
            "pulses_median": int(np.median(pulses)), "pulses_95": int(np.percentile(pulses, 95)),
            "time_s_median": round(float(np.median(t)), 2), "time_s_95": round(float(np.percentile(t, 95)), 2),
            "reached_target": round(float(np.mean(swr <= SWR_OK)), 3), "swr_median": round(float(np.median(swr)), 2)}
        print(f"{name} tuning: {res['bands'][name]['tuning']}")
    all_p = np.concatenate([runs[n][1] for n in runs])
    all_t = np.concatenate([runs[n][2] for n in runs])
    p95, t95 = float(np.percentile(all_p, 95)), float(np.percentile(all_t, 95))
    n_relays = len(VARIANTS[PROPOSAL][0]) + len(VARIANTS[PROPOSAL][1]) + 1
    res["supply"] = supply_budget(p95, t95, n_relays)
    res["supply"]["pulses_95"], res["supply"]["tune_s_95"] = int(p95), round(t95, 2)
    res["supply"]["recall_all_relays_ms"] = n_relays * T_PULSE * 1e3

    # ---- coax
    res["coax_rg58_10m"] = {}
    for name, b in BANDS.items():
        db = RG58_DB_PER_100M_10MHZ * np.sqrt(f_centre(b) / 10e6) * 0.10
        res["coax_rg58_10m"][name] = {"matched_db": round(float(db), 2),
                                      **{f"extra_db_swr{s:g}": round(float(coax_extra_loss(db, s)), 2)
                                         for s in (3, 5, 10)}}

    (OUT / "results.json").write_text(json.dumps(res, indent=1, ensure_ascii=False))

    # ---- figures
    names = list(BANDS)
    t_circ = np.linspace(0, 2 * np.pi, 361)

    def smith_axes(ax):
        ax.set_aspect("equal")
        ax.axis("off")
        ax.plot(np.cos(t_circ), np.sin(t_circ), color=AXIS, lw=1.0)
        ax.plot([-1, 1], [0, 0], color=GRID, lw=0.8)
        span = np.concatenate([-np.logspace(3, -3, 300), np.logspace(-3, 3, 300)])
        for r in (0.2, 1.0, 5.0):           # constant resistance, normalised to 50 ohm
            z = r + 1j * span
            gg = (z - 1) / (z + 1)
            ax.plot(gg.real, gg.imag, color=GRID, lw=0.8)
        for x in (0.2, 1.0, 5.0, -0.2, -1.0, -5.0):     # constant reactance
            z = np.logspace(-3, 3, 300) + 1j * x
            gg = (z - 1) / (z + 1)
            ax.plot(gg.real, gg.imag, color=GRID, lw=0.8)
        for sw, ls in ((3, "--"), (SWR_REGION, ":")):
            rr = (sw - 1) / (sw + 1)
            ax.plot(rr * np.cos(t_circ), rr * np.sin(t_circ), color=INK2, lw=0.9, ls=ls)
        ax.set_xlim(-1.05, 1.05)
        ax.set_ylim(-1.05, 1.05)

    fig, axs = plt.subplots(len(VARIANTS), len(names), figsize=(11, 3.0 * len(VARIANTS)))
    for j, v in enumerate(VARIANTS):
        for i, name in enumerate(names):
            ax = axs[j, i]
            g, best = cov[(name, v)]
            s = swr_of(best)
            img = np.full(g.shape + (4,), 1.0)
            img[..., 3] = 0
            good = s <= SWR_OK
            fair = (s > SWR_OK) & (s <= 2.0)
            img[good] = matplotlib.colors.to_rgba(C[0], 0.85)
            img[fair] = matplotlib.colors.to_rgba(C[0], 0.25)
            ax.imshow(img, extent=(-1, 1, -1, 1), origin="lower", interpolation="nearest")
            smith_axes(ax)
            for rr in (2000, 3000, 4000):
                gg = (rr - R0) / (rr + R0)
                ax.plot(gg, 0, marker="o", ms=4, color=C[1])
            share = res["bands"][name]["coverage"][v]["share_of_swr10_disk"]
            if j == 0:
                ax.set_title(f"{name[:-1]} m, {f_centre(BANDS[name]) / 1e6:.2f} MHz", loc="left")
            ax.text(-1.0, -1.12, f"{share:.1%} of SWR ≤ 10", fontsize=9, color=INK2)
        axs[j, 0].text(-1.45, 0, v, rotation=90, va="center", ha="center", fontsize=9, color=INK)
    fig.text(0.5, 0.005, f"dark: SWR ≤ {SWR_OK} reached, light: ≤ 2; dashed circle SWR 3, dotted SWR 10; "
             "orange: end-fed wire of 2, 3 and 4 kΩ", ha="center", fontsize=9, color=INK2)
    fig.tight_layout(rect=(0.02, 0.03, 1, 1))
    fig.savefig(OUT / "fig1_coverage.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)

    fig, axs = plt.subplots(1, len(names), figsize=(11, 3.6), sharey=True)
    for i, name in enumerate(names):
        ax = axs[i]
        p = res["bands"][name]["pa"]
        ax.plot(p["swr"], p["ssb_W"], color=C[1], marker="o", ms=4, label="without tuner, SSB (voltage limit)")
        ax.plot(p["swr"], p["carrier_W"], color=C[3], marker="o", ms=4, label="without tuner, long carrier (heat)")
        ax.plot([3, 10], [1, 1], color=C[1], ls="--", lw=1.5, label="without tuner above SWR 3: ≈ 1 W")
        ax.plot(p["with_tuner_swr"], p["with_tuner_W"], color=C[0], marker="o", ms=4, label="with the tuner")
        ax.set_xscale("log")
        ax.set_xticks([1, 1.5, 2, 3, 5, 10])
        ax.set_xticklabels(["1", "1.5", "2", "3", "5", "10"])
        ax.set_xlim(1, 10)
        ax.set_ylim(0, 6.5)
        ax.set_title(f"{name[:-1]} m")
        ax.set_xlabel("SWR of the antenna")
    axs[0].set_ylabel("Power into the antenna [W]")
    hl = axs[0].get_legend_handles_labels()
    fig.legend(*hl, loc="lower center", ncol=4, fontsize=9)
    fig.tight_layout(rect=(0, 0.08, 1, 1))
    fig.savefig(OUT / "fig2_power_vs_swr.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)

    fig, axs = plt.subplots(1, 3, figsize=(11, 3.6))
    for i, name in enumerate(names):
        axs[0].plot(r_axis, loss_r[name], color=C[i], label=f"{name[:-1]} m")
        axs[1].plot(r_axis, stress_r[name]["i_series"], color=C[i], label=name)
        axs[2].plot(r_axis, stress_r[name]["v_relay"] * np.sqrt(2), color=C[i], label=name)
    axs[0].set_title("Loss of the network")
    axs[0].set_ylabel("dB")
    axs[1].set_title("Current in the series branch, 25 W")
    axs[1].set_ylabel("A rms")
    axs[1].axhline(2.0, color=INK2, lw=1.0, ls="--")
    axs[1].text(r_axis[-1], 2.05, "IM relay, one contact: 2 A", fontsize=8, color=INK2, ha="right")
    axs[2].set_title("Highest voltage on a relay contact, 25 W")
    axs[2].set_ylabel("V peak")
    axs[2].axhline(250 * np.sqrt(2), color=INK2, lw=1.0, ls="--")
    axs[2].text(2.2, 250 * np.sqrt(2) + 15, "250 V rms: max. switching voltage", fontsize=8, color=INK2)
    for ax in axs:
        ax.set_xscale("log")
        ax.set_xlabel("Resistive load [Ω]")
        ax.set_xlim(2, 5000)
    axs[0].legend(loc="upper center", fontsize=8)
    fig.tight_layout()
    fig.savefig(OUT / "fig3_loss_stress.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)

    fig, ax = plt.subplots(figsize=(10, 3.4))
    sup = res["supply"]
    items = [("idle: I²C expanders and LDO", 0.1),
             ("tuning, TE IM42: one coil at a time", sup["TE IM42, 4.5 V coil on 5 V, one coil"]["peak_mA"]),
             ("tuning, Panasonic TQ2-L2: one coil at a time", sup["Panasonic TQ2-L2-5V, two coils"]["peak_mA"]),
             (f"monostable relays instead, all {n_relays} held", sup["monostable, all relays held"]["peak_mA"])]
    y = np.arange(len(items))[::-1]
    x_max = 140.0                           # the monostable bar runs off this scale and is broken off
    for yy, (lab, val), col in zip(y, items, (C[2], C[0], C[0], C[7])):
        w = val if val <= x_max else x_max + 8
        ax.barh(yy, w, color=col, height=0.55, clip_on=False)
        if val > x_max:
            ax.add_patch(Polygon([(x_max + 1.5, yy - 0.33), (x_max + 3.0, yy - 0.33), (x_max + 5.0, yy + 0.33),
                                  (x_max + 3.5, yy + 0.33)], closed=True, color="white", clip_on=False, zorder=3))
        ax.text(w + 2, yy, f"{val:.0f} mA" if val >= 1 else f"{val:g} mA", va="center", fontsize=9,
                bbox={"facecolor": "white", "edgecolor": "none", "pad": 1.0})
    ax.set_yticks(y)
    ax.set_yticklabels([x[0] for x in items])
    for t_amb, ls in ((23, "--"), (50, ":")):
        ax.axvline(F901_HOLD[t_amb] * 1e3, color=INK2, lw=1.2, ls=ls,
                   label=f"polyfuse F901 holds {F901_HOLD[t_amb] * 1e3:.0f} mA at {t_amb} °C")
    ax.axvline(ACC_CONTINUOUS * 1e3, color=C[3], lw=1.2, label="50 mA for good: U101 runs warm")
    ax.legend(loc="lower center", bbox_to_anchor=(0.5, 1.0), ncol=3, fontsize=9)
    ax.set_xlim(0, x_max)
    ax.set_xlabel("Current from the accessory port J903 [mA]")
    ax.grid(axis="y", visible=False)
    fig.tight_layout()
    fig.savefig(OUT / "fig4_supply.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)
    print("written:", sorted(p.name for p in OUT.iterdir()))


if __name__ == "__main__":
    main()
