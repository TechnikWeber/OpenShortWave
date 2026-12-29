# SPDX-License-Identifier: MIT
# Copyright (c) 2026 OpenShortWave contributors
"""Polar SSB transmitter simulation for OpenShortWave.

The model works on the complex envelope around the (suppressed) carrier:

    x(t)  SSB baseband, USB, peak envelope 1 (= PEP)
      |   optional hole punching (keeps |x| >= a_min with in-band corrections)
      +-- phase path:    ideal | Si5351 frequency updates | DAC + QSE + limiter
      |                  -> drive phasor u(t), |u| = 1
      +-- envelope path: DSP command -> ideal | DAC | PWM buck, then LC low-pass
                         -> PA supply V(t), 1 = supply at PEP
    y(t) = u(t) * c(V(t))     switching PA with AM-AM, AM-PM and feedthrough

Every signal is periodic with period T0 and linear filters act in the
frequency domain, so a run yields the exact periodic steady state and all
two-tone products sit exactly on FFT bins (no window, no leakage).
"""
from __future__ import annotations

import dataclasses as dc

import numpy as np

FS = 6.144e6  # simulation sample rate [Hz]; every rate used must fit FS*T0 an integer number of times


# --------------------------------------------------------------------------
# configuration
# --------------------------------------------------------------------------

@dc.dataclass
class Sig:
    """Test signal."""
    kind: str = "twotone"             # "twotone" | "noise" (speech-like band-limited noise) | "coeffs"
    f1: float = 700.0                 # two-tone frequencies [Hz]
    f2: float = 1900.0
    T0: float = 0.01                  # period [s]
    band: tuple = (300.0, 2700.0)     # band of the noise signal [Hz]
    seed: int = 1                     # noise signal seed
    t_off: float = 0.0                # shift of the signal against all sample grids [s]
    hp_amin: float = 0.0              # hole punching: minimum envelope; 0 = off
    hp_band: tuple = (100.0, 2900.0)  # hole punching: band the correction may use [Hz]
    hp_iter: int = 60                 # hole punching: iterations
    coeffs: tuple = None              # kind "coeffs": (harmonic numbers k, values c), e.g. a recording


@dc.dataclass
class Phase:
    """Phase path."""
    kind: str = "ideal"               # "ideal" | "si5351" | "qse"
    rate: float = 12e3                # si5351: update rate = 1 / bus time per update [1/s]
    timing: str = "uniform"           # si5351: "uniform" | "nullsync"
    null_thr: float = 0.3             # si5351 nullsync: envelope below this counts as a null
    pll_bw: float = 0.0               # si5351: PLL -3 dB bandwidth [Hz]; 0 = instant
    jitter: float = 0.0               # si5351: rms timing jitter of each update [s]
    fstep: float = 0.0                # si5351: frequency resolution at the output [Hz]; 0 = exact
    dac_rate: float = 96e3            # qse: DAC sample rate [Hz]
    irr_db: float = 0.0               # qse: image rejection [dB]; 0 = perfect
    leak_db: float = 0.0              # qse: carrier leak rel. to the phasor [dB]; 0 = none
    fb_db: float = -300.0             # qse: PA output coupled back into the limiter input, at PEP, rel. to the
                                      #      limiter drive [dB]; -300 = none
    fb_deg: float = 90.0              # qse: phase of that coupling, including the carrier phase of the loop [deg]
    fb_delay: float = 0.0             # qse: envelope delay of the coupling path [s]


