"""OSW v0.3, the 25 W board: polar transmitter with one EPC2052 per band, each with its own LMG1020 driver, network and
relay, under one heat sink, and an envelope converter for 3.5 A (since 21 December 2026). The first build fits the
transmitter of 20 m and of 11+10 m (TX_FITTED); the receiver has every band.

Here are the circuits that only this board has and what it sets in the shared ones; those come from design.py in the
folder above, which also explains how a part is written.
"""
import design as shared
from boards import Board
from design import (BANDS, C0402, C0402_NO, C1206, C1210, DIODES, FILM_L, FILM_S, L78M05, R0603_NO, R0805, R1206, R2512,
                    SOIC14, SS34, T68, T68_2, T68_6, T106, T106_2, T106_6, T106_17, TI, TP, C, L, Part, R, Sheet,
                    band_relay, src)

BOARD = Board("25w")
REV, DATE = "0.3-draft", "2026-12-27"               # title block
COMMENTS = ["Draft, not reviewed: values are first cuts (hardware/README.md)",
            "Source: tools/schgen/design.py and sheets.py; do not edit in KiCad"]
TITLE = "OpenShortWave OSW v0.3"                    # on the root sheet, with its note
NOTE = (
    "Product board at 25 W, routed on 23 December 2026, not reviewed by an expert and not for ordering yet. 80, 40, 20 "
    "and 10 m, relay-switched (11 m transmit only with JP203 cut, into a dummy\n"
    "load). First build: receive on every band, transmit on 20 m and 11+10 m (the stages and networks of 80 and 40 m not "
    "fitted). Polar transmitter (Si5351 phase path, envelope buck, class E PA of\n"
    "one EPC2052 per band under one heat sink), Tayloe receiver and 24-bit codec (its DAC drives the audio) around a "
    "Raspberry Pi Pico 2; 4-inch TFT with touch. Sheet pins and the labels\n"
    "next to them connect the sheets; power rails are global. Values are first cuts; the class E stages, the envelope "
    "filter and the band filters are simulated (sim/pa, sim/filters).")
TX_FITTED = ("20", "10")           # transmitter stages, networks and their relays fitted in the first build (the
                                   # owner, 21 December 2026); the others DNP. All four: BANDS.
ACC_FITTED = False                 # the accessory port J903 and its parts in the first build: not fitted, it is
                                   # optional (the owner, 22 December 2026)

# --------------------------------------------------------------------------- power
power = shared.power(
    "Barrel jack or screw terminal (5 A, 13.8 V supply). Polyfuse, P-channel MOSFET against reverse\n"
    "polarity, TVS. Q101 conducts when the input has the right polarity (R103 pulls its gate to ground, D104 holds\n"
    "V_GS at 12 V) and blocks a reversed input; at 3 A it loses ≈ 0.1 W, an SS34 would lose 1.5 W. F101 holds 5 A at\n"
    "23 °C (4.2 A at 40 °C) and trips at 10 A; its 16 V are the top of the input range, D102 clamps above.", [
        Part("Device:Polyfuse", "F101", "5 A hold", "Fuse:Fuse_2920_7451Metric", {"1": "VIN_RAW", "2": "VIN_F"}, rot_=90,
             fields=src("MF-LSMF500/16X-2", "Bourns")),
        Part("Transistor_FET:SUD50P04-08", "Q101", "IPD50P04P4L-11", "Package_TO_SOT_SMD:TO-252-3_TabPin2",
             {"G": "Q101_G", "D": "VIN_F", "S": "+VIN"}, fields=src("IPD50P04P4L11ATMA1", "Infineon")),
        R("R103", "10k", "Q101_G", "GND"),
        Part("Device:D_Zener", "D104", "BZT52C12", "Diode_SMD:D_SOD-123", {"K": "+VIN", "A": "Q101_G"}, rot_=90,
             fields=src("BZT52C12-7-F", DIODES)),
    ],
    "≈ 1.3 W at 13.8 V, a little more while transmitting (two more relays; the gate drivers of the PA\n"
    "have U805, sheet PA):")

