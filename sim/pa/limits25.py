"""Firmware limits of the 25 W stage of board v0.3: what the firmware must hold, and how fast, so that the EPC2052
survives any load and stays within its heat path and its supply.

The stage of pa25.py (one EPC2052 with the network of its band and the low-pass) at V_ENV = 11 V into SWR 1.2 and
30 at 12 phases, at the lower edge, the centre and the upper edge of each band; SWR 30 stands for an open or a
shorted line. SWR 1.5, 2 and 3 come from pa25.py. From these, with the heat path of heat25.py, the coupler of
coupler25.py and the converter of supply25.py:
- the V_ENV a long carrier may have at each SWR, so that the transistor loses at most P_LIMIT and its drain stays
  below 90 V; checked at the limit itself at SWR 3, as the loss is taken to go with V_ENV squared;
- what a sudden mismatch does to a long 25 W carrier: the loss, the drain peak, and the time until the junction
  reaches its rated 150 degC;
- the firmware's estimate of the junction: U803 plus the loss through three low-passes fitted to heat25.py;
- the ratio REF/FWD that tells the SWR classes apart at 1, 5 and 25 W, and the scale of FWD at the ADC;
- the highest V_ENV the converter gives from a low supply, and the carrier left there;
- the loss while tuning at 1 and 5 W;
- around the worst phases of SWR 30, phases 7.5 degrees apart, and a long run-in for the points that Newton does not
  settle (the drain peak and the mean loss over 3 µs after it);
- the drain when the drive stops for good while V_ENV is up (at four points of the period, 3 µs after), from a 25 W
  carrier into 50 ohm and from SWR 30 at 11, 2 and 0.5 V;
- a trip through the converter: V_ENV falling through its filter once the converter is at D = 0, and the junction
  during the fault against the time the trip needs;
- the top of 10 m, where the ceiling of V_ENV rises from 11 V in the middle of the band to 12.6 V at 29.7 MHz (V_TOP of
  pa25.py): the power on the way, and at 29.7 MHz and 12.6 V all of the above that depends on it;
- the loss between CB channel 41 and the middle of 10 m, so that the straight line of the firmware's table lies nowhere
  below it (LINE_F).

Run:  python3 sim/pa/limits25.py            after pa25.py, heat25.py, coupler25.py and supply25.py; about 25
                                            minutes on 10 cores; writes results/limits25.json, the raw runs
                                            results/limits25_raw.json and fig16_limits25.png
      python3 sim/pa/limits25.py --resume   the same, taking over the raw runs that still fit
      python3 sim/pa/limits25.py --summary  all again from the raw runs, a second
      python3 sim/pa/limits25.py --plot     table and figure again from results/limits25.json
"""
import argparse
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
sys.path.insert(0, str(HERE))
import heat25                                           # noqa: E402
import pa25                                             # noqa: E402
import supply25                                         # noqa: E402

OUT = HERE / "results"
VARIANT = pa25.BEST
BANDS = ("80m", "40m", "20m", "10m")
SWR_NEW = (1.2, 30.0)       # besides the 1.5, 2 and 3 of pa25.py; 30 for an open or a shorted line
ANG = np.arange(0, 360, 30)
PER_JOB = 3                 # phases per job
KEYS = ("p_fet", "vds_peak", "vgs_max", "vgs_min", "p_out", "i_dc", "err")
V_DS_RATED, V_DS_PULSE = 100.0, 120.0   # EPC2052: continuous, and up to 10,000 pulses of 5 ms at 150 degC
V_DS_LIMIT = 90.0           # what a long carrier may reach: 90 % of the rating
T_J_RATED = 150.0
D_MAX = 0.94                # converter: the low-side FET on for 100 ns of each period to refill the bootstrap
#                             capacitor, and two dead times of 20 ns (assumption)
P_CONVERTER = 0.8           # loss of the converter at 25 W (supply25.py: 0.70-0.84 W)
V_IN_OFF = (10.5, 16.0)     # transmit off below (end of a 12 V lead or LiFePO4 battery) and above (rating of F101)
V_IN_TABLE = (10.5, 11.0, 11.5, 12.0, 12.5, 13.8, 16.0)
P_TUNE = (1.0, 5.0)         # coarse and fine tuning
TAUS = (1e-3, 2e-3, 5e-3, 1e-2, 2e-2, 5e-2, 0.1, 0.2, 0.5, 1.0, 2.0, 5.0, 10.0, 20.0, 50.0, 100.0)
FINE = (-22.5, -15.0, -7.5, 7.5, 15.0, 22.5)   # around the worst phases of SWR 30 [degrees]: the peaks are sharp
STOPS = (0.0, 0.25, 0.5, 0.75)  # where in the period the drive stops for good
TAIL_US = 3.0               # run-on after a stop, and after the run-in of a point that does not settle [µs]
V_LOW = (2.0, 0.5)          # V_ENV at SWR 30 from which the drive stops besides 11 V [V]
RUN_IN = 150                # periods of run-in for a point that Newton does not settle
TOP_F = (28.5e6, 28.75e6, 29.0e6, 29.3e6, 29.7e6)       # the raised ceiling of 10 m: where the power is computed
# The firmware takes the loss from a table with three frequencies a band and straight lines between them. From channel
# 41 to the middle of 10 m the worst phase moves and the loss bends above that line: it is computed there as well, and
# the table begins as much higher as the line needs to lie above all of it.
LINE_F = {"10m": (26.965e6, 27.185e6, 27.405e6, 27.7e6, 28.0e6)}
T_DETECT_US = (2.0, 10.0, 35.0, 100.0)  # trip: from the fault to the converter at D = 0 [µs]
DT_TRIP, N_TRIP = 1e-7, 10000           # time grid of the trip: 0.1 µs, 1 ms
SETTLED = 1e-3              # residual of a periodic steady state


