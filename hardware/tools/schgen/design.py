"""OpenShortWave development board v0.1: every part and connection, sheet by sheet (first draft of 3 December 2026).

Part(lib_id, reference, value, footprint, {pin number or pin name: net}). None marks an unconnected pin.
Rails: +VIN (protected input), +5V (buck), +5VA and +3.3VA (analog LDOs), +3V3 (Pico regulator).
"""
from build import Part, Sheet

R0805, C0805, C1206, C1210, C1812 = ("Resistor_SMD:R_0805_2012Metric", "Capacitor_SMD:C_0805_2012Metric",
                                     "Capacitor_SMD:C_1206_3216Metric", "Capacitor_SMD:C_1210_3225Metric",
                                     "Capacitor_SMD:C_1812_4532Metric")
TP_FP = "TestPoint:TestPoint_Loop_D2.50mm_Drill1.0mm"
T37 = "osw:L_Toroid_T37_Horizontal"


def R(ref, val, a, b, fp=R0805, dnp=False):
    return Part("Device:R", ref, val, fp, {"1": a, "2": b}, rot_=90, dnp=dnp)


def C(ref, val, a, b, fp=C0805, dnp=False):
    return Part("Device:C", ref, val, fp, {"1": a, "2": b}, rot_=90, dnp=dnp)


def CP(ref, val, plus, minus, fp="Capacitor_SMD:CP_Elec_8x10"):
    return Part("Device:C_Polarized", ref, val, fp, {"1": plus, "2": minus})


def L(ref, val, a, b, fp="Inductor_SMD:L_1008_2520Metric"):
    return Part("Device:L", ref, val, fp, {"1": a, "2": b}, rot_=90)


def FB(ref, a, b):
    return Part("Device:FerriteBead_Small", ref, "600R@100MHz", "Inductor_SMD:L_0805_2012Metric", {"1": a, "2": b}, rot_=90)


def TP(ref, net):
    return Part("Connector:TestPoint", ref, net, TP_FP, {"1": net})


def opamp(lib_id, ref, val, fp, a, b, vplus, vminus="GND"):
    """Dual op-amp: a and b map pin names '+', '-' and '' (output) per unit."""
    return [Part(lib_id, ref, val, fp, {"+": a[0], "-": a[1], "": a[2]}, unit=1),
            Part(lib_id, ref, val, fp, {"+": b[0], "-": b[1], "": b[2]}, unit=2),
            Part(lib_id, ref, val, fp, {"V+": vplus, "V-": vminus}, unit=3)]


def jk_divider(ref, clk, q0, q1, q1n, vcc="+3.3VA"):
    """Johnson counter of two D flip-flops: q0/q1 are 90 degrees apart at clk/4 (Gray code for S0/S1)."""
    lib, val, fp = "74xx:74HC74", "74LVC74A", "Package_SO:SOIC-14_3.9x8.7mm_P1.27mm"
    return [Part(lib, ref, val, fp, {"C": clk, "D": q1n, "Q": q0, "~{Q}": None, "~{R}": vcc, "~{S}": vcc}, unit=1),
            Part(lib, ref, val, fp, {"C": clk, "D": q0, "Q": q1, "~{Q}": q1n, "~{R}": vcc, "~{S}": vcc}, unit=2),
            Part(lib, ref, val, fp, {"VCC": vcc, "GND": "GND"}, unit=3)]


