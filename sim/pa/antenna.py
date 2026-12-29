"""The self-calibration and the antenna, both boards: how clean the transmitter stays when the antenna is not the
50 ohm of the dummy load it was calibrated into.

`cal polar` measures the AM-AM and the AM-PM of the class E stage into a dummy load, and the firmware inverts them. An
antenna that is not 50 ohm changes both curves, and with the current of the stage the load of the envelope filter and so
its delay. Here the stage of each board runs into 50 ohm and into SWR 1.5 and 2 at eight angles of the reflection. Two
tones then go through the complete chain of sim/polar (scenario S3: the Si5351 at 16 kS/s, null-synchronous) with the
envelope filter of the board, predistorted with the calibration made into the dummy load, and with one made at the
antenna itself. Either calibration is wrong by 10 %, as everywhere in sim/polar.

Run:  python3 sim/pa/antenna.py                       both boards, about 6 minutes on 8 cores, then plot
      python3 sim/pa/antenna.py --only 25w:20m,5w:10m these again, merged into results/antenna.json
      python3 sim/pa/antenna.py --plot                table and figure again from results/antenna.json
      python3 sim/pa/antenna.py --curves              only the characteristics, into results/antenna_curves.json: what
                                                      the firmware's simulator takes its stages from
                                                      (firmware/osw/tools/gen_simpa.py), 4 minutes
"""
import dataclasses as dc
import json
import pathlib
import sys
import time
from multiprocessing import Pool

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / "results"
for p in (HERE.parent / "polar", HERE.parent, HERE):
    sys.path.insert(0, str(p))
import bands_pa as bp        # noqa: E402
import classe as ce          # noqa: E402
import pa25                  # noqa: E402
import polarsim as ps        # noqa: E402
import study as st           # noqa: E402
from bands import BANDS      # noqa: E402

FREQ = {"80m": 3.7e6, "40m": 7.1e6, "20m": 14.175e6, "10m": 28.25e6}
SWR = (1.5, 2.0)
ANG = np.arange(0, 360, 45)                             # angles of the reflection coefficient [deg]
V25 = np.array([0, .15, .3, .5, .75, 1, 1.5, 2, 2.5, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12.5])        # V_ENV [V]
V5 = np.array([0.01, .25, .5, .75, 1, 1.5, 2, 2.5, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13])
KEYS = ("v", "re", "im", "p", "i")                      # V_ENV, output phasor, output power, current
DAMP = 100.0                                            # across the 1.1 nH from the drain to the network [ohm]: their
# ringing at some 300 MHz loses there what 40 mohm in series would take, about what capacitors and copper have at that
# frequency. With the 2 mohm of pa25.py alone, made for the drain peaks, it hardly dies away and puts ripples of
# several degrees on the phase into a mismatch. Efficiency and power stay the same.
CAL_ERR = 0.1                                           # the measured curves are wrong by this part of the error
FILTER = {"25w": pa25.FILTER, "5w": ce.EnvFilter()}
_, PHASE, ENV, _ = st.SCENARIOS["S3"]


def loads():
    """The dummy load, then the antennas: SWR, angle, impedance [ohm]."""
    out = [(1.0, 0, 50 + 0j)]
    for s in SWR:
        g = (s - 1) / (s + 1) * np.exp(1j * np.deg2rad(ANG))
        out += [(s, int(a), complex(z)) for a, z in zip(ANG, 50 * (1 + g) / (1 - g))]
    return out