def loads(swr, ang):
    g = (swr - 1) / (swr + 1) * np.exp(1j * np.deg2rad(np.asarray(ang, float)))
    return 50 * (1 + g) / (1 - g)


def job(args):
    """Some phases of one SWR at one frequency and one V_ENV. opt: stop (the drive stops for good at this fraction of
    the period of the steady state, TAIL_US follow) or run_in (periods without Newton, then TAIL_US with the drive)."""
    kind, band, f, swr, v, ang, opt = args
    t0 = time.time()
    kw = dict(pa25.steps(VARIANT))
    n_tail = int(np.ceil(TAIL_US * 1e-6 * f))
    if "stop" in opt:
        kw["tail"] = ([opt["stop"]], n_tail)
    if "run_in" in opt:
        kw.update(tail=([np.inf], n_tail), newton=0, warm=opt["run_in"])
    r = pa25.solve(VARIANT, band, [dict(f=f, v=v, z=z) for z in loads(swr, ang)], **kw)
    out = dict(kind=kind, band=band, f=f, swr=swr, v=v, ang=list(ang), **opt, **{k: r[k].tolist() for k in KEYS})
    if "tail_vds_peak" in r:
        out.update(tail_vds_peak=r["tail_vds_peak"][0].tolist(), tail_p_fet=r["tail_p_fet"][0].tolist())
    print(f"{kind:5s} {band} {f / 1e6:7.3f} MHz SWR {swr:4g} at {v:5.2f} V, phases {ang[0]:g}-{ang[-1]:g} {opt}: "
          f"{time.time() - t0:4.0f} s, residual {r['err'].max():.0e}", flush=True)
    return out


def key(kind, band, f, swr, v, ang, opt):
    """What tells a job apart, also from its result in the raw runs (which keep 5 digits)."""
    return json.dumps([kind, band, round(f / 1e4), swr, round(v, 2), [float(a) for a in ang], opt], sort_keys=True)


def key_of(r):
    opt = {k: r[k] for k in ("stop", "run_in") if k in r}
    return key(r["kind"], r["band"], r["f"], r["swr"], r["v"], r["ang"], opt)


def jobs(stages):
    """The sweep beyond SWR 3 at 11 V, every SWR at LINE_F, and the check at the limit of SWR 3; the slow bands
    first."""
    out = []
    for band in BANDS:
        b = pa25.BANDS[band]
        at = [(f, SWR_NEW) for f in pa25.edges(band)]
        for f, swrs in at + [(f, (*pa25.SWR, *SWR_NEW)) for f in LINE_F.get(band, ())]:
            for swr in swrs:
                for k in range(0, len(ANG), PER_JOB):
                    out.append(("sweep", band, f, swr, pa25.V_MAX, [int(a) for a in ANG[k:k + PER_JOB]], {}))
        v3 = pa25.V_MAX * np.sqrt(pa25.P_LIMIT / stages[band]["swr"]["p_fet_W"][2])
        for k in range(0, len(ANG), PER_JOB):
            out.append(("check", band, b.lo, 3.0, float(min(pa25.V_MAX, v3)), [int(a) for a in ANG[k:k + PER_JOB]],
                        {}))
    for band, v in pa25.V_TOP.items():          # the raised ceiling: the power, and the upper edge into a mismatch
        out += [("top", band, f, 1.0, pa25.v_ceiling(band, f), [0], {}) for f in TOP_F]
        for swr in (*pa25.SWR, *SWR_NEW):
            for k in range(0, len(ANG), PER_JOB):
                out.append(("top", band, pa25.BANDS[band].hi, swr, v, [int(a) for a in ANG[k:k + PER_JOB]], {}))
    cost = {"80m": 8, "40m": 4, "20m": 2, "10m": 1}
    return sorted(out, key=lambda j: -cost[j[1]])


def points(results, band, swr, kinds=("sweep", "fine")):
    """Every phase computed at one SWR on one band; a point that Newton does not settle takes its long run-in where
    there is one: its drain peak and mean loss over TAIL_US."""
    runs = {key_of(r): r for r in results if r["kind"] == "long"}
    out = []
    for r in results:
        if r["kind"] not in kinds or r["band"] != band or r["swr"] != swr:
            continue
        for k, a in enumerate(r["ang"]):
            q = dict(f=r["f"], ang=a, p_fet=r["p_fet"][k], vds=r["vds_peak"][k], p_out=r["p_out"][k], i_dc=r["i_dc"][k],
                     vgs_min=r["vgs_min"][k], vgs_max=r["vgs_max"][k], err=r["err"][k], how="settled")
            if q["err"] > SETTLED:
                lg = runs.get(key("long", band, r["f"], swr, r["v"], [a], {"run_in": RUN_IN}))
                if lg is None:
                    q["how"] = "not settled"
                else:
                    q.update(p_fet=lg["tail_p_fet"][0], vds=max(lg["tail_vds_peak"][0], lg["vds_peak"][0]),
                             p_out=lg["p_out"][0], i_dc=lg["i_dc"][0], vgs_min=lg["vgs_min"][0],
                             vgs_max=lg["vgs_max"][0], err=lg["err"][0],
                             how="run-in" if lg["err"][0] <= SETTLED else "not periodic")
            out.append(q)
    return out


