"""Firmware limits of the 5 W stage (three BS170): the same numbers as limits25.py gives for the 25 W board, so that
the one firmware protects both boards by the same rules.

The stage of classe.py with the network and the low-pass of each band at V_ENV = 11 V, into 50 ohm, SWR 1.2, 1.5, 2
and 3 at 12 phases and SWR 30 (an open or a shorted line) at 36, at the lower edge, the centre and the upper edge of
each band; the 10 m stage from CB channel 41 on (11 m, into a dummy load, JP203 cut). R_on 2.2 ohm and 3.3 ohm (a
junction near 100 degC), the worse of the two. From these:
- the loss of one BS170 and the drain peak at each SWR, the V_ENV that keeps the drain at 54 V, the V_ENV of 5 W into
  50 ohm and the current of the stage;
- the junction above the sensor U803: three low-passes of the loss that follow the curve of the data sheet for a
  single pulse (onsemi MMBF170/D rev. 9, figure 15: TO-92, 150 K/W in the end);
- FWD and REF at the ADC and the ratios that tell the SWR classes apart at 0.25, 1 and 5 W, with the coupler of
  coupler25.py: R904/R906 4.7 kohm straight to the ADC, C906 200 pF as on the 25 W board;
- the highest V_ENV the converter gives from a low supply;
- the drain when the drive stops for good while V_ENV is up, and how fast V_ENV falls once the converter is at D = 0:
  what the delay of the drive (U804, since v0.3) has to outlast.

Run:  python3 sim/pa/limits5.py             about 15 minutes on 10 cores (ngspice for the coupler, as coupler25.py);
                                            writes results/limits5.json and the raw runs results/limits5_raw.json
      python3 sim/pa/limits5.py --summary   all again from the raw runs, a second
"""
import itertools
import json
import os
import pathlib
import sys
import time
from multiprocessing import Pool

os.environ.setdefault("OMP_NUM_THREADS", "1")
os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import numpy as np                                      # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.path.insert(0, str(HERE))
import classe as ce                                     # noqa: E402
import coupler25 as cp                                  # noqa: E402
from bands import BANDS, MID_10M, RX_ONLY               # noqa: E402

OUT = HERE / "results"
NPROC = max(1, min(10, (os.cpu_count() or 4) - 2))
V_MAX = 11.0                    # the firmware's ceiling of V_ENV, on both boards
P_RATED = 5.0
SWRS = (1.0, 1.2, 1.5, 2.0, 3.0, 30.0)   # the rows of the firmware's table
RON = (2.2, 3.3)                # R_on of one BS170 at 5 V of gate drive: normal, and hot
N_FET = 3
V_DS_LIMIT = 54.0               # 90 % of the 60 V of the BS170
T_J_MAX = 125.0                 # the estimate is held here, as on the 25 W board; rated 150 degC
P_LIMIT = 0.5                   # W per transistor, a long carrier at 40 degC of room (thermal.py)
STEPS = 500
STOPS = (0.0, 0.25, 0.5, 0.75)  # where in the period the drive stops for good
TAIL_US = 3.0                   # the drain is followed this long after a stop
V_LOW = (2.0, 0.5)              # V_ENV at SWR 30 from which the drive stops besides 11 V

# Thermal resistance of the BS170 for a single pulse, of its 150 K/W: figure 15 of the data sheet, read off
R_THJA = 150.0
Z_CURVE = ((1e-4, 0.0014), (2e-4, 0.0024), (5e-4, 0.0051), (1e-3, 0.0090), (2e-3, 0.0157), (5e-3, 0.034),
           (1e-2, 0.059), (2e-2, 0.087), (5e-2, 0.146), (0.1, 0.205), (0.2, 0.283), (0.5, 0.396), (1.0, 0.50),
           (2.0, 0.59), (5.0, 0.68), (10.0, 0.735), (100.0, 0.97), (300.0, 1.0))
TAUS = (5e-3, 1e-2, 2e-2, 3e-2, 5e-2, 0.1, 0.2, 0.3, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 30.0, 50.0, 100.0)

# Coupler: the variant of the 5 W board and the points computed
VARIANT = "5 W, C906 200 pF"
cp.VARIANTS[VARIANT] = dict(r904="4.7k", rd=None, c906="200p")
P_FWD = (0.05, 0.1, 0.25, 0.5, 1, 2, 5, 7, 10, 14)
P_CLASS = (0.25, 1, 5)

