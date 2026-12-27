"""OSW v0.2, the 5 W board: polar transmitter with three BS170 in class E, the networks of the bands switched at the
drain, and an envelope converter for 0.5 A; every part fitted except a few options a measurement decides (10 December
2026).

Here are the circuits that only this board has and what it sets in the shared ones; those come from design.py in the
folder above, which also explains how a part is written.
"""
import design as shared
from boards import Board
from design import (BANDS, C1206, C2220, FITTED, FT50, ONSEMI, R0805, R1206, SS34, T37, T37_6, T50_2, T68, T68_6, TI, TP,
                    C, L, Part, R, Sheet, band_relay, src)

BOARD = Board("5w")
REV, DATE = "0.2-draft", "2026-12-11"               # title block
COMMENTS = ["Draft, not reviewed: values are first cuts (hardware/README.md)",
            "Parts and connections: tools/schgen/design.py; edit in KiCad from now on"]
TITLE = "OpenShortWave OSW v0.2"                    # on the root sheet, with its note
NOTE = (
    "Product board, draft of 10 December 2026, not reviewed and not for ordering. 80, 40, 20 and 10 m (11 m receive "
    "only), relay-switched, all bands fitted. Polar transmitter (Si5351 phase path,\n"
    "envelope buck, class E PA), Tayloe receiver and 24-bit codec (its DAC drives the audio) around a Raspberry Pi Pico 2; "
    "4-inch TFT with touch. Sheet pins and the labels\n"
    "next to them connect the sheets; power rails are global. Values are first cuts; the class E stage, the envelope "
    "filter and the band filters are simulated (sim/pa, sim/filters).")
BS170 = src("BS170", ONSEMI)
PA_C805 = "6.8p C0G 200V"            # shunt capacitor shared by the class E networks of all bands (sheet PA)

# --------------------------------------------------------------------------- power
power = shared.power(
    "Barrel jack or screw terminal. Polyfuse, series Schottky against reverse polarity, TVS.", [
        Part("Device:Polyfuse", "F101", "1.5 A hold", "Fuse:Fuse_1812_4532Metric", {"1": "VIN_RAW", "2": "VIN_F"}, rot_=90,
             fields=src("MF-MSMF150/24X-2", "Bourns")),
        Part("Diode:SS34", "D101", "SS34", "Diode_SMD:D_SMA", {"A": "VIN_F", "K": "+VIN"}, fields=SS34),
    ],
    "≈ 1.3 W at 13.8 V, up to ≈ 2.3 W while transmitting:")

# --------------------------------------------------------------------------- MCU
mcu = shared.mcu(
    BOARD,
    "BANDxx: low-pass and band-pass relay of a band (also in receive). PANxx: its class E network,\n"
    "only while transmitting. After reset the TCA9555 pins are inputs with 100 kΩ pull-ups: R212–R219 hold the\n"
    "inputs of U205 at 0.3 V (off below 0.6 V), so every relay stays off; R205 keeps the PA off until the firmware\n"
    "has set a band. Relays switch only while PA_EN_N is high: G6K contacts must not switch RF power.")