def jobs2(results):
    """Phases 7.5 degrees apart around the worst of SWR 30 at each frequency, and the stops of the drive; both from
    the sweep at 30 degrees."""
    out = []
    for band in BANDS:
        pts = points(results, band, 30.0, kinds=("sweep",))
        good = [q for q in pts if q["how"] == "settled"]
        for f in sorted({q["f"] for q in pts}):
            at = [q for q in good if q["f"] == f]
            worst = {max(at, key=lambda q: q["p_fet"])["ang"], max(at, key=lambda q: q["vds"])["ang"]}
            seen = {float(q["ang"]) for q in pts if q["f"] == f}
            angs = sorted({float((a + d) % 360) for a in worst for d in FINE} - seen)
            for k in range(0, len(angs), PER_JOB):
                out.append(("fine", band, f, 30.0, pa25.V_MAX, angs[k:k + PER_JOB], {}))
        w = max(good, key=lambda q: q["vds"])
        for stop in STOPS:
            out.append(("stop", band, pa25.BANDS[band].lo, 1.0, pa25.V_MAX, [0], {"stop": stop}))
            for v in (pa25.V_MAX, *V_LOW):
                out.append(("stop", band, w["f"], 30.0, v, [w["ang"]], {"stop": stop}))
    for band, v in pa25.V_TOP.items():
        f, pts = pa25.BANDS[band].hi, points(results, band, 30.0, kinds=("top",))
        good = [q for q in pts if q["how"] == "settled"]
        w = max(good, key=lambda q: q["vds"])
        worst = {max(good, key=lambda q: q["p_fet"])["ang"], w["ang"]}
        angs = sorted({float((a + d) % 360) for a in worst for d in FINE} - {float(q["ang"]) for q in pts})
        out += [("topfine", band, f, 30.0, v, angs[k:k + PER_JOB], {}) for k in range(0, len(angs), PER_JOB)]
        for stop in STOPS:
            out += [("topstop", band, f, 1.0, v, [0], {"stop": stop}), ("topstop", band, f, 30.0, v, [w["ang"]],
                                                                       {"stop": stop})]
    order = {"stop": 0, "topstop": 0, "fine": 1, "topfine": 1}

    return sorted(out, key=lambda j: (order[j[0]], -1 / j[2]))


def jobs3(results):
    """A long run-in for the points of SWR 30 that Newton does not settle."""
    return [("long", r["band"], r["f"], 30.0, r["v"], [a], {"run_in": RUN_IN}) for r in results
            if r["kind"] in ("sweep", "fine", "top", "topfine") and r["swr"] == 30.0
            for a, e in zip(r["ang"], r["err"]) if e > SETTLED]


def envelope_decay(r_load, t):
    """V_ENV over its start at the times t [s] after the converter goes to D = 0 (its low-side transistor on), with
    the stage as r_load: the filter of pa25.py, C69 at the RF choke next to C4."""
    fl = pa25.FILTER
    r_a, r_b, c4 = supply25.FET["r_on"] * supply25.FET["hot"] + fl.r1, fl.r3 + fl.r_sh, fl.c4 + fl.c69
    m = np.array([[-r_a / fl.l1, -1 / fl.l1, 0, 0],
                  [1 / fl.c2, 0, -1 / fl.c2, 0],
                  [0, 1 / fl.l3, -r_b / fl.l3, -1 / fl.l3],
                  [0, 0, 1 / c4, -1 / (r_load * c4)]])
    lam, vec = np.linalg.eig(m)
    c = np.linalg.solve(vec, np.array([1 / r_load, 1.0, 1 / r_load, 1.0]))
    return (vec[3][None, :] * c[None, :] * np.exp(np.outer(t, lam))).sum(axis=1).real


def trip_rise(heat, band, p0, pf, v_rel, t_d):
    """Highest rise of the junction [K] over a long carrier when its loss steps from p0 to pf at t = 0 and falls with
    v_rel squared from t_d on (heat25.py; below 10 µs the rise goes with the root of the time)."""
    st = heat["step_1W"]
    ts, z = np.array(st["t_s"]), np.array(st[band if band in st else "80m"]["junction"])
    t = np.arange(N_TRIP) * DT_TRIP
    zg = np.where(t < ts[0], z[0] * np.sqrt(t / ts[0]), np.interp(np.log10(np.maximum(t, ts[0])), np.log10(ts), z))
    k = int(round(t_d / DT_TRIP))
    p = np.full(N_TRIP, float(pf))
    p[k:] = pf * v_rel[:N_TRIP - k] ** 2
    return float(np.convolve(np.diff(np.concatenate([[p0], p])), zg)[:N_TRIP].max())


