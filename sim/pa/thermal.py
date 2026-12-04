"""Heat in the three BS170 and the drain peak into a mismatched antenna, on every band: the limits for the firmware.

Per band at the lower edge, the centre and the upper edge, V_ENV = 11 V (the firmware's ceiling), R_on 2.2 ohm and
3.3 ohm (a junction near 100 °C): a matched antenna and SWR 1.25, 1.5, 2 and 3 at 12 angles of the reflection
coefficient. The loss is the mean of v_drain * i_switch (channel, body diode, hard switching), shared by the three
transistors. Junction temperature for a continuous carrier with R_thJA = 150 K/W (BS170: 830 mW at 25 °C, derated
by 6.6 mW/K), at 25 °C and 40 °C ambient.

From the worst case over frequency and angle, per band:
- voltage limit (E3a): V_ENV,max = 11 V * 54 V / drain peak at 11 V, so the drain stays at 90 % of the 60 V of
  the BS170. The drain peak follows V_ENV; the runs at 8 V check that.
- thermal limit (E3b): the V_ENV that keeps a continuous carrier at 0.5 W per transistor, from the loss at 11 V
  scaled with V_ENV^2 (checked at 8 V as well). The firmware holds the measured average instead, so SSB is not
  touched.

Run:  python3 sim/pa/thermal.py           simulate (about half an hour on 3 cores), then plot
      python3 sim/pa/thermal.py --plot    plot again from results/thermal_raw.json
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
from bands import BANDS                                 # noqa: E402

OUT = HERE / "results"
V_MAX = 11.0                # firmware ceiling of V_ENV
V_CHECK = 8.0               # second voltage at SWR 2, band centre: does the scaling hold?
SWR = (1.25, 1.5, 2.0, 3.0)
ANG = np.arange(0, 360, 30)  # angles of the reflection coefficient
RON = (2.2, 3.3)            # R_on of one BS170 at the gate drive of U802: normal, and hot
N_FET = 3
R_TH = 150.0                # K/W, junction to ambient, TO-92 on the board
T_AMB = (25.0, 40.0)
V_DS_MAX = 60.0
V_DS_LIMIT = 54.0           # 90 % of V_DS_MAX
P_FET_LIMIT = 0.5           # W per transistor for a continuous carrier: 115 °C at 40 °C ambient
STEPS = 500


def cycles(f):
    """RF periods to simulate: about 9 µs, so the choke current settles."""
    return int(max(60, 9e-6 * f))


def loads(r_load):
    """(label, V_ENV, load impedance) of one run: matched, the SWR circles, and the check at 8 V."""
    out = [("1.0", V_MAX, complex(r_load), 0.0)]
    for s in SWR:
        g = (s - 1) / (s + 1)
        for a in ANG:
            gam = g * np.exp(1j * np.deg2rad(a))
            out.append((f"{s:g}", V_MAX, r_load * (1 + gam) / (1 - gam), float(a)))
    return out


def jobs():
    out = []
    for b in BANDS.values():
        for k, f in enumerate((b.lo, (b.lo + b.hi) / 2, b.hi)):
            for ron in RON:
                out.append((b.name, float(f), ron, k == 1))
    return sorted(out, key=lambda j: -cycles(j[1]))       # long runs first


def run(job):
    name, f, ron, centre = job
    st = ce.band_stage(BANDS[name], f)
    st.fet = ce.Fet(ron=ron)
    ls = loads(st.r_load)
    if centre:                                          # the same SWR 2 circle at V_CHECK
        ls += [("2-check", V_CHECK, z, a) for s, v, z, a in ls if s == "2"]
    r, w = ce.simulate(st, np.array([x[1] for x in ls]), cycles=cycles(f), steps=STEPS,
                       z_load=np.array([x[2] for x in ls]))
    p_stage = np.mean(w["vd"] * w["isw"], axis=0)
    print(f"{name:4s} {f / 1e6:7.3f} MHz R_on {ron}", flush=True)
    return {"band": name, "f": f, "ron": ron, "swr": [x[0] for x in ls], "venv": [x[1] for x in ls],
            "angle": [x[3] for x in ls], "p_out": np.asarray(r["p_out"]).tolist(),
            "p_dc": np.asarray(r["p_dc"]).tolist(), "p_fet": (p_stage / N_FET).tolist(),
            "vd_peak": np.asarray(r["vd_peak"]).tolist()}


def simulate_all():
    with Pool(3) as p:
        raw = p.map(run, jobs(), chunksize=1)
    OUT.mkdir(exist_ok=True)
    (OUT / "thermal_raw.json").write_text(json.dumps({"runs": raw}))
    return raw


def worst(raw, band, swr, key, ron=None, venv=V_MAX):
    vals = [v for x in raw if x["band"] == band and (ron is None or x["ron"] == ron)
            for s, u, v in zip(x["swr"], x["venv"], x[key]) if s == swr and u == venv]
    return max(vals)


def crossing(xs, ys, level):
    """First x where the piecewise linear ys(xs) reaches level, None if it stays below."""
    for (x0, y0), (x1, y1) in zip(zip(xs, ys), zip(xs[1:], ys[1:])):
        if y0 <= level <= y1 and y1 > y0:
            return x0 + (x1 - x0) * (level - y0) / (y1 - y0)
    return None if ys[0] < level else xs[0]


def summarise(raw):
    swrs = ["1.0"] + [f"{s:g}" for s in SWR]
    xs = [1.0] + list(SWR)
    out = {"assumptions": {"v_env_V": V_MAX, "r_on_ohm": list(RON), "r_th_K_per_W": R_TH, "fets": N_FET,
                           "drain_limit_V": V_DS_LIMIT, "loss_limit_W_per_fet": P_FET_LIMIT,
                           "swr": xs, "angles_deg": ANG.tolist()}, "bands": {}}
    for name in BANDS:
        vd = [worst(raw, name, s, "vd_peak") for s in swrs]
        p_hot = [worst(raw, name, s, "p_fet", RON[-1]) for s in swrs]
        p_norm = [worst(raw, name, s, "p_fet", RON[0]) for s in swrs]
        p_out_min = [min(v for x in raw if x["band"] == name for s2, u, v in zip(x["swr"], x["venv"], x["p_out"])
                         if s2 == s and u == V_MAX) for s in swrs]
        # the check: worst at 8 V against the scaled worst at 11 V, SWR 2, band centre
        cen = [x for x in raw if x["band"] == name and "2-check" in x["swr"]]
        vd_ratio = worst(cen, name, "2-check", "vd_peak", venv=V_CHECK) / worst(cen, name, "2", "vd_peak") / (
            V_CHECK / V_MAX)
        p_ratio = max(worst(cen, name, "2-check", "p_fet", ron, venv=V_CHECK) / worst(cen, name, "2", "p_fet", ron)
                      for ron in RON) / (V_CHECK / V_MAX) ** 2
        out["bands"][name] = {
            "drain_peak_V": [round(v, 1) for v in vd],
            "loss_W_per_fet": [round(v, 3) for v in p_norm],
            "loss_W_per_fet_hot": [round(v, 3) for v in p_hot],
            "junction_C_hot": {f"{t:g} C ambient": [round(t + R_TH * p, 0) for p in p_hot] for t in T_AMB},
            "p_out_min_W": [round(v, 2) for v in p_out_min],
            "full_power_up_to_swr": (round(c, 2) if (c := crossing(xs, vd, V_DS_LIMIT)) else f"> {xs[-1]:g}"),
            "v_env_max_voltage_V": [round(float(min(V_MAX, V_MAX * V_DS_LIMIT / v)), 2) for v in vd],
            "v_env_max_thermal_V": [round(float(min(V_MAX, V_MAX * np.sqrt(P_FET_LIMIT / p))), 2) for p in p_hot],
            "scaling_check_8V": {"drain_peak": round(vd_ratio, 3), "loss": round(p_ratio, 3)}}
    return out


def plot(summary):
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
    xs = summary["assumptions"]["swr"]
    fig, axs = plt.subplots(1, 3, figsize=(14, 4.2))
    for i, (n, s) in enumerate(summary["bands"].items()):
        lbl = n.replace("m", " m")
        axs[0].plot(xs, s["drain_peak_V"], color=C[i], marker="o", label=lbl)
        axs[1].plot(xs, s["loss_W_per_fet_hot"], color=C[i], marker="o", label=lbl)
        axs[2].plot(xs, s["v_env_max_voltage_V"], color=C[i], marker="o", label=lbl)
        axs[2].plot(xs, s["v_env_max_thermal_V"], color=C[i], lw=1.3, ls="--")
    axs[0].axhline(V_DS_MAX, color=C[7], lw=1.2)
    axs[0].axhline(V_DS_LIMIT, color=INK2, lw=1, ls="--")
    axs[0].text(1.02, V_DS_MAX + 0.3, "BS170 limit 60 V", color=INK2, fontsize=8.5, va="bottom")
    axs[0].text(3.0, V_DS_LIMIT - 0.6, "firmware limit 54 V", color=INK2, fontsize=8.5, ha="right", va="top")
    axs[0].set(title="Drain peak at V_ENV = 11 V", xlabel="SWR", ylabel="V", ylim=(40, 66))
    axs[1].axhline(P_FET_LIMIT, color=INK2, lw=1, ls="--")
    axs[1].axhline((150 - 40) / R_TH, color=C[7], lw=1.2)
    axs[1].text(2.98, P_FET_LIMIT - 0.03, "0.5 W: 115 °C at 40 °C ambient", color=INK2, fontsize=8.5, ha="right",
                va="top")
    axs[1].text(2.98, (150 - 40) / R_TH - 0.03, "150 °C at 40 °C ambient", color=INK2, fontsize=8.5, ha="right",
                va="top")
    axs[1].set(title="Loss per BS170 at 11 V, continuous carrier", xlabel="SWR", ylabel="W (R_on hot)",
               ylim=(0, 1.9))
    axs[2].set(title="Allowed V_ENV", xlabel="SWR", ylabel="V", ylim=(5, 11.5))
    axs[2].text(1.02, 5.3, "solid: drain ≤ 54 V (always)\ndashed: ≤ 0.5 W per BS170 (long carriers)",
                color=INK2, fontsize=8.5)
    for ax in axs:
        ax.set_xticks(xs)
        ax.set_xticklabels([f"{x:g}" for x in xs])
    axs[0].legend(loc="lower right", ncol=2)
    fig.tight_layout()
    fig.savefig(OUT / "fig8_thermal.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)


def main():
    if "--plot" in sys.argv:
        raw = json.loads((OUT / "thermal_raw.json").read_text())["runs"]
    else:
        raw = simulate_all()
    summary = summarise(raw)
    (OUT / "thermal.json").write_text(json.dumps(summary, indent=1, ensure_ascii=False))
    plot(summary)
    for n, s in summary["bands"].items():
        print(n, "drain:", s["drain_peak_V"], "loss hot:", s["loss_W_per_fet_hot"], "full power up to SWR",
              s["full_power_up_to_swr"], "V_ENV volt:", s["v_env_max_voltage_V"], "therm:", s["v_env_max_thermal_V"],
              "check:", s["scaling_check_8V"])


if __name__ == "__main__":
    main()
