"""Symbols of the project library (hardware/lib/osw.kicad_sym) that were added after the first draft.

    python3 symbols.py      # adds or replaces them in osw.kicad_sym (run in the KiCad container)

The first symbols of the library (Pico 2, LT6231, TCXO, +VIN) came with the first draft of 3 December 2026 (gen.py, in
the git history until 27 December 2026). These came with the front extensions of 5 December 2026; the KiCad library has
neither part nor the two rails.

- LM4871: TI 3 W class AB audio amplifier with bridged outputs, shutdown input active high: 1 SHUTDOWN, 2 BYPASS,
  3 +IN, 4 -IN, 5 VO1, 6 VDD, 7 GND, 8 VO2 (TI datasheet SNAS002F, figure 1).
- TCA4307: TI hot-swap I2C buffer with stuck-bus recovery: 1 EN, 2 SCLOUT, 3 SCLIN, 4 GND, 5 READY, 6 SDAIN,
  7 SDAOUT, 8 VCC (TI datasheet SCPS270B, figure 4-1). IN side on the left, the card (OUT) side on the right.

Both are boxes made from the eight-pin symbol of Memory_EEPROM:24LC02 (box8).
- TBD62083A (7 December 2026): Toshiba's eight DMOS sink drivers with clamp diodes, the relay driver U205. TI
  discontinued the ULN2803A in SOIC-18 (PDN 20220914000); the TBD62083AFWG has its pins and package: 1-8 I1-I8,
  9 GND, 10 COMMON, 11-18 O8-O1 (Toshiba datasheet, pin explanations). Copied from Transistor_Array:ULN2803A,
  pins and drawing unchanged (COMMON keeps the name COM).
- +5VF, +3V3F: power symbols of the front rails (display and loudspeaker), copied from power:+5V and power:+3V3.
- TCXO_4pin (of the first draft): its OUT pin becomes passive (it was shared by X301 and an option X302 once; two
  output pins on one net would be an ERC error).
- LM63610 (10 December 2026): TI LM63610-Q1 synchronous buck (1 A; the LM63615-Q1 has the same pins, 1.5 A), the
  front supply U107. HTSSOP-16 (PWP) with exposed pad: 1, 2 SW, 3 CBOOT, 4 VCC, 5 RT, 6 VSEL, 7 SYNC/MODE,
  8 RESET, 9 FB, 10 AGND, 11 EN, 12, 13 VIN, 14 NC, 15, 16 PGND, 17 exposed pad (TI datasheet, pin functions).
  Inputs left, switch node and outputs right, grounds at the bottom. Pins 13, 2, 16 and the pad are hidden and
  passive, stacked on 12, 1 and 15; NC is hidden as no_connect.
- EPC2052 (21 December 2026, board v0.3): EPC 100 V GaN transistor of the class E stages, nine solder bumps: 1 gate,
  4-6 drain, 2, 3 and 7-9 source (EPC data sheet, land pattern). Drawn from Transistor_FET:EPC2035. The source bumps
  next to the gate and the drain, 2 and 3, have a pin of their own, SK (3 stacked on 2, since 23 December 2026): the
  gate driver returns there on a net of its own (Kelvin source), which meets ground only inside the die; the drain
  current returns through 7-9.
- UCC27282 (21 December 2026, board v0.3): TI half-bridge driver of the envelope converter, bootstrap diode on chip,
  SOIC-8 (D): 1 VDD, 2 HB, 3 HO, 4 HS, 5 HI, 6 LI, 7 VSS, 8 LO (TI data sheet SNVSAQ5B, table 5-1). Inputs left, the
  outputs right.
- TCA9555PWR_ID (27 December 2026): Interface_Expansion:TCA9555PWR with P00, P01 and P15 as inputs. On U203 they are
  the board ID and never outputs; a bidirectional pin tied to GND would be an ERC warning.
"""
import copy
from pathlib import Path

