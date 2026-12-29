"""3D images of a board in the folder images of its project (hardware/osw-25w/images):

- osw-3d.png: as fitted, from above (KiCad leaves DNP parts out);
- osw-3d-allbands.png: with every part, the options that are not fitted included, from above;
- osw-3d-display.png: with every part, as osw-3d-allbands.png, and the 4" display on its standoffs, from the front left
  (the picture at the top of the README); the display shows screen 1 of the planned GUI
  (firmware/osw/docs/ui/screen1.png, for the 5 W board screen1-5w.png, from firmware/osw/tools/ui_mockup.py);
- osw-3d-front.png: as fitted, with the display, the right part of the board straight from the front and without
  perspective; two lines mark the top of the display glass and of the tallest toroid, under the flat front plate.
  The heat sink of the PA of the 25 W board is left out of this view, so that the parts behind it show; a third line
  marks its top, which goes up through the cutout in the lid;
- osw-3d-case.png and osw-3d-case-open.png: the board with every part in its printed case (case.py, hardware/CASE.md),
  closed, and with its parts pulled apart, from the front left. case3d.py reads the case from its STL files.

    python3 render3d.py --board 25w                     # or 5w; in the KiCad container
    python3 render3d.py --board 25w --blog FILE.jpg     # also the front view with German labels, for the blog post
    python3 render3d.py --board 25w --only osw-3d-display.png        # one of the images

The views from above leave the display module out, so that the parts below it show; its four standoffs stay. Every
3D model the board uses is in hardware/lib (kicad-3dmodels, osw.3dshapes), so neither the KiCad 3D library nor
KICAD10_3DMODEL_DIR is needed. Each image comes from a temporary copy of the board, without DNP marks or without the
display, saved next to the board so that ${KIPRJMOD} stays the same. Every image has temporary files of its own, so
several runs with --only can go side by side.

The front view takes its scale from the board's front edge in the render (the board's width and thickness), the
heights it marks from the 3D models (layoutcheck.height), and warns if the outline of the render disagrees with
them. Its labels go where the render leaves room.

The screen on the display: KiCad cannot put a picture on a 3D model, so the display view is rendered twice, the
second time with the active area of the module pure green (parts3d.display(key=True)). Where the green appears, the
screen is seen; the four edges of that area, fitted as straight lines, give its corners, and a homography maps the
480 x 320 pixels of the screen into them. The screen glows by itself; the highlights of the glass from the first
render stay on it. The lid of the case hides a little of that area, so there the corners come from a third render,
without the case.
"""
import argparse
import subprocess
import tempfile
from pathlib import Path

import board as bd
import case3d
import kisch as k
import layoutcheck as lc
import parts3d
import pcbnew
from PIL import Image, ImageChops, ImageDraw, ImageFilter, ImageFont
from screen3d import put_screen

L = bd.layout               # the numbers of the board
HW, PCB, IMG = bd.HW, bd.PCB, bd.BOARD.images
UI = HW.parent / "firmware" / "osw" / "docs" / "ui" / ("screen1-5w.png" if bd.BOARD.name == "5w" else "screen1.png")
WIDTH = 1600                # px of the images in the documents
TOP = ["--side", "top", "--zoom", "1.1"]
SLANT = ["--side", "top", "--rotate", "-60,0,20", "--perspective", "--zoom", "1.0"]
FRONT = ["--side", "front", "--zoom", "1.85"]
CASE = ["--side", "top", "--rotate", "-52,0,24", "--perspective", "--zoom", "0.82"]
APART = ["--side", "top", "--rotate", "-60,0,24", "--perspective", "--zoom", f"{0.0021 * L.W:.3f}",
         "--light-camera", "0.45", "--light-side", "0.55"]
VIEWS = {                   # image: (every part fitted, the display shown, camera, how far each part of the case is
    #                         lifted [mm], None without the case)
    "osw-3d.png": (False, False, TOP, None),
    "osw-3d-allbands.png": (True, False, TOP, None),
    "osw-3d-display.png": (True, True, SLANT, None),
    "osw-3d-front.png": (False, True, FRONT, None),
    "osw-3d-case.png": (True, True, CASE, {}),
    "osw-3d-case-open.png": (True, True, APART, {"bottom": -50.0, "speaker": 58.0, "button": 62.0, "lid": 140.0,
                                                 "coupler": 170.0, "knob": 186.0}),
}
SHOWN = 34.0                # mm of the display in the front view, left of its right edge
INK, RUST = (66, 66, 66), (179, 84, 30)
FONTS = (("DejaVuSans.ttf", "DejaVuSans-Bold.ttf"), ("NotoSans-Regular.ttf", "NotoSans-Bold.ttf"),
         ("LiberationSans-Regular.ttf", "LiberationSans-Bold.ttf"), ("arial.ttf", "arialbd.ttf"))
