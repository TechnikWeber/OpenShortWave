"""Create the first draft of hardware/: project library, footprints and the KiCad 10 project of dev board v0.1.

The KiCad files are the source from now on. This script refuses to overwrite them unless given --force,
which discards every edit made in KiCad.
"""
import json, shutil, subprocess, sys, uuid
from pathlib import Path
import kisch as k
from kisch import Q, uid, G

HW = Path(__file__).resolve().parents[2]
LIB = HW / "lib"
PRJ = HW / "osw-devboard"
if (PRJ.exists() or (LIB / "osw.kicad_sym").exists()) and "--force" not in sys.argv:
    sys.exit(f"{PRJ} exists and is the source now; --force would discard edits made in KiCad.")
NAME = "osw-devboard"
DATE = "2026-12-03"


def prop(sym, name, value):
    for p in k.find(sym, "property"):
        if p[1] == name:
            p[2] = Q(value)
            return
    raise KeyError(name)


def make_symbol_lib():
    pico = k.flat_symbol("MCU_Module:RaspberryPi_Pico")
    pico[1] = Q("RaspberryPi_Pico_2")
    for s in k.find(pico, "symbol"):
        s[1] = Q("RaspberryPi_Pico_2" + s[1][len("RaspberryPi_Pico"):])
    prop(pico, "Value", "RaspberryPi_Pico_2")
    prop(pico, "Footprint", "Module:RaspberryPi_Pico_Common_THT")
    prop(pico, "Datasheet", "https://datasheets.raspberrypi.com/pico/pico-2-datasheet.pdf")
    prop(pico, "Description", "Raspberry Pi Pico 2 (RP2350), same pinout as the Pico; copied from MCU_Module:RaspberryPi_Pico")
    # the stock symbol types the ground pins as power outputs, which clashes with PWR_FLAG; they are inputs here
    for s_ in k.find(pico, "symbol"):
        for p_ in k.find(s_, "pin"):
            if str(k.first(p_, "name")[1]) in ("GND", "AGND"):
                p_[1] = "power_in"
    op = k.flat_symbol("Amplifier_Operational:LM358")
    old = str(op[1])
    op[1] = Q("LT6231")
    for s in k.find(op, "symbol"):
        s[1] = Q("LT6231" + s[1][len(old):])
    prop(op, "Value", "LT6231")
    prop(op, "Footprint", "Package_SO:SOIC-8_3.9x4.9mm_P1.27mm")
    prop(op, "Datasheet", "https://www.analog.com/media/en/technical-documentation/data-sheets/623012fb.pdf")
    prop(op, "Description", "Dual 215 MHz rail-to-rail output op-amp, 1.1 nV/sqrt(Hz), standard dual pinout (from LM358)")
    vin = k.flat_symbol("power:+12V")
    vin[1] = Q("+VIN")
    for s in k.find(vin, "symbol"):
        s[1] = Q("+VIN" + s[1][len("+12V"):])
    prop(vin, "Value", "+VIN")
    prop(vin, "Description", "Power symbol: protected input supply 9–16 V")
    tcxo = k.flat_symbol("Oscillator:ASE-xxxMHz")
    tcxo[1] = Q("TCXO_4pin")
    for s_ in k.find(tcxo, "symbol"):
        s_[1] = Q("TCXO_4pin" + s_[1][len("ASE-xxxMHz"):])
        for p_ in k.find(s_, "pin"):
            nm = k.first(p_, "name")
            if str(nm[1]) == "EN":
                nm[1] = Q("VC")
                p_[1] = "passive"
            elif str(nm[1]) == "Vdd":
                nm[1] = Q("VDD")
    prop(tcxo, "Value", "TCXO_4pin")
    prop(tcxo, "Footprint", "Oscillator:Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm")
    prop(tcxo, "Datasheet", "https://ecsxtal.com/store/pdf/ECS-TXO-3225.pdf")
    prop(tcxo, "Description", "TCXO in a 4-pad 3.2 x 2.5 mm package: 1 N/C or VC, 2 GND, 3 output, 4 VDD "
                              "(copied from Oscillator:ASE-xxxMHz)")
    doc = ["kicad_symbol_lib", ["version", 20251024], ["generator", Q("kicad_symbol_editor")],
           ["generator_version", Q("10.0")], pico, op, tcxo, vin]
    LIB.mkdir(parents=True, exist_ok=True)
    (LIB / "osw.kicad_sym").write_text(k.dump(doc) + "\n", encoding="utf-8")


def fp_text(kind, text, x, y, layer):
    return ["property", Q(kind), Q(text), ["at", x, y, 0], ["layer", Q(layer)], ["uuid", uid()],
            ["effects", ["font", ["size", 1, 1], ["thickness", 0.15]]]]