# --------------------------------------------------------------------------- MCU
mcu = shared.mcu(
    BOARD,
    "BANDxx: low-pass and band-pass relay of a band (also in receive). PANxx: the relay at the output\n"
    "of its class E network and the clock of its stage (U802, sheet PA), only while transmitting. After reset the\n"
    "TCA9555 pins are inputs with 100 kΩ pull-ups: R212–R219 hold the inputs of U205 at 0.3 V (off below 0.6 V),\n"
    "so every relay stays off; R205 keeps the PA off until the firmware has set a band. Relays switch only with\n"
    "V_ENV at 0 and the drive off: G6K contacts must not switch RF power.",
    p00="GND")

# --------------------------------------------------------------------------- envelope
LFPAK_SYM, LFPAK56 = "Transistor_FET:PSMN5R2-60YL", "Package_TO_SOT_SMD:LFPAK56"
PSMN = src("PSMN7R5-30YLDX", "Nexperia")
envelope = Sheet("Envelope", "envelope.kicad_sch", "Envelope modulator: synchronous buck 384 kHz, LC order 4", [
    ("Half bridge", "Center-aligned PWM from the Pico with dead time. U701 (UCC27282) drives two N-FETs, the high one\n"
     "from the bootstrap capacitor C711 (diode on chip): ENV_PWM_H high turns Q701 on, ENV_PWM_L high Q702. R701/R702\n"
     "hold both inputs low, so both FETs stay off without 3.3 V, in reset and while the Pico boots; U701 also refuses\n"
     "both inputs high. R706 and D702 keep a surge on +VIN (D102 lets 26 V through) below the 20 V that U701 stands.\n"
     "C703 and C708–C710 right at the half bridge carry its ripple current (1.5 A rms, 3.3 A for moments into SWR 3).\n"
     "R709/C712: snubber at the switch node, only if its edges ring.", [
        Part("osw:UCC27282", "U701", "UCC27282", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", {
            "VDD": "VDD_ENV", "VSS": "GND", "HI": "ENV_PWM_H", "LI": "ENV_PWM_L", "HB": "HB_ENV", "HO": "HO_ENV",
            "HS": "SW_ENV", "LO": "LO_ENV"}, fields=src("UCC27282DR", TI)),
        R("R706", "47", "+VIN", "VDD_ENV", R1206),
        Part("Device:D_Zener", "D702", "SMAJ15A", "Diode_SMD:D_SMA", {"K": "VDD_ENV", "A": "GND"}, rot_=90,
             fields=src("824500151", alt=("Littelfuse", "SMAJ15A"))),
        C("C701", "1µ 25V", "VDD_ENV", "GND"), C("C702", "100n", "VDD_ENV", "GND"),
        Part("power:PWR_FLAG", "#FLG12", "PWR_FLAG", "", {"1": "VDD_ENV"}),
        C("C711", "100n", "HB_ENV", "SW_ENV"),
        R("R707", "10", "HO_ENV", "GATE_H"), R("R708", "2.2", "LO_ENV", "GATE_L"),
        R("R701", "4.7k", "ENV_PWM_H", "GND"), R("R702", "4.7k", "ENV_PWM_L", "GND"),
        Part(LFPAK_SYM, "Q701", "PSMN7R5-30YLD", LFPAK56, {"G": "GATE_H", "D": "+VIN", "S": "SW_ENV"}, fields=PSMN),
        Part(LFPAK_SYM, "Q702", "PSMN7R5-30YLD", LFPAK56, {"G": "GATE_L", "D": "SW_ENV", "S": "GND"}, fields=PSMN),
        *[C(f"C{n}", "10µ 25V", "+VIN", "GND", C1210) for n in (703, 708, 709, 710)],
        C("C713", "100n", "+VIN", "GND"),
        R("R709", "4.7", "SW_ENV", "SNUB_ENV", R1206, dnp=True), C("C712", "1n C0G", "SNUB_ENV", "GND", dnp=True),
        TP("TP701", "SW_ENV"),
    ]),
    ("LC low-pass, order 4, 40 kHz", "22 µH / 1.5 µF / 15 µH / 330 nF and the RF bypass capacitors at the chokes of the\n"
     "PA (sheet PA: 89 nF with every band fitted, 20 nF in the first build). Into the 3.1–4.3 Ω of the stage at 25 W it\n"
     "stays within −1.8 and +0.8 dB up to 20 kHz, falls by 3 dB at 42 kHz and by 81–83 dB at 384 kHz (sim/pa). Film\n"
     "capacitors: X7R would add distortion. D701 clamps VENV_F to +VIN if the load drops away while transmitting.\n"
     "R703 and U702: 0.4 V per A at I_PA, full scale 8.25 A (R703: 0.19 W at 25 W, 1 W for moments into SWR 3).", [
        L("L701", "22µ", "SW_ENV", "ENV1", "Inductor_SMD:L_Wuerth_HCI-2212", fields=src("74435582200")),
        C("C704", "1.5µ 250V PP", "ENV1", "GND", FILM_L),
        L("L702", "15µ", "ENV1", "VENV_F", "Inductor_SMD:L_Wuerth_HCI-1890", fields=src("74435571500")),
        C("C705", "330n 250V PET", "VENV_F", "GND", FILM_S),
        Part("Diode:SS34", "D701", "SS34", "Diode_SMD:D_SMA", {"A": "VENV_F", "K": "+VIN"}, fields=SS34),
        R("R703", "20m 1% 1W", "VENV_F", "VENV", R2512),
        Part("Amplifier_Current:INA180A1", "U702", "INA180A1", "Package_TO_SOT_SMD:SOT-23-5", {
            "+": "VENV_F", "-": "VENV", "V+": "+3V3", "GND": "GND", "": "I_PA"}, fields=src("INA180A1IDBVR", TI)),
        C("C706", "100n", "+3V3", "GND"),
        R("R704", "47k", "VENV", "VENV_SENSE"), R("R705", "10k", "VENV_SENSE", "GND"), C("C707", "100n", "VENV_SENSE", "GND"),
        TP("TP702", "VENV"),
    ]),
])

