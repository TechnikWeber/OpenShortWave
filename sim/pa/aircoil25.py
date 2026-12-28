"""Air-core series inductors for 20 m and 11+10 m of board v0.3 instead of the T106 (option 35 of 21 December 2026).

    .venv/bin/python sim/pa/aircoil25.py             # --plot draws only the figure of the winding guide again

Single-layer coils of copper wire, lying on the board with their axis along the lane. For every wire, coil diameter
and number of turns the pitch that gives the inductance of the network (pa25.NET, as parts25.py lists it); the AC
resistance from the skin effect of the wire (D. W. Knight, Solenoid impedance and Q) times Medhurst's proximity
factor (R. G. Medhurst, H.F. resistance and self-capacitance of single-layer solenoids, 1947, the table as in
VK3CPU's calculator); the inductance from Nagaoka's coefficient (Wheeler 1982 as modified by Weaver, from Knight).
The loss at the current of a 25 W carrier (parts25.py) against the T106 of parts25.py (Q 150). For the best coil
of each band, filament loops give the coupling to the coil in the next lane and, by the image method, what the
ground plane under the coil takes: inductance, and a loss of R_s ∫|K|² dA from the surface current K = 2 H_t. Its
warming: the wire as a fin that makes its loss along its length, sheds H_AIR to the air and ends in two pads of
R_PAD each to the air (both assumptions). Last, a coil that stands in the two pads of the T106 without a change of the
board: wire of 1.0 mm, which their holes take, wound on a drill and spread to the distance of the pads (option for a
T106-17 that nobody has in stock, 28 December 2026). And for whoever winds such a coil without a meter: the stage with
the series inductor up to 15 % off its value (pa25.py), at the V_ENV of 5 W, the power of `cal sweep`, and of 25 W.
"""
import json
import multiprocessing as mp
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / "results"
MU0 = 4e-7 * np.pi
RHO = 1 / 58e6                  # copper
LEADS = 2 * 6e-3                # two leads of 6 mm down to the pads
WIRES = (1.0e-3, 1.25e-3, 1.5e-3, 2.0e-3)
TURNS = range(2, 13)
DIAS = np.arange(6e-3, 14.01e-3, 0.5e-3)     # diameter to the middle of the wire
MAX_OD, MAX_LEN = 15e-3, 26e-3  # outside diameter (the plate at 20.65 mm), length of the winding (a lane of 30 mm)
MIN_CA = 1.25                   # pitch over wire diameter: room to spread or squeeze the turns
LANE = 30e-3                    # from one coil to the coil in the next lane
LIFT = (1e-3, 5e-3)             # from the board to the bottom of the winding
BANDS = {"20m": (14.0e6, 14.35e6), "10m": (26.965e6, 29.7e6)}
PADS, PAD_WIRE = 7.62e-3, 1.0e-3    # the pads of the T106 footprint, the wire that their holes of 1.2 mm take
ENAMEL = 0.068e-3           # its enamel, both sides together
DRILLS = np.arange(6e-3, 20.1e-3, 0.5e-3)
OFF = (0.85, 0.90, 0.95, 1.0, 1.05, 1.10, 1.15)     # L1131 before it is trimmed, over its value
SWEEP = (28.0e6, 28.85e6, 29.7e6)                   # where `cal sweep` measures 10 m: its edges and the middle
K_CU = 400.0                # thermal conductivity of copper [W/m K]
H_AIR = 12.0                # convection and radiation of an enamelled wire in a coil [W/m² K], an assumption
R_PAD = 40.0                # from one pad through the board to the air [K/W], an assumption

