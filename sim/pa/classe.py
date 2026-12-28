"""Class E stage and envelope filter of the development board v0.1, simulated with its component values.

Class E, in the time domain, from the envelope supply to the antenna load:

    V_ENV -> L801 (RF choke) -> drain: 3 x BS170 || C805 || C11x1 -> C11x2 + L11x1 -> C11x3 | low-pass -> 50 ohm

The network of each band (sheet PA networks) and its 7th-order low-pass come from sim/bands.py; the relay
contacts are left out (10 nH each, part of the tuning). This script simulates the 20 m stage at the band centre;
bands_pa.py runs every band.

Each BS170 is a switch whose on-resistance follows the gate ramp, with the output capacitance
Coss(v) = C0 / sqrt(1 + v / phi) fitted to the datasheet value at 10 V, a body diode, and the gate drive
coupling into the drain through Crss(v). Inductors have a finite Q, the choke a parallel loss resistance.
Values the datasheets do not give are assumptions and marked as such.

Envelope filter, in the frequency domain: the synchronous buck as an ideal switch, L701, C704, L702, C705
with winding resistances, the current shunt R703, C804 and the RF choke, loaded by the DC resistance that the
class E stage presents to its supply.

Run:  python3 sim/pa/classe.py [--quick]     (figures and results.json go to sim/pa/results/)
"""
import dataclasses as dc
import json
import pathlib
import sys

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1]))
from bands import BANDS, C805, STRAY      # noqa: E402

B20 = BANDS["20m"]
F0 = (B20.lo + B20.hi) / 2                  # centre of the 20 m band
OUT = pathlib.Path(__file__).resolve().with_name("results")


@dc.dataclass
class Fet:
    """One BS170 with 5 V gate drive."""
    ron: float = 2.2          # on-resistance at VGS = 5 V [ohm]; assumption (datasheet: 1.2 typ at 10 V)
    coss10: float = 17e-12    # Coss at VDS = 10 V (datasheet, typical)
    crss10: float = 7e-12     # Crss at VDS = 10 V (datasheet, typical)
    phi: float = 2.0          # junction potential of the C(v) fit [V]; assumption
    rdiode: float = 1.0       # body diode on-resistance [ohm]; assumption
    vf: float = 0.6           # body diode forward voltage [V]
    vg: float = 5.0           # gate drive swing (74ACT244 at 5 V) [V]
    t_sw: float = 3e-9        # gate transition, 0-100 % [s]; assumption


@dc.dataclass
class Stage:
    f: float = F0
    n: int = 3                # BS170 in parallel
    fet: Fet = dc.field(default_factory=Fet)
    duty: float = 0.5
    l_rfc: float = 15e-6      # L801: FT50-61, 15 turns
    r_rfc: float = 0.03       # its winding resistance, 0.5 mm wire [ohm]
    rp_rfc: float = 30e3      # its core loss at 14 MHz as a parallel resistance [ohm]; assumption (Q ≈ 22)
    c_sh: float = C805 + STRAY + B20.c_shb    # C805, the strays and C1121 (20 m)
    c_s: float = B20.c_s      # C1122
    l_s: float = B20.l_s      # L1121: T68-6, 12 turns, pushed together to the tuned value
    c_p: float = B20.c_p      # C1123
    lpf: tuple = B20.lpf      # C1221 L1221 C1222 L1222 C1223 L1223 C1224
    q_l: float = 150.0        # Q of the iron powder inductors (T68-6, T37-6); assumption
    r_load: float = 50.0


def band_stage(b, f=None):
    """The stage with the network and the low-pass of band b, driven at f (default: the band centre)."""
    return Stage(f=f or (b.lo + b.hi) / 2, c_sh=C805 + STRAY + b.c_shb, c_s=b.c_s, l_s=b.l_s, c_p=b.c_p,
                 lpf=b.lpf, q_l=120.0 if b.lpf_parts[0].startswith("T50-2") else 150.0)


def _cv(c10, phi, v):
    """Junction-like capacitance through c10 at 10 V."""
    return c10 * np.sqrt((1 + 10.0 / phi) / (1 + np.maximum(v, -0.9 * phi) / phi))


