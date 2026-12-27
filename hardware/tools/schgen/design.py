"""OpenShortWave OSW v0.3: every part and connection, sheet by sheet. v0.2, the routed 5 W board with three BS170,
is archived (branch osw-5w, tag osw-v0.2); v0.3 (since 21 December 2026) transmits 25 W in polar on the board: one
EPC2052 with its own LMG1020 driver, network and relay per band under one heat sink, and an envelope converter for
3.5 A. The first build fits the transmitter of 20 m and of 11+10 m (TX_FITTED); the receiver has every band.

Part(lib_id, reference, value, footprint, {pin number or pin name: net}). None marks an unconnected pin.
Rails: +VIN (protected input), +5V (linear), +5VP (linear, the gate drivers of the PA), +5VA and +3.3VA (analog
LDOs), +3V3 (Pico regulator), +5VF and +3V3F (front: loudspeaker and display, from the synchronized buck U107 and the
LDO U106).
"""
from build import Part, Sheet

R0805, C0805, C1206, C1210 = ("Resistor_SMD:R_0805_2012Metric", "Capacitor_SMD:C_0805_2012Metric",
                              "Capacitor_SMD:C_1206_3216Metric", "Capacitor_SMD:C_1210_3225Metric")
R0603, R1206, R2512 = ("Resistor_SMD:R_0603_1608Metric", "Resistor_SMD:R_1206_3216Metric",
                       "Resistor_SMD:R_2512_6332Metric")
C0402 = "Capacitor_SMD:C_0402_1005Metric"
# the gate loops of the PA: copies of KiCad's footprints without their silkscreen outlines (footprints.py, NEXT.md S1)
C0402_NO, R0603_NO = "osw:C_0402_1005Metric_NoOutline", "osw:R_0603_1608Metric_NoOutline"
BASE_FP = {C0402_NO: C0402, R0603_NO: R0603}          # the footprint the order codes below are listed under
FILM_L = "Capacitor_THT:C_Rect_L26.5mm_W7.0mm_P22.50mm_MKS4"          # film capacitor 26 x 7 mm, 16.5 mm high
FILM_S = "Capacitor_THT:C_Rect_L18.0mm_W5.0mm_P15.00mm_FKS3_FKP3"     # film capacitor 18 x 5 mm, 11 mm high
HTSSOP16 = "Package_SO:HTSSOP-16-1EP_4.4x5mm_P0.65mm_EP3.4x5mm_Mask2.46x2.31mm"
SOIC14 = "Package_SO:SOIC-14_3.9x8.7mm_P1.27mm"
TP_FP = "TestPoint:TestPoint_Pad_D1.5mm"
T68 = "osw:L_Toroid_T68_Vertical"             # standing: RF chokes and low-pass inductors
T106 = "osw:L_Toroid_T106_Horizontal"         # lying flat, both ends at the gap of the winding: series inductors

# Sources for the BOM (Manufacturer/MPN, Manufacturer 2/MPN 2): Würth Elektronik first wherever it makes the part
# (order codes checked against the Würth datasheets in December 2026), a standard part of another maker second.
# Resistors and capacitors without a Würth part stay generic, without an MPN: the Value field and the footprint give
# value, size and rating. Resistors: thick film, 1 %. C0G capacitors: 5 % (3.3 pF ±0.25 pF, 6.8 pF ±0.5 pF), 50 V
# where the Value field names no voltage. Every other part has a standard part as its first source. The second
# sources of the Würth resistors and capacitors follow the code systems of Yageo (RC), Murata (GRM) and Samsung:
# any part with the same value, size and rating fits.
WE = "Würth Elektronik"
WE_R = {  # WRIS-RSKS thick film, anti-sulfur: 0805 and 1206, 1 %, 0.25 W (330 Ω: 5 %; 0 Ω: jumper); 0603 5.6 Ω:
    # 5 %, 0.1 W
    (R0805, "0"): "560112120002", (R0805, "10"): "560112120008", (R0805, "100"): "560112120020",
    (R0805, "330"): "560112120014", (R0805, "1k"): "560112120027", (R0805, "4.7k"): "560112120030",
    (R0805, "10k"): "560112120004", (R0805, "22k"): "560112120032", (R0805, "47k"): "560112120034",
    (R0805, "100k"): "560112120013", (R1206, "2.2k"): "560112132019",
    (R0805, "2.2"): "560112120018", (R1206, "1.2"): "560112132010", (R0603, "5.6"): "560112116051"}
WE_C = {  # WCAP-CSGP up to 100 V (NP0 = C0G 50 V, X7R 50 V or 25 V, X5R 16 V or 10 V), WCAP-CSMH 200 V and up,
    # WCAP-FTBP (polypropylene) and WCAP-FTBE (polyester) film
    (C0805, "150p C0G"): "885012007058", (C0805, "47p C0G"): "885012007055", (C0805, "220p C0G"): "885012007059",
    (C0805, "1n C0G"): "885012007063", (C0805, "10n"): "885012207092", (C0805, "100n"): "885012207098",
    (C0805, "330n"): "885012207101", (C0805, "1µ"): "885012207078", (C0805, "1µ 25V"): "885012207078",
    (C1206, "10µ"): "885012208069", (C1206, "10µ 25V"): "885012208069", (C1206, "22µ"): "885012108018",
    (C1206, "220p C0G 200V"): "885342008002",
    (C1210, "10µ 25V"): "885012209028", (C0402, "1µ 10V"): "885012105012", (C0402, "100n 16V"): "885012205037",
    (FILM_L, "1.5µ 250V PP"): "890273326007CS", (FILM_S, "330n 250V PET"): "890273425001CS"}


MU, SAM = "Murata", "Samsung Electro-Mechanics"
STD_C = {  # second sources of the Würth capacitors: (footprint, Value field) -> (manufacturer, part number)
    (C0805, "100n"): (MU, "GRM21BR71H104KA01L"), (C0805, "10n"): (MU, "GRM21BR71H103KA01L"),
    (C0805, "330n"): (SAM, "CL21B334KBFNNNE"), (C0805, "1µ"): (MU, "GRM21BR71E105KA99L"),
    (C0805, "1µ 25V"): (MU, "GRM21BR71E105KA99L"), (C0805, "1n C0G"): (MU, "GRM2165C1H102JA01D"),
    **{(C0805, f"{v} C0G"): (MU, f"GRM2165C1H{code}JA01D") for v, code in (
        ("150p", "151"), ("47p", "470"), ("220p", "221"))},
    (C1206, "10µ"): (MU, "GRM31CR71E106KA12L"), (C1206, "10µ 25V"): (MU, "GRM31CR71E106KA12L"),
    (C1206, "22µ"): (MU, "GRM31CR61C226KE15L"), (C1210, "10µ 25V"): (MU, "GRM32ER71E106KA12L"),
    (C0402, "1µ 10V"): (MU, "GRM155R61A105KE15D"), (C0402, "100n 16V"): (MU, "GRM155R71C104KA88D"),
    ("CP", "47µ 16V"): ("Panasonic", "EEE-FK1C470P"), ("CP", "220µ 25V"): ("Panasonic", "EEE-FK1E221P"),
}