# Medhurst's proximity factor: rows l/D, columns c/a (pitch over wire diameter)
CA = np.array([1.0, 1.111, 1.25, 1.429, 1.667, 2.0, 2.5, 3.333, 5.0, 10.0])
LD = np.array([0.0, 0.2, 0.4, 0.6, 0.8, 1.0, 2.0, 4.0, 6.0, 8.0, 10.0, 999.0])
PHI = np.array([
    [5.31, 3.73, 2.74, 2.12, 1.74, 1.44, 1.20, 1.16, 1.07, 1.02],
    [5.45, 3.84, 2.83, 2.20, 1.77, 1.48, 1.29, 1.19, 1.08, 1.02],
    [5.65, 3.99, 2.97, 2.28, 1.83, 1.54, 1.33, 1.21, 1.08, 1.03],
    [5.80, 4.11, 3.10, 2.38, 1.89, 1.60, 1.38, 1.22, 1.10, 1.03],
    [5.80, 4.17, 3.20, 2.44, 1.92, 1.64, 1.42, 1.23, 1.10, 1.03],
    [5.55, 4.10, 3.17, 2.47, 1.94, 1.67, 1.45, 1.24, 1.10, 1.03],
    [4.10, 3.36, 2.74, 2.32, 1.98, 1.74, 1.50, 1.28, 1.13, 1.04],
    [3.54, 3.05, 2.60, 2.27, 2.01, 1.78, 1.54, 1.32, 1.15, 1.04],
    [3.31, 2.92, 2.60, 2.29, 2.03, 1.80, 1.56, 1.34, 1.16, 1.04],
    [3.20, 2.90, 2.62, 2.34, 2.08, 1.81, 1.57, 1.34, 1.165, 1.04],
    [3.23, 2.93, 2.65, 2.37, 2.10, 1.83, 1.58, 1.35, 1.17, 1.04],
    [3.41, 3.11, 2.815, 2.51, 2.22, 1.93, 1.65, 1.395, 1.19, 1.05]])


def medhurst(ca, ld):
    return float(np.interp(ld, LD, [np.interp(ca, CA, row) for row in PHI]))


def nagaoka(x):
    """Nagaoka's coefficient of a current sheet, x = diameter / length."""
    zk = 2 / (np.pi * x)
    k0, k2 = 1 / (np.log(8 / np.pi) - 0.5), 24 / (3 * np.pi ** 2 - 16)
    p = k0 + 3.437 / x + k2 / x ** 2 - 0.47 / (0.755 + x) ** 1.44
    return zk * (np.log(1 + 1 / zk) + 1 / p)


def inductance(n, dia, pitch):
    length = n * pitch
    return MU0 * n ** 2 * np.pi * (dia / 2) ** 2 * nagaoka(dia / length) / length


def resistance(f, n, dia, pitch, wire):
    delta = np.sqrt(RHO / (np.pi * f * MU0))
    skin = wire ** 2 / (4 * (wire * delta - delta ** 2))
    area = np.pi * wire ** 2 / 4
    coil = n * np.hypot(np.pi * dia, pitch)
    return RHO * skin / area * (coil * medhurst(pitch / wire, n * pitch / dia) + LEADS)


def pitch_for(l_target, n, dia, wire):
    """The pitch that gives the inductance, or None if it lies outside MIN_CA to 6 wire diameters."""
    lo, hi = MIN_CA * wire, 6 * wire
    if not inductance(n, dia, hi) <= l_target <= inductance(n, dia, lo):
        return None
    for _ in range(60):
        mid = (lo + hi) / 2
        lo, hi = (mid, hi) if inductance(n, dia, mid) > l_target else (lo, mid)
    return (lo + hi) / 2


def designs(band, l_target, current):
    f_hi = BANDS[band][1]
    out = []
    for wire in WIRES:
        for n in TURNS:
            for dia in DIAS:
                pitch = pitch_for(l_target, n, dia, wire)
                if pitch is None or dia + wire > MAX_OD or n * pitch + wire > MAX_LEN:
                    continue
                r = resistance(f_hi, n, dia, pitch, wire)
                out.append(dict(wire_mm=wire * 1e3, turns=n, dia_mm=round(dia * 1e3, 2), pitch_mm=pitch * 1e3,
                                length_mm=(n * pitch + wire) * 1e3, ca=pitch / wire, r_mohm=r * 1e3,
                                q=2 * np.pi * f_hi * l_target / r, loss_W=current ** 2 * r))
    return sorted(out, key=lambda d: d["loss_W"])