@dc.dataclass
class Env:
    """Envelope path."""
    mode: str = "naive"               # "naive": |x| ; "project": Re{x conj(predicted phasor)}
    rate: float = 96e3                # DSP rate of the envelope command [Hz]
    mod: str = "ideal"                # "ideal" | "dac" | "pwm"
    fpwm: float = 384e3               # pwm: switching frequency [Hz]
    fclk: float = 150e6               # pwm: counter clock [Hz] -> fclk/fpwm duty steps, half of that
                                      #   center-aligned (the RP2350's phase-correct mode counts up and down)
    shaping: int = 1                  # pwm: noise-shaping order of the duty quantiser (0..2)
    pwm_align: str = "center"         # pwm: "center" | "trailing"
    headroom: float = 1.05            # pwm: buck input voltage / supply at PEP
    lc_order: int = 4                 # Butterworth order of the LC low-pass; 0 = none
    lc_fc: float = 40e3               # LC cutoff [Hz]
    lc_qscale: float = 1.0            # Q of the highest-Q section x this (PA load mismatch)
    lc_h: object = None               # optional: f -> H(f) of the real LC network (sim/pa), replaces the
                                      #   ideal Butterworth; normalised to 1 at DC
    dt_err: float = 0.0               # residual alignment error, envelope early [s]


@dc.dataclass
class PA:
    """Switching PA: y = u * (g(V) exp(j theta(V)) + feedthrough)."""
    amam: float = 0.0                 # g(V) = V (1 + amam (1 - V))
    ampm_deg: float = 0.0             # theta(V) = ampm_deg exp(-V / ampm_v0)
    ampm_v0: float = 0.2
    ft_db: float = -300.0             # drive feedthrough at V = 0, rel. to PEP [dB]
    ft_deg: float = 90.0              # its phase rel. to the main path [deg]
    predist: str = "none"             # "none" | "amam" | "full"
    table: object = None              # optional (V, c): complex characteristic from a circuit simulation
                                      #   (sim/pa), c(1) = 1; replaces the formula above
    cal_err: float = 0.0              # the calibrated model has impairments x (1 + cal_err)
    cal_table: object = None          # optional (V, c): the characteristic at the calibration, where it was another
                                      #   one than now (another antenna, sim/pa/antenna.py); needs table


@dc.dataclass
class Result:
    t: np.ndarray       # time grid [s]
    x0: np.ndarray      # original test signal
    x: np.ndarray       # signal after hole punching (= x0 without it)
    u: np.ndarray       # drive phasor
    V: np.ndarray       # PA supply (normalised)
    y: np.ndarray       # RF output, complex envelope
    info: dict


# --------------------------------------------------------------------------
# helpers
# --------------------------------------------------------------------------

def wrap(p):
    """Wrap a phase to (-pi, pi]."""
    return np.pi - np.mod(np.pi - p, 2 * np.pi)


def interp_periodic(t, v, fs):
    """Linear interpolation of the periodic grid signal v (spacing 1/fs) at times t."""
    n = len(v)
    pos = np.asarray(t, float) * fs
    i0 = np.floor(pos)
    fr = pos - i0
    i0 = i0.astype(np.int64) % n
    return v[i0] * (1.0 - fr) + v[(i0 + 1) % n] * fr


def synth(k, c, n):
    """n samples of one period of sum_k c_k exp(j 2 pi k t / T0)."""
    X = np.zeros(n, complex)
    np.add.at(X, np.mod(np.asarray(k, np.int64), n), c)
    return np.fft.ifft(X) * n


def interp_filter(samples, n, fs_in, fs, T0):
    """Band-limited interpolation of periodic samples (rate fs_in) onto n points at fs.

    Models a DAC with an oversampling filter: flat to 0.45 fs_in, raised-cosine
    transition, zero from 0.55 fs_in (like the PCM5102A class of codecs).
    """
    m = len(samples)
    U = np.fft.fft(samples)
    f = np.fft.fftfreq(n, 1.0 / fs)
    a = np.abs(f) / fs_in
    H = np.where(a <= 0.45, 1.0,
                 np.where(a >= 0.55, 0.0, 0.5 * (1 + np.cos(np.pi * (a - 0.45) / 0.1))))
    idx = np.mod(np.round(f * T0).astype(np.int64), m)
    return np.fft.ifft(U[idx] * H) * (n / m)


def pl_eval(t, tau, Phi, T0):
    """Periodic piecewise-linear phase through (tau[i], Phi[i]); tau[-1] = tau[0] + T0."""
    t = np.asarray(t, float)
    n = np.floor((t - tau[0]) / T0)
    return np.interp(t - n * T0, tau, Phi) + n * (Phi[-1] - Phi[0])