def trip(results, heat, band, v25, t_j0, p_0):
    """The drain when the drive stops, and the trip through the converter from the worst of SWR 30."""
    stops = {}
    for r in results:
        if r["kind"] == "stop" and r["band"] == band:
            c = stops.setdefault(f"SWR {r['swr']:g} at {r['v']:g} V", dict(f_MHz=r["f"] / 1e6, ang=r["ang"][0],
                                                                         vds_running=r["vds_peak"][0], vds_stop={}))
            c["vds_stop"][f"{r['stop']:g}"] = r["tail_vds_peak"][0]
    for c in stops.values():
        c["vds_stop_max"] = max(c["vds_stop"].values())
    pts = [q for q in points(results, band, 30.0) if q["how"] != "not settled"]
    w = max(pts, key=lambda q: q["p_fet"])
    r_load = pa25.V_MAX / w["i_dc"]
    t = np.arange(N_TRIP) * DT_TRIP
    v_rel = envelope_decay(r_load, t)
    pf = w["p_fet"] * (v25 / pa25.V_MAX) ** 2
    vds = max(q["vds"] for q in pts) * v25 / pa25.V_MAX

    def after(x):
        return float(t[np.argmax(v_rel < x)] * 1e6)
    out = dict(stops=stops, r_load_ohm=round(r_load, 2), p_fet_W=round(pf, 1), vds_V=round(vds, 1),
               decay_us={"to 50 %": after(0.5), **{f"to {v:g} V": after(v / v25) for v in V_LOW},
                         "below 100 V at the drain": after(100 / vds) if vds > 100 else 0.0},
               undershoot=round(float(v_rel.min()), 3), junction={})
    for t_d in T_DETECT_US:
        out["junction"][f"{t_d:g} us"] = round(t_j0 + trip_rise(heat, band, p_0, pf, v_rel, t_d * 1e-6), 1)
    return out


def above(results, heat, band, p_11, vds_11, t_j0):
    """The top of a band whose ceiling lies above V_MAX (V_TOP): the power on the way there with the supply it needs, and
    at the upper edge what the stage does into each SWR beside the values at 11 V scaled as the firmware does (p_11 and
    vds_11: SWR -> loss and drain there)."""
    v, k = pa25.V_TOP[band], pa25.V_TOP[band] / pa25.V_MAX
    r_ser = supply25.FET["r_on"] * supply25.FET["hot"] + supply25.L1["r_dc"] + supply25.L3["r_dc"] + supply25.R_SHUNT
    out = {"power": {}, "by_swr": {}, "stops": {}}
    for r in sorted((r for r in results if r["kind"] == "top" and r["swr"] == 1.0), key=lambda r: r["f"]):
        i, p = r["i_dc"][0], r["p_out"][0]
        bus = (r["v"] + i * r_ser) / D_MAX                   # behind the input parts, at the highest duty cycle
        out["power"][f"{r['f'] / 1e6:g} MHz"] = dict(
            v_env=round(r["v"], 2), p_out=round(p, 1), i_dc=round(i, 2), eff=round(p / (r["v"] * i), 3),
            v_in=round(bus + ((r["v"] * i + P_CONVERTER) / bus + supply25.I_BASE) * sum(supply25.INPUT.values()), 2))
    for swr in p_11:
        pts = points(results, band, swr, kinds=("top", "topfine"))
        w = max(pts, key=lambda q: q["p_fet"])
        out["by_swr"][f"{swr:g}"] = dict(p_fet=round(w["p_fet"], 2), vds=round(max(q["vds"] for q in pts), 1),
                                         p_fet_scaled=round(p_11[swr] * k ** 2, 2), vds_scaled=round(vds_11[swr] * k, 1),
                                         p_out_least=round(min(q["p_out"] for q in pts), 1),
                                         phases={h: n for h in ("settled", "run-in", "not periodic", "not settled")
                                                 if (n := sum(q["how"] == h for q in pts))})
    for r in results:
        if r["kind"] == "topstop":
            c = out["stops"].setdefault(f"SWR {r['swr']:g}", dict(vds_running=r["vds_peak"][0], vds_stop_max=0.0))
            c["vds_stop_max"] = max(c["vds_stop_max"], r["tail_vds_peak"][0])
    w = max(points(results, band, 30.0, kinds=("top", "topfine")), key=lambda q: q["p_fet"])
    t, v_rel = np.arange(N_TRIP) * DT_TRIP, envelope_decay(v / w["i_dc"], np.arange(N_TRIP) * DT_TRIP)
    vds = out["by_swr"]["30"]["vds"]
    out["trip"] = {"below 100 V after us": round(float(t[np.argmax(v_rel < 100 / vds)] * 1e6), 1) if vds > 100 else 0.0,
                   "junction, 35 us": round(t_j0 + trip_rise(heat, band, 0.0, w["p_fet"], v_rel, 35e-6), 1)}
    return out


def fit_estimate(heat):
    """Three low-passes of the loss whose sum follows the rise of the junction above U803 after a step (heat25.py,
    80 m, the middle of the row) from 1 ms on, scaled to R_EST in total."""
    st = heat["step_1W"]["80m"]
    t = np.array(heat["step_1W"]["t_s"])
    d = np.array(st["junction"]) - np.array(st["sensor"])
    m = t >= 1e-3
    best = None
    for taus in itertools.combinations(TAUS, 3):
        a = np.linalg.lstsq(1 - np.exp(-t[m, None] / np.array(taus)), d[m], rcond=None)[0]
        if (a <= 0).any():
            continue
        err = np.max(np.abs((1 - np.exp(-t[m, None] / np.array(taus))) @ a - d[m]))
        if best is None or err < best[0]:
            best = (err, taus, a)
    _, taus, a = best
    a = a * heat25.R_EST / a.sum()
    g = (1 - np.exp(-t[:, None] / np.array(taus))) @ a
    return dict(tau_s=list(taus), k_K_per_W=[round(float(x), 2) for x in a],
                low_by_at_most_K_per_W=round(float(np.max(d[m] - g[m])), 2),
                high_by_at_most_K_per_W=round(float(np.max(g[m] - d[m])), 2),
                at_1ms=[round(float(np.interp(-3, np.log10(t), d)), 2), round(float(np.interp(-3, np.log10(t), g)), 2)])