# --------------------------------------------------------------------------- power
power = Sheet("Power", "power.kicad_sch", "Power: input protection, 5 V buck, analog rails", [
    ("Input 9–16 V", "Barrel jack or screw terminal. Polyfuse, series Schottky against reverse polarity, TVS.", [
        Part("Connector:Barrel_Jack_Switch", "J1", "DC 5.5/2.1", "Connector_BarrelJack:BarrelJack_Horizontal",
             {"1": "VIN_RAW", "2": "GND", "3": None}),
        Part("Connector:Screw_Terminal_01x02", "J2", "VIN", "TerminalBlock_Phoenix:TerminalBlock_Phoenix_MKDS-1,5-2-5.08_1x02_P5.08mm_Horizontal",
             {"1": "VIN_RAW", "2": "GND"}),
        Part("Device:Polyfuse", "F1", "1.5 A hold", "Fuse:Fuse_1812_4532Metric", {"1": "VIN_RAW", "2": "VIN_F"}, rot_=90),
        Part("Diode:SS34", "D1", "SS34", "Diode_SMD:D_SMA", {"A": "VIN_F", "K": "+VIN"}),
        Part("Device:D_TVS", "D2", "SMBJ18CA", "Diode_SMD:D_SMB", {"1": "+VIN", "2": "GND"}, rot_=90),
        CP("C1", "220µ 25V", "+VIN", "GND"),
        C("C2", "10µ 25V", "+VIN", "GND", C1206),
        C("C3", "100n", "+VIN", "GND"),
        Part("power:PWR_FLAG", "#FLG01", "PWR_FLAG", "", {"1": "+VIN"}),
        Part("power:PWR_FLAG", "#FLG02", "PWR_FLAG", "", {"1": "GND"}),
        R("R1", "100k", "+VIN", "VIN_SENSE"), R("R2", "10k", "VIN_SENSE", "GND"), C("C4", "100n", "VIN_SENSE", "GND"),
        TP("TP1", "+VIN"), TP("TP2", "GND"),
    ]),
    ("5 V digital: buck 1.1 MHz", "Its harmonics fall near 20 m (13 × 1.1 MHz): measure on the bench. U2 is the linear\n"
     "fallback (DNP; close JP1 and leave out U1, L1).", [
        Part("Regulator_Switching:AP63205WU", "U1", "AP63205WU", "Package_TO_SOT_SMD:TSOT-23-6",
             {"IN": "+VIN", "EN": "+VIN", "GND": "GND", "SW": "SW_5V", "BST": "BST_5V", "FB": "+5V_SW"}),
        C("C5", "10µ 25V", "+VIN", "GND", C1206), C("C6", "100n", "BST_5V", "SW_5V"),
        L("L1", "6.8µ 2A", "SW_5V", "+5V_SW", "Inductor_SMD:L_Bourns_SRN6045TA"),
        C("C7", "22µ", "+5V_SW", "GND", C1206), C("C8", "22µ", "+5V_SW", "GND", C1206),
        FB("FB1", "+5V_SW", "+5V"), C("C9", "22µ", "+5V", "GND", C1206),
        Part("power:PWR_FLAG", "#FLG03", "PWR_FLAG", "", {"1": "+5V"}),
        Part("Regulator_Linear:L7805", "U2", "L78M05CDT", "Package_TO_SOT_SMD:TO-252-3_TabPin2",
             {"IN": "+VIN", "GND": "GND", "OUT": "+5V_LIN"}, dnp=True),
        C("C10", "1µ", "+5V_LIN", "GND", dnp=True),
        Part("Jumper:SolderJumper_2_Open", "JP1", "5V linear", "Jumper:SolderJumper-2_P1.3mm_Open_RoundedPad1.0x1.5mm",
             {"1": "+5V_LIN", "2": "+5V"}),
        TP("TP3", "+5V"),
    ]),
    ("Analog rails", "+5VA from +VIN (LDO, ≈ 40 mA: codec, mixers, op-amps); +3.3VA from +5V (LDO: Si5351,\n"
     "dividers, codec digital, limiter). VSYS feeds the Pico 2, whose own regulator makes +3V3.", [
        Part("Regulator_Linear:L78L05_SOT89", "U3", "L78L05", "Package_TO_SOT_SMD:SOT-89-3",
             {"IN": "+VIN", "GND": "GND", "OUT": "+5VA"}),
        C("C11", "330n", "+VIN", "GND"), C("C12", "10µ", "+5VA", "GND", C1206), C("C13", "100n", "+5VA", "GND"),
        FB("FB2", "+5V", "5V_LDO_IN"), C("C14", "1µ", "5V_LDO_IN", "GND"),
        Part("power:PWR_FLAG", "#FLG05", "PWR_FLAG", "", {"1": "5V_LDO_IN"}),
        Part("Regulator_Linear:AP2112K-3.3", "U4", "AP2112K-3.3", "Package_TO_SOT_SMD:SOT-23-5",
             {"VIN": "5V_LDO_IN", "EN": "5V_LDO_IN", "GND": "GND", "VOUT": "+3.3VA"}),
        C("C15", "10µ", "+3.3VA", "GND", C1206), C("C16", "100n", "+3.3VA", "GND"),
        Part("Diode:SS34", "D3", "SS34", "Diode_SMD:D_SMA", {"A": "+5V", "K": "VSYS"}),
        Part("power:PWR_FLAG", "#FLG04", "PWR_FLAG", "", {"1": "VSYS"}),
        TP("TP4", "+5VA"), TP("TP5", "+3.3VA"),
    ]),
])