# --------------------------------------------------------------------------
# test signal and hole punching
# --------------------------------------------------------------------------

def baseband_coeffs(sig):
    """Fourier coefficients (harmonic numbers k, values c) of the test signal."""
    T0 = sig.T0
    if sig.kind == "twotone":
        k = np.array([round(sig.f1 * T0), round(sig.f2 * T0)], np.int64)
        c = 0.5 * np.exp(2j * np.pi * k / T0 * sig.t_off)
        return k, c
    if sig.kind == "coeffs":
        k = np.asarray(sig.coeffs[0], np.int64)
        return k, np.asarray(sig.coeffs[1], complex) * np.exp(2j * np.pi * k / T0 * sig.t_off)
    rng = np.random.default_rng(sig.seed)
    k = np.arange(int(np.ceil(sig.band[0] * T0)), int(np.floor(sig.band[1] * T0)) + 1)
    c = rng.standard_normal(len(k)) + 1j * rng.standard_normal(len(k))
    return k, c * np.exp(2j * np.pi * k / T0 * sig.t_off)


def hole_punch(k, c, sig, fh=96e3):
    """Keep |x| >= a_min by adding pulses that stay inside sig.hp_band.

    At every envelope minimum below a_min the trajectory is pushed sideways
    (perpendicular to its direction of travel, away from the origin) by a
    band-limited pulse; repeated because neighbouring pulses interact. A
    radial push would fail for trajectories that cross the origin exactly
    (two-tone): it keeps them on their line through zero.
    """
    n = int(round(sig.T0 * fh))
    x = synth(k, c, n)
    f = np.fft.fftfreq(n, 1.0 / fh)
    keep = (f >= sig.hp_band[0]) & (f <= sig.hp_band[1])
    h0 = keep.sum() / n                      # peak of the band-limited unit pulse
    for _ in range(sig.hp_iter):
        mag = np.abs(x)
        idx = np.nonzero((mag < np.roll(mag, 1)) & (mag <= np.roll(mag, -1))
                         & (mag < 0.98 * sig.hp_amin))[0]
        if len(idx) == 0:
            break
        v = x[(idx + 1) % n] - x[idx - 1]
        perp = 1j * v / np.maximum(np.abs(v), 1e-15)
        dist = np.real(np.conj(perp) * x[idx])       # signed distance of the path from 0
        side = np.where(np.abs(dist) > 1e-9, np.sign(dist), 1.0)
        imp = np.zeros(n, complex)
        np.add.at(imp, idx, (sig.hp_amin - np.abs(dist)) * side * perp / h0)
        C = np.fft.fft(imp)
        C[~keep] = 0.0
        x = x + np.fft.ifft(C)
    X = np.fft.fft(x) / n
    kk = np.round(f * sig.T0).astype(np.int64)
    sel = np.abs(X) > 1e-13 * np.abs(X).max()
    return kk[sel], X[sel]


# --------------------------------------------------------------------------
# PA model and predistortion
# --------------------------------------------------------------------------

def pa_char(V, pa, scale=1.0):
    """Complex PA characteristic c(V): output phasor for unit drive phasor."""
    Ve = np.maximum(V, 0.0)
    if pa.table is not None:                       # impairment = deviation from the ideal c = V
        vt, ct = pa.table
        c = np.interp(Ve, vt, ct.real) + 1j * np.interp(Ve, vt, ct.imag)
        return Ve + scale * (c - Ve)
    g = Ve * (1.0 + pa.amam * scale * (1.0 - Ve))
    th = np.deg2rad(pa.ampm_deg * scale) * np.exp(-Ve / pa.ampm_v0)
    ft = 10 ** (pa.ft_db / 20) * scale * np.exp(1j * np.deg2rad(pa.ft_deg))
    return g * np.exp(1j * th) + ft