def loops(n, dia, pitch, x0=0.0, y0=0.0, z0=0.0, seg=72):
    """Segments (midpoints, vectors) of n circular turns of a coil whose axis lies along x."""
    phi = np.linspace(0, 2 * np.pi, seg + 1)
    pts, dls = [], []
    for k in range(n):
        x = x0 + (k - (n - 1) / 2) * pitch
        p = np.stack([np.full(seg + 1, x), y0 + dia / 2 * np.cos(phi), z0 + dia / 2 * np.sin(phi)], axis=1)
        pts.append((p[1:] + p[:-1]) / 2)
        dls.append(p[1:] - p[:-1])
    return np.concatenate(pts), np.concatenate(dls)


def mutual(a, b):
    (pa, da), (pb, db) = a, b
    r = np.linalg.norm(pa[:, None] - pb[None], axis=2)
    return MU0 / (4 * np.pi) * np.sum((da @ db.T) / r)


def plane_loss(coil, f, half=0.08, step=0.5e-3):
    """Loss in a perfect-mirror ground plane at z = 0 per A² of coil current: R_s ∫ |2 H_t|² dA."""
    pts, dls = coil
    g = np.arange(-half, half + step / 2, step)
    x, y = np.meshgrid(g, g, indexing="ij")
    obs = np.stack([x.ravel(), y.ravel(), np.zeros(x.size)], axis=1)
    h = np.zeros_like(obs)
    for i in range(0, len(obs), 4000):
        r = obs[i:i + 4000, None] - pts[None]
        h[i:i + 4000] = np.sum(np.cross(dls[None], r) / np.linalg.norm(r, axis=2)[:, :, None] ** 3, axis=1) / (4 * np.pi)
    rs = np.sqrt(np.pi * f * MU0 * RHO)
    return rs * np.sum(4 * (h[:, 0] ** 2 + h[:, 1] ** 2)) * step ** 2


def rise(best, loss):
    """Warming of the wire above the air in the middle and at the pads: a fin with uniform heating q, both ends
    on a pad of R_PAD."""
    d = best["wire_mm"] * 1e-3
    n, dia, pitch = best["turns"], best["dia_mm"] * 1e-3, best["pitch_mm"] * 1e-3
    length = n * np.hypot(np.pi * dia, pitch) + LEADS
    per, area = np.pi * d, np.pi * d ** 2 / 4
    m = np.sqrt(H_AIR * per / (K_CU * area))
    far = loss / length / (H_AIR * per)                  # what a long wire would reach
    g_end = K_CU * area * m * np.tanh(m * length / 2)    # heat into one end per kelvin below `far`
    end = far * g_end * R_PAD / (1 + g_end * R_PAD)
    return dict(rise_mid_K=float(far - (far - end) / np.cosh(m * length / 2)), rise_pad_K=float(end))


def field_checks(best, l_target, f):
    n, dia, pitch, wire = best["turns"], best["dia_mm"] * 1e-3, best["pitch_mm"] * 1e-3, best["wire_mm"] * 1e-3
    coil = loops(n, dia, pitch)
    k_lane = mutual(coil, loops(n, dia, pitch, y0=LANE)) / l_target
    out = dict(k_next_lane=k_lane)
    for lift in LIFT:
        zc = lift + wire / 2 + dia / 2
        real = loops(n, dia, pitch, z0=zc)
        # the image in a perfect conductor at z = 0 reverses the tangential current and keeps the normal one: for
        # turns standing on the board that is the same coil moved down to -zc, with the same sense
        m = mutual(real, loops(n, dia, pitch, z0=-zc))
        out[f"lift_{lift * 1e3:g}mm"] = dict(dl_pct=100 * m / l_target,
                                             r_plane_mohm=1e3 * plane_loss(real, f))
    return out