# --------------------------------------------------------------------------- MCU
PICO = "osw:RaspberryPi_Pico_2"
mcu = Sheet("MCU", "mcu.kicad_sch", "Raspberry Pi Pico 2, port expander, housekeeping ADC", [
    ("Pico 2", "GP2/GP3: Si5351 bus, timed by the PIO (as in the quick test). GP6/GP7: I²C1 for the slow parts.\n"
     "GP10–13: I²S to the codec (PIO). GP14/15: envelope PWM, center-aligned, H inverted for the P-FET.", [
        Part(PICO, "U5", "Pico 2", "Module:RaspberryPi_Pico_Common_THT", {
            "GPIO0": "KEY2_N", "GPIO1": "SPARE_GP1", "GPIO2": "SI_SDA", "GPIO3": "SI_SCL", "GPIO4": "CLK_MON",
            "GPIO5": "TX_SRC", "GPIO6": "I2C_SDA", "GPIO7": "I2C_SCL", "GPIO8": "PTT_N", "GPIO9": "KEY_N",
            "GPIO10": "I2S_BCK", "GPIO11": "I2S_LRCK", "GPIO12": "I2S_DIN", "GPIO13": "I2S_DOUT",
            "GPIO14": "ENV_PWM_HN", "GPIO15": "ENV_PWM_L", "GPIO16": "ENC_A", "GPIO17": "ENC_B",
            "GPIO18": "ENC_SW", "GPIO19": "AUDIO_PWM", "GPIO20": "TR", "GPIO21": "CODEC_SCKI",
            "GPIO22": "PA_EN_N", "GPIO26_ADC0": "MIC_ADC", "GPIO27_ADC1": "FWD", "GPIO28_ADC2": "REF",
            "RUN": "RUN", "3V3_EN": None, "VBUS": None, "VSYS": "VSYS", "3V3": "+3V3", "ADC_VREF": None,
            "AGND": "GND", "GND": "GND"}),
        Part("Switch:SW_Push", "SW1", "RESET", "Button_Switch_THT:SW_PUSH_6mm", {"1": "RUN", "2": "GND"}),
        TP("TP6", "SPARE_GP1"), TP("TP7", "+3V3"),
    ]),
    ("Pull-ups and safe defaults", "PA driver and QSE disabled until the firmware runs; mux on the Si5351.", [
        R("R3", "2.2k", "+3V3", "SI_SDA"), R("R4", "2.2k", "+3V3", "SI_SCL"),
        R("R5", "4.7k", "+3V3", "I2C_SDA"), R("R6", "4.7k", "+3V3", "I2C_SCL"),
        R("R7", "10k", "+3V3", "PA_EN_N"), R("R8", "100k", "TX_SRC", "GND"), R("R9", "100k", "TR", "GND"),
    ]),
    ("Port expander (0x20) and housekeeping ADC (0x48)", "ADS1115: PA current, input voltage, PA temperature, envelope.", [
        Part("Interface_Expansion:TCA9555PWR", "U6", "TCA9555PWR", "Package_SO:TSSOP-24_4.4x7.8mm_P0.65mm", {
            "VCC": "+3V3", "GND": "GND", "SCL": "I2C_SCL", "SDA": "I2C_SDA", "A0": "GND", "A1": "GND", "A2": "GND",
            "~{INT}": None, "P00": "QSE_EN_N", "P01": "LIM_SHDN", "P02": "BTN1_N", "P03": "BTN2_N",
            "P04": None, "P05": None, "P06": None, "P07": None, "P10": None, "P11": None, "P12": None, "P13": None,
            "P14": None, "P15": None, "P16": None, "P17": None}),
        C("C17", "100n", "+3V3", "GND"),
        Part("Analog_ADC:ADS1115IDGS", "U7", "ADS1115", "Package_SO:TSSOP-10_3x3mm_P0.5mm", {
            "VDD": "+3V3", "GND": "GND", "SCL": "I2C_SCL", "SDA": "I2C_SDA", "ADDR": "GND", "ALERT/RDY": None,
            "AIN0": "I_PA", "AIN1": "VIN_SENSE", "AIN2": "TEMP_PA", "AIN3": "VENV_SENSE"}),
        C("C18", "100n", "+3V3", "GND"),
    ]),
])

# --------------------------------------------------------------------------- synthesizer
synth = Sheet("Synthesizer", "synth.kicad_sch", "Si5351A with 25 MHz TCXO", [
    ("Si5351A", "CLK0 = 4·f RX LO, CLK1 = 4·f QSE LO (hybrid), CLK2 = f TX carrier (polar phase path).\n"
     "The TCXO drives XA through C21; Y1 is the crystal alternative (DNP).", [
        Part("Oscillator:Si5351A-B-GT", "U8", "Si5351A-B-GT", "Package_SO:MSOP-10_3x3mm_P0.5mm", {
            "VDD": "+3.3VA", "VDDO": "+3.3VA", "GND": "GND", "XA": "XA", "XB": "XB", "SCL": "SI_SCL", "SDA": "SI_SDA",
            "CLK0": "CLK0_RAW", "CLK1": "CLK1_RAW", "CLK2": "CLK2_RAW"}),
        C("C19", "100n", "+3.3VA", "GND"), C("C20", "1µ", "+3.3VA", "GND"),
        R("R10", "22", "CLK0_RAW", "CLK_RX"), R("R11", "22", "CLK1_RAW", "CLK_QSE"),
        R("R12", "22", "CLK2_RAW", "CLK_TX"), R("R13", "470", "CLK2_RAW", "CLK_MON"),
        TP("TP8", "CLK_RX"), TP("TP9", "CLK_QSE"), TP("TP10", "CLK_TX"),
    ]),
    ("Reference", "TCXO 25 MHz, ±0.5 ppm, clipped sine, 3.2 × 2.5 mm. Pin 1 is VC, EN or NC depending on the part:\n"
     "R15 pulls it high, which enables an EN type and pulls a VC type by a few ppm (calibrated out).\n"
     "Fit R16 to set VC to mid-supply.", [
        Part("Oscillator:ASE-xxxMHz", "X1", "TCXO 25MHz", "Oscillator:Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm",
             {"EN": "TCXO_VC", "GND": "GND", "OUT": "TCXO_OUT", "Vdd": "TCXO_VDD"}),
        R("R14", "10", "+3.3VA", "TCXO_VDD"), C("C22", "100n", "TCXO_VDD", "GND"),
        Part("power:PWR_FLAG", "#FLG06", "PWR_FLAG", "", {"1": "TCXO_VDD"}),
        R("R15", "10k", "TCXO_VDD", "TCXO_VC"), R("R16", "10k", "TCXO_VC", "GND", dnp=True),
        C("C21", "10n", "TCXO_OUT", "XA"),
        Part("Device:Crystal_GND24", "Y1", "25MHz", "Crystal:Crystal_SMD_3225-4Pin_3.2x2.5mm",
             {"1": "XA", "3": "XB", "G": "GND"}, dnp=True),
    ]),
])

