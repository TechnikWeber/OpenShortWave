"""3D images of the board in hardware/images:

- osw-3d.png: as fitted, from above (KiCad leaves DNP parts out);
- osw-3d-allbands.png: with every part, the options that are not fitted included, from above;
- osw-3d-display.png: as fitted, with the 4" display on its standoffs, from the front left.

    python3 render3d.py         # in the KiCad container

The views from above leave the display module out, so that the parts below it show; its four standoffs stay. Every
3D model the board uses is in hardware/lib (kicad-3dmodels, osw.3dshapes), so neither the KiCad 3D library nor
KICAD10_3DMODEL_DIR is needed. Each image comes from a temporary copy of the board, without DNP marks or without the
display, saved next to the board so that ${KIPRJMOD} stays the same.
"""
import subprocess
import tempfile
from pathlib import Path

import kisch as k
import parts3d
import pcbnew
from PIL import Image

HW = Path(__file__).resolve().parents[2]
PCB = HW / "osw" / "osw.kicad_pcb"
IMG = HW / "images"
WIDTH = 1600                # px of the images in the documents
TOP = ["--side", "top", "--zoom", "1.1"]
SLANT = ["--side", "top", "--rotate", "-60,0,20", "--perspective", "--zoom", "1.0"]
VIEWS = {                   # image: (every part fitted, the display shown, camera)
    "osw-3d.png": (False, False, TOP),
    "osw-3d-allbands.png": (True, False, TOP),
    "osw-3d-display.png": (False, True, SLANT),
}


def render(pcb, png, camera):
    """Cropped to the board with its soft shadow (± 8 px) and scaled to WIDTH."""
    with tempfile.TemporaryDirectory() as tmp:
        raw = Path(tmp) / "raw.png"
        subprocess.run([k.KICAD_CLI, "pcb", "render", *camera, "--quality", "high", "--floor",
                        "--background", "transparent", "--width", "2600", "--height", "1500",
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
    tmp = PCB.with_name("osw-render.kicad_pcb")
    try:
        for name, (every, display, camera) in VIEWS.items():
            b = pcbnew.LoadBoard(str(PCB))
            for f in b.GetFootprints():
                if every:
                    f.SetDNP(False)
                ms = f.Models()
                for i in range(len(ms)):              # by index: iterating would change copies
                    if ms[i].m_Filename.endswith("/" + parts3d.DISPLAY):
                        ms[i].m_Show = display
            pcbnew.SaveBoard(str(tmp), b)
            render(tmp, IMG / name, camera)
    finally:
        for f in PCB.parent.glob("osw-render.*"):
            f.unlink()


if __name__ == "__main__":
    main()
