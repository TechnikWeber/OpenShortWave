"""Noise figure and image of the receive detector: band-pass, Tayloe switch, four capacitors, amplifiers.

The receiver is the same on the 5 W and the 25 W board. KL7NA wrote (issues 2 and 3) that the difference amplifiers
load the four capacitors unequally, 4.7 kohm at 0 and 90 degrees against 475 kohm at 180 and 270, that this can spoil
the image rejection, that lower resistors would give a better noise figure, and that an OPA1612 could replace the
LT6231. This script puts numbers to it, for these amplifiers of gain 100:

  470           the difference amplifier of the board: R403-R410 with 470 and 47 k (U403), since 27 December 2026
  4.7k          the same as first designed, 4.7 k and 470 k (v0.2)
  1k            the same with 1 k / 100 k
  4.7k buffer   4.7 k with a buffer before each inverting input, KL7NA's cure
  in-amp        an instrumentation amplifier, every capacitor at the input of an op-amp: RG 100, RF 1 k, 1 k / 4.7 k

Image: the exact steady state of the switched network. An LO period is four quarters with an overlap between them, each
a linear system of source, band-pass, relay contact, C403, switch, capacitors and loads. A carrier fm beside the LO
gives I and Q, and they the image. Noise: that of everything before the amplifier from the impedance between two
opposite capacitors (Nyquist), that of the amplifier from its resistors and data sheet; single sideband.

check() compares the voltage at the capacitors with the harmonic picture of a passive mixer (Andrews and Molnar 2010):
the capacitors' staircase drives currents through the source at 3, 5, 7 ... times the LO. full_scale() gives the
antenna level that reaches the codec's full scale, which the firmware's S-meter starts from (RX_DBM_FS in rx.h).
tap_level() feeds the same circuit from the measurement tap, as in the self-calibration: how far the own transmitter
stays below full scale, and how far below the antenna line it seems to lie to the receiver (tap_db in the
firmware's boards.c).

Left out: bandwidth and slewing of the op-amps, the charge the switch injects, the codec's noise.

Run:  python3 sim/qsd/qsd.py      (a few seconds; results.json goes to sim/qsd/results/)
"""
import json
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve()
sys.path[:0] = [str(HERE.parents[1]), str(HERE.parents[1] / "filters")]
from bands import BANDS                              # noqa: E402
from filters import C_RELAY, L_CONTACT, P_CAL, P_CAL_V03, SMD_L, TAP, TAP_V03, lowpass, par, tx_att    # noqa: E402

RS, RON = 50.0, 5.0                          # source; one switch of the SN74CBT3253C (typical)
C403, R411, CS = 100e-9, 10e3, 33e-9         # sheet Receiver: coupling, bias, sampling capacitors C406-C409
FM = 12e3                                    # the low IF of the firmware [Hz]
V_ADC = 1.5                                  # full scale of the PCM3060's ADC, peak [V]
KT4 = 4 * 1.380649e-23 * 290
AMPS = {"470": (470.0, 47e3), "4.7k": (4.7e3, 470e3), "1k": (1e3, 100e3), "4.7k buffer": (4.7e3, 470e3),
        "in-amp": (100.0, 1e3, 1e3, 4.7e3)}
BOARD = "470"                                # the amplifier of the board
TAPS = {"25 W": (TAP_V03, P_CAL_V03), "5 W": (TAP, P_CAL)}      # board: R908-R911, power during the self-calibration
# voltage noise [V/rtHz] and current noise of each input [A/rtHz], from the data sheets. LT6231: 1 pA with equal
# source resistances at both inputs, as here (2.4 pA with unequal ones)
OPAMPS = {"LT6231": (1.1e-9, 1.0e-12), "OPA1612": (1.1e-9, 1.7e-12)}
TOL_C, TOL_R, SKEW, LAP = 0.05, 0.01, 0.5e-9, 1e-9    # C0G 5 %, resistors 1 %; edges and overlap: assumptions
# external noise above kTB: c - d log10(f/MHz) [dB], medians of ITU-R P.372
NOISE = {"galactic": (52.0, 23.0), "quiet rural": (53.6, 28.6), "rural": (67.2, 27.7), "residential": (72.5, 27.7)}
BOARDS, SUB = 100, 16


