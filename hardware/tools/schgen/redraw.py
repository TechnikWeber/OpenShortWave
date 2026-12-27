"""Draw the schematic of the board (OSW v0.3) from design.py (parts and connections) and sheets.py (placement and wires).

    python3 redraw.py            # refuses if a schematic file was edited since the last run
    python3 redraw.py --force    # overwrite anyway: discards edits made in KiCad
    python3 redraw.py --lint     # also list estimated overlaps of text, symbols and wires

It refuses as well while KiCad has the project open. The project file keeps its settings (net classes, rules);
only its sheet list is updated. The hashes of the written files go into generated.json next to this script, so
that a later run notices edits made in KiCad. After the schematic, board.py prepares the PCB.
"""
import json
import subprocess
import sys
from pathlib import Path

import kisch as k
from kisch import Q, G

HW = Path(__file__).resolve().parents[2]
LIB = HW / "lib"
PRJ = HW / "osw-25w"
NAME = "osw"
DATE = "2026-12-27"
REV = "0.3-draft"
STAMP = Path(__file__).with_name("generated.json")

k.EXTRA_LIBS["osw"] = LIB / "osw.kicad_sym"
k.FP_EXTRA["osw"] = LIB / "osw.pretty"
import build as b          # noqa: E402
import draw                # noqa: E402
from design import SHEETS  # noqa: E402
import sheets              # noqa: E402

COMMENTS = ["Draft, not reviewed: values are first cuts (hardware/README.md)",
            "Source: tools/schgen/design.py and sheets.py; do not edit in KiCad"]


def guard():
    if "--force" in sys.argv:
        return
    old = json.loads(STAMP.read_text(encoding="utf-8")) if STAMP.exists() else {}
    edited = [f for f in PRJ.glob("*.kicad_sch") if old.get(f.name) != k.sha(f)]
    if edited:
        sys.exit("edited in KiCad since the last run (use --force to discard): " + ", ".join(f.name for f in edited))


class DetUid:
    """Deterministic replacement for kisch.uid, one sequence per file."""
    def __init__(self, key):
        self.key, self.n = key, 0

    def __call__(self):
        self.n += 1
        return Q(draw.det_uuid(f"{self.key}:{self.n}"))


def main():
    k.refuse_if_open(PRJ)
    guard()
    missing = sorted({p.fp for s in SHEETS for p in s.parts() if p.fp and not k.footprint_exists(p.fp)})
    if missing:
        sys.exit(f"missing footprints: {missing}")
    seen = {}
    for s in SHEETS:
        for p in s.parts():
            if (p.ref, p.unit) in seen:
                sys.exit(f"duplicate reference {p.ref} (sheets {seen[(p.ref, p.unit)]}, {s.name})")
            seen[(p.ref, p.unit)] = s.name
    use = {}
    for s in SHEETS:
        for n in s.nets():
            use.setdefault(n, set()).add(s.name)
    hier = {n for n, ss in use.items() if len(ss) > 1}
    root_uuid = draw.det_uuid("root")
    PRJ.mkdir(parents=True, exist_ok=True)
    pwr = 0
    sheet_pins = {}
    for s in SHEETS:
        b.uid = DetUid(s.file)
        fn = sheets.DRAW.get(s.file)
        if fn:
            d = draw.Drawing(s, hier, NAME, root_uuid, pwr)
            fn(d)
            items = d.finish()
            em, paper = d.em, d.paper
            if "--lint" in sys.argv:
                for w in d.lint():
                    print(f"  lint {s.name}: {w}")
            if d.unlabelled:
                print(f"  {s.name}: no room for a label on {', '.join(sorted(d.unlabelled))}")
        else:                                   # not drawn by hand yet: label-style layout
            s.uuid = draw.det_uuid(f"sheet:{s.file}")
            em = b.Emitter(NAME, root_uuid)
            em.pwr = pwr
            paper, items = b.emit_sheet(em, s, hier, f"/{root_uuid}/{s.uuid}", None)
        pwr = em.pwr
        tb = b.title_block(s.title, REV, DATE, COMMENTS)
        b.write_sch(PRJ / s.file, s.uuid, paper, items, em, tb)
        sheet_pins[s.name] = sorted(n for n in s.nets() if n in hier)
        print(f"{s.file:20s} {paper}  parts {len(s.parts()):3d}  sheet pins {len(sheet_pins[s.name]):2d}"
              f"{'' if fn else '  (label style)'}")
    write_root(root_uuid, sheet_pins)
    write_project(root_uuid)
    for f in sorted(PRJ.glob("*.kicad_sch")):
        subprocess.run([k.KICAD_CLI, "sch", "upgrade", str(f)], check=True, capture_output=True)
    for lck in PRJ.glob("*.lck"):
        lck.unlink()
    stamps = json.loads(STAMP.read_text(encoding="utf-8")) if STAMP.exists() else {}   # and board.py the board's
    stamps.update({f.name: k.sha(f) for f in PRJ.glob("*.kicad_sch")})
    STAMP.write_text(json.dumps(dict(sorted(stamps.items())), indent=1) + "\n", encoding="utf-8", newline="\n")
    print("hierarchical nets:", len(hier))


# root sheet: the sheets in signal order, each with its sheet pins and a label per pin
LAYOUT = [("Power", 0, 0), ("MCU", 1, 0), ("Front", 2, 0), ("Codec", 3, 0),
          ("Synthesizer", 0, 1), ("Receiver", 1, 1), ("Band-pass", 2, 1), ("Low-pass", 3, 1),
          ("Envelope", 0, 2), ("PA", 1, 2), ("PA networks", 2, 2), ("RF out", 3, 2)]


