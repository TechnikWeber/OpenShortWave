"""Coupler of board v0.3 at 25 W: the voltages at the ADC (FWD, REF) and the stress on its parts, in ngspice.

The Bruene coupler of the sheet RF out (hardware/tools/schgen/osw_25w/design.py): T901 (FT37-43, the line as the one-turn
primary, 10 turns) with R901/R902 24 ohm, the divider C905 10 pF / C906 180 pF, its DC return L901 (100 µH with 5 ohm
and 3 pF), the detectors D902/D903 (1N5711) with C907/C908 10 nF and R903/R905 10 kΩ, and R904/R906 with C909/C910 to
the ADC of the RP2350. Board v0.2 takes R904/R906 4.7 kΩ straight to the ADC and C906 180 pF; the proposal for v0.3
takes R904/R906 10 kΩ, divides with 10 kΩ to ground at the ADC and balances the bridge with C906 200 pF. A source of
50 ohm gives the forward power, the load sets the reflection.

ngspice runs as a shared library: the ngspice.dll of KiCad on Windows, libngspice on Linux (the package ngspice or
libngspice0), or the file NGSPICE_LIB names.

Run:  python3 sim/pa/coupler25.py          about a minute on 10 cores; writes results/coupler25.json and fig14
      python3 sim/pa/coupler25.py --plot   table and figure again from results/coupler25.json
"""
import ctypes as C
import ctypes.util
import json
import os
import pathlib
import sys
import time
from multiprocessing import Pool

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / "results"
FREQS = (3.5e6, 7.1e6, 14.175e6, 27.185e6, 29.7e6)  # the lower edge of 80 m, 40 m, 20 m, 11 m, the top of 10 m
POWERS = (0.1, 0.25, 0.5, 1, 5, 10, 25, 34, 50, 70)  # forward power into 50 ohm [W]; below 1 W the diodes' knee
TUNE_FREQS = (3.5e6, 29.7e6)  # the ends: 40 and 20 m lie between them (better directivity); 11 m has a dummy load
SWR = (1.2, 1.5, 2.0, 3.0)
ANG = np.arange(0, 360, 45)
TUNE_POWERS = (1, 5)                                 # the tuning runs at about 1 W
VARIANTS = {"v0.2": dict(r904="4.7k", rd=None, c906="180p"),             # as on board v0.2
            "v0.3, C906 180 pF": dict(r904="10k", rd="10k", c906="180p"),  # the new divider alone
            "v0.3": dict(r904="10k", rd="10k", c906="200p")}               # the proposal
AL_FT37_43 = 350e-9                                  # Fair-Rite FT37-43 (5943000201), per turn squared
TURNS = 10
ADC_MAX = 3.3


def find_ngspice():
    if os.environ.get("NGSPICE_LIB"):
        return os.environ["NGSPICE_LIB"]
    if os.name == "nt":
        for base in (os.environ.get("ProgramFiles", r"C:\Program Files"),):
            dll = pathlib.Path(base) / "KiCad" / "10.0" / "bin" / "ngspice.dll"
            if dll.exists():
                os.add_dll_directory(str(dll.parent))
                return str(dll)
    lib = ctypes.util.find_library("ngspice")
    if lib:
        return lib
    sys.exit("ngspice not found: install KiCad 10 (Windows) or libngspice (Linux), or set NGSPICE_LIB")


class Spice:
    """The shared ngspice library: load a netlist, run it, read vectors."""
    class _Vec(C.Structure):
        _fields_ = [("v_name", C.c_char_p), ("v_type", C.c_int), ("v_flags", C.c_short),
                    ("v_realdata", C.POINTER(C.c_double)), ("v_compdata", C.c_void_p), ("v_length", C.c_int)]

    def __init__(self):
        self.lib = C.CDLL(find_ngspice())
        text = C.CFUNCTYPE(C.c_int, C.c_char_p, C.c_int, C.c_void_p)
        stat = C.CFUNCTYPE(C.c_int, C.c_char_p, C.c_int, C.c_void_p)
        stop = C.CFUNCTYPE(C.c_int, C.c_int, C.c_bool, C.c_bool, C.c_int, C.c_void_p)
        self.log = []
        self._cb = (text(lambda s, i, u: self.log.append(s) or 0), stat(lambda s, i, u: 0),
                    stop(lambda a, b, c, i, u: 0))
        self.lib.ngSpice_Init(*self._cb, None, None, None, None)
        self.lib.ngGet_Vec_Info.restype = C.POINTER(self._Vec)
        self.lib.ngGet_Vec_Info.argtypes = [C.c_char_p]

    def run(self, lines):
        arr = (C.c_char_p * (len(lines) + 1))(*[x.encode() for x in lines], None)
        self.lib.ngSpice_Circ(arr)
        self.lib.ngSpice_Command(b"run")

    def vec(self, name):
        p = self.lib.ngGet_Vec_Info(name.encode())
        if not p:
            raise KeyError(name)
        return np.ctypeslib.as_array(p.contents.v_realdata, (p.contents.v_length,)).copy()

    def clear(self):
        self.lib.ngSpice_Command(b"destroy all")
        self.lib.ngSpice_Command(b"remcirc")