def simulate(st, vdd, cycles=60, steps=1000, keep=8, z_load=None, stop=None):
    """Steady state for every supply voltage in vdd (array). z_load: optional complex load impedances at f,
    one per entry of vdd (default st.r_load); a reactance is modelled as a series L or C. stop: the drive stops
    for good this many periods before the end (limits5.py). Returns a dict of arrays over vdd and the waveforms of
    the last kept cycles."""
    vdd = np.atleast_1d(np.asarray(vdd, float))
    z = np.full(vdd.size, complex(st.r_load)) if z_load is None else np.broadcast_to(np.asarray(z_load, complex), vdd.shape)
    rl, xl = z.real.copy(), z.imag.copy()
    T = 1.0 / st.f
    dt = T / steps
    w = 2 * np.pi * st.f
    fe = st.fet
    tr = fe.t_sw
    c74, l8, c75, l9, c76, l10, c77 = st.lpf
    r_s, r8, r9, r10 = (w * l / st.q_l for l in (st.l_s, l8, l9, l10))
    g_on = st.n / fe.ron
    g_d = st.n / fe.rdiode
    t_stop = np.inf if stop is None else (cycles - stop) * T
    ind, cap = xl > 1e-9, xl < -1e-9
    l_ld = np.where(ind, xl / w, 1.0)
    c_ld = np.where(cap, -1.0 / (w * np.where(cap, xl, -1.0)), 1.0)

    def i_load(vout, yl):
        return np.where(ind, yl, np.where(cap, (vout - yl) / rl, vout / rl))

    def gate(t):
        """Gate drive 0..1 and its slope; 50 % points at 0 and duty*T."""
        if t >= t_stop:                         # the drive has stopped: down from where it stood
            g0, since = gate(t_stop - 1e-15)[0], t - t_stop
            return (g0 * (1 - since / tr), -g0 / tr) if since < tr else (0.0, 0.0)
        tm = np.mod(t + tr / 2, T)
        up = np.clip(tm / tr, 0, 1)
        dn = np.clip((tm - st.duty * T) / tr, 0, 1)
        g = up - dn
        s = ((tm < tr) * 1.0 - ((tm >= st.duty * T) & (tm < st.duty * T + tr)) * 1.0) / tr
        return g, s

    def deriv(t, y):
        g, s = gate(t)
        irf, vd, i_s, vcs, vo, i8, v2, i9, v3, i10, vout, yl = y
        il = i_load(vout, yl)
        i_sw = g_on * g * vd
        i_dio = np.where(vd < -fe.vf, (vd + fe.vf) * g_d, 0.0)
        cd = st.c_sh + st.n * _cv(fe.coss10, fe.phi, vd)
        i_inj = st.n * _cv(fe.crss10, fe.phi, vd) * fe.vg * s
        i_rp = (vd - vdd) / st.rp_rfc
        return np.array([
            (vdd - vd - st.r_rfc * irf) / st.l_rfc,
            (irf - i_sw - i_dio - i_s - i_rp + i_inj) / cd,
            (vd - vcs - vo - r_s * i_s) / st.l_s,
            i_s / st.c_s,
            (i_s - i8) / (st.c_p + c74),
            (vo - v2 - r8 * i8) / l8,
            (i8 - i9) / c75,
            (v2 - v3 - r9 * i9) / l9,
            (i9 - i10) / c76,
            (v3 - vout - r10 * i10) / l10,
            (i10 - il) / c77,
            np.where(ind, (vout - rl * yl) / l_ld, np.where(cap, il / c_ld, 0.0)),
        ])

    y = np.zeros((12, vdd.size))
    y[0] = vdd / 20.0                           # start the choke near its DC current
    nkeep = keep * steps
    rec = {k: np.zeros((nkeep, vdd.size)) for k in ("vd", "isw", "vout", "irf", "g")}
    total = cycles * steps
    for k in range(total):
        t = k * dt
        k1 = deriv(t, y)
        k2 = deriv(t + dt / 2, y + dt / 2 * k1)
        k3 = deriv(t + dt / 2, y + dt / 2 * k2)
        k4 = deriv(t + dt, y + dt * k3)
        y = y + dt / 6 * (k1 + 2 * k2 + 2 * k3 + k4)
        j = k + 1 - (total - nkeep)
        if j >= 0 and j < nkeep:
            g, _ = gate(t + dt)
            rec["vd"][j], rec["irf"][j], rec["g"][j] = y[1], y[0], g
            rec["vout"][j] = rl * i_load(y[10], y[11])       # voltage across the load resistance
            rec["isw"][j] = g_on * g * y[1] + np.where(y[1] < -fe.vf, (y[1] + fe.vf) * g_d, 0.0)
    t = (np.arange(nkeep) + total - nkeep + 1) * dt
    ph = np.exp(-1j * w * t)[:, None]
    v1 = 2 * np.mean(rec["vout"] * ph, axis=0)
    g1 = 2 * np.mean(rec["g"] * ph, axis=0)
    harm = {h: 2 * np.abs(np.mean(rec["vout"] * np.exp(-1j * h * w * t)[:, None], axis=0)) for h in (2, 3, 4, 5)}
    p_out = np.abs(v1) ** 2 / (2 * rl)
    i_dc = rec["irf"].mean(axis=0)
    p_dc = vdd * i_dc
    out = dict(vdd=vdd, p_out=p_out, p_dc=p_dc, i_dc=i_dc, amp=np.abs(v1),
               phase_deg=np.rad2deg(np.angle(v1 / g1)),
               eff=np.where(p_dc > 1e-6, p_out / np.maximum(p_dc, 1e-12), np.nan),
               vd_peak=rec["vd"].max(axis=0), vd_min=rec["vd"].min(axis=0),
               harm_dbc={h: 20 * np.log10(np.maximum(harm[h], 1e-12) / np.maximum(np.abs(v1), 1e-12))
                         for h in harm})
    # drain voltage when the switch turns on: zero-voltage switching shows as ~0 here
    t_on = np.mod(t + tr / 2, T) < dt
    out["vd_at_on"] = rec["vd"][t_on].mean(axis=0) if t_on.any() else np.full(vdd.size, np.nan)
    wave = dict(t=t - t[0], vd=rec["vd"], isw=rec["isw"], g=rec["g"])
    return out, wave


