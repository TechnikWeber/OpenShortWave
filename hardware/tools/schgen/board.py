"""What the scripts that work on the board file share (update.py, layoutcheck.py, render3d.py, and osw_25w/placement.py,
which placed the parts of v0.3): the project of the chosen board (boards.py, layout.py of the board), the netlist and
the symbol positions of its schematic, new footprints with the owner's text sizes, and their 3D models from the
repository. Needs KiCad's Python (pcbnew).
"""
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import boards
import kisch as k
import parts3d
import pcbnew
import toroid3d as t3

BOARD = boards.this()
layout = BOARD.part("layout")
HW, PRJ, PCB = boards.HW, BOARD.prj, BOARD.pcb
LIB3D = HW / "lib" / "kicad-3dmodels"     # copies of the KiCad 3D models the board uses (README there)
KICAD3D, REPO3D = "${KICAD10_3DMODEL_DIR}/", "${KIPRJMOD}/../lib/kicad-3dmodels/"
# footprints whose model the KiCad library lacks: file in lib/osw.3dshapes, offset [mm] in the model frame (y up)
# and rotation [°]. The Würth STEP model has its origin elsewhere than the KiCad footprint.
OWN3D = {"BarrelJack_Wuerth_6941xx301002": ("BarrelJack_Wuerth_6941xx301002.step", (0, -9.9, 5.35), (0, 0, 0)),
         "Fuse_1812_4532Metric": (parts3d.FUSE_1812, (0, 0, 0), (0, 0, 0)),
         "Fuse_2920_7451Metric": (parts3d.FUSE, (0, 0, 0), (0, 0, 0)),
         "Texas_DSBGA-6_0.855x1.255mm_Layout2x3_P0.4mm_LevelC": (parts3d.LMG1020, (0, 0, 0), (0, 0, 0)),
         "Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm": ("Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm.wrl", (0, 0, 0),
                                                       (0, 0, 0))}
# KiCad's models of the footprints of the two film capacitors on the 25 W board are 21.0 and 15.0 mm high; the Würth
# parts of the BOM are 16.5 and 11.0 mm (±1 mm; WCAP-FTBP 890273326007CS for C704, WCAP-FTBE 890273425001CS for C705,
# data sheets): set_models scales the height of the model to them.
SCALE3D = {"C_Rect_L26.5mm_W7.0mm_P22.50mm_MKS4": 16.5 / 21.0,
           "C_Rect_L18.0mm_W5.0mm_P15.00mm_FKS3_FKP3": 11.0 / 15.0}
# KiCad footprints whose model file the KiCad 3D library lacks: the model of the same body instead
SAME_BODY = {"Package_SO.3dshapes/HTSSOP-16-1EP_4.4x5mm_P0.65mm_EP3.4x5mm_Mask2.46x2.31mm.step":
             "Package_SO.3dshapes/HTSSOP-16-1EP_4.4x5mm_P0.65mm_EP3.4x5mm.step",
             "Inductor_SMD.3dshapes/L_Wuerth_WE-GF-1210.step": "Inductor_SMD.3dshapes/L_1210_3225Metric.step"}
# The owner's text sizes of 9 December 2026, (width, height, stroke) in mm: designators on the silkscreen at the
# board's minimum (JLCPCB recommends >= 1 mm and >= 0.153 mm), values and the ${REFERENCE} texts on F.Fab small too
REF_SILK = (0.5, 0.8, 0.15)
VALUE_FAB = (0.5, 0.5, 0.1)
REF_FAB = (0.5, 0.8, 0.15)
# 3D models standing on a footprint besides its own (parts3d.py), offset [mm] and rotation [°]: the display module
# on its socket J1005, lifted onto its standoffs, and those standoffs on its four holes. The model of the module has
# its origin at pin 1 of its header, like J1005, and its holes where DISPLAY_HOLES puts the standoffs.
MOUNTED3D = {"J1005": [(parts3d.DISPLAY, (0, 0, parts3d.STANDOFF_H), (0, 0, 0))],
             **{h: [(parts3d.STANDOFF, (0, 0, 0), (0, 0, 0))] for h in layout.DISPLAY_HOLES}}


def mm(x, y):
    """A point in mm from the rear left corner of the board, as KiCad's vector on the page."""
    return pcbnew.VECTOR2I(pcbnew.FromMM(layout.X0 + x), pcbnew.FromMM(layout.Y0 + y))


def mm6(v):
    return round(pcbnew.ToMM(v), 6) + 0.0


def nm(v):
    """mm to KiCad's units, rounded: pcbnew.FromMM truncates, which loses a nanometre on the way back."""
    return int(round(v * 1e6))


def text_size(t, size):
    t.SetTextSize(pcbnew.VECTOR2I(nm(size[0]), nm(size[1])))
    t.SetTextThickness(nm(size[2]))


def default_texts(f):
    """The owner's text sizes on a new footprint: designator, value and the ${REFERENCE} text on F.Fab."""
    text_size(f.Reference(), REF_SILK)
    text_size(f.Value(), VALUE_FAB)
    for g in f.GraphicalItems():
        if isinstance(g, pcbnew.PCB_TEXT) and g.GetText() == "${REFERENCE}" and g.GetLayer() == pcbnew.F_Fab:
            text_size(g, REF_FAB)


