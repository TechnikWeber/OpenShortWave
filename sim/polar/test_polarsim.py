# SPDX-License-Identifier: MIT
# Copyright (c) 2026 OpenShortWave contributors
"""Validation of polarsim against limiting cases and closed-form results.

Run:  python sim/polar/test_polarsim.py   (exit code 1 on failure)
"""
import dataclasses as dc
import sys

import numpy as np

import polarsim as ps

FAILED = []


def check(name, ok, detail=""):
    print(f"[{'ok' if ok else 'FAIL'}] {name}  {detail}")
    if not ok:
        FAILED.append(name)


def tt(**kw):
    return ps.Sig(t_off=kw.pop("t_off", 13.7e-6), **kw)


def test_ideal_chain_is_transparent():
    r = ps.simulate(tt())
    err = np.abs(r.y - r.x0).max()
    check("ideal chain reproduces the input", err < 1e-9, f"max error {err:.1e}")


def test_delay_mismatch_matches_closed_form():
    # envelope early by tau: kinks at the nulls give IMD_k = 2 pi (df tau)^2 for all odd k
    sig = tt()
    df = sig.f2 - sig.f1
    for tau in (2e-6, 5e-6, 10e-6):
        m = ps.twotone_metrics(ps.simulate(sig, env=ps.Env(dt_err=tau)), sig)
        theory = 20 * np.log10(2 * np.pi * (df * tau) ** 2)
        worst = max(abs(m[f"imd{k}"] - theory) for k in (3, 5, 7))
        check(f"delay {tau * 1e6:.0f} us: IMD3/5/7 = closed form {theory:.1f} dBc",
              worst < 1.0, f"(IMD3 {m['imd3']:.1f}, IMD5 {m['imd5']:.1f}, IMD7 {m['imd7']:.1f})")


def test_fast_si5351_converges_to_ideal():
    sig = tt()
    m = ps.twotone_metrics(ps.simulate(sig, ph=ps.Phase(kind="si5351", rate=768e3)), sig)
    check("Si5351 at 768 kS/s approaches ideal", m["imd3"] < -70, f"IMD3 {m['imd3']:.1f} dBc")


def test_si5351_hits_targets_at_update_instants():
    sig = tt()
    ph = ps.Phase(kind="si5351", rate=12e3)
    r = ps.simulate(sig, ph=ph)
    n = int(round(ps.FS / ph.rate))
    d = np.angle(r.u[::n] * np.conj(r.x[::n]))
    check("Si5351 phase equals the target at every update", np.abs(d).max() < 1e-6,
          f"max deviation {np.abs(d).max():.1e} rad")


def test_frequency_quantisation_is_closed_loop():
    sig = tt()
    a = ps.twotone_metrics(ps.simulate(sig, ph=ps.Phase(kind="si5351", rate=12e3)), sig)
    b = ps.twotone_metrics(ps.simulate(sig, ph=ps.Phase(kind="si5351", rate=12e3, fstep=0.5)), sig)
    check("0.5 Hz frequency steps change IMD3 by < 0.2 dB", abs(a["imd3"] - b["imd3"]) < 0.2,
          f"{a['imd3']:.2f} vs {b['imd3']:.2f} dBc")


def test_pll_response():
    h0, hb = ps.pll_response(np.array([0.0]), 1e5), ps.pll_response(np.array([1e5]), 1e5)
    ok = abs(h0[0] - 1) < 1e-12 and abs(abs(hb[0]) ** 2 - 0.5) < 0.01
    check("PLL model: unity at DC, -3 dB at its bandwidth", ok, f"|H(bw)|^2 = {abs(hb[0]) ** 2:.3f}")


def test_pwm_dc_level():
    # single tone: constant envelope, so the buck output must sit at the commanded level
    sig = ps.Sig(f1=1000.0, f2=1000.0, t_off=0.0)
    env = ps.Env(mod="pwm", shaping=0)
    r = ps.simulate(sig, env=env)
    dev = np.abs(r.V - 1.0).max()
    check("PWM + LC delivers the commanded DC level", dev < 2e-3, f"max deviation {dev:.1e}")


