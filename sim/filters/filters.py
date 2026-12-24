"""Band filters of dev board v0.1 with their component values: TX low-pass and RX band-pass of every band.

TX: K901 -> relay -> 7th-order Chebyshev low-pass (0.1 dB) -> relay -> coupler, between 50 ohm.
RX: antenna -> low-pass (the same one) -> K901 -> relay -> band-pass (series LC, shunt LC) -> relay -> Tayloe
detector, which is taken as 50 ohm here.

Parasitics: every relay contact 10 nH; capacitors with their ESL plus a via (1.2 nH for 1206, 1.0 nH for 0805);
toroids with Q 150 (T37-6) or 120 (T50-2) and 2 pF winding capacitance; the SMD inductors of the band-pass with
their datasheet Q (WE-RFI 20, WE-KI 40) and the winding capacitance that their minimum self-resonance implies.
Values the datasheets do not give are assumptions and marked as such.

Coupling on the board: tx_bypass() puts a capacitance straight across the low-pass (relay contact to contact, copper
between LPF_IN and LPF_OUT), tx_coupled() a mutual inductance between its two outer toroids. Both give the harmonics
that reach the antenna, with the harmonics at the output of the class E network taken from sim/pa. k901_leak()
compares what the T/R relay lets through from the PA into the receiver with the measurement tap, cal_level() gives
the level the Tayloe detector sees during the self-calibration at 5 W, against the codec's full scale; and the same
for the tap proposed for board v0.3 at 25 W (TAP_V03), on 10 m from 26.965 MHz, as 11 m transmits there.
rx_coverage() gives the bank that receives each frequency between the bands best, and with it the firmware's bank
limits; rx_extra() the loss each bank adds there over the middle of its band, which the firmware's S-meter puts back.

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


# --------------------------------------------------------------------------- general-coverage reception
RX_RANGE = (2.5e6, 33.0e6)      # the receiver's range in the firmware (OSW_RX_MIN_HZ, OSW_RX_MAX_HZ in bands.h)


def rx_coverage(step=1e3):
    """Reception between the bands: each frequency of RX_RANGE through the bank whose low-pass and band-pass lose
    least there. Gives the frequencies where that bank changes (the firmware's bank limits, bands_rx_bank in
    firmware/osw/src/core/bands.c), the loss there and at the ends of the range, and how far the filters of the
    chosen bank put the detector's response at 3f below the wanted signal."""
    banks = list(BANDS.values())
    f = np.arange(RX_RANGE[0], RX_RANGE[1] + step / 2, step)
    att = np.array([rx_att(b, f) for b in banks])
    best = att.argmin(axis=0)

    def h3(k, x):       # the response at 3x below the signal at x, through bank k
        return round(float(rx_att(banks[k], 3 * x)[0] - rx_att(banks[k], x)[0]), 1)

    limits = []
    for i in np.flatnonzero(np.diff(best)):
        k, n, x = best[i], best[i + 1], f[i + 1]
        limits.append({"MHz": round(x / 1e6, 3), "below": banks[k].name, "above": banks[n].name,
                       "loss_db": round(float(att[n, i + 1]), 1),
                       "response_3f_below_db": [h3(k, f[i]), h3(n, x)]})
    loss = att[best, np.arange(len(f))]
    ends = {f"{x / 1e6:g} MHz": {"bank": banks[best[i]].name, "loss_db": round(float(loss[i]), 1),
                                 "response_3f_below_db": h3(best[i], x)} for i, x in ((0, f[0]), (-1, f[-1]))}
    return {"range_MHz": [RX_RANGE[0] / 1e6, RX_RANGE[1] / 1e6], "bank_limits": limits, "ends": ends,
            "max_loss_db": round(float(loss.max()), 1), "max_loss_MHz": round(float(f[loss.argmax()]) / 1e6, 3)}