def load(f, gamma):
    """The load of reflection gamma as SPICE lines: a resistor with a series inductor or capacitor."""
    z = 50 * (1 + gamma) / (1 - gamma)
    lines = [f"Rl ant lx {z.real:.6g}"]
    if z.imag > 1e-6:
        lines.append(f"Ll lx 0 {z.imag / (2 * np.pi * f):.6g}")
    elif z.imag < -1e-6:
        lines.append(f"Cl lx 0 {-1 / (2 * np.pi * f * z.imag):.6g}")
    else:
        lines.append("Vl lx 0 0")
    return lines


def netlist(f, p, gamma, r904, rd, c906, t_end):
    vpk = np.sqrt(2 * p * 50)                       # the forward wave: the available power of a 50 ohm source
    T = 1 / f
    div = [] if rd is None else [f"Rd1 fwd 0 {rd}", f"Rd2 ref 0 {rd}"]
    return ["* coupler of board v0.3", f"Vs s 0 SIN(0 {2 * vpk} {f})", "Rs s lo 50",
            f"Lp lo ant {AL_FT37_43}", f"Lsec a b {AL_FT37_43 * TURNS ** 2}", "K1 Lp Lsec 0.99", *load(f, gamma),
            "R907 ant 0 100k", "C905 ant v 10p", f"C906 v 0 {c906}", "R901 a v 24", "R902 b v 24",
            "L901 v x 100u", "Rl901 x 0 5", "Cl901 v x 3p",
            "D902 a fd D5711", "D903 b rd D5711", "C907 fd 0 10n", "R903 fd 0 10k", f"R904 fd fwd {r904}",
            "C909 fwd 0 10n", "C908 rd 0 10n", "R905 rd 0 10k", f"R906 rd ref {r904}", "C910 ref 0 10n", *div,
            ".model D5711 D(Is=315n N=2.03 Rs=2.8 Ibv=10u Cjo=2p M=0.333 Vj=0.39 Bv=70 Tt=1p)",
            ".options reltol=1e-4", f".tran {T / 40} {t_end} {t_end - 20 * T} {T / 40}", ".end"]


_SPICE = None


def job(args):
    """One operating point: DC at the ADC, and the stress on the parts over the last 20 periods."""
    global _SPICE
    if _SPICE is None:
        _SPICE = Spice()
    variant, f, p, gamma = args
    v = VARIANTS[variant]
    _SPICE.run(netlist(f, p, gamma, v["r904"], v["rd"], v["c906"], 400e-6))
    g = {n: _SPICE.vec(n) for n in ("time", "fwd", "ref", "fd", "rd", "a", "b", "v", "ant")}
    i_line = _SPICE.vec("vs#branch")
    _SPICE.clear()
    t = g["time"]
    w = np.gradient(t)
    cavg = lambda x: np.sum(x * w) / np.sum(w)
    avg = lambda x: float(cavg(x))
    p901 = max(avg((g["a"] - g["v"]) ** 2), avg((g["b"] - g["v"]) ** 2)) / 24
    ph = np.exp(-2j * np.pi * f * t)                 # the fundamental at the two diodes: the directivity at RF
    directivity = 20 * np.log10(abs(cavg(g["a"] * ph)) / abs(cavg(g["b"] * ph)))
    return dict(variant=variant, f=f, p=p, gamma=[gamma.real, gamma.imag], fwd=avg(g["fwd"]), ref=avg(g["ref"]),
                fd=avg(g["fd"]), rd=avg(g["rd"]), p_r901=p901, i_line=float(np.sqrt(avg(i_line ** 2))),
                directivity=float(directivity),
                v_ant=float(np.max(np.abs(g["ant"]))),
                v_diode=float(max(np.max(g["fd"] - g["a"]), np.max(g["rd"] - g["b"]))))


def jobs():
    gam = lambda swrs: [(w - 1) / (w + 1) * np.exp(1j * np.deg2rad(a)) for w in swrs for a in ANG]
    out = [("v0.2", f, p, 0j) for f in (FREQS[0], FREQS[-1]) for p in POWERS]
    out += [("v0.3", f, p, 0j) for f in FREQS for p in POWERS]
    out += [("v0.3, C906 180 pF", f, 25, 0j) for f in FREQS]
    out += [("v0.3, C906 180 pF", f, 25, g) for f in FREQS for g in gam([1.5])]
    out += [("v0.3", f, 25, g) for f in FREQS for g in gam(SWR)]
    out += [("v0.3", f, p, g) for f in TUNE_FREQS for p in TUNE_POWERS for g in gam(SWR)]
    return sorted(out, key=lambda j: -j[1])          # the long runs (high frequencies) first