def stage(job):
    """The characteristic of a stage over V_ENV: the output phasor, its power, the current from the converter."""
    board, band, zs = job
    t0, f = time.time(), FREQ[band]
    if board == "5w":                                   # all loads of a band at once
        r, _ = ce.simulate(ce.band_stage(BANDS[band], f), np.tile(V5, len(zs)), cycles=bp.cycles(f), steps=bp.STEPS,
                           z_load=np.repeat([z for *_, z in zs], len(V5)))
        c = r["amp"] * np.exp(1j * np.deg2rad(r["phase_deg"]))
        cols = [x.reshape(len(zs), -1) for x in (r["vdd"], c.real, c.imag, r["p_out"], r["i_dc"])]
        out = [dict(board=board, band=band, swr=s, ang=a, **{k: x[n].tolist() for k, x in zip(KEYS, cols)})
               for n, (s, a, _) in enumerate(zs)]
    else:                                               # one load; where Newton does not settle, a little beside
        (s, a, z), = zs
        got = {}
        for dv in (1.0, 1.02, 0.97):
            todo = [v for v in V25 if v not in got]
            if not todo:
                break
            r = pa25.solve(pa25.BEST, band, [dict(f=f, v=v * dv, z=z, rp_lr=DAMP) for v in todo],
                           newton=12, **pa25.steps(pa25.BEST))
            got.update({v: [float(x) for x in (v * dv, r["c"][n].real, r["c"][n].imag, r["p_out"][n], r["i_dc"][n])]
                        for n, v in enumerate(todo) if r["err"][n] < 1e-3})
        rows = np.array([got[v] for v in sorted(got)]).T
        out = [dict(board=board, band=band, swr=s, ang=a, **{k: x.tolist() for k, x in zip(KEYS, rows)})]
    print(f"{board:3s} {band} SWR {zs[-1][0]:3.1f} {zs[-1][1]:4d} deg: {len(out[0]['v'])} voltages, "
          f"{time.time() - t0:.0f} s", flush=True)
    return out


def table(x, vp):
    """The characteristic for sim/polar: V_ENV over its peak vp, and the output, 1 at the peak."""
    v, c = np.array(x["v"]), np.array(x["re"]) + 1j * np.array(x["im"])
    g = np.linspace(0, 13, 521)
    c = np.interp(g, v, c.real) + 1j * np.interp(g, v, c.imag)
    top = g > v[-1]
    c[top] = c[~top][-1] * g[top] / g[~top][-1]
    return g / vp, c / (np.interp(vp, g, c.real) + 1j * np.interp(vp, g, c.imag))


def envelope(board, r_dc):
    """The envelope path with the filter of the board into the DC load r_dc."""
    fl = FILTER[board]
    h0 = abs(ce.env_response(fl, [1e-3], r_dc)[0])
    return dc.replace(ENV, lc_h=lambda f: ce.env_response(fl, np.maximum(f, 1e-3), r_dc) / h0)


def chain(job):
    """Two tones into the antenna x, calibrated at the dummy load ref and at x."""
    ref, x = job
    vp = float(np.interp(25.0, ref["p"], ref["v"])) if ref["board"] == "25w" else 11.0      # V_ENV at PEP
    env50, env = (envelope(ref["board"], vp / float(np.interp(vp, y["v"], y["i"]))) for y in (ref, x))
    late = ps.lc_delay(env50) - ps.lc_delay(env)        # what the calibrated delay is wrong by
    pa = ps.PA(table=table(x, vp), predist="full", cal_err=CAL_ERR)
    phase = np.degrees(np.unwrap(np.angle(pa.table[1][1:])))
    out = dict(board=x["board"], band=x["band"], swr=x["swr"], ang=x["ang"], v_pep=round(vp, 2),
               p_pep=round(float(np.interp(vp, x["v"], x["p"])), 1), late_us=round(late * 1e6, 2),
               ampm_1v=round(float(np.interp(1 / vp, pa.table[0][1:], phase)), 1))
    for name, e, q in (("none", env, dc.replace(pa, predist="none")),
                       ("dummy", dc.replace(env, dt_err=late), dc.replace(pa, cal_table=table(ref, vp))),
                       ("antenna", env, pa)):
        m = st.tt_avg(ph=PHASE, env=e, pa=q, n=4)
        out[name] = {k: round(m[k], 1) for k in ("imd3", "imd5", "acp_lo", "acp_hi")}
    return out


def stage_jobs(want):
    jobs = [("5w", band, loads()) for b, band in want if b == "5w"]
    return jobs + [("25w", band, [z]) for b, band in want if b == "25w" for z in loads()]


def curves():
    want = [(b, band) for b in ("25w", "5w") for band in FREQ]
    with Pool(7) as pool:
        xs = [x for part in pool.map(stage, stage_jobs(want), chunksize=1) for x in part]
    xs.sort(key=lambda r: (r["board"], list(FREQ).index(r["band"]), r["swr"], r["ang"]))
    short = lambda x: [float(f"{y:.5g}") for y in x] if isinstance(x, list) else x
    (OUT / "antenna_curves.json").write_text(
        "[\n" + ",\n".join(json.dumps({k: short(y) for k, y in x.items()}) for x in xs) + "\n]\n")