def on_pads(n, dia, lift=2e-3, seg=60, step=12):
    """Inductance [H] of n turns across `dia` whose ends stand in the two pads of the T106, in the hand and on the board:
    Neumann's integral over the wire with its leads, the ground plane by its mirror image."""
    t = np.linspace(0, 2 * np.pi * n, n * seg + 1)
    coil = np.stack([PADS * (t / t[-1] - 0.5), -dia / 2 * np.sin(t), lift + dia / 2 * (1 - np.cos(t))], axis=1)
    down = np.linspace(0, 1, step + 1)[:, None]
    ends = [coil[0] * [1, 1, 0], coil[-1] * [1, 1, 0]]
    p = np.concatenate([(ends[0] + down * (coil[0] - ends[0]))[:-1], coil, (coil[-1] + down * (ends[1] - coil[-1]))[1:]])
    mid, dl = (p[1:] + p[:-1]) / 2, np.diff(p, axis=0)
    r = lambda q: np.sqrt(((mid[:, None] - q[None]) ** 2).sum(2) + (PAD_WIRE / 2) ** 2)   # noqa: E731
    hand = np.sum((dl @ dl.T) / r(mid))
    image = np.sum((dl @ (dl * [-1, -1, 1]).T) / r(mid * [1, 1, -1]))
    return MU0 / (4 * np.pi) * hand, MU0 / (4 * np.pi) * (hand + image)


def off_value(f, band="10m"):
    """The stage of 10 m with L1131 off by OFF, at the V_ENV that gives 5 W and 25 W at f with the right one."""
    import pa25
    st, ls = pa25.steps(pa25.BEST), pa25.NET[pa25.BEST][band][2] * 1e-9
    p11 = pa25.solve(pa25.BEST, band, [dict(f=f, v=pa25.V_MAX)], **st)["p_out"][0]
    v25 = min(pa25.v_ceiling(band, f), pa25.V_MAX * np.sqrt(pa25.P_PEP / p11))
    out = dict(f_MHz=f / 1e6)
    for p in (pa25.P_LOW, pa25.P_PEP):
        r = pa25.solve(pa25.BEST, band, [dict(f=f, v=v25 * np.sqrt(p / pa25.P_PEP), ls=ls * k) for k in OFF], **st)
        assert r["err"].max() < 1e-3
        out[f"{p:g}W"] = dict(db=(10 * np.log10(r["p_out"] / r["p_out"][OFF.index(1.0)])).round(2).tolist(),
                              eff_pct=(100 * r["eff"]).round(1).tolist(), p_fet_W=r["p_fet"].round(2).tolist(),
                              v_drain_peak=r["vds_peak"].round(1).tolist())
    return out


def off_values():
    """off_value() at both edges and in the middle of the band, and a table of it."""
    with mp.Pool(3) as pool:
        rows = pool.map(off_value, SWEEP, chunksize=1)
    print("L1131 off its value: dB against the right one at the lower edge / in the middle / at the upper edge, the\n"
          "efficiency there, the most the transistor loses, the highest drain peak")
    for p in ("5W", "25W"):
        for k, x in enumerate(OFF):
            at = lambda key: [r[p][key][k] for r in rows]       # noqa: E731
            print(f"  {p:>3s} {100 * x - 100:+4.0f} %: " + " / ".join(f"{v:+.1f}" for v in at("db")) + " dB, "
                  + " / ".join(f"{v:.0f}" for v in at("eff_pct"))
                  + f" %, {max(at('p_fet_W')):.1f} W, {max(at('v_drain_peak')):.0f} V")
    return dict(off=list(OFF), at=rows)