def simplify(x, y, tol):
    """The indices of the points of (x, y) that a straight line between neighbours follows within tol everywhere:
    the ends, and recursively the point that lies farthest from the line between two kept ones."""
    keep, todo = {0, len(x) - 1}, [(0, len(x) - 1)]
    while todo:
        i, j = todo.pop()
        if j - i < 2:
            continue
        d = np.abs(y[i + 1:j] - (y[i] + (y[j] - y[i]) * (x[i + 1:j] - x[i]) / (x[j] - x[i])))
        m = int(d.argmax())
        if d[m] > tol:
            keep.add(i + 1 + m)
            todo += [(i, i + 1 + m), (i + 1 + m, j)]
    return sorted(keep)


def rx_extra(tol=0.1, step=1e3):
    """The S-meter between the bands: for each bank, over the frequencies the receiver takes it for (rx_coverage),
    how much more its low-pass and band-pass lose than at the middle of its band, where the S-meter is calibrated.
    Points between which a straight line stays within tol dB; the firmware interpolates them (bands_rx_extra_db in
    firmware/osw/src/core/bands.c, the table written by firmware/osw/tools/gen_rxloss.py)."""
    banks = list(BANDS.values())
    f = np.arange(RX_RANGE[0], RX_RANGE[1] + step / 2, step)
    att = np.array([rx_att(b, f) for b in banks])
    best = att.argmin(axis=0)
    out = {}
    for k, b in enumerate(banks):
        idx = np.flatnonzero(best == k)
        assert len(idx) and np.all(np.diff(idx) == 1), f"{b.name}: no single range of its own"
        ref = (b.lo + b.hi) / 2
        a0 = float(rx_att(b, ref)[0])
        y = att[k, idx] - a0
        keep = simplify(f[idx], y, tol)
        out[b.name] = {"ref_MHz": round(ref / 1e6, 4), "loss_ref_db": round(a0, 2),
                       "max_extra_db": round(float(y.max()), 2),
                       "points": [[round(float(f[idx[i]]) / 1e6, 4), round(float(y[i]), 2)] for i in keep]}
    return out


# --------------------------------------------------------------------------- coupling around the low-pass
H_NET = {2: -25.0, 3: -28.0}    # harmonics at the output of the class E network [dBc], conservative (sim/pa)
C_RELAY = 0.09e-12              # one G6K relay, contact to contact: Omron isolation curve, 66 dB at 10 MHz


def abcd_to_y(m):
    a, b, c, d = m[0, 0], m[0, 1], m[1, 0], m[1, 1]
    return np.array([[d / b, (b * c - a * d) / b], [-1 / b, a / b]])


def s21_y(y):
    y0 = 1 / R0
    dy = (y[0, 0] + y0) * (y[1, 1] + y0) - y[0, 1] * y[1, 0]
    return -2 * y[1, 0] * y0 / dy


def tx_bypass(b, f, cb):
    """Transmission [dB] of contact, low-pass and contact with the capacitance cb from LPF_IN straight to LPF_OUT."""
    w = 2 * np.pi * np.atleast_1d(np.asarray(f, float))
    yb = 1j * w * cb
    return db(s21_y(abcd_to_y(lowpass(b, w)) + np.array([[yb, -yb], [-yb, yb]])))


