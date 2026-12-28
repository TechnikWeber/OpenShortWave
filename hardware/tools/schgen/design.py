"""What the boards of OpenShortWave have in common: the footprints, the order codes and the functions that make a part,
and the circuits that both boards share, whole sheets or single groups of a sheet. What only one board has is in
osw_5w/design.py and osw_25w/design.py, each with the list of its sheets, SHEETS.

Part(lib_id, reference, value, footprint, {pin number or pin name: net}). None marks an unconnected pin.
Rails: +VIN (protected input), +5V (linear), +5VP (linear, the gate drivers of the PA, 25 W board), +5VA and +3.3VA
(analog LDOs), +3V3 (Pico regulator), +5VF and +3V3F (front: loudspeaker and display, from the synchronized buck U107
and the LDO U106).

A change of a shared circuit gets a name in CHANGES of boards.py. The function of its sheet draws the circuit as it
was for a board that lacks the change (board.lacks(name)), until the next revision of that board takes it over.
"""
import kisch as k
from boards import HW

k.EXTRA_LIBS["osw"] = HW / "lib" / "osw.kicad_sym"     # before the first Part: it reads its symbol
k.FP_EXTRA["osw"] = HW / "lib" / "osw.pretty"
from build import Part, Sheet       # noqa: E402

R0805, C0805, C1206, C1210, C2220 = ("Resistor_SMD:R_0805_2012Metric", "Capacitor_SMD:C_0805_2012Metric",
                                     "Capacitor_SMD:C_1206_3216Metric", "Capacitor_SMD:C_1210_3225Metric",
                                     "Capacitor_SMD:C_2220_5750Metric")
R0603, R1206, R2512 = ("Resistor_SMD:R_0603_1608Metric", "Resistor_SMD:R_1206_3216Metric",
                       "Resistor_SMD:R_2512_6332Metric")
C0402 = "Capacitor_SMD:C_0402_1005Metric"
# the gate loops of the 25 W PA: copies of KiCad's footprints without their silkscreen outlines (footprints.py)
C0402_NO, R0603_NO = "osw:C_0402_1005Metric_NoOutline", "osw:R_0603_1608Metric_NoOutline"
BASE_FP = {C0402_NO: C0402, R0603_NO: R0603}          # the footprint the order codes below are listed under
FILM_L = "Capacitor_THT:C_Rect_L26.5mm_W7.0mm_P22.50mm_MKS4"          # film capacitor 26 x 7 mm, 16.5 mm high
FILM_S = "Capacitor_THT:C_Rect_L18.0mm_W5.0mm_P15.00mm_FKS3_FKP3"     # film capacitor 18 x 5 mm, 11 mm high
HTSSOP16 = "Package_SO:HTSSOP-16-1EP_4.4x5mm_P0.65mm_EP3.4x5mm_Mask2.46x2.31mm"
SOIC14 = "Package_SO:SOIC-14_3.9x8.7mm_P1.27mm"
TP_FP = "TestPoint:TestPoint_Pad_D1.5mm"
T37, T68 = "osw:L_Toroid_T37_Vertical", "osw:L_Toroid_T68_Vertical"      # standing
FT50 = "osw:L_Toroid_T50_Vertical"            # standing: T50 and FT50 cores
T106 = "osw:L_Toroid_T106_Horizontal"         # lying flat, both ends at the gap of the winding
CP_8X10, CP_6X5 = "Capacitor_SMD:CP_Elec_8x10", "Capacitor_SMD:CP_Elec_6.3x5.4"           # aluminium electrolytics

# Where the parts come from: the fields of the symbols and the columns of the BOM (since 28 December 2026).
# - Manufacturer/MPN, Manufacturer 2/MPN 2: the first and the second source, standard parts that Mouser and DigiKey sell.
#   Würth Elektronik comes first where the part is worth it or the board has its footprint: antenna jack, DC jack, screw
#   terminals, encoder, spacers of the heat sink, the inductors of the envelope filter (25 W board), of the front buck
#   and of the receive band-pass, the film capacitors. For other parts that Würth makes its number is the second source.
# - LCSC Part #: the number at LCSC, which JLCPCB uses too; LCSC MPN: the part behind it, the first source itself or
#   another one of the same value, size and rating. No number: not found there in December 2026.
# - Assembly: who places the part. JLCPCB the small standard parts and the band relays (fab.py writes the files for the
#   order); "by hand" everything else, bought as the original.
# Resistors: thick film, 1 %. C0G capacitors: 5 % (3.3 and 4.7 pF ±0.25 pF, 6.8 pF ±0.5 pF), 50 V where the Value field
# names no voltage, and never X7R in their place: many of JLCPCB's Basic parts of the same value are.
WE, YAGEO, SAM, MU, TDK = "Würth Elektronik", "Yageo", "Samsung Electro-Mechanics", "Murata", "TDK"
KEMET, VISHAY, ROHM, PANASONIC, BOURNS, LITTELFUSE = "KEMET", "Vishay", "ROHM", "Panasonic", "Bourns", "Littelfuse"
TI, ST, DIODES, ONSEMI, OMRON = "Texas Instruments", "STMicroelectronics", "Diodes Incorporated", "onsemi", "Omron"


def src(mpn=None, mfr=WE, alt=None, lcsc=None, jlc=False):
    """The fields of a part. mfr and mpn: its first source; alt = (manufacturer, part number): the second; lcsc: its
    number at LCSC, or (number, the part behind it) where that is another part; jlc: JLCPCB places it. Without an mpn
    the source is open."""
    f = {"Manufacturer": mfr, "MPN": mpn} if mpn else {}
    if alt:
        f.update({"Manufacturer 2": alt[0], "MPN 2": alt[1]})
    if lcsc:
        number, behind = lcsc if isinstance(lcsc, tuple) else (lcsc, f"{mfr} {mpn}")
        f.update({"LCSC Part #": number, "LCSC MPN": behind})
    f["Assembly"] = "JLCPCB" if jlc else "by hand"
    return f