def plot():
    """The air coil in the pads of the T106-17 of L1131, to scale: from the side and along its axis, sizes in mm."""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    ink, ink2, copper, dark, board, gold = "#191919", "#666666", "#f47230", "#a8481a", "#dfe9e2", "#d9b64a"
    n, lift, w, pad = 3, 2.0, PAD_WIRE * 1e3, PADS * 1e3
    dia = 11.0 + w + ENAMEL * 1e3
    t = np.linspace(0, 2 * np.pi * n, 900)
    x, y, z = pad * (t / t[-1] - 0.5), -dia / 2 * np.sin(t), lift + dia / 2 * (1 - np.cos(t))
    fig, axs = plt.subplots(1, 2, figsize=(9, 4.4), width_ratios=(1.25, 1))
    pt = 72 * axs[0].get_position().width * 9 / 26.0        # points per mm: 26 mm across the left picture
    for ax, half in zip(axs, (13.0, 10.4)):
        ax.set(xlim=(-half, half), ylim=(-4.6, 19.0), aspect="equal")
        ax.axis("off")
        ax.fill_between((-half, half), -1.6, 0, color=board, lw=0)
        ax.axhline(0, color="#8fae99", lw=1)
    line = lambda ax, a, b, c, o: ax.plot(a, b, color=c, lw=w * pt, solid_capstyle="round", zorder=o)   # noqa: E731
    ax = axs[0]
    for back in (True, False):                               # the half behind first, darker
        part = np.where((y > 1e-6) == back, 1.0, np.nan)
        line(ax, x * part, z, dark if back else copper, 2 if back else 3)
    for s in (-1, 1):
        ax.fill_between((s * pad / 2 - 1, s * pad / 2 + 1), -0.12, 0.12, color=gold, lw=0, zorder=2)
        line(ax, (s * pad / 2, s * pad / 2), (lift, -2.2), copper, 3)
    arrow = dict(arrowstyle="<->", color=ink2, lw=1, shrinkA=0, shrinkB=0)
    def size(ax, a, b, text, at, **k):                       # noqa: E306
        ax.annotate("", a, b, arrowprops=arrow)
        ax.text(*at, text, color=ink, fontsize=9.5, **{**dict(ha="center", va="center"), **k})
    size(ax, (-pad / 2, -3.2), (pad / 2, -3.2), "7.6: the two holes", (0, -4.1))
    k = np.argmin(abs(t - np.pi)), np.argmin(abs(t - 3 * np.pi))
    size(ax, (x[k[0]], z[k[0]] + 1.4), (x[k[1]], z[k[1]] + 1.4), "2.5 from turn to turn", (x[k[0]] + 1.3, z[k[0]] + 2.4))
    size(ax, (9.2, lift - w / 2), (9.2, lift + dia + w / 2), "13", (10.3, lift + dia / 2))
    size(ax, (-8.4, 0), (-8.4, lift - w / 2), "about 1.5", (-9.0, 0.75), ha="right")
    ax.set_title("From the side", loc="left", fontsize=11, fontweight="bold", color=ink)
    ax = axs[1]
    a = np.linspace(0, 2 * np.pi, 200)
    line(ax, dia / 2 * np.sin(a), lift + dia / 2 * (1 - np.cos(a)), copper, 3)
    line(ax, (0, 0), (lift, -2.2), copper, 3)
    ax.fill_between((-1, 1), -0.12, 0.12, color=gold, lw=0, zorder=2)
    ax.add_patch(plt.Circle((0, lift + dia / 2), 5.5, fc="#eeeeee", ec=ink2, lw=1, ls=(0, (4, 3))))
    size(ax, (-5.5, lift + dia / 2), (5.5, lift + dia / 2), "drill of 11", (0, lift + dia / 2 + 1.0))
    ax.set_title("Along its axis", loc="left", fontsize=11, fontweight="bold", color=ink)
    fig.tight_layout()
    fig.savefig(OUT / "fig17_aircoil.png", dpi=130)
    plt.close(fig)
    print("wrote", OUT / "fig17_aircoil.png")


