"""A clamp at the drain of board v0.3 as the alternative to delaying PA_EN_N at a reset (option 27 of 21 December
2026).

    .venv/bin/python sim/pa/clamp25.py

A fast diode (ES1D) from the drain to a 58 V TVS whose other end sits on V_ENV. The diode keeps the capacitance of
the TVS off the drain; its node charges to the peak of the drain and stays there, so the TVS conducts only once the
drain rises above V_ENV plus the breakdown of the TVS (64.4-71.2 V at 1 mA) plus a diode drop. Up to SWR 3 the drain
reaches 89 V at V_ENV = 11 V with the stages as routed (limits25.py), 78 V above V_ENV: on 40 m more than the lowest
breakdown (with the 0.3 nH assumed before routing, 69 V, the standoff voltage of 58 V). The TVS as a knee with
a resistance (V_C - V_BR,max) / I_PP from the data sheet; two parts of Würth: 824520581 (SMB, 600 W) and 824551581
(SMC, 3 kW, bidirectional, which in series with the diode does the same). The diode adds C_DIODE at the drain.

1. normal: 50 ohm across the segments of the band at 11 V, without the clamp, with the diode as built and with the
   shunt capacitor smaller by C_DIODE.
2. swr3: SWR 3 at 11 V, 12 phases at the edges and the centre of the band, with the TVS at its lowest breakdown:
   whether the clamp conducts, and what it takes then.
3. stop: the drive stops for good at four points of the period (as in limits25.py) from SWR 1 and SWR 30 at 11 V and
   from SWR 30 at 2 V, the worst phases of limits25.py, without and with both clamps: the drain over 3 µs and the
   energy into the clamp. The steady state before the stop gives what the clamp takes while the stage runs into an
   open or shorted line.
4. short: what a clamp does not cover, a transistor that turns into a short while V_ENV is up: the converter into it,
   averaged over its period, with its two inductors (WE-HCI with their saturation) and the supply path of
   supply25.py, until the firmware sets D = 0: once FWD has fallen to half behind its detector (C907 and C909 on
   10 kΩ each, R904 with the 10 kΩ at the ADC of v0.3) plus T_SAMPLE, or after 1 ms, when I_PA comes from the
   ADS1115.
"""
import json
import os
import pathlib
import sys
import time
from multiprocessing import Pool

os.environ.setdefault("OMP_NUM_THREADS", "1")           # one thread per process of the pool
os.environ.setdefault("OPENBLAS_NUM_THREADS", "1")
import numpy as np                                      # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
import pa25                                             # noqa: E402
import limits25 as lim                                  # noqa: E402
import supply25 as sup                                  # noqa: E402

OUT = HERE / "results"
VARIANT = pa25.BEST
BANDS = ("80m", "40m", "20m", "10m")
C_DIODE = 5e-12             # ES1D: 7 pF at 4 V reverse (onsemi); over a swing of 0 to 40-70 V about 3.3-4.8 pF
V_F, R_F = 0.75, 0.1        # diode: drop at the knee, and its rise with the current (0.92 V at 1 A)
V_BR = (64.4, 71.2)         # breakdown of the TVS at 1 mA, least and most (SMBJ58A)
V_C = 93.6                  # clamping voltage at I_PP, most
L_CLAMP = 5e-9              # the loop of diode (SMA), TVS and a capacitor to ground at the transistor
CLAMPS = {"none": None,
          "TVS in SMB, 824520581": ((V_C - V_BR[1]) / 6.5 + R_F, L_CLAMP),
          "TVS in SMC, 824551581": ((V_C - V_BR[1]) / 32.1 + R_F, L_CLAMP),
          "TVS in SMC, loop of 10 nH": ((V_C - V_BR[1]) / 32.1 + R_F, 2 * L_CLAMP)}
