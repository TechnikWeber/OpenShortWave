"""Band filters of dev board v0.1 with their component values: TX low-pass and RX band-pass of every band.

TX: K901 -> relay -> 7th-order Chebyshev low-pass (0.1 dB) -> relay -> coupler, between 50 ohm.
RX: antenna -> low-pass (the same one) -> K901 -> relay -> band-pass (series LC, shunt LC) -> relay -> Tayloe
detector, which is taken as 50 ohm here.

Parasitics: every relay contact 10 nH; capacitors with their ESL plus a via (1.2 nH for 1206, 1.0 nH for 0805);
toroids with Q 150 (T37-6) or 120 (T50-2) and 2 pF winding capacitance; the SMD inductors of the band-pass with
their datasheet Q (WE-RFI 20, WE-KI 40) and the winding capacitance that their minimum self-resonance implies.
Values the datasheets do not give are assumptions and marked as such.

Run:  python3 sim/filters/filters.py      (figures and results.json go to sim/filters/results/)
"""
import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
from bands import BANDS, RX_ONLY            # noqa: E402

OUT = pathlib.Path(__file__).resolve().with_name("results")
R0 = 50.0
L_CONTACT = 10e-9           # relay contact and its pads; assumption
ESL_1206, ESL_0805 = 1.2e-9, 1.0e-9         # capacitor plus via; assumption
C_WIND = 2e-12              # winding capacitance of a toroid; assumption
Q_TOROID = {"T37-6": 150.0, "T50-2": 120.0}  # assumption, as in sim/pa
# SMD inductors of the band-pass: Q (datasheet minimum) and minimum self-resonance [Hz] from the Würth datasheets
SMD_L = {"744762382A": (20, 36e6), "744762282A": (45, 350e6), "744762347A": (20, 45e6),
         "744762247A": (45, 480e6), "744762322A": (20, 160e6), "744762222A": (45, 600e6),
         "744762310A": (35, 310e6), "744762210A": (60, 1100e6)}


def series(z):
    return np.array([[np.ones_like(z), z], [np.zeros_like(z), np.ones_like(z)]])


def shunt(y):
    return np.array([[np.ones_like(y), np.zeros_like(y)], [y, np.ones_like(y)]])


def cascade(*ms):
    out = ms[0]
    for m in ms[1:]:
        out = np.einsum("ijf,jkf->ikf", out, m)
    return out


def s21(m):
    a, b, c, d = m[0, 0], m[0, 1], m[1, 0], m[1, 1]
    return 2 / (a + b / R0 + c * R0 + d)


def z_ind(w, L, q, c_wind):
    """Inductor with series loss (Q at every frequency) and winding capacitance in parallel."""
    z = 1j * w * L + w * L / q
    return 1 / (1 / z + 1j * w * c_wind)


def z_cap(w, C, esl):
    return 1 / (1j * w * C) + 1j * w * esl


def contact(w):
    return series(1j * w * L_CONTACT)


def lowpass(b, w):
    core = b.lpf_parts[0].split()[0]
    q = Q_TOROID[core]
    ms = [contact(w)]
    for i, v in enumerate(b.lpf):
        if i % 2 == 0:
            ms.append(shunt(1 / z_cap(w, v, ESL_1206)))
        else:
            ms.append(series(z_ind(w, v, q, C_WIND)))
    ms.append(contact(w))
    return cascade(*ms)


def bandpass(b, w):
    ls, cs, lp, cp = b.bpf
    (qs, srf_s), (qp, srf_p) = SMD_L[b.bpf_parts[0]], SMD_L[b.bpf_parts[1]]
    cw_s, cw_p = 1 / ((2 * np.pi * srf_s) ** 2 * ls), 1 / ((2 * np.pi * srf_p) ** 2 * lp)
    zs = z_ind(w, ls, qs, cw_s) + z_cap(w, cs, ESL_0805)
    yp = 1 / z_ind(w, lp, qp, cw_p) + 1 / z_cap(w, cp, ESL_0805)
    return cascade(contact(w), series(zs), shunt(yp), contact(w))


def db(x):
    return 20 * np.log10(np.maximum(np.abs(x), 1e-15))


def tx_att(b, f):
    w = 2 * np.pi * np.atleast_1d(np.asarray(f, float))
    return -db(s21(lowpass(b, w)))


def rx_att(b, f):
    w = 2 * np.pi * np.atleast_1d(np.asarray(f, float))
    return -db(s21(cascade(lowpass(b, w), contact(w), contact(w), bandpass(b, w))))