# The resistors and capacitors: (footprint, Value field) -> fields. A new value needs its line here.
RC = {
    # 0805 resistors, 0.125 W, placed by JLCPCB: at LCSC the UNI-ROYAL type, a Basic part; Würth WRIS-RSKS second
    **{(R0805, value): src(mpn, YAGEO, (WE, we) if we else None, (number, f"UNI-ROYAL {uni}"), jlc=True)
       for value, mpn, we, number, uni in (
        ("0", "RC0805JR-070RL", "560112120002", "C17477", "0805W8F0000T5E"),
        ("2.2", "RC0805FR-072R2L", "560112120018", "C17521", "0805W8F220KT5E"),
        ("10", "RC0805FR-0710RL", "560112120008", "C17415", "0805W8F100JT5E"),
        ("22", "RC0805FR-0722RL", None, "C17561", "0805W8F220JT5E"),
        ("33", "RC0805FR-0733RL", None, "C17634", "0805W8F330JT5E"),
        ("51", "RC0805FR-0751RL", None, "C17738", "0805W8F510JT5E"),
        ("100", "RC0805FR-07100RL", "560112120020", "C17408", "0805W8F1000T5E"),
        ("120", "RC0805FR-07120RL", None, "C17437", "0805W8F1200T5E"),
        ("470", "RC0805FR-07470RL", None, "C17710", "0805W8F4700T5E"),
        ("1k", "RC0805FR-071KL", "560112120027", "C17513", "0805W8F1001T5E"),
        ("2.2k", "RC0805FR-072K2L", None, "C17520", "0805W8F2201T5E"),
        ("4.7k", "RC0805FR-074K7L", "560112120030", "C17673", "0805W8F4701T5E"),
        ("10k", "RC0805FR-0710KL", "560112120004", "C17414", "0805W8F1002T5E"),
        ("22k", "RC0805FR-0722KL", "560112120032", "C17560", "0805W8F2202T5E"),
        ("33k", "RC0805FR-0733KL", None, "C17633", "0805W8F3302T5E"),
        ("47k", "RC0805FR-0747KL", "560112120034", "C17713", "0805W8F4702T5E"),
        ("100k", "RC0805FR-07100KL", "560112120013", "C149504", "0805W8F1003T5E"))},
    # the other resistors, one or two of a kind
    (R0805, "2.7"): src("RC0805FR-072R7L", YAGEO, lcsc="C137547"),
    (R0805, "24"): src("RC0805FR-0724RL", YAGEO, lcsc="C185291"),
    (R1206, "1.2"): src("RC1206FR-071R2L", YAGEO, (WE, "560112132010"), "C137363"),
    (R1206, "4.7"): src("RC1206FR-074R7L", YAGEO, lcsc="C137258"),
    (R1206, "47"): src("RC1206FR-0747RL", YAGEO, lcsc="C137268"),
    (R1206, "2.2k"): src("RC1206FR-072K2L", YAGEO, (WE, "560112132019"), "C114933"),
    (R2512, "24"): src("RC2512FK-0724RL", YAGEO, (BOURNS, "CRM2512-FX-24R0ELF"), "C877885"),             # 1 W
    (R2512, "4.7k"): src("RC2512FK-074K7L", YAGEO, lcsc="C163339"),                                     # 1 W
    # current shunts: ±100 and ±50 ppm/K; the second source of the 0.1 Ω has ±600 ppm/K, 2 % over 35 K
    (R1206, "0.1 1%"): src("PT1206FR-7W0R1L", YAGEO, (YAGEO, "RL1206FR-7W0R1L"), "C3033268"),
    (R2512, "20m 1% 1W"): src("PA2512FKE7W0R02E", YAGEO, lcsc="C375689"),                               # 2 W
    # gate resistors of the 25 W PA: 0.07 W each beside drivers that reach 82 °C, so 0603 types of 0.25 to 0.33 W
    (R0603, "2.7"): src("ESR03EZPF2R70", ROHM, (PANASONIC, "ERJ-PA3J2R7V")),
    (R0603, "3.9"): src("ESR03EZPF3R90", ROHM, (PANASONIC, "ERJ-PA3J3R9V")),
    (R0603, "4.7"): src("CRCW06034R70FKEAHP", VISHAY, (PANASONIC, "ERJ-PA3J4R7V"), "C313771"),
    (R0603, "5.6"): src("ESR03EZPF5R60", ROHM, (VISHAY, "CRCW06035R60FKEAHP")),
    # X7R and X5R (22 µF, 1 µF in 0402), placed by JLCPCB; the voltage in the Value field is the least that will do
    (C0402, "1n"): src("CC0402KRX7R9BB102", YAGEO, (MU, "GRM155R71H102KA01D"),
                       ("C1523", "Fenghua 0402B102K500NT"), jlc=True),
    (C0402, "100n 16V"): src("CL05B104KO5NNNC", SAM, (MU, "GRM155R71C104KA88D"), "C1525", jlc=True),
    (C0402, "1µ 10V"): src("CL05A105KA5NQNC", SAM, (MU, "GRM155R61A105KE15D"), "C52923", jlc=True),
    (C0805, "10n"): src("CL21B103KBANNNC", SAM, (WE, "885012207092"), "C1710", jlc=True),
    (C0805, "47n"): src("CL21B473KBCNNNC", SAM, (YAGEO, "CC0805KRX7R9BB473"), "C53134", jlc=True),
    (C0805, "100n"): src("CC0805KRX7R9BB104", YAGEO, (WE, "885012207098"), "C49678", jlc=True),
    (C0805, "220n"): src("CL21B224KBFNNNE", SAM, (KEMET, "C0805C224K5RACTU"), "C5378", jlc=True),
    (C0805, "330n"): src("CL21B334KBFNNNE", SAM, (WE, "885012207101"), ("C1740", "Fenghua 0805B334K500NT"), jlc=True),
    **{(C0805, value): src("CL21B105KBFNNNE", SAM, (WE, "885012207078"), "C28323", jlc=True)
       for value in ("1µ", "1µ 25V")},
    **{(C1206, value): src("GRM31CR71E106KA12L", MU, (SAM, "CL31B106KAHNNNE"), ("C14860", f"{SAM} CL31B106KAHNNNE"),
                           jlc=True) for value in ("10µ", "10µ 25V")},
    (C1206, "22µ"): src("CL31A226KAHNNNE", SAM, (MU, "GRM31CR61E226KE15L"), "C12891", jlc=True),
    (C1210, "10µ 25V"): src("CL32B106KBJNNNE", SAM, (MU, "GRM32ER71H106KA12L"), "C138687", jlc=True),   # 50 V
    # C0G that JLCPCB places
    (C0805, "33p C0G"): src("CC0805JRNPO9BN330", YAGEO, lcsc="C107115", jlc=True),
    (C0805, "100p C0G"): src("CL21C101JBANNNC", SAM, (YAGEO, "CC0805JRNPO9BN101"), "C1790", jlc=True),
    (C0805, "1n C0G"): src("CC0805JRNPO9BN102", YAGEO, (WE, "885012007063"), "C62774", jlc=True),
    (C0805, "2.2n C0G"): src("CL21C222JBFNNNE", SAM, (KEMET, "C0805C222J5GACTU"), "C28260", jlc=True),
    (C0805, "33n C0G"): src("C2012C0G1H333J125AA", TDK, (TDK, "CGA4J2C0G1H333J125AA"),
                            ("C342800", "TDK CGA4J2C0G1H333JT0Y0N"), jlc=True),
    # C0G soldered by hand: one or two of a kind
    **{(C0805, f"{value} C0G"): src(f"CC0805JRNPO9BN{code}", YAGEO, (WE, we) if we else None, number)
       for value, code, we, number in (
        ("56p", "560", None, "C113831"), ("150p", "151", "885012007058", "C107111"), ("200p", "201", None, "C520004"),
        ("220p", "221", "885012007059", "C107112"), ("330p", "331", None, "C107116"), ("560p", "561", None, "C107119"))},
    (C0805, "10n C0G 50V"): src("C2012C0G1H103J060AA", TDK, (YAGEO, "CC0805JKNPO9BN103"),
                                ("C97905", "Murata GRM2195C1H103JA01D")),
    (C1206, "10n C0G 50V"): src("CC1206JKNPO9BN103", YAGEO, (KEMET, "C1206C103J5GACTU"), "C326648"),
    (C1206, "22n C0G 50V"): src("CC1206JRNPO9BN223", YAGEO, (MU, "GRM3195C1H223JA01D"), "C7500389"),
    (C1206, "47n C0G 50V"): src("GRM31M5C1H473JA01L", MU, (TDK, "C3216C0G1H473J115AA"), "C21812"),
    (C1206, "68n C0G 50V"): src("GRM31C5C1H683JA01L", MU, (TDK, "C3216C0G1H683J160AA"), "C77084"),
    (C2220, "330n C0G 50V"): src("C2220C334J5GACTU", KEMET),
    # C0G in the RF path, 1206: the same parts for the 100 V of the 5 W board and the 200 V of the 25 W board. Yageo's
    # 1 kV series, where it ends 500 or 630 V
    **{(C1206, f"{value} C0G {volts}V"): src(f"CC1206JKNPOCBN{code}", YAGEO, (WE, we) if we else None, number)
       for volts in (100, 200) for value, code, we, number in (
        ("10p", "100", None, "C107172"), ("68p", "680", None, "C107178"), ("120p", "121", None, "C113873"),
        ("150p", "151", None, "C326703"), ("180p", "181", None, "C541494"), ("220p", "221", "885342008002", "C107175"),
        ("270p", "271", None, "C113874"), ("330p", "331", None, "C541495"), ("390p", "391", None, "C326659"),
        ("470p", "471", None, "C107177"), ("560p", "561", None, "C541496"), ("680p", "681", None, "C541497"),
        ("820p", "821", None, "C527262"), ("1n", "102", None, "C113872"))},
    **{(C1206, f"1.5n C0G {volts}V"): src("CC1206JRNPOBBN152", YAGEO, lcsc="C326591") for volts in (100, 200)},
    (C1206, "3.3p C0G 200V"): src("CC1206CRNPOBBN3R3", YAGEO, lcsc="C577067"),
    (C1206, "4.7p C0G 200V"): src("C1206C479C2GACTU", KEMET),
    (C1206, "6.8p C0G 200V"): src("CC1206DRNPOBBN6R8", YAGEO, (KEMET, "C1206C689C2GACTU"), "C577074"),
    (C1206, "1.2n C0G 100V"): src("C3216C0G2J122J085AA", TDK, (KEMET, "C1206C122JBGACTU"),
                                  ("C2929774", "PSA FM31N122J631EEG")),
    (C1206, "1.8n C0G 200V"): src("C3216C0G2J182J115AA", TDK, (KEMET, "C1206C182J2GACTU")),
    (C1206, "2.2n C0G 200V"): src("CC1206JKNPOBBN222", YAGEO, (KEMET, "C1206C222J2GACTU"), "C527261"),
    (C1206, "2.7n C0G 200V"): src("C3216C0G2J272J160AA", TDK, (KEMET, "C1206C272JBGACTU"),
                                  ("C961516", "C1206N272J251T, 250 V")),
    (C1206, "4.7n C0G 200V"): src("C3216C0G2J472J085AA", TDK, lcsc="C342746"),
    (C1206, "10n C0G 200V"): src("C1206C103J2GACAUTO", KEMET, ("PSA", "FM31N103J201EEG"), "C2171104"),
    (C1206, "15n C0G 200V"): src("C1206C153JCGACAUTO", KEMET, (KEMET, "C1206C153J2GACAUTO")),
    # film: Würth WCAP-FTBP (polypropylene) and WCAP-FTBE (polyester); aluminium electrolytics
    (FILM_L, "1.5µ 250V PP"): src("890273326007CS"),
    (FILM_S, "330n 250V PET"): src("890273425001CS"),
    (CP_8X10, "220µ 25V"): src("EEE-FK1E221P", PANASONIC, (WE, "865060453007"),
                               ("C178562", "Panasonic EEEFK1V221P, 35 V")),
    (CP_6X5, "47µ 16V"): src("EEE-FK1C470P", PANASONIC, (WE, "865060343004"), "C336261"),
}


def rc(fp, val):
    """The fields of a resistor or capacitor from the table RC."""
    key = (BASE_FP.get(fp, fp), val)
    if key not in RC:
        raise KeyError(f"no source for {val} in {fp}: add it to RC in design.py")
    return RC[key]


def R(ref, val, a, b, fp=R0805, dnp=False):
    return Part("Device:R", ref, val, fp, {"1": a, "2": b}, rot_=90, dnp=dnp, fields=rc(fp, val))


def C(ref, val, a, b, fp=C0805, dnp=False):
    return Part("Device:C", ref, val, fp, {"1": a, "2": b}, rot_=90, dnp=dnp, fields=rc(fp, val))