LOADS = (("SWR 1 at 11 V", 1.0, 11.0), ("SWR 30 at 11 V", 30.0, 11.0), ("SWR 30 at 2 V", 30.0, 2.0))
SMALLEST_C = 1e-12          # what is left of a shunt capacitor made smaller than the diode adds
V_IN, R_SHORT = 13.8, 0.05  # supply; RF choke, tracks and the shorted transistor
C_FILTER = (pa25.FILTER.c2, pa25.FILTER.c4 + pa25.FILTER.c69)     # C704; C705 with the bypass at the chokes
L_RFC = pa25.FILTER.l_rfc                                           # RF choke
R_DET, C_DET, T_SAMPLE = 10e3, 10e-9, 10e-6     # detector of FWD (coupler25.py); sampling and PWM


def net_with(band, retune):
    csh, cs, ls, cp = pa25.NET[VARIANT][band]
    if retune:
        csh = max(csh * 1e-9 - C_DIODE, SMALLEST_C) * 1e9
    return csh, cs, ls, cp


def point(band, f, z, v, clamp, v_br, retune):
    csh, cs, ls, cp = net_with(band, retune)
    p = dict(f=f, z=z, v=v, csh=csh * 1e-9, cs=cs * 1e-9, ls=ls * 1e-9, cp=cp * 1e-9)
    if clamp is not None:
        p.update(clamp_v=v + v_br + V_F, clamp_r=clamp[0], clamp_l=clamp[1], clamp_c=C_DIODE)
    return p


def worst_phase(limits, band, name):
    """Frequency and phase of a stop in limits25.json; the frequency there is rounded, the run took the edge or the
    centre of the band."""
    s = limits["bands"][band]["trip"]["stops"][name]
    b = pa25.BANDS[band]
    f = min((b.lo, (b.lo + b.hi) / 2, b.hi), key=lambda x: abs(x - s["f_MHz"] * 1e6))
    return f, s["ang"], s


def job(args):
    kind, band, extra = args
    t0 = time.time()
    b = pa25.BANDS[band]
    kw = dict(pa25.steps(VARIANT))
    out = dict(kind=kind, band=band)
    if kind == "normal":
        f = np.array([x[0] for x in pa25.SEGMENTS[band]]) * 1e6
        cases = (("none", None, False), ("diode", CLAMPS["TVS in SMB, 824520581"], False),
                 ("diode, shunt C smaller", CLAMPS["TVS in SMB, 824520581"], True))
        pts = [point(band, x, 50.0 + 0j, pa25.V_MAX, c, V_BR[0], rt) for _, c, rt in cases for x in f]
        r = pa25.solve(VARIANT, band, pts, net=net_with(band, False), **kw)
        n = len(f)
        out.update(f_MHz=(f / 1e6).tolist(), net=net_with(band, False), net_retuned=net_with(band, True))
        for k, (name, _, _) in enumerate(cases):
            s = slice(k * n, (k + 1) * n)
            out[name] = {key: [float(f"{x:.5g}") for x in r[key][s]]
                         for key in ("p_out", "eff", "p_fet", "vds_peak", "err")}
    elif kind == "swr3":
        f = (b.lo, (b.lo + b.hi) / 2, b.hi)[extra]
        pts = [point(band, f, z, pa25.V_MAX, CLAMPS["TVS in SMB, 824520581"], V_BR[0], True)
               for z in lim.loads(3.0, lim.ANG)]
        r = pa25.solve(VARIANT, band, pts, net=net_with(band, True), **kw)
        out.update(f_MHz=f / 1e6, vds_peak_max=float(r["vds_peak"].max()), p_clamp_max=float(r["p_clamp"].max()),
                   err_max=float(r["err"].max()))
    else:
        limits = json.loads((OUT / "limits25.json").read_text(encoding="utf-8"))
        name, swr, v = LOADS[extra]
        f, ang, _ = worst_phase(limits, band, name)
        z = complex(lim.loads(swr, [ang])[0])
        names = list(CLAMPS)
        pts = [point(band, f, z, v, c, V_BR[1], c is not None) for c in CLAMPS.values()]
        n_tail = int(np.ceil(lim.TAIL_US * 1e-6 * b.hi))
        r = pa25.solve(VARIANT, band, pts, net=net_with(band, False), tail=(list(lim.STOPS), n_tail), **kw)
        e, peak = r["tail_e_clamp"], r["tail_vds_peak"]
        out.update(load=name, f_MHz=f / 1e6, ang=ang,
                   rows=[dict(clamp=cn, vds_running=float(r["vds_peak"][i]), p_out=float(r["p_out"][i]),
                              p_fet=float(r["p_fet"][i]), p_clamp=float(r["p_clamp"][i]),
                              vds_stop=dict(zip((f"{x:g}" for x in lim.STOPS), peak[:, i].tolist())),
                              e_clamp_uJ=dict(zip((f"{x:g}" for x in lim.STOPS), (e[:, i] * 1e6).tolist())),
                              err=float(r["err"][i])) for i, cn in enumerate(names)])
    print(f"{kind:6s} {band} {extra if extra is not None else '':4} {time.time() - t0:5.0f} s", flush=True)
    return out