# --------------------------------------------------------------------------- PA
# IPC level C (dense): the same lands as level B with the courtyard 0.5 mm tighter, so that the supply
# capacitors and gate resistors can sit right at the balls (placement.py, pa_stages); KiCad's footprint copied without its
# silkscreen outline, like the capacitors and resistors of the gate loop (footprints.py)
LMG1020_FP = "osw:Texas_DSBGA-6_0.855x1.255mm_Layout2x3_P0.4mm_LevelC_NoOutline"
GATE_R = {"80": "4.7", "40": "3.9", "20": "2.7", "10": "5.6"}       # in OUTH and in OUTL; 10 m: two in parallel
# 80 and 40 m: slower edges keep the gate below 6 V with the loop inductances of the layout (sim/pa/pa25.py)
VENV_BYPASS = {"80": "47n C0G 50V", "40": "22n C0G 50V", "20": "10n C0G 50V", "10": "10n C0G 50V"}
BAND_NAME = {"80": "80 m", "40": "40 m", "20": "20 m", "10": "11 m and 10 m"}
AND_PINS = (("1", "2", "3"), ("4", "5", "6"), ("9", "10", "8"), ("12", "13", "11"))   # units 1-4 of the 74AHCT08
AHCT08 = src("SN74AHCT08DR", TI)