# --------------------------------------------------------------------------- receiver
receiver = Sheet("Receiver", "receiver.kicad_sch", "Band-pass, Tayloe QSD, I/Q amplifiers", [
    ("Band-pass 20 m and protection", "Series LC (14.35 MHz) and shunt LC; broad, the 7th-order low-pass sits before it.\n"
     "BAV99 clamps what leaks through in TX.", [
        L("L2", "2.2µ", "RX_RF", "BPF1"), C("C23", "56p C0G", "BPF1", "BPF2"),
        L("L3", "220n", "BPF2", "GND"), C("C24", "560p C0G", "BPF2", "GND"),
        Part("Diode:BAV99", "D4", "BAV99", "Package_TO_SOT_SMD:SOT-23", {"1": "GND", "2": "GND", "3": "BPF2"}),
        C("C25", "100n", "BPF2", "QSD_IN"), R("R17", "10k", "QSD_IN", "VBIAS"),
    ]),
    ("Divider by 4: LO 0°/90°", "Johnson counter: S1S0 runs 00, 01, 11, 10, so B1 = 0°, B2 = 90°, B4 = 180°, B3 = 270°.", [
        *jk_divider("U10", "CLK_RX", "LO_RX0", "LO_RX1", "LO_RX1N"),
        C("C26", "100n", "+3.3VA", "GND"),
    ]),
    ("Tayloe QSD", "Sampling capacitors C0G 33 nF (baseband ≈ ±24 kHz). Second switch unused.", [
        Part("Analog_Switch:SN74CBT3253", "U9", "SN74CBT3253", "Package_SO:SOIC-16_3.9x9.9mm_P1.27mm", {
            "VCC": "+5VA", "GND": "GND", "1~{OE}": "GND", "2~{OE}": "+5VA", "S0": "LO_RX0", "S1": "LO_RX1",
            "1A": "QSD_IN", "1B1": "QSD_0", "1B2": "QSD_90", "1B3": "QSD_270", "1B4": "QSD_180",
            "2A": None, "2B1": None, "2B2": None, "2B3": None, "2B4": None}),
        C("C27", "100n", "+5VA", "GND"),
        C("C28", "33n C0G", "QSD_0", "VBIAS"), C("C29", "33n C0G", "QSD_90", "VBIAS"),
        C("C30", "33n C0G", "QSD_180", "VBIAS"), C("C31", "33n C0G", "QSD_270", "VBIAS"),
        R("R18", "10k", "+5VA", "VBIAS"), R("R19", "10k", "VBIAS", "GND"),
        C("C32", "10µ", "VBIAS", "GND", C1206), C("C33", "100n", "VBIAS", "GND"),
    ]),
    ("I/Q difference amplifiers, gain 100", "I = 0° − 180°, Q = 90° − 270°. AC-coupled into the codec (10 kΩ input).", [
        *opamp("osw:LT6231", "U11", "LT6231", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("I_P", "I_N", "I_AMP"), ("Q_P", "Q_N", "Q_AMP"), "+5VA"),
        C("C34", "100n", "+5VA", "GND"),
        R("R20", "4.7k", "QSD_0", "I_N"), R("R21", "4.7k", "QSD_180", "I_P"),
        R("R22", "470k", "I_AMP", "I_N"), C("C35", "15p C0G", "I_AMP", "I_N"), R("R23", "470k", "I_P", "VBIAS"),
        R("R24", "4.7k", "QSD_90", "Q_N"), R("R25", "4.7k", "QSD_270", "Q_P"),
        R("R26", "470k", "Q_AMP", "Q_N"), C("C36", "15p C0G", "Q_AMP", "Q_N"), R("R27", "470k", "Q_P", "VBIAS"),
        C("C37", "10µ", "I_AMP", "RX_I", C1206), C("C38", "10µ", "Q_AMP", "RX_Q", C1206),
        TP("TP11", "I_AMP"), TP("TP12", "Q_AMP"),
    ]),
])

# --------------------------------------------------------------------------- codec
codec = Sheet("Codec", "codec.kicad_sch", "PCM3060: 24-bit ADC (RX I/Q) and DAC (hybrid I/Q)", [
    ("PCM3060", "I²C control (MODE to DGND), address 0x46. ADC and DAC share SCKI, BCK and LRCK (96 kS/s);\n"
     "a 192 kS/s DAC needs separate DAC clocks (two more GPIOs, v0.2). DAC outputs differential: I± and Q±.", [
        Part("Audio:PCM3060", "U12", "PCM3060", "Package_SO:TSSOP-28_4.4x9.7mm_P0.65mm", {
            "V_{CC}": "+5VA", "V_{DD}": "+3.3VA", "AGND1": "GND", "AGND2": "GND", "DGND": "GND", "SGND": "GND",
            "V_{COM}": "VCOM", "V_{IN}L": "RX_I", "V_{IN}R": "RX_Q",
            "V_{OUT}L+": "DAC_IP", "V_{OUT}L-": "DAC_IN", "V_{OUT}R+": "DAC_QP", "V_{OUT}R-": "DAC_QN",
            "SCKI1": "CODEC_SCKI", "SCKI2": "CODEC_SCKI", "BCK1": "I2S_BCK", "BCK2": "I2S_BCK",
            "LRCK1": "I2S_LRCK", "LRCK2": "I2S_LRCK", "DIN": "I2S_DIN", "DOUT": "I2S_DOUT",
            "ZEROL": None, "ZEROR": None, "~{RST}": "CODEC_RST_N", "MODE": "GND", "~{MS}/AD/IFMD": "GND",
            "MC/SCL/FMT": "I2C_SCL", "MD/SDA/DEMP": "I2C_SDA"}),
        R("R28", "10k", "+3.3VA", "CODEC_RST_N"), C("C39", "100n", "CODEC_RST_N", "GND"),
        C("C40", "10µ", "VCOM", "GND", C1206), C("C41", "100n", "VCOM", "GND"),
        C("C42", "10µ", "+5VA", "GND", C1206), C("C43", "100n", "+5VA", "GND"),
        C("C44", "10µ", "+3.3VA", "GND", C1206), C("C45", "100n", "+3.3VA", "GND"),
    ]),
])

