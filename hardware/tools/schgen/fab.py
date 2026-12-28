#!/usr/bin/env python3
"""Fabrication files of a board, written with kicad-cli into the folder fab of its project (hardware/osw-25w/fab):

    python3 fab.py --board 25w         # or 5w; KiCad's Python (in the container or on Windows), KiCad closed
    python3 fab.py --board 25w --docs  # only the BOM and the schematic as PDF (osw.pdf), after a schematic change

- gerbers/: the Gerbers of the four copper layers, solder mask, paste, silkscreen and outline (X2, with the job
  file), the drill files with plated and non-plated holes apart, and the drill map;
- osw-25w-vX.Y-gerbers.zip: the same files for the board house (order the stack-up JLC04161H-7628, LAYOUT.md of the
  board), named after the board and the version in its revision: (rev "0.3-draft") gives osw-25w-v0.3-gerbers.zip;
- osw-pos.csv: the position file of the fitted parts (mm, both sides, without the DNP parts);
- osw-25w-vX.Y-jlcpcb-bom.csv and osw-25w-vX.Y-jlcpcb-cpl.csv: the parts list and the positions for an order with
  assembly at JLCPCB, uploaded after the zip of the Gerbers. They hold the fitted parts whose field Assembly says
  JLCPCB; every other part is missing there on purpose, it is soldered by hand;
- and the BOM, osw-bom.csv in the folder of the board, as in its README.md.
The zones are refilled first if they are out of date (--check-zones; the board file is not changed).
kicad-cli runs in English, whatever the language of the user's KiCad: a German one writes the legends of the drill
maps with decimal commas and the DNP column of the BOM as "Nicht bestücken", and Windows and Linux would write
different files. A temporary KiCad configuration that sets only the language does it (KICAD_CONFIG_HOME).
"""
import csv
import json
import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

import boards
import kisch as k

BOARD = boards.this()
HW, PRJ, PCB, SCH, FAB = boards.HW, BOARD.prj, BOARD.pcb, BOARD.sch, BOARD.fab
LAYERS = "F.Cu,In1.Cu,In2.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts"
BOM_LABELS = "Reference,Value,Footprint,Qty,Manufacturer,MPN,Manufacturer 2,MPN 2,LCSC Part #,LCSC MPN,Assembly,DNP"
BOM_FIELDS = BOM_LABELS.replace("Qty", "${QUANTITY}").replace("DNP", "${DNP}")
# What JLCPCB turns a part by, counter-clockwise, against KiCad: its library draws some packages at another angle. SOT-23
# from the rotation tables of KiBot and of the plugin Fabrication Toolkit, the relay from those of KiBot and of
# JLCKicadTools; no table names the three diodes. Resistors and ceramic capacitors need none, they have no polarity.
# JLCPCB shows every part on the board before the order: compare the diodes, transistors and relays there with osw-3d.png.
JLCPCB_TURN = {"SOT-23": 180, "Relay_DPDT_Omron_G6K-2F-Y": 270, "D_SMA": 0, "D_SMB": 0, "D_SOD-123": 0}
JLCPCB_REFS = 200                       # designators in a line of its parts list at most


def english(tmp):
    """The environment for kicad-cli in English: KICAD_CONFIG_HOME on the folder TMP, in which KiCad looks for its
    settings in TMP/MAJOR.MINOR; their kicad_common.json sets nothing but the language. Every kicad-cli call runs
    there, the version query as well, so the user's own KiCad settings stay untouched."""
    env = dict(os.environ, KICAD_CONFIG_HOME=str(tmp))
    out = subprocess.run([k.KICAD_CLI, "version"], capture_output=True, text=True, env=env).stdout
    m = re.match(r"\s*(\d+)\.(\d+)", out)
    if not m:
        raise SystemExit(f"kicad-cli version: unexpected answer {out!r}")
    cfg = Path(tmp) / f"{m[1]}.{m[2]}"
    cfg.mkdir(exist_ok=True)
    (cfg / "kicad_common.json").write_text(json.dumps({"system": {"language": "English"}}), encoding="utf-8")
    return env


def cli(env, *args):
    r = subprocess.run([k.KICAD_CLI, *map(str, args)], capture_output=True, text=True, encoding="utf-8",
                       errors="replace", env=env)
    if r.returncode:
        raise SystemExit(f"kicad-cli {' '.join(map(str, args[:3]))} failed:\n{r.stdout}{r.stderr}")


def version():
    """The version X.Y at the start of the board's revision, the name of the zip."""
    m = re.search(r'\(rev "(\d+\.\d+)[^"]*"\)', PCB.read_text(encoding="utf-8"))
    if not m:
        raise SystemExit(f"{PCB.name}: no revision that starts with a version X.Y in its title block")
    return m[1]


def write_bom(env):
    bom = PRJ / "osw-bom.csv"
    cli(env, "sch", "export", "bom", "--output", bom, "--fields", BOM_FIELDS, "--labels", BOM_LABELS,
        "--group-by", "Value,Footprint,MPN,${DNP}", "--ref-range-delimiter", "", SCH)
    # ${DNP} is "DNP" in English; keep the column so even if a KiCad should still answer in another language
    rows = list(csv.reader(bom.open(encoding="utf-8", newline="")))
    dnp = rows[0].index("DNP")
    for row in rows[1:]:
        row[dnp] = "DNP" if row[dnp] else ""
    write_table(bom, rows)


