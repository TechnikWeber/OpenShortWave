"""Summarise observations.json, dwell.json and raw.npz into results.json (about 40 s on 10 cores)."""
import collections
import json
import pathlib
import sys
from multiprocessing import Pool

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "tools"))
import qt_analysis as qa

FS = 150e6


def stream(job):
    """IMD3 of the measured phase with the modeled, projected envelope, as in the four-band test."""
    raw, sched = job
    a = qa.analyse_stream(raw, sched, bits=sched["capture"]["bits"], capdiv=sched["capture"]["capdiv"])
    if "error" in a:
        raise ValueError(a["error"])
    return dict(commanded_dbc=a["metrics"]["cmd_proj"]["imd3"], measured_dbc=a["metrics"]["meas_proj"]["imd3"],
                rms_mrad=1e3 * a["err_rms"])


def carrier(job):
    """RMS phase of the plain carrier over 10 ms, after removing offset and frequency."""
    raw, f = job
    clk, _ = qa.unpack(raw, 1)
    win = qa.carrier_window(f, FS)
    t, z = qa.demod(clk, FS, f, win, max(1, win // 5))
    ph = np.unwrap(np.angle(z))
    return float(1e3 * np.std(ph - np.polyval(np.polyfit(t, ph, 1), t)))


def pulses(times, flagged):
    """Period of the flagged reads (the one that gathers them at one phase) and their spread in that phase."""
    tf = times[flagged]
    grid = np.arange(6e-3, 16e-3, 0.1e-6)
    r = np.abs(np.exp(2j * np.pi * np.outer(1 / grid, tf)).sum(1)) / len(tf)
    T = float(grid[r.argmax()])
    ph = np.angle(np.exp(2j * np.pi * tf / T) / np.exp(2j * np.pi * tf / T).mean()) / 2 / np.pi * T
    return T, float(r.max()), float(np.ptp(ph))


def main():
    log = json.loads((HERE / "observations.json").read_text(encoding="utf-8"))
    out = {}
    with np.load(HERE / "raw.npz") as raw, Pool(10) as pool:
        idle = {}
        for e in log["idle"]:
            s = idle.setdefault(e["pll_b"], dict(reads=0, flagged=0, reg0=collections.Counter(), latched=collections.Counter()))
            s["reads"] += e["reads"]
            s["flagged"] += e["flagged"]
            s["reg0"].update(hex(v) for v in raw[e["key"] + "_reg0"])
            s["latched"].update(hex(r1) for _, r1 in e["latched_after_100ms"])
            if e["pll_b"] == "unset":
                T, conc, spread = pulses(raw[e["key"] + "_t"], raw[e["key"] + "_reg0"] >> 7 == 1)
                s.setdefault("periods_ms", []).append(1e3 * T)
                s.setdefault("concentration", []).append(conc)
                s.setdefault("spread_ms", []).append(1e3 * spread)
        u = idle["unset"]
        u["pulse_ms"] = u["flagged"] / u["reads"] * float(np.mean(u["periods_ms"]))
        out["idle"] = idle

        curve = collections.defaultdict(list)
        for ms, elapsed, r1 in log["latch"]:
            curve[ms].append((elapsed, r1 >> 7))
        out["latch"] = [dict(wait_ms=ms, n=len(v), mean_elapsed_ms=float(np.mean([e for e, _ in v])),
                             latched=sum(x for _, x in v)) for ms, v in sorted(curve.items())]

        groups = collections.defaultdict(list)
        for e in log["bus"]:
            groups[e["label"].split("_")[1], e["pll_b"]].append(e)
        for e in log["phase"]:
            groups["four bands, 2 MHz", e["pll_b"]].append(e)
        out["playback"] = [dict(run=k, pll_b=s, n=len(v), first_read_flagged=sum(e["first"] >> 7 for e in v),
                                first=dict(collections.Counter(hex(e["first"]) for e in v)),
                                latched=dict(collections.Counter(hex(e["latched"]) for e in v)),
                                registers_changed=sum(bool(e["changed"]) for e in v))
                           for (k, s), v in groups.items()]

        res = pool.map(stream, [(raw[e["label"]].tobytes(), json.loads(raw[e["label"] + "_json"].tobytes()))
                                for e in log["phase"]])
        cw = pool.map(carrier, [(raw[e["label"]].tobytes(), e["carrier_hz"]) for e in log["carrier"]])
        out["bands"] = []
        for band, hz in log["bands_hz"].items():
            for state in ("unset", "750 MHz"):
                r = [x for x, e in zip(res, log["phase"]) if e["carrier_hz"] == hz and e["pll_b"] == state]
                c = [x for x, e in zip(cw, log["carrier"]) if e["carrier_hz"] == hz and e["pll_b"] == state]
                out["bands"].append(dict(
                    band=band, pll_b=state, n=len(r), **qa.power_mean([dict(measured_dbc=x["measured_dbc"]) for x in r]),
                    commanded_dbc=qa.power_mean([dict(c=x["commanded_dbc"]) for x in r])["c"],
                    rms_mrad=float(np.mean([x["rms_mrad"] for x in r])),
                    carrier_rms_mrad=float(np.mean(c)), carrier_n=len(c), positions=r))
    if (HERE / "dwell.json").exists():
        out["dwell"] = json.loads((HERE / "dwell.json").read_text(encoding="utf-8"))["dwell"]
    (HERE / "results.json").write_text(json.dumps(out, indent=1) + "\n", encoding="utf-8", newline="\n")

    for s, e in out["idle"].items():
        print(f"idle, PLL B {s:13s} {e['flagged']:3d} of {e['reads']} reads, reg0 {dict(e['reg0'])}, latched {dict(e['latched'])}")
    print("pulses every", np.round(u["periods_ms"], 4), "ms, concentration", np.round(u["concentration"], 4),
          "spread", np.round(u["spread_ms"], 3), "ms, length %.3f ms" % u["pulse_ms"])
    for e in out["latch"]:
        print(f"  wait {e['wait_ms']:2d} ms, {e['mean_elapsed_ms']:5.2f} ms to the read: {e['latched']} of {e['n']}")
    for e in out["playback"]:
        print(f"{e['run']:18s} PLL B {e['pll_b']:8s} n {e['n']:2d} first {e['first']} latched {e['latched']} "
              f"registers changed in {e['registers_changed']}")
    for e in out["bands"]:
        print(f"{e['band']} PLL B {e['pll_b']:8s} IMD3 {e['measured_dbc']:.2f} worst {e['measured_dbc_max']:.2f} "
              f"commanded {e['commanded_dbc']:.2f} rms {e['rms_mrad']:.2f} carrier alone {e['carrier_rms_mrad']:.2f} mrad")
    for e in out.get("dwell", []):
        print(e["band"], e["played_s"], "s", e["updates"], "updates, first", hex(e["first"]), "latched", hex(e["latched"]),
              "changed", e["changed"], "CLK0", e["clk0_hz"])


if __name__ == "__main__":
    main()
