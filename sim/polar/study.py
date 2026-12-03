# SPDX-License-Identifier: MIT
# Copyright (c) 2026 OpenShortWave contributors
"""Research study: how clean can a polar SSB transmitter for OpenShortWave be?

Runs every experiment and writes figures, results.json and summary.md to
sim/polar/results/.

    python sim/polar/study.py                     full run (a few minutes)
    python sim/polar/study.py --quick             fewer points, for testing
    python sim/polar/study.py --voice talk.m4a    full run plus a real voice recording (needs ffmpeg)
    python sim/polar/study.py --scenarios         recompute only the scenarios, keep the rest
    python sim/polar/study.py --replot            redraw figures and summary from results.json
"""
import argparse
import dataclasses as dc
import json
import pathlib
import subprocess
import time

import matplotlib
import numpy as np

matplotlib.use("Agg")
import matplotlib.pyplot as plt  # noqa: E402

import polarsim as ps  # noqa: E402

OUT = pathlib.Path(__file__).resolve().with_name("results")

# chart style: reference palette (light), fixed slot order, recessive chrome
C = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"]
MK = ["o", "s", "D", "^", "v", "P"]
INK, INK2, GRID, AXIS = "#191919", "#666666", "#e7e7e7", "#c2c2c2"
plt.rcParams.update({
    "figure.dpi": 100, "savefig.dpi": 150, "font.size": 10,
    "font.family": "sans-serif", "text.color": INK,
    "axes.edgecolor": AXIS, "axes.labelcolor": INK2, "axes.titlecolor": INK,
    "axes.titlesize": 11, "axes.titleweight": "bold", "axes.titlelocation": "left",
    "axes.spines.top": False, "axes.spines.right": False,
    "axes.grid": True, "grid.color": GRID, "grid.linewidth": 0.8, "grid.linestyle": "-",
    "xtick.color": INK2, "ytick.color": INK2,
    "legend.frameon": False, "legend.fontsize": 9, "legend.labelcolor": INK,
    "lines.linewidth": 2.0, "lines.solid_capstyle": "round", "lines.solid_joinstyle": "round",
    "lines.markersize": 6, "lines.markeredgecolor": "white", "lines.markeredgewidth": 1.2,
})

# nominal hardware assumptions (see docs/02-polar-simulation.md)
PA_NOM = ps.PA(amam=0.1, ampm_deg=20, ampm_v0=0.2, ft_db=-40, ft_deg=90)
PA_CAL = dc.replace(PA_NOM, predist="full", cal_err=0.1)
ENV_PWM = ps.Env(mod="pwm", fpwm=384e3, rate=384e3, lc_order=4, lc_fc=40e3, shaping=1)
TT = ps.Sig()
SPEECH = ps.Sig(kind="noise", T0=0.25)
VOICE_T0 = 0.25   # segment length of a recording [s]; a whole recording would need ~40 M samples per array

SCENARIOS = {
    "S1": ("Si5351 12 kS/s, PA uncalibrated",
           ps.Phase(kind="si5351", rate=12e3, fstep=0.5), ENV_PWM, PA_NOM),
    "S2": ("Si5351 12 kS/s, calibrated (QMX class)",
           ps.Phase(kind="si5351", rate=12e3, fstep=0.5), ENV_PWM, PA_CAL),
    "S3": ("OSW polar: Si5351 16 kS/s, null-synchronous",
           ps.Phase(kind="si5351", rate=16e3, timing="nullsync", pll_bw=200e3, jitter=20e-9,
                    fstep=0.5), dc.replace(ENV_PWM, mode="project"), PA_CAL),
    "S3b": ("as S3, but 8 kS/s (I²C within 400 kHz)",
            ps.Phase(kind="si5351", rate=8e3, timing="nullsync", pll_bw=200e3, jitter=20e-9,
                     fstep=0.5), dc.replace(ENV_PWM, mode="project"), PA_CAL),
    "S4": ("OSW hybrid: QSE phase path, well calibrated",
           ps.Phase(kind="qse", dac_rate=96e3, irr_db=50, leak_db=-50), ENV_PWM, PA_CAL),
    "S4b": ("OSW hybrid, roughly calibrated",
            ps.Phase(kind="qse", dac_rate=96e3, irr_db=40, leak_db=-40), ENV_PWM,
            dc.replace(PA_CAL, cal_err=0.25)),
}


def db10(v):
    return float(10 * np.log10(max(v, 1e-30)))


# --------------------------------------------------------------------------
# averaging helpers
# --------------------------------------------------------------------------

def grid_period(ph, env):
    if ph.kind == "si5351":
        return 1.0 / ph.rate
    if ph.kind == "qse":
        return 1.0 / ph.dac_rate
    return 1.0 / (env.fpwm if env.mod == "pwm" else 96e3)


def power_mean(runs):
    out = {}
    for k in runs[0]:
        v = np.array([r[k] for r in runs])
        out[k] = float(10 * np.log10(np.mean(10 ** (v / 10))))
        out[k + "_max"] = float(v.max())
    return out


def tt_avg(ph=ps.Phase(), env=ps.Env(), pa=ps.PA(), sig=TT, n=8):
    """Two-tone metrics, power mean over n positions of the signal against the sample grids."""
    per = grid_period(ph, env)
    runs = []
    for i in range(n):
        s = dc.replace(sig, t_off=(i + 0.29) / n * per)
        runs.append(ps.twotone_metrics(ps.simulate(s, ph, env, pa, seed=i), s))
    return power_mean(runs)


def sp_avg(ph=ps.Phase(), env=ps.Env(), pa=ps.PA(), seeds=(1, 2)):
    """Speech-like signal: channel powers, power mean over noise seeds."""
    runs = []
    for sd in seeds:
        s = dc.replace(SPEECH, seed=sd, t_off=3.1e-6)
        runs.append(ps.noise_metrics(ps.simulate(s, ph, env, pa, seed=sd), s))
    return power_mean(runs)