def main():
    if "--plot" in sys.argv:
        return plot()
    parts = json.loads((OUT / "parts25.json").read_text(encoding="utf-8"))
    res = {}
    for band in BANDS:
        sl = parts[band]["parts"]["series L"]
        l_target = float(sl["value"].split()[0]) * 1e-9
        i25, i3 = sl["i_rms_A"], sl["i_rms_swr3_A"]
        ds = designs(band, l_target, i25)
        best = ds[0]
        f_hi = BANDS[band][1]
        best.update(loss_swr3_W=i3 ** 2 * best["r_mohm"] * 1e-3,
                    l_check_nH=inductance(best["turns"], best["dia_mm"] * 1e-3, best["pitch_mm"] * 1e-3) * 1e9)
        for d in ds:
            d.update(rise(d, d["loss_W"]))
        fc = field_checks(best, l_target, f_hi)
        for v in fc.values():
            if isinstance(v, dict):
                v["loss_plane_W"] = i25 ** 2 * v["r_plane_mohm"] * 1e-3
        by_wire = {f"{w * 1e3:g}": next((d for d in ds if d["wire_mm"] == w * 1e3), None) for w in WIRES}
        pads = []
        for n in (2, 3, 4, 5):
            got = [(abs(on_pads(n, d + PAD_WIRE + ENAMEL)[1] - l_target), d) for d in DRILLS]
            d = min(got)[1]
            hand, board = on_pads(n, d + PAD_WIRE + ENAMEL)
            r = resistance(f_hi, n, d + PAD_WIRE + ENAMEL, PADS / n, PAD_WIRE)
            pads.append(dict(turns=n, drill_mm=d * 1e3, hand_nH=hand * 1e9, board_nH=board * 1e9,
                             q=2 * np.pi * f_hi * l_target / r, loss_W=i25 ** 2 * r))
        res[band] = dict(l_nH=l_target * 1e9, f_hi_MHz=f_hi / 1e6, i_rms_A=i25, i_rms_swr3_A=i3,
                         t106_loss_W=sl["loss_W"], t106_q=150, best=best, fields=fc, best_by_wire=by_wire,
                         on_the_pads=pads)
        print(f"{band}: {l_target * 1e9:.1f} nH at {f_hi / 1e6:.2f} MHz, {i25:.2f} A (SWR 3: {i3:.2f} A)")
        for w, d in by_wire.items():
            if d:
                print(f"  wire {w} mm: {d['turns']} turns on {d['dia_mm']:.1f} mm, pitch {d['pitch_mm']:.2f} mm "
                      f"(c/a {d['ca']:.2f}), length {d['length_mm']:.1f} mm: {d['r_mohm']:.1f} mΩ, Q {d['q']:.0f}, "
                      f"{d['loss_W']:.2f} W")
        print(f"  best: L check {best['l_check_nH']:.1f} nH, {best['loss_W']:.2f} W (T106 at Q 150: "
              f"{sl['loss_W']:.2f} W), SWR 3 briefly {best['loss_swr3_W']:.2f} W; next lane k = {fc['k_next_lane']:.4f}")
        for w, d in by_wire.items():
            if d:
                print(f"  wire {w} mm warms by {d['rise_mid_K']:.0f} K in the middle, {d['rise_pad_K']:.0f} K at the pads")
        for lift in LIFT:
            v = fc[f"lift_{lift * 1e3:g}mm"]
            print(f"  {lift * 1e3:g} mm above the ground plane: L {v['dl_pct']:+.1f} %, plane "
                  f"{v['r_plane_mohm']:.1f} mΩ = {v['loss_plane_W']:.2f} W")
        for p in pads:
            print(f"  on the pads of the T106, wire 1.0 mm: {p['turns']} turns on {p['drill_mm']:g} mm: {p['hand_nH']:.0f} "
                  f"nH in the hand, {p['board_nH']:.1f} nH on the board, Q {p['q']:.0f}, {p['loss_W']:.2f} W")
    res["10m"]["l1131_off"] = off_values()
    (OUT / "aircoil25.json").write_text(json.dumps(res, indent=2), encoding="utf-8", newline="\n")
    print("wrote", OUT / "aircoil25.json")
    plot()


if __name__ == "__main__":
    main()
