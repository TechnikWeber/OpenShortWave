"""What raises SYS_INIT in status register 0 of the Si5351? Supply an empty output directory.

Register 1 latches the status bits until it is cleared (AN619). Every part compares PLL B as the quick-test
firmware leaves it (registers 34-41 all 0, never locked) with PLL B set to a valid frequency. About 80 s without
--dwell. With --dwell SECONDS it only plays the two-tone pattern for that long on each band, with PLL B locked,
and writes dwell.json.
"""
import argparse
import datetime as dt
import json
import pathlib
import sys
import time

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "tools"))
from osw_quicktest import SerialDevice, find_port

BANDS = {"80m": 3650000, "40m": 7100000, "20m": 14200000, "10m": 28400000}
TONES = "pattern=twotone timing=nullsync f1=700 f2=1900 period_ms=10"
FAST = "rate=24000 speed=2000000"
BUS = {"2 MHz": FAST, "1 MHz": "rate=16000 speed=1000000", "400 kHz": "rate=5000 speed=400000"}
TOFF = 11.9271          # the alignment at which 40 m returned 0xC1 in the four-band test


def feedback(n):
    """Registers 34-41 for a whole-number feedback divider n of PLL B (25 MHz crystal)."""
    p1 = 128 * n - 512
    return (0, 1, (p1 >> 16) & 3, (p1 >> 8) & 255, p1 & 255, 0, 0, 0)


PLL_B = {"unset": (0,) * 8, "750 MHz": feedback(30), "900 MHz": feedback(36), "out of range": feedback(8)}


class Bench:
    def __init__(self):
        self.dev = SerialDevice(find_port())
        self.t0 = time.perf_counter()

    def cmd(self, line):
        r = self.dev.cmd(line, timeout=20)
        if not r.ok:
            raise RuntimeError(f"{line}: {r.err}")
        return r

    def t(self):
        return time.perf_counter() - self.t0

    def reg(self, r, n=1):
        return self.cmd(f"reg r={r} n={n}").get("reg")["values"]

    def status(self):
        return self.cmd("status").get("status")["reg0"]

    def clear(self):
        self.cmd("regw r=1 v=0")

    def dump(self):
        return [v for a in range(0, 188, 16) for v in self.reg(a, min(16, 188 - a))]

    def setup(self, hz, pll_b):
        self.cmd(f"init xtal=25000000 f={hz} target=pll")
        for i, v in enumerate(PLL_B[pll_b]):
            self.cmd(f"regw r={34 + i} v={v}")
        if pll_b != "unset":
            self.cmd("regw r=177 v=140")          # 0x8C: reset PLL B only
        time.sleep(.03)

    def after(self, before):
        """The first status read as in the four-band test, then the latched bits and every other register."""
        first, latched = self.status(), self.reg(1)[0]
        now = self.dump()
        return dict(first=first, latched=latched,
                    changed={r: [before[r], now[r]] for r in range(2, 188) if now[r] != before[r]})


def idle(b, data, raw):
    """No playback: many status reads, and register 1 read 100 ms after clearing it."""
    states = list(PLL_B)
    for block in range(3):
        for state in states[::-1] if block % 2 else states:
            b.setup(BANDS["40m"], state)
            t, v = [], []
            for _ in range(1500 if state in ("unset", "750 MHz") else 500):
                t.append(b.t())
                v.append(b.status())
                t[-1] = (t[-1] + b.t()) / 2
            latched = []
            for _ in range(5):
                b.clear()
                time.sleep(.1)
                latched.append(b.reg(0, 2))
            key = f"idle_{block}_{state}"
            raw[key + "_t"], raw[key + "_reg0"] = np.array(t), np.array(v, np.uint8)
            data["idle"].append(dict(key=key, block=block, pll_b=state, reads=len(v),
                                     flagged=sum(x >> 7 for x in v), latched_after_100ms=latched))


def latch(b, data, rng):
    """How long after clearing does the latched bit come back? PLL B unset, no playback."""
    b.setup(BANDS["40m"], "unset")
    for ms in rng.permutation(np.repeat(np.arange(0, 13), 40)):
        b.clear()
        t = b.t()
        if ms:
            time.sleep(float(ms) / 1e3)
        r1 = b.reg(1)[0]
        data["latch"].append([int(ms), round((b.t() - t) * 1e3, 3), r1])