TEXT = {                    # the glass, the tallest toroid, the distance between them, the heat sink; decimal mark
    "en": ("display glass {} mm", "tallest toroid {} mm", "{} mm", "heat sink {} mm, through the lid", "."),
    "de": ("Displayglas {} mm", "höchster Ringkern {} mm", "{} mm", "Kühlkörper {} mm, durch den Deckel", ","),
}
SINK_TOP = parts3d.SK04_SIZE[3] + parts3d.SINK_Z     # the top of the heat sink's fins above the board [mm]


def kicad_render(pcb, camera, size):
    """The render of kicad-cli on a transparent background."""
    with tempfile.TemporaryDirectory() as tmp:
        raw = Path(tmp) / "raw.png"
        subprocess.run([k.KICAD_CLI, "pcb", "render", *camera, "--quality", "high", "--floor",
                        "--background", "transparent", "--width", str(size[0]), "--height", str(size[1]),
                        "-o", str(raw), str(pcb)], check=True, capture_output=True)
        with Image.open(raw) as im:
            return im.convert("RGBA")


def render(pcb, png, camera, key=None, bare=None):
    """Cropped to the board with its soft shadow (± 8 px) and scaled to WIDTH; with key (the board with the green
    active area) the display shows UI; bare is key without the case. The case pulled apart needs a higher frame, and
    goes without its shadow on the floor: the parts would throw one each."""
    size, width = ((2200, 1900), 1200) if camera is APART else ((2600, 1500), WIDTH)
    im = kicad_render(pcb, camera, size)
    if key is not None:
        im = put_screen(im, kicad_render(key, camera, size), Image.open(UI),
                        kicad_render(bare, camera, size) if bare else None)
    alpha = im.getchannel("A")
    if camera is APART:         # only what is solid, with the pixel beside it for a smooth edge
        solid = alpha.point(lambda a: 255 if a >= 250 else 0).filter(ImageFilter.MaxFilter(3))
        alpha = ImageChops.darker(alpha, solid)
        im.putalpha(alpha)
    x0, y0, x1, y1 = alpha.point(lambda a: 255 if a > 6 else 0).getbbox()
    if x0 == 0 or y0 == 0 or x1 == im.width or y1 == im.height:
        print("warning: the picture touches the frame, lower --zoom")
    im = im.crop((max(x0 - 8, 0), max(y0 - 8, 0), min(x1 + 8, im.width), min(y1 + 8, im.height)))
    im = im.resize((width, round(im.height * width / im.width)), Image.LANCZOS)
    im.save(png)
    print(f"{png.relative_to(HW.parent)}: {im.width} x {im.height}")


def font(size, bold=False):
    """The first of FONTS that is installed (DejaVu Sans in the KiCad container, Arial on Windows)."""
    for regular, heavy in FONTS:
        try:
            return ImageFont.truetype(heavy if bold else regular, size)
        except OSError:
            pass
    return ImageFont.load_default(size)        # without umlauts


def free(solid, c0, c1, r0, r1):
    """The longest run of columns c0..c1 that the render leaves empty from row r0 to r1: (first, end)."""
    best, start = (c0, c0), None
    for c in range(c0, c1 + 1):
        empty = c < c1 and solid.crop((c, r0, c + 1, r1)).getbbox() is None
        if empty and start is None:
            start = c
        elif not empty and start is not None:
            if c - start > best[1] - best[0]:
                best = (start, c)
            start = None
    return best