def main():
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
        "legend.labelcolor": INK, "lines.linewidth": 2.0})
    OUT.mkdir(exist_ok=True)
    f = np.logspace(np.log10(0.5e6), np.log10(200e6), 1200)
    res = {"assumptions": {"relay_contact_nH": L_CONTACT * 1e9, "esl_1206_nH": ESL_1206 * 1e9,
                           "esl_0805_nH": ESL_0805 * 1e9, "toroid_winding_pF": C_WIND * 1e12,
                           "toroid_q": Q_TOROID}, "bands": {}}
    for b in BANDS.values():
        fs = np.array([b.lo, (b.lo + b.hi) / 2, b.hi])
        r = {"edges_MHz": [b.lo / 1e6, b.hi / 1e6],
             "tx_loss_db": tx_att(b, fs).round(2).tolist(),
             "tx_harmonics_db": {f"{h}f": [round(float(tx_att(b, h * b.lo)[0]), 1),
                                           round(float(tx_att(b, h * b.hi)[0]), 1)] for h in (2, 3, 4, 5)},
             "rx_loss_db": rx_att(b, fs).round(2).tolist(),
             "rx_qsd_responses_db": {f"{h}f": [round(float(rx_att(b, h * b.lo)[0]), 1),
                                               round(float(rx_att(b, h * b.hi)[0]), 1)] for h in (3, 5)},
             "rx_below_db": {"f/2": round(float(rx_att(b, b.lo / 2)[0]), 1),
                             "1 MHz (MW)": round(float(rx_att(b, 1e6)[0]), 1)}}
        res["bands"][b.name] = r
    for name, (lo, hi, via) in RX_ONLY.items():
        res["bands"][via]["rx_loss_" + name + "_db"] = rx_att(BANDS[via], [lo, hi]).round(2).tolist()
    b10 = BANDS["10m"]
    res["bands"]["10m"]["rx_fm_broadcast_db"] = {f"{x:.1f} MHz": round(float(rx_att(b10, x * 1e6)[0]), 1)
                                                 for x in (87.5, 100.0, 108.0)}
    res["bands"]["10m"]["tx_air_band_db"] = {f"{x:.0f} MHz": round(float(tx_att(b10, x * 1e6)[0]), 1)
                                             for x in (112.0, 118.8)}
    (OUT / "results.json").write_text(json.dumps(res, indent=1, ensure_ascii=False))

    for fn, title, att, name in (
            (tx_att, "TX low-pass of each band (filter alone, 50 Ω)", "tx", "fig1_tx_lowpass.png"),
            (rx_att, "Receive path: low-pass + band-pass of each band", "rx", "fig2_rx_filters.png")):
        fig, ax = plt.subplots(figsize=(10, 4.2))
        for i, b in enumerate(BANDS.values()):
            ax.semilogx(f / 1e6, -fn(b, f), color=C[i], label=b.name.replace("m", " m"))
            ax.axvspan(b.lo / 1e6, b.hi / 1e6, color=C[i], alpha=0.18, lw=0)
            hs = (2, 3, 4, 5) if att == "tx" else (3, 5)
            for h in hs:
                ax.plot([h * b.lo / 1e6, h * b.hi / 1e6], [-fn(b, h * b.lo)[0]] * 2, color=C[i], lw=4,
                        solid_capstyle="butt", alpha=0.55)
        if att == "rx":
            ax.axvspan(26.965, 27.405, color=AXIS, alpha=0.35, lw=0)
            ax.axvspan(87.5, 108, color=AXIS, alpha=0.25, lw=0)
            ax.text(93, -12, "FM\nbroadcast", color=INK2, fontsize=8)
            ax.text(23.5, -12, "11 m", color=INK2, fontsize=8)
        ax.set(title=title, xlabel="Frequency [MHz]", ylabel="Transmission [dB]", ylim=(-140, 5), xlim=(0.5, 200))
        ax.set_xticks([0.5, 1, 2, 3.5, 7, 14, 28, 50, 100, 200])
        ax.set_xticklabels(["0.5", "1", "2", "3.5", "7", "14", "28", "50", "100", "200"])
        ax.legend(loc="lower left", ncol=4)
        note = ("Bars: harmonics 2f–5f of each band" if att == "tx" else
                "Bars: responses of the Tayloe detector at 3f and 5f")
        ax.text(0.99, 0.97, note, transform=ax.transAxes, ha="right", va="top", color=INK2, fontsize=8)
        fig.tight_layout()
        fig.savefig(OUT / name, bbox_inches="tight", facecolor="white")
        plt.close(fig)
    print(json.dumps(res["bands"], indent=1, ensure_ascii=False))
    return res


if __name__ == "__main__":
    main()