def stage(i, b):
    """Class E stage of band b, designators 8(i+1)x: the LMG1020 returns on its Kelvin source SKb, a net of its own that
    meets GND only inside the EPC2052; RF choke and its bypass at the drain PAb_D, which the network takes over."""
    x, n = b not in TX_FITTED, f"8{i + 1}"
    parts = [
        R(f"R{n}5", "33", f"CK{b}", f"IN{b}", dnp=x),
        Part("Driver_FET:LMG1020YFF", f"U{n}1", "LMG1020", LMG1020_FP, {
            "V_{DD}": "+5VP", "GND": f"SK{b}", "IN+": f"IN{b}", "IN-": "DRV_DIS", "OUTH": f"OH{b}", "OUTL": f"OL{b}"},
             dnp=x, fields=src("LMG1020YFFR", TI)),
        C(f"C{n}1", "100n 16V", "+5VP", f"SK{b}", C0402_NO, dnp=x),
        C(f"C{n}2", "1µ 10V", "+5VP", f"SK{b}", C0402_NO, dnp=x),
        C(f"C{n}4", "1n", "DRV_DIS", f"SK{b}", C0402, dnp=x),
        R(f"R{n}1", GATE_R[b], f"OH{b}", f"G{b}", R0603_NO, dnp=x),
        R(f"R{n}2", GATE_R[b], f"OL{b}", f"G{b}", R0603_NO, dnp=x),
        *([R(f"R{n}3", "5.6", f"OH{b}", f"G{b}", R0603_NO, dnp=x),
           R(f"R{n}4", "5.6", f"OL{b}", f"G{b}", R0603_NO, dnp=x)]
          if b == "10" else []),
        Part("osw:EPC2052", f"Q{n}1", "EPC2052", "osw:EPC2052",
             {"G": f"G{b}", "SK": f"SK{b}", "D": f"PA{b}_D", "S": "GND"}, dnp=x, fields=src("EPC2052", "EPC")),
        Part("power:PWR_FLAG", f"#FLG{8 + i:02d}", "PWR_FLAG", "", {"1": f"SK{b}"}),
        L(f"L{n}1", "3µ T68-2 23t", "VENV", f"PA{b}_D", T68, fields=T68_2, dnp=x),
        C(f"C{n}3", VENV_BYPASS[b], "VENV", "GND", C1206, dnp=x),
        TP(f"TP{n}1", f"PA{b}_D"),
    ]
    drive = {"10": "Two 5.6 Ω in parallel in OUTH and in OUTL (0.14 W of gate drive at 29.7 MHz)",
             "20": "2.7 Ω in OUTH and in OUTL (data sheet: at least 2 Ω)"}.get(
        b, f"{GATE_R[b]} Ω in OUTH and in OUTL keep the gate below 6 V")
    note = (f"Kelvin source: driver and capacitors return on SK{b} to bumps 2 and 3 of Q{n}1, next to the gate; SK{b}\n"
            f"meets GND only inside the die. {drive}. L{n}1 feeds V_ENV\n"
            f"to the drain PA{b}_D, C{n}3 is its RF bypass and part of the envelope filter. Only parts below 1.06 mm\n"
            f"under the heat sink: 0402 and 0603, the bare dies." + ("" if b in TX_FITTED else
                                                                     " Not fitted in the first build (DNP)."))
    return (f"{BAND_NAME[b]}: EPC2052 and LMG1020", note, parts)