# --------------------------------------------------------------------------- hybrid option
hybrid = Sheet("Hybrid", "hybrid.kicad_sch", "Hybrid option: QSE phase path and limiter", [
    ("DAC filter and buffers", "PCM3060 wants ≥ 10 kΩ and ≤ 50 pF: 10 k + 220 p (72 kHz), then unity buffers.", [
        R("R29", "10k", "DAC_IP", "QF_IP"), C("C46", "220p C0G", "QF_IP", "GND"),
        R("R30", "10k", "DAC_IN", "QF_IN"), C("C47", "220p C0G", "QF_IN", "GND"),
        R("R31", "10k", "DAC_QP", "QF_QP"), C("C48", "220p C0G", "QF_QP", "GND"),
        R("R32", "10k", "DAC_QN", "QF_QN"), C("C49", "220p C0G", "QF_QN", "GND"),
        *opamp("Amplifier_Operational:TLV9062xD", "U13", "TLV9062", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("QF_IP", "QSE_IP", "QSE_IP"), ("QF_IN", "QSE_IN", "QSE_IN"), "+5VA"),
        *opamp("Amplifier_Operational:TLV9062xD", "U14", "TLV9062", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("QF_QP", "QSE_QP", "QSE_QP"), ("QF_QN", "QSE_QN", "QSE_QN"), "+5VA"),
        C("C50", "100n", "+5VA", "GND"), C("C51", "100n", "+5VA", "GND"),
    ]),
    ("QSE with its own LO", "B1 = I+, B2 = Q+, B4 = I−, B3 = Q− (same Gray order as the receiver).", [
        *jk_divider("U16", "CLK_QSE", "LO_QSE0", "LO_QSE1", "LO_QSE1N"),
        C("C52", "100n", "+3.3VA", "GND"),
        Part("Analog_Switch:SN74CBT3253", "U15", "SN74CBT3253", "Package_SO:SOIC-16_3.9x9.9mm_P1.27mm", {
            "VCC": "+5VA", "GND": "GND", "1~{OE}": "QSE_EN_N", "2~{OE}": "+5VA", "S0": "LO_QSE0", "S1": "LO_QSE1",
            "1A": "QSE_OUT", "1B1": "QSE_IP", "1B2": "QSE_QP", "1B3": "QSE_QN", "1B4": "QSE_IN",
            "2A": None, "2B1": None, "2B2": None, "2B3": None, "2B4": None}),
        C("C53", "100n", "+5VA", "GND"), R("R33", "10k", "+3V3", "QSE_EN_N"),
        TP("TP13", "QSE_OUT"),
    ]),
    ("Low-pass and limiter", "Keep the limiter input far from the PA: ≥ 63 dB isolation from the output at 5 W\n"
     "(docs/02 §4.10). SHDN high shuts the comparator down; R38 holds it low against the expander's internal\n"
     "100k pull-up, so the limiter runs from power-up. J3 (DNP) brings the QSE signal out for a linear PA.", [
        R("R34", "220", "QSE_OUT", "QSE_LP"), C("C54", "47p C0G", "QSE_LP", "GND"),
        C("C55", "100n", "QSE_LP", "LIM_IN"), R("R35", "10k", "LIM_IN", "LIM_REF"),
        R("R36", "10k", "+3.3VA", "LIM_REF"), R("R37", "10k", "LIM_REF", "GND"), C("C56", "100n", "LIM_REF", "GND"),
        Part("Comparator:TLV3501AIDBV", "U17", "TLV3501", "Package_TO_SOT_SMD:SOT-23-6", {
            "+": "LIM_IN", "-": "LIM_REF", "V+": "+3.3VA", "V-": "GND", "": "LIM_RAW", "SHDN": "LIM_SHDN"}),
        C("C57", "100n", "+3.3VA", "GND"), R("R38", "10k", "LIM_SHDN", "GND"), R("R39", "33", "LIM_RAW", "LIM_OUT"),
        C("C58", "100n", "QSE_LP", "LINPA_OUT", dnp=True),
        Part("Connector:Conn_Coaxial", "J3", "SMA linear PA", "Connector_Coaxial:SMA_Amphenol_132134_Vertical",
             {"1": "LINPA_OUT", "2": "GND"}, dnp=True),
        TP("TP14", "LIM_OUT"),
    ]),
])