def fb_static_phase(c, k):
    """Phase that a feedback k (complex) adds at the limiter output for a constant PA output c (array):
    the fixed point of phi = arg(1 + k c e^{j phi})."""
    phi = np.zeros(np.shape(c))
    for _ in range(200):
        phi = np.angle(1.0 + k * c * np.exp(1j * phi))
    return phi


class Predistorter:
    """Inverts the calibrated PA model (true model with impairments x (1 + cal_err)).

    fb: complex feedback factor of the hybrid's limiter loop, or None. The self-calibration measures the
    whole transmitter, so the phase the feedback adds is part of the calibrated model, with the same
    relative error."""

    def __init__(self, pa, fb=None):
        self.mode = pa.predist
        if pa.cal_table is not None:
            pa = dc.replace(pa, table=pa.cal_table)
        V = np.linspace(0.0, 1.3, 13001)
        c = pa_char(V, pa, 1.0 + pa.cal_err)
        if fb is not None:
            c = c * np.exp(1j * fb_static_phase(pa_char(V, pa), fb) * (1.0 + pa.cal_err))
        mag = np.abs(c)
        i0 = int(np.argmin(mag))
        self.V = V[i0:]
        self.mag = np.maximum.accumulate(mag[i0:]) + 1e-12 * np.arange(len(V) - i0)
        self.ph = np.angle(c[i0:])

    def __call__(self, A):
        """Supply command V and drive phase correction for target amplitude A."""
        A = np.asarray(A, float)
        if self.mode == "none":
            return A, np.zeros_like(A)
        V = np.interp(A, self.mag, self.V)
        if self.mode == "amam":
            return V, np.zeros_like(A)
        return V, -np.interp(V, self.V, self.ph)


# --------------------------------------------------------------------------
# phase paths
# --------------------------------------------------------------------------

def pll_response(f, bw, zeta=0.707):
    """Closed-loop response of a type-2 PLL (phase in -> phase out), -3 dB at bw."""
    wn = 2 * np.pi * bw / 2.058
    s = 2j * np.pi * f
    return (2 * zeta * wn * s + wn ** 2) / (s ** 2 + 2 * zeta * wn * s + wn ** 2)


def nullsync_times(xg, fs, T0, rate, thr):
    """Update instants that centre one update interval on every envelope null.

    Between two nulls the bus runs as fast as allowed (spacing >= 1/rate);
    the interval [t_null - Ts/2, t_null + Ts/2] carries the fast phase turn.
    """
    Ts = 1.0 / rate
    mag = np.abs(xg)
    n = len(mag)
    idx = np.nonzero((mag < np.roll(mag, 1)) & (mag <= np.roll(mag, -1)) & (mag < thr))[0]
    if len(idx) == 0:
        return np.arange(int(round(T0 * rate))) * Ts
    p = mag ** 2
    a, b, c = p[idx - 1], p[idx], p[(idx + 1) % n]
    den = a - 2 * b + c
    tn = (idx + np.where(den > 0, 0.5 * (a - c) / np.where(den > 0, den, 1), 0.0)) / fs
    # nulls closer than 2 Ts: keep the deeper one
    kept_t, kept_d = [tn[0]], [b[0]]
    for ti, di in zip(tn[1:], b[1:]):
        if ti - kept_t[-1] < 2 * Ts:
            if di < kept_d[-1]:
                kept_t[-1], kept_d[-1] = ti, di
        else:
            kept_t.append(ti)
            kept_d.append(di)
    if len(kept_t) > 1 and kept_t[0] + T0 - kept_t[-1] < 2 * Ts:
        if kept_d[-1] < kept_d[0]:
            kept_t[0] = kept_t[-1] - T0
        kept_t.pop()
    tn = np.array(kept_t)
    taus = []
    for i, ta in enumerate(tn):
        tb = tn[i + 1] if i + 1 < len(tn) else tn[0] + T0
        s, e = ta + Ts / 2, tb - Ts / 2
        nint = max(int(np.floor((e - s) / Ts + 1e-9)), 1)
        taus.append(ta - Ts / 2)
        taus.extend(s + np.arange(nint) * (e - s) / nint)
    return np.sort(np.mod(np.array(taus), T0))


