#!/usr/bin/env python3
"""Fabrication files of a board, written with kicad-cli into the folder fab of its project (hardware/osw-25w/fab):

    python3 fab.py --board 25w         # or 5w; KiCad's Python (in the container or on Windows), KiCad closed
    python3 fab.py --board 25w --docs  # only the BOM and the schematic as PDF (osw.pdf), after a schematic change

- gerbers/: the Gerbers of the four copper layers, solder mask, paste, silkscreen and outline (X2, with the job
  file), the drill files with plated and non-plated holes apart, and the drill map;
- osw-25w-vX.Y-gerbers.zip: the same files for the board house (order the stack-up JLC04161H-7628, LAYOUT.md of the
  board), named after the board and the version in its revision: (rev "0.3-draft") gives osw-25w-v0.3-gerbers.zip;
- osw-pos.csv: the position file of the fitted parts (mm, both sides, without the DNP parts);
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
BOM_FIELDS = "Reference,Value,Footprint,${QUANTITY},Manufacturer,MPN,Manufacturer 2,MPN 2,${DNP}"
BOM_LABELS = "Reference,Value,Footprint,Qty,Manufacturer,MPN,Manufacturer 2,MPN 2,DNP"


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
    with bom.open("w", encoding="utf-8", newline="") as f:
        csv.writer(f, quoting=csv.QUOTE_ALL, lineterminator="\n").writerows(rows)


def main():
    k.refuse_if_open(PRJ)
    if "--docs" in sys.argv:
        with tempfile.TemporaryDirectory() as tmp:
            env = english(tmp)
            write_bom(env)
            cli(env, "sch", "export", "pdf", "--output", PRJ / "osw.pdf", SCH)
        print(f"{PRJ.name}/osw-bom.csv, {PRJ.name}/osw.pdf")
        return
    zipped = FAB / f"{PRJ.name}-v{version()}-gerbers.zip"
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
    for old in FAB.glob("osw-*-gerbers.zip"):   # the zip of an earlier revision
        old.unlink()
    with zipfile.ZipFile(zipped, "w", zipfile.ZIP_DEFLATED) as z:
        for f in files:
            z.write(f, f.name)
    print(f"{len(files)} files in {gerbers.relative_to(HW)} and {zipped.name}, osw-pos.csv, {PRJ.name}/osw-bom.csv")
    for f in files:
        print("  ", f.name)


if __name__ == "__main__":
    main()
