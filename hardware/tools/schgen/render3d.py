"""3D images of dev board v0.1: as fitted (hardware/images/devboard-3d.png) and with every part fitted, all four
bands and every option (hardware/images/devboard-3d-allbands.png).

    python3 render3d.py         # in the KiCad container

Every 3D model the board uses is in hardware/lib (kicad-3dmodels, osw.3dshapes), so neither the KiCad 3D library
nor KICAD10_3DMODEL_DIR is needed. KiCad leaves DNP parts out of a render: the second image comes from a temporary
copy of the board without DNP marks, saved next to the board so that ${KIPRJMOD} stays the same.
"""
import subprocess
import tempfile
from pathlib import Path

import kisch as k
import pcbnew
from PIL import Image

HW = Path(__file__).resolve().parents[2]
PCB = HW / "osw-devboard" / "osw-devboard.kicad_pcb"
IMG = HW / "images"
WIDTH = 1600                # px of the images in the documents


def render(pcb, png):
    """Top view, cropped to the board with its soft shadow (± 8 px) and scaled to WIDTH."""
    with tempfile.TemporaryDirectory() as tmp:
        raw = Path(tmp) / "raw.png"
        subprocess.run([k.KICAD_CLI, "pcb", "render", "--side", "top", "--quality", "high", "--floor",
                        "--background", "transparent", "--width", "2600", "--height", "1500", "--zoom", "1.1",
                        "-o", str(raw), str(pcb)], check=True, capture_output=True)
        im = Image.open(raw)
        x0, y0, x1, y1 = im.getchannel("A").point(lambda a: 255 if a > 6 else 0).getbbox()
        if x0 == 0 or y0 == 0 or x1 == im.width or y1 == im.height:
            print("warning: the shadow touches the frame, lower --zoom")
        im = im.crop((max(x0 - 8, 0), max(y0 - 8, 0), min(x1 + 8, im.width), min(y1 + 8, im.height)))
        im = im.resize((WIDTH, round(im.height * WIDTH / im.width)), Image.LANCZOS)
        im.save(png)
    print(f"{png.relative_to(HW.parent)}: {im.width} x {im.height}")


def main():
    render(PCB, IMG / "devboard-3d.png")
    b = pcbnew.LoadBoard(str(PCB))
    for f in b.GetFootprints():
        f.SetDNP(False)
    tmp = PCB.with_name("osw-devboard-allbands.kicad_pcb")
    try:
        pcbnew.SaveBoard(str(tmp), b)
        render(tmp, IMG / "devboard-3d-allbands.png")
    finally:
        for f in PCB.parent.glob("osw-devboard-allbands.*"):
            f.unlink()


if __name__ == "__main__":
    main()