def tx_coupled(b, f, k):
    """Transmission [dB] of contact, low-pass and contact with M = k L between the two outer toroids (nodal
    analysis: LPF_IN, filter input, the two inner junctions, filter output, LPF_OUT)."""
    core = b.lpf_parts[0].split()[0]
    q = Q_TOROID[core]
    c1, l2, c3, l4 = b.lpf[:4]
    out = []
    for w in 2 * np.pi * np.atleast_1d(np.asarray(f, float)):
        y = np.zeros((6, 6), complex)

        def stamp(a, c, v):
            y[a, a] += v
            y[c, c] += v
            y[a, c] -= v
            y[c, a] -= v
        stamp(0, 1, 1 / (1j * w * L_CONTACT))
        stamp(4, 5, 1 / (1j * w * L_CONTACT))
        y[0, 0] += 1 / R0
        y[5, 5] += 1 / R0
        for node, c in ((1, c1), (2, c3), (3, c3), (4, c1)):
            y[node, node] += 1 / z_cap(w, c, ESL_1206)
        stamp(2, 3, 1 / z_ind(w, l4, q, C_WIND))
        zl = 1j * w * l2 + w * l2 / q
        yc = np.linalg.inv(np.array([[zl, 1j * w * k * l2], [1j * w * k * l2, zl]]))
        pairs = ((1, 2), (3, 4))
        for i, (a, c) in enumerate(pairs):
            for j, (d, e) in enumerate(pairs):
                y[a, d] += yc[i, j]
                y[c, e] += yc[i, j]
                y[a, e] -= yc[i, j]
                y[c, d] -= yc[i, j]
        for a, c in pairs:                          # winding capacitance of the outer toroids
            stamp(a, c, 1j * w * C_WIND)
        v = np.linalg.solve(y, np.eye(6)[0] / R0)
        out.append(db(2 * v[5]))
    return np.array(out)


TAP = (2200.0, 51.0, 1000.0, 2.7)   # R908 antenna to TAP1, R909 TAP1 to ground, R910, R911 (sheet RF out)
R_RX = 50.0                          # input of the receiver path, taken as 50 ohm
P_CAL = 5.0                          # transmit power during the self-calibration [W]
TAP_V03 = (4700.0, 120.0, 1000.0, 1.2)  # board v0.3 at 25 W, proposed: R908 4.7k in 2512, R909 120, R911 1.2
P_CAL_V03 = 25.0
LO_V03 = {"10m": 26.965e6}              # v0.3 transmits on 11 m (into a dummy load) through the 10 m filters
# Codec full scale referred to the detector input, one tone into 50 ohm: the PCM3060 ADC takes 0.6 x 5 V peak to
# peak (1.5 V peak); the detector gives 2 x 0.90 x 2 = 3.6 times the input amplitude as I or Q (open-circuit
# voltage of a 50 ohm source, 0 minus 180 degrees), the difference amplifier 100 times: 1.5 V / 360 = 4.17 mV.
QSD_FULL_SCALE_DBM = -37.6


def par(x, y):
    return x * y / (x + y)


def tap_gain(tap=TAP):
    """Antenna voltage to the receiver input through R908-R911."""
    r908, r909, r910, r911 = tap
    z2 = par(r911, R_RX)
    z1 = par(r909, r910 + z2)
    return z1 / (r908 + z1) * z2 / (r910 + z2)


def k901_leak(b, f, c=C_RELAY, tap=TAP):
    """K901 while transmitting: PA_OUT reaches the receiver through the relay (c from the transmitting to the
    receiving pole), next to the measurement tap, which carries the antenna voltage behind the low-pass. Returns how
    far the leak lies below the tap [dB] and how much it changes the level the receiver sees, with a 50 ohm antenna."""
    r908, r909, r910, r911 = tap
    k_tap = tap_gain(tap)
    z_rx = par(R_RX, par(r911, r910 + par(r909, r908 + R0 / 2)))   # at RX_RF; the antenna line is R0/2 from there
    w = 2 * np.pi * np.atleast_1d(np.asarray(f, float))
    m = lowpass(b, w)
    h = 1 / (m[0, 0] + m[0, 1] / R0)                               # antenna voltage over the PA_OUT voltage
    y = 1j * w * c
    r = y * z_rx / (1 + y * z_rx) / (h * k_tap)
    return -db(r), db(1 + r)