def CP(ref, val, plus, minus, fp=CP_8X10):
    return Part("Device:C_Polarized", ref, val, fp, {"1": plus, "2": minus}, fields=rc(fp, val))


def L(ref, val, a, b, fp="Inductor_SMD:L_1008_2520Metric", fields=None, dnp=False):
    return Part("Device:L", ref, val, fp, {"1": a, "2": b}, rot_=90, dnp=dnp, fields=fields)


def FB(ref, a, b, dnp=False):
    return Part("Device:FerriteBead_Small", ref, "600R@100MHz", "Inductor_SMD:L_0805_2012Metric", {"1": a, "2": b},
                rot_=90, dnp=dnp, fields=src("BLM21PG601SN1D", MU, (WE, "742792040"), "C41556732"))


T37_6 = src("T37-6", "Micrometals", ("Amidon", "T-37-6"))      # iron powder, mix 6
T50_2 = src("T50-2", "Micrometals", ("Amidon", "T-50-2"))      # mix 2
T68_2 = src("T68-2", "Micrometals", ("Amidon", "T-68-2"))
T68_6 = src("T68-6", "Micrometals", ("Amidon", "T-68-6"))
T106_2 = src("T106-2", "Micrometals", ("Amidon", "T-106-2"))
T106_6 = src("T106-6", "Micrometals", ("Amidon", "T-106-6"))
T106_17 = src("T106-17", "Micrometals")                         # mix 17, A_L 5.1 nH
BANDS = ("80", "40", "20", "10")                                # order of the band relays; 10 = 11 and 10 m
FITTED = BANDS                     # low-pass and band-pass filters of every band fitted, on both boards


def band_relay(ref, coil, com1, no1, com2, no2, dnp=False):
    """Band relay: contact 11-14 connects com1 to the band side no1, 21-24 connects com2 to no2."""
    return Part("Relay:Omron_G6K-2", ref, "G6K-2F-Y 5VDC", "Relay_SMD:Relay_DPDT_Omron_G6K-2F-Y", {
        "A1": "+5V", "A2": coil, "11": com1, "12": None, "14": no1, "21": com2, "22": None, "24": no2}, dnp=dnp,
        fields=src("G6K-2F-Y DC5", OMRON, lcsc=("C47190", "Omron G6K-2F-Y-TR DC5"), jlc=True))


TACT = src("B3F-1000", OMRON, (WE, "430186043716"), ("C97440", "Alps Alpine SKHHAJA010"))    # 6 x 6 mm, 4.3 mm high
# the low screw terminal, 3.50 mm, 8.5 mm high: Degson's has pins of 0.8 mm in the same place (holes 1.3 mm)
SCREW_TERMINAL = src("691214110002", WE, ("Phoenix Contact", "1751248"), ("C2760668", "DEGSON DG350-3.5-02P-14-00A(H)"))
# any SS34 in SMA fits; Vishay calls it SSA34
SS34 = src("SSA34-E3/61T", VISHAY, (DIODES, "B340A-13-F"), ("C8678", "MDD SS34"), jlc=True)
L78M05 = src("L78M05CDT-TR", ST, lcsc="C55509")
AP2112 = src("AP2112K-3.3TRG1", DIODES, lcsc="C51118")
TLV9062 = src("TLV9062IDR", TI, lcsc="C398355")
CBT3253 = src("SN74CBT3253CDR", TI)     # TI discontinued the SN74CBT3253DR; the C version has the same pins
BSS138 = src("BSS138", ONSEMI, lcsc=("C7420339", "hongjiacheng BSS138"), jlc=True)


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
    f = src("SN74LVC74ADR", TI, lcsc="C7864")
    return [Part(lib, ref, val, fp, {"C": clk, "D": q1n, "Q": q0, "~{Q}": None, "~{R}": vcc, "~{S}": vcc}, unit=1,
                 fields=f),
            Part(lib, ref, val, fp, {"C": clk, "D": q0, "Q": q1, "~{Q}": q1n, "~{R}": vcc, "~{S}": vcc}, unit=2,
                 fields=f),
            Part(lib, ref, val, fp, {"VCC": vcc, "GND": "GND"}, unit=3, fields=f)]


# --------------------------------------------------------------------------- power
def _power_input(note, protection):
    return ("Input 9–16 V", note, [
        Part("Connector:Barrel_Jack_Switch", "J101", "DC 5.5/2.1", "osw:BarrelJack_Wuerth_6941xx301002",
             {"1": "VIN_RAW", "2": "GND", "3": None}, fields=src("694106301002")),
        Part("Connector:Screw_Terminal_01x02", "J102", "VIN",
             "osw:TerminalBlock_Wuerth_691214110002_1x02_P3.50mm_Horizontal", {"2": "VIN_RAW", "1": "GND"},
             fields=SCREW_TERMINAL),
        *protection,
        Part("Device:D_Zener", "D102", "SMBJ16A", "Diode_SMD:D_SMB", {"K": "+VIN", "A": "GND"}, rot_=90,
             fields=src("SMBJ16A", LITTELFUSE, (WE, "824520161"), ("C19077571", "SMBJ16A, 600 W, another maker"),
                        jlc=True)),
        CP("C101", "220µ 25V", "+VIN", "GND"),
        C("C102", "10µ 25V", "+VIN", "GND", C1206),
        C("C103", "100n", "+VIN", "GND"),
        Part("power:PWR_FLAG", "#FLG01", "PWR_FLAG", "", {"1": "+VIN"}),
        Part("power:PWR_FLAG", "#FLG02", "PWR_FLAG", "", {"1": "GND"}),
        R("R101", "100k", "+VIN", "VIN_SENSE"), R("R102", "10k", "VIN_SENSE", "GND"),
        C("C104", "100n", "VIN_SENSE", "GND"),
        TP("TP101", "+VIN"), TP("TP102", "GND"),
    ])


def _five_volts(u101):
    note = (
        "Linear: the rail of the Pico, the relays and the logic carries no switching harmonics.\n"
        f"U101 dissipates {u101} ≥ 6 cm² of ground copper at its tab, with vias.")
    return ("5 V digital: linear regulator", note, [
        Part("Regulator_Linear:L7805", "U101", "L78M05CDT", "Package_TO_SOT_SMD:TO-252-3_TabPin2",
             {"IN": "+VIN", "GND": "GND", "OUT": "+5V"}, fields=L78M05),
        C("C105", "330n", "+VIN", "GND"), C("C106", "10µ", "+5V", "GND", C1206), C("C107", "100n", "+5V", "GND"),
        TP("TP103", "+5V"),
    ])


ANALOG_RAILS = (
    "Analog rails",
    "+5VA from +VIN (LDO, ≈ 40 mA: codec, mixers, op-amps); +3.3VA from +5V (LDO: Si5351,\n"
    "dividers, codec digital). VSYS feeds the Pico 2, whose own converter makes +3V3.", [
        Part("Regulator_Linear:L78L05_SOT89", "U103", "L78L05", "Package_TO_SOT_SMD:SOT-89-3",
             {"IN": "+VIN", "GND": "GND", "OUT": "+5VA"}, fields=src("L78L05ACUTR", ST, lcsc="C43116")),
        C("C112", "330n", "+VIN", "GND"), C("C113", "10µ", "+5VA", "GND", C1206), C("C114", "100n", "+5VA", "GND"),
        FB("FB102", "+5V", "5V_LDO_IN"), C("C115", "1µ", "5V_LDO_IN", "GND"),
        Part("power:PWR_FLAG", "#FLG05", "PWR_FLAG", "", {"1": "5V_LDO_IN"}),
        Part("Regulator_Linear:AP2112K-3.3", "U104", "AP2112K-3.3", "Package_TO_SOT_SMD:SOT-23-5",
             {"VIN": "5V_LDO_IN", "EN": "5V_LDO_IN", "GND": "GND", "VOUT": "+3.3VA"}, fields=AP2112),
        C("C116", "10µ", "+3.3VA", "GND", C1206), C("C117", "100n", "+3.3VA", "GND"),
        Part("Diode:SS34", "D103", "SS34", "Diode_SMD:D_SMA", {"A": "+5V", "K": "VSYS"}, fields=SS34),
        Part("power:PWR_FLAG", "#FLG04", "PWR_FLAG", "", {"1": "VSYS"}),
        TP("TP104", "+5VA"), TP("TP105", "+3.3VA"),
    ])
