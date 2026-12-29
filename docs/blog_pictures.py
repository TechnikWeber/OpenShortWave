#!/usr/bin/env python3
"""Copy the pictures of the owner's blog post from this repository.

    python3 docs/blog_pictures.py ../../TechnikWeber.github.io            # copy the ones that have changed
    python3 docs/blog_pictures.py ../../TechnikWeber.github.io --check    # only list them

The German blog post (repository TechnikWeber/TechnikWeber.github.io) shows the English originals from here. The 3D
pictures become JPEG files of at most 1600 pixels (ImageMagick), as the blog wants them; the rest is copied as it is.
Pictures of the past are not in the list and stay as they are: the boards before v0.3, the bench, its spectrum.
"""
import argparse
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
POST = "2026-12-29-openshortwave-erst-gerechnet-dann-gebaut"
PICTURES = {
    "01-gehaeuse-25w.jpg": "hardware/osw-25w/images/osw-3d-case.png",
    "02-gehaeuse-5w.jpg": "hardware/osw-5w/images/osw-3d-case.png",
    "03-platine-25w.jpg": "hardware/osw-25w/images/osw-3d-display.png",
    "04-platine-5w.jpg": "hardware/osw-5w/images/osw-3d-display.png",
    "05-bildschirme.gif": "firmware/osw/docs/ui/osw-ui.gif",
    "06-drei-wege.svg": "docs/figures/three-ways.svg",
    "07-zweiton.svg": "docs/figures/two-tone-envelope-phase.svg",
    "08-nullstelle.svg": "docs/figures/null-crossing.svg",
    "09-updaterate-gerechnet.png": "sim/polar/results/fig1_phase_path.png",
    "10-sechs-sender.svg": "docs/figures/scenarios-imd3.svg",
    "13-empfaenger.svg": "docs/figures/receiver.svg",
    "14-drainspannung.png": "sim/pa/results/fig1_drain.png",
    "15-tiefpaesse.png": "sim/filters/results/fig1_tx_lowpass.png",
    "16-tuner.png": "sim/tuner/results/fig2_power_vs_swr.png",
    "20-updaterate-gemessen.png": "measurements/phase-path.png",
    "21-sender.svg": "docs/figures/polar-block-diagram.svg",
    "22-leistung-25w.png": "sim/pa/results/fig9_pa25_bands.png",
    "23-waerme-25w.png": "sim/pa/results/fig15_heat25.png",
    "24-schutz-25w.png": "sim/pa/results/fig16_limits25.png",
    "25-lagen-25w.jpg": "hardware/osw-25w/images/osw-layers.png",
    "26-alle-bildschirme.png": "firmware/osw/docs/ui/osw-ui.png",
    "27-ringkerne.png": "sim/toroids/results/fig2_boards.png",
    "28-sstv.png": "firmware/osw/docs/ui/osw-ui-sstv.png",
    "29-gehaeuse-zerlegt.jpg": "hardware/osw-25w/images/osw-3d-case-open.png",
    "30-gehaeuse-innen.jpg": "hardware/osw-25w/images/osw-case-inside.png",
}


def jpeg(src, dst):
    subprocess.run(["magick", str(src), "-background", "white", "-flatten", "-resize", "1600x>", "-quality", "82",
                    str(dst)], check=True)


def same_view(a, b):
    """Two JPEG files show the same: mean difference below 0.5 % (another version of ImageMagick rounds differently)."""
    r = subprocess.run(["magick", "compare", "-metric", "MAE", str(a), str(b), "null:"], capture_output=True, text=True)
    m = re.search(r"\(([\d.e+-]+)\)", r.stderr)
    return m is not None and float(m[1]) < 0.005


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n")[0])
    ap.add_argument("blog", type=Path, help="the folder of the blog's repository")
    ap.add_argument("--check", action="store_true", help="only list what is out of date (exit 1)")
    args = ap.parse_args()
    folder = args.blog / "assets" / POST
    if not folder.is_dir():
        sys.exit(f"no folder {folder}")
    old = []
    with tempfile.TemporaryDirectory() as tmp:
        for name, source in PICTURES.items():
            src, dst = ROOT / source, folder / name
            if name.endswith(".jpg"):
                new = Path(tmp) / name
                jpeg(src, new)
                current = dst.exists() and same_view(new, dst)
            else:
                new = src
                current = dst.exists() and dst.read_bytes() == src.read_bytes()
            if not current:
                old.append(name)
                if not args.check:
                    dst.write_bytes(new.read_bytes())
    print(f"{len(PICTURES)} pictures, " + (f"{len(old)} {'out of date' if args.check else 'copied'}: {', '.join(old)}"
                                           if old else "all current"))
    if args.check and old:
        sys.exit(1)


if __name__ == "__main__":
    main()