pa = Sheet("PA", "pa.kicad_sch", "Class E PA: one EPC2052 per band, one heat sink", [
    ("Drive and interlock", "Si5351 CLK2 (CLK_TX) clocks the stage of one band: a gate of U802 passes it only while\n"
     "the network relay of its band is on (PANxx, sheet MCU), so one transistor switches at a time. R804 holds CLK_TX\n"
     "low while the Si5351 output is off. The 74AHCT08 on 5 V reads the 3.3 V levels (TTL inputs); R815–R845 at the\n"
     "drivers damp the long tracks.", [
        *[Part("74xx:74LS08", "U802", "74AHCT08", SOIC14, {a: "CLK_TX", c: f"PAN{b}", y: f"CK{b}"}, unit=u + 1,
               fields=AHCT08) for u, (b, (a, c, y)) in enumerate(zip(BANDS, AND_PINS))],
        Part("74xx:74LS08", "U802", "74AHCT08", SOIC14, {"VCC": "+5VP", "GND": "GND"}, unit=5, fields=AHCT08),
        C("C802", "100n", "+5VP", "GND"),
        R("R804", "10k", "CLK_TX", "GND"),
    ]),
    ("Gate driver supply +5VP", "U805 (as U101) makes a 5 V rail of its own for the four LMG1020 and U802: on 11+10 m\n"
     "the driver draws ≈ 120 mA, which would take U101 to 3.3 W. U805 dissipates ≈ 1.1 W at 13.8 V while\n"
     "transmitting on 10 m: ground copper at its tab. C803 is the reservoir at the drivers.", [
        Part("Regulator_Linear:L7805", "U805", "L78M05CDT", "Package_TO_SOT_SMD:TO-252-3_TabPin2",
             {"IN": "+VIN", "GND": "GND", "OUT": "+5VP"}, fields=L78M05),
        C("C804", "330n", "+VIN", "GND"), C("C805", "10µ", "+5VP", "GND", C1206),
        C("C803", "10µ", "+5VP", "GND", C1206), TP("TP803", "+5VP"),
    ]),
    ("Delay of the drive", "PA_EN_N reaches IN− of the four drivers through R805/C806 and the Schmitt trigger U804\n"
     "(DRV_DIS, high = drive off). At a reset R205 pulls PA_EN_N high at once and R701/R702 stop the converter: the\n"
     "drive runs on for at least 0.38 ms (0.8 ms typical, 1.9 ms at most) while V_ENV falls below 0.5 V in 0.12 ms\n"
     "(sim/pa, firmware limits). Enabling takes 0.4–0.8 ms. Firmware: V_ENV only 1.5 ms after PA_EN_N goes low;\n"
     "PA_EN_N high only once V_ENV is below 0.5 V; relays 2 ms after that. R806 (1 kΩ) keeps the current into the\n"
     "drivers below 2.7 mA when USB alone supplies the Pico and +5VP is off; enabled, IN− stays below 0.21 V.", [
        R("R805", "10k", "PA_EN_N", "DRV_RC"), C("C806", "47n", "DRV_RC", "GND"),
        Part("74xGxx:74LVC1G17", "U804", "74LVC1G17", "Package_TO_SOT_SMD:SOT-23-5",
             {"2": "DRV_RC", "4": "DRV_DLY", "3": "GND", "5": "+3V3"}, fields=src("SN74LVC1G17DBVR", TI)),
        C("C807", "100n", "+3V3", "GND"),
        R("R806", "1k", "DRV_DLY", "DRV_DIS"), TP("TP802", "DRV_DIS"),
    ]),
    *[stage(i, b) for i, b in enumerate(BANDS)],
    ("Temperature and heat sink", "U803 sits 2 mm behind the heat sink: the firmware adds 19 K/W times the loss of the\n"
     "transistor (sim/pa, heat path). HS801: Fischer SK 04, 37.5 mm, on the four dies over pieces of Würth WE-TGF\n"
     "40115005 (0.5 mm, 4 × 4 mm). MP801–MP805: Würth WA-SMST spacers, 1 mm, 3.3 mm hole; M3 × 6 screws with washers\n"
     "come from below into threads cut in the base, and the washers on the ground rings under the board put the heat\n"
     "sink at ground. MP804 and MP805, at the front corners, also hold the board on the case (a male-female M3 hex\n"
     "spacer from below instead of the screw).", [
        *shared.TEMP_SENSOR,
        Part("Mechanical:Heatsink", "HS801", "SK 04 37.5mm", "osw:Heatsink_Fischer_SK04_37.5mm", {},
             fields=src("SK 04 37,5 SA", "Fischer Elektronik")),
        *[Part("Mechanical:MountingHole_Pad", f"MP80{j}", "WA-SMST 1mm", "osw:Mounting_Wuerth_WA-SMST-3.3mm_H1mm_GND",
               {"1": "GND"}, fields=src("9774010960R")) for j in range(1, 6)],
    ]),
])