def circle(r, layer, width):
    return ["fp_circle", ["center", 0, 0], ["end", r, 0], ["stroke", ["width", width], ["type", "solid"]],
            ["fill", "no"], ["layer", Q(layer)], ["uuid", uid()]]


def pad(num, x, y, size=1.8, drill=1.0):
    return ["pad", Q(num), "thru_hole", "circle", ["at", x, y], ["size", size, size], ["drill", drill],
            ["layers", Q("*.Cu"), Q("*.Mask")], ["remove_unused_layers", "no"], ["uuid", uid()]]


def make_footprints():
    d = LIB / "osw.pretty"
    d.mkdir(parents=True, exist_ok=True)
    fps = {
        "L_Toroid_T37_Horizontal": ("Toroid T37 (9.5 mm) lying flat, winding ends on opposite sides",
                                    "toroid T37 inductor", 4.9, [("1", -6.35, 0), ("2", 6.35, 0)]),
        "T_Toroid_FT37_Coupler": ("Toroid FT37 lying flat: line through the core as the 1-turn primary (1-2), "
                                  "secondary winding (3-4)", "toroid FT37 transformer coupler", 4.9,
                                  [("1", -7.62, 0), ("2", 7.62, 0), ("3", -2.54, 6.35), ("4", 2.54, 6.35)]),
    }
    for name, (descr, tags, r, pads) in fps.items():
        doc = ["footprint", Q(name), ["version", 20260206], ["generator", Q("pcbnew")], ["generator_version", Q("10.0")],
               ["layer", Q("F.Cu")], ["descr", Q(descr)], ["tags", Q(tags)],
               fp_text("Reference", "REF**", 0, -r - 2.5, "F.SilkS"), fp_text("Value", name, 0, r + 4.5, "F.Fab"),
               ["attr", "through_hole"],
               circle(r, "F.SilkS", 0.12), circle(2.3, "F.SilkS", 0.12), circle(r, "F.Fab", 0.1),
               circle(r + 0.6 if len(pads) == 2 else r + 3.0, "F.CrtYd", 0.05)]
        doc[-1] = circle(max(r + 0.6, max(abs(x) + 1.5 for _, x, _ in pads), max(abs(y) + 1.5 for *_, y in pads)), "F.CrtYd", 0.05)
        doc += [pad(n, x, y) for n, x, y in pads]
        doc.append(["embedded_fonts", "no"])
        (d / f"{name}.kicad_mod").write_text(k.dump(doc) + "\n", encoding="utf-8")


make_symbol_lib()
make_footprints()
k.EXTRA_LIBS["osw"] = LIB / "osw.kicad_sym"
k.FP_EXTRA["osw"] = LIB / "osw.pretty"

import build as b
from design import SHEETS

# footprints exist?
missing = sorted({p.fp for s in SHEETS for p in s.parts() if p.fp and not k.footprint_exists(p.fp)})
if missing:
    sys.exit(f"missing footprints: {missing}")
refs = {}
for s in SHEETS:
    for p in s.parts():
        refs.setdefault((p.ref, p.unit), s.name)
dups = [r for r in refs if sum(1 for s in SHEETS for p in s.parts() if (p.ref, p.unit) == r) > 1]
if dups:
    sys.exit(f"duplicate references: {dups}")

use = {}
for s in SHEETS:
    for n in s.nets():
        use.setdefault(n, set()).add(s.name)
hier = {n for n, ss in use.items() if len(ss) > 1}
single = sorted(n for s in SHEETS for n in s.nets()
                if sum(1 for p in s.parts() for v in p.net.values() if v == n) < 2 and n not in hier)
if single:
    print("WARNING nets with one connection:", single)

if PRJ.exists():
    shutil.rmtree(PRJ)
PRJ.mkdir(parents=True)
root_uuid = str(uuid.uuid4())
pwr_counter = [0]
sheet_pins = {}
for i, s in enumerate(SHEETS, 2):
    em = b.Emitter(NAME, root_uuid)
    em.pwr = pwr_counter[0]
    paper, items = b.emit_sheet(em, s, hier, f"/{root_uuid}/{s.uuid}", None)
    pwr_counter[0] = em.pwr
    tb = b.title_block(s.title, "0.1-draft", DATE,
                       ["DRAFT, not reviewed: values are first cuts (hardware/README.md)",
                        "Generated as a starting point; edit in KiCad from now on"])
    b.write_sch(PRJ / s.file, s.uuid, paper, items, em, tb)
    sheet_pins[s.name] = sorted(n for n in s.nets() if n in hier)
    print(f"{s.file:18s} {paper}  parts {len(s.parts()):3d}  hierarchical {len(sheet_pins[s.name]):2d}")

