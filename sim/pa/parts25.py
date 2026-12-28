"""Stress on the parts of the 25 W stage of board v0.3: RF choke, network and low-pass of every band.

From the waveforms of pa25.py (one EPC2052 with the network of the band and the low-pass with the values of
sim/bands.py) at the V_ENV of a 25 W carrier, at every frequency of the table of segments: into 50 ohm, and into SWR 2
and 3 at every phase with the same V_ENV (before the firmware takes it back). For every part its current and voltage;
for the inductors their loss at Q 150 and the toroid that sheds it in free air with at most 25 K of rise (Micrometals,
"Iron powder cores for RF applications": a core takes about 2 hours to reach its temperature, intermittent operation
may be time-averaged, and iron powder held above 80 degC loses Q and inductance for good); for the capacitors the
loss at an assumed ESR; for the RF choke the direct current and the flux it carries.

At the top of 10 m, where 11 V are too little for 25 W, the V_ENV of the carrier goes up to the firmware's ceiling there.

Run:  python3 sim/pa/parts25.py          after pa25.py (it reads results/pa25.json); about 3.5 minutes on 10 cores
      python3 sim/pa/parts25.py --plot   table and figure again from results/parts25.json
"""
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
import pa25                                             # noqa: E402

OUT = HERE / "results"
VARIANT = pa25.BEST
SWR = (2.0, 3.0)
ANG = np.arange(0, 360, 30)
LOADS = [50.0 + 0j] + [50 * (1 + g) / (1 - g) for g in
                       ((s - 1) / (s + 1) * np.exp(1j * np.deg2rad(a)) for s in SWR for a in ANG)]
CHUNK = 7                   # loads per job: 4 jobs per frequency
Q_L = 150.0                 # Q of every inductor, as in pa25.py
ESR = 0.03                  # ESR of one C0G capacitor in 1206 at HF [ohm]; an assumption, for the loss per part
L_RFC = 3e-6                # the RF choke of pa25.py
# Toroids (Micrometals/Amidon): OD, ID, height [inch], and the loss per volume for 25 K of rise in free air [mW/cm^3]
# (the note above, figure G). The loss a core sheds for 25 K is that times its volume from the dimensions.
CORES = {"T37": (0.375, 0.205, 0.128, 1170), "T50": (0.500, 0.303, 0.190, 874), "T68": (0.690, 0.370, 0.190, 664),
         "T80": (0.795, 0.495, 0.250, 602), "T94": (0.942, 0.560, 0.312, 454), "T106": (1.060, 0.570, 0.437, 322),
         "T130": (1.300, 0.780, 0.437, 331), "T157": (1.570, 0.950, 0.570, 300)}
V02 = {"series L": "T68", "L2": {"80m": "T50"}, "L4": {"80m": "T50"}, "L6": {"80m": "T50"}}   # the cores of v0.2
LIMIT_K = 25.0              # 65 degC in 40 degC of air in the case, below the 80 degC of iron powder


def core_geometry(core):
    od, i_d, h, mw = CORES[core]
    cm = 2.54
    ae = (od - i_d) / 2 * h * cm * cm               # cm^2
    le = np.pi * (od - i_d) * cm / np.log(od / i_d)  # cm
    return ae, le, mw * ae * le / 1000               # cross-section, path, loss for 25 K [W]


def rise(core, p):
    """Temperature rise [K] of a toroid losing p [W] in free air: Micrometals, (P / A)^0.833, scaled to 25 K."""
    return LIMIT_K * (p / core_geometry(core)[2]) ** 0.833


def core_for(p):
    """The smallest toroid that sheds the loss p [W] with at most 25 K of rise."""
    return next((c for c in CORES if p <= core_geometry(c)[2]), "more than T157")


def v02_core(role, band):
    c = V02.get(role, "T37")
    return c.get(band, "T37") if isinstance(c, dict) else c


