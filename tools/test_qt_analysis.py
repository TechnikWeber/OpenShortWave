# SPDX-License-Identifier: MIT
# Copyright (c) 2026 OpenShortWave contributors
"""Tests of the quick-test analysis with synthetic captures.

The schedules come from the firmware's own C code (PC build), so these tests
also check that firmware, analysis and simulation agree.

Needs:  make -C firmware/si5351-quicktest/test
Run:    python tools/test_qt_analysis.py   (exit code 1 on failure)
"""
import json
import pathlib
import subprocess
import sys
import tempfile

import numpy as np

import qt_analysis as qa

ROOT = pathlib.Path(__file__).resolve().parents[1]
DUMP = ROOT / "firmware" / "si5351-quicktest" / "test" / "sched_dump"
FAILED = []


def check(name, ok, detail=""):
    print(f"[{'ok' if ok else 'FAIL'}] {name}  {detail}")
    if not ok:
        FAILED.append(name)


def sched(*args):
    out = subprocess.run([str(DUMP), *args], capture_output=True, text=True, check=True).stdout
    lines = [json.loads(x) for x in out.splitlines() if x.startswith("{")]
    return lines[1]


def test_bit_order():
    raw = np.array([0x00000001, 0x80000000], "<u4").tobytes()
    clk, _ = qa.unpack(raw, 1)
    check("1-bit: sample 0 is bit 0, sample 63 is bit 31 of word 1",
          clk[0] == 1 and clk[63] == 1 and clk.sum() == 2)
    clk, scl = qa.unpack(np.array([0b0110], "<u4").tobytes(), 2)
    check("2-bit: bit 2k is SCL, bit 2k+1 is CLK0", scl[0] == 0 and clk[0] == 1 and scl[1] == 1 and clk[1] == 0)
    rng = np.random.default_rng(1)
    a, b = rng.integers(0, 2, 640, np.uint8), rng.integers(0, 2, 640, np.uint8)
    c2, s2 = qa.unpack(qa.pack(a, b), 2)
    check("pack and unpack are inverse", np.array_equal(a, c2) and np.array_equal(b, s2))


def test_registers_and_waveform_match_firmware():
    for target in ("pll", "ms"):
        d = sched("pattern=twotone", "rate=16000", f"target={target}")
        s = qa.Schedule(d)
        check(f"{target}: registers of the last update = firmware's init_regs",
              list(s.regs(s.b[-1])) == d["init_regs"])
        err = max(abs(s.freq_of_regs(s.regs(b)) - s.plan["f0"] - f) for b, f in zip(s.b, s.f_off))
        check(f"{target}: frequency from the registers = firmware's offsets", err < 1e-6, f"{err:.1e} Hz")
        tb, fb = s.byte_events()
        last = np.cumsum(s.ndata) - 1
        check(f"{target}: last byte of every update = atomic commit",
              np.allclose(tb[last], s.t_commit) and np.allclose(fb[last], s.f_off, atol=1e-5))
    with tempfile.TemporaryDirectory() as td:
        wf = pathlib.Path(td) / "wave.bin"
        out = subprocess.run([str(DUMP), "pattern=twotone", "rate=16000", "timing=nullsync",
                              f"wave={wf}"], capture_output=True, text=True, check=True).stdout
        d = [json.loads(x) for x in out.splitlines() if x.startswith("{")][1]
        w = np.fromfile(wf, "<u4")
    st = np.unpackbits(w.view(np.uint8), bitorder="little")
    scl_low = st[1::2][:d["period_steps"]]
    check("SCL of the analysis = SCL of the firmware waveform",
          np.array_equal(scl_low, qa.Schedule(d).scl_low()))


def test_meter_constant_carrier():
    fs, f0, n = 150e6, 14.2e6, 1500000
    t = np.arange(n) / fs
    clk = (np.mod((f0 + 1234.5) * t + 0.3, 1.0) < 0.5).astype(np.uint8)
    win = qa.carrier_window(f0, fs)
    tt, z = qa.demod(clk, fs, f0, win, 25)
    ph = np.unwrap(np.angle(z))
    p = np.polyfit(tt, ph, 1)
    res = ph - np.polyval(p, tt)
    check("meter window for 14.2 MHz at 150 MS/s is 750 samples", win == 750)
    check("meter: frequency of a constant carrier", abs(p[0] / qa.TWO_PI - 1234.5) < 0.01,
          f"{p[0] / qa.TWO_PI:.4f} Hz")
    R = np.abs(np.fft.rfft(res)) ** 2
    inband = R[np.fft.rfftfreq(len(res), tt[1] - tt[0]) < 3e3].sum() / R.sum()
    check("meter: quantisation error of the 1-bit meter below 8 mrad rms",
          np.sqrt(np.mean(res ** 2)) < 8e-3, f"{np.sqrt(np.mean(res ** 2)) * 1e3:.2f} mrad rms")
    check("meter: under 1 % of that error inside the 3 kHz channel", inband < 0.01, f"{inband * 100:.2f} %")
    check("meter: amplitude 2/pi", abs(np.median(np.abs(z)) - 2 / np.pi) < 0.01)