def expm(a):
    n = max(0, int(np.ceil(np.log2(max(np.abs(a).sum(1).max(), 1e-30)))) + 4)
    a = a / 2.0 ** n
    r = t = np.eye(len(a), dtype=complex)
    for k in range(1, 12):
        t = t @ a / k
        r = r + t
    for _ in range(n):
        r = r @ r
    return r


def centre(band):
    return (band.lo + band.hi) / 2


def losses(band):
    """Series resistance of the band-pass's two inductors, from their Q at the centre of the band."""
    w = 2 * np.pi * centre(band)
    return [w * l / SMD_L[p][0] for l, p in zip((band.bpf[0], band.bpf[2]), band.bpf_parts)]


def resistors(kind, tol=lambda: 1.0):
    """The resistors of the I and of the Q amplifier, each with its own factor tol()."""
    a = AMPS[kind]
    one = (a[0], a[0], a[1], a[1]) if len(a) == 2 else (a[0], a[1], a[1], a[2], a[2], a[3], a[3])
    return [[x * tol() for x in one] for _ in "IQ"]


def amplifier(kind, r):
    """What the amplifiers draw from the capacitors (order 0, 90, 180, 270 degrees; siemens), and their gains."""
    g, w = np.zeros((4, 4)), np.zeros((2, 4))
    for ch, (inv, non) in enumerate(((0, 2), (1, 3))):
        if kind == "in-amp":
            rg, f1, f2, a, b, f, e = r[ch]
            k = e / (b + e) * (1 + f / a)
            w[ch, non], w[ch, inv] = k * (1 + f1 / rg) + f / a * f2 / rg, -k * f1 / rg - f / a * (1 + f2 / rg)
            continue
        a, b, f, e = r[ch]
        k = e / (b + e)                      # the inverting input follows the other one
        g[non, non] = 1 / (b + e)
        if "buffer" not in kind:
            g[inv, inv], g[inv, non] = 1 / a, -k / a
        w[ch, inv], w[ch, non] = -f / a, k * (1 + f / a)
    return g, w


def solve(band, fm, g, caps=None, edges=(0, 0, 0, 0), lap=LAP, inject=None, r_source=RS):
    """Mean of the four capacitor voltages at fm: for 1 V (EMF) of the source at LO + fm or, with inject, for a current
    [A] at fm into each capacitor."""
    (ls, cs, lp, cp), (rs, rp), T = band.bpf, losses(band), 1 / centre(band)
    caps = np.full(4, CS) if caps is None else caps
    seq = []                                 # (closed switches, duration): quarters and the overlaps between them
    for k in range(4):
        seq += [((k,), T / 4 + edges[(k + 1) % 4] - edges[k] - lap), ((k, (k + 1) % 4), lap)]
    n = 10                                   # i_ls, v_cs, v_cp, i_lp, v_c403, contact current, capacitors; the drive
    steps, m = [], np.eye(n + 1, dtype=complex)
    for on, dur in seq:
        a = np.zeros((n + 1, n + 1), complex)
        a[n, n] = 2j * np.pi * (fm if inject is not None else 1 / T + fm)
        vsw = np.zeros(n + 1)                # the common node of the switch
        vsw[5] = 1
        for c in on:
            vsw[6 + c] = 1 / RON
        vsw /= len(on) / RON + 1 / R411
        a[0, 0], a[0, 1], a[0, 2] = -(r_source + rs) / ls, -1 / ls, -1 / ls
        a[1, 0] = 1 / cs
        a[2, 0], a[2, 3], a[2, 5] = 1 / cp, -1 / cp, -1 / cp
        a[3, 2], a[3, 3] = 1 / lp, -rp / lp
        a[4, 5] = 1 / C403
        a[5, 2], a[5, 4] = 1 / L_CONTACT, -1 / L_CONTACT
        a[5] -= vsw / L_CONTACT
        for c in on:
            a[6 + c] += vsw / RON / caps[c]
            a[6 + c, 6 + c] -= 1 / RON / caps[c]
        a[6:10, 6:10] -= g / caps[:, None]
        if inject is None:
            a[0, n] = 1 / ls
        else:
            a[6:10, n] = np.asarray(inject) / caps
        s = expm(a * dur / SUB)
        steps.append((s, dur / SUB))
        m = np.linalg.matrix_power(s, SUB) @ m
    x = np.append(np.linalg.solve(np.exp(2j * np.pi * fm * T) * np.eye(n) - m[:n, :n], m[:n, n]), 1)
    mean, t = np.zeros(4, complex), 0.0
    for s, h in steps:
        for _ in range(SUB):
            y = s @ x
            mean += h / 2 * (x[6:10] * np.exp(-2j * np.pi * fm * t) + y[6:10] * np.exp(-2j * np.pi * fm * (t + h)))
            x, t = y, t + h
    return mean / T