# --------------------------------------------------------------------------- envelope
envelope = Sheet("Envelope", "envelope.kicad_sch", "Envelope modulator: synchronous buck 384 kHz, LC order 4", [
    ("Half bridge", "Center-aligned PWM from the Pico with dead time; P-FET on when ENV_PWM_HN is low.\n"
     "Pull resistors keep both FETs off while the Pico boots.", [
        Part("Driver_FET:TC4427xOA", "U20", "TC4427", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", {
            "V_{DD}": "+VIN", "GND": "GND", "IN_A": "ENV_PWM_HN", "IN_B": "ENV_PWM_L", "OUT_A": "GATE_H",
            "OUT_B": "GATE_L"}),
        C("C59", "1µ 25V", "+VIN", "GND"), C("C60", "100n", "+VIN", "GND"),
        R("R40", "100k", "+3V3", "ENV_PWM_HN"), R("R41", "100k", "ENV_PWM_L", "GND"),
        Part("Transistor_FET:IRLML9301", "Q4", "IRLML9301", "Package_TO_SOT_SMD:SOT-23", {"G": "GATE_H", "S": "+VIN", "D": "SW_ENV"}),
        Part("Transistor_FET:IRLML0030", "Q5", "IRLML0030", "Package_TO_SOT_SMD:SOT-23", {"G": "GATE_L", "S": "GND", "D": "SW_ENV"}),
        C("C61", "10µ 25V", "+VIN", "GND", C1206), TP("TP15", "SW_ENV"),
    ]),
    ("LC low-pass, Butterworth order 4, 40 kHz", "Designed for the PA's DC load of ≈ 24 Ω (5 W, 12 V). C0G or film:\n"
     "X7R would add distortion. The last capacitor (63 nF) is C63 plus C69 at the PA's RF choke (sheet PA);\n"
     "the choke adds to the last stage: include it in the simulation.", [
        L("L4", "150µ 1A", "SW_ENV", "ENV1", "Inductor_SMD:L_Bourns_SRR1260"),
        C("C62", "270n C0G/film", "ENV1", "GND", C1812),
        L("L5", "100µ 1A", "ENV1", "VENV_F", "Inductor_SMD:L_Bourns_SRR1260"),
        C("C63", "56n C0G", "VENV_F", "GND", C1206),
        R("R42", "0.1 1%", "VENV_F", "VENV", "Resistor_SMD:R_1206_3216Metric"),
        Part("Amplifier_Current:INA180A2", "U21", "INA180A2", "Package_TO_SOT_SMD:SOT-23-5", {
            "+": "VENV_F", "-": "VENV", "V+": "+3V3", "GND": "GND", "": "I_PA"}),
        C("C64", "100n", "+3V3", "GND"),
        R("R43", "47k", "VENV", "VENV_SENSE"), R("R44", "10k", "VENV_SENSE", "GND"), C("C65", "100n", "VENV_SENSE", "GND"),
        TP("TP16", "VENV"),
    ]),
])

# --------------------------------------------------------------------------- PA
pa = Sheet("PA", "pa.kicad_sch", "Class E PA: 3 × BS170, drive selector", [
    ("Drive", "U18 selects the phase source: Si5351 CLK2 (TX_SRC low, default) or the hybrid limiter.\n"
     "Six buffers of the 74ACT244 drive the three gates; PA_EN_N high disables them.", [
        Part("74xGxx:74LVC1G3157", "U18", "74LVC1G3157", "Package_TO_SOT_SMD:SOT-23-6",
             {"3": "CLK_TX", "1": "LIM_OUT", "4": "DRV_IN", "6": "TX_SRC"}, unit=1),
        Part("74xGxx:74LVC1G3157", "U18", "74LVC1G3157", "Package_TO_SOT_SMD:SOT-23-6",
             {"VCC": "+3.3VA", "GND": "GND"}, unit=2),
        C("C66", "100n", "+3.3VA", "GND"),
        Part("74xx:74AHCT244", "U19", "74ACT244", "Package_SO:SOIC-20W_7.5x12.8mm_P1.27mm", {
            "VCC": "+5V", "GND": "GND", "1OE": "PA_EN_N", "2OE": "PA_EN_N",
            "1A0": "DRV_IN", "1A1": "DRV_IN", "1A2": "DRV_IN", "1A3": "GND",
            "2A0": "DRV_IN", "2A1": "DRV_IN", "2A2": "DRV_IN", "2A3": "GND",
            "1Y0": "G1", "2Y0": "G1", "1Y1": "G2", "2Y1": "G2", "1Y2": "G3", "2Y2": "G3", "1Y3": None, "2Y3": None}),
        C("C67", "100n", "+5V", "GND"), C("C68", "10µ", "+5V", "GND", C1206),
        R("R45", "10k", "G1", "GND"), R("R46", "10k", "G2", "GND"), R("R47", "10k", "G3", "GND"),
    ]),
    ("Class E stage", "First-cut values for 5 W at 12 V, 14.2 MHz: R_E = 16.6 Ω, shunt C ≈ 124 pF incl. the FETs,\n"
     "series L includes the excess reactance and the L-match to 50 Ω. To be simulated and tuned on the bench.\n"
     "Drain peaks reach ≈ 3.6 × V_ENV: the firmware keeps V_ENV ≤ 14 V (BS170: 60 V). C69 is the RF bypass and\n"
     "part of the envelope filter's last capacitor.", [
        Part("Transistor_FET:BS170", "Q1", "BS170", "Package_TO_SOT_THT:TO-92_Inline", {"G": "G1", "D": "DRAIN", "S": "GND"}),
        Part("Transistor_FET:BS170", "Q2", "BS170", "Package_TO_SOT_THT:TO-92_Inline", {"G": "G2", "D": "DRAIN", "S": "GND"}),
        Part("Transistor_FET:BS170", "Q3", "BS170", "Package_TO_SOT_THT:TO-92_Inline", {"G": "G3", "D": "DRAIN", "S": "GND"}),
        L("L6", "15µ FT37-43 6t", "VENV", "DRAIN", T37), C("C69", "10n C0G", "VENV", "GND"),
        C("C70", "82p C0G 200V", "DRAIN", "GND", C1206),
        C("C71", "130p C0G 200V", "DRAIN", "PA_S", C1206),
        L("L7", "1.4µ T37-6 22t", "PA_S", "PA_OUT", T37),
        C("C72", "330p C0G 100V", "PA_OUT", "GND", C1206),
        Part("Sensor_Temperature:MCP9700Ax-ETT", "U22", "MCP9700A", "Package_TO_SOT_SMD:SOT-23",
             {"V_{DD}": "+3V3", "V_{OUT}": "TEMP_PA", "GND": "GND"}),
        C("C73", "100n", "+3V3", "GND"), TP("TP17", "DRAIN"), TP("TP18", "G1"),
    ]),
])

