"""Reproduce the two-tone summary from raw.npz and observations.json."""
import argparse
import json
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "tools"))
import qt_analysis as qa


def main(folder, stages, partial):
    log = json.loads((folder / "observations.json").read_text(encoding="utf-8"))
    events = {e["label"]: e for e in log["events"]}
    summaries = []
    with np.load(folder / "raw.npz", allow_pickle=False) as raw:
        for stage in stages:
            for band, hz in log["bands_hz"].items():
                points = []
                db = []
                for i in range(8):
                    key = f"{stage}_{band}_{i}"
                    if partial and key not in raw:
                        continue
                    sched = json.loads(raw[key + "_json"].tobytes())
                    cap = sched["capture"]
                    assert cap["words"] * 4 == raw[key].nbytes
                    assert sched["n"] / sched["period_s"] == 24000 and sched["speed"] == 2000000
                    a = qa.analyse_stream(raw[key].tobytes(), sched, bits=cap["bits"], capdiv=cap["capdiv"])
                    if "error" in a:
                        raise ValueError(f"{key}: {a['error']}")
                    pts = {name: a["metrics"][m]["imd3"] for name, m in
                           (("commanded_dbc", "cmd_proj"), ("measured_dbc", "meas_proj"))}
                    db.append(pts)
                    points.append(dict(**pts, rms_mrad=1000 * a["err_rms"], amp=a["amp"],
                                       elapsed_s=events[key]["seconds_since_usb"]))
                label = f"{stage}_{band}_0"
                if not points:
                    continue
                carrier = events[label + "_carrier"]["reply"][0]["f_meas"]
                summaries.append(dict(stage=stage, band=band, nominal_hz=hz, carrier_hz=carrier,
                                      readback=events[label + "_readback"]["reply"][0],
                                      mean_rms_mrad=float(np.mean([p["rms_mrad"] for p in points])),
                                      phase_positions=points, **qa.power_mean(db)))
                print(stage, band, round(summaries[-1]["measured_dbc"], 2), flush=True)
    (folder / "results.json").write_text(json.dumps(summaries, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("folder", nargs="?", type=pathlib.Path, default=HERE)
    parser.add_argument("--stage", choices=("startup", "warm"), help="Analyse one captured stage")
    parser.add_argument("--partial", action="store_true", help="Include only saved alignments in an interrupted run")
    args = parser.parse_args()
    main(args.folder, [args.stage] if args.stage else ("startup", "warm"), args.partial)