def phase_si5351(x_at, dphi_at, xg, ph, T0, N, fs, rng):
    """Si5351 driven by frequency updates; returns drive phasor and the firmware's
    own prediction of the drive phase (breakpoints, unwrapped phases)."""
    if ph.timing == "nullsync":
        tau = nullsync_times(xg, fs, T0, ph.rate, ph.null_thr)
    else:
        tau = np.arange(int(round(T0 * ph.rate))) / ph.rate
    M = len(tau)
    tau_e = np.append(tau, tau[0] + T0)
    tgt = np.angle(x_at(tau)) + dphi_at(tau)
    tgt_e = np.append(tgt, tgt[0])
    dt = np.diff(tau_e)
    if ph.fstep > 0:
        # closed loop: every command aims at the next target from the phase reached so far
        Phi = np.empty(M + 1)
        Phi[0] = tgt_e[0]
        f = np.empty(M)
        for m in range(M):
            step = wrap(tgt_e[m + 1] - Phi[m])
            f[m] = np.round(step / (2 * np.pi * dt[m]) / ph.fstep) * ph.fstep
            Phi[m + 1] = Phi[m] + 2 * np.pi * f[m] * dt[m]
    else:
        Phi = np.unwrap(tgt_e)
        f = np.diff(Phi) / (2 * np.pi * dt)
    pred = (tau_e.copy(), Phi.copy())
    if ph.jitter > 0:
        j = np.clip(rng.normal(0.0, ph.jitter, M), -0.4 * dt.min(), 0.4 * dt.min())
        ta_e = np.append(tau + j, tau[0] + j[0] + T0)
        Pa = np.concatenate([[Phi[0]], Phi[0] + np.cumsum(2 * np.pi * f * np.diff(ta_e))])
    else:
        ta_e, Pa = tau_e, Phi
    # close the period: remove a tiny constant frequency offset left by jitter/quantisation
    K = np.round((Pa[-1] - Pa[0]) / (2 * np.pi))
    Pa = Pa - ((Pa[-1] - Pa[0]) - 2 * np.pi * K) * (ta_e - ta_e[0]) / T0
    t = np.arange(N) / fs
    phi = pl_eval(t, ta_e, Pa, T0)
    if ph.pll_bw > 0:
        ramp = 2 * np.pi * K * t / T0
        P = np.fft.rfft(phi - ramp) * pll_response(np.fft.rfftfreq(N, 1.0 / fs), ph.pll_bw)
        phi = np.fft.irfft(P, N) + ramp
    info = {"updates_per_s": M / T0, "max_dev_hz": float(np.abs(f).max())}
    return np.exp(1j * phi), pred, info


def phase_qse(x_at, dphi_at, ph, T0, N, fs):
    """Codec DAC (cos, sin of the phase) -> QSE -> limiter."""
    m = int(round(T0 * ph.dac_rate))
    td = np.arange(m) / ph.dac_rate
    w = interp_filter(np.exp(1j * (np.angle(x_at(td)) + dphi_at(td))), N, ph.dac_rate, fs, T0)
    r = w.copy()
    if ph.irr_db > 0:
        r = r + 10 ** (-ph.irr_db / 20) * np.exp(0.7j) * np.conj(w)
    if ph.leak_db < 0:
        r = r + 10 ** (ph.leak_db / 20) * np.exp(2.1j)
    return r / np.maximum(np.abs(r), 1e-15), w, r


def fb_factor(ph):
    """Complex feedback factor of the hybrid's limiter loop, or None."""
    if ph.kind != "qse" or ph.fb_db <= -200:
        return None
    return 10 ** (ph.fb_db / 20) * np.exp(1j * np.deg2rad(ph.fb_deg))