def calibrate_delay(ph, env, pa):
    """Envelope delay correction with the lowest IMD3+IMD5, as the self-calibration would find it."""
    if env.mod == "ideal":
        return env
    per = grid_period(ph, env)
    sigs = [dc.replace(TT, t_off=(i + 0.29) / 4 * per) for i in range(4)]

    def cost(dt):
        e = dc.replace(env, dt_err=dt)
        tot = 0.0
        for i, s in enumerate(sigs):
            m = ps.twotone_metrics(ps.simulate(s, ph, e, pa, seed=i), s)
            tot += 10 ** (m["imd3"] / 10) + 10 ** (m["imd5"] / 10)
        return tot

    coarse = np.arange(-20e-6, 20.01e-6, 1e-6)
    best = coarse[int(np.argmin([cost(d) for d in coarse]))]
    fine = best + np.arange(-0.75e-6, 0.76e-6, 0.25e-6)
    return dc.replace(env, dt_err=float(fine[int(np.argmin([cost(d) for d in fine]))]))


def binned_power(P, width, span=20e3):
    """Power in bins of `width` Hz (P = |FFT/N|^2, unshifted), relative to the mean bin in 300..2700 Hz."""
    f = np.fft.fftfreq(len(P), 1.0 / ps.FS)
    edges = np.arange(-span, span + 3000 + width, width)
    idx = np.digitize(f, edges) - 1
    ok = (idx >= 0) & (idx < len(edges) - 1)
    pb = np.bincount(idx[ok], weights=P[ok], minlength=len(edges) - 1)
    fc = edges[:-1] + width / 2
    ref = pb[(fc > 300) & (fc < 2700)].mean()
    return fc, 10 * np.log10(np.maximum(pb / ref, 1e-30))


def binned_spectrum(res, width, span=20e3):
    return binned_power(np.abs(np.fft.fft(res.y) / len(res.y)) ** 2, width, span)


# --------------------------------------------------------------------------
# experiments
# --------------------------------------------------------------------------

def exp_phase_rate(n, quick):
    rates = [4.8e3, 8e3, 12e3, 16e3, 24e3, 48e3] if quick else \
        [4.8e3, 6e3, 8e3, 9.6e3, 12e3, 16e3, 19.2e3, 24e3, 32e3, 48e3]
    methods = {
        "standard": ("Standard: envelope |x|", {}, "naive"),
        "projection": ("+ envelope projected on the actual phase", {}, "project"),
        "nullsync": ("+ null-synchronous updates", {"timing": "nullsync"}, "project"),
    }
    out = {"rates": rates, "methods": {}}
    for key, (label, phk, mode) in methods.items():
        r = {"label": label, "imd3": [], "imd3_max": [], "imd_high": [], "acp": []}
        for rate in rates:
            ph = ps.Phase(kind="si5351", rate=rate, **phk)
            env = ps.Env(mode=mode)
            a, b = tt_avg(ph, env, n=n), sp_avg(ph, env)
            r["imd3"].append(a["imd3"])
            r["imd3_max"].append(a["imd3_max"])
            r["imd_high"].append(a["imd_high"])
            r["acp"].append(max(b["acp_lo"], b["acp_hi"]))
        out["methods"][key] = r
    out["qse"] = {}
    for dr in (48e3, 96e3):
        ph = ps.Phase(kind="qse", dac_rate=dr)
        a, b = tt_avg(ph, n=n), sp_avg(ph)
        out["qse"][str(int(dr))] = {"imd3": a["imd3"], "acp": max(b["acp_lo"], b["acp_hi"])}
    return out


def exp_delay(quick):
    taus = np.array([1, 2, 5, 10, 20, 50, 100] if quick else
                    [1, 1.5, 2, 3, 5, 7, 10, 15, 20, 30, 50, 70, 100]) * 1e-6
    out = {"tau": taus.tolist(), "imd3": [], "imd5": [], "imd9": []}
    for tau in taus:
        m = tt_avg(env=ps.Env(dt_err=float(tau)), n=1)
        for k in ("imd3", "imd5", "imd9"):
            out[k].append(m[k])
    df = TT.f2 - TT.f1
    out["theory"] = (20 * np.log10(2 * np.pi * (df * taus) ** 2)).tolist()
    return out


def exp_envelope(n, quick):
    fcs = [5e3, 10e3, 20e3, 40e3, 80e3] if quick else \
        [5e3, 7.5e3, 10e3, 15e3, 20e3, 30e3, 40e3, 60e3, 80e3]
    out = {"fc": fcs}
    for order in (2, 4):
        imd, spur = [], []
        for fc in fcs:
            imd.append(tt_avg(env=ps.Env(mod="dac", lc_order=order, lc_fc=fc), n=n)["imd3"])
            e = dc.replace(ENV_PWM, lc_order=order, lc_fc=fc)
            spur.append(tt_avg(env=e, n=2)["spur20k"])
        out[f"imd3_o{order}"], out[f"spur_o{order}"] = imd, spur
    out["pwm_align"] = {al: tt_avg(env=dc.replace(ENV_PWM, pwm_align=al), n=n)["imd3"]
                        for al in ("center", "trailing")}
    out["load"] = {str(q): tt_avg(env=dc.replace(ENV_PWM, lc_qscale=q), n=n)["imd3"]
                   for q in (0.5, 0.7, 1.0, 1.4, 2.0)}
    return out


