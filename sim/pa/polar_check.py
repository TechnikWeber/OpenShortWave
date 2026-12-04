"""Feed the simulated class E characteristic (results.json from classe.py) into the polar model and compare
two-tone IMD with the PA assumptions of docs/02-polar-simulation.md (PA_NOM); then the same for the centre of
every band (results/bands_raw.json from bands_pa.py), each with the envelope filter loaded by its own DC load.

Run after classe.py and bands_pa.py:  python3 sim/pa/polar_check.py
"""
import dataclasses as dc
import json
import pathlib
import sys

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parent / "polar"))
sys.path.insert(0, str(HERE))
import polarsim as ps   # noqa: E402
import study as st      # noqa: E402
import classe as ce     # noqa: E402

res = json.loads((HERE / "results" / "results.json").read_text())
ch = res["char"]
v = np.array(ch["v"])
c = np.array(ch["re"]) + 1j * np.array(ch["im"])
PA_SIM = ps.PA(table=(v, c))
r_dc = res["at_12V"]["r_dc"]
h0 = abs(ce.env_response(ce.EnvFilter(), [1e-3], r_dc)[0])
ENV_BOARD = dc.replace(st.ENV_PWM, lc_h=lambda f: ce.env_response(ce.EnvFilter(), np.maximum(f, 1e-3), r_dc) / h0)

cases = {
    "PA model of docs/02, uncorrected": (ps.Phase(), st.ENV_PWM, st.PA_NOM),
    "Simulated class E, uncorrected": (ps.Phase(), ENV_BOARD, PA_SIM),
    "PA model of docs/02, predistorted (10 % model error)": (ps.Phase(), st.ENV_PWM, st.PA_CAL),
    "Simulated class E, predistorted (10 % model error)": (ps.Phase(), ENV_BOARD,
                                                            dc.replace(PA_SIM, predist="full", cal_err=0.1)),
}
out = {}
for name, (ph, env, pa) in cases.items():
    m = st.tt_avg(ph=ph, env=env, pa=pa, n=4)
    out[name] = {k: round(m[k], 1) for k in ("imd3", "imd5", "imd7", "imd_high")}
    print(f"{name:55s}", out[name], flush=True)

raw = json.loads((HERE / "results" / "bands_raw.json").read_text())
bands = {}
for run in sorted((x for x in raw["runs"] if x["kind"] == "char"), key=lambda x: x["f"]):
    vv = np.linspace(0, 14, len(run["r"]["amp"]))
    i12 = int(np.argmin(np.abs(vv - 12)))
    cc = np.array(run["r"]["amp"]) * np.exp(1j * np.deg2rad(run["r"]["phase_deg"]))
    pa = ps.PA(table=(vv / 12, cc / cc[i12]))
    rdc = 12 / run["r"]["i_dc"][i12]
    g0 = abs(ce.env_response(ce.EnvFilter(), [1e-3], rdc)[0])
    env = dc.replace(st.ENV_PWM, lc_h=lambda f, r=rdc, g=g0: ce.env_response(ce.EnvFilter(), np.maximum(f, 1e-3), r) / g)
    res = {}
    for name, pa_case in (("uncorrected", pa), ("predistorted (10 % model error)",
                                                  dc.replace(pa, predist="full", cal_err=0.1))):
        m = st.tt_avg(ph=ps.Phase(), env=env, pa=pa_case, n=4)
        res[name] = {k: round(m[k], 1) for k in ("imd3", "imd5", "imd7", "imd_high")}
    bands[run["band"]] = {"f_MHz": round(run["f"] / 1e6, 4), "r_dc_12V": round(rdc, 1), **res}
    print(run["band"], bands[run["band"]], flush=True)
out["bands"] = bands
(HERE / "results" / "polar_check.json").write_text(json.dumps(out, indent=1))