def front(b, pcb, png, blog):
    """The right part of the board straight from the front, with the glass and the tallest toroid marked."""
    fitted = [f for f in b.GetFootprints() if not f.IsDNP()]
    glass = lc.height(next(f for f in fitted if f.GetReference() == "J1005"))
    toroids = [(lc.height(f), f) for f in fitted if "Toroid" in f.GetFPIDAsString()]
    tall, tf = max((t for t in toroids if t[0] is not None), key=lambda t: t[0])
    edge = b.GetBoardEdgesBoundingBox()
    bx0, bx1 = pcbnew.ToMM(edge.GetLeft()), pcbnew.ToMM(edge.GetRight())
    thick = pcbnew.ToMM(b.GetDesignSettings().GetBoardThickness())

    im = kicad_render(pcb, FRONT, (4000, 2200))
    solid = im.getchannel("A").point(lambda a: 255 if a > 128 else 0)
    w, h = im.size
    # the board's front edge: the rows that are solid from one end of the board to the other
    count = [solid.crop((0, y, w, y + 1)).histogram()[255] for y in range(h)]
    full = max(count)
    bottom = max(y for y in range(h) if count[y] >= 0.9 * full) + 1
    left, _, right, _ = solid.crop((0, bottom - 3, w, bottom - 2)).getbbox()
    px = (right - left) / (bx1 - bx0)                           # px per mm, the same across and up
    top = bottom - thick * px                                   # row of the board's top
    col = lambda x: round(left + (x - bx0) * px)
    row = lambda z: round(top - z * px)

    dx1 = L.X0 + L.DISPLAY_AT[0] + L.DISPLAY_SIZE[0]            # right edge of the display module
    crt = tf.GetCourtyard(pcbnew.F_CrtYd).BBox()
    tx0, tx1 = pcbnew.ToMM(crt.GetLeft()), pcbnew.ToMM(crt.GetRight())
    for what, want, x0, x1 in (("display glass", glass, dx1 - SHOWN, dx1),
                               (f"toroid {tf.GetReference()}", tall, tx0, tx1)):
        got = (top - solid.crop((col(x0), 0, col(x1), h)).getbbox()[1]) / px
        if abs(got - want) > 0.2:
            print(f"warning: the front view shows the {what} {got:.2f} mm high, its 3D model {want:.2f} mm")

    c0 = col(dx1 - SHOWN)
    c1 = min(im.getchannel("A").point(lambda a: 255 if a > 6 else 0).getbbox()[2] + 8, w)
    room = max(glass + 4.5, SINK_TOP + 3.5 if L.SINK else 0)    # for the labels above the highest line
    r0 = max(min(solid.crop((c0, 0, c1, h)).getbbox()[1], row(room)) - round(2.5 * px), 0)
    r1 = min(round(bottom + 2.0 * px), h)
    s = WIDTH / (c1 - c0)                                       # image px per render px
    size = (WIDTH, round((r1 - r0) * s))
    base = Image.alpha_composite(Image.new("RGBA", im.size, "white"), im).crop((c0, r0, c1, r1))
    base = base.convert("RGB").resize(size, Image.LANCZOS)
    X = lambda c: (c - c0) * s
    Y = lambda r: (r - r0) * s
    yg, yt = row(glass), row(tall)
    glass_end = c0 + solid.crop((c0, yg + 2, col(dx1 + 1), yg + 3)).getbbox()[2]

    def draw(lang):
        t_glass, t_tall, t_gap, t_sink, mark = TEXT[lang]
        num = lambda v, n: f"{v:.{n}f}".replace(".", mark)
        texts = (t_glass.format(num(glass, 2)), t_tall.format(num(tall, 1)), t_gap.format(num(glass - tall, 1)))
        img = base.copy()
        d = ImageDraw.Draw(img)
        gap = Y(yt) - Y(yg)                                     # between the two lines: a label has to fit into it
        fs, head = min(34, int(gap / 1.25)), min(14, round(gap / 3.5))
        f = font(fs)
        if L.SINK:      # the heat sink, left out of the render: its top over its width, the label above the line
            sx0 = L.X0 + L.SINK[0]
            ys, xs0, xs1 = Y(row(SINK_TOP)), X(col(sx0)), min(X(col(sx0 + L.SINK_SIZE[0])), WIDTH)
            x = xs0
            while x < xs1:
                d.line([(x, ys), (min(x + 16, xs1), ys)], fill=INK, width=3)
                x += 26
            d.text((xs0 + 12, ys - 7), t_sink.format(num(SINK_TOP, 1)), font=f, fill=INK, anchor="ld",
                   stroke_width=4, stroke_fill="white")
        for y in (Y(yg), Y(yt)):                                # dashed, from the end of the glass on
            x = X(glass_end)
            while x < WIDTH:
                d.line([(x, y), (min(x + 16, WIDTH), y)], fill=INK, width=3)
                x += 26
        # both labels at the same x, in the room above the glass and below the toroid
        th = d.textbbox((0, 0), "Ag", font=f)[3]
        g = free(solid, c0, c1, round(yg - (8 + th) / s), round(yg - 6 / s))
        t = free(solid, c0, c1, round(yt + 6 / s), round(yt + (8 + th) / s))
        # the toroid label goes above its line, between the two lines, when the parts leave no room below it
        need = d.textlength(texts[1], font=f) + 24
        above = X(t[1]) - X(t[0]) < need
        if above:
            t = free(solid, c0, c1, round(yt - (8 + th) / s), round(yt - 6 / s))
        x = X(max(g[0], t[0])) + 12
        for text, (_, end) in zip(texts, (g, t)):
            if X(end) - x < d.textlength(text, font=f) + 12:
                print(f"warning: no room for the label '{text}' in the front view")
        d.text((x, Y(yg) - 7), texts[0], font=f, fill=INK, anchor="ld", stroke_width=4, stroke_fill="white")
        d.text((x, Y(yt) - 7 if above else Y(yt) + 7), texts[1], font=f, fill=INK, anchor="ld" if above else "la",
               stroke_width=4, stroke_fill="white")
        # the distance, right of the tallest toroid
        xa = X(col(tx1 + 2.0))
        d.line([(xa, Y(yg) + 4), (xa, Y(yt) - 4)], fill=RUST, width=4)
        for y0, sign in ((Y(yg) + 2, 1), (Y(yt) - 2, -1)):
            d.polygon([(xa, y0), (xa - 8, y0 + sign * head), (xa + 8, y0 + sign * head)], fill=RUST)
        fb = font(fs, bold=True)
        right = xa + 14 + d.textlength(texts[2], font=fb) <= WIDTH - 6
        d.text((xa + 14 if right else xa - 14, (Y(yg) + Y(yt)) / 2), texts[2], font=fb, fill=RUST,
               anchor="lm" if right else "rm")
        return img

    draw("en").save(png)
    print(f"{png.relative_to(HW.parent)}: {size[0]} x {size[1]}, glass {glass:.2f} mm, {tf.GetReference()} {tall:.2f} mm, "
          + (f"heat sink {SINK_TOP:.1f} mm, " if L.SINK else "") + f"{px:.3f} px/mm")
    if blog:
        draw("de").save(blog, quality=82)
        print(f"{blog}: the same with German labels")