def exp_pa(n, quick):
    p2 = ps.Phase(kind="qse", dac_rate=96e3)
    degs = [0, 10, 20, 40] if quick else [0, 5, 10, 15, 20, 30, 40]
    variants = {"none": ("uncorrected", "none", 0.0),
                "c25": ("corrected, model error 25 %", "full", 0.25),
                "c10": ("corrected, model error 10 %", "full", 0.10),
                "c0": ("corrected, exact model", "full", 0.0)}
    out = {"deg": degs, "ampm": {}, "ft": {}}
    for key, (label, mode, err) in variants.items():
        out["ampm"][key] = {"label": label, "imd3": [
            tt_avg(p2, pa=ps.PA(ampm_deg=d, predist=mode, cal_err=err), n=n)["imd3"] for d in degs]}
    fts = [-60, -50, -40, -30, -25] if quick else [-60, -55, -50, -45, -40, -35, -30, -25]
    out["ft_db"] = fts
    for key, (label, mode, err) in {k: variants[k] for k in ("none", "c10")}.items():
        out["ft"][key] = {"label": label, "imd3": [
            tt_avg(p2, pa=ps.PA(ft_db=f, predist=mode, cal_err=err), n=n)["imd3"] for f in fts]}
    return out


def exp_si5351(n, quick):
    bws = [20e3, 50e3, 200e3, 1e6] if quick else [20e3, 30e3, 50e3, 100e3, 200e3, 500e3, 1e6, 2e6]
    cfgs = {"ns16": ("16 kS/s, null-synchronous", ps.Phase(kind="si5351", rate=16e3, timing="nullsync"),
                     ps.Env(mode="project")),
            "u12": ("12 kS/s, standard", ps.Phase(kind="si5351", rate=12e3), ps.Env())}
    out = {"bw": bws, "pll": {}, "jitter": {}}
    for key, (label, ph, env) in cfgs.items():
        out["pll"][key] = {"label": label, "imd3": [
            tt_avg(dc.replace(ph, pll_bw=b), env, n=n)["imd3"] for b in bws]}
    jit = [0, 0.3e-6, 1e-6, 3e-6] if quick else [0, 0.1e-6, 0.2e-6, 0.3e-6, 0.5e-6, 1e-6, 2e-6, 3e-6]
    out["jit"] = jit
    for key, (label, ph, env) in cfgs.items():
        acp = []
        for j in jit:
            b = sp_avg(dc.replace(ph, jitter=j), env)
            acp.append(max(b["acp_lo"], b["acp_hi"]))
        out["jitter"][key] = {"label": label, "acp": acp}
    return out


def exp_qse(n, quick):
    irrs = [30, 40, 50, 60] if quick else [30, 35, 40, 45, 50, 55, 60]
    leaks = [-40, -50, -60]
    out = {"irr": irrs, "leak": {}}
    for lk in leaks:
        w, a = [], []
        for irr in irrs:
            ph = ps.Phase(kind="qse", dac_rate=96e3, irr_db=irr, leak_db=lk)
            w.append(tt_avg(ph, n=n)["worst_out"])
            b = sp_avg(ph)
            a.append(max(b["acp_lo"], b["acp_hi"]))
        out["leak"][str(lk)] = {"worst_out": w, "acp": a}
    return out


def exp_feedback(n, quick, scen=None):
    """PA output coupled back into the hybrid's limiter input (docs/02 §4.10)."""
    ks = [-40, -20, -10] if quick else [-50, -40, -30, -25, -20, -15, -10, -6]
    degs = [0, 90, 180, 270]
    base = ps.Phase(kind="qse", dac_rate=96e3)
    out = {"k": ks, "deg": degs, "modes": {}}
    for mode, label, pa in (("none", "uncorrected", ps.PA()),
                            ("c10", "calibrated, model error 10 %", ps.PA(predist="full", cal_err=0.1))):
        imd = {str(d): [] for d in degs}
        acp = []
        for k in ks:
            for d in degs:
                imd[str(d)].append(tt_avg(dc.replace(base, fb_db=k, fb_deg=d), pa=pa, n=n)["imd3"])
            b = sp_avg(dc.replace(base, fb_db=k, fb_deg=90), pa=pa, seeds=(1,) if quick else (1, 2))
            acp.append(max(b["acp_lo"], b["acp_hi"]))
        worst = [max(imd[str(d)][i] for d in degs) for i in range(len(ks))]
        out["modes"][mode] = {"label": label, "imd3": imd, "imd3_worst": worst, "acp_90": acp}
    # the complete hybrid scenario S4 with feedback in the worst phase
    label, ph4, env4, pa4 = SCENARIOS["S4"]
    dt = (scen or {}).get("S4", {}).get("dt_err_us", 0.0) * 1e-6
    env_c = dc.replace(env4, dt_err=dt)
    ks4 = [-40, -20] if quick else [-50, -40, -30, -25, -20, -15, -10]
    # worst of the two quadrature phases: one of them partly cancels the residual AM-PM of the PA
    out["s4"] = {"k": ks4, "imd3": [max(tt_avg(dc.replace(ph4, fb_db=k, fb_deg=d), env_c, pa4, n=n)["imd3"]
                                        for d in (90, 270)) for k in ks4]}
    # an envelope delay in the coupling path changes nothing at HF delays
    m0 = tt_avg(dc.replace(base, fb_db=-20, fb_deg=90), n=n)["imd3"]
    m1 = tt_avg(dc.replace(base, fb_db=-20, fb_deg=90, fb_delay=100e-9), n=n)["imd3"]
    out["delay_check"] = {"k": -20, "imd3_0ns": m0, "imd3_100ns": m1}
    for mode, r in out["modes"].items():
        print("  " + mode + ": " + "  ".join(f"{k} dB -> {v:.1f}" for k, v in zip(ks, r["imd3_worst"])))
    print("  S4: " + "  ".join(f"{k} dB -> {v:.1f}" for k, v in zip(ks4, out["s4"]["imd3"])))
    return out


