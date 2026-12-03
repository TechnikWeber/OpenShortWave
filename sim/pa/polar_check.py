"""Feed the simulated class E characteristic (results.json from classe.py) into the polar model and compare
two-tone IMD with the PA assumptions of docs/02-polar-simulation.md (PA_NOM).

Run after classe.py:  python3 sim/pa/polar_check.py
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
(HERE / "results" / "polar_check.json").write_text(json.dumps(out, indent=1))