def parts(band):
    """The parts of one band: role, value, kind, and current and voltage from the waveforms w."""
    b = pa25.BANDS[band]
    c1, l2, c3, l4, c5, l6, c7 = b.lpf
    csh, cs, ls, cp = (x * 1e-9 for x in pa25.NET[VARIANT][band])
    pf = lambda c: f"{c * 1e12:.4g} pF" if c < 1e-9 else f"{c * 1e9:.3g} nF"
    return [  # role, value, kind, value [F, H], current, voltage
        ("RF choke", "3 µH", "L", L_RFC, lambda w: w["ic"], lambda w: w["vd"] - w["v_env"]),
        ("shunt C", pf(csh), "C", csh, lambda w: w["ir"] - w["is"], lambda w: w["vb"]),
        ("series C", pf(cs), "C", cs, lambda w: w["is"], lambda w: w["vcs"]),
        ("series L", f"{ls * 1e9:.3g} nH", "L", ls, lambda w: w["is"], None),
        ("output C", pf(cp), "C", cp, lambda w: (w["is"] - w["i8"]) * cp / (cp + c1), lambda w: w["vo"]),
        ("C1", pf(c1), "C", c1, lambda w: (w["is"] - w["i8"]) * c1 / (cp + c1), lambda w: w["vo"]),
        ("L2", f"{l2 * 1e6:.3g} µH", "L", l2, lambda w: w["i8"], lambda w: w["vo"] - w["v2"]),
        ("C3", pf(c3), "C", c3, lambda w: w["i8"] - w["i9"], lambda w: w["v2"]),
        ("L4", f"{l4 * 1e6:.3g} µH", "L", l4, lambda w: w["i9"], lambda w: w["v2"] - w["v3"]),
        ("C5", pf(c5), "C", c5, lambda w: w["i9"] - w["i10"], lambda w: w["v3"]),
        ("L6", f"{l6 * 1e6:.3g} µH", "L", l6, lambda w: w["i10"], lambda w: w["v3"] - w["vout"]),
        ("C7", pf(c7), "C", c7, lambda w: w["i10"] - w["i_load"], lambda w: w["vout"])]


def v_env_25w(stage, band):
    """V_ENV of a 25 W carrier at every frequency of the table of segments. pa25.py looks for it up to V_MAX: where that
    is too little, the power goes on rising with its square, up to the firmware's ceiling (pa25.v_ceiling)."""
    seg = stage["segments"]
    return [v if v < pa25.V_MAX else round(float(min(pa25.v_ceiling(band, f * 1e6), v * np.sqrt(pa25.P_PEP / p))), 2)
            for f, v, p in zip(seg["f_MHz"], stage["at_25W"]["v_env"], seg["p_25W"])]


def job(args):
    """One band, one frequency, one chunk of the loads, at the V_ENV of a 25 W carrier."""
    band, f, v, k = args
    t0 = time.time()
    z = np.array(LOADS[k * CHUNK:(k + 1) * CHUNK])
    r = pa25.solve(VARIANT, band, [dict(f=f, v=v, z=x) for x in z], wave=True, **pa25.steps(VARIANT))
    w = r["wave"]
    frac = np.diff(np.concatenate([w["t"], [1.0]]))[:, None]        # the steps as fractions of the period
    mean = lambda x: np.sum(x * frac, axis=0)
    ind, cap = z.imag > 1e-9, z.imag < -1e-9                         # the load as in steady(): R with L or C
    # A load of R with a series C leaves the network behind the series capacitor without a path for direct current:
    # the model does not set its DC level, and Newton's method may leave an offset there (110 V at 7.0 MHz into SWR 2,
    # 23 December 2026). On the board it is 0; it moves no current, so take it out of the voltages behind the series
    # capacitor (the output node, the low-pass, the load's own capacitor) and put it back into the series capacitor.
    off = mean(w["vo"])
    w = {**w, **{k: w[k] - off for k in ("vo", "v2", "v3", "vout")}, "vcs": w["vcs"] + off,
         "yl": w["yl"] - np.where(cap, off, 0.0)}
    w = {**w, "v_env": v, "i_load": np.where(ind, w["yl"], np.where(cap, (w["vout"] - w["yl"]) / z.real,
                                                                     w["vout"] / z.real))}
    out = {}
    for role, _, kind, val, cur, volt in parts(band):
        i = cur(w)
        i_rms = np.sqrt(mean(i * i))
        if volt is None:                                             # the series inductor: from its fundamental
            i1 = np.abs(2 * mean(i * np.exp(-2j * np.pi * w["t"])[:, None]))
            u_pk = i1 * 2 * np.pi * f * val
        else:
            u = volt(w)
            u_pk = np.max(np.abs(u), axis=0)
        x = dict(i_rms=i_rms, i_peak=np.max(np.abs(i), axis=0), u_peak=u_pk)
        if role == "RF choke":
            lam = np.cumsum((u - mean(u)) * frac, axis=0) / f        # flux linkage [V s]
            x.update(i_dc=mean(i), flux=(lam.max(axis=0) - lam.min(axis=0)) / 2)
        elif kind == "L":
            x["loss"] = i_rms ** 2 * 2 * np.pi * f * val / Q_L
            x["va"] = i_rms ** 2 * 2 * np.pi * f * val
        out[role] = {key: a.tolist() for key, a in x.items()}
    print(f"{band} {f / 1e6:7.3f} MHz part {k}  {time.time() - t0:4.0f} s, residual {r['err'].max():.0e}", flush=True)
    return dict(band=band, f=f, k=k, parts=out, err=float(r["err"].max()), p_out=r["p_out"].tolist())