def test_schedule_matches_simulation():
    runs = {"uniform": [], "nullsync": []}
    for timing in runs:
        for i in range(8):
            toff = (i + 0.29) / 8 / 16000 * 1e6
            m = qa.commanded_metrics(sched("pattern=twotone", "rate=16000", f"timing={timing}",
                                           f"toff_us={toff:.4f}"))
            runs[timing].append({"std": m["atomic"]["imd3"], "proj": m["atomic_proj"]["imd3"]})
    u, ns = qa.power_mean(runs["uniform"]), qa.power_mean(runs["nullsync"])
    check("firmware schedule, 16 kS/s standard: IMD3 as simulated (-42.5 dBc)",
          abs(u["std"] + 42.5) < 1.5, f"{u['std']:.1f} dBc")
    check("firmware schedule, 16 kS/s + projection (-46.7 dBc)", abs(u["proj"] + 46.7) < 1.5,
          f"{u['proj']:.1f} dBc")
    check("firmware schedule, 16 kS/s null-synchronous + projection (-50.0 dBc)",
          abs(ns["proj"] + 50.0) < 1.5, f"{ns['proj']:.1f} dBc")


def test_stream_atomic():
    d = sched("pattern=twotone", "rate=16000", "timing=nullsync", "toff_us=10.08")
    raw = qa.synth_capture(d, "atomic", tau=3e-6, df=250.0, phi0=1.0)
    r = qa.analyse_stream(raw, d)
    f = r["fit"]
    check("stream: delay recovered", abs(f["tau"] - 3e-6) < 0.1e-6, f"{f['tau'] * 1e6:.3f} us")
    check("stream: carrier offset recovered", abs(f["df"] - 250.0) < 0.5, f"{f['df']:.3f} Hz")
    check("stream: residual phase error small", r["err_rms"] < 4e-3, f"{r['err_rms'] * 1e3:.2f} mrad")
    m = r["metrics"]
    for k in ("", "_proj"):
        a, b = m["cmd" + k]["imd3"], m["meas" + k]["imd3"]
        check(f"stream: measured IMD3{k} = commanded", abs(a - b) < 0.7, f"{a:.1f} vs {b:.1f} dBc")
    check("stream: atomic Si5351 is not mistaken for byte-wise",
          r["fit_lag"]["rms"] <= r["fit_bytewise"]["rms"] * 1.02,
          f"{r['fit_lag']['rms'] * 1e3:.2f} vs {r['fit_bytewise']['rms'] * 1e3:.2f} mrad")


def test_stream_lag():
    d = sched("pattern=twotone", "rate=16000", "timing=uniform", "toff_us=2.27")
    tau, T = 2e-6, 3e-6
    r = qa.analyse_stream(qa.synth_capture(d, "atomic", tau=tau, T=T, df=-80.0), d)
    check("stream with lag: fitted lag", abs(r["fit_lag"]["T"] - T) < 0.3 * T,
          f"{r['fit_lag']['T'] * 1e6:.2f} us")
    # truth: lagged phase, envelope aligned at the best delay
    s = qa.Schedule(d)
    fs_g = 6e6
    tg = np.arange(int(round(s.P * fs_g))) / fs_g
    model = s.phase_model("atomic")
    best = 0.0
    for dl in np.arange(0, 8e-6, 0.25e-6):
        ph = qa.lagged(lambda x: model(x - tau + dl), s.P, tg, T)
        ph = qa._closed(ph, model.delta, tg, s.P)
        m = qa.tone_metrics(np.abs(s.ideal(tg)) * np.exp(1j * ph), s.P, 700, 1900, fs_g)["imd3"]
        best = min(best, m)
    got = r["metrics"]["meas"]["imd3"]
    check("stream with lag: measured IMD3 = true IMD3", abs(got - best) < 1.0, f"{got:.1f} vs {best:.1f} dBc")


def test_steps_bytewise():
    d = sched("pattern=steps", "df=5000", "n=32", "target=pll")
    s = qa.Schedule(d)
    raw = qa.synth_capture(d, "bytewise", tau=1e-6, df=40.0, bits=2, scl_fall=3, scl_rise=20)
    r = qa.analyse_steps(raw, d, kind="bytewise")
    fb = r["fits"]["bytewise"]
    check("steps: every update rewrites P1 (register 30 and up)",
          (s.first_reg <= s.plan["base"] + 4).all(), f"{s.first_reg.tolist()[:4]}")
    check("steps: byte-wise delay recovered", abs(fb["tau"] - 1e-6) < 0.2e-6, f"{fb['tau'] * 1e6:.2f} us")