import kisch as k
from kisch import Q

LIB = Path(__file__).resolve().parents[2] / "lib" / "osw.kicad_sym"


def prop(sym, name, value):
    for p in k.find(sym, "property"):
        if p[1] == name:
            p[2] = Q(value)
            return
    raise KeyError(name)


def rename(sym, new):
    old = str(sym[1])
    sym[1] = Q(new)
    for s in k.find(sym, "symbol"):
        s[1] = Q(new + s[1][len(old):])


def box8(name, pins, footprint, datasheet, description, keywords, fp_filter):
    """Eight-pin box built on the symbol of Memory_EEPROM:24LC02, widened for long pin names. pins maps the pin
    positions of the 24LC02 (1-3 left from the top, 5-7 right from the top, 8 top, 4 bottom) to (number, name,
    electrical type)."""
    s = copy.deepcopy(k.flat_symbol("Memory_EEPROM:24LC02"))
    rename(s, name)
    for sub in k.find(s, "symbol"):
        for p in k.find(sub, "pin"):
            n, nm, typ = pins[str(k.first(p, "number")[1])]
            k.first(p, "number")[1] = Q(n)
            k.first(p, "name")[1] = Q(nm)
            p[1] = typ
            at = k.first(p, "at")
            if abs(float(at[1])) > 1:
                at[1] = 12.7 if float(at[1]) > 0 else -12.7
            else:
                at[2] = 10.16 if float(at[2]) > 0 else -10.16
        for r in k.find(sub, "rectangle"):
            k.first(r, "start")[1:3] = [-10.16, 7.62]
            k.first(r, "end")[1:3] = [10.16, -7.62]
    for p in k.find(s, "property"):
        if p[1] in ("Reference", "Value"):
            k.first(p, "at")[1:3] = [-10.16, 8.89] if p[1] == "Reference" else [2.54, 8.89]
    prop(s, "Value", name)
    prop(s, "Footprint", footprint)
    prop(s, "Datasheet", datasheet)
    prop(s, "Description", description)
    for kw in k.find(s, "property"):
        if kw[1] == "ki_keywords":
            kw[2] = Q(keywords)
        elif kw[1] == "ki_fp_filters":
            kw[2] = Q(fp_filter)
    return s


def lm4871():
    """Inputs left (- on top, + below it, SHUTDOWN), outputs right (VO1, VO2, BYPASS), VDD top, GND bottom."""
    return box8("LM4871", {
        "1": ("4", "-", "input"), "2": ("3", "+", "input"), "3": ("1", "SHUTDOWN", "input"),
        "5": ("5", "VO1", "output"), "6": ("8", "VO2", "output"), "7": ("2", "BYPASS", "passive"),
        "8": ("6", "VDD", "power_in"), "4": ("7", "GND", "power_in")},
        "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm", "https://www.ti.com/lit/ds/symlink/lm4871.pdf",
        "3 W class AB audio amplifier, bridged outputs (BTL), SHUTDOWN active high, SOIC-8",
        "audio amplifier BTL class AB", "SOIC*3.9x4.9mm*P1.27mm*")


def tca4307():
    """IN side left, OUT side right."""
    return box8("TCA4307", {
        "1": ("6", "SDAIN", "bidirectional"), "2": ("3", "SCLIN", "bidirectional"), "3": ("1", "EN", "input"),
        "5": ("7", "SDAOUT", "bidirectional"), "6": ("2", "SCLOUT", "bidirectional"),
        "7": ("5", "READY", "open_collector"), "8": ("8", "VCC", "power_in"), "4": ("4", "GND", "power_in")},
        "Package_SO:VSSOP-8_3x3mm_P0.65mm", "https://www.ti.com/lit/ds/symlink/tca4307.pdf",
        "Hot-swappable I2C buffer with stuck-bus recovery, VSSOP-8 (DGK)", "I2C buffer hot swap bus recovery",
        "VSSOP*3x3mm*P0.65mm*")