def summarise(jobs, results):
    """Per band and part: the worst over the frequencies at 50 ohm, and over frequency and phase at SWR 2 and 3."""
    merged = {}
    for (band, f, _, _), x in sorted(zip(jobs, results), key=lambda q: (q[0][1], q[0][3])):
        m = merged.setdefault((band, f), dict(parts={}, err=0.0, p_out=[]))
        m["err"] = max(m["err"], x["err"])
        m["p_out"] += x["p_out"]
        for role, d in x["parts"].items():
            for key, a in d.items():
                m["parts"].setdefault(role, {}).setdefault(key, []).extend(a)
    n = len(ANG)
    summary = {}
    for band in pa25.BANDS:
        rows = [(f, m) for (b, f), m in sorted(merged.items()) if b == band]
        out = {}
        for role, value, kind, _, _, _ in parts(band):
            g = {key: np.array([m["parts"][role][key] for _, m in rows]) for key in rows[0][1]["parts"][role]}
            at50 = lambda key: float(g[key][:, 0].max())
            swr = lambda key, s: float(g[key][:, 1 + s * n:1 + (s + 1) * n].max())
            e = dict(value=value, kind=kind, i_rms_A=at50("i_rms"), i_rms_swr2_A=swr("i_rms", 0),
                     i_rms_swr3_A=swr("i_rms", 1), i_peak_A=at50("i_peak"), u_peak_V=at50("u_peak"),
                     u_peak_swr2_V=swr("u_peak", 0), u_peak_swr3_V=swr("u_peak", 1))
            if role == "RF choke":
                e.update(i_dc_A=at50("i_dc"), i_dc_swr3_A=swr("i_dc", 1), flux_uVs=1e6 * at50("flux"),
                         flux_swr3_uVs=1e6 * swr("flux", 1))
            elif kind == "L":
                e.update(loss_W=at50("loss"), loss_swr2_W=swr("loss", 0), va=at50("va"), core_25K=core_for(at50("loss")),
                         core_v02=v02_core(role, band), rise_v02_K=rise(v02_core(role, band), at50("loss")))
            else:
                e["loss_W"] = e["i_rms_A"] ** 2 * ESR
            out[role] = {key: (float(f"{x:.4g}") if isinstance(x, float) else x) for key, x in e.items()}
        summary[band] = dict(f_MHz=[f / 1e6 for f, _ in rows], p_out_W=[round(m["p_out"][0], 2) for _, m in rows],
                             residual=max(m["err"] for _, m in rows), parts=out)
    return summary