def test_hole_punching():
    sig = tt(hp_amin=0.1)
    r = ps.simulate(sig)
    mn = r.info["hp_min_env"]
    N = len(r.x)
    X = np.fft.fft(r.x) / N
    f = np.fft.fftfreq(N, 1 / ps.FS)
    outside = (f < sig.hp_band[0] - 1) | (f > sig.hp_band[1] + 1)
    leak = 10 * np.log10(np.sum(np.abs(X[outside]) ** 2) / np.sum(np.abs(X) ** 2) + 1e-30)
    check("hole punching keeps |x| near a_min", mn > 0.08, f"min |x| = {mn:.3f}")
    check("hole punching adds nothing outside its band", leak < -150, f"{leak:.0f} dB")


def test_perfect_predistortion():
    sig = tt()
    pa = ps.PA(amam=0.1, ampm_deg=20, ft_db=-40, predist="full")
    m = ps.twotone_metrics(ps.simulate(sig, pa=pa), sig)
    m0 = ps.twotone_metrics(ps.simulate(sig, pa=dc.replace(pa, predist="none")), sig)
    check("perfect predistortion removes the PA distortion", m["imd3"] < -70,
          f"IMD3 {m0['imd3']:.1f} -> {m['imd3']:.1f} dBc")


def test_fast_qse_converges_to_ideal():
    sig = tt()
    m = ps.twotone_metrics(ps.simulate(sig, ph=ps.Phase(kind="qse", dac_rate=768e3)), sig)
    check("QSE path at 768 kS/s approaches ideal", m["imd3"] < -60, f"IMD3 {m['imd3']:.1f} dBc")


def test_given_coefficients_reproduce_the_two_tone():
    ref = tt()
    k, c = ps.baseband_coeffs(dc.replace(ref, t_off=0.0))
    sig = ps.Sig(kind="coeffs", T0=ref.T0, coeffs=(k, c), t_off=ref.t_off)
    ph = ps.Phase(kind="si5351", rate=12e3)
    d = np.abs(ps.simulate(sig, ph).y - ps.simulate(ref, ph).y).max()
    check("signal from given coefficients (recordings) = built-in two-tone", d < 1e-9, f"max difference {d:.1e}")


def test_hybrid_feedback():
    """PA output coupled back into the limiter: in phase it only adds drive, in quadrature it bends the phase
    like an AM-PM proportional to the envelope; small-angle estimate IMD3 ~ 20 log(k) - 15 dB. Static, so an
    exact calibration removes it."""
    sig = tt()
    base = ps.Phase(kind="qse", dac_rate=768e3)
    m0 = ps.twotone_metrics(ps.simulate(sig, ph=base), sig)["imd3"]
    mi = ps.twotone_metrics(ps.simulate(sig, ph=dc.replace(base, fb_db=-20, fb_deg=0)), sig)["imd3"]
    r = ps.simulate(sig, ph=dc.replace(base, fb_db=-30, fb_deg=90))
    mq = ps.twotone_metrics(r, sig)["imd3"]
    mc = ps.twotone_metrics(ps.simulate(sig, ph=dc.replace(base, fb_db=-30, fb_deg=90),
                                        pa=ps.PA(predist="full")), sig)["imd3"]
    check("feedback in phase with the drive changes nothing", abs(mi - m0) < 0.5, f"{m0:.1f} -> {mi:.1f} dBc")
    check("feedback in quadrature, -30 dB: IMD3 near -45 dBc", abs(mq + 45) < 2 and r.info["fb_converged"],
          f"{mq:.1f} dBc")
    check("exact calibration removes the static feedback error", mc < m0 + 1, f"{mq:.1f} -> {mc:.1f} dBc")


if __name__ == "__main__":
    for name, fn in list(globals().items()):
        if name.startswith("test_") and callable(fn):
            fn()
    print(f"\n{len(FAILED)} failed" if FAILED else "\nall checks passed")
    sys.exit(1 if FAILED else 0)