def summarise(res):
    is50 = lambda r: r["gamma"] == [0.0, 0.0]
    at_swr = lambda r, w: abs(float(np.hypot(*r["gamma"])) - (w - 1) / (w + 1)) < 1e-6
    rng = lambda x: [round(min(x), 3), round(max(x), 3)]
    s = {"freqs_MHz": [f / 1e6 for f in FREQS], "powers_W": list(POWERS), "swr": list(SWR), "fwd_50ohm": {},
         "bridge_25W": {}, "swr1.5_by_band_25W": {}, "ref_over_fwd": {}, "ref_mV": {}}
    for v in ("v0.2", "v0.3"):
        m = [r for r in res if r["variant"] == v and is50(r)]
        fs = sorted({r["f"] for r in m})
        fwd = np.array([[next(r["fwd"] for r in m if r["f"] == f and r["p"] == p) for p in POWERS] for f in fs])
        full = [float(np.interp(ADC_MAX, row, POWERS, right=np.nan)) for row in fwd]
        s["fwd_50ohm"][v] = {"freqs_MHz": [f / 1e6 for f in fs], "fwd_V": fwd.round(3).tolist(),
                             "p_at_3V3_W": [round(x, 1) for x in full]}
    for v in ("v0.3, C906 180 pF", "v0.3"):
        m = {r["f"]: r for r in res if r["variant"] == v and is50(r) and r["p"] == 25}
        s["bridge_25W"][v] = {"directivity_dB": [round(m[f]["directivity"], 1) for f in FREQS],
                              "ref_over_fwd_50ohm": [round(m[f]["ref"] / m[f]["fwd"], 3) for f in FREQS]}
        s["swr1.5_by_band_25W"][v] = [rng([r["ref"] / r["fwd"] for r in res if r["variant"] == v and r["p"] == 25
                                           and r["f"] == f and at_swr(r, 1.5)]) for f in FREQS]
    for p in (25, *TUNE_POWERS):
        sel = [r for r in res if r["variant"] == "v0.3" and r["p"] == p and not is50(r)]
        s["ref_over_fwd"][f"{p} W"] = {f"{w:g}": rng([r["ref"] / r["fwd"] for r in sel if at_swr(r, w)]) for w in SWR}
        s["ref_mV"][f"{p} W"] = {f"{w:g}": rng([r["ref"] * 1e3 for r in sel if at_swr(r, w)]) for w in SWR}
        s["ref_mV"][f"{p} W"]["1"] = rng([r["ref"] * 1e3 for r in res if r["variant"] == "v0.3" and r["p"] == p
                                          and is50(r)])
    at25 = [r for r in res if r["variant"] == "v0.3" and r["p"] == 25]
    s["stress_25W"] = {
        "p_r901_W": {"1": round(max(r["p_r901"] for r in at25 if is50(r)), 3),
                     **{f"{w:g}": round(max(r["p_r901"] for r in at25 if at_swr(r, w)), 3) for w in SWR}},
        "v_ant_peak_V": round(max(r["v_ant"] for r in at25), 1), "i_line_rms_A": round(max(r["i_line"] for r in at25), 2)}
    at70 = [r for r in res if r["p"] == max(POWERS)]
    s["diode_reverse_V"] = {f"{max(POWERS)} W": round(max(r["v_diode"] for r in at70), 1)}
    return s


def report(s):
    print("FWD at the ADC [V] into 50 ohm, forward power", s["powers_W"], "W")
    for v, x in s["fwd_50ohm"].items():
        for f, row, full in zip(x["freqs_MHz"], x["fwd_V"], x["p_at_3V3_W"]):
            print(f"  {v}  {f:7.3f} MHz  " + "  ".join(f"{y:5.2f}" for y in row) + f"   3.3 V at {full:5.1f} W")
    print("bridge at 25 W, per frequency", s["freqs_MHz"], "MHz:")
    for v, x in s["bridge_25W"].items():
        print(f"  {v:18s} directivity {x['directivity_dB']} dB, REF/FWD into 50 ohm {x['ref_over_fwd_50ohm']},"
              f" into SWR 1.5 {s['swr1.5_by_band_25W'][v]}")
    print("v0.3, REF/FWD and REF at the ADC [mV] over phase and frequency (least, most):")
    for p in s["ref_over_fwd"]:
        print(f"  {p:5s}", "  ".join(f"SWR {w}: {a:.2f}-{b:.2f}" for w, (a, b) in s["ref_over_fwd"][p].items()))
        print(f"  {'':5s}", "  ".join(f"SWR {w}: {a:.1f}-{b:.1f} mV" for w, (a, b) in s["ref_mV"][p].items()))
    print("v0.3 at 25 W forward:", s["stress_25W"], " diode reverse:", s["diode_reverse_V"])


