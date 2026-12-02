# SPDX-License-Identifier: MIT
# Copyright (c) 2026 OpenShortWave contributors
"""Analysis of the Si5351 quick test (firmware/si5351-quicktest).

The firmware plays a precomputed schedule of Si5351 frequency updates over I2C
and samples CLK0 (and optionally SCL) with a PIO state machine at the system
clock. This module turns those 1-bit samples into the phase of CLK0, compares
it with the phase the schedule commanded and derives what the polar
transmitter needs to know:

  * delay and settling of a frequency update (steps pattern),
  * whether the Si5351 applies a multi-byte update at once or byte by byte,
  * the phase error over a two-tone period and the IMD it would cause.

Time base: seconds from the start of the capture, which is step 0 of the I2C
waveform (start of the first transfer of the period). The firmware computes
targets in "schedule time" t = w + origin * step_s.

No hardware access and no plotting here, so the tests run anywhere.
"""
from __future__ import annotations

from fractions import Fraction

import numpy as np

TWO_PI = 2.0 * np.pi
C_MAX = 1048575            # MultiSynth denominator used for all updates
XFER_DATA0 = 137           # waveform steps from transfer start to the ACK of data byte 0
XFER_PER_BYTE = 45         # waveform steps per byte (9 bits x 5 steps)


def db(p):
    return float(10 * np.log10(np.maximum(p, 1e-30)))


# --------------------------------------------------------------------------
# captures
# --------------------------------------------------------------------------

def unpack(raw, bits):
    """Samples of a capture as uint8 arrays (clk0, scl); scl is None for 1-bit captures.

    Sample k sits at bit k of the little-endian 32-bit word stream; in 2-bit
    captures bit 2k is SCL (GP3) and bit 2k+1 is CLK0 (GP4)."""
    b = np.unpackbits(np.frombuffer(raw, np.uint8), bitorder="little")
    if bits == 1:
        return b, None
    if bits == 2:
        return b[1::2], b[0::2]
    raise ValueError("bits must be 1 or 2")


def pack(clk0, scl=None):
    """Inverse of unpack, for synthetic captures."""
    if scl is None:
        b = np.asarray(clk0, np.uint8)
    else:
        b = np.empty(2 * len(clk0), np.uint8)
        b[0::2] = scl
        b[1::2] = clk0
    if len(b) % 32:
        raise ValueError("a capture holds whole 32-bit words")
    return np.packbits(b, bitorder="little").tobytes()


# --------------------------------------------------------------------------
# Si5351 registers (same arithmetic as src/si5351_regs.c)
# --------------------------------------------------------------------------

def si_regs(a, b, c=C_MAX):
    """The 8 MultiSynth registers of a + b/c as the firmware writes them (R = 1, no DIVBY4)."""
    fl = (128 * b) // c
    p1, p2, p3 = 128 * a + fl - 512, 128 * b - c * fl, c
    return bytes([(p3 >> 8) & 255, p3 & 255, (p1 >> 16) & 3, (p1 >> 8) & 255, p1 & 255,
                  ((p3 >> 12) & 0xF0) | ((p2 >> 16) & 0x0F), (p2 >> 8) & 255, p2 & 255])


def si_ratio(r):
    """a + b/c from 8 MultiSynth registers."""
    p1 = ((r[2] & 3) << 16) | (r[3] << 8) | r[4]
    p2 = ((r[5] & 15) << 16) | (r[6] << 8) | r[7]
    p3 = ((r[5] >> 4) << 16) | (r[0] << 8) | r[1]
    return (p1 + 512 + p2 / p3) / 128.0


# --------------------------------------------------------------------------
# schedule and commanded phase
# --------------------------------------------------------------------------