def exp_scenarios(n):
    out = {}
    for key, (label, ph, env, pa) in SCENARIOS.items():
        env_c = calibrate_delay(ph, env, pa)
        tt = tt_avg(ph, env_c, pa, n=n)
        sp = sp_avg(ph, env_c, pa)
        s = dc.replace(TT, t_off=0.29 / 8 * grid_period(ph, env_c))
        r = ps.simulate(s, ph, env_c, pa, seed=0)
        ref = 0.5 * sum(np.abs(np.fft.fft(r.y)[int(round(f * s.T0))] / len(r.y)) ** 2 for f in (s.f1, s.f2))
        f, p = ps.spectrum_db(r, ref=ref)
        win = np.abs(f - 1300) <= 15e3
        rs = ps.simulate(dc.replace(SPEECH, seed=1, t_off=3.1e-6), ph, env_c, pa, seed=1)
        fs_, ps_ = binned_spectrum(rs, 100.0)
        out[key] = {"label": label, "dt_err_us": env_c.dt_err * 1e6, "tt": tt, "sp": sp,
                    "spec_f": f[win].tolist(), "spec_db": p[win].tolist(),
                    "sp_f": fs_.tolist(), "sp_db": ps_.tolist()}
        print(f"  {key}: IMD3 {tt['imd3']:6.1f} dBc  ACP {max(sp['acp_lo'], sp['acp_hi']):6.1f} dB  "
              f"(delay corr. {env_c.dt_err * 1e6:+.2f} us)")
    return out


def load_audio(path, fs_a=48000):
    """Mono samples of a recording at fs_a. ffmpeg reads wav, m4a, mp3 and most other formats."""
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", str(path), "-ac", "1", "-ar", str(fs_a),
                          "-f", "f32le", "-"], capture_output=True, check=True).stdout
    return np.frombuffer(raw, np.float32).astype(float), fs_a


def voice_signals(audio, fs_a, T0=VOICE_T0, band=(300.0, 2700.0), active_db=-20.0, os=4):
    """Turn a recording into periodic SSB test signals of length T0 (Fourier coefficients).

    Only the upper side of 300..2700 Hz is kept: the analytic baseband of USB. All segments share
    one scale, so the loudest peak of the recording is PEP and quieter words stay quieter.
    Segments more than active_db below the loudest one (pauses) are dropped. Each segment gets
    10 ms raised-cosine tapers, so that its periodic continuation does not click. The envelope
    statistics come from the untapered recording.
    """
    n_all = len(audio)
    F = np.fft.fft(audio) / n_all
    f = np.fft.fftfreq(n_all, 1.0 / fs_a)
    keep = (f >= band[0]) & (f <= band[1])
    x_all = ps.synth(np.round(f[keep] * n_all / fs_a).astype(np.int64), F[keep], os * n_all)
    scale = 1.0 / np.abs(x_all).max()
    x_all = x_all * scale

    n = int(round(T0 * fs_a))
    m = os * n
    nseg = n_all // n
    pw = np.array([np.mean(np.abs(x_all[i * m:(i + 1) * m]) ** 2) for i in range(nseg)])
    active = [i for i in range(nseg) if pw[i] >= pw.max() * 10 ** (active_db / 10)]

    tap = int(round(0.01 * fs_a))
    w = np.ones(n)
    ramp = 0.5 - 0.5 * np.cos(np.pi * (np.arange(tap) + 0.5) / tap)
    w[:tap], w[-tap:] = ramp, ramp[::-1]
    fs_ = np.fft.fftfreq(n, 1.0 / fs_a)
    ks = (fs_ >= band[0]) & (fs_ <= band[1])
    k = np.round(fs_[ks] * T0).astype(np.int64)
    segs = [(k, np.fft.fft(audio[i * n:(i + 1) * n] * w)[ks] / n * scale) for i in active]

    env = np.concatenate([np.abs(x_all[i * m:(i + 1) * m]) for i in active])
    stats = {"seconds": n_all / fs_a, "segments": len(active), "segment_s": T0,
             "mean_env": float(env.mean()), "mean_pow": float(np.mean(env ** 2)),
             "papr_db": float(-10 * np.log10(np.mean(env ** 2)))}
    return segs, env, stats


def voice_run(segs, ph, env, pa):
    """Long-term average over all segments, the way a spectrum analyser averages."""
    acc, e_in, p_sig = None, 0.0, 0.0
    for i, (k, c) in enumerate(segs):
        s = ps.Sig(kind="coeffs", T0=VOICE_T0, coeffs=(k, c), t_off=3.1e-6)
        r = ps.simulate(s, ph, env, pa, seed=i)
        N = len(r.y)
        P = np.abs(np.fft.fft(r.y) / N) ** 2
        acc = P if acc is None else acc + P
        g = np.vdot(r.x0, r.y) / np.vdot(r.x0, r.x0)
        E = np.abs(np.fft.fft(r.y - g * r.x0) / N) ** 2
        f = np.fft.fftfreq(N, 1.0 / ps.FS)
        e_in += E[(f >= 0) & (f < 3000)].sum()
        p_sig += np.mean(np.abs(g * r.x0) ** 2)
    f = np.fft.fftfreq(len(acc), 1.0 / ps.FS)

    def band(a, b):
        return acc[(f >= a) & (f < b)].sum()

    pw = band(0, 3000)
    fc, db = binned_power(acc, 100.0)
    return {"acp_lo": db10(band(-3000, 0) / pw), "acp_hi": db10(band(3000, 6000) / pw),
            "acp_lo2": db10(band(-6000, -3000) / pw), "acp_hi2": db10(band(6000, 9000) / pw),
            "evm_in": db10(e_in / p_sig), "sp_f": fc.tolist(), "sp_db": db.tolist()}