def write_table(path, rows):
    with path.open("w", encoding="utf-8", newline="") as f:
        csv.writer(f, quoting=csv.QUOTE_ALL, lineterminator="\n").writerows(rows)


def write_jlcpcb(stem):
    """The two files for the assembly at JLCPCB, from the BOM and the position file: {stem}-bom.csv with a line per part
    number, {stem}-cpl.csv with the positions in mm from the same origin as the Gerbers. Returns the number of parts."""
    parts, faults = {}, []                              # LCSC number -> (values, footprint, designators)
    with (PRJ / "osw-bom.csv").open(encoding="utf-8", newline="") as f:
        for row in csv.DictReader(f):
            if row["DNP"] or row["Assembly"] != "JLCPCB":
                continue
            refs, fp = row["Reference"].split(","), row["Footprint"].split(":")[-1]
            if not row["LCSC Part #"]:
                faults.append(f"{refs[0]}: no LCSC number")
            if fp not in JLCPCB_TURN and not fp.startswith(("R_", "C_")):
                faults.append(f"{refs[0]}: no entry for {fp} in JLCPCB_TURN")
            values, fp0, all_refs = parts.setdefault(row["LCSC Part #"], ([], fp, []))
            values.append(row["Value"])
            all_refs += refs
    with (FAB / "osw-pos.csv").open(encoding="utf-8", newline="") as f:
        pos = {row["Ref"]: row for row in csv.DictReader(f)}
    bom = [["Comment", "Designator", "Footprint", "JLCPCB Part #"]]
    cpl = [["Designator", "Mid X", "Mid Y", "Layer", "Rotation"]]
    for number, (values, fp, refs) in sorted(parts.items(), key=lambda p: natural(p[1][2][0])):
        name = " / ".join(dict.fromkeys(values)).replace("µ", "u").replace("Ω", "R")         # ASCII for the upload
        refs.sort(key=natural)
        for i in range(0, len(refs), JLCPCB_REFS):
            bom.append([name, ",".join(refs[i:i + JLCPCB_REFS]), fp, number])
        for ref in refs:
            if ref not in pos:
                faults.append(f"{ref}: not in osw-pos.csv")
                continue
            p = pos[ref]
            if p["Side"] != "top":
                faults.append(f"{ref}: on the {p['Side']} side, JLCPCB places the top side only")
            cpl.append([ref, p["PosX"], p["PosY"], "Top",
                        f"{(float(p['Rot']) + JLCPCB_TURN.get(fp, 0)) % 360:g}"])
    if faults:
        raise SystemExit("files for JLCPCB: " + "; ".join(faults))
    write_table(FAB / f"{stem}-bom.csv", bom)
    write_table(FAB / f"{stem}-cpl.csv", cpl)
    return len(cpl) - 1, len(parts)


def natural(ref):
    m = re.fullmatch(r"([A-Z]+)(\d+)", ref)
    return (m[1], int(m[2])) if m else (ref, 0)


def main():
    k.refuse_if_open(PRJ)
    if "--docs" in sys.argv:
        with tempfile.TemporaryDirectory() as tmp:
            env = english(tmp)
            write_bom(env)
            cli(env, "sch", "export", "pdf", "--output", PRJ / "osw.pdf", SCH)
        print(f"{PRJ.name}/osw-bom.csv, {PRJ.name}/osw.pdf")
        return
    stem = f"{PRJ.name}-v{version()}"
    zipped = FAB / f"{stem}-gerbers.zip"
    gerbers = FAB / "gerbers"
    if gerbers.exists():
        shutil.rmtree(gerbers)
    gerbers.mkdir(parents=True)
    with tempfile.TemporaryDirectory() as tmp:
        env = english(tmp)
        cli(env, "pcb", "export", "gerbers", "--output", gerbers, "--layers", LAYERS, "--check-zones", PCB)
        cli(env, "pcb", "export", "drill", "--output", f"{gerbers}/", "--format", "excellon", "--excellon-units",
            "mm", "--excellon-separate-th", "--generate-map", "--map-format", "gerberx2", PCB)
        cli(env, "pcb", "export", "pos", "--output", FAB / "osw-pos.csv", "--format", "csv", "--units", "mm",
            "--side", "both", "--exclude-dnp", PCB)
        write_bom(env)
    files = sorted(f for f in gerbers.iterdir() if f.is_file())
    for old in [*FAB.glob("osw-*-gerbers.zip"), *FAB.glob("osw-*-jlcpcb-*.csv")]:      # those of an earlier revision
        old.unlink()
    placed, kinds = write_jlcpcb(f"{stem}-jlcpcb")
    with zipfile.ZipFile(zipped, "w", zipfile.ZIP_DEFLATED) as z:
        for f in files:
            z.write(f, f.name)
    print(f"{len(files)} files in {gerbers.relative_to(HW)} and {zipped.name}, osw-pos.csv, {PRJ.name}/osw-bom.csv")
    print(f"for JLCPCB: {placed} parts of {kinds} kinds in {stem}-jlcpcb-bom.csv and {stem}-jlcpcb-cpl.csv")
    for f in files:
        print("  ", f.name)


if __name__ == "__main__":
    main()