def tbd62083a():
    """The ULN2803A symbol under the new name, with Toshiba's datasheet and description."""
    s = copy.deepcopy(k.flat_symbol("Transistor_Array:ULN2803A"))
    rename(s, "TBD62083A")
    prop(s, "Value", "TBD62083A")
    prop(s, "Datasheet", "https://toshiba.semicon-storage.com/info/docget.jsp?did=29893&prodName=TBD62083AFWG")
    prop(s, "Description", "8-channel DMOS sink driver with clamp diodes, 50 V 0.5 A, inputs from 2.5 V, "
                           "pins as ULN2803A, SOP18/DIP18")
    for kw in k.find(s, "property"):
        if kw[1] == "ki_keywords":
            kw[2] = Q("DMOS transistor array sink driver relay")
    return s


def lm63610():
    """A box of its own, drawn with the pins and properties of Memory_EEPROM:24LC02 as templates."""
    s = copy.deepcopy(k.flat_symbol("Memory_EEPROM:24LC02"))
    rename(s, "LM63610")
    sub = k.find(s, "symbol")[0]
    tpl = copy.deepcopy(k.find(sub, "pin")[0])
    sub[:] = [x for x in sub if not (isinstance(x, list) and x[0] == "pin")]
    for r in k.find(sub, "rectangle"):
        k.first(r, "start")[1:3] = [-12.7, 7.62]
        k.first(r, "end")[1:3] = [12.7, -7.62]
    pins = [  # number, name, type, x, y, angle, hidden
        ("12", "VIN", "power_in", -15.24, 5.08, 0, False), ("13", "VIN", "passive", -15.24, 5.08, 0, True),
        ("11", "EN", "input", -15.24, 2.54, 0, False), ("7", "SYNC/MODE", "input", -15.24, 0, 0, False),
        ("5", "RT", "passive", -15.24, -2.54, 0, False), ("6", "VSEL", "input", -15.24, -5.08, 0, False),
        ("1", "SW", "output", 15.24, 5.08, 180, False), ("2", "SW", "passive", 15.24, 5.08, 180, True),
        ("3", "CBOOT", "passive", 15.24, 2.54, 180, False), ("4", "VCC", "power_out", 15.24, 0, 180, False),
        ("9", "FB", "input", 15.24, -2.54, 180, False), ("8", "~{RESET}", "open_collector", 15.24, -5.08, 180, False),
        ("10", "AGND", "power_in", -2.54, -10.16, 90, False), ("15", "PGND", "power_in", 2.54, -10.16, 90, False),
        ("16", "PGND", "passive", 2.54, -10.16, 90, True), ("17", "EP", "passive", 2.54, -10.16, 90, True),
        ("14", "NC", "no_connect", 0, -10.16, 90, True)]
    for num, name, typ, x, y, angle, hidden in pins:
        p = copy.deepcopy(tpl)
        p[1] = typ
        k.first(p, "at")[1:4] = [x, y, angle]
        k.first(p, "name")[1] = Q(name)
        k.first(p, "number")[1] = Q(num)
        if hidden:
            p.insert(p.index(k.first(p, "length")) + 1, ["hide", "yes"])
        sub.append(p)
    for p in k.find(s, "property"):
        if p[1] in ("Reference", "Value"):
            k.first(p, "at")[1:3] = [-12.7, 8.89] if p[1] == "Reference" else [2.54, 8.89]
    prop(s, "Value", "LM63610")
    prop(s, "Footprint", "Package_SO:HTSSOP-16-1EP_4.4x5mm_P0.65mm_EP3.4x5mm_Mask2.46x2.31mm")
    prop(s, "Datasheet", "https://www.ti.com/product/LM63610-Q1")
    prop(s, "Description", "Synchronous buck converter, 3.5-36 V in, 1 A, fixed 5 V with VSEL on VCC, SYNC/MODE "
                           "takes an external clock (forced PWM), HTSSOP-16 with exposed pad (LM63615-Q1: 1.5 A)")
    for kw in k.find(s, "property"):
        if kw[1] == "ki_keywords":
            kw[2] = Q("buck step-down regulator synchronous automotive")
        elif kw[1] == "ki_fp_filters":
            kw[2] = Q("HTSSOP*4.4x5mm*P0.65mm*")
    return s