def exp_voice(path, scen, quick):
    audio, fs_a = load_audio(path)
    segs, env, st = voice_signals(audio, fs_a)
    if quick:
        segs = segs[:4]
    out = {"stats": st, "scenarios": {}}
    for key, (label, ph, env0, pa) in SCENARIOS.items():
        if key in scen:
            e = dc.replace(env0, dt_err=scen[key]["dt_err_us"] * 1e-6)
        else:
            e = calibrate_delay(ph, env0, pa)
        m = voice_run(segs, ph, e, pa)
        m["label"] = label
        out["scenarios"][key] = m
        print(f"  voice {key}: ACP {max(m['acp_lo'], m['acp_hi']):6.1f} dB  "
              f"in-channel error {m['evm_in']:6.1f} dB")
    xg = np.arange(-50.0, 0.01, 1.0)

    def below(e2):
        d = 10 * np.log10(np.maximum(e2, 1e-12))
        return [float(np.mean(d < x)) for x in xg]

    xn = ps.simulate(dc.replace(SPEECH, seed=1)).x0
    xt = ps.simulate(TT).x0
    out["cdf"] = {"x_db": xg.tolist(), "voice": below(env ** 2), "noise": below(np.abs(xn) ** 2),
                  "twotone": below(np.abs(xt) ** 2), "papr_voice": st["papr_db"],
                  "papr_noise": db10(1 / np.mean(np.abs(xn) ** 2)),
                  "papr_twotone": db10(1 / np.mean(np.abs(xt) ** 2))}
    return out


def efficiency(voice=None):
    """Rough DC power estimate for 5 W PEP at 12 V: linear class AB vs polar (assumptions inline)."""
    x = ps.simulate(dc.replace(SPEECH, seed=1)).x0
    a = np.abs(x)
    sigs = {"FT8 / CW (constant envelope)": (1.0, 1.0),
            "Two-tone": (2 / np.pi, 0.5),
            "Speech-like noise, unprocessed": (float(a.mean()), float((a ** 2).mean()))}
    if voice:
        sigs["Real voice recording, unprocessed"] = (voice["mean_env"], voice["mean_pow"])
    vdd, ppep = 12.0, 5.0
    lin = dict(eta_pep=0.55, i_bias=0.10, i_driver=0.15)      # class AB PA + class A driver
    pol = dict(eta_pa=0.85, eta_mod=0.92, p_drive=0.35)       # class E/D PA, buck, gate drive
    out = {"assumptions": {"vdd": vdd, "p_pep": ppep, "linear": lin, "polar": pol}, "signals": {}}
    for name, (ea, ea2) in sigs.items():
        p_lin = vdd * (lin["i_bias"] + lin["i_driver"]) + (ppep / lin["eta_pep"] - vdd * lin["i_bias"]) * ea
        p_pol = ppep * ea2 / (pol["eta_pa"] * pol["eta_mod"]) + pol["p_drive"]
        out["signals"][name] = {"p_out_avg": ppep * ea2, "p_dc_linear": p_lin, "p_dc_polar": p_pol,
                                "i_linear": p_lin / vdd, "i_polar": p_pol / vdd,
                                "papr_db": 10 * np.log10(1 / ea2)}
    return out


# --------------------------------------------------------------------------
# figures
# --------------------------------------------------------------------------

OFFSET = "Offset from the (suppressed) carrier [kHz]"


def finish(fig, name):
    fig.savefig(OUT / name, bbox_inches="tight", facecolor="white")
    plt.close(fig)


def khz(v):
    return np.asarray(v) / 1e3


def fig_phase_rate(d):
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.2))
    x = khz(d["rates"])
    for i, (key, r) in enumerate(d["methods"].items()):
        axs[0].semilogx(x, r["imd3"], color=C[i], marker=MK[i], label=r["label"])
        axs[1].semilogx(x, r["acp"], color=C[i], marker=MK[i], label=r["label"])
    for ax, k, unit in ((axs[0], "imd3", "dBc"), (axs[1], "acp", "dB")):
        for dr, ls in (("48000", "QSE path, DAC 48 kHz"), ("96000", "QSE path, DAC 96 kHz")):
            v = d["qse"][dr][k]
            if v > -95:
                ax.axhline(v, color=INK2, lw=0.9)
                ax.text(x[0], v + 1.2, f"{ls}: {v:.0f} {unit}", color=INK2, fontsize=8.5)
        ax.set_xlabel("Si5351 updates per second [kS/s]")
        ax.set_xticks([5, 8, 12, 16, 24, 32, 48])
        ax.set_xticklabels(["4.8", "8", "12", "16", "24", "32", "48"])
        ax.minorticks_off()
    axs[0].plot([12], [-34], marker="*", ms=13, color=INK, mec="white", ls="none",
                label="QMX, measured (published)")
    axs[0].set_title("Two-tone IMD3 (ideal envelope, ideal PA)")
    axs[0].set_ylabel("IMD3 [dBc]  (lower is better)")
    axs[1].set_title("Speech-like signal: adjacent channel")
    axs[1].set_ylabel("Adjacent-channel power [dB]")
    axs[0].legend(loc="upper right")
    for ax in axs:
        ax.set_ylim(-95, -10)
    finish(fig, "fig1_phase_path.png")


def fig_delay(d):
    fig, ax = plt.subplots(figsize=(6.5, 4.2))
    t = np.array(d["tau"]) * 1e6
    for i, k in enumerate(("imd3", "imd5", "imd9")):
        ax.semilogx(t, d[k], color=C[i], marker=MK[i], ms=(11, 8, 5)[i], ls="none",
                    label=f"Simulation {k.upper()}")
    ax.semilogx(t, d["theory"], color=INK, lw=1.0, zorder=5, label="Formula 20·log(2π(Δf·τ)²)")
    ax.axhline(-50, color=AXIS, lw=0.9)
    ax.set_xlabel("Delay between envelope and phase [µs]")
    ax.set_ylabel("IMD [dBc]")
    ax.set_title("Tolerance for the delay")
    ax.set_xticks([1, 2, 5, 10, 20, 50, 100])
    ax.set_xticklabels(["1", "2", "5", "10", "20", "50", "100"])
    ax.minorticks_off()
    ax.legend(loc="upper left")
    finish(fig, "fig2_delay.png")


