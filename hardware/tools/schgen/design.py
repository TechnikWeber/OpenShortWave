"""OpenShortWave development board v0.1: every part and connection, sheet by sheet (first draft of 3 December 2026).

Part(lib_id, reference, value, footprint, {pin number or pin name: net}). None marks an unconnected pin.
Rails: +VIN (protected input), +5V (linear, buck option), +5VA and +3.3VA (analog LDOs), +3V3 (Pico regulator),
+5VF and +3V3F (front: display and loudspeaker, from U105 and U106 or from +5V through JP102).
"""
from build import Part, Sheet

R0805, C0805, C1206, C1210, C2220 = ("Resistor_SMD:R_0805_2012Metric", "Capacitor_SMD:C_0805_2012Metric",
                                     "Capacitor_SMD:C_1206_3216Metric", "Capacitor_SMD:C_1210_3225Metric",
                                     "Capacitor_SMD:C_2220_5750Metric")
R1206 = "Resistor_SMD:R_1206_3216Metric"
TP_FP = "TestPoint:TestPoint_Loop_D2.50mm_Drill1.0mm"
T37 = "osw:L_Toroid_T37_Vertical"
FT50 = "osw:L_Toroid_T50_Vertical"            # T50 and FT50 cores
T68 = "osw:L_Toroid_T68_Vertical"

# Sources for the BOM (Manufacturer/MPN, Manufacturer 2/MPN 2): Würth Elektronik first wherever it makes the part
# (order codes checked against the Würth datasheets in December 2026), a standard part of another maker second.
# Resistors and capacitors without a Würth part stay generic, without an MPN: the Value field and the footprint give
# value, size and rating. Resistors: thick film, 1 %. C0G capacitors: 5 % (3.3 pF ±0.25 pF, 6.8 pF ±0.5 pF), 50 V
# where the Value field names no voltage. Every other part has a standard part as its first source. The second
# sources of the Würth resistors and capacitors follow the code systems of Yageo (RC), Murata (GRM) and Samsung:
# any part with the same value, size and rating fits.
WE = "Würth Elektronik"
WE_R = {  # WRIS-RSKS thick film, anti-sulfur: 0805 and 1206, 1 %, 0.25 W (330 Ω: 5 %; 0 Ω: jumper)
    (R0805, "0"): "560112120002", (R0805, "10"): "560112120008", (R0805, "100"): "560112120020",
    (R0805, "330"): "560112120014", (R0805, "1k"): "560112120027", (R0805, "4.7k"): "560112120030",
    (R0805, "10k"): "560112120004", (R0805, "22k"): "560112120032", (R0805, "47k"): "560112120034",
    (R0805, "100k"): "560112120013", (R0805, "470k"): "560112120009", (R1206, "2.2k"): "560112132019"}
WE_C = {  # WCAP-CSGP up to 100 V (NP0 = C0G 50 V, X7R 50 V or 25 V, X5R 16 V), WCAP-CSMH 200 V and up
    (C0805, "15p C0G"): "885012007052", (C0805, "47p C0G"): "885012007055", (C0805, "220p C0G"): "885012007059",
    (C0805, "1n C0G"): "885012007063", (C0805, "10n"): "885012207092", (C0805, "100n"): "885012207098",
    (C0805, "330n"): "885012207101", (C0805, "1µ"): "885012207078", (C0805, "1µ 25V"): "885012207078",
    (C1206, "10µ"): "885012208069", (C1206, "10µ 25V"): "885012208069", (C1206, "22µ"): "885012108018",
    (C1206, "220p C0G 100V"): "885342008002", (C1206, "330p C0G 100V"): "885012008070"}


MU, SAM = "Murata", "Samsung Electro-Mechanics"
STD_C = {  # second sources of the Würth capacitors: (footprint, Value field) -> (manufacturer, part number)
    (C0805, "100n"): (MU, "GRM21BR71H104KA01L"), (C0805, "10n"): (MU, "GRM21BR71H103KA01L"),
    (C0805, "330n"): (SAM, "CL21B334KBFNNNE"), (C0805, "1µ"): (MU, "GRM21BR71E105KA99L"),
    (C0805, "1µ 25V"): (MU, "GRM21BR71E105KA99L"), (C0805, "1n C0G"): (MU, "GRM2165C1H102JA01D"),
    **{(C0805, f"{v} C0G"): (MU, f"GRM2165C1H{code}JA01D") for v, code in (
        ("15p", "150"), ("47p", "470"), ("220p", "221"))},
    (C1206, "10µ"): (MU, "GRM31CR71E106KA12L"), (C1206, "10µ 25V"): (MU, "GRM31CR71E106KA12L"),
    (C1206, "22µ"): (MU, "GRM31CR61C226KE15L"),
    **{(C1206, f"{v} C0G 100V"): (MU, f"GRM3195C2A{code}JA01D") for v, code in (("220p", "221"), ("330p", "331"))},
    ("CP", "47µ 16V"): ("Panasonic", "EEE-FK1C470P"), ("CP", "220µ 25V"): ("Panasonic", "EEE-FK1E221P"),
}


def yageo(fp, val):
    """Yageo order code of a resistor (RC series, thick film, 1 %; 0 ohm: jumper), the second source."""
    size = "0805" if fp == R0805 else "1206"
    if val == "0":
        return f"RC{size}JR-070RL"
    num, mult = (val[:-1], "K") if val.endswith("k") else (val, "R")
    code = num.replace(".", mult) if "." in num else num + mult
    return f"RC{size}FR-07{code}L"


def src(mpn=None, mfr=WE, alt=None):
    """BOM fields: the first source, and alt = (manufacturer, part number) as the second."""
    f = {"Manufacturer": mfr, "MPN": mpn} if mpn else {}
    if alt:
        f.update({"Manufacturer 2": alt[0], "MPN 2": alt[1]})
    return f


def two_sources(we, std):
    """Würth first and the standard part second where Würth makes the part; the others stay generic (no MPN)."""
    return src(we, alt=std) if we else {}


def R(ref, val, a, b, fp=R0805, dnp=False):
    we = WE_R.get((fp, val))
    return Part("Device:R", ref, val, fp, {"1": a, "2": b}, rot_=90, dnp=dnp,
                fields=two_sources(we, ("Yageo", yageo(fp, val)) if we else None))


def C(ref, val, a, b, fp=C0805, dnp=False):
    return Part("Device:C", ref, val, fp, {"1": a, "2": b}, rot_=90, dnp=dnp,
                fields=two_sources(WE_C.get((fp, val)), STD_C.get((fp, val))))


def CP(ref, val, plus, minus, fp="Capacitor_SMD:CP_Elec_8x10", we=None):
    return Part("Device:C_Polarized", ref, val, fp, {"1": plus, "2": minus},
                fields=two_sources(we, STD_C.get(("CP", val))))


def L(ref, val, a, b, fp="Inductor_SMD:L_1008_2520Metric", fields=None, dnp=False):
    return Part("Device:L", ref, val, fp, {"1": a, "2": b}, rot_=90, dnp=dnp, fields=fields)


def FB(ref, a, b, dnp=False):
    return Part("Device:FerriteBead_Small", ref, "600R@100MHz", "Inductor_SMD:L_0805_2012Metric", {"1": a, "2": b},
                rot_=90, dnp=dnp, fields=src("742792040", alt=(MU, "BLM21PG601SN1D")))


T37_6 = src("T37-6", "Micrometals", ("Amidon", "T-37-6"))      # iron powder, mix 6
T50_2 = src("T50-2", "Micrometals", ("Amidon", "T-50-2"))      # iron powder, mix 2 (80 m low-pass)
T68_6 = src("T68-6", "Micrometals", ("Amidon", "T-68-6"))      # iron powder, mix 6 (class E series inductors)
BANDS = ("80", "40", "20", "10")                                # order of the band relays
FITTED = ("20", "10")              # bands fitted on the first boards (v0.1); the others are DNP
PA_C805 = "6.8p C0G 200V"            # shunt capacitor shared by the class E networks of all bands (sheet PA)


def band_relay(ref, coil, com1, no1, com2, no2, dnp=False):
    """Band relay: contact 11-14 connects com1 to the band side no1, 21-24 connects com2 to no2."""
    return Part("Relay:Omron_G6K-2", ref, "G6K-2F-Y 5VDC", "Relay_SMD:Relay_DPDT_Omron_G6K-2F-Y", {
        "A1": "+5V", "A2": coil, "11": com1, "12": None, "14": no1, "21": com2, "22": None, "24": no2}, dnp=dnp,
        fields=src("G6K-2F-Y DC5", "Omron"))
TACT = src("430186043716", alt=("Omron", "B3F-1000"))          # WS-TATV 6 x 6 mm, 4.3 mm, 160 gf
TI, ST, DIODES, ONSEMI = "Texas Instruments", "STMicroelectronics", "Diodes Incorporated", "onsemi"
SS34 = src("SS34-E3/61T", "Vishay")
L78M05 = src("L78M05CDT-TR", ST)
AP2112 = src("AP2112K-3.3TRG1", DIODES)
TLV9062 = src("TLV9062IDR", TI)
CBT3253 = src("SN74CBT3253CDR", TI)     # TI discontinued the SN74CBT3253DR; the C version has the same pins
BSS138 = src("BSS138", ONSEMI)
BS170 = src("BS170", ONSEMI)
SW3157 = src("SN74LVC1G3157DBVR", TI)