def _pin(tpl, num, name, typ, x, y, angle, hidden=False):
    """A pin copied from the template tpl."""
    p = copy.deepcopy(tpl)
    p[1] = typ
    k.first(p, "at")[1:4] = [x, y, angle]
    k.first(p, "name")[1] = Q(name)
    k.first(p, "number")[1] = Q(num)
    if hidden:
        p.insert(p.index(k.first(p, "length")) + 1, ["hide", "yes"])
    return p


def _texts(s, keywords, fp_filter):
    for p in k.find(s, "property"):
        if p[1] == "ki_keywords":
            p[2] = Q(keywords)
        elif p[1] == "ki_fp_filters":
            p[2] = Q(fp_filter)


def epc2052():
    """The enhancement-mode symbol of the KiCad library with the bumps of the EPC2052: the drain bumps stacked on one
    pin, the source bumps 7-9 on another, the Kelvin source SK (bumps 2 and 3) as a pin of its own to the left of the
    source."""
    s = copy.deepcopy(k.flat_symbol("Transistor_FET:EPC2035"))
    rename(s, "EPC2052")
    drawing, sub = k.find(s, "symbol")
    tpl = copy.deepcopy(k.find(sub, "pin")[0])
    sub[:] = [x for x in sub if not (isinstance(x, list) and x[0] == "pin")]
    line = copy.deepcopy(k.find(drawing, "polyline")[0])
    k.first(line, "pts")[1:] = [["xy", 0, -2.54], ["xy", 0, -1.27]]       # from the source to the Kelvin pin
    drawing.append(line)
    for pin in (("1", "G", "input", -5.08, 0, 0), ("2", "SK", "passive", 0, -5.08, 90),
                ("4", "D", "passive", 2.54, 5.08, 270), ("5", "D", "passive", 2.54, 5.08, 270, True),
                ("6", "D", "passive", 2.54, 5.08, 270, True), ("3", "SK", "passive", 0, -5.08, 90, True),
                ("7", "S", "passive", 2.54, -5.08, 90), ("8", "S", "passive", 2.54, -5.08, 90, True),
                ("9", "S", "passive", 2.54, -5.08, 90, True)):
        sub.append(_pin(tpl, *pin))
    prop(s, "Value", "EPC2052")
    prop(s, "Footprint", "osw:EPC2052")
    prop(s, "Datasheet", "https://epc-co.com/epc/Portals/0/epc/documents/datasheets/EPC2052_datasheet.pdf")
    prop(s, "Description", "100 V enhancement-mode GaN transistor, 13.5 mOhm, 8.2 A, die of 1.5 x 1.5 mm with nine "
                           "solder bumps, bumps 2 and 3 as the Kelvin source")
    _texts(s, "GaN HEMT enhancement Kelvin source", "EPC2052*")
    return s