# Converter: the half bridge of the 25 W board with small N-channel transistors (since v0.3), its filter and
# input path. R1max of the polyfuse after a trip, the winding resistances at most (data sheets of the parts).
D_MAX = 0.94                    # the low-side transistor refills the bootstrap capacitor (limits25.py)
R_FET = 0.04 * 1.5              # IRLML0030 at 4.5 V, hot (assumption for the factor)
R_SERIES = R_FET + 0.18 + 0.135 + 0.1               # L701 744771212, L702 744771182, R703
R_INPUT = 0.12 + 0.05 + 0.03    # F101 MF-MSMF150/24X, the slope of the SS34, the jack (the last two: assumptions)
V_DIODE = 0.35                  # the SS34 at the input besides its slope (assumption); VIN_SENSE sits behind it
I_BASE, P_CONVERTER = 0.4, 0.2  # the rest of the radio; loss of the converter at 5 W (assumption)
V_IN_TABLE = (10.5, 11.0, 11.5, 12.0, 12.5, 13.8, 16.0)
R_LOW = 0.04                    # low-side transistor, for the decay of V_ENV


def cycles(f, swr=1.0):
    """Periods to simulate: the choke current settles in about 9 µs; into SWR 30 the network rings with the Q of its
    inductors (150, a time constant of 48 periods), and on 10 m one phase takes 700 to settle within 2 %."""
    return int(max(60, 9e-6 * f)) if swr <= 3 else 700 if f > 20e6 else 350


def edges(name):
    b = BANDS[name]
    return (RX_ONLY["11m"][0], MID_10M, b.hi) if name == "10m" else (b.lo, (b.lo + b.hi) / 2, b.hi)


# From channel 41 to the middle of 10 m, where the firmware's table has a straight line: the loss there as well, as in
# limits25.py
LINE_F = {"10m": (26.965e6, 27.185e6, 27.405e6, 27.7e6, 28.0e6)}


def loads(swr, step):
    if swr == 1.0:
        return [0.0], np.array([50 + 0j])
    ang = np.arange(0, 360, step)
    g = (swr - 1) / (swr + 1) * np.exp(1j * np.deg2rad(ang))
    return [float(a) for a in ang], 50 * (1 + g) / (1 - g)


def sweep(job):
    """One frequency of a band with one R_on: every SWR and phase at V_ENV = 11 V."""
    _, name, f, ron, part = job
    st = ce.band_stage(BANDS[name], f)
    st.fet = ce.Fet(ron=ron)
    swr, ang, z = [], [], []
    for s in SWRS:
        if (s > 3) != (part == "open"):
            continue
        a, zl = loads(s, 10 if s > 3 else 30)
        swr += [s] * len(a)
        ang += a
        z += list(zl)
    n = cycles(f, 30.0 if part == "open" else 1.0)
    r, w = ce.simulate(st, np.full(len(z), V_MAX), cycles=n, steps=STEPS, z_load=np.array(z))
    print(f"sweep {name} {f / 1e6:7.3f} MHz R_on {ron} {part}", flush=True)
    return dict(kind="sweep", band=name, f=f, ron=ron, swr=swr, ang=ang, p_out=r["p_out"].tolist(),
                i_dc=r["i_dc"].tolist(), p_fet=(np.mean(w["vd"] * w["isw"], axis=0) / N_FET).tolist(),
                vds=r["vd_peak"].tolist())


def stopped(job):
    """The drive stops for good at a point of the period: from a carrier into 50 ohm, and from the worst of SWR 30."""
    _, name, f, ang, at = job
    st = ce.band_stage(BANDS[name], f)
    n_tail = int(np.ceil(TAIL_US * 1e-6 * f))
    z30 = 50 * (1 + 29 / 31 * np.exp(1j * np.deg2rad(ang))) / (1 - 29 / 31 * np.exp(1j * np.deg2rad(ang)))
    v = np.array([V_MAX, V_MAX, *V_LOW])
    z = np.array([50 + 0j, z30, *[z30] * len(V_LOW)])
    n = cycles(f, 30.0) + n_tail
    r, _ = ce.simulate(st, v, cycles=n, steps=STEPS, keep=n_tail, z_load=z, stop=n_tail - at)
    print(f"stop  {name} {f / 1e6:7.3f} MHz at {at}", flush=True)
    return dict(kind="stop", band=name, f=f, ang=ang, at=at, v=v.tolist(), vds=r["vd_peak"].tolist())