def write_root(root_uuid, sheet_pins):
    b.uid = DetUid(f"{NAME}.kicad_sch")
    em = b.Emitter(NAME, root_uuid)
    items = [b.note("OpenShortWave OSW v0.3", 15.24, 15.24, 3.0, True),
             b.note("Product board at 25 W, routed on 23 December 2026, not reviewed by an expert and not for "
                    "ordering yet. 80, 40, 20 and 10 m, relay-switched (11 m transmit only with JP203 cut, into a "
                    "dummy\n"
                    "load). First build: receive on every band, transmit on 20 m and 11+10 m (the stages and networks "
                    "of 80 and 40 m not fitted). Polar transmitter (Si5351 phase path, envelope buck, class E PA of\n"
                    "one EPC2052 per band under one heat sink), Tayloe receiver and 24-bit codec (its DAC drives the "
                    "audio) around a Raspberry Pi Pico 2; 4-inch TFT with touch. Sheet pins and the labels\nnext to "
                    "them connect the sheets; power rails are global. Values are first cuts; the class E stages, the "
                    "envelope filter and the band filters are simulated (sim/pa, sim/filters).", 15.24, 21.59)]
    by_name = {s.name: s for s in SHEETS}
    colw, sw, y0 = 95.25, 45.72, 45.72
    row_y = [y0]
    heights = {}
    for s in SHEETS:
        n = len(sheet_pins[s.name])
        heights[s.name] = max((n + 1) // 2, 2) * G + 2 * G
    for r in range(1, 1 + max(rr for _, _, rr in LAYOUT)):
        prev = max(heights[nm] for nm, c, rr in LAYOUT if rr == r - 1)
        row_y.append(row_y[-1] + prev + 15.24)
    for nm, col, row in LAYOUT:
        s = by_name[nm]
        pins = sheet_pins[nm]
        left, right = pins[: (len(pins) + 1) // 2], pins[(len(pins) + 1) // 2:]
        h = heights[nm]
        sx, y = 20.32 + col * colw + 25.4, row_y[row]
        sheet = ["sheet", ["at", sx, y], ["size", sw, h], ["exclude_from_sim", "no"], ["in_bom", "yes"],
                 ["on_board", "yes"], ["dnp", "no"], ["fields_autoplaced", "yes"],
                 ["stroke", ["width", 0.1524], ["type", "solid"]], ["fill", ["color", 0, 0, 0, 0.0]],
                 ["uuid", Q(s.uuid)],
                 ["property", Q("Sheetname"), Q(s.name), ["at", sx, y - 0.7116, 0],
                  ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left", "bottom"]]],
                 ["property", Q("Sheetfile"), Q(s.file), ["at", sx, y + h + 0.5884, 0],
                  ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left", "top"], ["hide", "yes"]]]]
        for side, names in (("l", left), ("r", right)):
            for j, n in enumerate(names):
                py = y + (j + 1) * G
                px = sx if side == "l" else sx + sw
                sheet.append(["pin", Q(n), "bidirectional", ["at", px, py, 180 if side == "l" else 0],
                              ["uuid", b.uid()],
                              ["effects", ["font", ["size", 1.27, 1.27]], ["justify", "left" if side == "l" else "right"]]])
                out = (-1, 0) if side == "l" else (1, 0)
                ex = px + out[0] * 2 * G
                items.append(b.wire(px, py, ex, py))
                items.append(b.label_elem("label", n, ex, py, out))
        sheet.append(["instances", ["project", Q(NAME), ["path", Q(f"/{root_uuid}"),
                                                         ["page", Q(str(SHEETS.index(s) + 2))]]]])
        items.append(sheet)
    tb = b.title_block("Overview", REV, DATE, COMMENTS)
    b.write_sch(PRJ / f"{NAME}.kicad_sch", root_uuid, "A3", items, em, tb,
                root_extra=[["sheet_instances", ["path", Q("/"), ["page", Q("1")]]]])


def write_project(root_uuid):
    f = PRJ / f"{NAME}.kicad_pro"
    pro = json.loads(f.read_text(encoding="utf-8") if f.exists() else
                     (k.TEMPLATEDIR / "kicad.kicad_pro").read_text(encoding="utf-8"))
    pro["meta"]["filename"] = f.name
    pro["sheets"] = [[root_uuid, "Root"]] + [[s.uuid, s.name] for s in SHEETS]
    f.write_text(json.dumps(pro, indent=2) + "\n", encoding="utf-8", newline="\n")
    (PRJ / "sym-lib-table").write_text(
        '(sym_lib_table\n\t(version 7)\n\t(lib (name "osw") (type "KiCad") (uri "${KIPRJMOD}/../lib/osw.kicad_sym") '
        '(options "") (descr "OpenShortWave project symbols"))\n)\n', encoding="utf-8", newline="\n")
    (PRJ / "fp-lib-table").write_text(
        '(fp_lib_table\n\t(version 7)\n\t(lib (name "osw") (type "KiCad") (uri "${KIPRJMOD}/../lib/osw.pretty") '
        '(options "") (descr "OpenShortWave project footprints"))\n)\n', encoding="utf-8", newline="\n")


if __name__ == "__main__":
    main()