FRONT_SUPPLY = (
    "Front supply: synchronized buck",
    "+5VF feeds the loudspeaker amplifier and, through U106, the display (+3V3F).\n"
    "U107 (LM63610, VSEL = VCC: fixed 5 V) runs from +VIN behind FB103 and C124/C125, which keep its input\n"
    "current off +VIN. The Pico clocks it on SYNC/MODE (SYNC_5VF, GP4: 150 MHz ÷ 70 = 2.1429 MHz); with a clock\n"
    "there it runs in forced PWM at that frequency, so its harmonics (n × 2.1429 MHz) fall between the bands: 3.5–3.8\n"
    "between 2.14 and 4.29, 7.0–7.2 between 6.43 and 8.57, 14.0–14.35 between 12.86 and 15.00, 28.0–29.7 between\n"
    "27.86 and 30.00 MHz. Without the clock (boot) it runs in auto mode: its own 2.1 MHz, fewer pulses at light\n"
    "load. RT on AGND, EN on +VIN. Fallback, not fitted: the linear U105 with C118 instead of U107 and L102; never "
    "both.", [
        FB("FB103", "+VIN", "5VF_IN"),
        C("C124", "10µ 25V", "5VF_IN", "GND", C1206), C("C125", "100n", "5VF_IN", "GND"),
        Part("power:PWR_FLAG", "#FLG07", "PWR_FLAG", "", {"1": "5VF_IN"}),
        Part("osw:LM63610", "U107", "LM63610", HTSSOP16, {
            "VIN": "5VF_IN", "EN": "5VF_IN", "SW": "SW_5VF", "CBOOT": "BST_5VF", "VCC": "VCC_5VF",
            "VSEL": "VCC_5VF", "RT": "GND", "SYNC/MODE": "SYNC_5VF", "~{RESET}": None, "FB": "+5VF",
            "AGND": "GND", "PGND": "GND"}, fields=src("LM63610DQPWPRQ1", TI, lcsc="C2868124")),
        C("C126", "220n", "BST_5VF", "SW_5VF"), C("C127", "1µ", "VCC_5VF", "GND"),
        L("L102", "4.7µ", "SW_5VF", "+5VF", "Inductor_SMD:L_Wuerth_MAPI-4030", fields=src("74438357047")),
        C("C128", "22µ", "+5VF", "GND", C1206), C("C129", "22µ", "+5VF", "GND", C1206),
        C("C119", "10µ", "+5VF", "GND", C1206), C("C120", "100n", "+5VF", "GND"),
        Part("Regulator_Linear:L7805", "U105", "L78M05CDT", "Package_TO_SOT_SMD:TO-252-3_TabPin2",
             {"IN": "+VIN", "GND": "GND", "OUT": "+5VF"}, dnp=True, fields=L78M05),
        C("C118", "330n", "+VIN", "GND", dnp=True),
        Part("Regulator_Linear:AP7361C-33E", "U106", "AP7361C-33E", "Package_TO_SOT_SMD:SOT-223-3_TabPin2",
             {"VI": "+5VF", "GND": "GND", "VO": "+3V3F"}, fields=src("AP7361C-33E-13", DIODES, lcsc="C500795")),
        C("C121", "1µ", "+5VF", "GND"), C("C122", "10µ", "+3V3F", "GND", C1206), C("C123", "100n", "+3V3F", "GND"),
        TP("TP106", "+5VF"), TP("TP107", "+3V3F"),
    ])


def power(note, protection, u101):
    """The sheet Power. note: the note of the input; protection: the parts between the input jacks and +VIN; u101: what
    the 5 V regulator loses, for its note."""
    return Sheet("Power", "power.kicad_sch", "Power: input protection, 5 V linear, analog rails, front buck", [
        _power_input(note, protection), _five_volts(u101), ANALOG_RAILS, FRONT_SUPPLY])


# --------------------------------------------------------------------------- MCU
PICO = "osw:RaspberryPi_Pico_2"


PICO_2 = (
    "Pico 2",
    "GP2/GP3: SPI0 to the display (SCK, MOSI), GP5 its D/C, GP1 the backlight (PWM). GP6/GP7: I²C1 for\n"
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
        Part("Switch:SW_Push", "SW201", "RESET", "Button_Switch_THT:SW_PUSH_6mm", {"1": "RUN", "2": "GND"},
             fields=TACT),
        TP("TP202", "+3V3"),
        R("R209", "33", "LCD_SCK", "DISP_SCK"), R("R210", "33", "LCD_MOSI", "DISP_MOSI"),
        R("R211", "33", "LCD_DC", "DISP_DC"), R("R220", "1k", "CLK_5VF", "SYNC_5VF"),
    ])


PICO_SUPPLY = (
    "Pico 2 supply option",
    "The Pico 2's own buck-boost converter can disturb the receiver. Default: it runs in\n"
    "fixed-frequency PWM mode (GPIO23 high, firmware). Option: fit U202 and its capacitors, close JP201 and JP202;\n"
    "the converter is then off and U202 feeds the Pico with 3.3 V.", [
        Part("Jumper:SolderJumper_2_Open", "JP201", "SMPS off", "Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm",
             {"1": "3V3_EN", "2": "GND"}),
        Part("Regulator_Linear:AP2112K-3.3", "U202", "AP2112K-3.3", "Package_TO_SOT_SMD:SOT-23-5",
             {"VIN": "+5V", "EN": "+5V", "GND": "GND", "VOUT": "3V3_EXT"}, dnp=True, fields=AP2112),
        C("C201", "1µ", "+5V", "GND", dnp=True), C("C202", "10µ", "3V3_EXT", "GND", C1206, dnp=True),
        Part("Jumper:SolderJumper_2_Open", "JP202", "3V3 ext", "Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm",
             {"1": "3V3_EXT", "2": "+3V3"}),
    ])
PULL_UPS = (
    "Pull-ups and safe defaults",
    "PA driver disabled until the firmware runs. TR comes from U203 (P16): R207 holds it\n"
    "low against the internal 100 kΩ pull-up until the firmware has set the output, so the T/R relay and the\n"
    "external PA stay off at power-up. R201/R202 pull up to +3.3VA, the supply of U301: with USB alone they feed\n"
    "nothing into the unpowered Si5351.", [
        R("R201", "2.2k", "+3.3VA", "SI_SDA"), R("R202", "2.2k", "+3.3VA", "SI_SCL"),
        R("R203", "4.7k", "+3V3", "I2C_SDA"), R("R204", "4.7k", "+3V3", "I2C_SCL"),
        R("R205", "10k", "+3V3", "PA_EN_N"), R("R207", "10k", "TR", "GND"),
    ])


def _housekeeping(p00, p01, p15):
    """p00, p01, p15: the nets of the three pins that tell the firmware which board it is on."""
    return (
        "Port expander (0x20) and housekeeping ADC (0x48)",
        "ADS1115: PA current, input voltage, PA temperature, envelope.\n"
        "Board ID at U203, open inputs read high (pull-ups inside): P00 at GND is the 25 W board, all open the 5 W "
        "board;\n"
        "P01 and P15 stay free for other boards. The firmware transmits only with the table of the board it finds.", [
        Part("osw:TCA9555PWR_ID", "U203", "TCA9555PWR", "Package_SO:TSSOP-24_4.4x7.8mm_P0.65mm", {
            "VCC": "+3V3", "GND": "GND", "SCL": "I2C_SCL", "SDA": "I2C_SDA", "A0": "GND", "A1": "GND", "A2": "GND",
            "~{INT}": None, "P00": p00, "P01": p01, "P02": "BTN1_N", "P03": "BTN2_N",
            "P04": "BAND80", "P05": "BAND40", "P06": "BAND20", "P07": "BAND10", "P10": "PAN80", "P11": "PAN40",
            "P12": "PAN20", "P13": "PAN10", "P14": "TX11_EN", "P15": p15, "P16": "TR", "P17": "ENC_SW"},
             fields=src("TCA9555PWR", TI, lcsc="C465732")),
        C("C203", "100n", "+3V3", "GND"),
        Part("Analog_ADC:ADS1115IDGS", "U204", "ADS1115", "Package_SO:TSSOP-10_3x3mm_P0.5mm", {
            "VDD": "+3V3", "GND": "GND", "SCL": "I2C_SCL", "SDA": "I2C_SDA", "ADDR": "GND", "ALERT/RDY": None,
            "AIN0": "I_PA", "AIN1": "VIN_SENSE", "AIN2": "TEMP_PA", "AIN3": "VENV_SENSE"},
             fields=src("ADS1115IDGSR", TI, lcsc="C37593")),
        C("C204", "100n", "+3V3", "GND"),
    ])


def _band_relays(note):
    note += (
        "\nU205 is a DMOS driver: ≈ 0.2 V drop, so the coils get ≈ 4.6 V or more (the G6K needs 4.0 V to operate);\n"
        "a Darlington ULN2803A would lose 0.8–1 V.")
    return ("Band relays", note, [
        Part("osw:TBD62083A", "U205", "TBD62083A", "Package_SO:SOIC-18W_7.5x11.6mm_P1.27mm", {
            "I1": "BAND80", "I2": "BAND40", "I3": "BAND20", "I4": "BAND10",
            "I5": "PAN80", "I6": "PAN40", "I7": "PAN20", "I8": "PAN10",
            "O1": "BAND80_N", "O2": "BAND40_N", "O3": "BAND20_N", "O4": "BAND10_N",
            "O5": "PAN80_N", "O6": "PAN40_N", "O7": "PAN20_N", "O8": "PAN10_N", "GND": "GND", "COM": "+5V"},
             fields=src("TBD62083AFWG,EL", "Toshiba", lcsc="C165895")),
        C("C205", "10µ", "+5V", "GND", C1206),
        *[R(f"R{212 + i}", "10k", net, "GND") for i, net in enumerate(
            ("BAND80", "BAND40", "BAND20", "BAND10", "PAN80", "PAN40", "PAN20", "PAN10"))],
    ])


TX11_LOCK = (
    "11 m transmit lock",
    "JP203 bridged (as delivered): TX11_EN reads low and the firmware does not transmit on\n"
    "11 m. Cut it only where transmitting on 11 m is allowed, or for tests into a dummy load; the firmware also\n"
    "needs its setting. Solder the jumper closed to lock again.", [
        R("R208", "10k", "+3V3", "TX11_EN"),
        Part("Jumper:SolderJumper_2_Bridged", "JP203", "11m TX lock",
             "Jumper:SolderJumper-2_P1.3mm_Bridged_RoundedPad1.0x1.5mm", {"1": "TX11_EN", "2": "GND"}),
    ])