def time_to(heat, rise):
    """Time [s] until the junction has risen by rise [K per W] after a step (heat25.py, 80 m)."""
    t = np.array(heat["step_1W"]["t_s"])
    j = np.array(heat["step_1W"]["80m"]["junction"])
    if rise >= j[-1]:
        return None
    return float(10 ** np.interp(rise, j, np.log10(t)))


def supply_limits(sup, stages):
    """Highest V_ENV from a supply of v_in, and the carrier it allows on each band."""
    r_ser = supply25.FET["r_on"] * supply25.FET["hot"] + supply25.L1["r_dc"] + supply25.L3["r_dc"] + supply25.R_SHUNT
    r_in = sum(supply25.INPUT.values())
    out = {"r_series_ohm": round(r_ser, 4), "r_input_ohm": round(r_in, 4), "d_max": D_MAX, "bands": {}}
    for band in BANDS:
        x = sup["bands"][band]["50 ohm, 12 V"]
        r_dc = x["v_env_V"] / x["i_dc_A"]                  # the stage draws I = V_ENV / r_dc
        v25 = max(stages[band]["at_25W"]["v_env"])
        rows = {}
        for v_in in V_IN_TABLE:
            v = pa25.V_MAX
            for _ in range(30):
                i = v / r_dc
                v_bus = v_in
                for _ in range(10):
                    v_bus = v_in - ((v * i + P_CONVERTER) / v_bus + supply25.I_BASE) * r_in
                v = min(pa25.V_MAX, D_MAX * v_bus - i * r_ser)
            rows[f"{v_in:g}"] = dict(v_env_max=round(v, 2),
                                     carrier_W=round(min(pa25.P_PEP, pa25.P_PEP * (v / v25) ** 2), 1))
        out["bands"][band] = dict(v_env_25W=v25, r_dc=round(r_dc, 2), by_supply=rows)
    return out