# --------------------------------------------------------------------------- envelope
envelope = Sheet("Envelope", "envelope.kicad_sch", "Envelope modulator: synchronous buck 384 kHz, LC order 4", [
    ("Half bridge", "Center-aligned PWM from the Pico with dead time. U701 inverts channel A: ENV_PWM_H high turns\n"
     "the P-FET on, ENV_PWM_L high the N-FET. R701/R702 hold both inputs low, so both FETs stay off without 3.3 V,\n"
     "in reset and while the Pico boots. 4.7k also beats the input leakage of RP2350 erratum E9 (≤ 120 µA: < 0.6 V).", [
        Part("Driver_FET:TC4428xOA", "U701", "TC4428", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", {
            "V_{DD}": "+VIN", "GND": "GND", "IN_A": "ENV_PWM_H", "IN_B": "ENV_PWM_L", "~{OUT_A}": "GATE_H",
            "OUT_B": "GATE_L"}, fields=src("TC4428COA", "Microchip")),
        C("C701", "1µ 25V", "+VIN", "GND"), C("C702", "100n", "+VIN", "GND"),
        R("R701", "4.7k", "ENV_PWM_H", "GND"), R("R702", "4.7k", "ENV_PWM_L", "GND"),
        Part("Transistor_FET:IRLML9301", "Q701", "IRLML9301", "Package_TO_SOT_SMD:SOT-23", {"G": "GATE_H", "S": "+VIN", "D": "SW_ENV"},
             fields=src("IRLML9301TRPBF", "Infineon")),
        Part("Transistor_FET:IRLML0030", "Q702", "IRLML0030", "Package_TO_SOT_SMD:SOT-23", {"G": "GATE_L", "S": "GND", "D": "SW_ENV"},
             fields=src("IRLML0030TRPBF", "Infineon")),
        C("C703", "10µ 25V", "+VIN", "GND", C1206), TP("TP701", "SW_ENV"),
    ]),
    ("LC low-pass, Butterworth order 4, 40 kHz", "Tuned for the DC load of 20 Ω that the class E stage presents (sim/pa).\n"
     "C0G: X7R would add distortion (C704, 330 nF C0G 50 V, comes in 2220). The last capacitor (78 nF) is C705 plus\n"
     "C804 at the PA's RF choke (sheet PA); the choke is part of the last stage. D701 clamps VENV_F to +VIN if the\n"
     "load drops away while transmitting (reset, flashing): the filter would ring up to ≈ 29 V (U702: 26 V max.),\n"
     "with D701 to ≈ 14 V.", [
        Part("Device:L", "L701", "120µ 1A", "Inductor_SMD:L_Bourns_SRR1260", {"1": "SW_ENV", "2": "ENV1"}, rot_=90,
             fields=src("744771212", alt=("Bourns", "SRR1260-121M"))),
        C("C704", "330n C0G 50V", "ENV1", "GND", C2220),
        Part("Device:L", "L702", "82µ 1A", "Inductor_SMD:L_Bourns_SRR1260", {"1": "ENV1", "2": "VENV_F"}, rot_=90,
             fields=src("744771182", alt=("Bourns", "SRR1260-820M"))),
        C("C705", "68n C0G 50V", "VENV_F", "GND", C1206),
        Part("Diode:SS34", "D701", "SS34", "Diode_SMD:D_SMA", {"A": "VENV_F", "K": "+VIN"}, fields=SS34),
        R("R703", "0.1 1%", "VENV_F", "VENV", R1206),
        Part("Amplifier_Current:INA180A1", "U702", "INA180A1", "Package_TO_SOT_SMD:SOT-23-5", {
            "+": "VENV_F", "-": "VENV", "V+": "+3V3", "GND": "GND", "": "I_PA"}, fields=src("INA180A1IDBVR", TI)),
        C("C706", "100n", "+3V3", "GND"),
        R("R704", "47k", "VENV", "VENV_SENSE"), R("R705", "10k", "VENV_SENSE", "GND"), C("C707", "100n", "VENV_SENSE", "GND"),
        TP("TP702", "VENV"),
    ]),
])