def TP(ref, net, dnp=False):
    """Test point: a wire loop or a Keystone miniature test point (5000 red on rails, 5001 black on GND, 5002 white
    on signals; 1.0 mm hole)."""
    kind = "5001" if net == "GND" else "5000" if net.startswith("+") else "5002"
    return Part("Connector:TestPoint", ref, net, TP_FP, {"1": net}, dnp=dnp, fields=src(kind, "Keystone Electronics"))


def not_fitted(parts):
    """Mark every part of a group DNP: the first boards (v0.1) leave the group out (hardware/BUILD-OPTIONS.md)."""
    for p in parts:
        p.dnp = True
    return parts


def opamp(lib_id, ref, val, fp, a, b, vplus, vminus="GND", fields=None):
    """Dual op-amp: a and b map pin names '+', '-' and '' (output) per unit."""
    return [Part(lib_id, ref, val, fp, {"+": a[0], "-": a[1], "": a[2]}, unit=1, fields=fields),
            Part(lib_id, ref, val, fp, {"+": b[0], "-": b[1], "": b[2]}, unit=2, fields=fields),
            Part(lib_id, ref, val, fp, {"V+": vplus, "V-": vminus}, unit=3, fields=fields)]


def jk_divider(ref, clk, q0, q1, q1n, vcc="+3.3VA"):
    """Johnson counter of two D flip-flops: q0/q1 are 90 degrees apart at clk/4 (Gray code for S0/S1)."""
    lib, val, fp = "74xx:74HC74", "74LVC74A", "Package_SO:SOIC-14_3.9x8.7mm_P1.27mm"
    f = src("SN74LVC74ADR", "Texas Instruments")
    return [Part(lib, ref, val, fp, {"C": clk, "D": q1n, "Q": q0, "~{Q}": None, "~{R}": vcc, "~{S}": vcc}, unit=1,
                 fields=f),
            Part(lib, ref, val, fp, {"C": clk, "D": q0, "Q": q1, "~{Q}": q1n, "~{R}": vcc, "~{S}": vcc}, unit=2,
                 fields=f),
            Part(lib, ref, val, fp, {"VCC": vcc, "GND": "GND"}, unit=3, fields=f)]


# --------------------------------------------------------------------------- power
power = Sheet("Power", "power.kicad_sch", "Power: input protection, 5 V linear (buck option), analog and front rails", [
    ("Input 9–16 V", "Barrel jack or screw terminal. Polyfuse, series Schottky against reverse polarity, TVS.", [
        Part("Connector:Barrel_Jack_Switch", "J101", "DC 5.5/2.1", "Connector_BarrelJack:BarrelJack_Wuerth_6941xx301002",
             {"1": "VIN_RAW", "2": "GND", "3": None}, fields=src("694106301002")),
        Part("Connector:Screw_Terminal_01x02", "J102", "VIN", "osw:TerminalBlock_Wuerth_691253510002_1x02_P5.08mm_Horizontal",
             {"2": "VIN_RAW", "1": "GND"}, fields=src("691253510002", alt=("Phoenix Contact", "1715721"))),
        Part("Device:Polyfuse", "F101", "1.5 A hold", "Fuse:Fuse_1812_4532Metric", {"1": "VIN_RAW", "2": "VIN_F"}, rot_=90,
             fields=src("MF-MSMF150/24X-2", "Bourns")),
        Part("Diode:SS34", "D101", "SS34", "Diode_SMD:D_SMA", {"A": "VIN_F", "K": "+VIN"}, fields=SS34),
        Part("Device:D_Zener", "D102", "SMBJ16A", "Diode_SMD:D_SMB", {"K": "+VIN", "A": "GND"}, rot_=90,
             fields=src("824520161", alt=("Littelfuse", "SMBJ16A"))),
        CP("C101", "220µ 25V", "+VIN", "GND", we="865060453007"),
        C("C102", "10µ 25V", "+VIN", "GND", C1206),
        C("C103", "100n", "+VIN", "GND"),
        Part("power:PWR_FLAG", "#FLG01", "PWR_FLAG", "", {"1": "+VIN"}),
        Part("power:PWR_FLAG", "#FLG02", "PWR_FLAG", "", {"1": "GND"}),
        R("R101", "100k", "+VIN", "VIN_SENSE"), R("R102", "10k", "VIN_SENSE", "GND"), C("C104", "100n", "VIN_SENSE", "GND"),
        TP("TP101", "+VIN"), TP("TP102", "GND"),
    ]),
    ("5 V digital: linear regulator", "Linear, because a switching regulator's harmonics land on 20 m. U101 dissipates ≈ 1.3 W\n"
     "at 13.8 V, up to ≈ 2.3 W while transmitting: ≥ 6 cm² of ground copper at its tab, with vias.", [
        Part("Regulator_Linear:L7805", "U101", "L78M05CDT", "Package_TO_SOT_SMD:TO-252-3_TabPin2",
             {"IN": "+VIN", "GND": "GND", "OUT": "+5V"}, fields=L78M05),
        C("C105", "330n", "+VIN", "GND"), C("C106", "10µ", "+5V", "GND", C1206), C("C107", "100n", "+5V", "GND"),
        TP("TP103", "+5V"),
    ]),
    ("5 V buck converter, option (not fitted)", "AP63205: 1.1 MHz with ±6 % frequency spread spectrum, so its harmonics\n"
     "cover the whole 20 m band. For efficiency tests: fit U102, L101, FB101 and their capacitors, close JP101, leave out U101.", [
        Part("Regulator_Switching:AP63205WU", "U102", "AP63205WU", "Package_TO_SOT_SMD:TSOT-23-6",
             {"IN": "+VIN", "EN": "+VIN", "GND": "GND", "SW": "SW_5V", "BST": "BST_5V", "FB": "5V_BUCK_FB"}, dnp=True,
             fields=src("AP63205WU-7", DIODES)),
        C("C108", "10µ 25V", "+VIN", "GND", C1206, dnp=True), C("C109", "100n", "BST_5V", "SW_5V", dnp=True),
        Part("Device:L", "L101", "6.8µ 2A", "Inductor_SMD:L_Bourns_SRN6045TA", {"1": "SW_5V", "2": "5V_BUCK_FB"}, rot_=90,
             dnp=True, fields=src("SRN6045TA-6R8M", "Bourns")),
        C("C110", "22µ", "5V_BUCK_FB", "GND", C1206, dnp=True), C("C111", "22µ", "5V_BUCK_FB", "GND", C1206, dnp=True),
        FB("FB101", "5V_BUCK_FB", "5V_BUCK", dnp=True),
        Part("Jumper:SolderJumper_2_Open", "JP101", "buck", "Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm",
             {"1": "5V_BUCK", "2": "+5V"}),
    ]),
    ("Analog rails", "+5VA from +VIN (LDO, ≈ 40 mA: codec, mixers, op-amps); +3.3VA from +5V (LDO: Si5351,\n"
     "dividers, codec digital, limiter). VSYS feeds the Pico 2, whose own converter makes +3V3.", [
        Part("Regulator_Linear:L78L05_SOT89", "U103", "L78L05", "Package_TO_SOT_SMD:SOT-89-3",
             {"IN": "+VIN", "GND": "GND", "OUT": "+5VA"}, fields=src("L78L05ACUTR", ST)),
        C("C112", "330n", "+VIN", "GND"), C("C113", "10µ", "+5VA", "GND", C1206), C("C114", "100n", "+5VA", "GND"),
        FB("FB102", "+5V", "5V_LDO_IN"), C("C115", "1µ", "5V_LDO_IN", "GND"),
        Part("power:PWR_FLAG", "#FLG05", "PWR_FLAG", "", {"1": "5V_LDO_IN"}),
        Part("Regulator_Linear:AP2112K-3.3", "U104", "AP2112K-3.3", "Package_TO_SOT_SMD:SOT-23-5",
             {"VIN": "5V_LDO_IN", "EN": "5V_LDO_IN", "GND": "GND", "VOUT": "+3.3VA"}, fields=AP2112),
        C("C116", "10µ", "+3.3VA", "GND", C1206), C("C117", "100n", "+3.3VA", "GND"),
        Part("Diode:SS34", "D103", "SS34", "Diode_SMD:D_SMA", {"A": "+5V", "K": "VSYS"}, fields=SS34),
        Part("power:PWR_FLAG", "#FLG04", "PWR_FLAG", "", {"1": "VSYS"}),
        TP("TP104", "+5VA"), TP("TP105", "+3.3VA"),
    ]),
    ("Front supply, option (not fitted)", "+5VF feeds the loudspeaker amplifier, +3V3F the display. U105 is a\n"
     "second linear 5 V regulator, so the loudspeaker and the backlight do not heat U101. Or close JP102 instead:\n"
     "+5VF then comes from +5V (with the buck converter: from the buck). Never both. U106 (≈ 0.2 W) for the display.\n"
     "Fit the capacitors and the test point of a rail together with its source: C118 with U105, C119–C121 and TP106\n"
     "with U105 or JP102, C122, C123 and TP107 with U106.", [
        Part("Regulator_Linear:L7805", "U105", "L78M05CDT", "Package_TO_SOT_SMD:TO-252-3_TabPin2",
             {"IN": "+VIN", "GND": "GND", "OUT": "+5VF"}, dnp=True, fields=L78M05),
        C("C118", "330n", "+VIN", "GND", dnp=True), C("C119", "10µ", "+5VF", "GND", C1206, dnp=True),
        C("C120", "100n", "+5VF", "GND", dnp=True),
        Part("Jumper:SolderJumper_2_Open", "JP102", "front 5V", "Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm",
             {"1": "+5V", "2": "+5VF"}),
        Part("Regulator_Linear:AP7361C-33E", "U106", "AP7361C-33E", "Package_TO_SOT_SMD:SOT-223-3_TabPin2",
             {"VI": "+5VF", "GND": "GND", "VO": "+3V3F"}, dnp=True, fields=src("AP7361C-33E-13", DIODES)),
        C("C121", "1µ", "+5VF", "GND", dnp=True), C("C122", "10µ", "+3V3F", "GND", C1206, dnp=True),
        C("C123", "100n", "+3V3F", "GND", dnp=True),
        TP("TP106", "+5VF", dnp=True), TP("TP107", "+3V3F", dnp=True),
    ]),
])