def mcu(relays, p00=None, p01=None, p15=None):
    """The sheet MCU. relays: the note on the band relays; p00, p01, p15: the board ID at U203 (None: open)."""
    return Sheet("MCU", "mcu.kicad_sch", "Raspberry Pi Pico 2, port expander, housekeeping ADC", [
        PICO_2, PICO_SUPPLY, PULL_UPS, _housekeeping(p00, p01, p15), _band_relays(relays), TX11_LOCK])


# --------------------------------------------------------------------------- synthesizer
SYNTH = Sheet("Synthesizer", "synth.kicad_sch", "Si5351A with 25 MHz TCXO", [
    ("Si5351A", "CLK0 = 4·f RX LO, CLK2 = f TX carrier (polar phase path); CLK1 is not used.\n"
     "The TCXO drives XA through C304 (100 nF, XB open: Figure 14 of the Si5351 datasheet).", [
        Part("Oscillator:Si5351A-B-GT", "U301", "Si5351A-B-GT", "Package_SO:MSOP-10_3x3mm_P0.5mm", {
            "VDD": "+3.3VA", "VDDO": "+3.3VA", "GND": "GND", "XA": "XA", "XB": None, "SCL": "SI_SCL", "SDA": "SI_SDA",
            "CLK0": "CLK0_RAW", "CLK1": None, "CLK2": "CLK2_RAW"},
             fields=src("Si5351A-B-GTR", "Skyworks", lcsc="C504891")),
        C("C301", "100n", "+3.3VA", "GND"), C("C302", "1µ", "+3.3VA", "GND"),
        R("R301", "22", "CLK0_RAW", "CLK_RX"),
        R("R303", "22", "CLK2_RAW", "CLK_TX"), R("R304", "470", "CLK2_RAW", "CLK_MON"),
        TP("TP301", "CLK_RX"), TP("TP303", "CLK_TX"),
    ]),
    ("Reference", "X301: 25 MHz TCXO, 3.2 × 2.5 mm, clipped sine: CTS 525L25010ITR or Würth 830410011101\n"
     "(IQD IQXT-604); pin 1 stays open on both. R305/C303 filter its supply. R307 (0 Ω) leaves room for a series\n"
     "resistor, should the edge at XA need one.", [
        Part("osw:TCXO_4pin", "X301", "TCXO 25MHz", "Oscillator:Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm",
             {"VC": None, "GND": "GND", "OUT": "TCXO_OUT", "VDD": "TCXO_VDD"},
             fields=src("525L25010ITR", "CTS", (WE, "830410011101"))),
        R("R305", "10", "+3.3VA", "TCXO_VDD"), C("C303", "100n", "TCXO_VDD", "GND"),
        Part("power:PWR_FLAG", "#FLG06", "PWR_FLAG", "", {"1": "TCXO_VDD"}),
        R("R307", "0", "TCXO_OUT", "XA_DRV"),
        C("C304", "100n", "XA_DRV", "XA"),
    ]),
])

# --------------------------------------------------------------------------- receiver
RX_PROTECTION = (
    "Protection",
    "The band-pass of the band (sheet Band-pass) delivers BPF_OUT. BAV99 clamps what leaks\n"
    "through in TX.", [
        Part("Diode:BAV99", "D401", "BAV99", "Package_TO_SOT_SMD:SOT-23", {"1": "GND", "2": "GND", "3": "BPF_OUT"},
             fields=src("BAV99,215", "Nexperia", lcsc="C2500", jlc=True)),
        C("C403", "100n", "BPF_OUT", "QSD_IN"), R("R411", "10k", "QSD_IN", "VBIAS"),
    ])
RX_DIVIDER = (
    "Divider by 4: LO 0°/90°",
    "Johnson counter: S1S0 runs 00, 01, 11, 10, so B1 = 0°, B2 = 90°, B4 = 180°, B3 = 270°.", [
        *jk_divider("U401", "CLK_RX", "LO_RX0", "LO_RX1", "LO_RX1N"),
        C("C404", "100n", "+3.3VA", "GND"),
    ])
QSD = (
    "Tayloe QSD",
    "Sampling capacitors C0G 33 nF (baseband ≈ ±24 kHz). Second switch unused.", [
        Part("Analog_Switch:SN74CBT3253", "U402", "SN74CBT3253C", "Package_SO:SOIC-16_3.9x9.9mm_P1.27mm", {
            "VCC": "+5VA", "GND": "GND", "1~{OE}": "GND", "2~{OE}": "+5VA", "S0": "LO_RX0", "S1": "LO_RX1",
            "1A": "QSD_IN", "1B1": "QSD_0", "1B2": "QSD_90", "1B3": "QSD_270", "1B4": "QSD_180",
            "2A": None, "2B1": None, "2B2": None, "2B3": None, "2B4": None}, fields=CBT3253),
        C("C405", "100n", "+5VA", "GND"),
        C("C406", "33n C0G", "QSD_0", "VBIAS"), C("C407", "33n C0G", "QSD_90", "VBIAS"),
        C("C408", "33n C0G", "QSD_180", "VBIAS"), C("C409", "33n C0G", "QSD_270", "VBIAS"),
        R("R401", "10k", "+5VA", "VBIAS"), R("R402", "10k", "VBIAS", "GND"),
        C("C410", "10µ", "VBIAS", "GND", C1206), C("C411", "100n", "VBIAS", "GND"),
    ])


IQ_AMPLIFIERS = (
    "I/Q difference amplifiers, gain 100",
    "I = 0° − 180°, Q = 90° − 270°. AC-coupled into the codec (10 kΩ input). 470 Ω at the inputs, as their\n"
    "noise sets the noise figure of the receiver (sim/qsd: 14–17 dB, 24–27 dB with 4.7 kΩ and 470 kΩ).", [
        *opamp("osw:LT6231", "U403", "LT6231", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("I_P", "I_N", "I_AMP"), ("Q_P", "Q_N", "Q_AMP"), "+5VA",
               fields=src("LT6231CS8#PBF", "Analog Devices", lcsc="C580237")),
        C("C412", "100n", "+5VA", "GND"),
        R("R403", "470", "QSD_0", "I_N"), R("R404", "470", "QSD_180", "I_P"),
        R("R405", "47k", "I_AMP", "I_N"), C("C413", "150p C0G", "I_AMP", "I_N"), R("R406", "47k", "I_P", "VBIAS"),
        R("R407", "470", "QSD_90", "Q_N"), R("R408", "470", "QSD_270", "Q_P"),
        R("R409", "47k", "Q_AMP", "Q_N"), C("C414", "150p C0G", "Q_AMP", "Q_N"), R("R410", "47k", "Q_P", "VBIAS"),
        C("C415", "10µ", "I_AMP", "RX_I", C1206), C("C416", "10µ", "Q_AMP", "RX_Q", C1206),
        TP("TP401", "I_AMP"), TP("TP402", "Q_AMP"),
    ])
RECEIVER = Sheet("Receiver", "receiver.kicad_sch", "Band-pass, Tayloe QSD, I/Q amplifiers", [
    RX_PROTECTION, RX_DIVIDER, QSD, IQ_AMPLIFIERS])


# --------------------------------------------------------------------------- codec
CODEC = Sheet("Codec", "codec.kicad_sch", "PCM3060: 24-bit ADC (RX I/Q) and DAC (audio)", [
    ("PCM3060",
     "I²C control (MODE to DGND), 0x46. SCKI 24 MHz from GPIO21 (GPOUT0: USB PLL ÷ 2). The ADC is master and\n"
     "drives BCK (6 MHz) and LRCK (93.75 kS/s), the DAC runs as slave on the same lines: keep BCK, LRCK and DOUT "
     "short\nand lightly loaded. The left DAC output VOUTL+ (4 Vpp full scale around VCOM = 2.5 V) carries the audio to\n"
     "the headphone buffer (sheet Front); the other three DAC outputs stay open.", [
        Part("Audio:PCM3060", "U501", "PCM3060", "Package_SO:TSSOP-28_4.4x9.7mm_P0.65mm", {
            "V_{CC}": "+5VA", "V_{DD}": "+3.3VA", "AGND1": "GND", "AGND2": "GND", "DGND": "GND", "SGND": "GND",
            "V_{COM}": "VCOM", "V_{IN}L": "RX_I", "V_{IN}R": "RX_Q",
            "V_{OUT}L+": "DAC_IP", "V_{OUT}L-": None, "V_{OUT}R+": None, "V_{OUT}R-": None,
            "SCKI1": "CODEC_SCKI", "SCKI2": "CODEC_SCKI", "BCK1": "I2S_BCK", "BCK2": "I2S_BCK",
            "LRCK1": "I2S_LRCK", "LRCK2": "I2S_LRCK", "DIN": "I2S_DIN", "DOUT": "I2S_DOUT",
            "ZEROL": None, "ZEROR": None, "~{RST}": "CODEC_RST_N", "MODE": "GND", "~{MS}/AD/IFMD": "GND",
            "MC/SCL/FMT": "I2C_SCL", "MD/SDA/DEMP": "I2C_SDA"}, fields=src("PCM3060PWR", TI, lcsc="C2651841")),
        R("R501", "10k", "+3.3VA", "CODEC_RST_N"), C("C501", "100n", "CODEC_RST_N", "GND"),
        C("C502", "10µ", "VCOM", "GND", C1206), C("C503", "100n", "VCOM", "GND"),
        C("C504", "10µ", "+5VA", "GND", C1206), C("C505", "100n", "+5VA", "GND"),
        C("C506", "10µ", "+3.3VA", "GND", C1206), C("C507", "100n", "+3.3VA", "GND"),
    ]),
])