def cal_level(b, f, c=C_RELAY, tap=TAP, p=P_CAL):
    """Level at the Tayloe detector during the self-calibration at P_CAL [dBm]: the tap as a source into the real
    receive chain (K901 contact, band-pass with its relay contacts, detector as 50 ohm), with the K901 leak. Returns
    the level with and without the leak."""
    r908, r909, r910, r911 = tap
    w = 2 * np.pi * np.atleast_1d(np.asarray(f, float))
    v_ant = np.sqrt(2 * R0 * p)
    v1, z1 = v_ant * r909 / (r908 + R0 / 2 + r909), par(r909, r908 + R0 / 2)       # at TAP1
    v2, z2 = v1 * r911 / (z1 + r910 + r911), par(r911, r910 + z1)                 # at TAP_ATT
    m = cascade(contact(w), bandpass(b, w))
    a, bb, cc, d = m[0, 0], m[0, 1], m[1, 0], m[1, 1]
    y_in = (cc + d / R0) / (a + bb / R0)
    lp = lowpass(b, w)
    v_pa = v_ant * (lp[0, 0] + lp[0, 1] / R0)
    yc = 1j * w * c
    out = []
    for leak in (yc, 0 * yc):
        v = (v2 / z2 + leak * v_pa) / (1 / z2 + leak + y_in) / (a + bb / R0)
        out.append(10 * np.log10(np.abs(v) ** 2 / (2 * R0) / 1e-3))
    return out