# --------------------------------------------------------------------------- PA
pa = Sheet("PA", "pa.kicad_sch", "Class E PA: 3 × BS170 and their driver", [
    ("Drive", "Si5351 CLK2 (CLK_TX) drives six buffers of the 74ACT244, two per gate; PA_EN_N high disables them.\n"
     "R804 holds CLK_TX low while the Si5351 output is off (high impedance), so the buffer inputs never float.", [
        Part("74xx:74AHCT244", "U802", "74ACT244", "Package_SO:SOIC-20W_7.5x12.8mm_P1.27mm", {
            "VCC": "+5V", "GND": "GND", "1OE": "PA_EN_N", "2OE": "PA_EN_N",
            "1A0": "CLK_TX", "1A1": "CLK_TX", "1A2": "CLK_TX", "1A3": "GND",
            "2A0": "CLK_TX", "2A1": "CLK_TX", "2A2": "CLK_TX", "2A3": "GND",
            "1Y0": "G1", "2Y0": "G1", "1Y1": "G2", "2Y1": "G2", "1Y2": "G3", "2Y2": "G3", "1Y3": None, "2Y3": None},
             fields=src("SN74ACT244DWR", TI)),
        C("C802", "100n", "+5V", "GND"), C("C803", "10µ", "+5V", "GND", C1206),
        R("R801", "10k", "G1", "GND"), R("R802", "10k", "G2", "GND"), R("R803", "10k", "G3", "GND"),
        R("R804", "10k", "CLK_TX", "GND"),
    ]),
    ("Class E stage", "R_E = 16.6 Ω on every band, so the envelope filter always sees the same load (≈ 20 Ω DC).\n"
     "The output network of each band (sheet PA networks) is switched in at the DRAIN node. C805 is the shunt\n"
     "capacitance they share: with the FETs, the open relay contacts and the tracks it is the whole shunt C of\n"
     "10 m. C804 is the RF bypass and part of the envelope filter. Firmware: V_ENV ≤ 11 V and the drain ≤ 54 V\n"
     "(BS170: 60 V), so full V_ENV up to SWR 2.0 (80 m), 1.8 (20 m), 1.4 (10 m), 1.3 (40 m), lower above; stage\n"
     "loss ≤ 1.5 W on average (sim/pa/thermal.py).", [
        Part("Transistor_FET:BS170", "Q801", "BS170", "Package_TO_SOT_THT:TO-92_Inline", {"G": "G1", "D": "DRAIN", "S": "GND"},
             fields=BS170),
        Part("Transistor_FET:BS170", "Q802", "BS170", "Package_TO_SOT_THT:TO-92_Inline", {"G": "G2", "D": "DRAIN", "S": "GND"},
             fields=BS170),
        Part("Transistor_FET:BS170", "Q803", "BS170", "Package_TO_SOT_THT:TO-92_Inline", {"G": "G3", "D": "DRAIN", "S": "GND"},
             fields=BS170),
        L("L801", "15µ FT50-61 15t", "VENV", "DRAIN", FT50, fields=src("5961000301", "Fair-Rite", ("Amidon", "FT-50-61"))),
        C("C804", "10n C0G 50V", "VENV", "GND"),
        C("C805", PA_C805, "DRAIN", "GND", C1206),
        *shared.TEMP_SENSOR, TP("TP801", "DRAIN"), TP("TP802", "G1"),
    ]),
])

# --------------------------------------------------------------------------- RF out
rfout = Sheet("RF out", "rfout.kicad_sch", "T/R relay, coupler, measurement tap, accessory port", [
    shared.TR_RELAY,
    shared.coupler(
        "T901 FT37-43: the line is the 1-turn primary, 10-turn secondary. Directivity is\n"
        "calibrated in firmware with a dummy load. ≈ 2 V forward at 5 W. L901 is the DC return of both detectors\n"
        "(on every band at least ten times the impedance of C906).",
        c906="180p C0G", r901=R0805, r904="4.7k"),
    shared.measurement_tap(
        "≈ −85 dB from the antenna line (5 W: −49 to −44 dBm at the detector, full scale ≈ −38 dBm).\n"
        "R911 also sets the impedance at RX_RF, so it scales the K901 leak alike. Adjust on the bench.\n"
        "R908 dissipates ≈ 0.11 W at 5 W: 1206.",
        r908=("2.2k", R1206), r909=("51", R0805), r910=("1k", R0805), r911=("2.7", R0805)),
    shared.accessory_port(
        "Accessory port: external PA",
        "J903: 2 × 5 box header at the front right, for a ribbon cable to an external PA\n"
        "(RF stays on its own BNC cable). Every signal wire lies between two ground wires: 1 +5 V, 3 SDA, 5 SCL, 7 TR,\n"
        "9 free, the even pins GND. I²C behind U901, which isolates a shorted or stuck cable from the internal bus and\n"
        "frees it with clock pulses. +5 V through F901 (draw ≤ 50 mA: U101 already runs warm). TR is the 3.3 V logic\n"
        "level, high while transmitting, through R917 and C916: the PA keys itself. The firmware raises TR before it\n"
        "drives the PA and drops it after.",
        fitted=True),
])