def test_boundary_byte_order():
    for target in ("pll", "ms"):
        p0 = json.loads(subprocess.run([str(DUMP), "pattern=steps", f"target={target}"], capture_output=True,
                                       text=True, check=True).stdout.splitlines()[0])
        caps = {}
        for cross in (False, True):
            f_init, df = qa.boundary_step(p0, cross)
            d = sched("pattern=steps", f"df={df:.6f}", "n=32", f"target={target}", f"f={f_init:.6f}")
            s = qa.Schedule(d)
            p1 = [int(128 * (qa.si_ratio(s.regs(b)) % 1)) for b in s.b[:2]]
            check(f"{target}: step {'across' if cross else 'inside'} P1 ({df:.0f} Hz)",
                  (p1[0] != p1[1]) == cross, f"{p1}")
            caps[cross] = d
        for truth in ("atomic", "bytewise"):
            r = [qa.analyse_steps(qa.synth_capture(caps[c], truth, tau=1.5e-6, T=0.5e-6, df=60.0, bits=2), caps[c])
                 for c in (False, True)]
            v = qa.byte_order_verdict(*r)
            check(f"{target}: {truth} Si5351 recognised by the boundary test", v["verdict"] == truth,
                  f"tau inside {v['tau_inside'] * 1e6:.1f} us, across {v['tau_across'] * 1e6:.1f} us, "
                  f"rms {v['rms_inside'] * 1e3:.1f} / {v['rms_across'] * 1e3:.1f} mrad")


def test_stream_bytewise():
    d = sched("pattern=twotone", "rate=16000", "timing=uniform", "toff_us=17.89")
    r = qa.analyse_stream(qa.synth_capture(d, "bytewise", tau=1.5e-6, df=120.0), d)
    a, b = r["metrics"]["bytewise"]["imd3"], r["metrics"]["meas"]["imd3"]
    check("stream: measured IMD3 = byte-wise prediction", abs(a - b) < 1.0, f"{a:.1f} vs {b:.1f} dBc")


def test_steps_atomic_and_scl():
    d = sched("pattern=steps", "df=5000", "n=32", "target=ms")
    raw = qa.synth_capture(d, "atomic", tau=2e-6, T=1e-6, df=-300.0, bits=2, scl_fall=3, scl_rise=20)
    r = qa.analyse_steps(raw, d)
    fa = r["fits"]["atomic"]
    check("steps: atomic Si5351 recognised", r["model"] == "atomic")
    check("steps: effective delay (delay + lag) recovered", abs(fa["tau"] + fa["T"] - 3e-6) < 0.3e-6,
          f"tau {fa['tau'] * 1e6:.2f} us + T {fa['T'] * 1e6:.2f} us")
    r0 = qa.analyse_steps(qa.synth_capture(d, "atomic", tau=1.5e-6, T=0.0, bits=2), d)
    f0 = r0["fits"]["atomic"]
    check("steps: no lag -> effective delay right, lag below the 2 us resolution",
          abs(f0["tau"] + f0["T"] - 1.5e-6) < 0.3e-6 and f0["T"] < 2e-6,
          f"tau {f0['tau'] * 1e6:.2f} us + T {f0['T'] * 1e6:.2f} us")
    r5 = qa.analyse_steps(qa.synth_capture(d, "atomic", tau=1e-6, T=5e-6, bits=2), d)
    f5 = r5["fits"]["atomic"]
    check("steps: a slow PLL (5 us) is resolved", abs(f5["T"] - 5e-6) < 1.5e-6 and abs(f5["tau"] + f5["T"] - 6e-6) < 0.5e-6,
          f"tau {f5['tau'] * 1e6:.2f} us + T {f5['T'] * 1e6:.2f} us")
    sc = r["scl"]
    check("steps: SCL edge delays", sc["rise_med"] == 20 and sc["fall_med"] == 3 and sc["commit_fall_med"] == 3,
          f"rise {sc['rise_med']}, fall {sc['fall_med']}, commit {sc['commit_fall_med']}")
    st = r["step"]
    dev = np.abs(st["measured"] - st["model"]).max()
    check("steps: averaged step response follows the model", dev < 0.1, f"max deviation {dev:.3f}")


if __name__ == "__main__":
    if not DUMP.exists():
        sys.exit(f"{DUMP} missing: run  make -C firmware/si5351-quicktest/test")
    for name, fn in list(globals().items()):
        if name.startswith("test_") and callable(fn):
            fn()
    print(f"{len(FAILED)} failed" if FAILED else "all passed")
    sys.exit(1 if FAILED else 0)
