#!/usr/bin/env python3
"""Fabrication files of the board, written with kicad-cli into hardware/fab:

    python3 fab.py      # KiCad's Python (in the container or on Windows), in hardware/tools/schgen, KiCad closed

- gerbers/: the Gerbers of the four copper layers, solder mask, paste, silkscreen and outline (X2, with the job
  file), the drill files with plated and non-plated holes apart, and the drill map;
- osw-v0.2-gerbers.zip: the same files for the board house (order the stack-up JLC04161H-7628, hardware/LAYOUT.md);
- osw-pos.csv: the position file of the fitted parts (mm, both sides, without the DNP parts);
- and the BOM, hardware/osw/osw-bom.csv, as in hardware/README.md.
The zones are refilled first if they are out of date (--check-zones; the board file is not changed).
"""
import csv
import shutil
import subprocess
import zipfile
from pathlib import Path

import kisch as k

HW = Path(__file__).resolve().parents[2]
PRJ = HW / "osw"
PCB, SCH = PRJ / "osw.kicad_pcb", PRJ / "osw.kicad_sch"
FAB = HW / "fab"
LAYERS = "F.Cu,In1.Cu,In2.Cu,B.Cu,F.Paste,B.Paste,F.Silkscreen,B.Silkscreen,F.Mask,B.Mask,Edge.Cuts"
BOM_FIELDS = "Reference,Value,Footprint,${QUANTITY},Manufacturer,MPN,Manufacturer 2,MPN 2,${DNP}"
BOM_LABELS = "Reference,Value,Footprint,Qty,Manufacturer,MPN,Manufacturer 2,MPN 2,DNP"


def cli(*args):
    r = subprocess.run([k.KICAD_CLI, *map(str, args)], capture_output=True, text=True, encoding="utf-8",
                       errors="replace")
    if r.returncode:
        raise SystemExit(f"kicad-cli {' '.join(map(str, args[:3]))} failed:\n{r.stdout}{r.stderr}")


def main():
    k.refuse_if_open(PRJ)
    gerbers = FAB / "gerbers"
    if gerbers.exists():
        shutil.rmtree(gerbers)
    gerbers.mkdir(parents=True)
    cli("pcb", "export", "gerbers", "--output", gerbers, "--layers", LAYERS, "--check-zones", PCB)
    cli("pcb", "export", "drill", "--output", f"{gerbers}/", "--format", "excellon", "--excellon-units", "mm",
        "--excellon-separate-th", "--generate-map", "--map-format", "gerberx2", PCB)
    cli("pcb", "export", "pos", "--output", FAB / "osw-pos.csv", "--format", "csv", "--units", "mm",
        "--side", "both", "--exclude-dnp", PCB)
    bom = PRJ / "osw-bom.csv"
    cli("sch", "export", "bom", "--output", bom, "--fields", BOM_FIELDS, "--labels", BOM_LABELS,
        "--group-by", "Value,Footprint,MPN,${DNP}", "--ref-range-delimiter", "", SCH)
    # ${DNP} comes in the language of the user's KiCad ("Nicht bestücken" in a German one): write it as "DNP"
    rows = list(csv.reader(bom.open(encoding="utf-8", newline="")))
    dnp = rows[0].index("DNP")
    for row in rows[1:]:
        row[dnp] = "DNP" if row[dnp] else ""
    with bom.open("w", encoding="utf-8", newline="") as f:
        csv.writer(f, quoting=csv.QUOTE_ALL, lineterminator="\n").writerows(rows)
    files = sorted(f for f in gerbers.iterdir() if f.is_file())
    with zipfile.ZipFile(FAB / "osw-v0.2-gerbers.zip", "w", zipfile.ZIP_DEFLATED) as z:
        for f in files:
            z.write(f, f.name)
    print(f"{len(files)} files in {gerbers.relative_to(HW)} and the zip, osw-pos.csv, osw/osw-bom.csv")
    for f in files:
        print("  ", f.name)


if __name__ == "__main__":
    main()
