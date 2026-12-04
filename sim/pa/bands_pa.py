"""Class E stage on every band: the networks of sheet PA networks with the low-pass of the band (sim/bands.py).

Per band, across the band: output power, drain efficiency, drain peak and the drain voltage at turn-on for
V_ENV from 0 to 12 V, so the same runs give AM-AM, AM-PM and the drive feedthrough (output at V_ENV = 0).
Into an SWR of 2: the drain peak at V_ENV = 11 V, the firmware's ceiling, at the band edges and the centre.
11 m: transmission with the 10 m network, which needs JP203 cut and the firmware setting.

Run:  python3 sim/pa/bands_pa.py                simulate (about 20 minutes on 3 cores), then plot
      python3 sim/pa/bands_pa.py --only 80m [--kinds sweep,swr2,char]
                                                simulate one band again and merge it into results/bands_raw.json
      python3 sim/pa/bands_pa.py --plot         plot again from results/bands_raw.json
"""
import json
import pathlib
import sys
from multiprocessing import Pool

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent))
sys.path.insert(0, str(HERE))
import classe as ce                                     # noqa: E402
from bands import BANDS, RX_ONLY, shunt_total, x_net   # noqa: E402

OUT = HERE / "results"
VENV = np.array([0.0, 1, 2, 3, 4, 6, 8, 10, 11, 12])
VENV_FINE = np.linspace(0, 14, 29)          # characteristic at the band centre for sim/pa/polar_check.py
V_MAX = 11.0                # firmware ceiling of V_ENV
STEPS = 500                 # time steps per RF period
NF = 5                      # frequencies across each band
ANG = np.arange(0, 360, 30)  # angles of the reflection coefficient on the SWR 2 circle


def cycles(f):
    """RF periods to simulate: about 9 µs, so the choke current settles (L801 / 20 ohm = 0.75 µs)."""
    return int(max(60, 9e-6 * f))