def coupler(job):
    _, f, p, swr, ang = job
    g = (swr - 1) / (swr + 1) * np.exp(1j * np.deg2rad(ang))
    r = cp.job((VARIANT, f, p, complex(g)))
    return dict(kind="coupler", f=f, p=p, swr=swr, ang=ang, fwd=r["fwd"], ref=r["ref"])


def run(job):
    return {"sweep": sweep, "stop": stopped, "coupler": coupler}[job[0]](job)


def jobs():
    out = [("sweep", n, float(f), ron, part) for n in BANDS for f in (*edges(n), *LINE_F.get(n, ())) for ron in RON
           for part in ("open", "matched")]
    out.sort(key=lambda j: -cycles(j[2], 30.0 if j[4] == "open" else 1.0))
    out += [("coupler", f, float(p), 1.0, 0.0) for f in cp.FREQS for p in P_FWD]
    out += [("coupler", f, float(p), s, float(a)) for f in cp.FREQS for p in P_CLASS for s in cp.SWR for a in cp.ANG
            if p == P_RATED or f in cp.TUNE_FREQS]
    return out


def worst(raw, band, f, swr, key, best=max):
    return best(v for r in raw if r["kind"] == "sweep" and r["band"] == band and r["f"] == f
                for s, v in zip(r["swr"], r[key]) if s == swr)


def stop_jobs(raw):
    """From the phase and the frequency with the highest drain peak at SWR 30 on each band."""
    out = []
    for n in BANDS:
        v, f, a = max((v, r["f"], a) for r in raw if r["kind"] == "sweep" and r["band"] == n
                      for s, a, v in zip(r["swr"], r["ang"], r["vds"]) if s == 30.0)
        out += [("stop", n, f, a, at) for at in STOPS]
    return out


def fit_estimate():
    """Three low-passes of the loss whose sum follows the curve of the data sheet from 1 ms on, the least error at the
    worst point; 150 K/W in total."""
    t, z = np.array(Z_CURVE).T
    z = z * R_THJA
    m = t >= 1e-3
    best = None
    for taus in itertools.combinations(TAUS, 3):
        g = 1 - np.exp(-t[m, None] / np.array(taus))
        for w in (np.ones(m.sum()), 1 / np.sqrt(z[m]), 1 / z[m]):
            k = np.linalg.lstsq(g * w[:, None], z[m] * w, rcond=None)[0]
            if (k <= 0).any():
                continue
            k = k * R_THJA / k.sum()
            err = float(np.max(np.abs(g @ k - z[m])))
            if best is None or err < best[0]:
                best = (err, taus, k)
    _, taus, k = best
    d = (1 - np.exp(-t[m, None] / np.array(taus))) @ k - z[m]
    return dict(tau_s=list(taus), k_K_per_W=[round(float(x), 1) for x in k],
                low_by_at_most_K_per_W=round(float(-d.min()), 1), high_by_at_most_K_per_W=round(float(d.max()), 1),
                curve_K_per_W={f"{a:g} s": round(float(b), 2) for a, b in zip(t, z)})


def envelope_decay(r_load, t):
    """V_ENV over its start at the times t after the converter goes to D = 0, with the stage as r_load (as
    limits25.py; C804 at the choke next to C705)."""
    fl = ce.EnvFilter()
    r_a, r_b, c4 = R_LOW + fl.r1, fl.r3 + fl.r_sh, fl.c4 + fl.c69
    m = np.array([[-r_a / fl.l1, -1 / fl.l1, 0, 0], [1 / fl.c2, 0, -1 / fl.c2, 0],
                  [0, 1 / fl.l3, -r_b / fl.l3, -1 / fl.l3], [0, 0, 1 / c4, -1 / (r_load * c4)]])
    lam, vec = np.linalg.eig(m)
    c = np.linalg.solve(vec, np.array([1 / r_load, 1.0, 1 / r_load, 1.0]))
    return (vec[3][None, :] * c[None, :] * np.exp(np.outer(t, lam))).sum(axis=1).real