def check(band):
    """Voltage of an unloaded capacitor per volt of EMF, without overlap: solve() and the harmonic picture; and the
    impedance the detector shows at the LO frequency."""
    (ls, cs, lp, cp), (rs, rp) = band.bpf, losses(band)

    def source(f):                           # EMF and impedance before the switch, the switch's resistance included
        w = 2j * np.pi * f
        z1, zp = RS + rs + w * ls + 1 / (w * cs), 1 / (w * cp + 1 / (rp + w * lp))
        return zp / (z1 + zp), z1 * zp / (z1 + zp) + w * L_CONTACT + 1 / (w * C403) + RON
    f0 = centre(band)
    e, z = source(f0)
    y = sum(1 / (n * n * source(n * f0)[1]) for k in range(1, 3000) for n in (4 * k + 1, 1 - 4 * k))
    return abs(solve(band, 1.0, np.zeros((4, 4)), lap=1e-13)[0]), abs(np.pi / np.sqrt(8) * e / (1 + z * y)), 1 / y


def image(band, fm, kind, r, **kw):
    """Image over the wanted signal as a complex number: a fixed correction of gain and phase subtracts a constant."""
    g, w = amplifier(kind, r)
    i, q = w @ solve(band, fm, g, **kw)
    a, b = i + 1j * q, i - 1j * q
    return np.conj(b / a) if abs(a) > abs(b) else np.conj(a / b)


def full_scale(band, kind):
    """Carrier at the antenna [dBm] that drives the codec to full scale, in the middle of the band."""
    g, w = amplifier(kind, resistors(kind))
    emf = V_ADC / abs((w @ solve(band, FM, g))[0])
    return float(10 * np.log10(emf ** 2 / (8 * RS) / 1e-3) + tx_att(band, centre(band))[0])


def tap_level(band, kind, tap, power):
    """The self-calibration on the measurement tap R908-R911 with power [W] at the antenna, in the middle of the band:
    how far the tap lies below the antenna line for the receiver, as an antenna signal of the same reading [dB], and how
    far it stays below the codec's full scale [dB]. With the leak of K901, as in sim/filters (k901_leak, cal_level)."""
    r908, r909, r910, r911 = tap
    w0 = 2 * np.pi * np.atleast_1d(centre(band))
    v_ant = np.sqrt(2 * RS * power)                                                # peak, at the antenna line
    v1, z1 = v_ant * r909 / (r908 + RS / 2 + r909), par(r909, r908 + RS / 2)       # at TAP1
    v2, z2 = v1 * r911 / (z1 + r910 + r911), par(r911, r910 + z1)                  # at RX_RF
    lp = lowpass(band, w0)
    leak = 1j * w0 * C_RELAY
    emf = (v2 / z2 + leak * v_ant * (lp[0, 0] + lp[0, 1] / RS)) / (1 / z2 + leak)
    g, w = amplifier(kind, resistors(kind))
    v = abs(emf[0]) * abs((w @ solve(band, FM, g, r_source=z2))[0])
    below_fs = float(-20 * np.log10(v / V_ADC))
    return 10 * np.log10(power * 1e3) - (full_scale(band, kind) - below_fs), below_fs


