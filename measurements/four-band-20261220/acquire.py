"""Repeat the 2 MHz I2C, 24 kS/s bench comparison. Supply an empty output directory.

Start with the unpowered USB-powered bench. Use --off-seconds to select the
minimum observed disconnect. The operator reconnects after this interval.
"""
import argparse
import datetime as dt
import json
import pathlib
import sys
import time

import numpy as np
from serial.tools import list_ports

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "tools"))
from osw_quicktest import SerialDevice, find_port

BANDS = {"80m": 3650000, "40m": 7100000, "20m": 14200000, "10m": 28400000}
PATTERN = "pattern=twotone timing=nullsync rate=24000 speed=2000000 f1=700 f2=1900 period_ms=10"


def now():
    return dt.datetime.now().astimezone()


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument("out", type=pathlib.Path)
    ap.add_argument("--off-seconds", type=float, default=300)
    ap.add_argument("--disconnect-log", type=pathlib.Path,
                    help="Use timestamps from an already running USB disconnect monitor")
    ap.add_argument("--warm-followup", type=pathlib.Path,
                    help="Repeat the dwell tests and collect warm captures on the still-powered bench. "
                         "Supply the original observations.json for the USB time reference.")
    args = ap.parse_args()
    out = args.out
    out.mkdir(exist_ok=True, parents=True)
    if any((out / f).exists() for f in ("raw.npz", "observations.json")):
        raise SystemExit("Use a new measurement directory")
    if args.warm_followup:
        power = json.loads(args.warm_followup.read_text())["usb"]
    elif args.disconnect_log:
        while True:
            try:
                power = json.loads(args.disconnect_log.read_text())
                if "reconnected" in power:
                    break
            except (FileNotFoundError, ValueError):
                pass
            time.sleep(.2)
    else:
        def present():
            return any(p.vid == 0x2e8a and p.pid == 9 for p in list_ports.comports())
        while present():
            time.sleep(.3)
        off = now()
        while not present():
            time.sleep(.3)
        on = now()
        power = dict(absence_observed=off.isoformat(), reconnected=on.isoformat(),
                     observed_off_s=(on-off).total_seconds())
    if power["observed_off_s"] < args.off_seconds:
        raise SystemExit(f"Only {power['observed_off_s']:.1f} seconds off")
    t_on = dt.datetime.fromisoformat(power["reconnected"])
    data = {"usb": power, "bands_hz": BANDS, "events": []}
    raw = {}
    dev = SerialDevice(find_port())

    def command(cmd, label):
        r = dev.cmd(cmd, timeout=30)
        d = r.json
        if r.bins:
            s = r.get("sched")
            assert s["capture"]["words"] * 4 == len(r.bins[0])
            raw[label] = np.frombuffer(r.bins[0], dtype=np.uint8)
            raw[label + "_json"] = np.frombuffer(json.dumps(s).encode(), dtype=np.uint8)
            d = [{"n": s["n"], "period_s": s["period_s"]}]
        data["events"].append(dict(label=label, cmd=cmd, seconds_since_usb=(now()-t_on).total_seconds(),
                                   reply=d, error=r.err))
        if not r.ok:
            raise RuntimeError(f"{label}: {r.err}")
        return r

    def init(band, label):
        r = command(f"init xtal=25000000 f={BANDS[band]} target=pll", label)
        if r.get("status")["lol_a"]:
            time.sleep(.15)
            if command("status", label + "_recheck").get("status")["lol_a"]:
                raise RuntimeError(f"{label}: loss of PLL A lock")

    def check_bus(label):
        x = command("i2ctest speed=2000000 n=500", label).get("i2ctest")
        if x["errors"] or x["readback_fail"] or x["n"] == 0:
            raise RuntimeError(f"{label}: readback failed")

    def follow_status(label, carrier_label):
        for delay, suffix in ((.05, "50ms"), (.45, "500ms")):
            time.sleep(delay)
            command("status", label + "_status_" + suffix)
        command("freq ms=10", label + carrier_label)

    def phase(stage):
        for i in range(8):
            for band, hz in BANDS.items():
                label = f"{stage}_{band}_{i}"
                init(band, label + "_init")
                if i == 0:
                    f = command("freq ms=10", label + "_carrier").get("freq")["f_meas"]
                    if abs(f / hz - 1) > .002:
                        raise RuntimeError(f"{band}: carrier {f} Hz")
                    check_bus(label + "_readback")
                command(f"stream {PATTERN} toff_us={(i+.29)/8/24000*1e6:.4f}", label)
                st = command("status", label + "_status").get("status")
                if st["lol_a"] or st["sys_init"]:
                    print(label, "status just after capture", st, flush=True)
                    follow_status(label, "_carrier_after_capture")
            print(stage, i + 1, "of 8 alignments captured", flush=True)

    try:
        assert command("info", "firmware").get("info")["version"] == "0.1.0-diag-i2c1"
        assert 96 in command("scan", "initial_scan").get("scan")["found"]
        if not args.warm_followup:
            phase("startup")
        else:
            command("status", "before_followup_init")
        for band in BANDS:
            label = "dwell_" + band
            init(band, label + "_init")
            command("run " + PATTERN, label + "_start")
            print(band, "150 second continuous run", flush=True)
            time.sleep(150)
            command("stop", label + "_stop")
            st = command("status", label + "_status").get("status")
            print(label, "status just after stop", st, flush=True)
            follow_status(label, "_carrier_after_stop")
            check_bus(label + "_readback")
        phase("warm")
    finally:
        try:
            command("stop", "final_stop")
            command("regw r=3 v=255", "outputs_off")
            command("freq ms=10", "final_frequency")
            command("scan", "final_scan")
        finally:
            dev.ser.close()
            np.savez_compressed(out / "raw.npz", **raw)
            (out / "observations.json").write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