def summarise(raw):
    supply = {"r_series_ohm": round(R_SERIES, 3), "r_input_ohm": round(R_INPUT, 3), "d_max": D_MAX, "bands": {}}
    res = {"p_rated_W": P_RATED, "p_limit_W": P_LIMIT, "t_j_max": T_J_MAX, "v_ds_limit": V_DS_LIMIT, "bands": {},
           "supply": supply}
    t = np.arange(0, 1e-3, 1e-7)
    for n in BANDS:
        fs = edges(n)
        p, v, o = (np.array([[worst(raw, n, f, s, k, b) for s in SWRS] for f in fs])
                   for k, b in (("p_fet", max), ("vds", max), ("p_out", min)))
        line = p.copy()                                                      # the loss in the firmware's table
        for f in LINE_F.get(n, ()):
            x = (f - fs[0]) / (fs[1] - fs[0])
            q = np.array([worst(raw, n, f, s, "p_fet") for s in SWRS])
            line[0] = np.maximum(line[0], (q - x * p[1]) / (1 - x))
        i = [max(worst(raw, n, f, s, "i_dc") for f in fs) for s in SWRS]
        vd = np.minimum(V_MAX, V_MAX * V_DS_LIMIT / v)                       # keeps the drain at its limit
        vh = np.minimum(V_MAX, V_MAX * np.sqrt(P_LIMIT / p))                 # a long carrier
        cool = [r for r in raw if r["kind"] == "sweep" and r["band"] == n and r["ron"] == RON[0]]
        cool = [r for r in cool if r["f"] in fs and r["f"] >= BANDS[n].lo - 1]
        p50 = [q for r in cool for s, q in zip(r["swr"], r["p_out"]) if s == 1.0]
        i50 = [q for r in cool for s, q in zip(r["swr"], r["i_dc"]) if s == 1.0]
        v5 = min(V_MAX, V_MAX * np.sqrt(P_RATED / min(p50)))                 # the top of 10 m stays below 5 W
        r_dc = V_MAX / np.mean(i50)
        rows = {}
        for k, s in enumerate(SWRS):
            rows[f"{s:g}"] = dict(p_fet=round(float(p[:, k].max()), 2), vds=round(float(v[:, k].max()), 1),
                                  i_dc=round(float(i[k]), 2), v_env_drain=round(float(vd[:, k].min()), 2),
                                  v_env_heat=round(float(vh[:, k].min()), 2),
                                  carrier_W=round(float(np.minimum(P_RATED, o * (np.minimum(vd, vh) / V_MAX) ** 2)[:, k]
                                                        .min()), 2),
                                  at_1W=dict(p_fet=round(float(p[:, k].max() / min(p50)), 2),
                                             vds=round(float(v[:, k].max() / np.sqrt(min(p50))), 1)))
        band = dict(table=dict(f_MHz=[f / 1e6 for f in fs], swr=list(SWRS),
                               p_fet_11V=(np.ceil(line * 1000 - 1e-6) / 1000).tolist(),
                               vds_11V=v.round(1).tolist()), by_swr=rows)
        st = [r for r in raw if r["kind"] == "stop" and r["band"] == n]
        if st:
            names = [f"50 ohm at {V_MAX:g} V", *[f"SWR 30 at {x:g} V" for x in (V_MAX, *V_LOW)]]
            r30 = V_MAX / i[-1]
            band["drive_stops"] = dict(f_MHz=st[0]["f"] / 1e6, ang=st[0]["ang"],
                                       vds_max={c: round(max(r["vds"][k] for r in st), 1) for k, c in enumerate(names)})
            band["v_env_falls_us"] = {
                c: {f"to {x:g} V": round(float(t[np.argmax(envelope_decay(r, t) < x / V_MAX)] * 1e6), 1) for x in V_LOW}
                for c, r in (("50 ohm", r_dc), ("SWR 30", r30))}
        res["bands"][n] = band
        by = {}
        for v_in in V_IN_TABLE:
            ve = V_MAX
            for _ in range(30):
                cur = ve / r_dc
                bus = v_in - V_DIODE - ((ve * cur + P_CONVERTER) / v_in + I_BASE) * R_INPUT
                ve = min(V_MAX, D_MAX * bus - cur * R_SERIES)
            by[f"{v_in:g}"] = dict(v_env_max=round(ve, 2),
                                   carrier_W=round(float(min(P_RATED, min(p50) * (ve / V_MAX) ** 2)), 2))
        supply["bands"][n] = dict(v_env_5W=round(float(v5), 2), r_dc=round(float(r_dc), 1), by_supply=by)
    res["estimate"] = fit_estimate()
    c = [r for r in raw if r["kind"] == "coupler"]
    cls = {}
    for p in P_CLASS:
        rng = {f"{s:g}": [round(b(r["ref"] / r["fwd"] for r in c if r["p"] == p and r["swr"] == s), 3)
                          for b in (min, max)] for s in cp.SWR}
        gap = (rng["2"][1], rng["3"][0])
        cls[f"{p:g} W"] = dict(ranges=rng, thresholds={"2|3": round(sum(gap) / 2, 3) if gap[0] < gap[1] else None},
                               ref_V={f"{s:g}": [round(b(r["ref"] for r in c if r["p"] == p and r["swr"] == s), 3)
                                                 for b in (min, max)] for s in cp.SWR})
    fwd = {f"{p:g} W": [round(b(r["fwd"] for r in c if r["p"] == p and r["swr"] == 1), 3) for b in (min, max)]
           for p in P_FWD}
    res["coupler"] = dict(classes=cls, fwd_V=fwd)
    return res