def feedback_loop(r, c, ph, fs):
    """Limiter with part of the PA output coupled back to its input.

    z = r + k * y(t - d),  y = u * c(V),  u = z / |z|.  r is the QSE output (drive ~1), c the PA
    characteristic along the signal. Solved as a fixed point over the whole period; it converges while the
    feedback stays below the drive. At or above it the limiter follows its own output (loss of control).
    """
    k = fb_factor(ph)
    N = len(r)
    if ph.fb_delay > 0:
        H = np.exp(-2j * np.pi * np.fft.fftfreq(N, 1.0 / fs) * ph.fb_delay)

        def delayed(v):
            return np.fft.ifft(np.fft.fft(v) * H)
    else:
        def delayed(v):
            return v
    u = r / np.maximum(np.abs(r), 1e-15)
    alpha, err, z = 1.0, 1.0, r
    for it in range(600):
        z = r + k * delayed(u * c)
        un = z / np.maximum(np.abs(z), 1e-15)
        if alpha < 1.0:
            un = (1.0 - alpha) * u + alpha * un
            un = un / np.maximum(np.abs(un), 1e-15)
        err = float(np.max(np.abs(un - u)))
        u = un
        if err < 1e-12:
            break
        if it == 60:
            alpha = 0.5
    return u, {"fb_iter": it + 1, "fb_converged": err < 1e-9, "fb_min_drive": float(np.min(np.abs(z)))}


# --------------------------------------------------------------------------
# envelope path
# --------------------------------------------------------------------------