def jobs():
    out = []
    for b in BANDS.values():
        fs = np.linspace(b.lo, b.hi, NF)
        out += [(b.name, float(f), "sweep") for f in fs]
        out += [(b.name, float(f), "swr2") for f in fs[[0, NF // 2, -1]]]
        out += [(b.name, float(fs[NF // 2]), "char")]
    lo, hi, via = RX_ONLY["11m"]
    out += [("11m", float(f), "sweep") for f in (lo, (lo + hi) / 2, hi)]
    out += [("11m", (lo + hi) / 2, "swr2")]
    return sorted(out, key=lambda j: -cycles(j[1]))       # long runs first


def run(job):
    name, f, kind = job
    b = BANDS[RX_ONLY[name][2] if name in RX_ONLY else name]
    st = ce.band_stage(b, f)
    if kind == "sweep":
        r, _ = ce.simulate(st, VENV, cycles=cycles(f), steps=STEPS)
    elif kind == "char":
        r, _ = ce.simulate(st, VENV_FINE, cycles=cycles(f), steps=STEPS)
    else:
        gam = np.exp(1j * np.deg2rad(ANG)) / 3
        r, _ = ce.simulate(st, np.full(ANG.size, V_MAX), cycles=cycles(f), steps=STEPS,
                           z_load=st.r_load * (1 + gam) / (1 - gam))
    res = {k: np.asarray(v).tolist() for k, v in r.items() if k != "harm_dbc"}
    res["harm_dbc"] = {str(h): np.asarray(v).tolist() for h, v in r["harm_dbc"].items()}
    print(f"{name:4s} {f / 1e6:7.3f} MHz {kind}", flush=True)
    return {"band": name, "f": f, "kind": kind, "r": res}


def simulate_all(only=None, kinds=("sweep", "swr2", "char")):
    """All runs, or those of the bands in only (and of the given kinds), merged into the runs on disk."""
    def sel(band, kind):
        return (only is None or band in only) and kind in kinds
    todo = [j for j in jobs() if sel(j[0], j[2])]
    keep = [] if only is None else [x for x in json.loads((OUT / "bands_raw.json").read_text())["runs"]
                                    if not sel(x["band"], x["kind"])]
    with Pool(3) as p:
        raw = keep + p.map(run, todo, chunksize=1)
    OUT.mkdir(exist_ok=True)
    (OUT / "bands_raw.json").write_text(json.dumps({"venv": VENV.tolist(), "angles": ANG.tolist(), "runs": raw}))
    return raw


def summarise(raw):
    """Per band: the figures the documents quote."""
    i11 = int(np.argmin(np.abs(VENV - V_MAX)))
    i12 = int(np.argmin(np.abs(VENV - 12)))
    out = {}
    for name in list(BANDS) + list(RX_ONLY):
        sw = sorted((x for x in raw if x["band"] == name and x["kind"] == "sweep"), key=lambda x: x["f"])
        if not sw:
            continue
        mm = sorted((x for x in raw if x["band"] == name and x["kind"] == "swr2"), key=lambda x: x["f"])
        b = BANDS[RX_ONLY[name][2] if name in RX_ONLY else name]
        r = {"f_MHz": [round(x["f"] / 1e6, 4) for x in sw],
             "p_11V": [round(x["r"]["p_out"][i11], 2) for x in sw],
             "p_12V": [round(x["r"]["p_out"][i12], 2) for x in sw],
             "eff_11V": [round(x["r"]["eff"][i11], 3) for x in sw],
             "vd_peak_11V": [round(x["r"]["vd_peak"][i11], 1) for x in sw],
             "vd_at_on_11V": [round(x["r"]["vd_at_on"][i11], 1) for x in sw],
             "h2_dbc_11V": [round(x["r"]["harm_dbc"]["2"][i11], 1) for x in sw],
             "h3_dbc_11V": [round(x["r"]["harm_dbc"]["3"][i11], 1) for x in sw]}
        if name in BANDS:
            w0 = 2 * np.pi * b.f0
            r["network"] = {"f0_MHz": b.f0 / 1e6, "x_l_ohm": round(w0 * b.l_s, 1), "x_net_ohm": round(x_net(b), 1),
                            "shunt_total_pF": round(shunt_total(b) * 1e12, 1), "c_shb_pF": b.c_shb * 1e12,
                            "c_s_pF": b.c_s * 1e12, "l_s_uH": b.l_s * 1e6, "c_p_pF": b.c_p * 1e12,
                            "winding": b.l_s_part}
        c = sw[len(sw) // 2]["r"]           # band centre
        amp, ph = np.array(c["amp"]), np.array(c["phase_deg"])
        ph = (ph - ph[i12] + 180) % 360 - 180
        r["centre"] = {"f_MHz": round(sw[len(sw) // 2]["f"] / 1e6, 4),
                       "ampm_deg": [round(v, 1) for v in ph],
                       "amam": [round(v, 3) for v in amp / (VENV / 12 * amp[i12] + 1e-30)],
                       "feedthrough_db": round(float(20 * np.log10(amp[0] / amp[i12])), 1),
                       "p_out": [round(v, 3) for v in c["p_out"]], "eff": [round(v, 3) for v in c["eff"]]}
        r["swr2_11V"] = {f"{x['f'] / 1e6:.3f} MHz": {"vd_peak_max": round(max(x["r"]["vd_peak"]), 1),
                                                       "p_min": round(min(x["r"]["p_out"]), 2),
                                                       "p_max": round(max(x["r"]["p_out"]), 2)} for x in mm}
        r["swr2_vd_peak_max"] = max(v["vd_peak_max"] for v in r["swr2_11V"].values())
        # DC load that the stage presents to the envelope filter, and what the filter then does
        r_dc = float(VENV[i11] / c["i_dc"][i11])
        f = np.logspace(2, 5, 400)
        h = ce.env_response(ce.EnvFilter(), f, r_dc)
        gd = ce.group_delay(f, h)
        band = f <= 20e3
        r["envelope"] = {"r_dc_11V": round(r_dc, 1),
                         "gain_dev_to_20k_db": round(float(20 * np.log10(np.abs(h[band]).min() / abs(h[0]))), 2),
                         "gd_ripple_to_20k_us": round(float(gd[band].max() - gd[band].min()) * 1e6, 2)}
        out[name] = r
    return out


def plot(raw, summary):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    C = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"]
    INK, INK2, GRID, AXIS = "#191919", "#666666", "#e7e7e7", "#c2c2c2"
    plt.rcParams.update({
        "figure.dpi": 100, "savefig.dpi": 150, "font.size": 10, "font.family": "sans-serif", "text.color": INK,
        "axes.edgecolor": AXIS, "axes.labelcolor": INK2, "axes.titlecolor": INK, "axes.titlesize": 11,
        "axes.titleweight": "bold", "axes.titlelocation": "left", "axes.spines.top": False,
        "axes.spines.right": False, "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.8,
        "xtick.color": INK2, "ytick.color": INK2, "legend.frameon": False, "legend.fontsize": 9,
        "legend.labelcolor": INK, "lines.linewidth": 2.0, "lines.markersize": 6,
        "lines.markeredgecolor": "white", "lines.markeredgewidth": 1.2})
    names = list(BANDS)

    # power and efficiency across each band
    fig, axs = plt.subplots(2, 4, figsize=(13, 5.6), sharey="row")
    for i, n in enumerate(names):
        s = summary[n]
        ax, ax2 = axs[0, i], axs[1, i]
        ax.axhline(5, color=AXIS, lw=1.2)
        ax.plot(s["f_MHz"], s["p_12V"], color=C[i], lw=1.4, ls="--", marker="o", label="V_ENV = 12 V")
        ax.plot(s["f_MHz"], s["p_11V"], color=C[i], marker="o", label="V_ENV = 11 V")
        ax.set(title=n.replace("m", " m"), ylim=(3, 8))
        ax2.plot(s["f_MHz"], [100 * e for e in s["eff_11V"]], color=C[i], marker="o")
        ax2.set(xlabel="Frequency [MHz]", ylim=(70, 90))
        if n == "10m":
            t = summary["11m"]
            ax.plot(t["f_MHz"], t["p_11V"], color=C[6], marker="s", label="11 m (JP203 cut)")
            ax2.plot(t["f_MHz"], [100 * e for e in t["eff_11V"]], color=C[6], marker="s")
        ax.legend(loc="lower left", fontsize=8)
    axs[0, 0].set_ylabel("Output power [W]")
    axs[1, 0].set_ylabel("Drain efficiency [%]")
    axs[0, 0].text(0.02, 0.97, "5 W", transform=axs[0, 0].transAxes, color=INK2, fontsize=8.5, va="top")
    fig.tight_layout()
    fig.savefig(OUT / "fig5_bands_power.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)

    # AM-AM and AM-PM at the band centre
    v = np.array(VENV)
    m = v >= 1
    fig, axs = plt.subplots(1, 2, figsize=(10, 3.6))
    for i, n in enumerate(names):
        c = summary[n]["centre"]
        axs[0].plot(v[m], np.array(c["amam"])[m], color=C[i], marker="o", label=n.replace("m", " m"))
        axs[1].plot(v[m], np.array(c["ampm_deg"])[m], color=C[i], marker="o", label=n.replace("m", " m"))
    axs[0].axhline(1, color=AXIS, lw=1.2)
    axs[0].set(title="AM-AM: amplitude / straight line through 12 V", xlabel="V_ENV [V]", ylabel="Ratio")
    axs[1].set(title="AM-PM, relative to 12 V", xlabel="V_ENV [V]", ylabel="Phase [°]")
    for ax in axs:
        ax.legend(loc="lower right", ncol=2)
    fig.tight_layout()
    fig.savefig(OUT / "fig6_bands_amam_ampm.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)

    # drain peak into SWR 2 at 11 V
    fig, ax = plt.subplots(figsize=(10, 3.6))
    for i, n in enumerate(names + ["11m"]):
        for x in raw:
            if x["band"] == n and x["kind"] == "swr2":
                f_mid = summary[n]["swr2_11V"]
                centre = abs(x["f"] / 1e6 - summary[n]["centre"]["f_MHz"]) < 1e-3
                ax.plot(ANG, x["r"]["vd_peak"], color=C[i if n != "11m" else 6], lw=2.0 if centre else 1.0,
                        alpha=1.0 if centre else 0.6, marker="o" if centre else None,
                        label=n.replace("m", " m") if centre else None)
    ax.axhline(60, color=C[7], lw=1.2)
    ax.text(5, 59.4, "BS170 limit 60 V", color=INK2, fontsize=8.5, va="top")
    ax.set(title="Drain peak at V_ENV = 11 V into SWR 2 (thick: band centre, thin: band edges)",
           xlabel="Angle of the reflection coefficient [°]", ylabel="V", xticks=range(0, 361, 60), ylim=(30, 66))
    ax.legend(loc="lower left", ncol=5)
    fig.tight_layout()
    fig.savefig(OUT / "fig7_bands_mismatch.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)


def main():
    if "--plot" in sys.argv:
        raw = json.loads((OUT / "bands_raw.json").read_text())["runs"]
    elif "--only" in sys.argv:
        kinds = sys.argv[sys.argv.index("--kinds") + 1].split(",") if "--kinds" in sys.argv else ("sweep", "swr2", "char")
        raw = simulate_all(sys.argv[sys.argv.index("--only") + 1].split(","), kinds)
    else:
        raw = simulate_all()
    summary = summarise(raw)
    (OUT / "results_bands.json").write_text(json.dumps(summary, indent=1, ensure_ascii=False))
    plot(raw, summary)
    for n, s in summary.items():
        print(n, "P(11 V):", s["p_11V"], "eff:", s["eff_11V"], "Vpk:", s["vd_peak_11V"],
              "SWR2 Vpk max:", s["swr2_vd_peak_max"], "AM-PM:", s["centre"]["ampm_deg"][1],
              "feedthrough:", s["centre"]["feedthrough_db"])


if __name__ == "__main__":
    main()