# --------------------------------------------------------------------------- envelope
def half_bridge(note, fet, bulk, snubber=()):
    """The group Half bridge of the sheet Envelope. note: what its note says of the capacitors and the snubber; fet:
    symbol, value, footprint and order code of the two N-FETs; bulk: the capacitors of the converter's ripple current;
    snubber: R709 and C712 at the switch node."""
    lib, value, fp, fields = fet
    return (
        "Half bridge",
        "Center-aligned PWM from the Pico with dead time. U701 (UCC27282) drives two N-FETs, the high one\n"
        "from the bootstrap capacitor C711 (diode on chip): ENV_PWM_H high turns Q701 on, ENV_PWM_L high Q702. R701/R702\n"
        "hold both inputs low, so both FETs stay off without 3.3 V, in reset and while the Pico boots; U701 also refuses\n"
        "both inputs high. R706 and D702 keep a surge on +VIN (D102 lets 26 V through) below the 20 V that U701 stands.\n"
        + note, [
            Part("osw:UCC27282", "U701", "UCC27282", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", {
                "VDD": "VDD_ENV", "VSS": "GND", "HI": "ENV_PWM_H", "LI": "ENV_PWM_L", "HB": "HB_ENV", "HO": "HO_ENV",
                "HS": "SW_ENV", "LO": "LO_ENV"}, fields=src("UCC27282DR", TI)),
            R("R706", "47", "+VIN", "VDD_ENV", R1206),
            Part("Device:D_Zener", "D702", "SMAJ15A", "Diode_SMD:D_SMA", {"K": "VDD_ENV", "A": "GND"}, rot_=90,
                 fields=src("SMAJ15A", LITTELFUSE, (WE, "824500151"), "C113958")),
            C("C701", "1µ 25V", "VDD_ENV", "GND"), C("C702", "100n", "VDD_ENV", "GND"),
            Part("power:PWR_FLAG", "#FLG12", "PWR_FLAG", "", {"1": "VDD_ENV"}),
            C("C711", "100n", "HB_ENV", "SW_ENV"),
            R("R707", "10", "HO_ENV", "GATE_H"), R("R708", "2.2", "LO_ENV", "GATE_L"),
            R("R701", "4.7k", "ENV_PWM_H", "GND"), R("R702", "4.7k", "ENV_PWM_L", "GND"),
            Part(lib, "Q701", value, fp, {"G": "GATE_H", "D": "+VIN", "S": "SW_ENV"}, fields=fields),
            Part(lib, "Q702", value, fp, {"G": "GATE_L", "D": "SW_ENV", "S": "GND"}, fields=fields),
            *bulk, C("C713", "100n", "+VIN", "GND"),
            *snubber, TP("TP701", "SW_ENV"),
        ])


# --------------------------------------------------------------------------- PA
def drive_delay(inputs, v_env_ms, note, tp):
    """The group Delay of the drive of the sheet PA. inputs: which inputs DRV_DIS reaches; v_env_ms: how fast V_ENV falls
    below 0.5 V; note: what R806 does there; tp: the designator of the test point."""
    return (
        "Delay of the drive",
        f"PA_EN_N reaches {inputs} through R805/C806 and the Schmitt trigger U804\n"
        "(DRV_DIS, high = drive off). At a reset R205 pulls PA_EN_N high at once and R701/R702 stop the converter: the\n"
        f"drive runs on for at least 0.38 ms (0.8 ms typical, 1.9 ms at most) while V_ENV falls below 0.5 V in {v_env_ms} ms\n"
        "(sim/pa, firmware limits). Enabling takes 0.4–0.8 ms. Firmware: V_ENV only 1.5 ms after PA_EN_N goes low;\n"
        f"PA_EN_N high only once V_ENV is below 0.5 V; relays 2 ms after that. {note}", [
            R("R805", "10k", "PA_EN_N", "DRV_RC"), C("C806", "47n", "DRV_RC", "GND"),
            Part("74xGxx:74LVC1G17", "U804", "74LVC1G17", "Package_TO_SOT_SMD:SOT-23-5",
                 {"2": "DRV_RC", "4": "DRV_DLY", "3": "GND", "5": "+3V3"},
                 fields=src("SN74LVC1G17DBVR", TI, lcsc="C19829662")),
            C("C807", "100n", "+3V3", "GND"),
            R("R806", "1k", "DRV_DLY", "DRV_DIS"), TP(tp, "DRV_DIS"),
        ])


TEMP_SENSOR = [
    Part("Sensor_Temperature:MCP9700Ax-ETT", "U803", "MCP9700A", "Package_TO_SOT_SMD:SOT-23",
         {"V_{DD}": "+3V3", "V_{OUT}": "TEMP_PA", "GND": "GND"},
         fields=src("MCP9700AT-E/TT", "Microchip", lcsc="C127949")),
    C("C808", "100n", "+3V3", "GND"),
]

# --------------------------------------------------------------------------- RF out
TR_RELAY = (
    "T/R relay",
    "RX: antenna → low-pass of the band → 11-12 → 22-21 → band-pass → receiver. TX: PA network of\n"
    "the band → 14-11 → low-pass → antenna, receiver on the measurement tap (24-21) for the self-calibration.", [
        Part("Relay:Omron_G6K-2", "K901", "G6K-2P-Y 5VDC", "osw:Relay_DPDT_Omron_G6K-2P-Y_Pad1.6mm", {
            "A1": "+5V", "A2": "RELAY_N", "11": "LPF_IN", "12": "RX_PATH", "14": "PA_OUT",
            "21": "RX_RF", "22": "RX_PATH", "24": "TAP_ATT"}, fields=src("G6K-2P-Y DC5", OMRON, lcsc="C80087")),
        Part("Diode:1N4148W", "D901", "1N4148W", "Diode_SMD:D_SOD-123", {"A": "RELAY_N", "K": "+5V"},
             fields=src("1N4148W-7-F", DIODES, lcsc=("C81598", "ST (Semtech) 1N4148W"), jlc=True)),
        Part("Transistor_FET:BSS138", "Q901", "BSS138", "Package_TO_SOT_SMD:SOT-23",
             {"G": "TR", "S": "GND", "D": "RELAY_N"}, fields=BSS138),
    ])


def coupler(note, c906, r901, r904, divider=()):
    """T901 with its detectors and the antenna jack. c906: the lower capacitor of the voltage tap; r901: the footprint
    of R901 and R902; r904: the value of R904 and R906 in FWD and REF; divider: the resistors to ground behind them."""
    return ("Coupler (Bruene) and antenna", note, [
        Part("Device:Transformer_1P_1S", "T901", "FT37-43 1:10", "osw:T_Toroid_FT37_Coupler_Vertical", {
            "AA": "LPF_OUT", "AB": "ANT", "SA": "CPL_A", "SB": "CPL_B"},
             fields=src("5943000201", "Fair-Rite", ("Amidon", "FT-37-43"))),
        C("C905", "10p C0G 200V", "ANT", "CPL_V", C1206), C("C906", c906, "CPL_V", "GND"),
        L("L901", "100µ", "CPL_V", "GND", "Inductor_SMD:L_Wuerth_WE-GF-1210",
          fields=src("LQH32CN101K23L", MU, (WE, "74476420"), "C113065")),
        R("R901", "24", "CPL_A", "CPL_V", r901), R("R902", "24", "CPL_B", "CPL_V", r901),
        Part("Diode:1N5711", "D902", "1N5711WS", "Diode_SMD:D_SOD-323", {"A": "CPL_A", "K": "FWD_DET"},
             fields=src("1N5711WS-7-F", DIODES, lcsc="C151442")),
        Part("Diode:1N5711", "D903", "1N5711WS", "Diode_SMD:D_SOD-323", {"A": "CPL_B", "K": "REF_DET"},
             fields=src("1N5711WS-7-F", DIODES, lcsc="C151442")),
        C("C907", "10n", "FWD_DET", "GND"), R("R903", "10k", "FWD_DET", "GND"), R("R904", r904, "FWD_DET", "FWD"),
        C("C908", "10n", "REF_DET", "GND"), R("R905", "10k", "REF_DET", "GND"), R("R906", r904, "REF_DET", "REF"),
        C("C909", "10n", "FWD", "GND"), C("C910", "10n", "REF", "GND"),
        *divider,
        Part("Connector:Conn_Coaxial", "J901", "BNC antenna", "osw:BNC_Wurth_60711002241501_Horizontal",
             {"1": "ANT", "2": "GND"}, fields=src("60711002241501")),
        R("R907", "100k", "ANT", "GND"),
    ])


def measurement_tap(note, r908, r909, r910, r911):
    """The tap from the antenna line for the self-calibration: value and footprint of each resistor."""
    return ("Measurement tap", note, [
        R("R908", r908[0], "ANT", "TAP1", r908[1]), R("R909", r909[0], "TAP1", "GND", r909[1]),
        R("R910", r910[0], "TAP1", "TAP_ATT", r910[1]), R("R911", r911[0], "TAP_ATT", "GND", r911[1]),
    ])


ACC_PORT = False                    # the accessory port, J903 with its parts, in the first build: not fitted (the
                                    # owner, 22 December 2026 for the 25 W board, 28 December for both)