def playback(b, label, hz, pll_b, args, raw=None):
    b.setup(hz, pll_b)
    before = b.dump()
    b.clear()
    base = b.reg(0, 2)
    t = b.t()
    r = b.cmd("stream " + args)
    s = r.get("sched")
    out = dict(label=label, pll_b=pll_b, carrier_hz=hz, at_s=round(t, 3), updates_per_period=s["n"],
               bus_hz=s["speed"], before=base, **b.after(before),
               clk0_hz=b.cmd("freq ms=10").get("freq")["f_meas"])
    if raw is not None:
        raw[label], raw[label + "_json"] = (np.frombuffer(x, np.uint8) for x in (r.bins[0], json.dumps(s).encode()))
    return out


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("out", type=pathlib.Path)
    ap.add_argument("--dwell", type=float, metavar="SECONDS", help="only the continuous runs, one per band")
    a = ap.parse_args()
    a.out.mkdir(exist_ok=True, parents=True)
    name = "dwell.json" if a.dwell else "observations.json"
    if (a.out / name).exists():
        raise SystemExit("Use a new measurement directory")
    b, raw, rng = Bench(), {}, np.random.default_rng(20261220)
    info = b.cmd("info").get("info")
    data = dict(started=dt.datetime.now().astimezone().isoformat(), firmware=info["version"], bands_hz=BANDS,
                tones=TONES, pll_b_registers_34_41=PLL_B)
    try:
        if a.dwell:
            data["dwell"] = []
            for band, hz in BANDS.items():
                b.setup(hz, "750 MHz")
                before = b.dump()
                b.clear()
                base = b.reg(0, 2)
                b.cmd(f"run {TONES} {FAST}")
                t = b.t()
                time.sleep(a.dwell)
                b.cmd("stop")
                t = b.t() - t
                b.cmd("carrier")                   # PLL A back to the carrier, as a capture ends
                data["dwell"].append(dict(band=band, played_s=round(t, 2), updates=round(24000 * t), before=base,
                                          **b.after(before), clk0_hz=b.cmd("freq ms=10").get("freq")["f_meas"]))
                print(data["dwell"][-1], flush=True)
        else:
            data.update(idle=[], latch=[], bus=[], phase=[], carrier=[])
            idle(b, data, raw)
            print("idle done, %.0f s" % b.t(), flush=True)
            latch(b, data, rng)
            for rep in range(6):
                for k in rng.permutation(6):
                    speed, state = list(BUS)[k // 2], ("unset", "750 MHz")[k % 2]
                    data["bus"].append(playback(b, f"bus_{speed}_{state}_{rep}", BANDS["40m"], state,
                                                f"{TONES} {BUS[speed]} toff_us={TOFF}"))
            print("bus speeds done, %.0f s" % b.t(), flush=True)
            for i in range(8):
                for band, hz in BANDS.items():
                    for state in rng.permutation(["unset", "750 MHz"]):
                        data["phase"].append(playback(
                            b, f"phase_{band}_{state}_{i}", hz, str(state),
                            f"{TONES} {FAST} toff_us={(i + .29) / 8 / 24000 * 1e6:.4f}", raw))
            print("two-tone captures done, %.0f s" % b.t(), flush=True)
            for rep in range(3):
                for band, hz in BANDS.items():
                    for state in rng.permutation(["unset", "750 MHz"]):
                        b.setup(hz, str(state))
                        b.clear()
                        b.cmd("freq ms=10")        # samples CLK0 for 10 ms, with no I2C traffic
                        key = f"carrier_{band}_{state}_{rep}"
                        raw[key] = np.frombuffer(b.cmd("dump").bins[0], np.uint8)
                        data["carrier"].append(dict(label=key, pll_b=str(state), carrier_hz=hz, after=b.reg(0, 2)))
    finally:
        try:
            b.cmd("stop")
            b.cmd("regw r=3 v=255")
            data["end"] = dict(seconds=round(b.t(), 1), outputs_off_clk0_hz=b.cmd("freq ms=10").get("freq")["f_meas"],
                               found=b.cmd("scan").get("scan")["found"])
        finally:
            b.dev.ser.close()
            (a.out / name).write_text(json.dumps(data, separators=(",", ":")) + "\n", encoding="utf-8", newline="\n")
            if raw:
                np.savez_compressed(a.out / "raw.npz", **raw)
    print("finished after %.0f s" % data["end"]["seconds"])


if __name__ == "__main__":
    main()