def yageo(fp, val):
    """Yageo order code of a resistor (RC series, thick film, 1 %; 0 ohm: jumper), the second source."""
    size = {R0603: "0603", R0805: "0805", R1206: "1206"}[fp]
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
    base = BASE_FP.get(fp, fp)
    we = WE_R.get((base, val))
    return Part("Device:R", ref, val, fp, {"1": a, "2": b}, rot_=90, dnp=dnp,
                fields=two_sources(we, ("Yageo", yageo(base, val)) if we else None))


def C(ref, val, a, b, fp=C0805, dnp=False):
    base = BASE_FP.get(fp, fp)
    return Part("Device:C", ref, val, fp, {"1": a, "2": b}, rot_=90, dnp=dnp,
                fields=two_sources(WE_C.get((base, val)), STD_C.get((base, val))))


def CP(ref, val, plus, minus, fp="Capacitor_SMD:CP_Elec_8x10", we=None):
    return Part("Device:C_Polarized", ref, val, fp, {"1": plus, "2": minus},
                fields=two_sources(we, STD_C.get(("CP", val))))


def L(ref, val, a, b, fp="Inductor_SMD:L_1008_2520Metric", fields=None, dnp=False):
    return Part("Device:L", ref, val, fp, {"1": a, "2": b}, rot_=90, dnp=dnp, fields=fields)


def FB(ref, a, b, dnp=False):
    return Part("Device:FerriteBead_Small", ref, "600R@100MHz", "Inductor_SMD:L_0805_2012Metric", {"1": a, "2": b},
                rot_=90, dnp=dnp, fields=src("742792040", alt=(MU, "BLM21PG601SN1D")))


T68_2 = src("T68-2", "Micrometals", ("Amidon", "T-68-2"))      # iron powder, mix 2: RF chokes, low-pass of 80 m
T68_6 = src("T68-6", "Micrometals", ("Amidon", "T-68-6"))      # mix 6: low-pass of 40, 20 and 10 m
T106_2 = src("T106-2", "Micrometals", ("Amidon", "T-106-2"))   # series inductor of 80 m
T106_6 = src("T106-6", "Micrometals", ("Amidon", "T-106-6"))   # series inductors of 40 and 20 m
T106_17 = src("T106-17", "Micrometals")                         # series inductor of 11+10 m (mix 17, A_L 5.1 nH)
BANDS = ("80", "40", "20", "10")                                # order of the band relays; 10 = 11 and 10 m
FITTED = BANDS                     # receive filters (low-pass, band-pass) of every band fitted
TX_FITTED = ("20", "10")           # transmitter stages, networks and their relays fitted in the first build (the
                                   # owner, 21 December 2026); the others DNP. All four: BANDS.
ACC_FITTED = False                 # the accessory port J903 and its parts in the first build: not fitted, it is
                                   # optional (the owner, 22 December 2026)


def band_relay(ref, coil, com1, no1, com2, no2, dnp=False):
    """Band relay: contact 11-14 connects com1 to the band side no1, 21-24 connects com2 to no2."""
    return Part("Relay:Omron_G6K-2", ref, "G6K-2F-Y 5VDC", "Relay_SMD:Relay_DPDT_Omron_G6K-2F-Y", {
        "A1": "+5V", "A2": coil, "11": com1, "12": None, "14": no1, "21": com2, "22": None, "24": no2}, dnp=dnp,
        fields=src("G6K-2F-Y DC5", "Omron"))
TACT = src("430186043716", alt=("Omron", "B3F-1000"))          # WS-TATV 6 x 6 mm, 4.3 mm, 160 gf
TI, ST, DIODES, ONSEMI = "Texas Instruments", "STMicroelectronics", "Diodes Incorporated", "onsemi"
SS34 = src("SSA34-E3/61T", "Vishay", (DIODES, "B340A-13-F"))   # any SS34 in SMA fits; Vishay calls it SSA34
L78M05 = src("L78M05CDT-TR", ST)
AP2112 = src("AP2112K-3.3TRG1", DIODES)
TLV9062 = src("TLV9062IDR", TI)
CBT3253 = src("SN74CBT3253CDR", TI)     # TI discontinued the SN74CBT3253DR; the C version has the same pins
BSS138 = src("BSS138", ONSEMI)
BS170 = src("BS170", ONSEMI)