def accessory_port(title, note):
    """The header J903 for the antenna tuner or an external PA."""
    x = not ACC_PORT
    if x:
        note += " Not fitted in the first build (DNP): nothing else hangs on these parts."
    return (title, note, [
        R("R917", "1k", "TR", "ACC_TR", dnp=x), C("C916", "1n C0G", "ACC_TR", "GND", dnp=x),
        Part("osw:TCA4307", "U901", "TCA4307", "Package_SO:VSSOP-8_3x3mm_P0.65mm", {
            "VCC": "+3V3", "GND": "GND", "EN": "+3V3", "READY": "ACC_READY", "SDAIN": "I2C_SDA", "SCLIN": "I2C_SCL",
            "SDAOUT": "ACC_SDA_B", "SCLOUT": "ACC_SCL_B"}, dnp=x, fields=src("TCA4307DGKR", TI, lcsc="C880333")),
        C("C912", "100n", "+3V3", "GND", dnp=x), R("R912", "10k", "+3V3", "ACC_READY", dnp=x),
        R("R913", "4.7k", "+3V3", "ACC_SDA_B", dnp=x), R("R914", "4.7k", "+3V3", "ACC_SCL_B", dnp=x),
        R("R915", "100", "ACC_SDA_B", "ACC_SDA", dnp=x), R("R916", "100", "ACC_SCL_B", "ACC_SCL", dnp=x),
        Part("Power_Protection:WE-TVS-82400102", "D904", "USBLC6-2SC6", "Package_TO_SOT_SMD:SOT-23-6", {
            "1": "ACC_SDA", "2": "GND", "3": "ACC_SCL", "4": "ACC_SCL", "5": "ACC_5V", "6": "ACC_SDA"},
             dnp=x, fields=src("USBLC6-2SC6", ST, (WE, "82400102"), "C7519")),
        C("C913", "100p C0G", "ACC_SDA", "GND", dnp=x), C("C914", "100p C0G", "ACC_SCL", "GND", dnp=x),
        Part("Device:Polyfuse", "F901", "0.1 A hold", "Fuse:Fuse_1206_3216Metric", {"1": "+5V", "2": "ACC_5V"}, rot_=90,
             dnp=x, fields=src("MF-NSMF010/30X-2", BOURNS, lcsc=("C70065", "TECHFUSE nSMD010"))),
        C("C915", "100n", "ACC_5V", "GND", dnp=x),
        Part("Connector_Generic:Conn_02x05_Odd_Even", "J903", "ACC", "Connector_IDC:IDC-Header_2x05_P2.54mm_Vertical", {
            "1": "ACC_5V", "2": "GND", "3": "ACC_SDA", "4": "GND", "5": "ACC_SCL", "6": "GND", "7": "ACC_TR",
            "8": "GND", "9": None, "10": "GND"}, dnp=x,
             fields=src("5103308-1", "TE Connectivity", (WE, "61201021621"), "C86466")),
    ])


# --------------------------------------------------------------------------- band filters
# 7th-order Chebyshev low-pass, 0.1 dB, 50 ohm (sim/filters): C1 L2 C3 L4 C3 L2 C1. The same values on both boards, the
# coils and the voltage rating of the capacitors to the power of each (LPF in the design.py of the board).
LPF_FC = {"80": "4.45", "40": "8.1", "20": "17", "10": "31.5"}            # MHz
LPF_ATT = {"80": "2nd harmonic ≥ 40 dB, 3rd ≥ 70 dB", "40": "2nd harmonic ≥ 48 dB, 3rd ≥ 77 dB",
           "20": "2nd harmonic ≥ 45 dB, 3rd ≥ 76 dB", "10": "2nd harmonic ≥ 52 dB, 3rd ≥ 84 dB"}


def _lowpass(i, b, values, volts):
    c1, (l2, fp2, src2), c3, (l4, fp4, src4) = values
    n = [f"LPF{b}_I", f"LPF{b}_2", f"LPF{b}_3", f"LPF{b}_O"]
    x = b not in FITTED
    return [band_relay(f"K12{i}1", f"BAND{b}_N", "LPF_IN", n[0], "LPF_OUT", n[3], dnp=x),
            C(f"C12{i}1", f"{c1} C0G {volts}V", n[0], "GND", C1206, dnp=x),
            L(f"L12{i}1", l2, n[0], n[1], fp2, fields=src2, dnp=x),
            C(f"C12{i}2", f"{c3} C0G {volts}V", n[1], "GND", C1206, dnp=x),
            L(f"L12{i}2", l4, n[1], n[2], fp4, fields=src4, dnp=x),
            C(f"C12{i}3", f"{c3} C0G {volts}V", n[2], "GND", C1206, dnp=x),
            L(f"L12{i}3", l2, n[2], n[3], fp2, fields=src2, dnp=x),
            C(f"C12{i}4", f"{c1} C0G {volts}V", n[3], "GND", C1206, dnp=x)]


def lowpass(table, volts, note=""):
    """The sheet Low-pass. table: C1, L2, C3 and L4 of each band, an inductor as (value, footprint, core); volts: the
    rating of the capacitors; note: what the note of each band adds."""
    return Sheet("Low-pass", "lowpass.kicad_sch", "7th-order low-pass of each band, in transmit and receive", [
        (f"{b} m: fc {LPF_FC[b]} MHz",
         f"Chebyshev 0.1 dB, 50 Ω (sim/filters): {LPF_ATT[b]}. Also in the receive path,\n"
         f"where it suppresses the responses of the Tayloe detector at 3f and 5f.{note}",
         _lowpass(i, b, table[b], volts))
        for i, b in enumerate(BANDS)])


# Receive band-pass: series LC and shunt LC at the band (10 m: 26.9-29.7 MHz, 11 m included); broad, because the
# low-pass of the band sits before it. Würth WE-RFI (µH) and WE-KI (nH) inductors, 1008.
BPF = {   # band: series L, its order code, series C, shunt L, its order code, shunt C, resonance [MHz]
    "80": ("8.2µ", "744762382A", "220p C0G", "820n", "744762282A", "2.2n C0G", "3.75"),
    "40": ("4.7µ", "744762347A", "100p C0G", "470n", "744762247A", "1n C0G", "7.34"),
    "20": ("2.2µ", "744762322A", "56p C0G", "220n", "744762222A", "560p C0G", "14.35"),
    "10": ("1µ", "744762310A", "33p C0G", "100n", "744762210A", "330p C0G", "27.7"),
}


def _bandpass(i, b):
    ls, ls_pn, cs, lp, lp_pn, cp, _ = BPF[b]
    x = b not in FITTED
    return [band_relay(f"K13{i}1", f"BAND{b}_N", "RX_RF", f"BPF{b}_I", "BPF_OUT", f"BPF{b}_O", dnp=x),
            L(f"L13{i}1", ls, f"BPF{b}_I", f"BPF{b}_1", fields=src(ls_pn), dnp=x),
            C(f"C13{i}1", cs, f"BPF{b}_1", f"BPF{b}_O", dnp=x),
            L(f"L13{i}2", lp, f"BPF{b}_O", "GND", fields=src(lp_pn), dnp=x),
            C(f"C13{i}2", cp, f"BPF{b}_O", "GND", dnp=x)]


BANDPASS = Sheet("Band-pass", "bandpass.kicad_sch", "Receive band-pass of each band", [
    (f"{b} m" + (" and 11 m" if b == "10" else ""),
     f"Series LC and shunt LC, both at {BPF[b][6]} MHz. Broad: the low-pass of the band sits before it."
     + (" Covers 26.9–29.7 MHz, so 11 m (receive only) uses it too." if b == "10" else ""), _bandpass(i, b))
    for i, b in enumerate(BANDS)])

# --------------------------------------------------------------------------- front panel
JACK_SW = "Connector_Audio:AudioJack3_SwitchT"           # tip with a break contact (TN): SJ1-3524N
CONTROLS = (
    "Controls",
    "Encoder and two buttons. No front PCB: the display stands on 17 mm standoffs on the board, the\n"
    "encoder and the buttons reach through the flat front plate above it (shaft extension, plungers with caps).", [
        Part("Device:RotaryEncoder_Switch", "SW1001", "WS-ENTV",
             "osw:RotaryEncoder_Wurth_WS-ENTV-Switch_Vertical_H20mm",
             {"A": "ENC_A", "B": "ENC_B", "C": "GND", "S1": "ENC_SW", "S2": "GND"}, fields=src("482020514001")),
        R("R1001", "10k", "+3V3", "ENC_A"), R("R1002", "10k", "+3V3", "ENC_B"), R("R1003", "10k", "+3V3", "ENC_SW"),
        C("C1001", "10n", "ENC_A", "GND"), C("C1002", "10n", "ENC_B", "GND"),
        *[Part("Switch:SW_Push", f"SW100{n + 1}", f"BTN{n}", "Button_Switch_THT:SW_PUSH_6mm",
               {"1": f"BTN{n}_N", "2": "GND"}, fields=TACT) for n in (1, 2)],
    ])
INTERNAL_MIC = False                # the electret on the board, MK1001 with C1016, in the first build: not fitted (the
                                    # owner, 28 December 2026). The amplifier behind it serves the jack too