def plot(s):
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
    fig, axs = plt.subplots(1, 3, figsize=(17, 4.9), gridspec_kw={"width_ratios": [1.15, 1, 1]})
    ax = axs[0]
    for v, ls, name in (("v0.2", (0, (6, 3)), "v0.2: 4.7 kΩ to the ADC"), ("v0.3", "-", "v0.3: 10 kΩ, 10 kΩ to ground")):
        x = s["fwd_50ohm"][v]
        for k, c in ((0, C2[0]), (len(x["freqs_MHz"]) - 1, C2[1])):
            ax.plot(s["powers_W"], x["fwd_V"][k], color=c, ls=ls, lw=2, marker="o", ms=5,
                    label=f"{name}, {x['freqs_MHz'][k]:g} MHz")
    ax.axhline(ADC_MAX, color=INK2, lw=1.2, ls=(0, (1, 2)))
    ax.text(36, ADC_MAX + 0.12, "ADC full scale 3.3 V", color=INK2, fontsize=9)
    ax.set(title="FWD at the ADC into 50 Ω", xlabel="forward power [W]", ylabel="V", ylim=(0, 8.5), xlim=(0, 72))
    ax.legend(loc="upper left")
    ax = axs[1]
    xs = np.arange(len(s["freqs_MHz"]))
    for (v, rows), c, dx, name in zip(s["swr1.5_by_band_25W"].items(), (C2[2], C2[3]), (-0.12, 0.12),
                                      ("C906 180 pF, as on v0.2", "C906 200 pF")):
        for k, (lo, hi) in enumerate(rows):
            ax.plot([xs[k] + dx] * 2, [lo, hi], color=c, lw=6, solid_capstyle="round", label=name if k == 0 else None)
    ax.axhline(0.2, color=INK2, lw=1.2, ls=(0, (6, 3)))
    ax.text(xs[-1] + 0.35, 0.203, "|Γ| = 0.2", color=INK2, fontsize=9, ha="right", va="bottom")
    ax.set_xticks(xs, [f"{b}\n{f:g} MHz" for b, f in zip(("80 m", "40 m", "20 m", "11 m", "10 m"), s["freqs_MHz"])])
    ax.set(title="REF/FWD into SWR 1.5 at 25 W, every phase", ylabel="REF / FWD", ylim=(0, 0.32),
           xlim=(-0.5, len(xs) - 0.5))
    ax.legend(loc="upper right")
    ax = axs[2]
    shade = {"1 W": "#b493ea", "5 W": "#8e5cd9", "25 W": "#55289e"}   # one hue, darker with more power
    for p in ("1 W", "5 W", "25 W"):
        rows, c = s["ref_mV"][p], shade[p]
        w = [1.0, *SWR]
        lo = [max(rows[f"{x:g}"][0], 0.05) for x in w]
        hi = [max(rows[f"{x:g}"][1], 0.05) for x in w]
        ax.fill_between(w, lo, hi, color=c, alpha=0.18, lw=0)
        ax.plot(w, lo, color=c, lw=2, marker="o", ms=5, label=f"{p} forward")
        ax.plot(w, hi, color=c, lw=2, marker="o", ms=5)
    ax.axhline(0.8, color=INK2, lw=1.2, ls=(0, (1, 2)))
    ax.text(3.0, 0.9, "one step of the 12-bit ADC: 0.8 mV", color=INK2, fontsize=9, va="bottom", ha="right")
    ax.set_yscale("log")
    ax.set_xticks([1.0, *SWR], ["1", *[f"{x:g}" for x in SWR]])
    ax.set(title="REF at the ADC (v0.3), least and most", xlabel="SWR of the load", ylabel="mV", ylim=(0.05, 3000),
           xlim=(0.95, 3.05))
    ax.legend(loc="upper left")
    fig.tight_layout()
    fig.savefig(OUT / "fig14_coupler25.png")
    plt.close(fig)


def main():
    if "--plot" in sys.argv:
        s = json.loads((OUT / "coupler25.json").read_text(encoding="utf-8"))
        report(s)
        return plot(s)
    t0 = time.time()
    js = jobs()
    with Pool(max(1, min(10, (os.cpu_count() or 4) - 2))) as pool:
        res = pool.map(job, js, chunksize=1)
    s = summarise(res)
    OUT.mkdir(exist_ok=True)
    (OUT / "coupler25.json").write_text(json.dumps(s, indent=1) + "\n", encoding="utf-8", newline="\n")
    report(s)
    plot(s)
    print(f"{len(js)} runs, {time.time() - t0:.0f} s")


if __name__ == "__main__":
    main()