def noise_figure(band, kind, opamp, lap=LAP):
    """Noise figure at the antenna [dB]: detector, amplifier, band-pass and the loss of the low-pass before it."""
    en, cn = OPAMPS[opamp]
    g, w = amplifier(kind, resistors(kind))
    i, q = w @ solve(band, FM, g, lap=lap)
    signal = (abs(i) ** 2 + abs(q) ** 2) * KT4 * RS      # the source's noise in I (its two sidebands add there)
    v = solve(band, FM, np.zeros((4, 4)), lap=lap, inject=[-1, 0, 1, 0])
    zd = v[2] - v[0]                         # between two opposite capacitors
    z = zd / 2
    if kind == "in-amp":
        rg, rf, r3, r4 = AMPS[kind]
        a1, a2 = 1 + 2 * rf / rg, r4 / r3
        first = 2 * (en * a1) ** 2 + KT4 * (rg * (a1 - 1) ** 2 + 2 * rf) + 2 * cn ** 2 * (rf ** 2 + abs(z * a1) ** 2)
        amp = a2 ** 2 * first + KT4 * 2 * (r3 * a2 ** 2 + r4) + ((1 + a2) * en) ** 2 + 2 * (cn * r4) ** 2
        before = KT4 * zd.real * (a1 * a2) ** 2
    else:
        r1, r2 = AMPS[kind]
        gn = gi = abs(r2 / (r1 + z))         # gains from the two capacitors
        buffer = 0.0
        if "buffer" in kind:
            gi = r2 / r1
            buffer = gi ** 2 * (en ** 2 + abs(cn * z) ** 2)
        amp = KT4 * (r1 * (gn ** 2 + gi ** 2) + 2 * r2) + ((1 + gi) * en) ** 2 + 2 * (cn * r2) ** 2 + buffer
        before = KT4 * zd.real * gn * gi
    return float(10 * np.log10((before + amp) / signal) + tx_att(band, centre(band))[0])


def lost(nf, f_mhz, place):
    """Sensitivity [dB] the noise figure nf costs against the noise at the place, with a good antenna."""
    ext = sum(10 ** ((c - d * np.log10(f_mhz)) / 10) for c, d in (NOISE["galactic"], NOISE[place]))
    return float(10 * np.log10(1 + (10 ** (nf / 10) - 1) / ext))


def db(x):
    return 20 * np.log10(max(abs(x), 1e-12))


