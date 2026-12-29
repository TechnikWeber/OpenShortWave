"""Labelled pictures of the case of a board, for hardware/CASE.md: what is inside, and how the halves come together.

    .venv/bin/python hardware/tools/schgen/casepics.py --board 25w               # or 5w
    .venv/bin/python hardware/tools/schgen/casepics.py --board 25w --blog FILE   # the inside with German labels

Writes images/osw-case-inside.png and images/osw-case-halves.png of the board from the STL files that case.py wrote, in
about ten seconds, with numpy, Pillow and the fonts of matplotlib. It draws them itself, without a CAD program: the
triangles into a buffer of depths, seen without perspective, shaded by their direction, with a dark line where the depth
or the direction jumps.
"""
import itertools
import math
import sys
from pathlib import Path

import matplotlib
import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).parent))
import case as c                                                    # noqa: E402

FINE = 2                        # drawn this much larger, then reduced
WIDTH, SIDE, SEEN = 1500, 290, 870      # of the picture, of the columns with the labels on both sides, of the part [px]
INK, LINE = (28, 32, 38), (186, 82, 20)
LIGHTS = (((-0.5, -0.6, 1.0), 0.55), ((0.8, 0.3, 0.6), 0.25), ((-0.2, 0.7, -1.0), 0.45), ((0.3, -0.8, -0.5), 0.25))
FONTS = Path(matplotlib.get_data_path()) / "fonts" / "ttf"
# from where the camera looks: x, to the rear, up; for the halves onto the seam of the left one
FROM_ABOVE, FROM_BELOW = (-0.35, -1.0, 0.85), (-0.30, 0.80, -1.0)
SEAM_ABOVE, SEAM_BELOW = (0.55, -1.0, 0.85), (0.50, 0.80, -1.0)
COLOURS = {"bottom": (0.47, 0.52, 0.58), "lid": (0.76, 0.79, 0.81), "button": (0.90, 0.42, 0.12),
           "coupler": (0.42, 0.45, 0.50)}


def triangles(name, shift=0.0):
    """The corners of a part in its place, (n, 3, 3), x to the right, y to the rear, z up; shift: to the right [mm]."""
    part = next(p for p in LISTED["parts"] if p["file"].endswith(f"-{name}.stl"))
    data = (c.OUT / part["file"]).read_bytes()
    raw = np.frombuffer(data, np.dtype([("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")]), offset=84)["v"]
    out = []
    for place in part["places"]:
        m = np.array(place)
        p = raw @ m[:, :3].T + m[:, 3]
        out.append(p * (1, -1, 1) + (shift, 0, 0))
    return np.concatenate(out)