# ------------------------------------------------------------------ envelope filter

@dc.dataclass
class EnvFilter:
    """Board values after the retune for the simulated DC load of 20 ohm (winding resistances: datasheet maximum)."""
    l1: float = 120e-6; r1: float = 0.18      # L701: Würth 744771212
    c2: float = 330e-9                         # C704
    l3: float = 82e-6; r3: float = 0.135      # L702: Würth 744771182
    c4: float = 68e-9                          # C705
    r_sh: float = 0.1                          # R703, current shunt
    c69: float = 10e-9                         # C804 at the RF choke
    l_rfc: float = 15e-6; r_rfc: float = 0.03  # L801
    fsw: float = 384e3


# the first cut, designed for 24 ohm
FIRST_CUT = EnvFilter(l1=150e-6, r1=0.33, c2=270e-9, l3=100e-6, r3=0.22, c4=56e-9)


def env_response(ef, f, r_dc):
    """V(drain, averaged over the RF period) / V(switch node) for a PA that draws like a resistor r_dc."""
    s = 2j * np.pi * np.asarray(f, float)
    z = r_dc + ef.r_rfc + s * ef.l_rfc                    # choke + PA
    z = 1 / (1 / z + s * ef.c69) + ef.r_sh                # C804 at VENV, then the shunt
    zc4 = 1 / (s * ef.c4)
    z4 = 1 / (1 / z + 1 / zc4)                            # node VENV_F
    z3 = z4 + ef.r3 + s * ef.l3
    z2 = 1 / (1 / z3 + s * ef.c2)                         # node ENV1
    h = z2 / (z2 + ef.r1 + s * ef.l1)                     # V(ENV1) / V(switch)
    h = h * z4 / z3                                       # V(VENV_F)
    zl = 1 / (1 / (r_dc + ef.r_rfc + s * ef.l_rfc) + s * ef.c69)
    h = h * zl / (zl + ef.r_sh)                           # V(VENV)
    return h * r_dc / (r_dc + ef.r_rfc + s * ef.l_rfc)    # V across the PA (after the choke)