# --------------------------------------------------------------------------- RF out
rfout = Sheet("RF out", "rfout.kicad_sch", "T/R relay, coupler, measurement tap, accessory port", [
    shared.TR_RELAY,
    shared.coupler(
        "T901 FT37-43: the line is the 1-turn primary, 10-turn secondary. Directivity is\n"
        "calibrated in firmware with a dummy load. R904/R906 with R918/R919 halve the detector voltages: FWD ≈ 2.0 V at\n"
        "25 W, full scale of the ADC at 63–65 W. R901/R902 dissipate 0.12 W at 25 W, 0.21 W into SWR 2: 2512. L901 is\n"
        "the DC return of both detectors (on every band at least ten times the impedance of C906).",
        c906="200p C0G", r901=R2512, r904="10k",
        divider=[R("R918", "10k", "FWD", "GND"), R("R919", "10k", "REF", "GND")]),
    shared.measurement_tap(
        "≈ −91 dB from the antenna line: at 25 W the detector sees what it saw from v0.2 at 5 W,\n"
        "15–18 dB below its full scale (sim/qsd). R911 also sets the impedance at RX_RF, so it scales the K901 leak\n"
        "alike. Adjust on the bench. R908 dissipates 0.26 W at 25 W, 0.58 W into SWR 3: 2512.",
        r908=("4.7k", R2512), r909=("120", R0805), r910=("1k", R0805), r911=("1.2", R1206)),
    shared.accessory_port(
        "Accessory port",
        "J903: 2 × 5 box header on the back, behind the controls, for a ribbon cable to an accessory\n"
        "such as the antenna tuner under the board or an external PA (RF on its own BNC cable). Every signal\n"
        "wire lies between two ground wires: 1 +5 V, 3 SDA, 5 SCL, 7 TR,\n"
        "9 free, the even pins GND. I²C behind U901, which isolates a shorted or stuck cable from the internal bus and\n"
        "frees it with clock pulses. +5 V through F901 (draw ≤ 50 mA: U101 already runs warm). TR is the 3.3 V logic\n"
        "level, high while transmitting, through R917 and C916: the PA keys itself. The firmware raises TR before it\n"
        "drives the PA and drops it after. Not fitted in the first build (DNP): nothing else hangs on these parts.",
        fitted=ACC_FITTED),
])

# --------------------------------------------------------------------------- band filters
# Class E output network of each band at 25 W (sim/pa/pa25.py, NET["1 x EPC2052"]): shunt C at the drain, series C,
# series L, output C; the relay at the output joins the band to PA_OUT. Every capacitor C0G 200 V in 1206, the series
# and output capacitors two in parallel (3 A), the shunt capacitor of 80 m four and of 40 m three (12.6 A on 80 m).
PA_NOTE = {
    "80": "Weighted to the bottom of the band (CW, FT8): at least 25.9 W at V_ENV = 11 V across 3.5–3.8 MHz. Series C "
          "30 nF instead of the computed 33 nF, which the turns of L1101 take up when the power is tuned.",
    "40": "At least 26.1 W at V_ENV = 11 V across the band. Series C 20 nF instead of the computed 22 nF, which the "
          "turns of L1111 take up when the power is tuned.",
    "20": "At least 25.2 W at V_ENV = 11 V across the band. Tune the power with the turns of L1121.",
    "10": "Weighted to 26.965–27.405 MHz and 28.0–28.5 MHz: 25–30 W up to 29.0 MHz, 19.5 W at 29.7 MHz. The transistor, "
          "its tracks and the heat sink give most of the shunt C; C1131 trims it. 11 m only into a dummy load (JP203).",
}
PA_NET = {   # band: shunt C (each), series C (each), (series L: tuned value and winding, core), output C
    "80": (("680p",) * 4, ("15n",) * 2, ("0.68µ T106-2 7t", T106_2), ("1.8n", "1.5n")),
    "40": (("270p",) * 3, ("10n",) * 2, ("0.39µ T106-6 6t", T106_6), ("820p", "680p")),
    "20": (("330p",), ("4.7n",) * 2, ("0.19µ T106-6 4t", T106_6), ("560p", "270p")),
    "10": (("4.7p",), ("2.2n",) * 2, ("0.095µ T106-17 4t", T106_17), ("270p", "120p")),
}