class PwPhase:
    """Periodic phase of a piecewise constant frequency.

    f[k] (offset from the carrier, Hz) holds from s[k] to s[k+1], cyclically
    with period P. The phase is anchored so that phase(s_ref) = phi_ref."""

    def __init__(self, s, f, P, s_ref, phi_ref):
        o = np.argsort(s, kind="stable")
        self.s, self.f, self.P = np.asarray(s, float)[o], np.asarray(f, float)[o], float(P)
        seg = np.diff(np.append(self.s, self.s[0] + self.P))
        self.p = np.concatenate([[0.0], np.cumsum(TWO_PI * self.f * seg)])
        self.delta = float(self.p[-1])          # phase advance over one period
        self.c = 0.0
        self.c = float(phi_ref - self(s_ref))

    def _seg(self, t):
        t = np.asarray(t, float)
        m = np.floor((t - self.s[0]) / self.P)
        u = t - m * self.P
        k = np.clip(np.searchsorted(self.s, u, side="right") - 1, 0, len(self.s) - 1)
        return m, u, k

    def __call__(self, t):
        m, u, k = self._seg(t)
        return self.c + m * self.delta + self.p[k] + TWO_PI * self.f[k] * (u - self.s[k])

    def freq(self, t):
        return self.f[self._seg(t)[2]]


class Schedule:
    """A schedule as the firmware reports it (JSON object of type "sched")."""

    def __init__(self, d):
        self.d = d
        self.f_sys = float(d["f_sys"])
        self.clkdiv = int(d["clkdiv"])
        self.step_s = self.clkdiv / self.f_sys
        self.period_steps = int(d["period_steps"])
        self.P = self.period_steps * self.step_s
        self.origin = int(d["origin"])
        self.pattern = d["pattern"]
        self.plan = d["plan"]
        u = np.array(d["updates"], float)
        self.commit = u[:, 0].astype(np.int64)
        self.start = u[:, 1].astype(np.int64)
        self.first_reg = u[:, 2].astype(int)
        self.ndata = u[:, 3].astype(int)
        self.b = u[:, 4].astype(np.int64)
        self.f_off = u[:, 5]
        self.phi = u[:, 6]
        self.t_commit = self.commit * self.step_s

    def sched_time(self, w):
        return np.asarray(w, float) + self.origin * self.step_s

    def ideal(self, w):
        """Ideal complex baseband (peak 1) of the test signal at capture times w."""
        tt = self.sched_time(w) + self.d["toff_s"]
        if self.pattern == "twotone":
            return 0.5 * (np.exp(1j * TWO_PI * self.d["f1"] * tt) + np.exp(1j * TWO_PI * self.d["f2"] * tt))
        if self.pattern == "fm":
            return np.exp(1j * self.d["beta"] * np.sin(TWO_PI * self.d["fm"] * tt))
        raise ValueError("no ideal signal for pattern " + self.pattern)

    def regs(self, b):
        a = self.plan["pll"][0] if self.plan["target"] == "pll" else self.plan["ms"][0]
        return si_regs(int(a), int(b))

    def freq_of_regs(self, r):
        if self.plan["target"] == "pll":
            return self.plan["xtal"] * si_ratio(r) / self.plan["ms"][0]
        return self.plan["vco"] / si_ratio(r)

    def byte_events(self):
        """(time, frequency offset) after every single data byte, if each byte took effect at its ACK."""
        base = self.plan["base"]
        f0 = self.plan["f0"]
        cur = bytearray(self.regs(self.b[-1]))      # registers before update 0 = after the last one
        ts, fs = [], []
        for i in range(len(self.b)):
            new = self.regs(self.b[i])
            k0 = self.first_reg[i] - base
            if bytes(cur[:k0]) != new[:k0]:
                raise ValueError(f"update {i} leaves changed registers unwritten")
            for j in range(self.ndata[i]):
                cur[k0 + j] = new[k0 + j]
                ts.append((self.start[i] + XFER_DATA0 + XFER_PER_BYTE * j) * self.step_s)
                fs.append(self.freq_of_regs(cur) - f0)
        return np.array(ts), np.array(fs)

    def phase_model(self, kind="atomic"):
        """Commanded phase. 'atomic': every update takes effect at its commit point (SCL falling
        edge after the last ACK). 'bytewise': every data byte takes effect at its own ACK."""
        if kind == "atomic":
            s, f = self.t_commit, self.f_off
        elif kind == "bytewise":
            s, f = self.byte_events()
        else:
            raise ValueError(kind)
        return PwPhase(s, f, self.P, self.t_commit[0], self.phi[0])

    def scl_low(self):
        """1 where the waveform drives SCL low, per waveform step of one period."""
        low = np.zeros(self.period_steps, np.uint8)
        for st, nd in zip(self.start, self.ndata):
            seq = np.array([0, 0, 1] + [1, 1, 0, 0, 1] * (9 * (2 + nd)) + [1, 1, 0, 0], np.uint8)
            low[(st + np.arange(len(seq))) % self.period_steps] = seq
        return low