def butterworth(f, fc=40e3, order=4):
    s = 1j * np.asarray(f, float) / fc
    h = np.ones_like(s)
    for k in range(1, order // 2 + 1):
        q = -1.0 / (2 * np.cos(np.pi * (2 * k + order - 1) / (2 * order)))
        h = h / (s * s + s / q + 1)
    return h


def group_delay(f, h):
    ph = np.unwrap(np.angle(h))
    return -np.gradient(ph, 2 * np.pi * np.asarray(f, float))


# ------------------------------------------------------------------ study

def main(quick=False):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    sys.path.insert(0, str(pathlib.Path(__file__).resolve().parents[1] / "polar"))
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
    OUT.mkdir(exist_ok=True)
    steps, cycles = (600, 40) if quick else (1000, 120)
    st = Stage()
    vdd = np.linspace(0, 14, 15 if quick else 29)
    r, wave = simulate(st, vdd, cycles=cycles, steps=steps)
    i12 = int(np.argmin(np.abs(vdd - 12)))
    res = {"stage": dc.asdict(st), "vdd": vdd.tolist()}
    for k in ("p_out", "p_dc", "i_dc", "eff", "phase_deg", "vd_peak", "vd_min", "vd_at_on", "amp"):
        res[k] = np.round(r[k], 5).tolist()
    res["harm_dbc"] = {str(h): np.round(v, 2).tolist() for h, v in r["harm_dbc"].items()}
    amp_pep = r["amp"][i12]
    res["at_12V"] = {"p_out": float(r["p_out"][i12]), "eff": float(r["eff"][i12]),
                     "vd_peak": float(r["vd_peak"][i12]), "r_dc": float(12 / r["i_dc"][i12]),
                     "h2_dbc": float(r["harm_dbc"][2][i12]), "h3_dbc": float(r["harm_dbc"][3][i12])}
    res["feedthrough_db"] = float(20 * np.log10(r["amp"][0] / amp_pep))
    # AM-AM: amplitude against the ideal straight line through the point at 12 V
    lin = r["amp"][1:] / (vdd[1:] / 12 * amp_pep)
    res["amam_dev"] = np.round(lin, 4).tolist()
    ph = r["phase_deg"] - r["phase_deg"][i12]
    ph = (ph + 180) % 360 - 180
    res["ampm_deg"] = np.round(ph, 2).tolist()

    # tolerance check at 12 V: +-10 % on the shunt capacitance outside the transistors, +-5 % on L1121
    tol = {}
    for name, field, fac in (("Shunt C -10 %", "c_sh", 0.9), ("Shunt C +10 %", "c_sh", 1.1),
                             ("L1121 -5 %", "l_s", 0.95), ("L1121 +5 %", "l_s", 1.05)):
        s2 = dc.replace(st, **{field: getattr(st, field) * fac})
        rr, _ = simulate(s2, [12.0], cycles=cycles, steps=steps)
        tol[name] = {"p_out": float(rr["p_out"][0]), "eff": float(rr["eff"][0]), "vd_peak": float(rr["vd_peak"][0])}
    res["tolerance_12V"] = tol
    c12 = r["amp"][i12] * np.exp(1j * np.deg2rad(r["phase_deg"][i12]))
    cc = r["amp"] * np.exp(1j * np.deg2rad(r["phase_deg"])) / c12
    res["char"] = {"v": np.round(vdd / 12, 5).tolist(), "re": np.round(cc.real, 6).tolist(),
                   "im": np.round(cc.imag, 6).tolist()}
    # antenna mismatch: loads around the SWR 2 circle
    ang = np.arange(0, 360, 30)
    gam = np.exp(1j * np.deg2rad(ang)) / 3
    zl = st.r_load * (1 + gam) / (1 - gam)
    rr, _ = simulate(st, np.full(ang.size, 12.0), cycles=cycles, steps=steps, z_load=zl)
    res["mismatch_swr2_12V"] = {
        "angle_deg": ang.tolist(), "z_re": np.round(zl.real, 2).tolist(), "z_im": np.round(zl.imag, 2).tolist(),
        "p_out": np.round(rr["p_out"], 3).tolist(), "eff": np.round(rr["eff"], 4).tolist(),
        "vd_peak": np.round(rr["vd_peak"], 2).tolist()}

    # envelope filter
    f = np.logspace(2, 6, 600)
    r_dc = res["at_12V"]["r_dc"]
    hb = butterworth(f)
    gdb = group_delay(f, hb)
    band = f <= 20e3
    rdcs = {f"{v:.0f} V": float(v / i) for v, i in zip(vdd, r["i_dc"]) if v in (2, 4, 8, 12, 14)}
    res["envelope"] = {"r_dc": r_dc, "r_dc_by_vdd": rdcs, "gd0_ideal_us": float(gdb[0] * 1e6),
                       "gd_ripple_ideal_us": float((gdb[band].max() - gdb[band].min()) * 1e6)}
    curves = {}
    for name, ef in (("first_cut", FIRST_CUT), ("retuned", EnvFilter())):
        h = env_response(ef, f, r_dc)
        gd = group_delay(f, h)
        h0 = abs(h[0])
        # ripple sidebands at +-fsw: the switch node's fundamental at 50 % duty is (2/pi) V_in
        rip = 2 / np.pi * 12.0 * abs(env_response(ef, [ef.fsw], r_dc)[0])
        res["envelope"][name] = {
            "gain_dc": float(h0),
            "f_3db": float(f[np.argmax(np.abs(h) / h0 < 10 ** (-3 / 20))]),
            "gain_dev_to_20k_db": [float(20 * np.log10(np.abs(h[band]).min() / h0)),
                                   float(20 * np.log10(np.abs(h[band]).max() / h0))],
            "gd0_us": float(gd[0] * 1e6),
            "gd_ripple_to_20k_us": float((gd[band].max() - gd[band].min()) * 1e6),
            "atten_fsw_db": float(20 * np.log10(abs(env_response(ef, [ef.fsw], r_dc)[0]) / h0)),
            "spur_fsw_dbc": float(20 * np.log10(rip / 2 / 6.0)),
        }
        curves[name] = (h / h0, gd)
    (OUT / "results.json").write_text(json.dumps(res, indent=1))

    # ---------------- figures
    fig, axs = plt.subplots(1, 2, figsize=(10, 3.6))
    t_ns = wave["t"] * 1e9
    n2 = int(len(t_ns) * 2 / 8)
    for i, v in enumerate((12.0, 6.0)):
        j = int(np.argmin(np.abs(vdd - v)))
        axs[0].plot(t_ns[:n2], wave["vd"][:n2, j], color=C[i], label=f"V_ENV = {vdd[j]:.0f} V")
        axs[1].plot(t_ns[:n2], wave["isw"][:n2, j], color=C[i], label=f"V_ENV = {vdd[j]:.0f} V")
    axs[0].plot(t_ns[:n2], wave["g"][:n2, i12] * 5, color=AXIS, lw=1.2, label="Gate drive (5 V)")
    axs[0].set(title="Drain voltage", xlabel="Time [ns]", ylabel="V")
    axs[1].set(title="Current through the three transistors", xlabel="Time [ns]", ylabel="A")
    for ax in axs:
        ax.legend(loc="upper right")
    fig.tight_layout()
    fig.savefig(OUT / "fig1_drain.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)

    fig, axs = plt.subplots(1, 3, figsize=(13, 3.6))
    axs[0].plot(vdd, r["p_out"], color=C[0], marker="o", label="Output power")
    axs[0].plot(vdd, r["p_out"][i12] * (vdd / 12) ** 2, color=AXIS, lw=1.2, label="Ideal: ∝ V²")
    axs[0].set(title="Output power", xlabel="V_ENV [V]", ylabel="W")
    axs[0].legend(loc="upper left")
    m = vdd >= 1
    axs[1].plot(vdd[m], np.array(ph)[m], color=C[1], marker="o")
    axs[1].set(title="AM-PM, relative to 12 V", xlabel="V_ENV [V]", ylabel="Phase [°]")
    axs[2].plot(vdd[m], 100 * r["eff"][m], color=C[2], marker="o", label="Drain efficiency")
    axs[2].set(title="Efficiency", xlabel="V_ENV [V]", ylabel="%", ylim=(0, 100))
    fig.tight_layout()
    fig.savefig(OUT / "fig2_amam_ampm.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)

    fig, axs = plt.subplots(1, 2, figsize=(10, 3.6))
    fk = f / 1e3
    lab = {"first_cut": "First cut (24 Ω design)", "retuned": "Retuned for 20 Ω (board)"}
    for i, (name, (hh, gd)) in enumerate(curves.items()):
        axs[0].semilogx(fk, 20 * np.log10(np.abs(hh)), color=C[[1, 0][i]], label=lab[name])
        axs[1].semilogx(fk, gd * 1e6, color=C[[1, 0][i]], label=lab[name])
    axs[0].semilogx(fk, 20 * np.log10(np.abs(hb)), color=INK2, lw=1.2, ls="--", label="Ideal Butterworth 40 kHz")
    axs[0].set(title="Envelope filter: gain", xlabel="Frequency [kHz]", ylabel="dB", ylim=(-90, 5))
    axs[0].axvline(ef.fsw / 1e3, color=AXIS, lw=0.9)
    axs[0].text(ef.fsw / 1e3 * 0.95, -84, "PWM 384 kHz", ha="right", color=INK2, fontsize=8.5)
    axs[1].semilogx(fk, gdb * 1e6, color=INK2, lw=1.2, ls="--", label="Ideal Butterworth 40 kHz")
    axs[1].set(title="Envelope filter: group delay", xlabel="Frequency [kHz]", ylabel="µs", xlim=(0.1, 100))
    for ax in axs:
        ax.legend(loc="lower left")
    fig.tight_layout()
    fig.savefig(OUT / "fig3_envelope_filter.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)

    mm = res["mismatch_swr2_12V"]
    fig, axs = plt.subplots(1, 2, figsize=(10, 3.6))
    axs[0].plot(mm["angle_deg"], mm["vd_peak"], color=C[0], marker="o")
    axs[0].axhline(60, color=C[7], lw=1.2)
    axs[0].text(5, 58.2, "BS170 limit 60 V", color=INK2, fontsize=8.5, va="top")
    axs[0].axhline(res["at_12V"]["vd_peak"], color=AXIS, lw=1.2)
    axs[0].text(5, res["at_12V"]["vd_peak"] + 0.8, "50 Ω", color=INK2, fontsize=8.5)
    axs[0].set(title="Drain peak at V_ENV = 12 V, SWR 2", xlabel="Angle of the reflection coefficient [°]",
               ylabel="V", xticks=range(0, 361, 60), ylim=(30, 62))
    axs[1].plot(mm["angle_deg"], mm["p_out"], color=C[1], marker="o")
    axs[1].axhline(res["at_12V"]["p_out"], color=AXIS, lw=1.2)
    axs[1].set(title="Output power at V_ENV = 12 V, SWR 2", xlabel="Angle of the reflection coefficient [°]",
               ylabel="W", xticks=range(0, 361, 60), ylim=(0, 10))
    fig.tight_layout()
    fig.savefig(OUT / "fig4_mismatch.png", bbox_inches="tight", facecolor="white")
    plt.close(fig)
    return res


if __name__ == "__main__":
    out = main(quick="--quick" in sys.argv)
    print(json.dumps({k: out[k] for k in ("at_12V", "feedthrough_db", "tolerance_12V", "mismatch_swr2_12V",
                                          "envelope")}, indent=1))
    print("AM-PM [deg]:", out["ampm_deg"])
    print("P_out [W]:", out["p_out"])