def TP(ref, net, dnp=False):
    """Test point: a bare SMD pad of 1.5 mm for a probe tip. Part of the board, so it stays off the BOM."""
    return Part("Connector:TestPoint", ref, net, TP_FP, {"1": net}, dnp=dnp)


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
power = Sheet("Power", "power.kicad_sch", "Power: input protection, 5 V linear, analog rails, front buck", [
    ("Input 9–16 V", "Barrel jack or screw terminal (5 A, 13.8 V supply). Polyfuse, P-channel MOSFET against reverse\n"
     "polarity, TVS. Q101 conducts when the input has the right polarity (R103 pulls its gate to ground, D104 holds\n"
     "V_GS at 12 V) and blocks a reversed input; at 3 A it loses ≈ 0.1 W, an SS34 would lose 1.5 W. F101 holds 5 A at\n"
     "23 °C (4.2 A at 40 °C) and trips at 10 A; its 16 V are the top of the input range, D102 clamps above.", [
        Part("Connector:Barrel_Jack_Switch", "J101", "DC 5.5/2.1", "osw:BarrelJack_Wuerth_6941xx301002",
             {"1": "VIN_RAW", "2": "GND", "3": None}, fields=src("694106301002")),
        Part("Connector:Screw_Terminal_01x02", "J102", "VIN", "osw:TerminalBlock_Wuerth_691214110002_1x02_P3.50mm_Horizontal",
             {"2": "VIN_RAW", "1": "GND"}, fields=src("691214110002", alt=("Phoenix Contact", "1751248"))),
        Part("Device:Polyfuse", "F101", "5 A hold", "Fuse:Fuse_2920_7451Metric", {"1": "VIN_RAW", "2": "VIN_F"}, rot_=90,
             fields=src("MF-LSMF500/16X-2", "Bourns")),
        Part("Transistor_FET:SUD50P04-08", "Q101", "IPD50P04P4L-11", "Package_TO_SOT_SMD:TO-252-3_TabPin2",
             {"G": "Q101_G", "D": "VIN_F", "S": "+VIN"}, fields=src("IPD50P04P4L11ATMA1", "Infineon")),
        R("R103", "10k", "Q101_G", "GND"),
        Part("Device:D_Zener", "D104", "BZT52C12", "Diode_SMD:D_SOD-123", {"K": "+VIN", "A": "Q101_G"}, rot_=90,
             fields=src("BZT52C12-7-F", DIODES)),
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
    ("5 V digital: linear regulator", "Linear: the rail of the Pico, the relays and the logic carries no switching harmonics.\n"
     "U101 dissipates ≈ 1.3 W at 13.8 V, a little more while transmitting (two more relays; the gate drivers of the PA\n"
     "have U805, sheet PA): ≥ 6 cm² of ground copper at its tab, with vias.", [
        Part("Regulator_Linear:L7805", "U101", "L78M05CDT", "Package_TO_SOT_SMD:TO-252-3_TabPin2",
             {"IN": "+VIN", "GND": "GND", "OUT": "+5V"}, fields=L78M05),
        C("C105", "330n", "+VIN", "GND"), C("C106", "10µ", "+5V", "GND", C1206), C("C107", "100n", "+5V", "GND"),
        TP("TP103", "+5V"),
    ]),
    ("Analog rails", "+5VA from +VIN (LDO, ≈ 40 mA: codec, mixers, op-amps); +3.3VA from +5V (LDO: Si5351,\n"
     "dividers, codec digital). VSYS feeds the Pico 2, whose own converter makes +3V3.", [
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
    ("Front supply: synchronized buck", "+5VF feeds the loudspeaker amplifier and, through U106, the display (+3V3F).\n"
     "U107 (LM63610, VSEL = VCC: fixed 5 V) runs from +VIN behind FB103 and C124/C125, which keep its input\n"
     "current off +VIN. The Pico clocks it on SYNC/MODE (SYNC_5VF, GP4: 150 MHz ÷ 70 = 2.1429 MHz); with a clock\n"
     "there it runs in forced PWM at that frequency, so its harmonics (n × 2.1429 MHz) fall between the bands: 3.5–3.8\n"
     "between 2.14 and 4.29, 7.0–7.2 between 6.43 and 8.57, 14.0–14.35 between 12.86 and 15.00, 28.0–29.7 between\n"
     "27.86 and 30.00 MHz. Without the clock (boot) it runs in auto mode: its own 2.1 MHz, fewer pulses at light\n"
     "load. RT on AGND, EN on +VIN. Fallback, not fitted: the linear U105 with C118 instead of U107 and L102; never both.", [
        FB("FB103", "+VIN", "5VF_IN"),
        C("C124", "10µ 25V", "5VF_IN", "GND", C1206), C("C125", "100n", "5VF_IN", "GND"),
        Part("power:PWR_FLAG", "#FLG07", "PWR_FLAG", "", {"1": "5VF_IN"}),
        Part("osw:LM63610", "U107", "LM63610", HTSSOP16, {
            "VIN": "5VF_IN", "EN": "5VF_IN", "SW": "SW_5VF", "CBOOT": "BST_5VF", "VCC": "VCC_5VF",
            "VSEL": "VCC_5VF", "RT": "GND", "SYNC/MODE": "SYNC_5VF", "~{RESET}": None, "FB": "+5VF",
            "AGND": "GND", "PGND": "GND"}, fields=src("LM63610DQPWPRQ1", TI)),
        C("C126", "220n", "BST_5VF", "SW_5VF"), C("C127", "1µ", "VCC_5VF", "GND"),
        L("L102", "4.7µ", "SW_5VF", "+5VF", "Inductor_SMD:L_Wuerth_MAPI-4030", fields=src("74438357047")),
        C("C128", "22µ", "+5VF", "GND", C1206), C("C129", "22µ", "+5VF", "GND", C1206),
        C("C119", "10µ", "+5VF", "GND", C1206), C("C120", "100n", "+5VF", "GND"),
        Part("Regulator_Linear:L7805", "U105", "L78M05CDT", "Package_TO_SOT_SMD:TO-252-3_TabPin2",
             {"IN": "+VIN", "GND": "GND", "OUT": "+5VF"}, dnp=True, fields=L78M05),
        C("C118", "330n", "+VIN", "GND", dnp=True),
        Part("Regulator_Linear:AP7361C-33E", "U106", "AP7361C-33E", "Package_TO_SOT_SMD:SOT-223-3_TabPin2",
             {"VI": "+5VF", "GND": "GND", "VO": "+3V3F"}, fields=src("AP7361C-33E-13", DIODES)),
        C("C121", "1µ", "+5VF", "GND"), C("C122", "10µ", "+3V3F", "GND", C1206), C("C123", "100n", "+3V3F", "GND"),
        TP("TP106", "+5VF"), TP("TP107", "+3V3F"),
    ]),
])

# --------------------------------------------------------------------------- MCU
PICO = "osw:RaspberryPi_Pico_2"
mcu = Sheet("MCU", "mcu.kicad_sch", "Raspberry Pi Pico 2, port expander, housekeeping ADC", [
    ("Pico 2", "GP2/GP3: SPI0 to the display (SCK, MOSI), GP5 its D/C, GP1 the backlight (PWM). GP6/GP7: I²C1 for\n"
     "the slow parts. GP10–13: I²S to the codec (PIO). GP14/15: envelope PWM, center-aligned, high = FET on (HI\n"
     "and LI of U701). GP18/GP19: Si5351 bus, timed by the PIO (GP2/GP3 in the quick test); GP20 next to them: CLK_MON\n"
     "for the PIO counter. GP4: clock of the front buck U107 (PWM, 150 MHz ÷ 70 = 2.1429 MHz). R209–R211 and R220\n"
     "right at the pins slow the edges.", [
        Part(PICO, "U201", "Pico 2", "Module:RaspberryPi_Pico_Common_THT", {
            "GPIO0": "KEY2_N", "GPIO1": "LCD_BL", "GPIO2": "LCD_SCK", "GPIO3": "LCD_MOSI", "GPIO4": "CLK_5VF",
            "GPIO5": "LCD_DC", "GPIO6": "I2C_SDA", "GPIO7": "I2C_SCL", "GPIO8": "PTT_N", "GPIO9": "KEY_N",
            "GPIO10": "I2S_BCK", "GPIO11": "I2S_LRCK", "GPIO12": "I2S_DIN", "GPIO13": "I2S_DOUT",
            "GPIO14": "ENV_PWM_H", "GPIO15": "ENV_PWM_L", "GPIO16": "ENC_A", "GPIO17": "ENC_B",
            "GPIO18": "SI_SDA", "GPIO19": "SI_SCL", "GPIO20": "CLK_MON", "GPIO21": "CODEC_SCKI",
            "GPIO22": "PA_EN_N", "GPIO26_ADC0": "MIC_ADC", "GPIO27_ADC1": "FWD", "GPIO28_ADC2": "REF",
            "RUN": "RUN", "3V3_EN": "3V3_EN", "VBUS": None, "VSYS": "VSYS", "3V3": "+3V3", "ADC_VREF": None,
            "AGND": "GND", "GND": "GND"}, fields=src("SC1631", "Raspberry Pi")),
        Part("Switch:SW_Push", "SW201", "RESET", "Button_Switch_THT:SW_PUSH_6mm", {"1": "RUN", "2": "GND"}, fields=TACT),
        TP("TP202", "+3V3"),
        R("R209", "33", "LCD_SCK", "DISP_SCK"), R("R210", "33", "LCD_MOSI", "DISP_MOSI"),
        R("R211", "33", "LCD_DC", "DISP_DC"), R("R220", "1k", "CLK_5VF", "SYNC_5VF"),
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
    ("Pull-ups and safe defaults", "PA driver disabled until the firmware runs. TR comes from U203 (P16): R207 holds it\n"
     "low against the internal 100 kΩ pull-up until the firmware has set the output, so the T/R relay and the\n"
     "external PA stay off at power-up. R201/R202 pull up to +3.3VA, the supply of U301: with USB alone they feed\n"
     "nothing into the unpowered Si5351.", [
        R("R201", "2.2k", "+3.3VA", "SI_SDA"), R("R202", "2.2k", "+3.3VA", "SI_SCL"),
        R("R203", "4.7k", "+3V3", "I2C_SDA"), R("R204", "4.7k", "+3V3", "I2C_SCL"),
        R("R205", "10k", "+3V3", "PA_EN_N"), R("R207", "10k", "TR", "GND"),
    ]),
    ("Port expander (0x20) and housekeeping ADC (0x48)", "ADS1115: PA current, input voltage, PA temperature, envelope.\n"
     "Board ID at U203, open inputs read high (pull-ups inside): P00 at GND is the 25 W board, all open the 5 W board;\n"
     "P01 and P15 stay free for other boards. The firmware transmits only with the table of the board it finds.", [
        Part("osw:TCA9555PWR_ID", "U203", "TCA9555PWR", "Package_SO:TSSOP-24_4.4x7.8mm_P0.65mm", {
            "VCC": "+3V3", "GND": "GND", "SCL": "I2C_SCL", "SDA": "I2C_SDA", "A0": "GND", "A1": "GND", "A2": "GND",
            "~{INT}": None, "P00": "GND", "P01": None, "P02": "BTN1_N", "P03": "BTN2_N",
            "P04": "BAND80", "P05": "BAND40", "P06": "BAND20", "P07": "BAND10", "P10": "PAN80", "P11": "PAN40",
            "P12": "PAN20", "P13": "PAN10", "P14": "TX11_EN", "P15": None, "P16": "TR", "P17": "ENC_SW"},
             fields=src("TCA9555PWR", TI)),
        C("C203", "100n", "+3V3", "GND"),
        Part("Analog_ADC:ADS1115IDGS", "U204", "ADS1115", "Package_SO:TSSOP-10_3x3mm_P0.5mm", {
            "VDD": "+3V3", "GND": "GND", "SCL": "I2C_SCL", "SDA": "I2C_SDA", "ADDR": "GND", "ALERT/RDY": None,
            "AIN0": "I_PA", "AIN1": "VIN_SENSE", "AIN2": "TEMP_PA", "AIN3": "VENV_SENSE"}, fields=src("ADS1115IDGSR", TI)),
        C("C204", "100n", "+3V3", "GND"),
    ]),
    ("Band relays", "BANDxx: low-pass and band-pass relay of a band (also in receive). PANxx: the relay at the output\n"
     "of its class E network and the clock of its stage (U802, sheet PA), only while transmitting. After reset the\n"
     "TCA9555 pins are inputs with 100 kΩ pull-ups: R212–R219 hold the inputs of U205 at 0.3 V (off below 0.6 V),\n"
     "so every relay stays off; R205 keeps the PA off until the firmware has set a band. Relays switch only with\n"
     "V_ENV at 0 and the drive off: G6K contacts must not switch RF power.\n"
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
    ("Si5351A", "CLK0 = 4·f RX LO, CLK2 = f TX carrier (polar phase path); CLK1 is not used.\n"
     "The TCXO drives XA through C304 (100 nF, XB open: Figure 14 of the Si5351 datasheet).", [
        Part("Oscillator:Si5351A-B-GT", "U301", "Si5351A-B-GT", "Package_SO:MSOP-10_3x3mm_P0.5mm", {
            "VDD": "+3.3VA", "VDDO": "+3.3VA", "GND": "GND", "XA": "XA", "XB": None, "SCL": "SI_SCL", "SDA": "SI_SDA",
            "CLK0": "CLK0_RAW", "CLK1": None, "CLK2": "CLK2_RAW"}, fields=src("Si5351A-B-GTR", "Skyworks")),
        C("C301", "100n", "+3.3VA", "GND"), C("C302", "1µ", "+3.3VA", "GND"),
        R("R301", "22", "CLK0_RAW", "CLK_RX"),
        R("R303", "22", "CLK2_RAW", "CLK_TX"), R("R304", "470", "CLK2_RAW", "CLK_MON"),
        TP("TP301", "CLK_RX"), TP("TP303", "CLK_TX"),
    ]),
    ("Reference", "X301: 25 MHz TCXO, 3.2 × 2.5 mm, clipped sine: Würth 830410011101 (IQD IQXT-604) or CTS\n"
     "525L25010ITR; pin 1 stays open on both. R305/C303 filter its supply. R307 (0 Ω) leaves room for a series\n"
     "resistor, should the edge at XA need one.", [
        Part("osw:TCXO_4pin", "X301", "TCXO 25MHz", "Oscillator:Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm",
             {"VC": None, "GND": "GND", "OUT": "TCXO_OUT", "VDD": "TCXO_VDD"},
             fields=src("830410011101", alt=("CTS", "525L25010ITR"))),
        R("R305", "10", "+3.3VA", "TCXO_VDD"), C("C303", "100n", "TCXO_VDD", "GND"),
        Part("power:PWR_FLAG", "#FLG06", "PWR_FLAG", "", {"1": "TCXO_VDD"}),
        R("R307", "0", "TCXO_OUT", "XA_DRV"),
        C("C304", "100n", "XA_DRV", "XA"),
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
    ("I/Q difference amplifiers, gain 100", "I = 0° − 180°, Q = 90° − 270°. AC-coupled into the codec (10 kΩ input). 470 Ω at the inputs, as their\n"
     "noise sets the noise figure of the receiver (sim/qsd: 14–17 dB, 24–27 dB with 4.7 kΩ and 470 kΩ).", [
        *opamp("osw:LT6231", "U403", "LT6231", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("I_P", "I_N", "I_AMP"), ("Q_P", "Q_N", "Q_AMP"), "+5VA", fields=src("LT6231CS8#PBF", "Analog Devices")),
        C("C412", "100n", "+5VA", "GND"),
        R("R403", "470", "QSD_0", "I_N"), R("R404", "470", "QSD_180", "I_P"),
        R("R405", "47k", "I_AMP", "I_N"), C("C413", "150p C0G", "I_AMP", "I_N"), R("R406", "47k", "I_P", "VBIAS"),
        R("R407", "470", "QSD_90", "Q_N"), R("R408", "470", "QSD_270", "Q_P"),
        R("R409", "47k", "Q_AMP", "Q_N"), C("C414", "150p C0G", "Q_AMP", "Q_N"), R("R410", "47k", "Q_P", "VBIAS"),
        C("C415", "10µ", "I_AMP", "RX_I", C1206), C("C416", "10µ", "Q_AMP", "RX_Q", C1206),
        TP("TP401", "I_AMP"), TP("TP402", "Q_AMP"),
    ]),
])

# --------------------------------------------------------------------------- codec
codec = Sheet("Codec", "codec.kicad_sch", "PCM3060: 24-bit ADC (RX I/Q) and DAC (audio)", [
    ("PCM3060", "I²C control (MODE to DGND), 0x46. SCKI 24 MHz from GPIO21 (GPOUT0: USB PLL ÷ 2). The ADC is master and\n"
     "drives BCK (6 MHz) and LRCK (93.75 kS/s), the DAC runs as slave on the same lines: keep BCK, LRCK and DOUT short\n"
     "and lightly loaded. The left DAC output VOUTL+ (4 Vpp full scale around VCOM = 2.5 V) carries the audio to\n"
     "the headphone buffer (sheet Front); the other three DAC outputs stay open.", [
        Part("Audio:PCM3060", "U501", "PCM3060", "Package_SO:TSSOP-28_4.4x9.7mm_P0.65mm", {
            "V_{CC}": "+5VA", "V_{DD}": "+3.3VA", "AGND1": "GND", "AGND2": "GND", "DGND": "GND", "SGND": "GND",
            "V_{COM}": "VCOM", "V_{IN}L": "RX_I", "V_{IN}R": "RX_Q",
            "V_{OUT}L+": "DAC_IP", "V_{OUT}L-": None, "V_{OUT}R+": None, "V_{OUT}R-": None,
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
# capacitors and gate resistors can sit right at the balls (board.py, pa_stages); KiCad's footprint copied without its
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
        Part("Sensor_Temperature:MCP9700Ax-ETT", "U803", "MCP9700A", "Package_TO_SOT_SMD:SOT-23",
             {"V_{DD}": "+3V3", "V_{OUT}": "TEMP_PA", "GND": "GND"}, fields=src("MCP9700AT-E/TT", "Microchip")),
        C("C808", "100n", "+3V3", "GND"),
        Part("Mechanical:Heatsink", "HS801", "SK 04 37.5mm", "osw:Heatsink_Fischer_SK04_37.5mm", {},
             fields=src("SK 04 37,5 SA", "Fischer Elektronik")),
        *[Part("Mechanical:MountingHole_Pad", f"MP80{j}", "WA-SMST 1mm", "osw:Mounting_Wuerth_WA-SMST-3.3mm_H1mm_GND",
               {"1": "GND"}, fields=src("9774010960R")) for j in range(1, 6)],
    ]),
])

# --------------------------------------------------------------------------- RF out
rfout = Sheet("RF out", "rfout.kicad_sch", "T/R relay, coupler, measurement tap, accessory port", [
    ("T/R relay", "RX: antenna → low-pass of the band → 11-12 → 22-21 → band-pass → receiver. TX: PA network of\n"
     "the band → 14-11 → low-pass → antenna, receiver on the measurement tap (24-21) for the self-calibration.", [
        Part("Relay:Omron_G6K-2", "K901", "G6K-2P-Y 5VDC", "osw:Relay_DPDT_Omron_G6K-2P-Y_Pad1.6mm", {
            "A1": "+5V", "A2": "RELAY_N", "11": "LPF_IN", "12": "RX_PATH", "14": "PA_OUT",
            "21": "RX_RF", "22": "RX_PATH", "24": "TAP_ATT"}, fields=src("G6K-2P-Y DC5", "Omron")),
        Part("Diode:1N4148W", "D901", "1N4148W", "Diode_SMD:D_SOD-123", {"A": "RELAY_N", "K": "+5V"},
             fields=src("1N4148W-7-F", DIODES)),
        Part("Transistor_FET:BSS138", "Q901", "BSS138", "Package_TO_SOT_SMD:SOT-23", {"G": "TR", "S": "GND", "D": "RELAY_N"},
             fields=BSS138),
    ]),
    ("Coupler (Bruene) and antenna", "T901 FT37-43: the line is the 1-turn primary, 10-turn secondary. Directivity is\n"
     "calibrated in firmware with a dummy load. R904/R906 with R918/R919 halve the detector voltages: FWD ≈ 2.0 V at\n"
     "25 W, full scale of the ADC at 63–65 W. R901/R902 dissipate 0.12 W at 25 W, 0.21 W into SWR 2: 2512. L901 is\n"
     "the DC return of both detectors (on every band at least ten times the impedance of C906).", [
        Part("Device:Transformer_1P_1S", "T901", "FT37-43 1:10", "osw:T_Toroid_FT37_Coupler_Vertical", {
            "AA": "LPF_OUT", "AB": "ANT", "SA": "CPL_A", "SB": "CPL_B"},
             fields=src("5943000201", "Fair-Rite", ("Amidon", "FT-37-43"))),
        C("C905", "10p C0G 200V", "ANT", "CPL_V", C1206), C("C906", "200p C0G", "CPL_V", "GND"),
        L("L901", "100µ", "CPL_V", "GND", "Inductor_SMD:L_Wuerth_WE-GF-1210",
          fields=src("74476420", alt=(MU, "LQH32CN101K23L"))),
        R("R901", "24", "CPL_A", "CPL_V", R2512), R("R902", "24", "CPL_B", "CPL_V", R2512),
        Part("Diode:1N5711", "D902", "1N5711WS", "Diode_SMD:D_SOD-323", {"A": "CPL_A", "K": "FWD_DET"},
             fields=src("1N5711WS-7-F", DIODES)),
        Part("Diode:1N5711", "D903", "1N5711WS", "Diode_SMD:D_SOD-323", {"A": "CPL_B", "K": "REF_DET"},
             fields=src("1N5711WS-7-F", DIODES)),
        C("C907", "10n", "FWD_DET", "GND"), R("R903", "10k", "FWD_DET", "GND"), R("R904", "10k", "FWD_DET", "FWD"),
        C("C908", "10n", "REF_DET", "GND"), R("R905", "10k", "REF_DET", "GND"), R("R906", "10k", "REF_DET", "REF"),
        C("C909", "10n", "FWD", "GND"), C("C910", "10n", "REF", "GND"),
        R("R918", "10k", "FWD", "GND"), R("R919", "10k", "REF", "GND"),
        Part("Connector:Conn_Coaxial", "J901", "BNC antenna", "osw:BNC_Wurth_60711002241501_Horizontal",
             {"1": "ANT", "2": "GND"}, fields=src("60711002241501")),
        R("R907", "100k", "ANT", "GND"),
    ]),
    ("Measurement tap", "≈ −91 dB from the antenna line: at 25 W the detector sees what it saw from v0.2 at 5 W,\n"
     "15–18 dB below its full scale (sim/qsd). R911 also sets the impedance at RX_RF, so it scales the K901 leak\n"
     "alike. Adjust on the bench. R908 dissipates 0.26 W at 25 W, 0.58 W into SWR 3: 2512.", [
        R("R908", "4.7k", "ANT", "TAP1", R2512), R("R909", "120", "TAP1", "GND"),
        R("R910", "1k", "TAP1", "TAP_ATT"), R("R911", "1.2", "TAP_ATT", "GND", R1206),
    ]),
    ("Accessory port", "J903: 2 × 5 box header on the back, behind the controls, for a ribbon cable to an accessory\n"
     "such as the antenna tuner under the board or an external PA (RF on its own BNC cable). Every signal\n"
     "wire lies between two ground wires: 1 +5 V, 3 SDA, 5 SCL, 7 TR,\n"
     "9 free, the even pins GND. I²C behind U901, which isolates a shorted or stuck cable from the internal bus and\n"
     "frees it with clock pulses. +5 V through F901 (draw ≤ 50 mA: U101 already runs warm). TR is the 3.3 V logic\n"
     "level, high while transmitting, through R917 and C916: the PA keys itself. The firmware raises TR before it\n"
     "drives the PA and drops it after. Not fitted in the first build (DNP): nothing else hangs on these parts.", [
        R("R917", "1k", "TR", "ACC_TR", dnp=not ACC_FITTED), C("C916", "1n C0G", "ACC_TR", "GND", dnp=not ACC_FITTED),
        Part("osw:TCA4307", "U901", "TCA4307", "Package_SO:VSSOP-8_3x3mm_P0.65mm", {
            "VCC": "+3V3", "GND": "GND", "EN": "+3V3", "READY": "ACC_READY", "SDAIN": "I2C_SDA", "SCLIN": "I2C_SCL",
            "SDAOUT": "ACC_SDA_B", "SCLOUT": "ACC_SCL_B"}, dnp=not ACC_FITTED, fields=src("TCA4307DGKR", TI)),
        C("C912", "100n", "+3V3", "GND", dnp=not ACC_FITTED), R("R912", "10k", "+3V3", "ACC_READY", dnp=not ACC_FITTED),
        R("R913", "4.7k", "+3V3", "ACC_SDA_B", dnp=not ACC_FITTED),
        R("R914", "4.7k", "+3V3", "ACC_SCL_B", dnp=not ACC_FITTED),
        R("R915", "100", "ACC_SDA_B", "ACC_SDA", dnp=not ACC_FITTED),
        R("R916", "100", "ACC_SCL_B", "ACC_SCL", dnp=not ACC_FITTED),
        Part("Power_Protection:WE-TVS-82400102", "D904", "82400102", "Package_TO_SOT_SMD:SOT-23-6", {
            "1": "ACC_SDA", "2": "GND", "3": "ACC_SCL", "4": "ACC_SCL", "5": "ACC_5V", "6": "ACC_SDA"},
             dnp=not ACC_FITTED, fields=src("82400102", alt=(ST, "USBLC6-2SC6"))),
        C("C913", "100p C0G", "ACC_SDA", "GND", dnp=not ACC_FITTED),
        C("C914", "100p C0G", "ACC_SCL", "GND", dnp=not ACC_FITTED),
        Part("Device:Polyfuse", "F901", "0.1 A hold", "Fuse:Fuse_1206_3216Metric", {"1": "+5V", "2": "ACC_5V"}, rot_=90,
             dnp=not ACC_FITTED, fields=src("MF-NSMF010-2", "Bourns")),
        C("C915", "100n", "ACC_5V", "GND", dnp=not ACC_FITTED),
        Part("Connector_Generic:Conn_02x05_Odd_Even", "J903", "ACC", "Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical", {
            "1": "ACC_5V", "2": "GND", "3": "ACC_SDA", "4": "GND", "5": "ACC_SCL", "6": "GND", "7": "ACC_TR",
            "8": "GND", "9": None, "10": "GND"}, dnp=not ACC_FITTED,
             fields=src("61201021621", alt=("TE Connectivity", "5103308-1"))),
    ]),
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

# 7th-order Chebyshev low-pass, 0.1 dB, 50 ohm (sim/filters): C1 L2 C3 L4 C3 L2 C1, C0G 200 V, inductors on T68 (they
# lose 0.38-0.47 W at 25 W; a T37 would reach 86-94 °C)
LPF = {   # band: fc [MHz], C1, (L2, core), C3, (L4, core)
    "80": ("4.45", "820p", ("2.6µ T68-2 21t", T68_2), "1.5n", ("2.8µ T68-2 22t", T68_2)),
    "40": ("8.1", "470p", ("1.39µ T68-6 17t", T68_6), "820p", ("1.54µ T68-6 18t", T68_6)),
    "20": ("17", "220p", ("0.67µ T68-6 12t", T68_6), "390p", ("0.74µ T68-6 13t", T68_6)),
    "10": ("33", "110p", ("0.34µ T68-6 9t", T68_6), "200p", ("0.38µ T68-6 9t", T68_6)),
}
LPF_ATT = {"80": "2nd harmonic ≥ 40 dB, 3rd ≥ 70 dB", "40": "2nd harmonic ≥ 48 dB, 3rd ≥ 77 dB",
           "20": "2nd harmonic ≥ 45 dB, 3rd ≥ 76 dB", "10": "2nd harmonic ≥ 48 dB, 3rd ≥ 81 dB"}


def _lpf(i, b):
    fc, c1, (l2, src2), c3, (l4, src4) = LPF[b]
    n = [f"LPF{b}_I", f"LPF{b}_2", f"LPF{b}_3", f"LPF{b}_O"]
    x = b not in FITTED
    return [band_relay(f"K12{i}1", f"BAND{b}_N", "LPF_IN", n[0], "LPF_OUT", n[3], dnp=x),
            C(f"C12{i}1", f"{c1} C0G 200V", n[0], "GND", C1206, dnp=x),
            L(f"L12{i}1", l2, n[0], n[1], T68, fields=src2, dnp=x),
            C(f"C12{i}2", f"{c3} C0G 200V", n[1], "GND", C1206, dnp=x),
            L(f"L12{i}2", l4, n[1], n[2], T68, fields=src4, dnp=x),
            C(f"C12{i}3", f"{c3} C0G 200V", n[2], "GND", C1206, dnp=x),
            L(f"L12{i}3", l2, n[2], n[3], T68, fields=src2, dnp=x),
            C(f"C12{i}4", f"{c1} C0G 200V", n[3], "GND", C1206, dnp=x)]


lowpass = Sheet("Low-pass", "lowpass.kicad_sch", "7th-order low-pass of each band, in transmit and receive", [
    (f"{b} m: fc {LPF[b][0]} MHz", f"Chebyshev 0.1 dB, 50 Ω (sim/filters): {LPF_ATT[b]}. Also in the receive path,\n"
     "where it suppresses the responses of the Tayloe detector at 3f and 5f. Up to 150 V at its capacitors into SWR 3\n"
     "at 25 W: C0G 200 V.", _lpf(i, b)) for i, b in enumerate(BANDS)])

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
    ("Controls", "Encoder and two buttons. No front PCB: the display stands on 17 mm standoffs on the board, the\n"
     "encoder and the buttons reach through the flat front plate above it (shaft extension, plungers with caps).", [
        Part("Device:RotaryEncoder_Switch", "SW1001", "WS-ENTV", "osw:RotaryEncoder_Wurth_WS-ENTV-Switch_Vertical_H20mm",
             {"A": "ENC_A", "B": "ENC_B", "C": "GND", "S1": "ENC_SW", "S2": "GND"}, fields=src("482020514001")),
        R("R1001", "10k", "+3V3", "ENC_A"), R("R1002", "10k", "+3V3", "ENC_B"), R("R1003", "10k", "+3V3", "ENC_SW"),
        C("C1001", "10n", "ENC_A", "GND"), C("C1002", "10n", "ENC_B", "GND"),
        Part("Switch:SW_Push", "SW1002", "BTN1", "Button_Switch_THT:SW_PUSH_6mm", {"1": "BTN1_N", "2": "GND"}, fields=TACT),
        Part("Switch:SW_Push", "SW1003", "BTN2", "Button_Switch_THT:SW_PUSH_6mm", {"1": "BTN2_N", "2": "GND"}, fields=TACT),
    ]),
    ("Microphone and PTT, key", "Electret with bias; gain ≈ 23 into the Pico ADC (oversampled). Ring = PTT.\n"
     "C1012–C1015 at the jacks short RF picked up by the cables to ground. MK1001: internal electret on the break\n"
     "contact of J1002, in use while no microphone is plugged in; C1016 right at it.", [
        Part(JACK_SW, "J1002", "MIC", "osw:Jack_3.5mm_CUI_SJ1-3524N_Horizontal",
             {"T": "MIC_RAW", "R": "PTT_N", "S": "GND", "TN": "MIC_INT"}, fields=src("SJ1-3524N", "Same Sky")),
        R("R1004", "100", "+3.3VA", "MIC_VCC"), C("C1003", "10µ", "MIC_VCC", "GND", C1206), R("R1005", "2.2k", "MIC_VCC", "MIC_RAW"),
        C("C1004", "1µ", "MIC_RAW", "MIC_AC"), R("R1006", "100k", "MIC_AC", "VMID"),
        R("R1007", "10k", "+3.3VA", "VMID"), R("R1008", "10k", "VMID", "GND"), C("C1005", "10µ", "VMID", "GND", C1206),
        R("R1009", "22k", "MIC_AMP", "MIC_FB"), R("R1010", "1k", "MIC_FB", "MIC_FBC"), C("C1006", "10µ", "MIC_FBC", "GND", C1206),
        R("R1011", "1k", "MIC_AMP", "MIC_ADC"), C("C1007", "10n", "MIC_ADC", "GND"),
        R("R1012", "10k", "+3V3", "PTT_N"),
        Part("Connector_Audio:AudioJack3", "J1003", "KEY", "osw:Jack_3.5mm_CUI_SJ1-3523N_Horizontal",
             {"T": "KEY_N", "R": "KEY2_N", "S": "GND"}, fields=src("SJ1-3523N", "Same Sky")),
        R("R1013", "10k", "+3V3", "KEY_N"), R("R1014", "10k", "+3V3", "KEY2_N"),
        C("C1012", "1n C0G", "MIC_RAW", "GND"), C("C1013", "1n C0G", "PTT_N", "GND"),
        C("C1014", "1n C0G", "KEY_N", "GND"), C("C1015", "1n C0G", "KEY2_N", "GND"),
        Part("Device:Microphone_Condenser", "MK1001", "electret", "Sensor_Audio:POM-2244P-C3310-2-R",
             {"2": "MIC_INT", "1": "GND"}, fields=src("POM-2244P-C3310-2-R", "PUI Audio")),
        C("C1016", "1n C0G", "MIC_INT", "GND"),
    ]),
    ("Headphones", "Audio from the codec DAC (VOUTL+, 4 Vpp full scale around 2.5 V). R1015/R1016 halve it to the 2 Vpp\n"
     "the buffer swings on 3.3 V, C1009 takes out the DAC noise above 32 kHz, C1010 moves it from VCOM to VMID.\n"
     "Without a plug the break contact of J1004 passes the audio on to the loudspeaker amplifier (SPK_IN).", [
        *opamp("Amplifier_Operational:TLV9062xD", "U1001", "TLV9062", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("MIC_AC", "MIC_FB", "MIC_AMP"), ("AF_FILT", "AF_OUT", "AF_OUT"), "+3.3VA", fields=TLV9062),
        C("C1008", "100n", "+3.3VA", "GND"),
        R("R1015", "10k", "DAC_IP", "AF1"), C("C1009", "1n C0G", "AF1", "GND"),
        C("C1010", "1µ", "AF1", "AF_FILT"), R("R1016", "10k", "AF_FILT", "VMID"),
        CP("C1011", "47µ 16V", "AF_OUT", "AF_AC", "Capacitor_SMD:CP_Elec_6.3x5.4", we="865060343004"), R("R1017", "33", "AF_AC", "PHONES"),
        Part(JACK_SW, "J1004", "PHONES", "osw:Jack_3.5mm_CUI_SJ1-3524N_Horizontal",
             {"T": "PHONES", "R": "PHONES", "S": "GND", "TN": "SPK_IN"}, fields=src("SJ1-3524N", "Same Sky")),
    ]),
    ("Loudspeaker amplifier", "LM4871, class AB with bridged outputs (no switching edges near the receiver), from +5VF.\n"
     "Gain 2 × R1020/R1019 = 3: ≈ 0.56 W into 8 Ω at full volume (2 Vpp at SPK_IN). R1018 holds the input quiet\n"
     "while headphones are plugged in. J1006: both terminals carry audio, neither may touch ground.", [
        R("R1018", "10k", "SPK_IN", "GND"), C("C1017", "100n", "SPK_IN", "SPK_AC"),
        R("R1019", "22k", "SPK_AC", "SPK_N"), R("R1020", "33k", "SPK_N", "SPK_O1"),
        Part("osw:LM4871", "U1002", "LM4871", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", {
            "SHUTDOWN": "SPK_SD", "BYPASS": "SPK_BYP", "+": "SPK_BYP", "-": "SPK_N", "VO1": "SPK_O1", "VDD": "+5VF",
            "GND": "GND", "VO2": "SPK_O2"}, fields=src("LM4871MX/NOPB", TI)),
        R("R1021", "10k", "SPK_SD", "GND"), C("C1018", "1µ", "SPK_BYP", "GND"),
        C("C1019", "10µ", "+5VF", "GND", C1206), C("C1020", "100n", "+5VF", "GND"),
        Part("Connector:Screw_Terminal_01x02", "J1006", "SPEAKER", "osw:TerminalBlock_Wuerth_691214110002_1x02_P3.50mm_Horizontal",
             {"1": "SPK_O1", "2": "SPK_O2"}, fields=src("691214110002", alt=("Phoenix Contact", "1751248"))),
    ]),
    ("Display connector", "SPI TFT with resistive touch, in the 14-pin order of the common red boards: 4 inch ST7796S\n"
     "(MSP4021, planned) or 3.5 inch ILI9488 (MSP3520). CS is tied low (the only device on these lines). RESET comes\n"
     "from R1022/C1021 at power-on and from GPIO1 of U1003 (group Touch): without CS only a reset brings the\n"
     "controller back in step after a transfer cut short. Q1001 switches the backlight from +3V3F, GP1 low = on,\n"
     "PWM for dimming; R1024 keeps it off during reset. R209–R211 (sheet MCU) at the Pico damp the edges.\n"
     "Pins 10–14: the touch controller (XPT2046) on the SPI of U1003; R1027 pulls T_IRQ up.\n"
     "J1005: elevated socket, 13.59 mm high; the module plugs in and stands on 17 mm standoffs, above the toroids.", [
        Part("Connector_Generic:Conn_01x14", "J1005", "TFT SPI", "osw:Samtec_ESW-114-23-x-S_1x14_P2.54mm_Vertical", {
            "1": "+3V3F", "2": "GND", "3": "GND", "4": "LCD_RST", "5": "DISP_DC", "6": "DISP_MOSI", "7": "DISP_SCK",
            "8": "LCD_LED", "9": None, "10": "T_CLK", "11": "T_CS", "12": "T_DIN", "13": "T_DO", "14": "T_IRQ"},
             fields=src("ESW-114-23-G-S", "Samtec")),
        R("R1027", "10k", "+3V3F", "T_IRQ"),
        R("R1022", "10k", "+3V3F", "LCD_RST"), C("C1021", "1µ", "LCD_RST", "GND"),
        Part("Transistor_FET:AO3401A", "Q1001", "AO3401A", "Package_TO_SOT_SMD:SOT-23",
             {"G": "LCD_BL_G", "S": "+3V3F", "D": "LCD_LED"}, fields=src("AO3401A", "Alpha & Omega")),
        R("R1023", "1k", "LCD_BL", "LCD_BL_G"), R("R1024", "4.7k", "+3V3F", "LCD_BL_G"),
        C("C1022", "10µ", "+3V3F", "GND", C1206), C("C1023", "100n", "+3V3F", "GND"),
    ]),
    ("Touch, resistive", "XPT2046 on the module. U1003 bridges I2C1 (0x28) to an SPI of its own at 455 kHz, so the\n"
     "display SPI and the Pico pins stay as they are. The firmware polls the touch; T_IRQ is not needed. R1028/R1029\n"
     "damp the edges towards the module; R1030 is the pull-up the data sheet asks for on INT. U1003 drives T_CS high\n"
     "from its reset on: R1031 keeps that current small while USB alone supplies the Pico and the module is off.\n"
     "GPIO1 resets the display: open drain, low for 10 ms pulls LCD_RST to 0.3 V against R1022. Until the firmware\n"
     "sets it up it drives high like T_CS, so R1032 limits that current as R1031 does.", [
        Part("Interface_Expansion:SC18IS606PW", "U1003", "SC18IS606PW", "Package_SO:TSSOP-16_4.4x5mm_P0.65mm", {
            "SDA": "I2C_SDA", "SCL": "I2C_SCL", "~{INT}": "RTP_INT", "~{RESET}": "+3V3", "A0": "GND", "A1": "GND",
            "A2": "GND", "~{SS0}/GPIO0": "RTP_CS", "~{SS1}/GPIO1": "LCD_RST_IO", "~{SS2}/GPIO2": None,
            "MOSI": "RTP_MOSI",
            "SPICLK": "RTP_CLK", "MISO": "T_DO", "V_{DD}": "+3V3", "VREFP": "+3V3", "V_{SS}": "GND"},
             fields=src("SC18IS606PWJ", "NXP Semiconductors")),
        C("C1024", "100n", "+3V3", "GND"),
        R("R1030", "10k", "+3V3", "RTP_INT"),
        R("R1028", "100", "RTP_CLK", "T_CLK"), R("R1029", "100", "RTP_MOSI", "T_DIN"),
        R("R1031", "1k", "RTP_CS", "T_CS"),
        R("R1032", "1k", "LCD_RST_IO", "LCD_RST"),
    ]),
    ("Mechanical", "Mounting holes on GND (case ground). H5 and H7 sit under the rear corners of the display, H6 in\n"
                   "front of the encoder; the display stands on H3, H5, H7 and H8, and H8 holds only the display. H4\n"
                   "sits on the right edge between the low-pass bank and the networks (v0.2: the front right corner).\n"
                   "At the front right the spacers MP804 and MP805 of the heat sink (sheet PA) hold the board, with a\n"
                   "male-female M3 hex spacer from below that screws into the heat sink. H9 beside the antenna jack and\n"
                   "H10 at the rear edge, H11 between the low-pass bank and the networks (sim/mech).", [
        Part("Mechanical:MountingHole_Pad", "H1", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H2", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H3", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H4", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H5", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H6", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H7", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H8", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        *[Part("Mechanical:MountingHole_Pad", h, "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"})
          for h in ("H9", "H10", "H11")],
    ]),
])

SHEETS = [power, mcu, synth, receiver, codec, envelope, pa, rfout, front, panet, lowpass, bandpass]