# --------------------------------------------------------------------------
# phase meter
# --------------------------------------------------------------------------

def carrier_window(f0, fs, max_den=4000):
    """Boxcar length that spans a whole number of carrier cycles with every sampling phase
    equally often (the denominator of f0/fs); there the aliases of all harmonics of the
    1-bit square wave cancel. 14.2 MHz at 150 MS/s: 750 samples = 5 us."""
    return Fraction(f0 / fs).limit_denominator(max_den).denominator


def pick_dec(samples_per_period, fs, target_rate=6e6):
    """Decimation that divides the period and gives about target_rate."""
    best = None
    for d in range(1, 200):
        if samples_per_period % d == 0 and fs / d >= target_rate * 0.6:
            best = d
    if best is None:
        raise ValueError("no decimation divides the period")
    return best


def demod(clk, fs, f0, win, dec):
    """Complex baseband of the 1-bit carrier: mix with f0, boxcar over win samples,
    keep every dec-th window. Returns centre times and values (|z| = 2/pi for a clean
    square wave)."""
    n = np.arange(len(clk), dtype=np.float64)
    x = (2.0 * clk - 1.0) * np.exp(-1j * TWO_PI * np.mod(f0 / fs * n, 1.0))
    c = np.concatenate([[0.0], np.cumsum(x)])
    k = np.arange((len(clk) - win) // dec + 1) * dec
    return (k + (win - 1) / 2) / fs, (c[k + win] - c[k]) / win


def boxcar_response(f, win, fs):
    x = np.pi * np.asarray(f, float) / fs
    s = np.sin(x)
    small = np.abs(s) < 1e-12
    return np.where(small, 1.0, np.sin(win * x) / (win * np.where(small, 1.0, s)))


def golden(fun, a, b, tol):
    g = (np.sqrt(5.0) - 1.0) / 2.0
    c, d = b - g * (b - a), a + g * (b - a)
    fc, fd = fun(c), fun(d)
    while b - a > tol:
        if fc < fd:
            b, d, fd = d, c, fc
            c = b - g * (b - a)
            fc = fun(c)
        else:
            a, c, fc = c, d, fd
            d = a + g * (b - a)
            fd = fun(d)
    return 0.5 * (a + b)


def nelder_mead(fun, x0, step, iters=300):
    pts = [np.array(x0, float)]
    for i in range(len(x0)):
        p = np.array(x0, float)
        p[i] += step[i]
        pts.append(p)
    val = [fun(p) for p in pts]
    for _ in range(iters):
        o = np.argsort(val)
        pts, val = [pts[i] for i in o], [val[i] for i in o]
        if val[-1] - val[0] <= 1e-12 * max(abs(val[0]), 1e-30):
            break
        cen = np.mean(pts[:-1], axis=0)
        xr = 2 * cen - pts[-1]
        fr = fun(xr)
        if fr < val[0]:
            xe = 3 * cen - 2 * pts[-1]
            fe = fun(xe)
            pts[-1], val[-1] = (xe, fe) if fe < fr else (xr, fr)
        elif fr < val[-2]:
            pts[-1], val[-1] = xr, fr
        else:
            xc = 0.5 * (cen + pts[-1])
            fc = fun(xc)
            if fc < val[-1]:
                pts[-1], val[-1] = xc, fc
            else:
                for i in range(1, len(pts)):
                    pts[i] = 0.5 * (pts[0] + pts[i])
                    val[i] = fun(pts[i])
    return pts[int(np.argmin(val))]


class PhaseFit:
    """Measured phase against a commanded phase passed through the meter:

        phi_meas(t) = Boxcar * Lag_T * Delay_tau {phi_cmd}(t) + 2 pi df t + phi0

    tau: delay, T: first-order lag (PLL settling), df: carrier offset of the
    crystals, phi0: phase offset. Filters act on the periodic part of the
    commanded phase in the frequency domain."""

    def __init__(self, t, phi, model, fs, win, dec):
        N = int(round(model.P * fs / dec))
        K = min(len(t), N)
        self.t, self.phi, self.model, self.K = t[:K], phi[:K], model, K
        tg = np.arange(N) * dec / fs
        self.c = (win - 1) / (2 * fs)
        if np.abs(self.t - (tg[:K] + self.c)).max() > 1e-12:
            raise ValueError("measured samples are not on the meter grid")
        self.Ph = np.fft.fft(model(tg) - model.delta * tg / model.P)
        self.fr = np.fft.fftfreq(N, dec / fs)
        self.B = boxcar_response(self.fr, win, fs)
        A = np.column_stack([TWO_PI * self.t, np.ones(K)])
        self.A, self.Ai = A, np.linalg.pinv(A)

    def predict(self, tau, T=0.0):
        H = self.B * np.exp(-1j * TWO_PI * self.fr * (tau - self.c)) / (1 + 1j * TWO_PI * self.fr * T)
        m = np.fft.ifft(self.Ph * H).real[:self.K]
        return m + self.model.delta * (self.t - tau - T) / self.model.P

    def solve(self, tau, T=0.0):
        r = self.phi - self.predict(tau, T)
        coef = self.Ai @ r
        res = r - self.A @ coef
        return float(np.sqrt(np.mean(res ** 2))), coef, res

    def fit(self, lag=False, tau_range=(-20e-6, 80e-6)):
        taus = np.arange(tau_range[0], tau_range[1], 0.5e-6)
        tau = taus[int(np.argmin([self.solve(x)[0] for x in taus]))]
        tau = golden(lambda x: self.solve(x)[0], tau - 0.6e-6, tau + 0.6e-6, 1e-10)
        T = 0.0
        if lag:
            best = (self.solve(tau)[0], tau, 0.0)
            for T0 in (0.25e-6, 0.5e-6, 1e-6, 2e-6, 4e-6, 8e-6, 16e-6):
                ta = golden(lambda x: self.solve(x, T0)[0], tau - T0 - 2e-6, tau + 1e-6, 1e-9)
                cost = self.solve(ta, T0)[0]
                if cost < best[0]:
                    best = (cost, ta, T0)
            _, tau, T = best
            p = nelder_mead(lambda q: self.solve(q[0], abs(q[1]))[0], [tau, T],
                            [0.2e-6, max(0.3 * T, 0.1e-6)])
            tau, T = float(p[0]), float(abs(p[1]))
        rms, coef, res = self.solve(tau, T)
        return {"tau": float(tau), "T": float(T), "df": float(coef[0]), "phi0": float(coef[1]),
                "rms": rms, "res": res}


# --------------------------------------------------------------------------
# metrics
# --------------------------------------------------------------------------

def tone_metrics(y, P, f1, f2, fs):
    """Two-tone products in dBc relative to one tone, as sim/polar/polarsim.py counts them."""
    N = len(y)
    Pw = np.abs(np.fft.fft(y) / N) ** 2
    f = np.fft.fftfreq(N, 1.0 / fs)

    def at(fr):
        return Pw[int(round(fr * P)) % N]

    d = f2 - f1
    pt = 0.5 * (at(f1) + at(f2))
    m = {}
    for kk in (3, 5, 7, 9):
        n = (kk - 1) // 2
        lo, hi = at(f1 - n * d), at(f2 + n * d)
        m[f"imd{kk}"] = db(max(lo, hi) / pt)
        m[f"imd{kk}_lo"], m[f"imd{kk}_hi"] = db(lo / pt), db(hi / pt)
    out = ((f < 0) | (f > 3000)) & (np.abs(f) <= 50e3)
    m["worst_50k"] = db(Pw[out].max() / pt)

    def band(a, b):
        return Pw[(f >= a) & (f < b)].sum()

    m["acp_lo"] = db(band(-3000, 0) / (2 * pt))
    m["acp_hi"] = db(band(3000, 6000) / (2 * pt))
    return m


def power_mean(runs):
    """Power mean and maximum over runs (as sim/polar/study.py averages signal positions)."""
    out = {}
    for k in runs[0]:
        v = np.array([r[k] for r in runs], float)
        out[k] = float(10 * np.log10(np.mean(10 ** (v / 10))))
        out[k + "_max"] = float(v.max())
    return out


def _closed(phi, delta, t, P):
    """Remove the part of the period's phase advance that is not a whole turn."""
    eps = delta - TWO_PI * np.round(delta / TWO_PI)
    return phi - eps * t / P


# --------------------------------------------------------------------------
# analyses
# --------------------------------------------------------------------------

def meter(raw, s, bits, capdiv=1):
    """Demodulate a capture of one period: returns fs, win, dec, t, z, phase, scl samples."""
    clk, scl = unpack(raw, bits)
    fs = s.f_sys / capdiv
    spp = int(round(s.P * fs))
    if len(clk) < spp:
        raise ValueError(f"capture holds {len(clk)} samples, one period needs {spp}")
    clk = clk[:spp]
    scl = None if scl is None else scl[:spp]
    win = carrier_window(s.plan["f0"], fs)
    dec = pick_dec(spp, fs)
    t, z = demod(clk, fs, s.plan["f0"], win, dec)
    return {"fs": fs, "win": win, "dec": dec, "t": t, "z": z, "phi": np.unwrap(np.angle(z)),
            "amp": float(np.median(np.abs(z))), "scl": scl}


def scl_timing(scl, s, fs):
    """Delays of the SCL edges seen by the sampler against the waveform steps (samples)."""
    low = s.scl_low().astype(np.int8)
    per = s.clkdiv * fs / s.f_sys                 # samples per waveform step
    d = np.diff(np.append(low, low[0]))
    rel_steps = np.nonzero(d == -1)[0] + 1        # SCL released (rising edge expected)
    pull_steps = np.nonzero(d == 1)[0] + 1        # SCL pulled low (falling edge expected)
    n = len(scl)

    def delays(steps, level):
        out = []
        for st in steps:
            k0 = int(round(st * per))
            seg = scl[k0:min(k0 + int(per * 2), n)]
            hit = np.nonzero(seg == level)[0]
            out.append(hit[0] if len(hit) else np.nan)
        return np.array(out, float)

    rise, fall = delays(rel_steps, 1), delays(pull_steps, 0)
    commit_idx = np.round(s.commit * per).astype(np.int64)
    cfall = []
    for k0 in commit_idx:
        seg = scl[k0:min(k0 + int(per * 2), n)]
        hit = np.nonzero(seg == 0)[0]
        cfall.append(hit[0] if len(hit) else np.nan)
    return {"rise_med": float(np.nanmedian(rise)), "rise_max": float(np.nanmax(rise)),
            "rise_missing": int(np.isnan(rise).sum()), "fall_med": float(np.nanmedian(fall)),
            "fall_max": float(np.nanmax(fall)), "commit_fall_med": float(np.nanmedian(cfall)),
            "n_edges": int(len(rise) + len(fall)), "samples_per_step": per}


def step_response(m, s, fit, rel=None):
    """Equivalent-time average of the normalised frequency step response around the commits.

    Returns the relative time grid (s from the commit) and the measured response
    (0 = old frequency, 1 = new frequency), as seen through the meter's boxcar."""
    if rel is None:
        rel = np.arange(-15e-6, 60e-6, 0.1e-6)
    t, phi = m["t"], m["phi"] - TWO_PI * fit["df"] * m["t"] - fit["phi0"]
    model = s.phase_model("atomic")
    acc, cnt = np.zeros_like(rel), 0
    for i in range(len(s.t_commit)):
        ti = s.t_commit[i]
        fprev = s.f_off[i - 1]
        dfi = s.f_off[i] - fprev
        if abs(dfi) < 1.0 or ti + rel[0] < t[0] or ti + rel[-1] > t[-1]:
            continue
        ref = model(ti) + TWO_PI * fprev * rel          # previous frequency continued
        g = (np.interp(ti + rel, t, phi) - ref) / (TWO_PI * dfi)
        acc += g
        cnt += 1
    if cnt == 0:
        raise ValueError("no usable steps in the capture")
    g = acc / cnt
    return rel, smooth(np.gradient(g, rel)), cnt


def smooth(x, n=10):
    """Moving average over n points (1 us on the 0.1 us grid of the step response)."""
    k = np.ones(n) / n
    return np.convolve(np.pad(x, (n // 2, n - 1 - n // 2), mode="edge"), k, mode="valid")


def model_step(rel, tau, T, win, fs):
    """Normalised frequency step response of delay tau and lag T, seen through the boxcar."""
    dt = 0.01e-6
    tt = np.arange(rel[0] - 10e-6, rel[-1] + 10e-6, dt)
    x = tt - tau
    r = np.where(x > 0, 1.0 - (np.exp(-np.maximum(x, 0) / T) if T > 0 else 0.0), 0.0)
    n = max(int(round(win / fs / dt)), 1)
    k = np.ones(n) / n
    rb = np.convolve(r, k, mode="same")
    return np.interp(rel, tt, rb)


def analyse_steps(raw, sched_d, bits=2, capdiv=1, rel=None, kind="atomic"):
    """Steps pattern: delay and settling of an update, SCL timing. `kind` is the update
    model the step response is reported for (decided from the streams: there the byte
    counts vary, here a byte-wise update looks almost like a slightly later one)."""
    s = Schedule(sched_d)
    m = meter(raw, s, bits, capdiv)
    out = {"amp": m["amp"], "win": m["win"], "dec": m["dec"], "fs": m["fs"]}
    if m["amp"] < 0.3:
        out["error"] = "no carrier on CLK0 (GP4)"
        return out
    fits = {}
    for mk in ("atomic", "bytewise"):
        pf = PhaseFit(m["t"], m["phi"], s.phase_model(mk), m["fs"], m["win"], m["dec"])
        f = pf.fit(lag=True, tau_range=(-60e-6, 80e-6))
        f.pop("res")
        fits[mk] = f
    out["fits"] = fits
    out["kind"] = kind
    out["model"] = min(fits, key=lambda k: fits[k]["rms"])
    if m["scl"] is not None:
        out["scl"] = scl_timing(m["scl"], s, m["fs"])
    best = fits[kind]
    rel, resp, cnt = step_response(m, s, best, rel)
    out["step"] = {"rel": rel, "measured": resp, "count": cnt,
                   "ideal": smooth(model_step(rel, 0.0, 0.0, m["win"], m["fs"])),
                   "model": smooth(model_step(rel, best["tau"], best["T"], m["win"], m["fs"]))}
    return out


def analyse_stream(raw, sched_d, bits=1, capdiv=1):
    """Two-tone stream: fit, phase error and IMD (commanded, byte-by-byte prediction, measured)."""
    s = Schedule(sched_d)
    m = meter(raw, s, bits, capdiv)
    out = {"amp": m["amp"], "win": m["win"], "dec": m["dec"], "fs": m["fs"]}
    if m["amp"] < 0.3:
        out["error"] = "no carrier on CLK0 (GP4)"
        return out
    model = s.phase_model("atomic")
    pf = PhaseFit(m["t"], m["phi"], model, m["fs"], m["win"], m["dec"])
    fit = pf.fit(lag=False)
    lag = pf.fit(lag=True)
    pb = PhaseFit(m["t"], m["phi"], s.phase_model("bytewise"), m["fs"], m["win"], m["dec"])
    fitb = pb.fit(lag=True)
    e = fit.pop("res")
    lag.pop("res")
    fitb.pop("res")
    out.update({"fit": fit, "fit_lag": lag, "fit_bytewise": fitb})

    # one period on the meter grid; the envelope sits where the commanded phase is,
    # the measured phase is moved by the fitted delay (the transmitter calibrates it out)
    fs_g = m["fs"] / m["dec"]
    N = int(round(s.P * fs_g))
    tg = np.arange(N) / fs_g
    x = s.ideal(tg)
    A = np.abs(x)
    pc = _closed(model(tg), model.delta, tg, s.P)
    e_at = np.interp(np.mod(tg + fit["tau"], s.P), np.mod(pf.t, s.P), e, period=s.P)
    mb = s.phase_model("bytewise")
    dbw = align_delay(mb, model, tg)          # byte-wise phase, envelope calibrated to it
    pbw = _closed(mb(tg + dbw), mb.delta, tg, s.P)
    proj = np.maximum(np.real(x * np.exp(-1j * pc)), 0.0)
    f1, f2 = s.d["f1"], s.d["f2"]
    met = {}
    for name, amp, ph in (("cmd", A, pc), ("meas", A, pc + e_at), ("bytewise", A, pbw),
                          ("cmd_proj", proj, pc), ("meas_proj", proj, pc + e_at),
                          ("bytewise_proj", proj, pbw)):
        met[name] = tone_metrics(amp * np.exp(1j * ph), s.P, f1, f2, fs_g)
    out["metrics"] = met
    out["err_rms"] = float(np.sqrt(np.mean(e ** 2)))
    E = np.fft.fft(e_at)
    E[np.abs(np.fft.fftfreq(N, 1 / fs_g)) > 20e3] = 0          # meter noise lies above 20 kHz
    out["trace"] = {"t": tg, "err": e_at, "err_lp": np.fft.ifft(E).real, "env": A}
    return out


def align_delay(ph_a, ph_b, tg):
    """Delay d for which ph_a(t + d) matches ph_b(t) best (least squares, offset and slope free);
    what the transmitter's envelope delay calibration does for a phase path ph_a."""
    A = np.column_stack([tg, np.ones_like(tg)])
    Ai = np.linalg.pinv(A)
    pb = ph_b(tg)

    def cost(d):
        r = ph_a(tg + d) - pb
        return float(np.mean((r - A @ (Ai @ r)) ** 2))

    ds = np.arange(-60e-6, 60e-6, 1e-6)
    d0 = ds[int(np.argmin([cost(x) for x in ds]))]
    return golden(cost, d0 - 1.2e-6, d0 + 1.2e-6, 1e-9)


def boundary_step(plan, cross=True, size=0.3):
    """Carrier and step for the byte-order test, both `size` of a P1 interval large.

    cross=True: the step crosses a boundary of the integer part P1 of the updated
    MultiSynth (from 0.15 before to 0.15 after it). An Si5351 that applies every byte
    as it arrives overshoots there by about 0.7 of an interval for one byte time,
    which the fit sees as an update about 20 us early. cross=False: the same step
    inside one P1 interval, where the byte order hardly matters (the reference).
    Returns (f_init, df) for 'init f=f_init' and 'steps df=df'."""
    a = plan["pll"][0] if plan["target"] == "pll" else plan["ms"][0]

    def freq(b):
        r = a + b / C_MAX
        return plan["xtal"] * r / plan["ms"][0] if plan["target"] == "pll" else plan["vco"] / r

    sgn = 1 if plan["lsb_hz"] > 0 else -1          # direction of b for a rising frequency
    j = int(np.floor(128 * plan["b0"] / C_MAX)) + (1 if sgn > 0 else 0)
    bj = int(np.ceil(j * C_MAX / 128))
    iv = C_MAX / 128.0
    if cross:
        b_lo, b_hi = bj - sgn * round(0.5 * size * iv), bj + sgn * round(0.5 * size * iv)
    else:
        b_lo, b_hi = bj - sgn * round((0.5 + 0.5 * size) * iv), bj - sgn * round((0.5 - 0.5 * size) * iv)
    return freq(b_lo), freq(b_hi) - freq(b_lo)


def byte_order_verdict(inside, across):
    """Atomic or byte-wise, from the steps analyses inside one P1 interval and across a boundary.

    Compares effective delays (delay + lag; the split between the two is weakly determined
    behind the 5 us meter window, their sum is not). Byte-wise if the step across the
    boundary looks more than 5 us earlier, if it fits much worse, or if CLK0 moves before
    the last byte has arrived (impossible for an update applied at once)."""
    a, b = inside["fits"]["atomic"], across["fits"]["atomic"]
    ea, eb = a["tau"] + a["T"], b["tau"] + b["T"]
    worse = b["rms"] / max(a["rms"], 1e-9)
    verdict = "bytewise" if (ea - eb > 5e-6 or worse > 3.0 or ea < -3e-6) else "atomic"
    return {"verdict": verdict, "tau_inside": ea, "tau_across": eb, "shift": ea - eb,
            "rms_inside": a["rms"], "rms_across": b["rms"]}


def commanded_metrics(sched_d, fs_g=6e6):
    """IMD of the commanded phase alone (no hardware): what the simulation predicts for
    this schedule, atomic and with byte-by-byte application, with and without projection."""
    s = Schedule(sched_d)
    N = int(round(s.P * fs_g))
    tg = np.arange(N) / fs_g
    x = s.ideal(tg)
    A = np.abs(x)
    out = {}
    ma = s.phase_model("atomic")
    pc = _closed(ma(tg), ma.delta, tg, s.P)
    proj = np.maximum(np.real(x * np.exp(-1j * pc)), 0.0)
    for kind in ("atomic", "bytewise"):
        mdl = s.phase_model(kind)
        d = 0.0 if kind == "atomic" else align_delay(mdl, ma, tg)
        ph = _closed(mdl(tg + d), mdl.delta, tg, s.P)
        out[kind] = tone_metrics(A * np.exp(1j * ph), s.P, s.d["f1"], s.d["f2"], fs_g)
        out[kind + "_proj"] = tone_metrics(proj * np.exp(1j * ph), s.P, s.d["f1"], s.d["f2"], fs_g)
    return out


# --------------------------------------------------------------------------
# synthetic captures (tests and the demo report)
# --------------------------------------------------------------------------

def lagged(phase_fn, P, t, T):
    """phase_fn(t) through a first-order lag T (periodic steady state), on the uniform grid t."""
    ph = phase_fn(t)
    if T <= 0:
        return ph
    n = len(t)
    delta = phase_fn(t[0] + P) - phase_fn(t[0])
    ramp = delta * (t - t[0]) / P
    f = np.fft.rfftfreq(n, t[1] - t[0])
    per = np.fft.irfft(np.fft.rfft(ph - ramp) / (1 + 1j * TWO_PI * f * T), n)
    return per + delta * (t - t[0] - T) / P


def synth_capture(sched_d, kind="atomic", tau=2e-6, T=0.0, df=0.0, phi0=0.0, bits=1,
                  scl_rise=0, scl_fall=0, noise_rad=0.0, seed=0):
    """1-bit samples of CLK0 (and SCL) for one period, as the firmware would capture them
    from an Si5351 that follows the schedule with delay tau and lag T."""
    s = Schedule(sched_d)
    fs = s.f_sys
    n = int(round(s.P * fs))
    t = np.arange(n) / fs
    model = s.phase_model(kind)
    ph = lagged(lambda x: model(x - tau), s.P, t, T) + TWO_PI * df * t + phi0
    if noise_rad > 0:
        ph = ph + np.random.default_rng(seed).normal(0.0, noise_rad, n)
    cyc = np.mod(s.plan["f0"] / fs * np.arange(n, dtype=np.float64), 1.0) + ph / TWO_PI
    clk = (np.mod(cyc, 1.0) < 0.5).astype(np.uint8)
    if bits == 1:
        return pack(clk)
    low = np.repeat(s.scl_low(), s.clkdiv)[:n]
    scl = np.ones(n, np.uint8)
    # falling edges arrive scl_fall samples late, rising edges scl_rise samples late
    lo_f = np.roll(low, scl_fall)
    lo_r = np.roll(low, scl_rise)
    scl[(lo_f == 1) | (lo_r == 1)] = 0
    return pack(clk, scl)