MICROPHONE = (
    "Microphone and PTT, key",
    "Electret with bias; gain ≈ 23 into the Pico ADC (oversampled). Ring = PTT.\n"
    "C1012–C1015 at the jacks short RF picked up by the cables to ground. MK1001: internal electret on the break\n"
    "contact of J1002, in use while no microphone is plugged in, with C1016; both not fitted in the first build.", [
        Part(JACK_SW, "J1002", "MIC", "osw:Jack_3.5mm_CUI_SJ1-3524N_Horizontal",
             {"T": "MIC_RAW", "R": "PTT_N", "S": "GND", "TN": "MIC_INT"}, fields=src("SJ1-3524N", "Same Sky")),
        R("R1004", "100", "+3.3VA", "MIC_VCC"), C("C1003", "10µ", "MIC_VCC", "GND", C1206),
        R("R1005", "2.2k", "MIC_VCC", "MIC_RAW"),
        C("C1004", "1µ", "MIC_RAW", "MIC_AC"), R("R1006", "100k", "MIC_AC", "VMID"),
        R("R1007", "10k", "+3.3VA", "VMID"), R("R1008", "10k", "VMID", "GND"), C("C1005", "10µ", "VMID", "GND", C1206),
        R("R1009", "22k", "MIC_AMP", "MIC_FB"), R("R1010", "1k", "MIC_FB", "MIC_FBC"),
        C("C1006", "10µ", "MIC_FBC", "GND", C1206),
        R("R1011", "1k", "MIC_AMP", "MIC_ADC"), C("C1007", "10n", "MIC_ADC", "GND"),
        R("R1012", "10k", "+3V3", "PTT_N"),
        Part("Connector_Audio:AudioJack3", "J1003", "KEY", "osw:Jack_3.5mm_CUI_SJ1-3523N_Horizontal",
             {"T": "KEY_N", "R": "KEY2_N", "S": "GND"}, fields=src("SJ1-3523N", "Same Sky")),
        R("R1013", "10k", "+3V3", "KEY_N"), R("R1014", "10k", "+3V3", "KEY2_N"),
        C("C1012", "1n C0G", "MIC_RAW", "GND"), C("C1013", "1n C0G", "PTT_N", "GND"),
        C("C1014", "1n C0G", "KEY_N", "GND"), C("C1015", "1n C0G", "KEY2_N", "GND"),
        Part("Device:Microphone_Condenser", "MK1001", "electret", "Sensor_Audio:POM-2244P-C3310-2-R",
             {"2": "MIC_INT", "1": "GND"}, dnp=not INTERNAL_MIC, fields=src("POM-2244P-C3310-2-R", "PUI Audio")),
        C("C1016", "1n C0G", "MIC_INT", "GND", dnp=not INTERNAL_MIC),
    ])
HEADPHONES = (
    "Headphones",
    "Audio from the codec DAC (VOUTL+, 4 Vpp full scale around 2.5 V). R1015/R1016 halve it to the 2 Vpp\n"
    "the buffer swings on 3.3 V, C1009 takes out the DAC noise above 32 kHz, C1010 moves it from VCOM to VMID.\n"
    "Without a plug the break contact of J1004 passes the audio on to the loudspeaker amplifier (SPK_IN).", [
        *opamp("Amplifier_Operational:TLV9062xD", "U1001", "TLV9062", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("MIC_AC", "MIC_FB", "MIC_AMP"), ("AF_FILT", "AF_OUT", "AF_OUT"), "+3.3VA", fields=TLV9062),
        C("C1008", "100n", "+3.3VA", "GND"),
        R("R1015", "10k", "DAC_IP", "AF1"), C("C1009", "1n C0G", "AF1", "GND"),
        C("C1010", "1µ", "AF1", "AF_FILT"), R("R1016", "10k", "AF_FILT", "VMID"),
        CP("C1011", "47µ 16V", "AF_OUT", "AF_AC", CP_6X5),
        R("R1017", "33", "AF_AC", "PHONES"),
        Part(JACK_SW, "J1004", "PHONES", "osw:Jack_3.5mm_CUI_SJ1-3524N_Horizontal",
             {"T": "PHONES", "R": "PHONES", "S": "GND", "TN": "SPK_IN"}, fields=src("SJ1-3524N", "Same Sky")),
    ])
SPEAKER = False                     # the loudspeaker amplifier with its terminal, in the first build: not fitted (the
                                    # owner, 28 December 2026); the headphones have their own buffer, U1001
LOUDSPEAKER = (
    "Loudspeaker amplifier",
    "LM4871, class AB with bridged outputs (no switching edges near the receiver), from +5VF.\n"
    "Gain 2 × R1020/R1019 = 3: ≈ 0.56 W into 8 Ω at full volume (2 Vpp at SPK_IN). R1018 holds the input quiet\n"
    "while headphones are plugged in. J1006: both terminals carry audio, neither may touch ground.\n"
    "Not fitted in the first build: all ten parts of this group.", [
        R("R1018", "10k", "SPK_IN", "GND", dnp=not SPEAKER), C("C1017", "100n", "SPK_IN", "SPK_AC", dnp=not SPEAKER),
        R("R1019", "22k", "SPK_AC", "SPK_N", dnp=not SPEAKER), R("R1020", "33k", "SPK_N", "SPK_O1", dnp=not SPEAKER),
        Part("osw:LM4871", "U1002", "LM4871", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", {
            "SHUTDOWN": "SPK_SD", "BYPASS": "SPK_BYP", "+": "SPK_BYP", "-": "SPK_N", "VO1": "SPK_O1", "VDD": "+5VF",
            "GND": "GND", "VO2": "SPK_O2"}, dnp=not SPEAKER, fields=src("LM4871MX/NOPB", TI, lcsc="C7554")),
        R("R1021", "10k", "SPK_SD", "GND", dnp=not SPEAKER), C("C1018", "1µ", "SPK_BYP", "GND", dnp=not SPEAKER),
        C("C1019", "10µ", "+5VF", "GND", C1206, dnp=not SPEAKER), C("C1020", "100n", "+5VF", "GND", dnp=not SPEAKER),
        Part("Connector:Screw_Terminal_01x02", "J1006", "SPEAKER",
             "osw:TerminalBlock_Wuerth_691214110002_1x02_P3.50mm_Horizontal", {"1": "SPK_O1", "2": "SPK_O2"},
             dnp=not SPEAKER, fields=SCREW_TERMINAL),
    ])


DISPLAY = (
    "Display connector",
    "SPI TFT with resistive touch, in the 14-pin order of the common red boards: 4 inch ST7796S\n"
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
             {"G": "LCD_BL_G", "S": "+3V3F", "D": "LCD_LED"},
             fields=src("AO3401A", "Alpha & Omega", lcsc="C15127", jlc=True)),
        R("R1023", "1k", "LCD_BL", "LCD_BL_G"), R("R1024", "4.7k", "+3V3F", "LCD_BL_G"),
        C("C1022", "10µ", "+3V3F", "GND", C1206), C("C1023", "100n", "+3V3F", "GND"),
    ])


TOUCH = (
    "Touch, resistive",
    "XPT2046 on the module. U1003 bridges I2C1 (0x28) to an SPI of its own at 455 kHz, so the\n"
    "display SPI and the Pico pins stay as they are. The firmware polls the touch; T_IRQ is not needed. R1028/R1029\n"
    "damp the edges towards the module; R1030 is the pull-up the data sheet asks for on INT. U1003 drives T_CS high\n"
    "from its reset on: R1031 keeps that current small while USB alone supplies the Pico and the module is off.\n"
    "GPIO1 resets the display: open drain, low for 10 ms pulls LCD_RST to 0.3 V against R1022. Until the firmware\n"
    "sets it up it drives high like T_CS, so R1032 limits that current as R1031 does.", [
        Part("Interface_Expansion:SC18IS606PW", "U1003", "SC18IS606PW", "Package_SO:TSSOP-16_4.4x5mm_P0.65mm", {
            "SDA": "I2C_SDA", "SCL": "I2C_SCL", "~{INT}": "RTP_INT", "~{RESET}": "+3V3", "A0": "GND", "A1": "GND",
            "A2": "GND", "~{SS0}/GPIO0": "RTP_CS", "~{SS1}/GPIO1": "LCD_RST_IO", "~{SS2}/GPIO2": None,
            "MOSI": "RTP_MOSI", "SPICLK": "RTP_CLK", "MISO": "T_DO", "V_{DD}": "+3V3", "VREFP": "+3V3",
            "V_{SS}": "GND"}, fields=src("SC18IS606PWJ", "NXP Semiconductors")),
        C("C1024", "100n", "+3V3", "GND"),
        R("R1030", "10k", "+3V3", "RTP_INT"),
        R("R1028", "100", "RTP_CLK", "T_CLK"), R("R1029", "100", "RTP_MOSI", "T_DIN"),
        R("R1031", "1k", "RTP_CS", "T_CS"), R("R1032", "1k", "LCD_RST_IO", "LCD_RST"),
    ])


def front(holes, note, small=()):
    """The sheet Front. holes: the number of mounting holes, H1 on; note: what the note on them says; small: the
    numbers of those with a ring of 5.5 instead of 6.4 mm, where the place is tight."""
    return Sheet("Front", "front.kicad_sch", "Controls, audio, display connector, loudspeaker amplifier", [
        CONTROLS, MICROPHONE, HEADPHONES, LOUDSPEAKER, DISPLAY, TOUCH,
        ("Mechanical", note, [
            Part("Mechanical:MountingHole_Pad", f"H{n}", "M3",
                 f"MountingHole:MountingHole_3.2mm_M3_{'ISO14580_' if n in small else ''}Pad", {"1": "GND"})
            for n in range(1, holes + 1)])])