def fig_envelope(d):
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.2))
    x = khz(d["fc"])
    for i, o in enumerate((2, 4)):
        axs[0].semilogx(x, d[f"imd3_o{o}"], color=C[i], marker=MK[i], label=f"LC low-pass, order {o}")
        axs[1].semilogx(x, d[f"spur_o{o}"], color=C[i], marker=MK[i], label=f"LC low-pass, order {o}")
    axs[0].set_title("Envelope path: IMD3 (delay compensated)")
    axs[0].set_ylabel("IMD3 [dBc]")
    axs[1].set_title("Strongest line more than 20 kHz from the signal")
    axs[1].set_ylabel("Level [dBc]")
    axs[1].text(5.3, -42, "left: distortion of the slow envelope\nright: PWM residue at ±384 kHz",
                color=INK2, fontsize=8.5, va="top")
    axs[1].axhline(-60, color=AXIS, lw=0.9)
    for ax in axs:
        ax.set_xlabel("Cut-off frequency of the LC low-pass [kHz]")
        ax.set_xticks([5, 10, 20, 40, 80])
        ax.set_xticklabels(["5", "10", "20", "40", "80"])
        ax.minorticks_off()
        ax.legend(loc="best")
    finish(fig, "fig3_envelope.png")


def fig_pa(d):
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.2))
    for i, r in enumerate(d["ampm"].values()):
        axs[0].plot(d["deg"], r["imd3"], color=C[i], marker=MK[i], label=r["label"])
    axs[0].legend(loc="lower right", bbox_to_anchor=(1.0, 0.1))
    for i, r in enumerate(d["ft"].values()):
        axs[1].plot(d["ft_db"], r["imd3"], color=C[[0, 2][i]], marker=MK[[0, 2][i]], label=r["label"])
    axs[0].set_title("PA AM-PM")
    axs[0].set_xlabel("Phase shift at low supply voltage [°]")
    axs[1].set_title("Drive feedthrough")
    axs[1].set_xlabel("Feedthrough at 0 V supply [dB below PEP]")
    axs[1].legend(loc="upper left")
    for ax in axs:
        ax.set_ylabel("IMD3 [dBc]")
    finish(fig, "fig4_pa.png")


def fig_si5351(d):
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.2))
    for i, r in enumerate(d["pll"].values()):
        axs[0].semilogx(khz(d["bw"]), r["imd3"], color=C[i], marker=MK[i], label=r["label"])
    for i, r in enumerate(d["jitter"].values()):
        axs[1].plot(np.array(d["jit"]) * 1e6, r["acp"], color=C[i], marker=MK[i], label=r["label"])
    axs[0].set_title("Si5351 PLL bandwidth")
    axs[0].set_xlabel("PLL bandwidth [kHz]")
    axs[0].set_ylabel("IMD3 [dBc]")
    axs[0].set_xticks([20, 50, 100, 200, 500, 1000, 2000])
    axs[0].set_xticklabels(["20", "50", "100", "200", "500", "1000", "2000"])
    axs[0].minorticks_off()
    axs[1].set_title("Timing jitter of the I²C updates (speech-like signal)")
    axs[1].set_xlabel("Jitter, RMS [µs]")
    axs[1].set_ylabel("Adjacent-channel power [dB]")
    for ax in axs:
        ax.legend(loc="best")
    finish(fig, "fig5_si5351.png")


def fig_qse(d):
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.2))
    for i, (lk, r) in enumerate(d["leak"].items()):
        axs[0].plot(d["irr"], r["worst_out"], color=C[i], marker=MK[i], label=f"Carrier leak {lk} dB")
        axs[1].plot(d["irr"], r["acp"], color=C[i], marker=MK[i], label=f"Carrier leak {lk} dB")
    axs[0].set_title("Hybrid: strongest line outside the channel")
    axs[0].set_ylabel("Level [dBc]")
    axs[1].set_title("Hybrid: adjacent channel (speech-like signal)")
    axs[1].set_ylabel("Adjacent-channel power [dB]")
    for ax in axs:
        ax.set_xlabel("QSE image rejection [dB]")
        ax.legend(loc="best")
    finish(fig, "fig8_hybrid_iq.png")


def fig_feedback(d):
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.2))
    for i, (mode, r) in enumerate(d["modes"].items()):
        axs[0].plot(d["k"], r["imd3_worst"], color=C[i], marker=MK[i], label=f"Phase path only, {r['label']}")
    axs[0].plot(d["s4"]["k"], d["s4"]["imd3"], color=C[2], marker=MK[2], label="Complete hybrid (S4)")
    axs[0].set_title("Feedback in the worst phase")
    axs[0].set_ylabel("IMD3 [dBc]")
    axs[0].legend(loc="upper left")
    r = d["modes"]["none"]
    for i, (pair, name) in enumerate((((0, 180), "in phase"), ((90, 270), "in quadrature"))):
        ys = [max(r["imd3"][str(p)][j] for p in pair) for j in range(len(d["k"]))]
        axs[1].plot(d["k"], ys, color=C[i], marker=MK[i], label=f"Loop phase {pair[0]}° or {pair[1]}° ({name})")
    axs[1].set_title("Uncorrected, by the phase of the coupling")
    axs[1].set_ylabel("IMD3 [dBc]")
    axs[1].legend(loc="upper left")
    for ax in axs:
        ax.set_xlabel("Feedback at PEP, relative to the limiter drive [dB]")
        ax.set_ylim(-80, -10)
    finish(fig, "fig10_feedback.png")