# ---------------------------------------------------------------- root sheet
em = b.Emitter(NAME, root_uuid)
items = [b.note("OpenShortWave development board v0.1", 15.24, 15.24, 3.0, True),
         b.note("DRAFT of 3 December 2026, not reviewed and not for ordering. Polar transmitter (Si5351 phase path, "
                "envelope buck, class E PA)\nwith the hybrid option (codec DAC, QSE, limiter), Tayloe receiver and "
                "24-bit codec around a Raspberry Pi Pico 2.\nSheet pins and the labels next to them connect the sheets; "
                "power rails are global. Values are first cuts: see hardware/README.md.", 15.24, 21.0)]
x0, y0, colw, sw = 25.4, 45.72, 99.06, 45.72
col, y, row_h = 0, y0, 0.0
for s in SHEETS:
    pins = sheet_pins[s.name]
    left, right = pins[: (len(pins) + 1) // 2], pins[(len(pins) + 1) // 2:]
    h = max(len(left), len(right), 2) * G + 2 * G
    sx = x0 + col * colw + 25.4
    sheet = ["sheet", ["at", sx, y], ["size", sw, h], ["exclude_from_sim", "no"], ["in_bom", "yes"], ["on_board", "yes"],
             ["dnp", "no"], ["fields_autoplaced", "yes"], ["stroke", ["width", 0.1524], ["type", "solid"]],
             ["fill", ["color", 0, 0, 0, 0.0]], ["uuid", Q(s.uuid)],
             ["property", Q("Sheetname"), Q(s.name), ["at", sx, y - 0.7116, 0],
              ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left", "bottom"]]],
             ["property", Q("Sheetfile"), Q(s.file), ["at", sx, y + h + 0.5884, 0],
              ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left", "top"], ["hide", "yes"]]]]
    for side, names in (("l", left), ("r", right)):
        for j, n in enumerate(names):
            py = y + (j + 1) * G
            px = sx if side == "l" else sx + sw
            sheet.append(["pin", Q(n), "bidirectional", ["at", px, py, 180 if side == "l" else 0], ["uuid", uid()],
                          ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left" if side == "l" else "right"]]])
            out = (-1, 0) if side == "l" else (1, 0)
            ex = px + out[0] * 2 * G
            items.append(b.wire(px, py, ex, py))
            items.append(b.label_elem("label", n, ex, py, out))
    sheet.append(["instances", ["project", Q(NAME), ["path", Q(f"/{root_uuid}"), ["page", Q(str(SHEETS.index(s) + 2))]]]])
    items.append(sheet)
    row_h = max(row_h, h)
    col += 1
    if col == 4:
        col, y, row_h = 0, y + row_h + 17.78, 0.0
tb = b.title_block("Overview", "0.1-draft", DATE,
                   ["DRAFT, not reviewed: values are first cuts (hardware/README.md)",
                    "Generated as a starting point; edit in KiCad from now on"])
b.write_sch(PRJ / f"{NAME}.kicad_sch", root_uuid, "A3", items, em, tb,
            root_extra=[["sheet_instances", ["path", Q("/"), ["page", Q("1")]]]])

# ---------------------------------------------------------------- project files
pro = json.loads((k.TEMPLATEDIR / "kicad.kicad_pro").read_text())
pro["meta"]["filename"] = f"{NAME}.kicad_pro"
pro["sheets"] = [[root_uuid, "Root"]] + [[s.uuid, s.name] for s in SHEETS]
(PRJ / f"{NAME}.kicad_pro").write_text(json.dumps(pro, indent=2) + "\n", encoding="utf-8")
(PRJ / "sym-lib-table").write_text(
    '(sym_lib_table\n\t(version 7)\n\t(lib (name "osw") (type "KiCad") (uri "${KIPRJMOD}/../lib/osw.kicad_sym") '
    '(options "") (descr "OpenShortWave project symbols"))\n)\n', encoding="utf-8")
(PRJ / "fp-lib-table").write_text(
    '(fp_lib_table\n\t(version 7)\n\t(lib (name "osw") (type "KiCad") (uri "${KIPRJMOD}/../lib/osw.pretty") '
    '(options "") (descr "OpenShortWave project footprints"))\n)\n', encoding="utf-8")
print("hierarchical nets:", len(hier))
# bring every file to the native format of the installed KiCad
for f in sorted(PRJ.glob("*.kicad_sch")):
    subprocess.run(["kicad-cli", "sch", "upgrade", str(f)], check=True, capture_output=True)
subprocess.run(["kicad-cli", "sym", "upgrade", str(LIB / "osw.kicad_sym")], check=True, capture_output=True)
subprocess.run(["kicad-cli", "fp", "upgrade", str(LIB / "osw.pretty")], check=True, capture_output=True)