# --------------------------------------------------------------------------- MCU
PICO = "osw:RaspberryPi_Pico_2"
mcu = Sheet("MCU", "mcu.kicad_sch", "Raspberry Pi Pico 2, port expander, housekeeping ADC", [
    ("Pico 2", "GP2/GP3: Si5351 bus, timed by the PIO (as in the quick test). GP6/GP7: I²C1 for the slow parts.\n"
     "GP10–13: I²S to the codec (PIO). GP14/15: envelope PWM, center-aligned, high = FET on (U701 inverts H).\n"
     "GP18/GP19: SPI0 to the display (SCK, MOSI), GP5 its D/C, GP1 the backlight (PWM). GP20: audio PWM.\n"
     "R209–R211 come with the display (not fitted on the first boards).", [
        Part(PICO, "U201", "Pico 2", "Module:RaspberryPi_Pico_Common_THT", {
            "GPIO0": "KEY2_N", "GPIO1": "LCD_BL", "GPIO2": "SI_SDA", "GPIO3": "SI_SCL", "GPIO4": "CLK_MON",
            "GPIO5": "LCD_DC", "GPIO6": "I2C_SDA", "GPIO7": "I2C_SCL", "GPIO8": "PTT_N", "GPIO9": "KEY_N",
            "GPIO10": "I2S_BCK", "GPIO11": "I2S_LRCK", "GPIO12": "I2S_DIN", "GPIO13": "I2S_DOUT",
            "GPIO14": "ENV_PWM_H", "GPIO15": "ENV_PWM_L", "GPIO16": "ENC_A", "GPIO17": "ENC_B",
            "GPIO18": "LCD_SCK", "GPIO19": "LCD_MOSI", "GPIO20": "AUDIO_PWM", "GPIO21": "CODEC_SCKI",
            "GPIO22": "PA_EN_N", "GPIO26_ADC0": "MIC_ADC", "GPIO27_ADC1": "FWD", "GPIO28_ADC2": "REF",
            "RUN": "RUN", "3V3_EN": "3V3_EN", "VBUS": None, "VSYS": "VSYS", "3V3": "+3V3", "ADC_VREF": None,
            "AGND": "GND", "GND": "GND"}, fields=src("SC1631", "Raspberry Pi")),
        Part("Switch:SW_Push", "SW201", "RESET", "Button_Switch_THT:SW_PUSH_6mm", {"1": "RUN", "2": "GND"}, fields=TACT),
        TP("TP202", "+3V3"),
        R("R209", "33", "LCD_SCK", "DISP_SCK", dnp=True), R("R210", "33", "LCD_MOSI", "DISP_MOSI", dnp=True),
        R("R211", "33", "LCD_DC", "DISP_DC", dnp=True),
    ]),
    ("Pico 2 supply option", "The Pico 2's own buck-boost converter can disturb the receiver. Default: it runs in\n"
     "fixed-frequency PWM mode (GPIO23 high, firmware). Option: fit U202 and its capacitors, close JP201 and JP202;\n"
     "the converter is then off and U202 feeds the Pico with 3.3 V.", [
        Part("Jumper:SolderJumper_2_Open", "JP201", "SMPS off", "Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm",
             {"1": "3V3_EN", "2": "GND"}),
        Part("Regulator_Linear:AP2112K-3.3", "U202", "AP2112K-3.3", "Package_TO_SOT_SMD:SOT-23-5",
             {"VIN": "+5V", "EN": "+5V", "GND": "GND", "VOUT": "3V3_EXT"}, dnp=True, fields=AP2112),
        C("C201", "1µ", "+5V", "GND", dnp=True), C("C202", "10µ", "3V3_EXT", "GND", C1206, dnp=True),
        Part("Jumper:SolderJumper_2_Open", "JP202", "3V3 ext", "Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm",
             {"1": "3V3_EXT", "2": "+3V3"}),
    ]),
    ("Pull-ups and safe defaults", "PA driver and QSE disabled until the firmware runs; mux on the Si5351. TX_SRC and TR\n"
     "come from U203 (P15, P16): R206 and R207 hold them low against its internal 100 kΩ pull-ups until the\n"
     "firmware has set the outputs, so the T/R relay and the external PA stay off at power-up. R201/R202 pull up to\n"
     "+3.3VA, the supply of U301: with USB alone they feed nothing into the unpowered Si5351.", [
        R("R201", "2.2k", "+3.3VA", "SI_SDA"), R("R202", "2.2k", "+3.3VA", "SI_SCL"),
        R("R203", "4.7k", "+3V3", "I2C_SDA"), R("R204", "4.7k", "+3V3", "I2C_SCL"),
        R("R205", "10k", "+3V3", "PA_EN_N"), R("R206", "10k", "TX_SRC", "GND"), R("R207", "10k", "TR", "GND"),
    ]),
    ("Port expander (0x20) and housekeeping ADC (0x48)", "ADS1115: PA current, input voltage, PA temperature, envelope.", [
        Part("Interface_Expansion:TCA9555PWR", "U203", "TCA9555PWR", "Package_SO:TSSOP-24_4.4x7.8mm_P0.65mm", {
            "VCC": "+3V3", "GND": "GND", "SCL": "I2C_SCL", "SDA": "I2C_SDA", "A0": "GND", "A1": "GND", "A2": "GND",
            "~{INT}": None, "P00": "QSE_EN_N", "P01": "LIM_SHDN", "P02": "BTN1_N", "P03": "BTN2_N",
            "P04": "BAND80", "P05": "BAND40", "P06": "BAND20", "P07": "BAND10", "P10": "PAN80", "P11": "PAN40",
            "P12": "PAN20", "P13": "PAN10", "P14": "TX11_EN", "P15": "TX_SRC", "P16": "TR", "P17": "ENC_SW"},
             fields=src("TCA9555PWR", TI)),
        C("C203", "100n", "+3V3", "GND"),
        Part("Analog_ADC:ADS1115IDGS", "U204", "ADS1115", "Package_SO:TSSOP-10_3x3mm_P0.5mm", {
            "VDD": "+3V3", "GND": "GND", "SCL": "I2C_SCL", "SDA": "I2C_SDA", "ADDR": "GND", "ALERT/RDY": None,
            "AIN0": "I_PA", "AIN1": "VIN_SENSE", "AIN2": "TEMP_PA", "AIN3": "VENV_SENSE"}, fields=src("ADS1115IDGSR", TI)),
        C("C204", "100n", "+3V3", "GND"),
    ]),
    ("Band relays", "BANDxx: low-pass and band-pass relay of a band (also in receive). PANxx: its class E network,\n"
     "only while transmitting. After reset the TCA9555 pins are inputs with 100 kΩ pull-ups: R212–R219 hold the\n"
     "inputs of U205 at 0.3 V (off below 0.6 V), so every relay stays off; R205 keeps the PA off until the firmware\n"
     "has set a band. Relays switch only while PA_EN_N is high: G6K contacts must not switch RF power.\n"
     "U205 is a DMOS driver: ≈ 0.2 V drop, so the coils get ≈ 4.6 V or more (the G6K needs 4.0 V to operate);\n"
     "a Darlington ULN2803A would lose 0.8–1 V.", [
        Part("osw:TBD62083A", "U205", "TBD62083A", "Package_SO:SOIC-18W_7.5x11.6mm_P1.27mm", {
            "I1": "BAND80", "I2": "BAND40", "I3": "BAND20", "I4": "BAND10",
            "I5": "PAN80", "I6": "PAN40", "I7": "PAN20", "I8": "PAN10",
            "O1": "BAND80_N", "O2": "BAND40_N", "O3": "BAND20_N", "O4": "BAND10_N",
            "O5": "PAN80_N", "O6": "PAN40_N", "O7": "PAN20_N", "O8": "PAN10_N", "GND": "GND", "COM": "+5V"},
             fields=src("TBD62083AFWG,EL", "Toshiba")),
        C("C205", "10µ", "+5V", "GND", C1206),
        *[R(f"R{212 + i}", "10k", net, "GND") for i, net in enumerate(
            ("BAND80", "BAND40", "BAND20", "BAND10", "PAN80", "PAN40", "PAN20", "PAN10"))],
    ]),
    ("11 m transmit lock", "JP203 bridged (as delivered): TX11_EN reads low and the firmware does not transmit on\n"
     "11 m. Cut it only where transmitting on 11 m is allowed, or for tests into a dummy load; the firmware also\n"
     "needs its setting. Solder the jumper closed to lock again.", [
        R("R208", "10k", "+3V3", "TX11_EN"),
        Part("Jumper:SolderJumper_2_Bridged", "JP203", "11m TX lock", "Jumper:SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm",
             {"1": "TX11_EN", "2": "GND"}),
    ]),
])