# --------------------------------------------------------------------------- RF out
rfout = Sheet("RF out", "rfout.kicad_sch", "T/R relay, low-pass, coupler, measurement tap", [
    ("T/R relay", "RX: antenna → low-pass → 11-12 → 22-21 → receiver. TX: PA → 14-11 → low-pass → antenna,\n"
     "receiver on the measurement tap (24-21) for the self-calibration.", [
        Part("Relay:Omron_G6K-2", "K1", "G6K-2P-Y 5VDC", "Relay_THT:Relay_DPDT_Omron_G6K-2P", {
            "A1": "+5V", "A2": "RELAY_N", "11": "LPF_IN", "12": "RX_PATH", "14": "PA_OUT",
            "21": "RX_RF", "22": "RX_PATH", "24": "TAP_ATT"}),
        Part("Diode:1N4148W", "D5", "1N4148W", "Diode_SMD:D_SOD-123", {"A": "RELAY_N", "K": "+5V"}),
        Part("Transistor_FET:BSS138", "Q6", "BSS138", "Package_TO_SOT_SMD:SOT-23", {"G": "TR", "S": "GND", "D": "RELAY_N"}),
    ]),
    ("Low-pass 7th order", "Chebyshev 0.1 dB, fc 17 MHz: 2nd harmonic −45 dB, 3rd −73 dB. T37-6 toroids, C0G 100 V.", [
        C("C74", "220p", "LPF_IN", "GND", C1206), L("L8", "0.67µ T37-6 15t", "LPF_IN", "LPF2", T37),
        C("C75", "390p", "LPF2", "GND", C1206), L("L9", "0.74µ T37-6 16t", "LPF2", "LPF3", T37),
        C("C76", "390p", "LPF3", "GND", C1206), L("L10", "0.67µ T37-6 15t", "LPF3", "LPF_OUT", T37),
        C("C77", "220p", "LPF_OUT", "GND", C1206),
    ]),
    ("Coupler (Bruene) and antenna", "T1 FT37-43: the line is the 1-turn primary, 10-turn secondary. Directivity is\n"
     "calibrated in firmware with a dummy load. ≈ 2 V forward at 5 W.", [
        Part("Device:Transformer_1P_1S", "T1", "FT37-43 1:10", "osw:T_Toroid_FT37_Coupler", {
            "AA": "LPF_OUT", "AB": "ANT", "SA": "CPL_A", "SB": "CPL_B"}),
        C("C78", "10p C0G 200V", "ANT", "CPL_V", C1206), C("C79", "180p C0G", "CPL_V", "GND"),
        R("R48", "24", "CPL_A", "CPL_V"), R("R49", "24", "CPL_B", "CPL_V"),
        Part("Diode:1N5711", "D6", "1N5711WS", "Diode_SMD:D_SOD-323", {"A": "CPL_A", "K": "FWD_DET"}),
        Part("Diode:1N5711", "D7", "1N5711WS", "Diode_SMD:D_SOD-323", {"A": "CPL_B", "K": "REF_DET"}),
        C("C80", "10n", "FWD_DET", "GND"), R("R50", "10k", "FWD_DET", "GND"), R("R51", "4.7k", "FWD_DET", "FWD"),
        C("C81", "10n", "REF_DET", "GND"), R("R52", "10k", "REF_DET", "GND"), R("R53", "4.7k", "REF_DET", "REF"),
        C("C82", "10n", "FWD", "GND"), C("C83", "10n", "REF", "GND"),
        Part("Connector:Conn_Coaxial", "J4", "BNC antenna", "Connector_Coaxial:BNC_Amphenol_B6252HB-NPP3G-50_Horizontal",
             {"1": "ANT", "2": "GND"}),
        R("R54", "100k", "ANT", "GND"),
    ]),
    ("Measurement tap", "≈ −60 dB from the antenna line (−28 dBm at the receiver at 5 W). Adjust on the bench.\n"
     "R55 dissipates ≈ 0.11 W at 5 W: 1206.", [
        R("R55", "2.2k", "ANT", "TAP1", "Resistor_SMD:R_1206_3216Metric"), R("R56", "51", "TAP1", "GND"),
        R("R57", "1k", "TAP1", "TAP_ATT"), R("R58", "51", "TAP_ATT", "GND"),
    ]),
])