# --------------------------------------------------------------------------- band filters
# Class E output network of each band: shunt C behind the relay, series C, series L, output C (sim/pa, sim/bands.py).
# Every band: R_E = 16.6 ohm; f0 and X_L chosen so that the stage gives at least 5 W at V_ENV = 11 V across the band.
PA_NOTE = {
    "80": "f0 3.80 MHz, X_L 54 Ω. C1101 is 13 % above the nominal shunt C, for 5 W at 3.5 MHz. "
          "Tune the power by spreading the turns of L1101.",
    "40": "f0 7.15 MHz, X_L 61 Ω. Tune the power by spreading the turns of L1111.",
    "20": "f0 14.26 MHz, X_L 80 Ω. Tune the power by spreading the turns of L1121.",
    "10": "f0 29.7 MHz, X_L 69 Ω. C1131 trims the shunt C, which the transistors dominate on 10 m.",
}
PA_NET = {   # band: shunt C, series C, series L (tuned value, winding), output C, note
    "80": ("470p C0G 200V", "2.7n C0G 200V", "2.27µ T68-6 22t", "1.2n C0G 100V", PA_NOTE["80"]),
    "40": ("180p C0G 200V", "1n C0G 200V", "1.36µ T68-6 17t", "680p C0G 100V", PA_NOTE["40"]),
    "20": ("68p C0G 200V", "270p C0G 200V", "0.89µ T68-6 14t", "330p C0G 100V", PA_NOTE["20"]),
    "10": ("3.3p C0G 200V", "180p C0G 200V", "0.37µ T68-6 9t", "150p C0G 100V", PA_NOTE["10"]),
}
panet = Sheet("PA networks", "pa_net.kicad_sch", "Class E output network of each band, switched at the drain", [
    (f"{b} m", PA_NET[b][4], [
        band_relay(f"K11{i}1", f"PAN{b}_N", "DRAIN", f"PA{b}_D", "PA_OUT", f"PA{b}_O", dnp=b not in FITTED),
        C(f"C11{i}1", PA_NET[b][0], f"PA{b}_D", "GND", C1206, dnp=b not in FITTED),
        C(f"C11{i}2", PA_NET[b][1], f"PA{b}_D", f"PA{b}_S", C1206, dnp=b not in FITTED),
        L(f"L11{i}1", PA_NET[b][2], f"PA{b}_S", f"PA{b}_O", T68, fields=T68_6, dnp=b not in FITTED),
        C(f"C11{i}3", PA_NET[b][3], f"PA{b}_O", "GND", C1206, dnp=b not in FITTED),
    ]) for i, b in enumerate(BANDS)])

LPF = {   # band: C1, L2, C3, L4; an inductor as (value, footprint, core)
    "80": ("820p", ("2.6µ T50-2 23t", FT50, T50_2), "1.5n", ("2.8µ T50-2 24t", FT50, T50_2)),
    "40": ("470p", ("1.39µ T37-6 22t", T37, T37_6), "820p", ("1.54µ T37-6 23t", T37, T37_6)),
    "20": ("220p", ("0.67µ T37-6 15t", T37, T37_6), "390p", ("0.74µ T37-6 16t", T37, T37_6)),
    "10": ("110p", ("0.34µ T37-6 11t", T37, T37_6), "200p", ("0.38µ T37-6 11t", T37, T37_6)),
}
lowpass = shared.lowpass(LPF, volts=100)

# --------------------------------------------------------------------------- front panel
front = shared.front(
    BOARD, 8,
    "Mounting holes on GND (case ground). H1–H7 carry the stack, as on the PA25 and the tuner: H5 and H7\n"
    "under the rear corners of the display, H6 in front of the encoder. The display stands on H3, H5, H7 and\n"
    "H8; H8 holds only the display.")

SHEETS = [power, mcu, shared.SYNTH, shared.receiver(BOARD), shared.CODEC, envelope, pa, rfout, front, panet, lowpass,
          shared.BANDPASS]