def netlist():
    """Components {ref: dict} and pin nets {(ref, pin): net} of the schematic."""
    with tempfile.TemporaryDirectory() as td:
        out = Path(td) / "osw.net"
        subprocess.run([k.KICAD_CLI, "sch", "export", "netlist", "-o", str(out), str(BOARD.sch)],
                       check=True, capture_output=True)
        t = k.parse(out.read_text(encoding="utf-8"))
    comps = {}
    for c in k.find(k.first(t, "components"), "comp"):
        ref = str(k.first(c, "ref")[1])
        props = {str(k.first(p, "name")[1]): (str(k.first(p, "value")[1]) if k.first(p, "value") else "")
                 for p in k.find(c, "property")}
        fields = {}
        for f in k.find(k.first(c, "fields") or [], "field"):
            fields[str(k.first(f, "name")[1])] = str(f[2]) if len(f) > 2 else ""
        sp = k.first(c, "sheetpath")
        paths = [str(k.first(sp, "tstamps")[1]) + str(u) for u in k.first(c, "tstamps")[1:]]    # one of each unit
        comps[ref] = {
            "value": str(k.first(c, "value")[1]),
            "fp": str(k.first(c, "footprint")[1]),
            "fields": fields,
            "sheet": str(k.first(sp, "names")[1]).strip("/"),
            "path": paths[0],
            "paths": paths,
            "sheetname": props.get("Sheetname", ""),
            "sheetfile": props.get("Sheetfile", ""),
            "dnp": "dnp" in props,
        }
    pinnet = {}
    for n in k.find(k.first(t, "nets"), "net"):
        name = str(k.first(n, "name")[1])
        for node in k.find(n, "node"):
            pinnet[(str(k.first(node, "ref")[1]), str(k.first(node, "pin")[1]))] = name
    return comps, pinnet


def sheet_positions():
    """Position and rotation of unit 1 of every symbol on its sheet: {ref: (x, y, rot, lib_id, in_bom)}."""
    pos = {}
    for f in PRJ.glob("*.kicad_sch"):
        for s in k.find(k.parse(f.read_text(encoding="utf-8")), "symbol"):
            lib = k.first(s, "lib_id")
            if not lib:
                continue
            ref = [str(p[2]) for p in k.find(s, "property") if p[1] == "Reference"][0]
            unit = k.first(s, "unit")
            if ref.startswith("#") or (unit and int(unit[1]) != 1):
                continue
            at = k.first(s, "at")
            bom = k.first(s, "in_bom")
            pos[ref] = (float(at[1]), float(at[2]), int(float(at[3])) % 360 if len(at) > 3 else 0, str(lib[1]),
                        not bom or bom[1] == "yes")
    return pos


def libpath(lib):
    return str(HW / "lib" / "osw.pretty") if lib == "osw" else str(Path(k.FPDIR) / f"{lib}.pretty")


def load(fpid):
    lib, name = fpid.split(":", 1)
    f = pcbnew.FootprintLoad(libpath(lib), name)
    if f is None:
        sys.exit(f"footprint not found: {fpid}")
    f.SetFPID(pcbnew.LIB_ID(lib, name))
    return f


def winding_model(c):
    """The 3D model of a hand-wound toroid follows the turns in its value; None for every other part."""
    return f"{t3.PATH3D}/{t3.model_name(c['value'])}" if "Toroid" in c["fp"] else None


def set_models(f, c, missing):
    """3D models from the repository: the toroid's own winding (toroid3d.py), a model of lib/osw.3dshapes, or the
    copy of the KiCad model in lib/kicad-3dmodels. A shown KiCad model without a copy keeps its library path and
    goes into missing. Then the models that stand on the footprint (MOUNTED3D)."""
    name = c["fp"].split(":", 1)[1]
    ms = f.Models()
    for i in range(len(ms)):                  # by index: iterating would change copies
        if winding_model(c):
            ms[i].m_Filename = winding_model(c)
        elif name in OWN3D:
            fn, off, rot = OWN3D[name]
            ms[i].m_Filename = f"{t3.PATH3D}/{fn}"
            ms[i].m_Offset = pcbnew.VECTOR3D(*off)
            ms[i].m_Rotation = pcbnew.VECTOR3D(*rot)
        elif ms[i].m_Filename.startswith(KICAD3D) and ms[i].m_Show:
            rel = ms[i].m_Filename[len(KICAD3D):]
            rel = SAME_BODY.get(rel, rel)
            if (LIB3D / rel).exists():
                ms[i].m_Filename = REPO3D + rel
            else:
                missing.add(rel)
            if name in SCALE3D:
                ms[i].m_Scale = pcbnew.VECTOR3D(1.0, 1.0, SCALE3D[name])
    for fn, off, rot in MOUNTED3D.get(f.GetReference(), ()):
        m = pcbnew.FP_3DMODEL()
        m.m_Filename = f"{t3.PATH3D}/{fn}"
        m.m_Offset, m.m_Rotation = pcbnew.VECTOR3D(*off), pcbnew.VECTOR3D(*rot)
        ms.push_back(m)


def natural(s):
    return [int(t) if t.isdigit() else t for t in re.split(r"(\d+)", s)]