class View:
    """What a camera sees that looks from a direction onto a point, both with y to the rear."""

    def __init__(self, look, middle, scale, size):
        d = np.array(look, float) / np.linalg.norm(look)
        right = np.cross((0, 0, 1), d)
        right /= np.linalg.norm(right)
        self.axes, self.middle = np.stack([right, np.cross(d, right), d]), np.array(middle, float)
        self.scale, (self.w, self.h) = scale * FINE, (size[0] * FINE, size[1] * FINE)
        self.depth = np.full((self.h, self.w), -np.inf)
        self.shade, self.way = np.ones((self.h, self.w, 3)), np.zeros((self.h, self.w, 3))

    def to(self, points):
        p = (np.asarray(points, float) - self.middle) @ self.axes.T
        return np.stack([self.w / 2 + p[..., 0] * self.scale, self.h / 2 - p[..., 1] * self.scale, p[..., 2]], -1)

    def draw(self, tris, colour):
        n = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
        size = np.linalg.norm(n, axis=1)
        tris, n = tris[size > 1e-9], n[size > 1e-9] / size[size > 1e-9, None]
        facing = n @ self.axes[2] > 1e-6
        tris, n = tris[facing], n[facing]
        light = 0.30 + sum(power * np.clip(n @ (np.array(way) / np.linalg.norm(way)), 0, None) for way, power in LIGHTS)
        for p, normal, bright in zip(self.to(tris), n, light):
            (x0, y0, z0), (x1, y1, z1), (x2, y2, z2) = p
            a, b = max(int(min(x0, x1, x2)), 0), min(int(max(x0, x1, x2)) + 2, self.w)
            e, f = max(int(min(y0, y1, y2)), 0), min(int(max(y0, y1, y2)) + 2, self.h)
            area = (x1 - x0) * (y2 - y0) - (x2 - x0) * (y1 - y0)
            if a >= b or e >= f or abs(area) < 1e-9:
                continue
            x, y = np.arange(a, b) + 0.5, np.arange(e, f)[:, None] + 0.5
            u = ((x - x0) * (y2 - y0) - (x2 - x0) * (y - y0)) / area
            v = ((x1 - x0) * (y - y0) - (x - x0) * (y1 - y0)) / area
            z = z0 + u * (z1 - z0) + v * (z2 - z0)
            on = (u >= -1e-9) & (v >= -1e-9) & (u + v <= 1 + 1e-9) & (z > self.depth[e:f, a:b])
            self.depth[e:f, a:b][on] = z[on]
            self.shade[e:f, a:b][on] = np.array(colour) * bright
            self.way[e:f, a:b][on] = normal

    def picture(self):
        """The picture on white: darker where the surroundings lie nearer to the camera, and with lines at the edges."""
        seen = np.isfinite(self.depth)
        depth = np.where(seen, self.depth, 0.0)
        r = int(7 * self.scale)

        def blurred(a):
            s = np.pad(a, ((r + 1, r), (r + 1, r)), mode="edge").cumsum(0).cumsum(1)
            k = 2 * r + 1
            return s[k:, k:] - s[:-k, k:] - s[k:, :-k] + s[:-k, :-k]

        deeper = blurred(depth) / np.maximum(blurred(seen.astype(float)), 1.0) - depth
        shade = self.shade * (1.0 - 0.42 * np.clip(deeper / 14.0, 0.0, 1.0))[..., None]
        edge = np.zeros(seen.shape, bool)
        for axis in (0, 1):
            one, two = (slice(None, -1), slice(1, None)) if axis == 0 else ((slice(None), slice(None, -1)),
                                                                          (slice(None), slice(1, None)))
            jump = np.abs(depth[one] - depth[two]) > 1.6
            bend = (self.way[one] * self.way[two]).sum(-1) < math.cos(math.radians(38))
            line = (seen[one] != seen[two]) | (seen[one] & seen[two] & (jump | bend))
            edge[one] |= line
            edge[two] |= line
        shade[edge] *= 0.45
        shade[~seen & ~edge] = 1.0
        im = Image.fromarray((np.clip(shade, 0, 1) * 255).astype(np.uint8))
        return im.resize((self.w // FINE, self.h // FINE), Image.LANCZOS)


def font(size, bold=False):
    return ImageFont.truetype(str(FONTS / ("DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf")), size)


def column(rows, height):
    """The upper edges of the labels of one side, [(text, x, y of its point, its height)], and the order from the top in
    which the fewest of their lines cross, each as near to its point as the others let it."""
    best = None
    for order in itertools.permutations(rows):
        top, places = 48.0, []
        for _, _, y, high in order:                         # from the top down, then up again from the bottom
            places.append(max(top, y - high / 2))
            top = places[-1] + high + 16
        low = height - 10.0
        for i in reversed(range(len(order))):
            places[i] = min(places[i], low - order[i][3])
            low = places[i] - 16
        lines = [(at + row[3] / 2, row[1], row[2]) for at, row in zip(places, order)]
        crossing = 0
        for (a, x, y), (e, u, v) in itertools.combinations(lines, 2):       # both begin at the edge of the column
            near = min(abs(x), abs(u))
            crossing += (a - e) * (a + (y - a) * near / abs(x) - e - (v - e) * near / abs(u)) < 0
        cost = crossing, sum(abs(a - y) for a, _, y in lines)
        if best is None or cost < best[0]:
            best = cost, list(zip(places, order))
    return best[1]


def scene(title, look, parts, labels):
    """One view with its labels: [(text, point in the frame of the board, "left" or "right")]."""
    solid = [(triangles(name, shift), next(v for part, v in COLOURS.items() if name.startswith(part)))
             for name, shift in parts]
    probe = View(look, (0, 0, 0), 1.0, (0, 0))
    lo, hi = (np.stack([getattr(probe.to(tris), f)((0, 1)) for tris, _ in solid]) for f in ("min", "max"))
    lo, hi = lo.min(0) / FINE, hi.max(0) / FINE
    scale = SEEN / (hi[0] - lo[0])
    height = int((hi[1] - lo[1]) * scale) + 84
    middle = ((lo[0] + hi[0]) / 2, -(lo[1] + hi[1]) / 2 + 12 / scale, 0.0) @ probe.axes
    view = View(look, middle, scale, (WIDTH, height))
    for tris, colour in solid:
        view.draw(tris, colour)
    im = view.picture()
    pen, small = ImageDraw.Draw(im), font(17)
    pen.text((14, 10), title, INK, font(20, bold=True))
    for side in ("left", "right"):
        left, rows = side == "left", []
        edge = SIDE if left else WIDTH - SIDE
        for text, (x, y, z), where in labels:
            if where == side:
                px, py, _ = view.to((x, -y, z)) / FINE
                rows.append((text, px - edge, py, 22 * (text.count("\n") + 1)))
        for at, (text, px, py, high) in column(rows, height):
            pen.line([(edge, at + high / 2), (edge + px, py)], LINE, 2)
            pen.ellipse([edge + px - 4, py - 4, edge + px + 4, py + 4], LINE)
            pen.multiline_text((edge - 8 if left else edge + 8, at + high / 2), text, INK, small,
                               anchor="rm" if left else "lm", align="right" if left else "left", spacing=4)
    return im


def inside(german=False):
    """The lid from below and the bottom from above."""
    w, d, z = c.W, c.H, c.Z_IN
    (sx, sy), r = c.SPEAKER_AT, 0.707 * (c.SPEAKER[0] / 2 + 1)
    dx, dy = c.L.DISPLAY_AT
    left, _, rear, front = c.parts3d.LCM_AA
    rib, height = c.C["ribs"][1][1], c.C["ribs"][1][4]
    lid = [                                                 # English, German, the point, the side of the label
        ("tube over RESET", "Röhrchen über RESET", (*c.place("SW201", *c.SWITCH[:2]), c.SWITCH[2] + 2.5), "right"),
        ("tube over BOOTSEL", "Röhrchen über BOOTSEL", (*c.place("U201", *c.BOOTSEL[:2]), c.BOOTSEL[2] + 2.5), "right"),
        ("collar and four posts\nfor the loudspeaker", "Kragen und vier Schraub-\npunkte für den Lautsprecher",
         (sx - r, sy + r, z - 3.0), "right"),
        ("opening for the display", "Öffnung zum Display", (dx + left, dy + (rear + front) / 2, z), "right"),
        ("holes for the\nelectret microphone", "Löcher für das\nElektretmikrofon",
         (c.place("MK1001", c.MIC[0])[0], d + c.ROOM, c.MIC[1]), "right"),
        ("guides of the buttons", "Führung der Taster", (c.BUTTONS[1][0] + 6.5, c.BUTTONS[1][1] + 6.0, 10.0), "left"),
        ("coupler from the encoder\nto the knob", "Kupplung vom Encoder\nzum Drehknopf", (*c.ENCODER, 17.0), "left"),
        ("ribs keep the top stiff", "Rippen halten den\nDeckel steif", (w - 45.0, rib, height), "left"),
    ]
    if c.L.SINK:
        x, y = c.L.SINK
        lid += [("window for the heat sink", "Fenster für den Kühlkörper", (x + c.L.SINK_SIZE[0], y + 24.0, z), "left"),
                ("wall behind the wide gap in\nthe fins, against fingers",
                 "Wand hinter der Lücke der\nKühlrippen, gegen Finger", (x + 40.0, y + 0.5, z - 14.0), "left")]
    under = min(c.L.DISPLAY_HOLES, key=lambda r: c.AT[r][0] + abs(c.AT[r][1] - d / 2) / 9)
    port = c.place("J903", (c.HEADER[0] + c.HEADER[1]) / 2, c.HEADER[3])
    block = max(u for side, u in c.C["screws"] if side == "right")
    bottom = [
        ("bosses with threaded inserts\nunder the holes of the board",
         "Schraubdome mit Gewinde-\neinsätzen unter den\nLöchern der Platine", (*c.BOARD_HOLES["H1"], -4.0), "left"),
        ("rings under the standoffs\nof the display", "Ringe unter den Abstands-\nhaltern des Displays",
         (c.AT[under][0] - 4.0, c.AT[under][1], -0.5), "left"),
        ("tongues close the walls\nunder the jacks", "Zungen schließen die Wand\nunter den Buchsen",
         (c.FRONT_JACKS[0], d + 2.0, -1.0), "left"),
        ("blocks for the screws\nof the lid", "Blöcke für die Schrauben\ndes Deckels", (w - 4.0, block, -1.0), "right"),
        ("groove: cut out here for\nthe accessory port", "Rille: hier ausschneiden für\ndie Zubehörbuchse",
         (*port, c.Z_FLOOR), "right"),
        ("ridges hold the lid\nat the front", "Rasten halten den\nDeckel vorn", (c.C["snaps"][-1], d + 1.5, c.SNAP[1]),
         "right"),
    ]
    say = [[(row[1 if german else 0], *row[2:]) for row in rows] for rows in (lid, bottom)]
    names = ("Deckel von innen", "Unterteil von oben") if german else ("the lid from inside", "the bottom from above")
    whole = [("lid", 0.0), ("button", 0.0), ("coupler", 0.0)]
    return stack(scene(f"{RADIO}: {names[0]}", FROM_BELOW, whole, say[0]),
                 scene(f"{RADIO}: {names[1]}", FROM_ABOVE, [("bottom", 0.0)], say[1]))


def halves():
    """The optional halves of the lid from below and of the bottom from above, pulled apart."""
    d, z, apart = c.H, c.Z_IN, 26.0
    thick, high_lid, high_bottom = c.FLANGE
    screws, tip = c.C["flange_screws"], c.CONE[1]
    cone = lambda ys: ((ys[0] + ys[1]) / 2, (ys[-2] + ys[-1]) / 2)                          # noqa: E731
    lid = [
        ("four screws M3 × 10 with nuts\nhold the halves together",
         (c.SPLIT_LID, screws["lid"][1], z - high_lid + 4.2), "right"),
        ("two cones on the left half\ncentre the right one",
         (c.SPLIT_LID + tip, cone(screws["lid"])[1], z - high_lid + 4.2), "right"),
        ("a flange inside on each half", (c.SPLIT_LID + thick + apart, cone(screws["lid"])[0], z - high_lid), "left"),
        ("a fine groove outside\nmakes a line of the seam", (c.SPLIT_LID + apart, d + c.OUTER, 9.0), "left"),
    ]
    bottom = [
        ("the bottom is cut at another\nplace than the lid, so that\nno gap goes through",
         (c.SPLIT_BOTTOM + apart, d + 1.0, c.Z_BASE + 2.0), "right"),
        ("pockets for the nuts", (c.SPLIT_BOTTOM - thick + 0.8, screws["bottom"][2], c.Z_FLOOR + high_bottom), "left"),
        ("cones", (c.SPLIT_BOTTOM + tip, cone(screws["bottom"])[1], c.Z_FLOOR + high_bottom / 2), "left"),
    ]
    pair = lambda name: [(f"{name}-left", 0.0), (f"{name}-right", apart)]                   # noqa: E731
    return stack(scene(f"{RADIO}: the lid in halves, from inside", SEAM_BELOW, pair("lid"), lid),
                 scene(f"{RADIO}: the bottom in halves", SEAM_ABOVE, pair("bottom"), bottom))


def stack(*pictures):
    out = Image.new("RGB", (WIDTH, sum(p.height for p in pictures)), "white")
    y = 0
    for p in pictures:
        out.paste(p, (0, y))
        y += p.height
    return out


LISTED = c.json.loads((c.OUT / "case.json").read_text(encoding="utf-8"))
RADIO = c.BOARD.name.replace("w", " W")

if __name__ == "__main__":
    if "--blog" in sys.argv:
        path = Path(sys.argv[sys.argv.index("--blog") + 1])
        inside(german=True).save(path, quality=88)
        print(path)
    else:
        for file, draw in (("osw-case-inside.png", inside), ("osw-case-halves.png", halves)):
            path = c.BOARD.prj / "images" / file
            draw().save(path, optimize=True)
            print(f"{path.relative_to(c.boards.HW.parent)}: {path.stat().st_size // 1024} kB")
