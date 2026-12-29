# SPDX-License-Identifier: MIT
# Copyright (c) 2026 OpenShortWave contributors
"""The phase path through the Si5351, computed and measured, in one figure: phase-path.png.

    .venv/bin/python measurements/phase_path.py

Computed is sim/polar (null-synchronous updates with projection); above 48 kS/s, where its curve ends, the pattern that
was sent to the chip. Measured are the runs of 19 and 20 December 2026 in this folder: the mean of eight positions of
the two tones between the updates, and the worst of them.
"""
import json
import pathlib

import matplotlib

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

HERE = pathlib.Path(__file__).resolve().parent
SWEEP, BANDS = HERE / "rate-sweep-20261219-195511", HERE / "four-band-20261220"
COMPUTED, MEASURED = "#257de0", "#f47230"       # as in the reports of the quick test
INK, INK2, GRID, AXIS = "#191919", "#666666", "#e7e7e7", "#c2c2c2"

plt.rcParams.update({
    "figure.dpi": 100, "savefig.dpi": 150, "font.size": 10, "font.family": "sans-serif", "text.color": INK,
    "axes.edgecolor": AXIS, "axes.labelcolor": INK2, "axes.titlecolor": INK, "axes.titlesize": 11,
    "axes.titleweight": "bold", "axes.titlelocation": "left", "axes.spines.top": False, "axes.spines.right": False,
    "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.8, "xtick.color": INK2, "ytick.color": INK2,
    "legend.frameon": False, "legend.fontsize": 9, "legend.labelcolor": INK, "lines.linewidth": 2.0,
    "lines.markersize": 7, "lines.markeredgecolor": "white", "lines.markeredgewidth": 1.2})


def load(path):
    return json.loads(path.read_text(encoding="utf-8"))


def points(ax, x, mean, worst, marker, label):
    ax.vlines(x, mean, worst, color=MEASURED, lw=1.6, zorder=3)
    ax.plot(x, mean, marker, color=MEASURED, zorder=4, label=label)


def rates(ax):
    phase = load(HERE.parent / "sim" / "polar" / "results" / "results.json")["phase"]
    runs = load(SWEEP / "phase-metrics.json")["summary"] + load(SWEEP / "four-ms-phase-metrics.json")["summary"]
    x = [r / 1e3 for r in phase["rates"]] + [r["actual"] / 1e3 for r in runs if r["actual"] > 52e3]
    y = phase["methods"]["nullsync"]["imd3"] + [r["cmd_db"] for r in runs if r["actual"] > 52e3]
    ax.semilogx(x, y, color=COMPUTED, label="Computed")
    points(ax, [r["actual"] / 1e3 for r in runs], [r["meas_db"] for r in runs], [r["meas_db_max"] for r in runs], "o",
           "Measured, mean and worst of 8")
    ax.axvline(8, color=AXIS, lw=0.9, ls="--")
    ax.text(8.2, -77, "I²C at 400 kHz, the data\nsheet's limit, ends here", color=INK2, fontsize=8.5)
    for rate, y, clock in ((16.2, -46.4, "1 MHz"), (24, -53.5, "2 MHz"), (34.8, -58.6, "2 MHz"), (49.5, -60, "3 MHz"),
                           (67.5, -60, "3.75 MHz")):
        ax.text(rate, y, clock, color=INK2, fontsize=8.5, ha="center")
    ax.set_xticks([5, 8, 12, 16, 24, 35, 50, 66])
    ax.set_xticklabels(["5", "8", "12", "16", "24", "35", "50", "66"])
    ax.minorticks_off()
    ax.set_xlim(4.6, 76)
    ax.set_ylim(-80, -25)
    ax.set_xlabel("Si5351 updates per second [kS/s]")
    ax.set_ylabel("IMD3 [dBc]  (lower is better)")
    ax.set_title("Two-tone IMD3 of the phase on 20 m, with its I²C clock")
    ax.legend(loc="upper right")


def bands(ax):
    names = ("80m", "40m", "20m", "10m")
    runs = [(load(BANDS / "results.json"), "o", -0.09, "Right after switching on"),
            (load(BANDS / "repeat" / "results.json"), "s", 0.09, "Warm")]
    computed = [r["commanded_dbc"] for r in runs[0][0]]
    ax.axhline(sum(computed) / len(computed), color=COMPUTED, zorder=2, label="Computed")
    for listed, marker, shift, label in runs:
        by = {r["band"]: r for r in listed}
        points(ax, [i + shift for i in range(4)], [by[n]["measured_dbc"] for n in names],
               [by[n]["measured_dbc_max"] for n in names], marker, label)
    ax.set_xticks(range(4), [f"{n[:-1]} m" for n in names])
    ax.set_xlim(-0.5, 3.5)
    ax.set_ylim(-60, -54)
    ax.grid(axis="x", visible=False)
    ax.set_title("On every band at 24 kS/s")
    ax.legend(loc="lower left")


if __name__ == "__main__":
    fig, (left, right) = plt.subplots(1, 2, figsize=(11, 4.3), width_ratios=(1.7, 1))
    rates(left)
    bands(right)
    fig.tight_layout(w_pad=3)
    fig.savefig(HERE / "phase-path.png", bbox_inches="tight", facecolor="white")