# --------------------------------------------------------------------------- synthesizer
synth = Sheet("Synthesizer", "synth.kicad_sch", "Si5351A with 25 MHz TCXO", [
    ("Si5351A", "CLK0 = 4·f RX LO, CLK1 = 4·f QSE LO (hybrid), CLK2 = f TX carrier (polar phase path).\n"
     "The TCXO drives XA through C304 (100 nF, XB open: Figure 14 of the Si5351 datasheet); Y301 is the crystal\n"
     "alternative (DNP). R302 and TP302 come with the hybrid (not fitted on the first boards).", [
        Part("Oscillator:Si5351A-B-GT", "U301", "Si5351A-B-GT", "Package_SO:MSOP-10_3x3mm_P0.5mm", {
            "VDD": "+3.3VA", "VDDO": "+3.3VA", "GND": "GND", "XA": "XA", "XB": "XB", "SCL": "SI_SCL", "SDA": "SI_SDA",
            "CLK0": "CLK0_RAW", "CLK1": "CLK1_RAW", "CLK2": "CLK2_RAW"}, fields=src("Si5351A-B-GTR", "Skyworks")),
        C("C301", "100n", "+3.3VA", "GND"), C("C302", "1µ", "+3.3VA", "GND"),
        R("R301", "22", "CLK0_RAW", "CLK_RX"), R("R302", "22", "CLK1_RAW", "CLK_QSE", dnp=True),
        R("R303", "22", "CLK2_RAW", "CLK_TX"), R("R304", "470", "CLK2_RAW", "CLK_MON"),
        TP("TP301", "CLK_RX"), TP("TP302", "CLK_QSE", dnp=True), TP("TP303", "CLK_TX"),
    ]),
    ("Reference", "Fit X301 or X302. X301, 2.0 × 1.6 mm: Würth 830410004801 (IQD IQXT-602) or Epson TG2016SMN.\n"
     "X302, 3.2 × 2.5 mm: Würth 830410011101 (IQD IQXT-604) or CTS 525L25010ITR. Pin 1 of these stays open.\n"
     "TAITIEN TXEAADSANF in X302 (VCTCXO): R306 = 10 kΩ, R309 = 8.2 kΩ set pin 1 to 1.5 V.\n"
     "Clipped-sine type (≈ 1 Vpp): R307 = 0 Ω, R308 not fitted. CMOS type: R307 = 680 Ω and R308 = 330 Ω give\n"
     "≈ 1.1 Vpp at XA. R306 only for a TCXO whose pin 1 is an enable input without pull-up. Y301: crystal option.", [
        Part("osw:TCXO_4pin", "X301", "TCXO 25MHz", "osw:Oscillator_SMD_IQD_IQXT-602-4Pin_2.0x1.6mm",
             {"VC": "TCXO_P1", "GND": "GND", "OUT": "TCXO_OUT", "VDD": "TCXO_VDD"},
             fields=src("830410004801", alt=("Seiko Epson", "TG2016SMN 25.0000M-MCGNNM0"))),
        Part("osw:TCXO_4pin", "X302", "TCXO 25MHz", "Oscillator:Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm",
             {"VC": "TCXO_P1", "GND": "GND", "OUT": "TCXO_OUT", "VDD": "TCXO_VDD"}, dnp=True,
             fields=src("830410011101", alt=("CTS", "525L25010ITR"))),
        R("R305", "10", "+3.3VA", "TCXO_VDD"), C("C303", "100n", "TCXO_VDD", "GND"),
        Part("power:PWR_FLAG", "#FLG06", "PWR_FLAG", "", {"1": "TCXO_VDD"}),
        R("R306", "10k", "TCXO_VDD", "TCXO_P1", dnp=True), R("R309", "8.2k", "TCXO_P1", "GND", dnp=True),
        R("R307", "0", "TCXO_OUT", "XA_DRV"), R("R308", "330", "XA_DRV", "GND", dnp=True),
        C("C304", "100n", "XA_DRV", "XA"),
        Part("Device:Crystal_GND24", "Y301", "25MHz", "Crystal:Crystal_SMD_3225-4Pin_3.2x2.5mm",
             {"1": "XA", "3": "XB", "G": "GND"}, dnp=True, fields=src("ABM8N-25.0000MHZ-8-D2Y-T3", "Abracon")),
    ]),
])

# --------------------------------------------------------------------------- receiver
receiver = Sheet("Receiver", "receiver.kicad_sch", "Band-pass, Tayloe QSD, I/Q amplifiers", [
    ("Protection", "The band-pass of the band (sheet Band-pass) delivers BPF_OUT. BAV99 clamps what leaks\n"
     "through in TX.", [
        Part("Diode:BAV99", "D401", "BAV99", "Package_TO_SOT_SMD:SOT-23", {"1": "GND", "2": "GND", "3": "BPF_OUT"},
             fields=src("BAV99,215", "Nexperia")),
        C("C403", "100n", "BPF_OUT", "QSD_IN"), R("R411", "10k", "QSD_IN", "VBIAS"),
    ]),
    ("Divider by 4: LO 0°/90°", "Johnson counter: S1S0 runs 00, 01, 11, 10, so B1 = 0°, B2 = 90°, B4 = 180°, B3 = 270°.", [
        *jk_divider("U401", "CLK_RX", "LO_RX0", "LO_RX1", "LO_RX1N"),
        C("C404", "100n", "+3.3VA", "GND"),
    ]),
    ("Tayloe QSD", "Sampling capacitors C0G 33 nF (baseband ≈ ±24 kHz). Second switch unused.", [
        Part("Analog_Switch:SN74CBT3253", "U402", "SN74CBT3253C", "Package_SO:SOIC-16_3.9x9.9mm_P1.27mm", {
            "VCC": "+5VA", "GND": "GND", "1~{OE}": "GND", "2~{OE}": "+5VA", "S0": "LO_RX0", "S1": "LO_RX1",
            "1A": "QSD_IN", "1B1": "QSD_0", "1B2": "QSD_90", "1B3": "QSD_270", "1B4": "QSD_180",
            "2A": None, "2B1": None, "2B2": None, "2B3": None, "2B4": None}, fields=CBT3253),
        C("C405", "100n", "+5VA", "GND"),
        C("C406", "33n C0G", "QSD_0", "VBIAS"), C("C407", "33n C0G", "QSD_90", "VBIAS"),
        C("C408", "33n C0G", "QSD_180", "VBIAS"), C("C409", "33n C0G", "QSD_270", "VBIAS"),
        R("R401", "10k", "+5VA", "VBIAS"), R("R402", "10k", "VBIAS", "GND"),
        C("C410", "10µ", "VBIAS", "GND", C1206), C("C411", "100n", "VBIAS", "GND"),
    ]),
    ("I/Q difference amplifiers, gain 100", "I = 0° − 180°, Q = 90° − 270°. AC-coupled into the codec (10 kΩ input).", [
        *opamp("osw:LT6231", "U403", "LT6231", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("I_P", "I_N", "I_AMP"), ("Q_P", "Q_N", "Q_AMP"), "+5VA", fields=src("LT6231CS8#PBF", "Analog Devices")),
        C("C412", "100n", "+5VA", "GND"),
        R("R403", "4.7k", "QSD_0", "I_N"), R("R404", "4.7k", "QSD_180", "I_P"),
        R("R405", "470k", "I_AMP", "I_N"), C("C413", "15p C0G", "I_AMP", "I_N"), R("R406", "470k", "I_P", "VBIAS"),
        R("R407", "4.7k", "QSD_90", "Q_N"), R("R408", "4.7k", "QSD_270", "Q_P"),
        R("R409", "470k", "Q_AMP", "Q_N"), C("C414", "15p C0G", "Q_AMP", "Q_N"), R("R410", "470k", "Q_P", "VBIAS"),
        C("C415", "10µ", "I_AMP", "RX_I", C1206), C("C416", "10µ", "Q_AMP", "RX_Q", C1206),
        TP("TP401", "I_AMP"), TP("TP402", "Q_AMP"),
    ]),
])