def report(res):
    for n, b in res["bands"].items():
        s = res["supply"]["bands"][n]
        print(f"{n}: 5 W at {s['v_env_5W']} V, {s['r_dc']} ohm")
        for k, r in b["by_swr"].items():
            print(f"  SWR {k:>4s}: {r['p_fet']:5.2f} W a transistor, {r['vds']:5.1f} V, {r['i_dc']:4.2f} A at 11 V -> "
                  f"V_ENV {r['v_env_drain']:5.2f} V (drain), {r['v_env_heat']:5.2f} V (heat), long carrier "
                  f"{r['carrier_W']:4.2f} W; at 1 W {r['at_1W']}")
        for k, f in enumerate(b["table"]["f_MHz"]):
            print(f"  {f:7.3f} MHz: loss {b['table']['p_fet_11V'][k]}, drain {b['table']['vds_11V'][k]}")
        print("  the drive stops:", b.get("drive_stops"), " V_ENV falls [us]:", b.get("v_env_falls_us"))
        print("  supply:", {k: (x["v_env_max"], x["carrier_W"]) for k, x in s["by_supply"].items()})
    print("estimate:", res["estimate"])
    print("coupler: FWD", res["coupler"]["fwd_V"])
    for p, c in res["coupler"]["classes"].items():
        print(f"  {p}: REF/FWD {c['ranges']}, threshold {c['thresholds']}, REF {c['ref_V']}")
    print("converter: r_series", res["supply"]["r_series_ohm"], "r_input", res["supply"]["r_input_ohm"])


def main():
    if "--summary" in sys.argv:
        raw = json.loads((OUT / "limits5_raw.json").read_text(encoding="utf-8"))
    else:
        t0 = time.time()
        with Pool(NPROC) as pool:
            raw = pool.map(run, jobs(), chunksize=1)
            raw += pool.map(run, stop_jobs(raw), chunksize=1)
        print(f"{len(raw)} runs, {time.time() - t0:.0f} s")
        raw = json.loads(json.dumps(raw), parse_float=lambda x: float(f"{float(x):.5g}"))
        for r in raw:                                   # the exact frequencies, so that the summary finds them again
            if r["kind"] != "coupler":
                r["f"] = min((*edges(r["band"]), *LINE_F.get(r["band"], ())), key=lambda f, g=r["f"]: abs(f - g))
        OUT.mkdir(exist_ok=True)
        (OUT / "limits5_raw.json").write_text(json.dumps(raw, separators=(",", ":")) + "\n", encoding="utf-8",
                                              newline="\n")
    res = summarise(raw)
    (OUT / "limits5.json").write_text(json.dumps(res, indent=1, ensure_ascii=False) + "\n", encoding="utf-8",
                                      newline="\n")
    report(res)


if __name__ == "__main__":
    main()