def put_case(b, model, lift):
    """Hang the case onto the first mounting hole of the board."""
    hole = b.FindFootprintByReference("H1")
    x, y = (pcbnew.ToMM(v) for v in hole.GetPosition())
    model.write_text(case3d.wrl(bd.BOARD, (x - L.X0, y - L.Y0), pcbnew.ToMM(b.GetDesignSettings().GetBoardThickness()),
                                lift), encoding="utf-8", newline="\n")
    m = pcbnew.FP_3DMODEL()
    m.m_Filename = "${KIPRJMOD}/" + model.name
    hole.Models().push_back(m)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--blog", type=Path, metavar="FILE", help="also write the front view with German labels to FILE")
    ap.add_argument("--only", choices=list(VIEWS), help="only this image")
    args = ap.parse_args()
    for name, (every, display, camera, lift) in VIEWS.items():
        if args.only and name != args.only or lift is not None and not (bd.BOARD.prj / "case").exists():
            continue
        stem = "osw-render-" + Path(name).stem        # next to the board while rendering, every image its own
        tmp = PCB.with_name(stem + ".kicad_pcb")
        try:
            b = pcbnew.LoadBoard(str(PCB))
            for f in b.GetFootprints():
                if every:
                    f.SetDNP(False)
                ms = f.Models()
                for i in range(len(ms)):              # by index: iterating would change copies
                    if ms[i].m_Filename.endswith("/" + parts3d.DISPLAY):
                        ms[i].m_Show = display
                    if camera is FRONT and ms[i].m_Filename.endswith("/" + parts3d.SK04):
                        ms[i].m_Show = False
            if lift is not None:
                put_case(b, PCB.with_name(stem + ".case.wrl"), lift)
            pcbnew.SaveBoard(str(tmp), b)
            if camera is FRONT:
                front(b, tmp, IMG / name, args.blog)
            elif display:                             # the same board once more, the screen green
                model = PCB.with_name(stem + ".key.wrl")      # the display with the green active area
                model.write_text("".join(parts3d.display(key=True)), encoding="utf-8", newline="\n")
                for f in b.GetFootprints():
                    ms = f.Models()
                    for i in range(len(ms)):
                        if ms[i].m_Filename.endswith("/" + parts3d.DISPLAY):
                            ms[i].m_Filename = "${KIPRJMOD}/" + model.name
                key, bare = PCB.with_name(stem + ".key.kicad_pcb"), None
                pcbnew.SaveBoard(str(key), b)
                if lift is not None:                  # and without the case, which hides a little of the screen
                    b.FindFootprintByReference("H1").Models().pop()
                    bare = PCB.with_name(stem + ".bare.kicad_pcb")
                    pcbnew.SaveBoard(str(bare), b)
                render(tmp, IMG / name, camera, key, bare)
            else:
                render(tmp, IMG / name, camera)
        finally:
            for f in PCB.parent.glob(stem + ".*"):
                f.unlink()


if __name__ == "__main__":
    main()