# --------------------------------------------------------------------------- codec
codec = Sheet("Codec", "codec.kicad_sch", "PCM3060: 24-bit ADC (RX I/Q) and DAC (hybrid I/Q)", [
    ("PCM3060", "I²C control (MODE to DGND), 0x46. SCKI 24 MHz from GPIO21 (GPOUT0: USB PLL ÷ 2). The ADC is master and\n"
     "drives BCK (6 MHz) and LRCK (93.75 kS/s), the DAC runs as slave on the same lines: keep BCK, LRCK and DOUT short\n"
     "and lightly loaded. A DAC at twice the rate needs separate DAC clocks (two more GPIOs, v0.2). DAC outputs\n"
     "differential: I± and Q±.", [
        Part("Audio:PCM3060", "U501", "PCM3060", "Package_SO:TSSOP-28_4.4x9.7mm_P0.65mm", {
            "V_{CC}": "+5VA", "V_{DD}": "+3.3VA", "AGND1": "GND", "AGND2": "GND", "DGND": "GND", "SGND": "GND",
            "V_{COM}": "VCOM", "V_{IN}L": "RX_I", "V_{IN}R": "RX_Q",
            "V_{OUT}L+": "DAC_IP", "V_{OUT}L-": "DAC_IN", "V_{OUT}R+": "DAC_QP", "V_{OUT}R-": "DAC_QN",
            "SCKI1": "CODEC_SCKI", "SCKI2": "CODEC_SCKI", "BCK1": "I2S_BCK", "BCK2": "I2S_BCK",
            "LRCK1": "I2S_LRCK", "LRCK2": "I2S_LRCK", "DIN": "I2S_DIN", "DOUT": "I2S_DOUT",
            "ZEROL": None, "ZEROR": None, "~{RST}": "CODEC_RST_N", "MODE": "GND", "~{MS}/AD/IFMD": "GND",
            "MC/SCL/FMT": "I2C_SCL", "MD/SDA/DEMP": "I2C_SDA"}, fields=src("PCM3060PWR", TI)),
        R("R501", "10k", "+3.3VA", "CODEC_RST_N"), C("C501", "100n", "CODEC_RST_N", "GND"),
        C("C502", "10µ", "VCOM", "GND", C1206), C("C503", "100n", "VCOM", "GND"),
        C("C504", "10µ", "+5VA", "GND", C1206), C("C505", "100n", "+5VA", "GND"),
        C("C506", "10µ", "+3.3VA", "GND", C1206), C("C507", "100n", "+3.3VA", "GND"),
    ]),
])

# --------------------------------------------------------------------------- hybrid option
hybrid = Sheet("Hybrid", "hybrid.kicad_sch", "Hybrid option: QSE phase path and limiter", [
    ("DAC filter and buffers (not fitted)", "PCM3060 wants ≥ 10 kΩ and ≤ 50 pF: 10 k + 220 p (72 kHz), then unity buffers.\n"
     "The first boards leave this sheet out, and R302 and TP302 (sheet Synthesizer): the PA takes its phase from\n"
     "CLK2 (TX_SRC low). Fit all of them for the hybrid transmitter.", not_fitted([
        R("R601", "10k", "DAC_IP", "QF_IP"), C("C601", "220p C0G", "QF_IP", "GND"),
        R("R602", "10k", "DAC_IN", "QF_IN"), C("C602", "220p C0G", "QF_IN", "GND"),
        R("R603", "10k", "DAC_QP", "QF_QP"), C("C603", "220p C0G", "QF_QP", "GND"),
        R("R604", "10k", "DAC_QN", "QF_QN"), C("C604", "220p C0G", "QF_QN", "GND"),
        *opamp("Amplifier_Operational:TLV9062xD", "U601", "TLV9062", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("QF_IP", "QSE_IP", "QSE_IP"), ("QF_IN", "QSE_IN", "QSE_IN"), "+5VA", fields=TLV9062),
        *opamp("Amplifier_Operational:TLV9062xD", "U602", "TLV9062", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("QF_QP", "QSE_QP", "QSE_QP"), ("QF_QN", "QSE_QN", "QSE_QN"), "+5VA", fields=TLV9062),
        C("C605", "100n", "+5VA", "GND"), C("C606", "100n", "+5VA", "GND"),
    ])),
    ("QSE with its own LO (not fitted)", "B1 = I+, B2 = Q+, B4 = I−, B3 = Q− (same Gray order as the receiver).", not_fitted([
        *jk_divider("U603", "CLK_QSE", "LO_QSE0", "LO_QSE1", "LO_QSE1N"),
        C("C607", "100n", "+3.3VA", "GND"),
        Part("Analog_Switch:SN74CBT3253", "U604", "SN74CBT3253C", "Package_SO:SOIC-16_3.9x9.9mm_P1.27mm", {
            "VCC": "+5VA", "GND": "GND", "1~{OE}": "QSE_EN_N", "2~{OE}": "+5VA", "S0": "LO_QSE0", "S1": "LO_QSE1",
            "1A": "QSE_OUT", "1B1": "QSE_IP", "1B2": "QSE_QP", "1B3": "QSE_QN", "1B4": "QSE_IN",
            "2A": None, "2B1": None, "2B2": None, "2B3": None, "2B4": None}, fields=CBT3253),
        C("C608", "100n", "+5VA", "GND"), R("R605", "10k", "+3V3", "QSE_EN_N"),
        TP("TP601", "QSE_OUT"),
    ])),
    ("Low-pass and limiter (not fitted)", "Keep the limiter input far from the PA: ≥ 63 dB isolation from the output at 5 W\n"
     "(docs/02 §4.10). SHDN high shuts the comparator down; R610 holds it low against the expander's internal\n"
     "100k pull-up, so the limiter runs from power-up. J601 brings the QSE signal out for a linear PA.", not_fitted([
        R("R606", "220", "QSE_OUT", "QSE_LP"), C("C609", "47p C0G", "QSE_LP", "GND"),
        C("C610", "100n", "QSE_LP", "LIM_IN"), R("R607", "10k", "LIM_IN", "LIM_REF"),
        R("R608", "10k", "+3.3VA", "LIM_REF"), R("R609", "10k", "LIM_REF", "GND"), C("C611", "100n", "LIM_REF", "GND"),
        Part("Comparator:TLV3501AIDBV", "U605", "TLV3501", "Package_TO_SOT_SMD:SOT-23-6", {
            "+": "LIM_IN", "-": "LIM_REF", "V+": "+3.3VA", "V-": "GND", "": "LIM_RAW", "SHDN": "LIM_SHDN"},
             fields=src("TLV3501AIDBVR", TI)),
        C("C612", "100n", "+3.3VA", "GND"), R("R610", "10k", "LIM_SHDN", "GND"), R("R611", "33", "LIM_RAW", "LIM_OUT"),
        Part("Mechanical:Housing_Pad", "SH601", "Shield can", "RF_Shielding:Wuerth_36103205_20x20mm",
             {"1": "GND"}, dnp=True, fields=src("36103205 + 36003200")),
        C("C613", "100n", "QSE_LP", "LINPA_OUT", dnp=True),
        Part("Connector:Conn_Coaxial", "J601", "SMA linear PA", "Connector_Coaxial:SMA_Wurth_60312002114503_Vertical",
             {"1": "LINPA_OUT", "2": "GND"}, dnp=True, fields=src("60312002114503", alt=("Amphenol RF", "132134"))),
        TP("TP602", "LIM_OUT"),
    ])),
])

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
        Part("Amplifier_Current:INA180A2", "U702", "INA180A2", "Package_TO_SOT_SMD:SOT-23-5", {
            "+": "VENV_F", "-": "VENV", "V+": "+3V3", "GND": "GND", "": "I_PA"}, fields=src("INA180A2IDBVR", TI)),
        C("C706", "100n", "+3V3", "GND"),
        R("R704", "47k", "VENV", "VENV_SENSE"), R("R705", "10k", "VENV_SENSE", "GND"), C("C707", "100n", "VENV_SENSE", "GND"),
        TP("TP702", "VENV"),
    ]),
])

