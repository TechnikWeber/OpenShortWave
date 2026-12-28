"""Envelope converter and supply of board v0.3 at 25 W, with the parts of the board.

The synchronous buck of the sheet Envelope (384 kHz, PWM from the RP2350 with dead time) gets a half-bridge of two
N-channel MOSFETs with a bootstrap driver, the filter of pa25.py (22 µH, 1.5 µF, 15 µH, 330 nF) with Würth
high-current inductors, a current shunt for up to 8 A, and an input path for 3 A and more. This script takes the DC
current of the stage at a 25 W carrier, into 50 ohm and into SWR 3 at the same V_ENV (the RF choke of
results/parts25.json), and the DC load of every band (results/pa25.json), and gives the loss of each part, the
ripple, the current that the input path carries and the margin of the fuse.

Values marked "assumption" are not in a data sheet. The MOSFET values come from distributor listings, because the
Nexperia data sheet could not be fetched: check them before the parts go into design.py.

Run:  python3 sim/pa/supply25.py     after parts25.py, a second; writes results/supply25.json
"""
import json
import pathlib

import numpy as np

HERE = pathlib.Path(__file__).resolve().parent
OUT = HERE / "results"
F_SW = 384e3
V_IN = (12.0, 13.8, 16.0)       # 12 V battery, 13.8 V supply, the top of the input range
V_DD_DROP = 0.5                 # driver supply: +VIN through R706 (47 ohm) at about 10 mA; D702 (SMAJ15A) conducts
#                                 only from 16.7 V on, above the input range
T_EDGE = 5e-9                   # switch-node edge, set by the loop of the half-bridge (assumption)
T_DEAD = 20e-9                  # dead time of the PWM, each edge
I_BASE = 0.4                    # the rest of the radio while transmitting: receiver, display, three relays (assumption)

FET = dict(name="PSMN7R5-30YLD (Nexperia, LFPAK56)", r_on=7.5e-3, hot=1.5, q_g10=11.3e-9, q_gd=1.7e-9,
           q_oss=10e-9, q_rr=10e-9, v_sd=0.8)  # 7.5 mΩ max and Q_G 11.3 nC max at 10 V, Q_GD 1.7 nC typ (listings);
#                                                hot 1.5 times at 100 °C, Q_OSS, Q_rr and V_SD: assumptions
L1 = dict(name="Würth WE-HCI 74435582200", l=22e-6, r_dc=7e-3 * 1.10, i_sat10=5.5, i_sat30=18.0, i_r=15.0)
L3 = dict(name="Würth WE-HCI 74435571500", l=15e-6, r_dc=9e-3 * 1.08, i_sat10=10.75, i_sat30=14.0, i_r=14.0)
R_SHUNT = 0.02                  # R703, 2512, 1 W
INA_GAIN = 20                   # INA180A1
ADC_FS = 3.3
INPUT = {"F101 2920L500/16MR (Littelfuse)": 0.025,        # R1max after a trip
         "reverse-polarity P-FET IPD50P04P4L-11 (Infineon), hot": 10.6e-3 * 1.5,
         "DC jack 694106301002 (Würth), contact": 0.030}  # terminal block 691214110002: 20 mΩ, 10 A
PTC_HOLD = {"20 °C": 5.0, "40 °C": 4.15, "50 °C": 3.75, "60 °C": 3.3}  # 2920L500/16, temperature rerating table
SS34_VF = 0.5                   # SS34 of v0.2 at 3 A (data sheet max): what it would lose
PA25_CONVERTER_W = (1.1, 1.3)   # the converter loss pa25.py assumes (15 mΩ, 20 ns, 20 nC)


def buck(v_in, v_env, i):
    """Loss of the half-bridge, the two inductors and the shunt [W] at v_env and i from v_in, and the ripple."""
    d = v_env / v_in
    di = v_env * (1 - d) / (L1["l"] * F_SW)                      # ripple of L1, peak to peak
    i2 = i ** 2 + di ** 2 / 12
    r = FET["r_on"] * FET["hot"]
    v_dd = v_in - V_DD_DROP
    q_g = FET["q_g10"] * v_dd / 10
    loss = {"high-side FET, conduction": i2 * r * d, "low-side FET, conduction": i2 * r * (1 - d),
            "switching (edges)": v_in * i * T_EDGE * F_SW,
            "output charge and recovery": (FET["q_oss"] + FET["q_rr"]) * v_in * F_SW,
            "dead time (body diode)": FET["v_sd"] * i * 2 * T_DEAD * F_SW,
            "gate drive (driver)": 2 * q_g * v_dd * F_SW,
            "inductors (DC resistance)": i ** 2 * (L1["r_dc"] + L3["r_dc"]),
            "current shunt": i ** 2 * R_SHUNT}
    return loss, {"duty": d, "ripple_L1_App": di, "c2_ripple_Arms": di / np.sqrt(12),
                  "input_cap_Arms": i * np.sqrt(d * (1 - d))}


