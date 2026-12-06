#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 OpenShortWave contributors
"""OpenShortWave Si5351 quick test: run every test on the Pico and write a report.

    python3 tools/osw_quicktest.py            # Pico with the quick-test firmware on USB
    python3 tools/osw_quicktest.py --quick    # fewer captures, about one minute
    python3 tools/osw_quicktest.py --demo     # no hardware: synthetic Si5351, shows the report

The report (report.md, figures, results.json, raw captures) lands in
measurements/quicktest-<date>-<time>/ unless --out says otherwise.
Needs numpy, matplotlib and (for hardware) pyserial.
"""
from __future__ import annotations

import argparse
import datetime as dt
import json
import pathlib
import subprocess
import sys
import time
import traceback
import zlib

import numpy as np

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import qt_analysis as qa  # noqa: E402

ROOT = pathlib.Path(__file__).resolve().parents[1]
DUMP = ROOT / "firmware" / "si5351-quicktest" / "test" / "sched_dump"
TOOL_VERSION = "0.1.0"
SPEEDS = (100e3, 400e3, 1e6, 1.5e6, 2e6, 3e6)


class DeviceError(Exception):
    pass


def lag_text(T):
    """The settling time constant, where the 5 us meter window can resolve it."""
    return "under 2 µs" if T < 2e-6 else f"{T * 1e6:.1f} µs"


class Reply:
    def __init__(self):
        self.json, self.log, self.bins, self.ok, self.err = [], [], [], False, ""

    def get(self, typ):
        for j in self.json:
            if j.get("type") == typ:
                return j
        raise DeviceError(f"no '{typ}' in the answer")


# --------------------------------------------------------------------------
# the Pico over USB
# --------------------------------------------------------------------------

def find_port():
    from serial.tools import list_ports
    cands = [p for p in list_ports.comports() if p.vid == 0x2E8A]
    for p in cands:
        if "OSW" in f"{p.product or ''} {p.description or ''}":
            return p.device
    if len(cands) == 1:
        return cands[0].device
    if not cands:
        raise SystemExit("No Pico found. Is it plugged in and does it run the quick-test firmware? "
                         "(see firmware/si5351-quicktest/README.md)")
    raise SystemExit("Several Picos found, choose one with --port: " + ", ".join(p.device for p in cands))


class SerialDevice:
    def __init__(self, port):
        import serial
        self.ser = serial.Serial(port, 115200, timeout=0.05)
        self.buf = bytearray()
        time.sleep(0.3)
        self.ser.reset_input_buffer()

    def _fill(self, deadline):
        chunk = self.ser.read(max(1, self.ser.in_waiting))
        if chunk:
            self.buf += chunk
        elif time.monotonic() > deadline:
            raise DeviceError("the Pico does not answer (timeout)")

    def _line(self, deadline):
        while True:
            i = self.buf.find(b"\n")
            if i >= 0:
                line = bytes(self.buf[:i]).decode(errors="replace").rstrip("\r")
                del self.buf[:i + 1]
                return line
            self._fill(deadline)

    def cmd(self, line, timeout=20.0):
        self.ser.write((line + "\n").encode())
        deadline = time.monotonic() + timeout
        rep = Reply()
        while True:
            ln = self._line(deadline)
            if ln.startswith("{"):
                rep.json.append(json.loads(ln))
            elif ln.startswith("#"):
                rep.log.append(ln)
            elif ln.startswith("BIN "):
                _, n, crc = ln.split()
                n = int(n)
                while len(self.buf) < n:
                    self._fill(deadline + 10)
                data = bytes(self.buf[:n])
                del self.buf[:n]
                if zlib.crc32(data) != int(crc, 16):
                    raise DeviceError("capture damaged on USB (CRC)")
                rep.bins.append(data)
            elif ln == "OK":
                rep.ok = True
                return rep
            elif ln.startswith("ERR"):
                rep.err = ln[4:]
                return rep


# --------------------------------------------------------------------------
# a synthetic Si5351 for --demo (and the CI)
# --------------------------------------------------------------------------