# --------------------------------------------------------------------------- front panel
front = Sheet("Front", "front.kicad_sch", "Controls, audio, display connector", [
    ("Controls", "Encoder and two buttons; OLED (SSD1306, I²C) on J5. The full front panel follows in v0.2.", [
        Part("Device:RotaryEncoder_Switch", "SW2", "EC11E", "Rotary_Encoder:RotaryEncoder_Alps_EC11E-Switch_Vertical_H20mm",
             {"A": "ENC_A", "B": "ENC_B", "C": "GND", "S1": "ENC_SW", "S2": "GND"}),
        R("R59", "10k", "+3V3", "ENC_A"), R("R60", "10k", "+3V3", "ENC_B"), R("R61", "10k", "+3V3", "ENC_SW"),
        C("C84", "10n", "ENC_A", "GND"), C("C85", "10n", "ENC_B", "GND"),
        Part("Switch:SW_Push", "SW3", "BTN1", "Button_Switch_THT:SW_PUSH_6mm", {"1": "BTN1_N", "2": "GND"}),
        Part("Switch:SW_Push", "SW4", "BTN2", "Button_Switch_THT:SW_PUSH_6mm", {"1": "BTN2_N", "2": "GND"}),
        Part("Connector_Generic:Conn_01x04", "J5", "OLED I2C", "Connector_PinHeader_2.54mm:PinHeader_1x04_P2.54mm_Vertical",
             {"1": "GND", "2": "+3V3", "3": "I2C_SCL", "4": "I2C_SDA"}),
    ]),
    ("Microphone and PTT, key", "Electret with bias; gain ≈ 23 into the Pico ADC (oversampled). Ring = PTT.", [
        Part("Connector_Audio:AudioJack3", "J6", "MIC", "Connector_Audio:Jack_3.5mm_CUI_SJ1-3523N_Horizontal",
             {"T": "MIC_RAW", "R": "PTT_N", "S": "GND"}),
        R("R62", "100", "+3.3VA", "MIC_VCC"), C("C86", "10µ", "MIC_VCC", "GND", C1206), R("R63", "2.2k", "MIC_VCC", "MIC_RAW"),
        C("C87", "1µ", "MIC_RAW", "MIC_AC"), R("R64", "100k", "MIC_AC", "VMID"),
        R("R65", "10k", "+3.3VA", "VMID"), R("R66", "10k", "VMID", "GND"), C("C88", "10µ", "VMID", "GND", C1206),
        R("R67", "22k", "MIC_AMP", "MIC_FB"), R("R68", "1k", "MIC_FB", "MIC_FBC"), C("C89", "10µ", "MIC_FBC", "GND", C1206),
        R("R69", "1k", "MIC_AMP", "MIC_ADC"), C("C90", "10n", "MIC_ADC", "GND"),
        R("R70", "10k", "+3V3", "PTT_N"),
        Part("Connector_Audio:AudioJack3", "J7", "KEY", "Connector_Audio:Jack_3.5mm_CUI_SJ1-3523N_Horizontal",
             {"T": "KEY_N", "R": "KEY2_N", "S": "GND"}),
        R("R71", "10k", "+3V3", "KEY_N"), R("R72", "10k", "+3V3", "KEY2_N"),
    ]),
    ("Headphones", "PWM audio from the Pico through a 2-pole RC (16 kHz) and a buffer.", [
        *opamp("Amplifier_Operational:TLV9062xD", "U23", "TLV9062", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm",
               ("MIC_AC", "MIC_FB", "MIC_AMP"), ("AF_FILT", "AF_OUT", "AF_OUT"), "+3.3VA"),
        C("C91", "100n", "+3.3VA", "GND"),
        R("R73", "1k", "AUDIO_PWM", "AF1"), C("C92", "10n", "AF1", "GND"),
        R("R74", "1k", "AF1", "AF_FILT"), C("C93", "10n", "AF_FILT", "GND"),
        CP("C94", "47µ", "AF_OUT", "AF_AC", "Capacitor_SMD:CP_Elec_5x5.4"), R("R75", "33", "AF_AC", "PHONES"),
        Part("Connector_Audio:AudioJack3", "J8", "PHONES", "Connector_Audio:Jack_3.5mm_CUI_SJ1-3523N_Horizontal",
             {"T": "PHONES", "R": "PHONES", "S": "GND"}),
    ]),
    ("Mechanical", "Mounting holes on GND (case ground).", [
        Part("Mechanical:MountingHole_Pad", "H1", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H2", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H3", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
        Part("Mechanical:MountingHole_Pad", "H4", "M3", "MountingHole:MountingHole_3.2mm_M3_Pad", {"1": "GND"}),
    ]),
])

SHEETS = [power, mcu, synth, receiver, codec, hybrid, envelope, pa, rfout, front]