# --------------------------------------------------------------------------- PA
pa = Sheet("PA", "pa.kicad_sch", "Class E PA: 3 × BS170, drive selector", [
    ("Drive", "U801 selects the phase source: Si5351 CLK2 (TX_SRC low, default) or the hybrid limiter.\n"
     "Six buffers of the 74ACT244 drive the three gates; PA_EN_N high disables them. R804 holds DRV_IN low while\n"
     "the Si5351 output is off (high impedance), so the buffer inputs never float.", [
        Part("74xGxx:74LVC1G3157", "U801", "74LVC1G3157", "Package_TO_SOT_SMD:SOT-23-6",
             {"3": "CLK_TX", "1": "LIM_OUT", "4": "DRV_IN", "6": "TX_SRC"}, unit=1, fields=SW3157),
        Part("74xGxx:74LVC1G3157", "U801", "74LVC1G3157", "Package_TO_SOT_SMD:SOT-23-6",
             {"VCC": "+3.3VA", "GND": "GND"}, unit=2, fields=SW3157),
        C("C801", "100n", "+3.3VA", "GND"),
        Part("74xx:74AHCT244", "U802", "74ACT244", "Package_SO:SOIC-20W_7.5x12.8mm_P1.27mm", {
            "VCC": "+5V", "GND": "GND", "1OE": "PA_EN_N", "2OE": "PA_EN_N",
            "1A0": "DRV_IN", "1A1": "DRV_IN", "1A2": "DRV_IN", "1A3": "GND",
            "2A0": "DRV_IN", "2A1": "DRV_IN", "2A2": "DRV_IN", "2A3": "GND",
            "1Y0": "G1", "2Y0": "G1", "1Y1": "G2", "2Y1": "G2", "1Y2": "G3", "2Y2": "G3", "1Y3": None, "2Y3": None},
             fields=src("SN74ACT244DWR", TI)),
        C("C802", "100n", "+5V", "GND"), C("C803", "10µ", "+5V", "GND", C1206),
        R("R801", "10k", "G1", "GND"), R("R802", "10k", "G2", "GND"), R("R803", "10k", "G3", "GND"),
        R("R804", "10k", "DRV_IN", "GND"),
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
        Part("Sensor_Temperature:MCP9700Ax-ETT", "U803", "MCP9700A", "Package_TO_SOT_SMD:SOT-23",
             {"V_{DD}": "+3V3", "V_{OUT}": "TEMP_PA", "GND": "GND"}, fields=src("MCP9700AT-E/TT", "Microchip")),
        C("C808", "100n", "+3V3", "GND"), TP("TP801", "DRAIN"), TP("TP802", "G1"),
    ]),
])