def simulate(only=None):
    want = [(b, band) for b in ("25w", "5w") for band in FREQ if only is None or (b, band) in only]
    with Pool(7) as pool:
        xs = [x for part in pool.map(stage, stage_jobs(want), chunksize=1) for x in part]
        ref = {(x["board"], x["band"]): x for x in xs if x["swr"] == 1.0}
        new = pool.map(chain, [(ref[x["board"], x["band"]], x) for x in xs], chunksize=1)
    old = json.loads((OUT / "antenna.json").read_text()) if only is not None else []
    out = [r for r in old if (r["board"], r["band"]) not in want] + new
    out.sort(key=lambda r: (r["board"], list(FREQ).index(r["band"]), r["swr"], r["ang"]))
    (OUT / "antenna.json").write_text("[\n" + ",\n".join(json.dumps(r) for r in out) + "\n]\n")
    return out


def pick(res, board, band, swr, cal):
    return [r[cal]["imd3"] for r in res if (r["board"], r["band"], r["swr"]) == (board, band, swr)]


def report(res):
    span = lambda v: f"{min(v):.0f} to {max(v):.0f}".replace("-", "−")
    print("| Board, band | Dummy load | SWR 1.5 | SWR 2 | Calibrated at the antenna, SWR 1.5 | SWR 2 |")
    print("|---|---|---|---|---|---|")
    for board in ("25w", "5w"):
        for band in FREQ:
            g = lambda s, c: pick(res, board, band, s, c)
            if g(1.0, "dummy"):
                print(f"| {board[:-1]} W, {band.replace('m', ' m')} | {g(1.0, 'dummy')[0]:.0f}".replace("-", "−"), "|",
                      " | ".join(span(g(s, c)) for c in ("dummy", "antenna") for s in SWR), "|")


def plot(res):
    import matplotlib.pyplot as plt
    kinds = (("SWR 1.5, calibrated into the dummy load", 1.5, "dummy", st.C[0], "o"),
             ("SWR 2, calibrated into the dummy load", 2.0, "dummy", st.C[1], "s"),
             ("SWR 2, calibrated at the antenna", 2.0, "antenna", st.C[2], "D"))
    fig, axs = plt.subplots(1, 2, figsize=(12, 5), sharey=True)
    for ax, board in zip(axs, ("25w", "5w")):
        for n, band in enumerate(FREQ):
            ref = pick(res, board, band, 1.0, "dummy")
            ax.plot([n - .36, n + .36], 2 * ref, color="#191919", lw=1.5, zorder=1,
                    label="dummy load" if n == 0 else None)
            for k, (name, swr, cal, col, mk) in enumerate(kinds):
                y = pick(res, board, band, swr, cal)
                ax.plot(n + (k - 1) * .24 + np.linspace(-.07, .07, len(y)), y, mk, color=col, ms=6.5,
                        label=name if n == 0 else None)
        ax.axhline(-34, color="#666666", lw=1.2, ls=(0, (6, 4)), zorder=0)
        ax.set(title=f"{board[:-1]} W board", xticks=range(len(FREQ)), xticklabels=[b.replace("m", " m") for b in FREQ],
               xlim=(-.5, len(FREQ) - .5), ylim=(-56, -24))
        ax.grid(axis="x", visible=False)
    axs[0].text(-.46, -33.6, "QMX (5 W), measured", color="#666666", fontsize=9, va="bottom")
    axs[0].set_ylabel("IMD3 of two tones [dBc]")
    h, l = axs[0].get_legend_handles_labels()
    fig.legend(h, l, loc="upper center", ncol=4, bbox_to_anchor=(.5, 1.0))
    fig.tight_layout(rect=(0, 0, 1, .94))
    fig.savefig(OUT / "fig18_antenna.png")
    plt.close(fig)


def main():
    if "--curves" in sys.argv:
        curves()
        return
    if "--plot" in sys.argv:
        res = json.loads((OUT / "antenna.json").read_text())
    else:
        sel = sys.argv[sys.argv.index("--only") + 1] if "--only" in sys.argv else None
        res = simulate(None if sel is None else {tuple(x.split(":")) for x in sel.split(",")})
    report(res)
    plot(res)


if __name__ == "__main__":
    main()