def main():
    parts = json.loads((OUT / "parts25.json").read_text(encoding="utf-8"))
    stages = json.loads((OUT / "pa25.json").read_text(encoding="utf-8"))["summary"]["stages"]["1 x EPC2052"]
    res = {"parts": {"fet": FET, "L1": L1, "L3": L3, "shunt_ohm": R_SHUNT, "input_ohm": INPUT,
                     "ptc_hold_A": PTC_HOLD},
           "assumptions": {"v_dd_drop_V": V_DD_DROP, "edge_ns": T_EDGE * 1e9, "dead_ns": T_DEAD * 1e9,
                           "base_load_A": I_BASE},
           "bands": {}}
    worst = {}
    for band in ("80m", "40m", "20m", "10m"):
        ch = parts[band]["parts"]["RF choke"]
        r_dc = stages[band]["r_dc"]
        rows = {}
        for case, i in (("50 ohm", ch["i_dc_A"]), ("SWR 3", ch["i_dc_swr3_A"])):
            v_env = ch["i_dc_A"] * r_dc                         # V_ENV of the 25 W carrier, kept into SWR 3
            for v_in in V_IN:
                loss, rip = buck(v_in, v_env, i)
                p_conv = sum(loss.values())
                i_in = (v_env * i + p_conv) / v_in + I_BASE
                p_input = {k: i_in ** 2 * r for k, r in INPUT.items()}
                rows[f"{case}, {v_in:g} V"] = {
                    "v_env_V": round(v_env, 2), "i_dc_A": round(i, 2), "loss_W": {k: round(x, 3) for k, x in loss.items()},
                    "converter_W": round(p_conv, 2), "i_in_A": round(i_in, 2),
                    "input_path_W": {k: round(x, 3) for k, x in p_input.items()},
                    "ss34_W": round(SS34_VF * i_in, 2), **{k: round(float(x), 3) for k, x in rip.items()}}
                w = worst.setdefault(f"{case}, {v_in:g} V", {})
                for k, x in (("converter_W", p_conv), ("i_in_A", i_in), ("i_dc_A", i),
                             ("input_cap_Arms", rip["input_cap_Arms"]), ("c2_ripple_Arms", rip["c2_ripple_Arms"])):
                    w[k] = round(float(max(w.get(k, 0), x)), 2)
        res["bands"][band] = rows
    res["worst"] = worst
    i_max = max(parts[b]["parts"]["RF choke"]["i_dc_swr3_A"] for b in parts)
    res["current_measurement"] = {"V_per_A": R_SHUNT * INA_GAIN, "full_scale_A": round(ADC_FS / (R_SHUNT * INA_GAIN), 2),
                                  "at_swr3_V": round(i_max * R_SHUNT * INA_GAIN, 2),
                                  "shunt_W_at_25W": round(max(parts[b]["parts"]["RF choke"]["i_dc_A"] for b in parts) ** 2
                                                          * R_SHUNT, 2),
                                  "shunt_W_at_swr3": round(i_max ** 2 * R_SHUNT, 2)}
    res["L1_at_swr3"] = {"i_A": round(i_max, 2), "i_sat10_A": L1["i_sat10"], "i_sat30_A": L1["i_sat30"]}
    res["pa25_converter_W"] = PA25_CONVERTER_W
    OUT.mkdir(exist_ok=True)
    (OUT / "supply25.json").write_text(json.dumps(res, indent=1, ensure_ascii=False) + "\n", encoding="utf-8",
                                       newline="\n")
    for case, w in worst.items():
        print(f"{case:16s}", w)
    print("current measurement:", res["current_measurement"])
    x = res["bands"]["80m"]["50 ohm, 13.8 V"]
    print("80 m, 25 W, 13.8 V:", x["v_env_V"], "V", x["i_dc_A"], "A", x["loss_W"], "input path", x["input_path_W"])


if __name__ == "__main__":
    main()