def _panet(i, b):
    sh, se, (ls, core), out = PA_NET[b]
    x, d, s, o = b not in TX_FITTED, f"PA{b}_D", f"PA{b}_S", f"PA{b}_O"
    return [*[C(f"C11{i}{n}", f"{v} C0G 200V", d, "GND", C1206, dnp=x) for n, v in zip((1, 4, 5, 6), sh)],
            *[C(f"C11{i}{n}", f"{v} C0G 200V", d, s, C1206, dnp=x) for n, v in zip((2, 7), se)],
            L(f"L11{i}1", ls, s, o, T106, fields=core, dnp=x),
            *[C(f"C11{i}{n}", f"{v} C0G 200V", o, "GND", C1206, dnp=x) for n, v in zip((3, 8), out)],
            band_relay(f"K11{i}1", f"PAN{b}_N", "PA_OUT", o, "PA_OUT", o, dnp=x)]


panet = Sheet("PA networks", "pa_net.kicad_sch", "Class E output network of each band, a relay at its output", [
    (BAND_NAME[b], f"From the drain PA{b}_D (sheet PA) to the relay K11{i}1, whose two contacts in parallel (2 A) join "
     f"the output to PA_OUT. {PA_NOTE[b]}" + ("" if b in TX_FITTED else " Not fitted in the first build (DNP)."),
     _panet(i, b)) for i, b in enumerate(BANDS)])

# The low-pass of 200 V capacitors and inductors on T68: they lose 0.38-0.47 W at 25 W; a T37 would reach 86-94 °C
LPF = {   # band: C1, L2, C3, L4; an inductor as (value, footprint, core)
    "80": ("820p", ("2.6µ T68-2 21t", T68, T68_2), "1.5n", ("2.8µ T68-2 22t", T68, T68_2)),
    "40": ("470p", ("1.39µ T68-6 17t", T68, T68_6), "820p", ("1.54µ T68-6 18t", T68, T68_6)),
    "20": ("220p", ("0.67µ T68-6 12t", T68, T68_6), "390p", ("0.74µ T68-6 13t", T68, T68_6)),
    "10": ("110p", ("0.34µ T68-6 9t", T68, T68_6), "200p", ("0.38µ T68-6 9t", T68, T68_6)),
}
lowpass = shared.lowpass(
    LPF, volts=200, note=" Up to 150 V at its capacitors into SWR 3\nat 25 W: C0G 200 V.")

# --------------------------------------------------------------------------- front panel
front = shared.front(
    BOARD, 11,
    "Mounting holes on GND (case ground). H5 and H7 sit under the rear corners of the display, H6 in\n"
    "front of the encoder; the display stands on H3, H5, H7 and H8, and H8 holds only the display. H4\n"
    "sits on the right edge between the low-pass bank and the networks (v0.2: the front right corner).\n"
    "At the front right the spacers MP804 and MP805 of the heat sink (sheet PA) hold the board, with a\n"
    "male-female M3 hex spacer from below that screws into the heat sink. H9 beside the antenna jack and\n"
    "H10 at the rear edge, H11 between the low-pass bank and the networks (sim/mech).")

SHEETS = [power, mcu, shared.SYNTH, shared.receiver(BOARD), shared.CODEC, envelope, pa, rfout, front, panet, lowpass,
          shared.BANDPASS]