def fig_spectra(d):
    keys = ["S1", "S2", "S3", "S4"]
    fig, axs = plt.subplots(2, 2, figsize=(11, 6.6), sharex=True, sharey=True)
    for ax, key in zip(axs.ravel(), keys):
        s = d[key]
        f = khz(np.array(s["spec_f"]))
        p = np.array(s["spec_db"])
        m = p > -110
        ax.vlines(f[m], -110, p[m], color=C[0], lw=1.2)
        ax.set_ylim(-110, 5)
        ax.set_xlim(-10, 12.6)
        ax.set_title(f"{key}: {s['label']}", fontsize=9.5)
        ax.text(0.98, 0.92, f"IMD3 {s['tt']['imd3']:.0f} dBc", transform=ax.transAxes,
                ha="right", color=INK, fontsize=9)
    for ax in axs[1]:
        ax.set_xlabel(OFFSET)
    for ax in axs[:, 0]:
        ax.set_ylabel("Level [dBc]")
    finish(fig, "fig6_spectra_twotone.png")


SHORT = {"S1": "S1: Si5351, PA uncalibrated", "S2": "S2: Si5351, calibrated (QMX class)",
         "S3": "S3: OSW polar, Si5351 16 kS/s", "S4": "S4: OSW hybrid"}


def channel_spectra(ax, d, title, short=False):
    for i, key in enumerate(["S1", "S2", "S3", "S4"]):
        s = d[key]
        ax.plot(khz(s["sp_f"]), s["sp_db"], color=C[i], lw=1.4,
                label=SHORT[key] if short else f"{key}: {s['label']}")
    ax.set_xlim(-15, 18)
    ax.set_ylim(-100, 5)
    ax.axvspan(0, 3, color=GRID, alpha=0.6, lw=0)
    ax.text(1.5, -96, "wanted channel", ha="center", color=INK2, fontsize=8.5)
    ax.set_xlabel(OFFSET)
    ax.set_ylabel("Power per 100 Hz [dB rel. wanted channel]")
    ax.set_title(title)


def fig_speech(d):
    fig, ax = plt.subplots(figsize=(11, 4.2))
    channel_spectra(ax, d, "Speech-like signal: spectrum at the transmitter output")
    ax.legend(loc="upper right", fontsize=8.5)
    finish(fig, "fig7_spectra_speech.png")


def fig_voice(v):
    fig, axs = plt.subplots(1, 2, figsize=(11, 4.4), gridspec_kw={"width_ratios": [1, 1.6]})
    cd = v["cdf"]
    for i, (key, label) in enumerate((("voice", "Voice"), ("noise", "Noise model"), ("twotone", "Two-tone"))):
        axs[0].semilogy(cd["x_db"], np.maximum(cd[key], 1e-5), color=C[i],
                        label=f"{label}, PAPR {cd['papr_' + key]:.1f} dB")
    axs[0].set_xlim(-50, 0)
    axs[0].set_ylim(1e-3, 1.2)
    axs[0].set_xlabel("Instantaneous power relative to PEP [dB]")
    axs[0].set_ylabel("Fraction of time below this level")
    axs[0].set_title("Envelope statistics")
    axs[0].legend(loc="lower right", fontsize=8.5)
    channel_spectra(axs[1], v["scenarios"], "Real voice: spectrum at the transmitter output", short=True)
    axs[1].legend(loc="lower left", fontsize=8)
    finish(fig, "fig9_voice.png")


def draw_all(res):
    fig_phase_rate(res["phase"])
    fig_delay(res["delay"])
    fig_envelope(res["envelope"])
    fig_pa(res["pa"])
    fig_si5351(res["si5351"])
    fig_qse(res["qse"])
    fig_spectra(res["scenarios"])
    fig_speech(res["scenarios"])
    if "voice" in res:
        fig_voice(res["voice"])
    if "feedback" in res:
        fig_feedback(res["feedback"])


# --------------------------------------------------------------------------
# report
# --------------------------------------------------------------------------