def lc_sections(order, qscale=1.0):
    """Q values of the second-order sections of a Butterworth low-pass (+ odd flag)."""
    qs = sorted(-1.0 / (2 * np.cos(np.pi * (2 * k + order - 1) / (2 * order)))
                for k in range(1, order // 2 + 1))
    if qs:
        qs[-1] *= qscale
    return qs, order % 2 == 1


def lc_response(f, env):
    if env.lc_h is not None:
        return env.lc_h(np.asarray(f, float))
    qs, odd = lc_sections(env.lc_order, env.lc_qscale)
    s = 1j * np.asarray(f) / env.lc_fc
    H = np.ones_like(s)
    for q in qs:
        H = H / (s * s + s / q + 1.0)
    return H / (s + 1.0) if odd else H


def lc_delay(env):
    """Low-frequency group delay of the nominal LC filter (what the firmware compensates)."""
    if env.lc_order == 0:
        return 0.0
    if env.lc_h is not None:                       # the design's own delay, known to the firmware
        f = np.array([1.0, 2.0])
        ph = np.unwrap(np.angle(env.lc_h(f)))
        return float(-(ph[1] - ph[0]) / (2 * np.pi * (f[1] - f[0])))
    qs, odd = lc_sections(env.lc_order)
    return (sum(1.0 / q for q in qs) + (1.0 if odd else 0.0)) / (2 * np.pi * env.lc_fc)


def quantize(d, levels, order):
    """Quantise duty cycles to 1/levels with error-feedback noise shaping."""
    q = 1.0 / levels
    if order == 0:
        return np.clip(np.round(d / q) * q, 0.0, 1.0)
    out = np.empty_like(d)
    e1 = e2 = 0.0
    lim = 2 * q
    for i, v in enumerate(d):
        u = v - e1 if order == 1 else v - 2 * e1 + e2
        yq = min(max(round(u / q) * q, 0.0), 1.0)
        e2, e1 = e1, min(max(yq - u, -lim), lim)
        out[i] = yq
    return out


def pwm_wave(d, K, align):
    """Exact area of each simulation sample covered by the PWM pulse (K samples/period)."""
    i = np.arange(K)[None, :]
    on = (d * K)[:, None]
    if align == "center":
        s = (K - on) / 2
        cov = np.minimum(i + 1, s + on) - np.maximum(i, s)
    else:
        cov = on - i
    return np.clip(cov, 0.0, 1.0).ravel()


def envelope_path(Acmd_at, env, T0, N, fs):
    """Supply voltage V(t) for the command function Acmd_at(time)."""
    t = np.arange(N) / fs
    if env.mod == "ideal":
        return Acmd_at(t + env.dt_err)
    D = lc_delay(env)
    if env.mod == "dac":
        m = int(round(T0 * env.rate))
        te = np.arange(m) / env.rate
        v = interp_filter(Acmd_at(te + D + env.dt_err), N, env.rate, fs, T0).real
    elif env.mod == "pwm":
        K = int(round(fs / env.fpwm))
        P = N // K
        if P * K != N:
            raise ValueError("fpwm must divide the simulation grid")
        Tp = K / fs
        lat = Tp / 2 if env.pwm_align == "center" else Tp / 4
        tp = np.arange(P) * Tp
        if env.rate >= env.fpwm:
            a = Acmd_at(tp + D + lat + env.dt_err)
        else:
            m = int(round(T0 * env.rate))
            te = np.arange(m) / env.rate
            ae = Acmd_at(te + D + lat + env.dt_err)
            a = np.interp(tp, np.append(te, T0), np.append(ae, ae[0]))
        duty = np.clip(a / env.headroom, 0.0, 1.0)
        steps = env.fclk / env.fpwm / (2 if env.pwm_align == "center" else 1)
        dq = quantize(duty, int(round(steps)), env.shaping)
        v = pwm_wave(dq, K, env.pwm_align) * env.headroom
    else:
        raise ValueError(env.mod)
    if env.lc_order:
        v = np.fft.irfft(np.fft.rfft(v) * lc_response(np.fft.rfftfreq(N, 1.0 / fs), env), N)
    return v


# --------------------------------------------------------------------------
# full chain
# --------------------------------------------------------------------------

def simulate(sig=None, ph=None, env=None, pa=None, fs=FS, seed=0):
    sig, ph, env, pa = sig or Sig(), ph or Phase(), env or Env(), pa or PA()
    T0 = sig.T0
    N = int(round(T0 * fs))
    t = np.arange(N) / fs
    rng = np.random.default_rng(seed)
    info = {}

    k, c = baseband_coeffs(sig)
    x0 = synth(k, c, N)
    if sig.kind == "noise":
        pk = np.abs(x0).max()
        x0, c = x0 / pk, c / pk
    x = x0
    if sig.hp_amin > 0:
        k, c = hole_punch(k, c, sig)
        x = synth(k, c, N)
        x = x / np.abs(x).max()
        info["hp_min_env"] = float(np.abs(x).min())

    def x_at(tt):
        return interp_periodic(tt, x, fs)

    pd = Predistorter(pa, fb_factor(ph))

    def dphi_at(tt):
        return pd(np.abs(x_at(tt)))[1]

    if ph.kind == "ideal":
        u = np.exp(1j * (np.angle(x) + dphi_at(t)))

        def pred_at(tt):
            return np.angle(x_at(tt)) + dphi_at(tt)
    elif ph.kind == "si5351":
        u, (tau_e, Phi), inf = phase_si5351(x_at, dphi_at, x, ph, T0, N, fs, rng)
        info.update(inf)

        def pred_at(tt):
            return pl_eval(tt, tau_e, Phi, T0)
    elif ph.kind == "qse":
        u, w, r_in = phase_qse(x_at, dphi_at, ph, T0, N, fs)

        def pred_at(tt):
            return np.angle(interp_periodic(tt, w, fs))
    else:
        raise ValueError(ph.kind)

    if env.mode == "project":
        def Acmd_at(tt):
            xt = x_at(tt)
            _, dph = pd(np.abs(xt))
            # predicted PA output phase = predicted drive phase + arg c_est(V) = pred - dph
            a = np.real(xt * np.exp(-1j * (pred_at(tt) - dph)))
            return pd(np.maximum(a, 0.0))[0]
    else:
        def Acmd_at(tt):
            return pd(np.abs(x_at(tt)))[0]

    V = envelope_path(Acmd_at, env, T0, N, fs)
    if fb_factor(ph) is not None:
        u, inf = feedback_loop(r_in, pa_char(V, pa), ph, fs)
        info.update(inf)
    y = u * pa_char(V, pa)
    return Result(t, x0, x, u, V, y, info)


# --------------------------------------------------------------------------
# measurements
# --------------------------------------------------------------------------

def _db(p):
    return 10 * np.log10(np.maximum(p, 1e-30))


def twotone_metrics(res, sig, fs=FS):
    """IMD products, opposite sideband, carrier, spurs and channel powers (dBc = rel. one tone)."""
    y = res.y
    N = len(y)
    P = np.abs(np.fft.fft(y) / N) ** 2
    f = np.fft.fftfreq(N, 1.0 / fs)

    def at(fr):
        return P[int(round(fr * sig.T0)) % N]

    d = sig.f2 - sig.f1
    pt = 0.5 * (at(sig.f1) + at(sig.f2))
    m = {}
    for kk in (3, 5, 7, 9, 11, 13):
        n = (kk - 1) // 2
        lo, hi = at(sig.f1 - n * d), at(sig.f2 + n * d)
        m[f"imd{kk}"] = _db(max(lo, hi) / pt)
        m[f"imd{kk}_lo"], m[f"imd{kk}_hi"] = _db(lo / pt), _db(hi / pt)
    m["imd_high"] = max(m[f"imd{kk}"] for kk in (9, 11, 13))
    m["opp_sb"] = _db(max(at(-sig.f1), at(-sig.f2)) / pt)
    m["carrier"] = _db(at(0.0) / pt)
    fc = 0.5 * (sig.f1 + sig.f2)
    m["spur20k"] = _db(P[np.abs(f - fc) > 20e3].max() / pt)
    m["worst_out"] = _db(P[(f < 0) | (f > 3000)].max() / pt)   # strongest line outside the channel

    def band(a, b):
        return P[(f >= a) & (f < b)].sum()

    m["acp_lo"] = _db(band(-3000, 0) / (2 * pt))
    m["acp_hi"] = _db(band(3000, 6000) / (2 * pt))
    m["oob"] = _db((P.sum() - band(0, 3000)) / (2 * pt))
    m.update(evm(res, fs))
    return m


def noise_metrics(res, sig, fs=FS):
    """Channel powers of the speech-like signal relative to the wanted channel (dB)."""
    N = len(res.y)
    P = np.abs(np.fft.fft(res.y) / N) ** 2
    f = np.fft.fftfreq(N, 1.0 / fs)

    def band(a, b):
        return P[(f >= a) & (f < b)].sum()

    pw = band(0, 3000)
    m = {"acp_lo": _db(band(-3000, 0) / pw), "acp_hi": _db(band(3000, 6000) / pw),
         "acp_lo2": _db(band(-6000, -3000) / pw), "acp_hi2": _db(band(6000, 9000) / pw),
         "far20k": _db((P[np.abs(f - 1500) > 20e3]).max() / pw),
         "oob": _db((P.sum() - pw) / pw)}
    m.update(evm(res, fs))
    return m


def evm(res, fs=FS):
    """Error vector against the original signal after the best complex gain.

    evm_in : error power inside 0..3 kHz / signal power (affects own audio only)
    evm_all: total error power / signal power
    """
    x0, y = res.x0, res.y
    g = np.vdot(x0, y) / np.vdot(x0, x0)
    e = y - g * x0
    N = len(y)
    E = np.abs(np.fft.fft(e)) ** 2
    f = np.fft.fftfreq(N, 1.0 / fs)
    inb = (f >= 0) & (f < 3000)
    ps = np.sum(np.abs(g * x0) ** 2) * N
    return {"evm_in": _db(E[inb].sum() / ps), "evm_all": _db(E.sum() / ps)}


def spectrum_db(res, ref=None, fs=FS):
    """Frequency axis [Hz] and line power [dB] (relative to ref, default: strongest line)."""
    N = len(res.y)
    P = np.abs(np.fft.fftshift(np.fft.fft(res.y)) / N) ** 2
    f = np.fft.fftshift(np.fft.fftfreq(N, 1.0 / fs))
    return f, _db(P / (ref if ref is not None else P.max()))