def summarise(results, pa, heat, coupler, sup):
    stages = pa["summary"]["stages"][VARIANT]
    runs = {r["band"]: r for r in pa["runs"] if r["variant"] == VARIANT}
    res = {"p_limit_W": pa25.P_LIMIT, "t_j_max": heat25.T_J_MAX, "v_ds_limit": V_DS_LIMIT, "bands": {}}
    step = heat["step_1W"]
    for band in BANDS:
        s, run = stages[band], runs[band]
        hot, sw = run["hot"], run["swr"]
        f3 = pa25.edges(band)
        swrs = sorted([1.0, *pa25.SWR, *SWR_NEW])
        # at each of the three frequencies and each SWR, the worst phase at 11 V: loss, drain peak, least power
        P, V, O = (np.zeros((3, len(swrs))) for _ in range(3))
        worst = {}
        for i, f in enumerate(f3):
            k = int(np.argmin(np.abs(np.array(run["f"]) - f)))
            P[i, 0], V[i, 0], O[i, 0] = hot["p_fet"][k], hot["vds_peak"][k], hot["p_out"][k]
        for j, swr in enumerate(swrs[1:], 1):
            if swr in pa25.SWR:
                q = pa25.SWR.index(swr)
                for i in range(3):
                    P[i, j], V[i, j], O[i, j] = (sw["p_fet_by_f"][i][q], sw["vds_peak_by_f"][i][q],
                                                 sw["p_out_by_f"][i][q])
                continue
            pts = points(results, band, swr)
            for i, f in enumerate(f3):
                at = [q for q in pts if abs(q["f"] - f) < 1e-3 * f]          # the raw runs keep 5 digits
                P[i, j] = max(q["p_fet"] for q in at)
                V[i, j] = max(q["vds"] for q in at)
                O[i, j] = min(q["p_out"] for q in at)
            how = {h: sum(q["how"] == h for q in pts) for h in ("settled", "run-in", "not periodic", "not settled")}
            worst[f"{swr:g}"] = dict(loss_at=[max(pts, key=lambda q: q["p_fet"])[k] for k in ("f", "ang")],
                                     vds_at=[max(pts, key=lambda q: q["vds"])[k] for k in ("f", "ang")],
                                     vgs=[min(q["vgs_min"] for q in pts), max(q["vgs_max"] for q in pts)],
                                     phases={h: n for h, n in how.items() if n},
                                     residual=max(q["err"] for q in pts if q["how"] == "settled"))
            worst[f"{swr:g}"]["loss_at"][0] /= 1e6
            worst[f"{swr:g}"]["vds_at"][0] /= 1e6
        top = np.array([pa25.v_ceiling(band, f) for f in f3])           # the ceiling of V_ENV, 11 V but on top of 10 m
        VH = np.minimum(top[:, None], pa25.V_MAX * np.sqrt(pa25.P_LIMIT / P))
        VD = np.minimum(top.max(), pa25.V_MAX * V_DS_LIMIT / V)         # the drain alone, up to the highest ceiling
        VL = np.minimum(np.minimum(VH, VD), top[:, None])
        C = np.minimum(pa25.P_PEP, O * (VL / pa25.V_MAX) ** 2)          # the least carrier there
        v25 = min(pa25.V_MAX, max(s["at_25W"]["v_env"]))
        hot40 = heat["variants"]["proposed"]["at_40"][band]
        t_j0, p_0 = hot40["t_junction"], hot40["p_fet_W"]
        # On CB channel 41, the lower edge of the 10 m stage, it loses more at 25 W than at the points of heat25.py.
        # A long carrier starts from there, but no hotter than the firmware lets it become.
        p_lo = s["segments"]["fet_25W"][0]
        if p_lo > 1.02 * p_0:
            t_j0 = min(heat25.T_J_MAX, t_j0 + (p_lo - p_0) * heat25.R_EST)
            p_0 = min(p_lo, pa25.P_LIMIT)
        line = P.copy()                                                 # the loss in the firmware's table
        for j, swr in enumerate(swrs):
            at = [(q["f"], q["p_fet"]) for q in points(results, band, swr)] if swr > 1 else zip(run["f"], hot["p_fet"])
            at = list(at)
            for f in LINE_F.get(band, ()):
                x = (f - f3[0]) / (f3[1] - f3[0])
                p = max((p for g, p in at if abs(g - f) < 1e-3 * f), default=0.0)
                line[0, j] = max(line[0, j], (p - x * P[1, j]) / (1 - x))
        rows = {}
        for j, swr in enumerate(swrs):
            row = dict(p_fet=round(float(P[:, j].max()), 2), vds=round(float(V[:, j].max()), 1),
                       v_env_heat=round(float(VH[:, j].min()), 2), v_env_drain=round(float(VD[:, j].min()), 2),
                       v_env=round(float(VL[:, j].min()), 2), carrier_W=round(float(C[:, j].min()), 1),
                       **worst.get(f"{swr:g}", {}))
            if swr > 1:                                      # a sudden mismatch during a long 25 W carrier
                p_f = P[:, j].max() * (v25 / pa25.V_MAX) ** 2
                t = time_to(heat, (T_J_RATED - t_j0) / (p_f - p_0)) if p_f > p_0 else None
                row["fault"] = dict(p_fet_W=round(float(p_f), 1),
                                    vds_V=round(float(V[:, j].max() * v25 / pa25.V_MAX), 1),
                                    ms_to_150=None if t is None else round(t * 1e3, 2))
            rows[f"{swr:g}"] = row
        table = dict(f_MHz=[f / 1e6 for f in f3], swr=swrs, p_fet_11V=(np.ceil(line * 100 - 1e-6) / 100).tolist(),
                     vds_11V=V.round(1).tolist(),
                     v_env_rated=[round(float(x), 2) if x > pa25.V_MAX else v25 for x in top],      # for 25 W
                     v_env=VL.round(2).tolist(), carrier_W=C.round(1).tolist())
        chk = [r for r in results if r["kind"] == "check" and r["band"] == band]
        check = dict(f_MHz=pa25.BANDS[band].lo / 1e6, v_env=round(chk[0]["v"], 2),
                     p_fet_max=round(max(max(r["p_fet"]) for r in chk), 2),
                     vds_max=round(max(max(r["vds_peak"]) for r in chk), 1),
                     residual=max(max(r["err"]) for r in chk))
        p11 = min(hot["p_out"])
        tune = {}
        for pt in P_TUNE:
            v = pa25.V_MAX * np.sqrt(pt / p11)
            tune[f"{pt:g} W"] = dict(v_env=round(float(v), 2),
                                     **{f"swr {k}": dict(p_fet_W=round(rows[k]["p_fet"] * (v / pa25.V_MAX) ** 2, 2),
                                                         vds_V=round(rows[k]["vds"] * v / pa25.V_MAX, 1))
                                        for k in ("3", "30")})
        res["bands"][band] = dict(v_env_25W=v25, t_junction_25W_40C=t_j0, p_fet_25W_40C=p_0, by_swr=rows,
                                  table=table, check_at_limit=check, tuning=tune)
        if any(r["kind"] == "stop" for r in results):
            res["bands"][band]["trip"] = trip(results, heat, band, v25, t_j0, p_0)
        if any(r["kind"] == "top" and r["band"] == band for r in results):
            j = {s: k for k, s in enumerate(swrs) if s > 1}
            res["bands"][band]["top"] = above(results, heat, band, {s: P[2, k] for s, k in j.items()},
                                              {s: V[2, k] for s, k in j.items()}, t_j0)
    res["estimate"] = fit_estimate(heat)
    res["estimate"]["r_est"] = heat25.R_EST
    res["fault_ms_per_K"] = {f"{t * 1e3:g} ms": round(float(np.interp(np.log10(t), np.log10(step["t_s"]),
                                                                       step["80m"]["junction"])), 2)
                             for t in (1e-4, 5e-4, 1e-3, 2e-3, 5e-3)}
    rof = coupler["ref_over_fwd"]
    cls = {}
    for p, x in rof.items():
        c = {}
        for lo, hi in (("1.5", "2"), ("2", "3")):
            gap = (x[lo][1], x[hi][0])
            c[f"{lo}|{hi}"] = round((gap[0] + gap[1]) / 2, 3) if gap[0] < gap[1] else None
        cls[p] = dict(ranges=x, thresholds=c)
    fw = coupler["fwd_50ohm"]["v0.3"]
    res["coupler"] = dict(classes=cls, fwd_V={f"{p:g} W": [round(min(v[k] for v in fw["fwd_V"]), 3),
                                                            round(max(v[k] for v in fw["fwd_V"]), 3)]
                                              for k, p in enumerate(coupler["powers_W"])},
                          full_scale_W=[min(fw["p_at_3V3_W"]), max(fw["p_at_3V3_W"])])
    res["supply"] = supply_limits(sup, stages)
    return res