def report(s):
    for band, x in s.items():
        print(f"\n{band}: carrier {min(x['p_out_W']):.1f}-{max(x['p_out_W']):.1f} W into 50 ohm, residual "
              f"{x['residual']:.0e}")
        print(f"{'part':10s} {'value':>9s}   I rms: 50 ohm / SWR 2 / SWR 3   I peak   U peak: 50 ohm / SWR 3")
        for role, e in x["parts"].items():
            extra = ""
            if role == "RF choke":
                extra = f"DC {e['i_dc_A']:.2f} A (SWR 3: {e['i_dc_swr3_A']:.2f} A), flux {e['flux_uVs']:.2f} µVs"
            elif e["kind"] == "L":
                extra = (f"{e['va']:5.0f} VA, loss {e['loss_W']:4.2f} W: {e['core_v02']} +{e['rise_v02_K']:.0f} K, "
                         f"25 K needs {e['core_25K']}")
            else:
                extra = f"loss {e['loss_W']:4.2f} W at {ESR * 1e3:g} mΩ"
            print(f"{role:10s} {e['value']:>9s}   {e['i_rms_A']:5.2f} / {e['i_rms_swr2_A']:5.2f} / {e['i_rms_swr3_A']:5.2f} A"
                  f"       {e['i_peak_A']:5.2f} A  {e['u_peak_V']:6.1f} / {e['u_peak_swr3_V']:6.1f} V   {extra}")


def plot(s):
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
        "legend.labelcolor": INK})
    title = lambda b: "11 m and 10 m" if b == "10m" else b.replace("m", " m")
    lroles, croles = ["series L", "L2", "L4", "L6"], ["shunt C", "series C", "output C", "C1", "C3", "C5", "C7"]
    fig, axs = plt.subplots(1, 2, figsize=(14, 4.6), gridspec_kw=dict(width_ratios=(1, 1.4)))
    for k, (band, x) in enumerate(s.items()):
        e = x["parts"]
        axs[0].bar(np.arange(4) + (k - 1.5) * 0.2, [e[r]["loss_W"] for r in lroles], width=0.18, color=C[k],
                   label=title(band))
        axs[1].bar(np.arange(7) + (k - 1.5) * 0.2, [e[r]["i_rms_A"] for r in croles], width=0.18, color=C[k],
                   label=title(band))
    for core, dash in (("T37", (0, (1, 2))), ("T50", (0, (3, 2))), ("T68", (0, (6, 3))), ("T106", (0, (12, 3)))):
        p = core_geometry(core)[2]
        axs[0].axhline(p, color=INK2, lw=1.2, ls=dash)
        axs[0].text(4.45, p, f"{core}: 25 K", color=INK2, fontsize=9, va="center", ha="right",
                    bbox=dict(fc="white", ec="none", pad=1))
    axs[0].set_xticks(range(4), lroles)
    axs[0].set(title="Loss of each inductor at a 25 W carrier, Q 150", ylabel="W", xlim=(-0.5, 4.5))
    axs[1].set_xticks(range(7), croles)
    axs[1].set(title="Current in each capacitor at a 25 W carrier", ylabel="A rms")
    h, lab = axs[1].get_legend_handles_labels()
    fig.legend(h, lab, loc="upper center", ncol=4, bbox_to_anchor=(0.5, 1.01))
    for ax in axs:
        ax.grid(axis="x", visible=False)
    fig.tight_layout(rect=(0, 0, 1, 0.93))
    fig.savefig(OUT / "fig13_parts25.png")
    plt.close(fig)


def main():
    if "--plot" in sys.argv:
        s = json.loads((OUT / "parts25.json").read_text(encoding="utf-8"))
        report(s)
        return plot(s)
    d = json.loads((OUT / "pa25.json").read_text(encoding="utf-8"))["summary"]["stages"][VARIANT]
    jobs = [(band, f * 1e6, v, k) for band in pa25.BANDS
            for f, v in zip(d[band]["segments"]["f_MHz"], v_env_25w(d[band], band))
            for k in range(-(-len(LOADS) // CHUNK))]
    order = sorted(range(len(jobs)), key=lambda j: jobs[j][1])      # the long periods first
    with Pool(pa25.NPROC) as pool:
        res = pool.map(job, [jobs[j] for j in order], chunksize=1)
    s = summarise([jobs[j] for j in order], res)
    OUT.mkdir(exist_ok=True)
    (OUT / "parts25.json").write_text(json.dumps(s, indent=1, ensure_ascii=False) + "\n", encoding="utf-8",
                                      newline="\n")
    report(s)
    return plot(s)


if __name__ == "__main__":
    main()