# --------------------------------------------------------------------------- RF out
rfout = Sheet("RF out", "rfout.kicad_sch", "T/R relay, coupler, measurement tap, accessory port", [
    ("T/R relay", "RX: antenna → low-pass of the band → 11-12 → 22-21 → band-pass → receiver. TX: PA network of\n"
     "the band → 14-11 → low-pass → antenna, receiver on the measurement tap (24-21) for the self-calibration.", [
        Part("Relay:Omron_G6K-2", "K901", "G6K-2P-Y 5VDC", "Relay_THT:Relay_DPDT_Omron_G6K-2P", {
            "A1": "+5V", "A2": "RELAY_N", "11": "LPF_IN", "12": "RX_PATH", "14": "PA_OUT",
            "21": "RX_RF", "22": "RX_PATH", "24": "TAP_ATT"}, fields=src("G6K-2P-Y DC5", "Omron")),
        Part("Diode:1N4148W", "D901", "1N4148W", "Diode_SMD:D_SOD-123", {"A": "RELAY_N", "K": "+5V"},
             fields=src("1N4148W-7-F", DIODES)),
        Part("Transistor_FET:BSS138", "Q901", "BSS138", "Package_TO_SOT_SMD:SOT-23", {"G": "TR", "S": "GND", "D": "RELAY_N"},
             fields=BSS138),
    ]),
    ("Coupler (Bruene) and antenna", "T901 FT37-43: the line is the 1-turn primary, 10-turn secondary. Directivity is\n"
     "calibrated in firmware with a dummy load. ≈ 2 V forward at 5 W.", [
        Part("Device:Transformer_1P_1S", "T901", "FT37-43 1:10", "osw:T_Toroid_FT37_Coupler_Vertical", {
            "AA": "LPF_OUT", "AB": "ANT", "SA": "CPL_A", "SB": "CPL_B"},
             fields=src("5943000201", "Fair-Rite", ("Amidon", "FT-37-43"))),
        C("C905", "10p C0G 200V", "ANT", "CPL_V", C1206), C("C906", "180p C0G", "CPL_V", "GND"),
        R("R901", "24", "CPL_A", "CPL_V"), R("R902", "24", "CPL_B", "CPL_V"),
        Part("Diode:1N5711", "D902", "1N5711WS", "Diode_SMD:D_SOD-323", {"A": "CPL_A", "K": "FWD_DET"},
             fields=src("1N5711WS-7-F", DIODES)),
        Part("Diode:1N5711", "D903", "1N5711WS", "Diode_SMD:D_SOD-323", {"A": "CPL_B", "K": "REF_DET"},
             fields=src("1N5711WS-7-F", DIODES)),
        C("C907", "10n", "FWD_DET", "GND"), R("R903", "10k", "FWD_DET", "GND"), R("R904", "4.7k", "FWD_DET", "FWD"),
        C("C908", "10n", "REF_DET", "GND"), R("R905", "10k", "REF_DET", "GND"), R("R906", "4.7k", "REF_DET", "REF"),
        C("C909", "10n", "FWD", "GND"), C("C910", "10n", "REF", "GND"),
        Part("Connector:Conn_Coaxial", "J901", "BNC antenna", "osw:BNC_Wurth_60711002241501_Horizontal",
             {"1": "ANT", "2": "GND"}, fields=src("60711002241501")),
        R("R907", "100k", "ANT", "GND"),
    ]),
    ("Measurement tap", "≈ −85 dB from the antenna line (5 W: −49 to −44 dBm at the detector, full scale ≈ −38 dBm).\n"
     "R911 also sets the impedance at RX_RF, so it scales the K901 leak alike. Adjust on the bench.\n"
     "R908 dissipates ≈ 0.11 W at 5 W: 1206.", [
        R("R908", "2.2k", "ANT", "TAP1", R1206), R("R909", "51", "TAP1", "GND"),
        R("R910", "1k", "TAP1", "TAP_ATT"), R("R911", "2.7", "TAP_ATT", "GND"),
    ]),
    ("Accessory port: external PA (not fitted)", "J902 (RCA) keys a PA: Q902 pulls it to GND while TR is high, open drain, ≤ 24 V and\n"
     "≤ 0.2 A (a tube PA with a high keying voltage needs a relay in between). D905 at the jack clamps the spike of a\n"
     "relay coil without a flyback diode and ESD from the cable. The firmware keys before it drives the PA and drops\n"
     "the key after. J903: I²C behind U901, which isolates a shorted or stuck cable from the internal bus\n"
     "and frees it with clock pulses, and +5 V through F901 (draw ≤ 50 mA: U101 already runs warm).", not_fitted([
        Part("Transistor_FET:BSS138", "Q902", "BSS138", "Package_TO_SOT_SMD:SOT-23", {"G": "TR", "S": "GND", "D": "TX_OUT"},
             fields=BSS138),
        C("C911", "1n C0G", "TX_OUT", "GND"),
        Part("Device:D_Zener", "D905", "SMAJ24A", "Diode_SMD:D_SMA", {"K": "TX_OUT", "A": "GND"}, rot_=90,
             fields=src("824500241", alt=("Littelfuse", "SMAJ24A"))),
        Part("Connector:Conn_Coaxial", "J902", "RCA TX out", "osw:RCA_SameSky_RCJ-01x_Horizontal",
             {"1": "TX_OUT", "2": "GND"}, fields=src("RCJ-011", "Same Sky")),
        Part("osw:TCA4307", "U901", "TCA4307", "Package_SO:VSSOP-8_3x3mm_P0.65mm", {
            "VCC": "+3V3", "GND": "GND", "EN": "+3V3", "READY": "ACC_READY", "SDAIN": "I2C_SDA", "SCLIN": "I2C_SCL",
            "SDAOUT": "ACC_SDA_B", "SCLOUT": "ACC_SCL_B"}, fields=src("TCA4307DGKR", TI)),
        C("C912", "100n", "+3V3", "GND"), R("R912", "10k", "+3V3", "ACC_READY"),
        R("R913", "4.7k", "+3V3", "ACC_SDA_B"), R("R914", "4.7k", "+3V3", "ACC_SCL_B"),
        R("R915", "100", "ACC_SDA_B", "ACC_SDA"), R("R916", "100", "ACC_SCL_B", "ACC_SCL"),
        Part("Power_Protection:WE-TVS-82400102", "D904", "82400102", "Package_TO_SOT_SMD:SOT-23-6", {
            "1": "ACC_SDA", "2": "GND", "3": "ACC_SCL", "4": "ACC_SCL", "5": "ACC_5V", "6": "ACC_SDA"},
             fields=src("82400102", alt=(ST, "USBLC6-2SC6"))),
        C("C913", "100p C0G", "ACC_SDA", "GND"), C("C914", "100p C0G", "ACC_SCL", "GND"),
        Part("Device:Polyfuse", "F901", "0.1 A hold", "Fuse:Fuse_1206_3216Metric", {"1": "+5V", "2": "ACC_5V"}, rot_=90,
             fields=src("MF-NSMF010-2", "Bourns")),
        C("C915", "100n", "ACC_5V", "GND"),
        Part("Connector:Screw_Terminal_01x04", "J903", "ACC I2C", "osw:TerminalBlock_Wuerth_691253510004_1x04_P5.08mm_Horizontal",
             {"1": "GND", "2": "ACC_SDA", "3": "ACC_SCL", "4": "ACC_5V"},
             fields=src("691253510004", alt=("Phoenix Contact", "1715747"))),
    ])),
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

# 7th-order Chebyshev low-pass, 0.1 dB, 50 ohm (sim/filters): C1 L2 C3 L4 C3 L2 C1, C0G 100 V
LPF = {   # band: fc [MHz], C1, (L2, core), C3, (L4, core)
    "80": ("4.45", "820p", ("2.6µ T50-2 23t", FT50, T50_2), "1.5n", ("2.8µ T50-2 24t", FT50, T50_2)),
    "40": ("8.1", "470p", ("1.39µ T37-6 22t", T37, T37_6), "820p", ("1.54µ T37-6 23t", T37, T37_6)),
    "20": ("17", "220p", ("0.67µ T37-6 15t", T37, T37_6), "390p", ("0.74µ T37-6 16t", T37, T37_6)),
    "10": ("33", "110p", ("0.34µ T37-6 11t", T37, T37_6), "200p", ("0.38µ T37-6 11t", T37, T37_6)),
}
LPF_ATT = {"80": "2nd harmonic ≥ 40 dB, 3rd ≥ 70 dB", "40": "2nd harmonic ≥ 48 dB, 3rd ≥ 77 dB",
           "20": "2nd harmonic ≥ 45 dB, 3rd ≥ 76 dB", "10": "2nd harmonic ≥ 48 dB, 3rd ≥ 81 dB"}


def _lpf(i, b):
    fc, c1, (l2, fp2, src2), c3, (l4, fp4, src4) = LPF[b]
    n = [f"LPF{b}_I", f"LPF{b}_2", f"LPF{b}_3", f"LPF{b}_O"]
    x = b not in FITTED
    return [band_relay(f"K12{i}1", f"BAND{b}_N", "LPF_IN", n[0], "LPF_OUT", n[3], dnp=x),
            C(f"C12{i}1", f"{c1} C0G 100V", n[0], "GND", C1206, dnp=x),
            L(f"L12{i}1", l2, n[0], n[1], fp2, fields=src2, dnp=x),
            C(f"C12{i}2", f"{c3} C0G 100V", n[1], "GND", C1206, dnp=x),
            L(f"L12{i}2", l4, n[1], n[2], fp4, fields=src4, dnp=x),
            C(f"C12{i}3", f"{c3} C0G 100V", n[2], "GND", C1206, dnp=x),
            L(f"L12{i}3", l2, n[2], n[3], fp2, fields=src2, dnp=x),
            C(f"C12{i}4", f"{c1} C0G 100V", n[3], "GND", C1206, dnp=x)]


lowpass = Sheet("Low-pass", "lowpass.kicad_sch", "7th-order low-pass of each band, in transmit and receive", [
    (f"{b} m: fc {LPF[b][0]} MHz", f"Chebyshev 0.1 dB, 50 Ω (sim/filters): {LPF_ATT[b]}. Also in the receive path,\n"
     "where it suppresses the responses of the Tayloe detector at 3f and 5f.", _lpf(i, b)) for i, b in enumerate(BANDS)])

# Receive band-pass: series LC and shunt LC at the band (10 m: 26.9-29.7 MHz, 11 m included); broad, because the
# low-pass of the band sits before it. Würth WE-RFI (µH) and WE-KI (nH) inductors, 1008.
BPF = {   # band: series L, its order code, series C, shunt L, its order code, shunt C, resonance [MHz]
    "80": ("8.2µ", "744762382A", "220p C0G", "820n", "744762282A", "2.2n C0G", "3.75"),
    "40": ("4.7µ", "744762347A", "100p C0G", "470n", "744762247A", "1n C0G", "7.34"),
    "20": ("2.2µ", "744762322A", "56p C0G", "220n", "744762222A", "560p C0G", "14.35"),
    "10": ("1µ", "744762310A", "33p C0G", "100n", "744762210A", "330p C0G", "27.7"),
}


def _bpf(i, b):
    ls, ls_pn, cs, lp, lp_pn, cp, _ = BPF[b]
    x = b not in FITTED
    return [band_relay(f"K13{i}1", f"BAND{b}_N", "RX_RF", f"BPF{b}_I", "BPF_OUT", f"BPF{b}_O", dnp=x),
            L(f"L13{i}1", ls, f"BPF{b}_I", f"BPF{b}_1", fields=src(ls_pn), dnp=x),
            C(f"C13{i}1", cs, f"BPF{b}_1", f"BPF{b}_O", dnp=x),
            L(f"L13{i}2", lp, f"BPF{b}_O", "GND", fields=src(lp_pn), dnp=x),
            C(f"C13{i}2", cp, f"BPF{b}_O", "GND", dnp=x)]


bandpass = Sheet("Band-pass", "bandpass.kicad_sch", "Receive band-pass of each band", [
    (f"{b} m" + (" and 11 m" if b == "10" else ""),
     f"Series LC and shunt LC, both at {BPF[b][6]} MHz. Broad: the low-pass of the band sits before it."
     + (" Covers 26.9–29.7 MHz, so 11 m (receive only) uses it too." if b == "10" else ""), _bpf(i, b))
    for i, b in enumerate(BANDS)])

# --------------------------------------------------------------------------- front panel
JACK_SW = "Connector_Audio:AudioJack3_SwitchT"           # tip with a break contact (TN): SJ1-3524N
front = Sheet("Front", "front.kicad_sch", "Controls, audio, display connector, loudspeaker amplifier", [
    ("Controls", "Encoder and two buttons; OLED (SSD1306, I²C) on J1001. No front PCB: a plate above the board holds\n"
     "the display, the encoder and the buttons reach through it (shaft extension, printed caps).", [
        Part("Device:RotaryEncoder_Switch", "SW1001", "WS-ENTV", "osw:RotaryEncoder_Wurth_WS-ENTV-Switch_Vertical_H20mm",
             {"A": "ENC_A", "B": "ENC_B", "C": "GND", "S1": "ENC_SW", "S2": "GND"}, fields=src("482020514001")),
        R("R1001", "10k", "+3V3", "ENC_A"), R("R1002", "10k", "+3V3", "ENC_B"), R("R1003", "10k", "+3V3", "ENC_SW"),
        C("C1001", "10n", "ENC_A", "GND"), C("C1002", "10n", "ENC_B", "GND"),
        Part("Switch:SW_Push", "SW1002", "BTN1", "Button_Switch_THT:SW_PUSH_6mm", {"1": "BTN1_N", "2": "GND"}, fields=TACT),
        Part("Switch:SW_Push", "SW1003", "BTN2", "Button_Switch_THT:SW_PUSH_6mm", {"1": "BTN2_N", "2": "GND"}, fields=TACT),
        Part("Connector_Generic:Conn_01x04", "J1001", "OLED I2C", "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical",
             {"1": "GND", "2": "+3V3", "3": "I2C_SCL", "4": "I2C_SDA"}, fields=src("61300411121", alt=("Samtec", "TSW-104-07-G-S"))),
    ]),
    ("Microphone and PTT, key", "Electret with bias; gain ≈ 23 into the Pico ADC (oversampled). Ring = PTT.\n"
     "C1012–C1015 at the jacks short RF picked up by the cables to ground. MK1001 (not fitted): internal electret on\n"
     "the break contact of J1002, in use while no microphone is plugged in.", [
        Part(JACK_SW, "J1002", "MIC", "Connector_Audio:Jack_3.5mm_CUI_SJ1-3524N_Horizontal",
             {"T": "MIC_RAW", "R": "PTT_N", "S": "GND", "TN": "MIC_INT"}, fields=src("SJ1-3524N", "Same Sky")),
        R("R1004", "100", "+3.3VA", "MIC_VCC"), C("C1003", "10µ", "MIC_VCC", "GND", C1206), R("R1005", "2.2k", "MIC_VCC", "MIC_RAW"),
        C("C1004", "1µ", "MIC_RAW", "MIC_AC"), R("R1006", "100k", "MIC_AC", "VMID"),
        R("R1007", "10k", "+3.3VA", "VMID"), R("R1008", "10k", "VMID", "GND"), C("C1005", "10µ", "VMID", "GND", C1206),
        R("R1009", "22k", "MIC_AMP", "MIC_FB"), R("R1010", "1k", "MIC_FB", "MIC_FBC"), C("C1006", "10µ", "MIC_FBC", "GND", C1206),
        R("R1011", "1k", "MIC_AMP", "MIC_ADC"), C("C1007", "10n", "MIC_ADC", "GND"),
        R("R1012", "10k", "+3V3", "PTT_N"),
        Part("Connector_Audio:AudioJack3", "J1003", "KEY", "Connector_Audio:Jack_3.5mm_CUI_SJ1-3523N_Horizontal",
             {"T": "KEY_N", "R": "KEY2_N", "S": "GND"}, fields=src("SJ1-3523N", "Same Sky")),
        R("R1013", "10k", "+3V3", "KEY_N"), R("R1014", "10k", "+3V3", "KEY2_N"),
        C("C1012", "1n C0G", "MIC_RAW", "GND"), C("C1013", "1n C0G", "PTT_N", "GND"),
        C("C1014", "1n C0G", "KEY_N", "GND"), C("C1015", "1n C0G", "KEY2_N", "GND"),
        Part("Device:Microphone_Condenser", "MK1001", "electret", "Sensor_Audio:POM-2244P-C3310-2-R",
             {"2": "MIC_INT", "1": "GND"}, dnp=True, fields=src("POM-2244P-C3310-2-R", "PUI Audio")),
        C("C1016", "1n C0G", "MIC_INT", "GND", dnp=True),
    ]),
    ("Headphones", "PWM audio from the Pico through a 2-pole RC (16 kHz) and a buffer. Without a plug the break\n"
     "contact of J1004 passes the audio on to the loudspeaker amplifier (SPK_IN).", [
        *opamp("Amplifier_Operational:TLV9062xD", "U1001", "TLV9062", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("MIC_AC", "MIC_FB", "MIC_AMP"), ("AF_FILT", "AF_OUT", "AF_OUT"), "+3.3VA", fields=TLV9062),
        C("C1008", "100n", "+3.3VA", "GND"),
        R("R1015", "1k", "AUDIO_PWM", "AF1"), C("C1009", "10n", "AF1", "GND"),
        R("R1016", "1k", "AF1", "AF_FILT"), C("C1010", "10n", "AF_FILT", "GND"),
        CP("C1011", "47µ 16V", "AF_OUT", "AF_AC", "Capacitor_SMD:CP_Elec_6.3x5.4", we="865060343004"), R("R1017", "33", "AF_AC", "PHONES"),
        Part(JACK_SW, "J1004", "PHONES", "Connector_Audio:Jack_3.5mm_CUI_SJ1-3524N_Horizontal",
             {"T": "PHONES", "R": "PHONES", "S": "GND", "TN": "SPK_IN"}, fields=src("SJ1-3524N", "Same Sky")),
    ]),
    ("Loudspeaker amplifier (not fitted)", "LM4871, class AB with bridged outputs (no switching edges near the receiver), from +5VF.\n"
     "Gain 2 × R1020/R1019 = 2: ≈ 0.6 W into 8 Ω at full volume. R1018 holds the input quiet while headphones are\n"
     "plugged in. J1006: both terminals carry audio, neither may touch ground.", not_fitted([
        R("R1018", "10k", "SPK_IN", "GND"), C("C1017", "100n", "SPK_IN", "SPK_AC"),
        R("R1019", "22k", "SPK_AC", "SPK_N"), R("R1020", "22k", "SPK_N", "SPK_O1"),
        Part("osw:LM4871", "U1002", "LM4871", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", {
            "SHUTDOWN": "SPK_SD", "BYPASS": "SPK_BYP", "+": "SPK_BYP", "-": "SPK_N", "VO1": "SPK_O1", "VDD": "+5VF",
            "GND": "GND", "VO2": "SPK_O2"}, fields=src("LM4871MX/NOPB", TI)),
        R("R1021", "10k", "SPK_SD", "GND"), C("C1018", "1µ", "SPK_BYP", "GND"),
        C("C1019", "10µ", "+5VF", "GND", C1206), C("C1020", "100n", "+5VF", "GND"),
        Part("Connector:Screw_Terminal_01x02", "J1006", "SPEAKER", "osw:TerminalBlock_Wuerth_691253510002_1x02_P5.08mm_Horizontal",
             {"1": "SPK_O1", "2": "SPK_O2"}, dnp=True, fields=src("691253510002", alt=("Phoenix Contact", "1715721"))),
    ])),
    ("Display connector (not fitted)", "SPI TFT (ILI9341, ST7789; 2.4–4 inch modules in the pin order of the common red boards).\n"
     "CS is tied low (the only SPI device), RESET comes from R1022/C1021 (the firmware also sends a soft reset).\n"
     "Q1001 switches the backlight from +3V3F, GP1 low = on, PWM for dimming; R1024 keeps it off during reset.\n"
     "R209–R211 (sheet MCU) at the Pico damp the edges on the long way across the board.\n"
     "Pins 10–14 on modules with capacitive touch: CTP_SCL, CTP_RST, CTP_SDA, CTP_INT, SD_CS (FT6336 on I²C, 0x38:\n"
     "fit R1025/R1026; the firmware polls it). With resistive touch: T_CLK, T_CS, T_DIN, T_DO, T_IRQ (XPT2046, see\n"
     "Touch, resistive). JP1001 as delivered puts pin 11 on LCD_RST: the reset of a capacitive touch, or T_CS held\n"
     "high, so a resistive touch stays off. R1027 keeps the SD card of a capacitive module off, or pulls T_IRQ up.\n"
     "The first boards have no TFT: this group, R209–R211 and the front supply stay empty (OLED on J1001).", not_fitted([
        Part("Connector_Generic:Conn_01x14", "J1005", "TFT SPI", "Connector_PinHeader_2.54mm:PinHeader_1x14_P2.54mm_Vertical", {
            "1": "+3V3F", "2": "GND", "3": "GND", "4": "LCD_RST", "5": "DISP_DC", "6": "DISP_MOSI", "7": "DISP_SCK",
            "8": "LCD_LED", "9": None, "10": "CTP_SCL", "11": "CTP_RST", "12": "CTP_SDA", "13": "CTP_INT", "14": "SD_CS"},
             fields=src("61301411121", alt=("Samtec", "TSW-114-07-G-S"))),
        R("R1025", "100", "I2C_SCL", "CTP_SCL", dnp=True), R("R1026", "100", "I2C_SDA", "CTP_SDA", dnp=True),
        R("R1027", "10k", "+3V3F", "SD_CS"),
        R("R1022", "10k", "+3V3F", "LCD_RST"), C("C1021", "1µ", "LCD_RST", "GND"),
        Part("Transistor_FET:AO3401A", "Q1001", "AO3401A", "Package_TO_SOT_SMD:SOT-23",
             {"G": "LCD_BL_G", "S": "+3V3F", "D": "LCD_LED"}, fields=src("AO3401A", "Alpha & Omega")),
        R("R1023", "1k", "LCD_BL", "LCD_BL_G"), R("R1024", "4.7k", "+3V3F", "LCD_BL_G"),
        C("C1022", "10µ", "+3V3F", "GND", C1206), C("C1023", "100n", "+3V3F", "GND"),
    ])),
    ("Touch, resistive (option, not fitted)", "For modules with resistive touch (XPT2046 on SPI). U1003 bridges I2C1\n"
     "(0x28) to an SPI of its own at 455 kHz, so the display SPI and the Pico pins stay as they are. To use it: fit\n"
     "U1003, C1024, R1028, R1029 and R1030, cut JP1001 between 1 and 2 and close 2–3 (pin 11 = T_CS from CS0). The\n"
     "firmware polls the touch; T_IRQ is not needed. Never together with R1025/R1026: the bridge would drive I2C1.\n"
     "R1030 is the pull-up the data sheet asks for on INT.", [
        Part("Interface_Expansion:SC18IS606PW", "U1003", "SC18IS606PW", "Package_SO:TSSOP-16_4.4x5mm_P0.65mm", {
            "SDA": "I2C_SDA", "SCL": "I2C_SCL", "~{INT}": "RTP_INT", "~{RESET}": "+3V3", "A0": "GND", "A1": "GND",
            "A2": "GND", "~{SS0}/GPIO0": "RTP_CS", "~{SS1}/GPIO1": None, "~{SS2}/GPIO2": None, "MOSI": "RTP_MOSI",
            "SPICLK": "RTP_CLK", "MISO": "CTP_INT", "V_{DD}": "+3V3", "VREFP": "+3V3", "V_{SS}": "GND"},
             dnp=True, fields=src("SC18IS606PWJ", "NXP Semiconductors")),
        C("C1024", "100n", "+3V3", "GND", dnp=True),
        R("R1030", "10k", "+3V3", "RTP_INT", dnp=True),
        R("R1028", "100", "RTP_CLK", "CTP_SCL", dnp=True), R("R1029", "100", "RTP_MOSI", "CTP_SDA", dnp=True),
        Part("Jumper:SolderJumper_3_Bridged12", "JP1001", "T_CS", "Jumper:SolderJumper-3_P1.3mm_Bridged12_RoundedPad1.0x1.5mm",
             {"1": "LCD_RST", "2": "CTP_RST", "3": "RTP_CS"}),
    ]),
    ("Mechanical", "Mounting holes on GND (case ground); H5 in the middle and H6 in front of the encoder, as on the "
                   "PA25 and the tuner.", [
        Part("Mechanical:MountingHole_Pad", "H1", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H2", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H3", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H4", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H5", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H6", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
    ]),
])

SHEETS = [power, mcu, synth, receiver, codec, hybrid, envelope, pa, rfout, front, panet, lowpass, bandpass]