def worst_harmonic(b, att, h, n=5):
    """Highest level of harmonic h at the antenna over the band [dBc]: network output plus the filter in att(f)."""
    return H_NET[h] + max(att(h * np.linspace(b.lo, b.hi, n)))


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
    cbs = (0.0, 0.1e-12, 0.2e-12, 4 * C_RELAY, 0.5e-12, 1e-12, 2e-12)
    ks = (-0.05, -0.03, -0.02, -0.01, -0.005, 0.0, 0.005, 0.01, 0.02, 0.03, 0.05)    # the sign: winding direction
    res["board_coupling"] = {
        "assumed_network_harmonics_dBc": {f"{h}f": v for h, v in H_NET.items()},
        "relay_contact_to_contact_pF": C_RELAY * 1e12,
        "bypass_pF": {f"{cb * 1e12:.2f}": {b.name: [round(worst_harmonic(b, lambda f: tx_bypass(b, f, cb), h), 1)
                                                    for h in (2, 3)] for b in BANDS.values()} for cb in cbs},
        "outer_toroids_k": {f"{k:.3f}": {b.name: [round(worst_harmonic(b, lambda f: tx_coupled(b, f, k), h), 1)
                                                  for h in (2, 3)] for b in BANDS.values()} for k in ks},
        "tap_below_antenna_dB": round(-float(db(tap_gain())), 1),
        "k901_below_tap_dB": {b.name: [round(float(x), 1) for x in k901_leak(b, (b.lo, b.hi))[0]]
                              for b in BANDS.values()},
        "k901_level_change_dB": {b.name: [round(float(x), 1) for x in k901_leak(b, (b.lo, b.hi))[1]]
                                 for b in BANDS.values()}}
    res["calibration_level"] = {
        "power_W": P_CAL, "qsd_full_scale_dBm": QSD_FULL_SCALE_DBM,
        "at_qsd_dBm": {b.name: [round(float(x), 1) for x in cal_level(b, (b.lo, b.hi))[0]] for b in BANDS.values()},
        "tap_alone_dBm": {b.name: [round(float(x), 1) for x in cal_level(b, (b.lo, b.hi))[1]]
                          for b in BANDS.values()},
        "headroom_dB": {b.name: [round(QSD_FULL_SCALE_DBM - float(x), 1) for x in cal_level(b, (b.lo, b.hi))[0]]
                        for b in BANDS.values()}}
    edges = {b.name: (LO_V03.get(b.name, b.lo), b.hi) for b in BANDS.values()}
    v_ant = np.sqrt(R0 * P_CAL_V03)                                    # rms into 50 ohm
    res["calibration_level_v03"] = {
        "tap_R908_R909_R910_R911": TAP_V03, "power_W": P_CAL_V03, "band_edges_MHz": {
            k: [x / 1e6 for x in v] for k, v in edges.items()},
        "tap_below_antenna_dB": round(-float(db(tap_gain(TAP_V03))), 1),
        "at_qsd_dBm": {k: [round(float(x), 1) for x in cal_level(BANDS[k], e, tap=TAP_V03, p=P_CAL_V03)[0]]
                       for k, e in edges.items()},
        "headroom_dB": {k: [round(QSD_FULL_SCALE_DBM - float(x), 1)
                            for x in cal_level(BANDS[k], e, tap=TAP_V03, p=P_CAL_V03)[0]] for k, e in edges.items()},
        "k901_below_tap_dB": {k: [round(float(x), 1) for x in k901_leak(BANDS[k], e, tap=TAP_V03)[0]]
                              for k, e in edges.items()},
        "r908_W": {f"SWR {swr:g}": round(float(((1 + (swr - 1) / (swr + 1)) * v_ant) ** 2 / (TAP_V03[0] + TAP_V03[1])),
                                         2) for swr in (1, 2, 3)},
        "r908_W_v02_tap": {f"SWR {swr:g}": round(float(((1 + (swr - 1) / (swr + 1)) * v_ant) ** 2 / (TAP[0] + TAP[1])),
                                                 2) for swr in (1, 2, 3)}}
    res["rx_coverage"] = rx_coverage()
    res["rx_extra_loss"] = rx_extra()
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
    fig, (ax1, ax2) = plt.subplots(1, 2, figsize=(10, 4.2), sharey=True)
    cb = np.linspace(0, 3e-12, 121)
    kk = np.linspace(-0.05, 0.05, 101)
    for i, b in enumerate(BANDS.values()):
        lbl = b.name.replace("m", " m")
        ax1.plot(cb * 1e12, [worst_harmonic(b, lambda f: tx_bypass(b, f, c), 2) for c in cb], color=C[i], label=lbl)
        ax2.plot(kk, [worst_harmonic(b, lambda f: tx_coupled(b, f, k), 2) for k in kk], color=C[i], label=lbl)
    for ax in (ax1, ax2):
        ax.axhline(-60, color=INK2, lw=1, ls="--")
        ax.axhline(-50, color=INK2, lw=1, ls=":")
    ax1.text(2.97, -59, "project goal −60 dBc", color=INK2, fontsize=8, ha="right", va="bottom")
    ax1.text(2.97, -49, "limit −50 dBc (5 W)", color=INK2, fontsize=8, ha="right", va="bottom")
    ax1.axvspan(0, 4 * C_RELAY * 1e12, color=AXIS, alpha=0.35, lw=0)
    ax1.text(4 * C_RELAY * 1e12 + 0.04, -103, "four relays,\ncontact to contact", color=INK2, fontsize=8)
    ax2.axvspan(-0.001, 0.001, color=AXIS, alpha=0.8, lw=0)
    ax2.text(0.003, -103, "standing, middle toroid between them:\n|k| < 0.001", color=INK2, fontsize=8)
    ax1.set(title="Capacitance across the low-pass", xlabel="LPF_IN to LPF_OUT [pF]",
            ylabel="2nd harmonic at the antenna [dBc]", xlim=(0, 3), ylim=(-105, -45))
    ax2.set(title="Coupling between the outer toroids", xlabel="coupling factor k (its sign: winding direction)",
            xlim=(-0.05, 0.05))
    ax1.legend(loc="upper left", ncol=2)
    fig.tight_layout()
    fig.savefig(OUT / "fig3_board_coupling.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)
    print(json.dumps(res["bands"], indent=1, ensure_ascii=False))
    print(json.dumps(res["board_coupling"], indent=1, ensure_ascii=False))
    print(json.dumps(res["rx_coverage"], indent=1, ensure_ascii=False))
    print("extra loss between the bands over the middle of the band [dB]:",
          {k: v["max_extra_db"] for k, v in res["rx_extra_loss"].items()})
    return res


if __name__ == "__main__":
    main()