def fwd_half():
    """Time in which FWD falls to half once the RF stops: C907 behind the diode with R903 to ground, R904 into C909
    with the resistor at the ADC to ground, all alike."""
    a = np.array([[-2.0, 1.0], [1.0, -2.0]]) / (R_DET * C_DET)
    w, v = np.linalg.eigh(a)
    c = v.T @ np.array([1.0, 0.5])
    t = np.linspace(0, 1e-3, 100001)
    fwd = (v[1] * c * np.exp(np.outer(t, w))).sum(axis=1)
    return float(t[np.argmax(fwd <= 0.25)])


def l_sat(x, i):
    """Inductance of a WE-HCI at a current: 10 % less at i_sat10, 30 % at i_sat30, falling on beyond."""
    return x["l"] * np.interp(abs(i), [0, x["i_sat10"], x["i_sat30"], 2 * x["i_sat30"]], [1.0, 0.9, 0.7, 0.3])


def short(i0, t_off, h=5e-9):
    """Peak current in the short and in L701 and L702 from a carrier of i0, the converter at 11 V until t_off."""
    r = sum(sup.INPUT.values()) + sup.FET["r_on"] * sup.FET["hot"]
    y, peak = np.array([i0, 11.0, i0, 11.0, i0]), np.zeros(5)   # i(L701), v(C704), i(L702), v(C705), i(short)
    for k in range(int(1.5 * max(t_off, 100e-6) / h)):
        d = 11.0 / V_IN if k * h < t_off else 0.0
        dy = np.array([(d * (V_IN - r * y[0]) - y[1] - (sup.L1["r_dc"] + sup.R_SHUNT) * y[0]) / l_sat(sup.L1, y[0]),
                       (y[0] - y[2]) / C_FILTER[0], (y[1] - y[3] - sup.L3["r_dc"] * y[2]) / l_sat(sup.L3, y[2]),
                       (y[2] - y[4]) / C_FILTER[1], (y[3] - R_SHORT * y[4]) / L_RFC])
        y = y + h * dy
        peak = np.maximum(peak, np.abs(y))
    return dict(i0_A=i0, t_off_us=t_off * 1e6, i_short_A=float(peak[4]), i_L701_A=float(peak[0]),
                i_L702_A=float(peak[2]))


def summarise(results):
    s = {}
    for band in BANDS:
        rs = [r for r in results if r["band"] == band]
        normal = next(r for r in rs if r["kind"] == "normal")
        swr3 = [r for r in rs if r["kind"] == "swr3"]
        d = {"normal": {k: normal[k] for k in ("f_MHz", "net", "net_retuned", "none", "diode",
                                               "diode, shunt C smaller")},
             "swr3": {k: max(r[k] for r in swr3) for k in ("vds_peak_max", "p_clamp_max", "err_max")}, "stops": {}}
        for r in rs:
            for row in r["rows"] if r["kind"] == "stop" else ():
                d["stops"][f"{r['load']}, {row['clamp']}"] = dict(
                    f_MHz=r["f_MHz"], ang=r["ang"], vds_running=row["vds_running"], p_out_running=row["p_out"],
                    p_fet_running=row["p_fet"], p_clamp_running=row["p_clamp"], vds_stop=row["vds_stop"],
                    vds_stop_max=max(row["vds_stop"].values()), e_clamp_uJ_max=max(row["e_clamp_uJ"].values()),
                    err=row["err"])
        s[band] = d
    return s