def report(res):
    print(f"P_LIMIT {res['p_limit_W']} W; V_ENV for a long carrier (heat / drain), carrier there; "
          "a sudden mismatch at the V_ENV of 25 W: loss, drain, ms to 150 degC")
    for band, b in res["bands"].items():
        print(f"{band}: 25 W at up to {b['v_env_25W']} V, junction {b['t_junction_25W_40C']} degC at 40 degC")
        for k, r in b["by_swr"].items():
            f = r.get("fault", {})
            print(f"  SWR {k:>4s}: {r['p_fet']:6.2f} W {r['vds']:6.1f} V at 11 V -> {r['v_env_heat']:5.2f} / "
                  f"{r['v_env_drain']:5.2f} V, {r['carrier_W']:5.1f} W   fault {f.get('p_fet_W', '')} W "
                  f"{f.get('vds_V', '')} V {f.get('ms_to_150', '')} ms  {r.get('vds_at', '')}")
        t = b["table"]
        for i, f in enumerate(t["f_MHz"]):
            print(f"  {f:7.3f} MHz: V_ENV", t["v_env"][i], "carrier", t["carrier_W"][i], "loss", t["p_fet_11V"][i])
        print("  check at the limit of SWR 3:", b["check_at_limit"])
        print("  tuning:", b["tuning"])
        if "trip" in b:
            tr = b["trip"]
            for k, c in tr["stops"].items():
                print(f"  drive stops, {k} ({c['f_MHz']:g} MHz, {c['ang']:g} deg): drain {c['vds_running']:.1f} V "
                      f"running, {c['vds_stop_max']:.1f} V after the stop {c['vds_stop']}")
            print(f"  trip from SWR 30: {tr['p_fet_W']} W, {tr['vds_V']} V, stage {tr['r_load_ohm']} ohm; V_ENV falls "
                  f"{tr['decay_us']} us (undershoot {tr['undershoot']}); junction {tr['junction']}")
        if "top" in b:
            top = b["top"]
            for f, r in top["power"].items():
                print(f"  {f} at {r['v_env']} V: {r['p_out']} W, {r['i_dc']} A, {100 * r['eff']:.1f} %, from {r['v_in']} V")
            for k, r in top["by_swr"].items():
                print(f"  the upper edge at {pa25.V_TOP[band]} V, SWR {k}: {r['p_fet']} W (scaled {r['p_fet_scaled']}), "
                      f"{r['vds']} V (scaled {r['vds_scaled']}), at least {r['p_out_least']} W out, {r['phases']}")
            print("  the drive stops there:", top["stops"], " trip:", top["trip"])
    print("estimate:", res["estimate"])
    print("junction after a step [K/W]:", res["fault_ms_per_K"])
    print("coupler:", json.dumps(res["coupler"]))
    print("supply:", json.dumps(res["supply"]))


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
    names = {"80m": "80 m", "40m": "40 m", "20m": "20 m", "10m": "11 m and 10 m"}
    trips = all("trip" in b for b in res["bands"].values())
    fig, axs = plt.subplots(2 if trips else 1, 2, figsize=(13, 9.4 if trips else 4.6), squeeze=False)
    axs = axs.ravel()
    ax = axs[0]
    for (band, b), c in zip(res["bands"].items(), C2):
        k = [s for s in b["by_swr"] if float(s) <= 3]
        ax.plot([float(s) for s in k], [b["by_swr"][s]["carrier_W"] for s in k], "o-", color=c, lw=2, ms=6,
                mec="white", mew=1.2, label=names[band])
    ax.set_xscale("log")
    ax.set_xticks([1, 1.2, 1.5, 2, 3])
    ax.set_xticklabels(["1", "1.2", "1.5", "2", "3"])
    ax.minorticks_off()
    ax.set(title=f"Long carrier while the transistor loses {res['p_limit_W']:g} W",
           xlabel="SWR, worst phase", ylabel="carrier [W], worst frequency of the band", ylim=(0, 27))
    ax.legend(loc="upper right")
    ax = axs[1]
    for (band, b), c in zip(res["bands"].items(), C2):
        k = [s for s in b["by_swr"] if float(s) >= 2 and b["by_swr"][s]["fault"]["ms_to_150"] is not None]
        x, y = [float(s) for s in k], [b["by_swr"][s]["fault"]["ms_to_150"] for s in k]
        n = sum(v <= 3 for v in x)                       # computed at SWR 2, 3 and 30: nothing in between
        ax.plot(x[:n], y[:n], "-", color=c, lw=2)
        ax.plot(x[n - 1:], y[n - 1:], ":", color=c, lw=1.5)
        ax.plot(x, y, "o", color=c, ms=6, mec="white", mew=1.2, label=names[band])
    ax.axhline(1.0, color=INK2, lw=1.2, ls=(0, (6, 3)))
    ax.text(2.02, 1.12, "1 ms", color=INK2, fontsize=9)
    ax.set_xscale("log")
    ax.set_yscale("log")
    ax.set_xticks([2, 3, 5, 10, 30])
    ax.set_xticklabels(["2", "3", "5", "10", "30"])
    ax.minorticks_off()
    ax.set(title="A long 25 W carrier meets a mismatch: time to 150 °C",
           xlabel="SWR after the change, worst phase (dotted: not computed between 3 and 30)",
           ylabel="ms, from the junction at 40 °C of room")
    ax.legend(loc="upper right")
    if trips:
        ax = axs[2]
        for (band, b), c in zip(res["bands"].items(), C2):
            j = b["trip"]["junction"]
            ax.plot([float(k.split()[0]) for k in j], list(j.values()), "o-", color=c, lw=2, ms=6, mec="white",
                    mew=1.2, label=names[band])
        ax.axhline(150.0, color=INK2, lw=1.2, ls=(0, (6, 3)))
        ax.text(2.1, 151.5, "rated 150 °C", color=INK2, fontsize=9)
        ax.set_xscale("log")
        ax.set_xticks([2, 5, 10, 20, 35, 100])
        ax.set_xticklabels(["2", "5", "10", "20", "35", "100"])
        ax.minorticks_off()
        ax.set(title="Trip through the converter: highest junction",
               xlabel="µs from an open or shorted line to the converter at D = 0",
               ylabel="°C, from a long 25 W carrier at 40 °C of room", ylim=(50, 160))
        ax.legend(loc="center left")
        ax = axs[3]
        cases = sorted(next(iter(res["bands"].values()))["trip"]["stops"],
                       key=lambda k: (k.startswith("SWR 30"), float(k.split()[-2])))
        width, y_top = 0.8 / len(res["bands"]), 340.0
        for i, ((band, b), c) in enumerate(zip(res["bands"].items(), C2)):
            st = b["trip"]["stops"]
            x = np.arange(len(cases)) + (i - (len(res["bands"]) - 1) / 2) * width
            y = np.array([st[k]["vds_stop_max"] for k in cases])
            ax.bar(x, np.minimum(y, y_top), width * 0.9, color=c, label=names[band])
            for xi, yi in zip(x, y):
                if yi > y_top:                          # off the scale: the value in the bar
                    ax.text(xi, y_top - 6, f"{yi:.0f} V", color="white", fontsize=8.5, fontweight="bold",
                            rotation=90, ha="center", va="top")
            run = ax.plot(np.repeat(x, 2).reshape(-1, 2).T + np.array([[-0.38], [0.38]]) * width,
                          np.repeat([st[k]["vds_running"] for k in cases], 2).reshape(-1, 2).T, color=INK, lw=2)
        refs = [ax.axhline(100.0, color=INK2, lw=1.2, ls=(0, (6, 3))),
                ax.axhline(120.0, color=INK2, lw=1.2, ls=(0, (1.5, 2)))]
        ax.set_xticks(range(len(cases)))
        ax.set_xticklabels([k.replace("SWR 1 at", "50 ohm at").replace(" at ", ", ") for k in cases])
        ax.grid(axis="x", visible=False)
        ax.set(title="The drive stops for good: drain peak", ylim=(0, y_top),
               xlabel="load and V_ENV when the drive stops", ylabel="V, worst of four points in the period")
        h, lab = ax.get_legend_handles_labels()
        ax.legend(h + [run[0]] + refs, lab + ["while still running", "100 V rated", "120 V in pulses up to 5 ms"],
                  loc="upper left", ncol=2)
    fig.tight_layout()
    fig.savefig(OUT / "fig16_limits25.png")
    plt.close(fig)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--plot", action="store_true")
    ap.add_argument("--summary", action="store_true")
    ap.add_argument("--resume", action="store_true", help="keep the runs in results/limits25_raw.json")
    args = ap.parse_args()
    if args.plot:
        res = json.loads((OUT / "limits25.json").read_text(encoding="utf-8"))
        report(res)
        plot(res)
        return
    read = lambda name: json.loads((OUT / name).read_text(encoding="utf-8"))   # noqa: E731
    pa, heat, coupler, sup = read("pa25.json"), read("heat25.json"), read("coupler25.json"), read("supply25.json")
    if args.summary:
        results = read("limits25_raw.json")
    else:
        t0 = time.time()
        old = read("limits25_raw.json") if args.resume and (OUT / "limits25_raw.json").exists() else []
        old = {key_of(r): r for r in old}               # runs that the jobs of this run may take over
        stages = pa["summary"]["stages"][VARIANT]
        results = []
        with Pool(pa25.NPROC) as pool:
            for build in (lambda: jobs(stages), lambda: jobs2(results), lambda: jobs3(results)):
                js = build()                            # each stage from the results of the stages before
                todo = [j for j in js if key(*j) not in old]
                results += [old[key(*j)] for j in js if key(*j) in old] + list(pool.imap_unordered(job, todo))
                print(f"{len(todo)} jobs, {time.time() - t0:.0f} s", flush=True)
        results.sort(key=lambda r: (r["kind"], BANDS.index(r["band"]), r["f"], r["swr"], r["v"], r["ang"][0],
                                    r.get("stop", 0)))
        results = json.loads(json.dumps(results), parse_float=lambda x: float(f"{float(x):.5g}"))
        OUT.mkdir(exist_ok=True)
        (OUT / "limits25_raw.json").write_text(json.dumps(results, separators=(",", ":")) + "\n", encoding="utf-8",
                                               newline="\n")
    res = summarise(results, pa, heat, coupler, sup)
    res = json.loads(json.dumps(res), parse_float=lambda x: float(f"{float(x):.4g}"))
    OUT.mkdir(exist_ok=True)
    (OUT / "limits25.json").write_text(json.dumps(res, indent=1, ensure_ascii=False) + "\n", encoding="utf-8",
                                       newline="\n")
    report(res)
    plot(res)


if __name__ == "__main__":
    main()