class DemoDevice:
    """Stands in for the Pico: schedules from the firmware's own C code (sched_dump),
    captures synthesised for an assumed Si5351: updates taken at once, delay 1.5 us,
    PLL lag 0.7 us (output divider: none), crystal 12 ppm high, I2C good to 1.5 MHz."""

    XTAL_PPM = 12.0

    def __init__(self):
        if not DUMP.exists():
            raise SystemExit(f"--demo needs {DUMP}: run  make -C firmware/si5351-quicktest/test")
        self.plan_args = "xtal=25000000 f=14200000 target=pll"
        self.plan = None

    def _dump(self, args):
        out = subprocess.run([str(DUMP), *args.split()], capture_output=True, text=True)
        if out.returncode:
            return None, out.stderr.strip()
        return [json.loads(x) for x in out.stdout.splitlines() if x.startswith("{")], ""

    def cmd(self, line, timeout=None):
        name, _, args = line.partition(" ")
        rep = Reply()
        kv = dict(a.split("=", 1) for a in args.split() if "=" in a)
        if name == "info":
            rep.json.append({"type": "info", "fw": "osw-si5351-quicktest", "version": "demo",
                             "sys_hz": 150000000})
        elif name == "scan":
            rep.json.append({"type": "scan", "found": [96]})
        elif name == "init":
            self.plan_args = (f"xtal={kv.get('xtal', '25000000')} f={kv.get('f', '14200000')} "
                              f"target={kv.get('target', 'pll')}")
            lines, err = self._dump("pattern=steps " + self.plan_args)
            if lines is None:
                rep.err = err
                return rep
            self.plan = lines[0]
            rep.json += [self.plan, {"type": "status", "reg0": 17, "sys_init": 0, "lol_a": 0}]
        elif name == "freq":
            f = self.plan["f0"] * (1 + self.XTAL_PPM * 1e-6)
            rep.json.append({"type": "freq", "edges": int(f * 0.01), "window_s": 0.01, "f_meas": f})
        elif name == "i2ctest":
            sp = float(kv.get("speed", 1e6))
            n = int(kv.get("n", 100))
            bad = 0 if sp <= 1.5e6 else (n // 10 if sp <= 2e6 else n)
            rep.json.append({"type": "i2ctest", "speed": sp, "n": n, "bytes": 4, "errors": bad,
                             "readback_fail": 0, "skipped": 0, "first_error": 0 if bad else -1})
        elif name in ("steps", "stream"):
            pattern = "steps" if name == "steps" else kv.get("pattern", "twotone")
            sargs = " ".join(f"{k}={v}" for k, v in kv.items() if k not in ("bits", "skip", "capdiv"))
            lines, err = self._dump(f"pattern={pattern} {sargs} {self.plan_args}")
            if lines is None:
                rep.err = err
                return rep
            d = lines[1]
            bits = int(kv.get("bits", 2 if pattern == "steps" else 1))
            T = 0.7e-6 if d["plan"]["target"] == "pll" else 0.0
            raw = qa.synth_capture(d, "atomic", tau=1.5e-6, T=T, bits=bits,
                                   df=d["plan"]["f0"] * self.XTAL_PPM * 1e-6, phi0=0.4,
                                   scl_fall=3, scl_rise=18, seed=len(line))
            d["capture"] = {"bits": bits, "capdiv": 1, "words": len(raw) // 4}
            rep.json.append(d)
            rep.bins.append(raw)
        elif name in ("carrier", "stop", "status"):
            pass
        else:
            rep.err = "unknown command"
            return rep
        rep.ok = True
        return rep


# --------------------------------------------------------------------------
# test plan
# --------------------------------------------------------------------------

class Run:
    def __init__(self, dev, out, quick, demo):
        self.dev, self.out, self.quick, self.demo = dev, out, quick, demo
        self.res = {"tool": TOOL_VERSION, "date": dt.datetime.now().isoformat(timespec="seconds"),
                    "demo": demo, "quick": quick, "errors": []}
        self.raw = {}

    def say(self, msg):
        print(msg, flush=True)

    def cmd(self, line, timeout=20.0):
        rep = self.dev.cmd(line, timeout)
        if not rep.ok:
            raise DeviceError(f"'{line}': {rep.err}")
        return rep

    def keep(self, key, d, raw):
        self.raw[key] = np.frombuffer(raw, np.uint8)
        self.raw[key + "_json"] = np.frombuffer(json.dumps(d).encode(), np.uint8)

    def init(self, f=14.2e6, target="pll"):
        rep = self.cmd(f"init xtal={self.xtal:.0f} f={f:.6f} target={target}")
        self.plan = rep.get("plan")
        return rep.get("status")

    def setup(self):
        info = self.cmd("info").get("info")
        self.res["firmware"] = info
        self.say(f"Pico: firmware {info.get('version')}, system clock {info.get('sys_hz', 0) / 1e6:.0f} MHz")
        found = self.cmd("scan").get("scan")["found"]
        self.res["i2c_devices"] = found
        if 0x60 not in found:
            raise DeviceError("no Si5351 at address 0x60: check SDA (GP2), SCL (GP3), 3V3, GND, pull-ups")
        self.xtal = 25e6
        st = self.init()
        f = self.cmd("freq ms=10").get("freq")["f_meas"]
        ratio = f / self.plan["f0"]
        if abs(ratio - 27 / 25) < 0.01:
            self.say("The module has a 27 MHz crystal.")
            self.xtal = 27e6
            st = self.init()
            f = self.cmd("freq ms=10").get("freq")["f_meas"]
            ratio = f / self.plan["f0"]
        if abs(ratio - 1) > 2e-3:
            raise DeviceError(f"CLK0 runs at {f / 1e6:.4f} MHz instead of {self.plan['f0'] / 1e6:.4f} MHz: "
                              "is CLK0 on GP4 and the crystal 25 or 27 MHz?")
        self.res["setup"] = {"xtal": self.xtal, "f0": self.plan["f0"], "f_meas": f,
                             "ppm": (ratio - 1) * 1e6, "status": st}
        self.say(f"Si5351: crystal {self.xtal / 1e6:.0f} MHz, CLK0 {f / 1e6:.6f} MHz "
                 f"({(ratio - 1) * 1e6:+.0f} ppm, counter resolution about 7 ppm)")

    def i2c(self):
        rows = []
        n = 50 if self.quick else 200
        for sp in SPEEDS:
            r = self.cmd(f"i2ctest speed={sp:.0f} n={n}", timeout=60).get("i2ctest")
            rows.append(r)
            self.say(f"I2C {sp / 1e3:6.0f} kHz: {r['errors']} wrong, {r['readback_fail']} not read back "
                     f"of {r['n']} writes")
        self.res["i2c"] = rows
        good = [r["speed"] for r in rows if r["errors"] == 0 and r["readback_fail"] == 0]
        self.speed = 1e6 if any(abs(g - 1e6) < 1e3 for g in good) else (400e3 if any(abs(g - 400e3) < 1e3 for g in good) else 100e3)
        self.rate = 16000 if self.speed >= 1e6 else (7000 if self.speed >= 400e3 else 1600)
        if self.speed < 1e6:
            self.res["errors"].append(f"1 MHz I2C failed; streams run at {self.speed / 1e3:.0f} kHz, "
                                      f"{self.rate} updates/s. Check the wiring first: CLK0 apart from SDA and "
                                      "SCL, a second GND wire beside CLK0 (firmware/si5351-quicktest/README.md, "
                                      "Notes)")

    def steps(self, target):
        out = {}
        for cross in (False, True):
            self.init(target=target)
            f_init, df = qa.boundary_step(self.plan, cross)
            self.init(f=f_init, target=target)
            rep = self.cmd(f"steps df={df:.6f} n=32 speed={self.speed:.0f}", timeout=30)
            d, raw = rep.json[-1], rep.bins[0]
            key = f"steps_{target}_{'across' if cross else 'inside'}"
            self.keep(key, d, raw)
            out[cross] = qa.analyse_steps(raw, d, bits=d["capture"]["bits"], capdiv=d["capture"]["capdiv"])
            if "error" in out[cross]:
                raise DeviceError(out[cross]["error"])
        v = qa.byte_order_verdict(out[False], out[True])
        inside = out[False]
        sc = inside.get("scl", {})
        fs = inside["fs"]
        commit = sc.get("commit_fall_med", 0.0) / fs
        a = inside["fits"]["atomic"]
        r = {"verdict": v, "tau_fit": a["tau"], "delay": a["tau"] + a["T"] - commit, "T": a["T"],
             "rms": a["rms"], "scl": sc, "fs": fs, "step": inside["step"]}
        self.res.setdefault("steps", {})[target] = r
        self.say(f"{target.upper()} target: update {'at once' if v['verdict'] == 'atomic' else 'BYTE BY BYTE'}"
                 f", effective delay {r['delay'] * 1e6:.2f} us after the commit edge, settling {lag_text(r['T'])}")
        self.init(target=target)

    def streams(self, target):
        n_off = 2 if self.quick else 8
        rows = {}
        for timing in ("uniform", "nullsync"):
            runs = []
            for i in range(n_off):
                toff = (i + 0.29) / n_off / self.rate * 1e6
                rep = self.cmd(f"stream pattern=twotone rate={self.rate} timing={timing} toff_us={toff:.4f} "
                               f"speed={self.speed:.0f}", timeout=30)
                d, raw = rep.json[-1], rep.bins[0]
                self.keep(f"stream_{target}_{timing}_{i}", d, raw)
                r = qa.analyse_stream(raw, d, bits=d["capture"]["bits"], capdiv=d["capture"]["capdiv"])
                if "error" in r:
                    raise DeviceError(r["error"])
                runs.append(r)
            flat = []
            for r in runs:
                row = {}
                for k, m in r["metrics"].items():
                    for q in ("imd3", "imd5", "worst_50k", "acp_lo", "acp_hi"):
                        row[f"{k}_{q}"] = m[q]
                flat.append(row)
            pm = qa.power_mean(flat)
            pm["err_rms"] = float(np.mean([r["err_rms"] for r in runs]))
            pm["tau"] = float(np.mean([r["fit"]["tau"] for r in runs]))
            pm["T"] = float(np.mean([r["fit_lag"]["T"] for r in runs]))
            rows[timing] = pm
            if timing == "nullsync":
                self.example = (target, runs[0])
            elif target == "pll":
                self.example_u = (target, runs[0])
            self.say(f"{target.upper()} {timing:8s}: IMD3 commanded {pm['cmd_imd3']:6.1f} dBc, measured "
                     f"{pm['meas_imd3']:6.1f} dBc; with projection {pm['cmd_proj_imd3']:6.1f} / "
                     f"{pm['meas_proj_imd3']:6.1f} dBc")
        self.res.setdefault("streams", {})[target] = rows
        if target == "pll":
            self.example_pll = self.example

    def all(self):
        steps = [("setup", self.setup), ("i2c", self.i2c)]
        targets = ("pll",) if self.quick else ("pll", "ms")
        for t in targets:
            steps.append((f"steps {t}", lambda t=t: self.steps(t)))
            steps.append((f"streams {t}", lambda t=t: self.streams(t)))
        for name, fn in steps:
            try:
                fn()
            except DeviceError as e:
                self.say(f"!! {name}: {e}")
                self.res["errors"].append(f"{name}: {e}")
                if name in ("setup", "i2c"):
                    break
            except Exception as e:  # keep what was measured so far
                self.say(f"!! {name}: {e}")
                self.res["errors"].append(f"{name}: {e!r}")
                traceback.print_exc()
        try:
            self.xtal = getattr(self, "xtal", 25e6)
            self.init()
            self.cmd("carrier")
        except Exception:
            pass


# --------------------------------------------------------------------------
# report
# --------------------------------------------------------------------------

C = ["#257de0", "#f47230", "#00b894", "#f2a600", "#ee7fac", "#008a17", "#6a4ce2", "#ec4647"]
INK, INK2, GRID, AXIS = "#191919", "#666666", "#e7e7e7", "#c2c2c2"


def style():
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    plt.rcParams.update({
        "figure.dpi": 110, "savefig.dpi": 130, "font.size": 10, "axes.edgecolor": AXIS,
        "axes.labelcolor": INK, "axes.titlesize": 11, "axes.titleweight": "bold", "axes.titlecolor": INK,
        "axes.spines.top": False, "axes.spines.right": False, "axes.grid": True, "grid.color": GRID,
        "grid.linewidth": 0.8, "xtick.color": INK2, "ytick.color": INK2, "legend.frameon": False,
        "lines.linewidth": 2.0, "savefig.bbox": "tight"})
    return plt


def figures(run, out):
    plt = style()
    figs = {}
    st = run.res.get("steps", {})
    if st:
        fig, ax = plt.subplots(figsize=(7.2, 3.6))
        first = next(iter(st.values()))["step"]
        ax.plot(first["rel"] * 1e6, first["ideal"], color=INK2, lw=1.4, ls="--",
                label="Instant update, seen through the 5 µs meter window")
        for i, (t, r) in enumerate(st.items()):
            commit = r["scl"].get("commit_fall_med", 0.0) / r["fs"]
            ax.plot((r["step"]["rel"] - commit) * 1e6, r["step"]["measured"], color=C[i],
                    label=f"Measured, {t.upper()} target (effective delay {r['delay'] * 1e6:.1f} µs)")
        ax.set_xlim(-10, 40)
        ax.set_xlabel("Time after the commit edge on SCL [µs]")
        ax.set_ylabel("Frequency change [fraction of the step]")
        ax.set_title("How fast CLK0 follows a frequency update")
        ax.legend(loc="lower right", fontsize=8.5)
        fig.savefig(out / "fig_step.png")
        plt.close(fig)
        figs["step"] = "fig_step.png"
    ex = getattr(run, "example_pll", None)
    if ex:
        target, r = ex
        tr = r["trace"]
        fig, (a1, a2) = plt.subplots(2, 1, figsize=(7.2, 4.6), sharex=True,
                                     gridspec_kw={"height_ratios": [1, 2]})
        a1.plot(tr["t"] * 1e3, tr["env"], color=INK2, lw=1.2)
        a1.set_ylabel("Envelope")
        a1.set_title("Two-tone, null-synchronous: envelope and phase error of CLK0")
        a2.plot(tr["t"] * 1e3, tr["err_lp"] * 1e3, color=C[0], lw=1.2)
        a2.set_ylabel("Phase error [mrad]\n(below 20 kHz)")
        a2.set_xlabel("Time [ms]")
        fig.savefig(out / "fig_phase_error.png")
        plt.close(fig)
        figs["phase_error"] = "fig_phase_error.png"
        fig, ax = plt.subplots(figsize=(7.2, 3.6))
        s = qa.Schedule(json.loads(bytes(run.raw[f"stream_{target}_nullsync_0_json"]).decode()))
        fs_g = r["fs"] / r["dec"]
        tg = tr["t"]
        x = s.ideal(tg)
        mdl = s.phase_model("atomic")
        pc = qa._closed(mdl(tg), mdl.delta, tg, s.P)
        proj = np.maximum(np.real(x * np.exp(-1j * pc)), 0.0)
        for i, (lab, ph) in enumerate((("Commanded phase (simulation)", pc), ("Measured phase", pc + tr["err"]))):
            y = proj * np.exp(1j * ph)
            lw = 2.6 if i == 0 else 1.1
            N = len(y)
            P = np.abs(np.fft.fftshift(np.fft.fft(y))) ** 2
            f = np.fft.fftshift(np.fft.fftfreq(N, 1 / fs_g))
            pt = P[np.argmin(np.abs(f - 700))]
            sel = (f > -10e3) & (f < 13e3)
            ax.plot(f[sel] / 1e3, 10 * np.log10(np.maximum(P[sel] / pt, 1e-12)), color=C[i], lw=lw, label=lab)
        ax.set_ylim(-90, 5)
        ax.set_xlabel("Offset from the carrier [kHz]")
        ax.set_ylabel("Power [dB rel. one tone]")
        ax.set_title("Two-tone spectrum, 16 kS/s null-synchronous with projection")
        ax.legend(loc="upper right", fontsize=8.5)
        fig.savefig(out / "fig_spectrum.png")
        plt.close(fig)
        figs["spectrum"] = "fig_spectrum.png"
    sr = run.res.get("streams", {})
    if sr:
        labels, cmd, meas = [], [], []
        for t, rows in sr.items():
            for timing, key, name in (("uniform", "", "standard"), ("uniform", "_proj", "projection"),
                                      ("nullsync", "_proj", "null-sync + proj.")):
                if timing in rows:
                    labels.append(f"{t.upper()}\n{name}")
                    cmd.append(rows[timing][f"cmd{key}_imd3"])
                    meas.append(rows[timing][f"meas{key}_imd3"])
        fig, ax = plt.subplots(figsize=(7.2, 3.6))
        xx = np.arange(len(labels))
        ax.bar(xx - 0.19, cmd, 0.36, color=C[0], label="Commanded (= simulation)")
        ax.bar(xx + 0.19, meas, 0.36, color=C[1], label="Measured")
        ax.set_xticks(xx, labels, fontsize=8.5)
        ax.set_ylabel("IMD3 [dBc]")
        ax.set_ylim(min(cmd + meas) - 8, 0)
        ax.invert_yaxis()
        ax.set_title(f"IMD3 at {run.rate // 1000} kS/s: commanded and measured phase")
        ax.legend(loc="lower right", fontsize=8.5)
        fig.savefig(out / "fig_imd.png")
        plt.close(fig)
        figs["imd"] = "fig_imd.png"
    return figs


def report(run, out, figs):
    r = run.res
    L = ["# Si5351 quick test report", ""]
    L.append(f"Date {r['date']} · tool {r['tool']} · firmware {r.get('firmware', {}).get('version', '?')}"
             + (" · **DEMO: synthetic Si5351, not a measurement**" if r["demo"] else ""))
    L.append("")
    if r["errors"]:
        L += ["## Problems", ""] + [f"- {e}" for e in r["errors"]] + [""]
    s = r.get("setup")
    if s:
        L += ["## Setup", "", "| | |", "|---|---|",
              f"| Crystal | {s['xtal'] / 1e6:.0f} MHz |",
              f"| CLK0 | {s['f_meas'] / 1e6:.6f} MHz ({s['ppm']:+.0f} ppm, ±7 ppm) |",
              f"| Si5351 status after init | SYS_INIT {s['status'].get('sys_init')}, "
              f"LOL_A {s['status'].get('lol_a')} (0 = good) |", ""]
    if r.get("i2c"):
        L += ["## I2C speed", "", "Random update writes through the PIO waveform, each read back.", "",
              "| Clock | Writes | Wrong | Not read back |", "|---|---|---|---|"]
        for x in r["i2c"]:
            L.append(f"| {x['speed'] / 1e3:.0f} kHz | {x['n']} | {x['errors']} | {x['readback_fail']} |")
        L.append("")
    if r.get("steps"):
        L += ["## Frequency updates", "",
              "Steps of 0.3 of a P1 interval, once inside one interval and once across a boundary of the "
              "integer part P1 (there a byte-by-byte update would overshoot for one byte time).", "",
              "| Target | Update | Effective delay after the commit edge | Settling | SCL rise / fall delay |",
              "|---|---|---|---|---|"]
        for t, x in r["steps"].items():
            v = x["verdict"]
            sc = x.get("scl", {})
            ns = 1e9 / x["fs"]
            L.append(f"| {t.upper()} | {'at once' if v['verdict'] == 'atomic' else '**byte by byte**'} "
                     f"(apparent delay inside / across {v['tau_inside'] * 1e6:.1f} / {v['tau_across'] * 1e6:.1f} µs) "
                     f"| {x['delay'] * 1e6:.2f} µs | {lag_text(x['T'])} "
                     f"| {sc.get('rise_med', float('nan')) * ns:.0f} / {sc.get('fall_med', float('nan')) * ns:.0f} ns |")
        L += ["", "Effective delay = delay + settling time constant. Behind the 5 µs window of the phase meter only "
              "their sum is well determined; a settling time constant shows from about 2 µs on, which is also where "
              "it starts to matter for IMD (docs/02, PLL bandwidth below about 50 kHz)."]
        L.append("")
        if "step" in figs:
            L += [f"![Step response]({figs['step']})", ""]
    if r.get("streams"):
        L += [f"## Two-tone at {run.rate} updates/s", "",
              f"Power mean over {2 if run.quick else 8} positions of the signal against the update grid, "
              "as in the simulation. 'Commanded' is the phase the firmware asked for; 'measured' "
              "is CLK0 as captured, with the delay calibrated out.", "",
              "| Target | Timing | IMD3 commanded | IMD3 measured | + projection: commanded | measured "
              "| IMD5 measured | Phase error rms |", "|---|---|---|---|---|---|---|---|"]
        for t, rows in r["streams"].items():
            for timing, x in rows.items():
                L.append(f"| {t.upper()} | {timing} | {x['cmd_imd3']:.1f} dBc | {x['meas_imd3']:.1f} dBc "
                         f"| {x['cmd_proj_imd3']:.1f} dBc | {x['meas_proj_imd3']:.1f} dBc "
                         f"| {x['meas_proj_imd5']:.1f} dBc | {x['err_rms'] * 1e3:.1f} mrad |")
        L += ["", "Simulation (docs/02, ideal envelope) at 16 kS/s: standard −42.5 dBc, projection −46.7 dBc, "
              "null-synchronous + projection −50.0 dBc.", ""]
        for k in ("imd", "spectrum", "phase_error"):
            if k in figs:
                L += [f"![{k}]({figs[k]})", ""]
    L += ["## Files", "", "- `results.json`: all numbers", "- `raw.npz`: every capture with its schedule "
          "(re-analyse with `tools/qt_analysis.py`)", ""]
    (out / "report.md").write_text("\n".join(L), encoding="utf-8")


def clean(o):
    if isinstance(o, dict):
        return {k: clean(v) for k, v in o.items() if not isinstance(v, np.ndarray)}
    if isinstance(o, (list, tuple)):
        return [clean(v) for v in o]
    if isinstance(o, (np.floating, np.integer)):
        return o.item()
    return o


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", help="serial port of the Pico (default: find it)")
    ap.add_argument("--out", help="report directory")
    ap.add_argument("--quick", action="store_true", help="fewer captures (about a minute)")
    ap.add_argument("--demo", action="store_true", help="no hardware: synthetic Si5351")
    a = ap.parse_args()
    stamp = dt.datetime.now().strftime("%Y%m%d-%H%M%S")
    out = pathlib.Path(a.out) if a.out else ROOT / "measurements" / (("demo-" if a.demo else "quicktest-") + stamp)
    out.mkdir(parents=True, exist_ok=True)
    if a.demo:
        dev = DemoDevice()
    else:
        try:
            import serial  # noqa: F401
        except ImportError:
            raise SystemExit("pyserial missing: pip install pyserial")
        dev = SerialDevice(a.port or find_port())
    run = Run(dev, out, a.quick, a.demo)
    t0 = time.monotonic()
    run.all()
    run.res["duration_s"] = round(time.monotonic() - t0, 1)
    if not hasattr(run, "rate"):
        run.rate = 16000
    figs = figures(run, out)
    report(run, out, figs)
    (out / "results.json").write_text(json.dumps(clean(run.res), indent=1), encoding="utf-8")
    if run.raw:
        np.savez_compressed(out / "raw.npz", **run.raw)
    print(f"\nReport: {out / 'report.md'}")
    return 1 if run.res["errors"] else 0


if __name__ == "__main__":
    sys.exit(main())