def report(s, shorts):
    for band, d in s.items():
        n = d["normal"]
        print(f"{band}: shunt C {n['net'][0] * 1e3:.1f} pF -> {n['net_retuned'][0] * 1e3:.1f} pF")
        for name in ("none", "diode", "diode, shunt C smaller"):
            x = n[name]
            print(f"  50 ohm at 11 V, {name:24s}: P {min(x['p_out']):5.1f}-{max(x['p_out']):5.1f} W, "
                  f"efficiency {100 * min(x['eff']):4.1f}-{100 * max(x['eff']):4.1f} %, transistor "
                  f"{min(x['p_fet']):4.2f}-{max(x['p_fet']):4.2f} W, drain {max(x['vds_peak']):4.1f} V")
        w = d["swr3"]
        print(f"  SWR 3 at 11 V, TVS at {V_BR[0]} V: drain at most {w['vds_peak_max']:.1f} V, clamp "
              f"{w['p_clamp_max'] * 1e3:.2f} mW (residual {w['err_max']:.0e})")
        for key in (f"{ld}, {cn}" for ld, _, _ in LOADS for cn in CLAMPS):
            x = d["stops"][key]
            print(f"  {key:42s}: running {x['vds_running']:5.1f} V, {x['p_out_running']:5.1f} W out, transistor "
                  f"{x['p_fet_running']:5.1f} W, clamp {x['p_clamp_running']:5.2f} W; stop: drain "
                  f"{x['vds_stop_max']:5.1f} V, {x['e_clamp_uJ_max']:5.1f} µJ into the clamp "
                  f"(residual {x['err']:.0e})")
    for x in shorts:
        print(f"a transistor shorted at {x['i0_A']:.0f} A, D = 0 after {x['t_off_us']:.0f} µs: at most "
              f"{x['i_short_A']:.0f} A in the short, {x['i_L701_A']:.0f} A in L701, {x['i_L702_A']:.0f} A in L702")


def main():
    if "--report" in sys.argv:
        d = json.loads((OUT / "clamp25.json").read_text(encoding="utf-8"))
        return report(d["summary"], d["short"])
    t_fwd = fwd_half()
    print(f"FWD falls to half in {t_fwd * 1e6:.0f} µs")
    shorts = [short(i0, t) for i0 in (3.0, 7.0) for t in (t_fwd + T_SAMPLE, 1e-3)]
    if "--short" in sys.argv:                           # only the short, into the results on disk
        d = json.loads((OUT / "clamp25.json").read_text(encoding="utf-8"))
        d["short"] = shorts
        (OUT / "clamp25.json").write_text(json.dumps(d, indent=1), encoding="utf-8", newline="\n")
        return report(d["summary"], shorts)
    jobs = [("stop", b, k) for k in (1, 2, 0) for b in ("80m", "20m", "10m", "40m")]     # the long ones first
    jobs += [("swr3", b, k) for b in BANDS for k in range(3)] + [("normal", b, None) for b in BANDS]
    t0 = time.time()
    with Pool(min(pa25.NPROC, len(jobs))) as pool:
        results = pool.map(job, jobs, chunksize=1)
    s = summarise(results)
    OUT.mkdir(exist_ok=True)
    (OUT / "clamp25.json").write_text(json.dumps(dict(summary=s, short=shorts, runs=results), indent=1),
                                      encoding="utf-8", newline="\n")
    report(s, shorts)
    print(f"{time.time() - t0:.0f} s")


if __name__ == "__main__":
    main()