def main():
    out = {"board": BOARD, "check": {}, "noise_figure_db": {}, "overlap_db": {}, "full_scale_dbm": {}, "tap": {},
           "lost_db": {}, "image_db": {}}
    print("check: volts at a capacitor per volt of EMF, without overlap\n      solver  harmonics  detector shows")
    for name, band in BANDS.items():
        s, h, z = check(band)
        out["check"][name] = {"solver": round(s, 4), "harmonics": round(h, 4), "z_ohm": [round(z.real), round(z.imag)]}
        print(f"  {name}  {s:.3f}   {h:.3f}      {z.real:.0f} {z.imag:+.0f}j ohm")

    print("\nnoise figure at the antenna [dB]  " + "".join(f"{b:>7s}" for b in BANDS))
    for kind in AMPS:
        for o in OPAMPS:
            nf = {b: round(noise_figure(BANDS[b], kind, o), 1) for b in BANDS}
            out["noise_figure_db"].setdefault(kind, {})[o] = nf
            print(f"  {kind:12s} {o:8s}           " + "".join(f"{v:7.1f}" for v in nf.values()))
    print("\nthe same with an overlap of 0 / 1 / 2 ns, LT6231 [dB]")
    for kind in ("470", "4.7k"):
        row = {b: [round(noise_figure(BANDS[b], kind, "LT6231", x), 1) for x in (1e-13, 1e-9, 2e-9)] for b in BANDS}
        out["overlap_db"][kind] = row
        print(f"  {kind:12s}", "   ".join(f"{b} " + " / ".join(f"{x:.1f}" for x in v) for b, v in row.items()))
    print("\nantenna level at the codec's full scale [dBm]")
    for kind in ("470", "4.7k", "1k"):
        out["full_scale_dbm"][kind] = {b: round(full_scale(BANDS[b], kind), 1) for b in BANDS}
        print(f"  {kind:12s}", "   ".join(f"{b} {v:.1f}" for b, v in out["full_scale_dbm"][kind].items()))
    print("\nself-calibration through the tap: below the antenna line for the receiver / below full scale [dB]")
    for board, (tap, power) in TAPS.items():
        for kind in ("470", "4.7k"):
            row = {b: [round(x, 1) for x in tap_level(BANDS[b], kind, tap, power)] for b in BANDS}
            out["tap"].setdefault(board, {})[kind] = row
            print(f"  {board + ' board, ' + kind:20s}", "   ".join(f"{b} {a:.1f} / {f:.1f}" for b, (a, f) in row.items()))
    print("\nsensitivity lost to it [dB], LT6231  " + "".join(f"{p + ' ' + b:>18s}" for b in ("20m", "10m")
                                                              for p in ("quiet rural", "rural", "residential")))
    for kind in AMPS:
        row = {f"{p} {b}": round(lost(out["noise_figure_db"][kind]["LT6231"][b], centre(BANDS[b]) / 1e6, p), 1)
               for b in ("20m", "10m") for p in ("quiet rural", "rural", "residential")}
        out["lost_db"][kind] = row
        print(f"  {kind:12s}                       " + "".join(f"{v:18.1f}" for v in row.values()))

    rng = np.random.default_rng(1)
    parts = [(CS * (1 + rng.uniform(-TOL_C, TOL_C, 4)), rng.uniform(-SKEW, SKEW, 4), int(rng.integers(1 << 31)))
             for _ in range(BOARDS)]
    print(f"\nimage [dB]: ideal parts | {BOARDS} boards with tolerances, median / worst 5 %: as built |"
          " corrected at 12 kHz, seen at 9 and 15 kHz")
    for kind in AMPS:
        for name in ("20m", "10m"):
            band, raw, cor = BANDS[name], [], []
            for caps, edges, seed in parts:
                own = np.random.default_rng(seed)
                r = resistors(kind, lambda: 1 + own.uniform(-TOL_R, TOL_R))
                c0 = image(band, FM, kind, r, caps=caps, edges=edges)
                raw.append(db(c0))
                cor.append(max(db(image(band, f, kind, r, caps=caps, edges=edges) - c0) for f in (9e3, 15e3)))
            row = [round(db(image(band, FM, kind, resistors(kind))))]
            row += [round(float(np.percentile(x, p)), 1) for x in (raw, cor) for p in (50, 95)]
            out["image_db"].setdefault(kind, {})[name] = dict(
                zip(("ideal", "median", "worst5", "corrected_median", "corrected_worst5"), row))
            print(f"  {kind:12s} {name} {row[0]:6d} | {row[1]:6.1f} / {row[2]:6.1f} | {row[3]:6.1f} / {row[4]:6.1f}")
    res = HERE.with_name("results")
    res.mkdir(exist_ok=True)
    (res / "results.json").write_text(json.dumps(out, indent=1) + "\n", encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