def write_summary(res):
    L = ["# Polar simulation: results", "",
         f"Written by `sim/polar/study.py` on {time.strftime('%Y-%m-%d %H:%M')}.",
         "dBc = relative to one of the two tones (dB below PEP = dBc − 6).", "",
         "## Scenarios", "",
         "| | Scenario | IMD3 | IMD5 | IMD7 | IMD9–13 | IMD3, worst position | Opposite sideband | "
         "Strongest line outside the channel | Lines > 20 kHz away | Speech-like: adjacent channel lower / upper | "
         "Speech-like: in-channel error |",
         "|---|---|---|---|---|---|---|---|---|---|---|---|"]
    for key, s in res["scenarios"].items():
        t, sp = s["tt"], s["sp"]
        L.append(f"| {key} | {s['label']} | {t['imd3']:.1f} | {t['imd5']:.1f} | {t['imd7']:.1f} | "
                 f"{t['imd_high']:.1f} | {t['imd3_max']:.1f} | {t['opp_sb']:.1f} | {t['worst_out']:.1f} | "
                 f"{t['spur20k']:.1f} | {sp['acp_lo']:.1f} / {sp['acp_hi']:.1f} | {sp['evm_in']:.1f} |")
    if "voice" in res:
        v = res["voice"]
        st = v["stats"]
        L += ["", "## Real voice recording", "",
              f"{st['seconds']:.1f} s recording, {st['segments']} active segments of {st['segment_s']:g} s, "
              f"PAPR {st['papr_db']:.1f} dB (speech-like noise model: {v['cdf']['papr_noise']:.1f} dB). "
              "Long-term average over all segments.", "",
              "| | Scenario | Adjacent channel lower / upper [dB] | Second channel lower / upper [dB] | "
              "In-channel error [dB] |",
              "|---|---|---|---|---|"]
        for key, m in v["scenarios"].items():
            L.append(f"| {key} | {m['label']} | {m['acp_lo']:.1f} / {m['acp_hi']:.1f} | "
                     f"{m['acp_lo2']:.1f} / {m['acp_hi2']:.1f} | {m['evm_in']:.1f} |")
    L += ["", "## Phase path (ideal envelope and PA)", "",
          "| kS/s | " + " | ".join(r["label"] for r in res["phase"]["methods"].values()) + " |",
          "|---|" + "---|" * len(res["phase"]["methods"])]
    for i, rate in enumerate(res["phase"]["rates"]):
        L.append(f"| {rate / 1e3:g} | " + " | ".join(
            f"{r['imd3'][i]:.1f} dBc / {r['acp'][i]:.1f} dB" for r in res["phase"]["methods"].values()) + " |")
    L += ["", "Values: two-tone IMD3 / speech-like adjacent channel.", ""]
    for dr, v in res["phase"]["qse"].items():
        L.append(f"QSE path, DAC {int(dr) // 1000} kHz: IMD3 {v['imd3']:.1f} dBc, "
                 f"adjacent channel {v['acp']:.1f} dB  ")
    e = res["envelope"]
    L += ["", "## Envelope path", "",
          f"PWM 384 kHz, LC order 4 at 40 kHz: center-aligned {e['pwm_align']['center']:.1f} dBc, "
          f"trailing-edge {e['pwm_align']['trailing']:.1f} dBc (IMD3).  ",
          "Load mismatch (Q of the LC filter × factor): " +
          ", ".join(f"×{q}: {v:.1f} dBc" for q, v in e["load"].items()), ""]
    if "feedback" in res:
        f = res["feedback"]
        L += ["## Hybrid: PA output coupled back into the limiter input", "",
              "Two-tone IMD3 in the worst loop phase; feedback at PEP relative to the limiter drive.", "",
              "| Feedback | " + " | ".join(r["label"] for r in f["modes"].values()) + " | complete hybrid (S4) |",
              "|---|" + "---|" * (len(f["modes"]) + 1)]
        s4 = dict(zip(f["s4"]["k"], f["s4"]["imd3"]))
        for i, k in enumerate(f["k"]):
            v4 = f"{s4[k]:.1f} dBc" if k in s4 else "–"
            L.append(f"| {k} dB | " + " | ".join(f"{r['imd3_worst'][i]:.1f} dBc" for r in f["modes"].values())
                     + f" | {v4} |")
        dcheck = f["delay_check"]
        L += ["", f"Envelope delay of the coupling path, −20 dB: 0 ns {dcheck['imd3_0ns']:.1f} dBc, "
                  f"100 ns {dcheck['imd3_100ns']:.1f} dBc.", ""]
    L += ["## Estimated supply current (5 W PEP, 12 V)", "",
          "| Signal | Mean output power | Linear (class AB) | Polar | Ratio |",
          "|---|---|---|---|---|"]
    for name, v in res["efficiency"]["signals"].items():
        L.append(f"| {name} | {v['p_out_avg']:.2f} W | {v['i_linear']:.2f} A | {v['i_polar']:.2f} A | "
                 f"{v['i_linear'] / v['i_polar']:.1f} |")
    (OUT / "summary.md").write_text("\n".join(L) + "\n", encoding="utf-8")


def save(res):
    (OUT / "results.json").write_text(json.dumps(res, indent=1, ensure_ascii=False), encoding="utf-8")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--quick", action="store_true", help="fewer points, for testing")
    ap.add_argument("--replot", action="store_true", help="redraw figures and summary from results/results.json")
    ap.add_argument("--scenarios", action="store_true", help="recompute only the scenarios, keep the rest")
    ap.add_argument("--voice", metavar="FILE", help="also run the scenarios with a voice recording (needs ffmpeg)")
    ap.add_argument("--feedback", action="store_true", help="recompute only the hybrid feedback study, keep the rest")
    args = ap.parse_args()
    n = 3 if args.quick else 8
    OUT.mkdir(exist_ok=True)
    t0 = time.time()

    if args.replot or args.scenarios or args.feedback:
        res = json.loads((OUT / "results.json").read_text(encoding="utf-8"))
        if args.scenarios:
            res["scenarios"] = exp_scenarios(n)
        if args.feedback:
            res["feedback"] = exp_feedback(n, args.quick, res.get("scenarios"))
            save(res)
        if args.voice:
            res["voice"] = exp_voice(args.voice, res["scenarios"], args.quick)
        if args.scenarios or args.voice:
            res["efficiency"] = efficiency(res.get("voice", {}).get("stats"))
            save(res)
    else:
        res = {}
        steps = [("phase", lambda: exp_phase_rate(n, args.quick)),
                 ("delay", lambda: exp_delay(args.quick)),
                 ("envelope", lambda: exp_envelope(n, args.quick)),
                 ("pa", lambda: exp_pa(n, args.quick)),
                 ("si5351", lambda: exp_si5351(n, args.quick)),
                 ("qse", lambda: exp_qse(n, args.quick)),
                 ("scenarios", lambda: exp_scenarios(n)),
                 ("feedback", lambda: exp_feedback(n, args.quick, res.get("scenarios")))]
        if args.voice:
            steps.append(("voice", lambda: exp_voice(args.voice, res["scenarios"], args.quick)))
        for name, run in steps:
            print(f"[{time.time() - t0:6.1f} s] {name} ...", flush=True)
            res[name] = run()
        res["efficiency"] = efficiency(res.get("voice", {}).get("stats"))
        save(res)
    draw_all(res)
    write_summary(res)
    print(f"[{time.time() - t0:6.1f} s] done -> {OUT}", flush=True)


if __name__ == "__main__":
    main()