def ucc27282():
    """A box of its own, drawn with the pins and properties of Memory_EEPROM:24LC02 as templates: HI and LI left; HB,
    HO, HS and LO right; VDD on top, VSS at the bottom."""
    s = copy.deepcopy(k.flat_symbol("Memory_EEPROM:24LC02"))
    rename(s, "UCC27282")
    sub = k.find(s, "symbol")[0]
    tpl = copy.deepcopy(k.find(sub, "pin")[0])
    sub[:] = [x for x in sub if not (isinstance(x, list) and x[0] == "pin")]
    for r in k.find(sub, "rectangle"):
        k.first(r, "start")[1:3] = [-7.62, 7.62]
        k.first(r, "end")[1:3] = [7.62, -7.62]
    for pin in (("1", "VDD", "power_in", 0, 10.16, 270), ("7", "VSS", "power_in", 0, -10.16, 90),
                ("5", "HI", "input", -10.16, 2.54, 0), ("6", "LI", "input", -10.16, -2.54, 0),
                ("2", "HB", "passive", 10.16, 5.08, 180), ("3", "HO", "output", 10.16, 2.54, 180),
                ("4", "HS", "passive", 10.16, 0, 180), ("8", "LO", "output", 10.16, -5.08, 180)):
        sub.append(_pin(tpl, *pin))
    for p in k.find(s, "property"):
        if p[1] in ("Reference", "Value"):
            k.first(p, "at")[1:3] = [-7.62, 8.89] if p[1] == "Reference" else [2.54, 8.89]
    prop(s, "Value", "UCC27282")
    prop(s, "Footprint", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm")
    prop(s, "Datasheet", "https://www.ti.com/lit/ds/symlink/ucc27282.pdf")
    prop(s, "Description", "Half-bridge gate driver, 3 A, supply 5.5-16 V, boot 120 V, bootstrap diode on chip, input "
                           "interlock, SOIC-8")
    _texts(s, "half-bridge gate driver bootstrap", "SOIC*3.9x4.9mm*P1.27mm*")
    return s


def tca9555_id():
    """TCA9555PWR whose three spare pins are inputs, for the board ID."""
    s = copy.deepcopy(k.flat_symbol("Interface_Expansion:TCA9555PWR"))
    rename(s, "TCA9555PWR_ID")
    prop(s, "Value", "TCA9555PWR_ID")
    todo = {"P00", "P01", "P15"}
    for sub in k.find(s, "symbol"):
        for p in k.find(sub, "pin"):
            if str(k.first(p, "name")[1]) in todo:
                p[1] = "input"
                todo.discard(str(k.first(p, "name")[1]))
    if todo:
        raise KeyError(f"TCA9555PWR: no pins {sorted(todo)}")
    return s


def rail(base, name, text):
    """Power symbol `name` copied from power:`base`; KiCad names the net after the value."""
    s = copy.deepcopy(k.flat_symbol(f"power:{base}"))
    rename(s, name)
    for sub in k.find(s, "symbol"):
        for p in k.find(sub, "pin"):
            k.first(p, "name")[1] = Q(name)
    prop(s, "Value", name)
    prop(s, "Description", f"Power symbol: {text}")
    return s


def extra_symbols():
    return [lm4871(), tca4307(), tbd62083a(), lm63610(), epc2052(), ucc27282(),
            rail("+5V", "+5VF", "front 5 V (display, loudspeaker amplifier)"),
            rail("+3V3", "+3V3F", "front 3.3 V (display)"), tca9555_id()]


def tcxo_out_passive(doc):
    """OUT of TCXO_4pin as a passive pin (see above)."""
    for sym in doc:
        if isinstance(sym, list) and sym[:2] == ["symbol", Q("TCXO_4pin")]:
            for sub in k.find(sym, "symbol"):
                for p in k.find(sub, "pin"):
                    if str(k.first(p, "name")[1]) == "OUT":
                        p[1] = "passive"
                        return
    raise KeyError("TCXO_4pin OUT")


def main():
    doc = k.parse(LIB.read_text(encoding="utf-8"))
    for sym in extra_symbols():
        doc = [x for x in doc if not (isinstance(x, list) and x[:2] == ["symbol", sym[1]])]
        doc.append(sym)
    tcxo_out_passive(doc)
    LIB.write_text(k.dump(doc) + "\n", encoding="utf-8", newline="\n")
    print("symbols:", ", ".join(str(s[1]) for s in extra_symbols()))


if __name__ == "__main__":
    main()
