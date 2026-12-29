"""3D models of a board for the viewer on the web page (web/3d): one GLB file for each object that the viewer shows or
hides, and models.json, which lists them. The page has a switch between the two boards.

    python3 export3d.py --board 25w         # in the KiCad container; writes web/3d/models/25w/
    python3 export3d.py --board 5w          # ... and web/3d/models/5w/

- board.glb.gz: the bare board with solder mask and silkscreen, without any part;
- parts.glb.gz: the parts of the first build, but the display module and the heat sink;
- display.glb.gz: the 4" display module; models.json gives the corners of its active area and the six screens of the
  planned GUI (firmware/osw/docs/ui, from firmware/osw/tools/ui_mockup.py), which this script copies to
  web/3d/models/ui, as both boards share them, and the viewer shows on the display;
- heatsink.glb.gz, only of the 25 W board: the heat sink of the PA, so that the viewer can show the four stages under
  it;
- allbands.glb.gz, of the 25 W board: the parts that the first build leaves out (DNP), but the accessory port: the
  transmitter stages of 80 and 40 m with their networks and relays, the loudspeaker amplifier, the internal microphone
  and the few fallbacks (U105, U202, the snubber R709 and C712), so that the viewer shows the board with every band. The
  5 W board is built with every band: what else it leaves out is fallbacks.glb.gz, hidden at the start;
- accessory.glb.gz: the accessory port, J903 on the bottom with its parts, which the first build leaves out (ACC_PORT in
  design.py): the parts of the sheet RF out that are not fitted. Hidden at the start. Once the port is fitted, its parts
  belong to parts.glb.gz, and this object is left out;
- case-bottom.glb.gz, case-lid.glb.gz, case-buttons.glb.gz, case-knob.glb.gz (with the coupler to the encoder) and
  case-speaker.glb.gz: the printed case (case.py, hardware/CASE.md), from the STL files in the folder case of the board,
  which case3d.py reads. They have "set": "case" in models.json: the viewer gives them a row of their own, hidden at
  the start.

kicad-cli exports each object from a temporary copy of the board in which only its 3D models are shown (a model hidden
in KiCad, such as the variants of the Pico's model, stays hidden), saved next to the board so that ${KIPRJMOD} stays the
same. Its GLB keeps every face of a model as a part of its own, some 18 000 for the board: far too many draw calls for a
phone. This script merges them into one mesh per colour, in pieces of at most 65 535 points, stores the points in
16 bits and the normals in 8 (KHR_mesh_quantization), makes the materials plastic instead of the metal kicad-cli writes,
moves the board's centre to the origin and compresses the file with gzip, which the viewer undoes (DecompressionStream).
Every object shares that frame: x to the right, y up from the bottom of the board, z towards its front edge, in metres.

The pads are left out: they lie under the parts nearly everywhere, and with their holes they would add half as many
triangles again. kicad-cli writes the colours of the 3D models linear, as glTF wants them, but those of the board's
layers (FR4, solder mask, silkscreen) as they are seen; this script converts the latter, and it makes the mask and the
silkscreen opaque: their transparency only showed the copper under them, which is not exported.

The workflow flasher.yml runs this script for both boards on every change of one of them and publishes the files with
the web page; they are not in the repository. To look at them before: python3 -m http.server -d web, then
http://localhost:8000/3d/ (the 5 W board: http://localhost:8000/3d/?board=5w).
"""
import array
import gzip
import json
import os
import shutil
import struct
import subprocess
import sys
import time

import boards
import case3d
import kisch as k
import parts3d
import pcbnew

HW, PCB = boards.HW, boards.this().pcb
MODELS = HW.parent / "web" / "3d" / "models"
OUT = MODELS / boards.this().name
DISPLAY = "/" + parts3d.DISPLAY
UI = HW.parent / "firmware" / "osw" / "docs" / "ui"
FIRST = "screen1-5w.png" if boards.this().name == "5w" else "screen1.png"       # it shows the power of the radio
SCREENS = ((FIRST, "Receive", "Empfang"), ("screen2.png", "Transmit", "Senden"), ("screen3.png", "FT8", "FT8"),
           ("screen4.png", "CW", "CW"), ("screen5.png", "Bands", "Bänder"), ("screen6.png", "Self-test", "Selbsttest"))
HEATSINK = "/" + parts3d.SK04
ACCESSORY = "rfout.kicad_sch"   # the sheet of the accessory port; the parts it leaves out there are the port's


def accessory(f):
    """A part of the accessory port that the first build leaves out."""
    return f.IsDNP() and f.GetSheetfile() == ACCESSORY


OBJECTS = (                 # file, name in English and German, shown at the start, the 3D models it takes
                            # (footprint, model file), kicad-cli options; in this order in the viewer
    ("board.glb.gz", "Board", "Platine", True, lambda f, model: False,
     ["--no-components", "--include-soldermask", "--include-silkscreen"]),
    ("parts.glb.gz", "Parts", "Bauteile", True, lambda f, model: not model.endswith((DISPLAY, HEATSINK)),
     ["--no-dnp", "--no-board-body"]),
    ("display.glb.gz", "Display", "Display", True, lambda f, model: model.endswith(DISPLAY),
     ["--no-dnp", "--no-board-body"]),
    ("heatsink.glb.gz", "Heat sink", "Kühlkörper", True, lambda f, model: model.endswith(HEATSINK),
     ["--no-dnp", "--no-board-body"]),
    (("fallbacks.glb.gz", "Not fitted", "Unbestückt", False) if boards.this().name == "5w" else
     ("allbands.glb.gz", "All bands", "Alle Bänder", True))
    + (lambda f, model: f.IsDNP() and not accessory(f) and not model.endswith(DISPLAY), ["--no-board-body"]),
    ("accessory.glb.gz", "Accessory port", "Zubehörbuchse", False, lambda f, model: accessory(f),
     ["--no-board-body"]),
)
CASE = (                    # the objects of the case: file, name in English and German, the parts of case.py in it
    ("case-bottom.glb.gz", "Bottom", "Unterteil", ("bottom",)),
    ("case-lid.glb.gz", "Lid", "Deckel", ("lid",)),
    ("case-buttons.glb.gz", "Buttons", "Taster", ("button",)),
    ("case-knob.glb.gz", "Knob", "Drehknopf", ("knob", "coupler")),
    ("case-speaker.glb.gz", "Loudspeaker", "Lautsprecher", ("speaker",)),
)
ROUGHNESS = 0.6             # of the plastic materials
CHUNK = 65535               # points in one piece of a mesh: its indices fit in 16 bits and stay below 65 535,
                            # which WebGL 2 reserves (primitive restart)

TYPECODE = {5120: "b", 5121: "B", 5122: "h", 5123: "H", 5125: "I", 5126: "f"}
WIDTH = {"SCALAR": 1, "VEC2": 2, "VEC3": 3, "VEC4": 4}
IDENTITY = ((1.0, 0.0, 0.0, 0.0), (0.0, 1.0, 0.0, 0.0), (0.0, 0.0, 1.0, 0.0))


# ---------------------------------------------------------------------------------------------------- reading a GLB
def read_glb(path):
    """The JSON part and the binary part of a GLB file."""
    data = path.read_bytes()
    magic, version, length = struct.unpack_from("<4sII", data, 0)
    if magic != b"glTF" or version != 2:
        sys.exit(f"{path}: not a GLB file of glTF 2.0")
    gltf, binary, at = None, b"", 12
    while at < length:
        size, kind = struct.unpack_from("<I4s", data, at)
        chunk = data[at + 8:at + 8 + size]
        if kind == b"JSON":
            gltf = json.loads(chunk)
        elif kind == b"BIN\x00":
            binary = chunk
        at += 8 + size
    return gltf, binary


def values(gltf, binary, index):
    """The values of an accessor as one flat array."""
    acc = gltf["accessors"][index]
    view = gltf["bufferViews"][acc["bufferView"]]
    code, width = TYPECODE[acc["componentType"]], WIDTH[acc["type"]]
    size = array.array(code).itemsize * width
    start = view.get("byteOffset", 0) + acc.get("byteOffset", 0)
    stride = view.get("byteStride") or size
    out = array.array(code)
    if stride == size:
        out.frombytes(binary[start:start + acc["count"] * size])
    else:
        for i in range(acc["count"]):
            out.frombytes(binary[start + i * stride:start + i * stride + size])
    if sys.byteorder != "little":
        out.byteswap()
    return out


def matrix(node):
    """The transform of a node as 3 rows of 4: the 3 x 3 part and the translation."""
    if "matrix" in node:                                    # column major
        m = node["matrix"]
        return tuple((m[i], m[4 + i], m[8 + i], m[12 + i]) for i in range(3))
    x, y, z, w = node.get("rotation", (0.0, 0.0, 0.0, 1.0))
    sx, sy, sz = node.get("scale", (1.0, 1.0, 1.0))
    t = node.get("translation", (0.0, 0.0, 0.0))
    r = ((1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)),
         (2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)),
         (2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)))
    return tuple((r[i][0] * sx, r[i][1] * sy, r[i][2] * sz, t[i]) for i in range(3))


def compose(a, b):
    """The transform a after b."""
    return tuple(tuple(sum(a[i][n] * b[n][j] for n in range(3)) + (a[i][3] if j == 3 else 0.0) for j in range(4))
                 for i in range(3))


def normal_matrix(m):
    """The cofactors of the 3 x 3 part, signed like its determinant: they turn normals as the inverse transpose."""
    (a, b, c, _), (d, e, f, _), (g, h, i, _) = m
    cof = ((e * i - f * h, f * g - d * i, d * h - e * g),
           (c * h - b * i, a * i - c * g, b * g - a * h),
           (b * f - c * e, c * d - a * f, a * e - b * d))
    sign = 1.0 if a * cof[0][0] + b * cof[0][1] + c * cof[0][2] >= 0 else -1.0
    return tuple(tuple(sign * v for v in row) for row in cof)


def meshes(gltf):
    """(transform, mesh, name) of every node of the scene that has a mesh; the name is that of the node under the
    root it hangs from, the reference of a footprint for the parts."""
    out = []

    def visit(index, parent, name):
        node = gltf["nodes"][index]
        m = compose(parent, matrix(node))
        if "mesh" in node:
            out.append((m, node["mesh"], name))
        for child in node.get("children", []):
            visit(child, m, name or gltf["nodes"][child].get("name", ""))

    for root in gltf["scenes"][gltf.get("scene", 0)]["nodes"]:
        visit(root, IDENTITY, "")
    return out


def linear(c):
    """A colour channel as it is seen (sRGB) made linear."""
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


# -------------------------------------------------------------------------------------------------------- merging
class Piece:
    """Points, normals and triangles of one colour, at most CHUNK points."""

    def __init__(self):
        self.points, self.normals, self.indices, self.index = array.array("f"), array.array("f"), array.array("H"), {}


def merge(gltf, binary, centre, refs):
    """The triangles of the scene by colour, {colour: [Piece]}, in the frame of the board; refs are the references
    of the footprints, which tell the parts from the layers of the board."""
    colours, cache = {}, {}

    def colour(material, part):
        pbr = gltf["materials"][material].get("pbrMetallicRoughness", {}) if material is not None else {}
        r, g, b, a = pbr.get("baseColorFactor", (0.8, 0.8, 0.8, 1.0))
        if not part:
            r, g, b, a = linear(r), linear(g), linear(b), 1.0
        return tuple(round(v, 4) for v in (r, g, b, a))

    def get(index):
        if index not in cache:
            cache[index] = values(gltf, binary, index)
        return cache[index]

    for n, (m, mesh, name) in enumerate(meshes(gltf)):
        nm = normal_matrix(m)
        for prim in gltf["meshes"][mesh]["primitives"]:
            if prim.get("mode", 4) != 4:                    # triangles only
                continue
            pa, na = prim["attributes"]["POSITION"], prim["attributes"].get("NORMAL")
            pos, nrm = get(pa), get(na) if na is not None else None
            idx = get(prim["indices"]) if "indices" in prim else range(len(pos) // 3)
            pieces = colours.setdefault(colour(prim.get("material"), name in refs), [Piece()])
            piece = pieces[-1]
            for t in range(0, len(idx) - 2, 3):
                tri = [(n, pa, na, v) for v in idx[t:t + 3]]
                if len(piece.index) + sum(key not in piece.index for key in tri) > CHUNK:
                    piece = Piece()
                    pieces.append(piece)
                for key in tri:
                    i = piece.index.get(key)
                    if i is None:
                        i = piece.index[key] = len(piece.index)
                        v = key[3]
                        x, y, z = pos[3 * v:3 * v + 3]
                        piece.points.extend([m[r][0] * x + m[r][1] * y + m[r][2] * z + m[r][3] - centre[r]
                                             for r in range(3)])
                        if nrm is None:
                            piece.normals.extend((0.0, 1.0, 0.0))
                        else:
                            a, b, c = nrm[3 * v:3 * v + 3]
                            u = [nm[r][0] * a + nm[r][1] * b + nm[r][2] * c for r in range(3)]
                            length = (u[0] * u[0] + u[1] * u[1] + u[2] * u[2]) ** 0.5 or 1.0
                            piece.normals.extend([w / length for w in u])
                    piece.indices.append(i)
    return {col: [p for p in pieces if p.index] for col, pieces in colours.items()}


def case_pieces(parts, names):
    """The parts of the case with these names by colour, as merge() gives those of the board."""
    layout, colours = boards.this().part("layout"), {}
    for name, colour, tris in parts:
        if name not in names:
            continue
        # the frame of the board (y to the front, z up) turned into that of the models (y up, z to the front)
        points, normals, faces = case3d.smooth([[((x - layout.W / 2) / 1000, z / 1000, (y - layout.H / 2) / 1000)
                                                 for x, y, z in t] for t in tris])
        pieces = colours.setdefault((*(round(linear(c), 4) for c in colour), 1.0), [Piece()])
        for face in faces:
            piece = pieces[-1]
            if len(piece.index) + sum((name, i) not in piece.index for i in face) > CHUNK:
                piece = Piece()
                pieces.append(piece)
            for i in face:
                if (name, i) not in piece.index:
                    piece.index[name, i] = len(piece.index)
                    piece.points.extend(points[i])
                    piece.normals.extend(normals[i])
                piece.indices.append(piece.index[name, i])
    return colours


def screen_corners(colours):
    """The face of the display's active area in the frame of the board, its corners from the back left clockwise
    (seen from above), as the screen is read from the front edge: the colour whose extent is that of the active area
    (parts3d.LCM_AA), at its highest points."""
    a0, a1, b0, b1 = parts3d.LCM_AA
    long, short = (a1 - a0) / 1000, (b1 - b0) / 1000
    for pieces in colours.values():
        xs = [v for p in pieces for v in p.points[0::3]]
        ys = [v for p in pieces for v in p.points[1::3]]
        zs = [v for p in pieces for v in p.points[2::3]]
        if abs(max(xs) - min(xs) - long) < 3e-4 and abs(max(zs) - min(zs) - short) < 3e-4:
            y = max(ys)
            x0, x1, z0, z1 = min(xs), max(xs), min(zs), max(zs)
            return [[round(x, 6), round(y, 6), round(z, 6)] for x, z in ((x0, z0), (x1, z0), (x1, z1), (x0, z1))]
    sys.exit("export3d: the active area of the display is not in its model")


# -------------------------------------------------------------------------------------------------------- writing
def write_glb(path, name, colours):
    """One mesh with a piece of each colour; points as 16-bit integers that the node scales back to metres."""
    pieces = [p for ps in colours.values() for p in ps]
    if not pieces:
        sys.exit(f"{path}: kicad-cli exported nothing")
    lo = [min(min(p.points[i::3]) for p in pieces) for i in range(3)]
    hi = [max(max(p.points[i::3]) for p in pieces) for i in range(3)]
    step = max(h - l for l, h in zip(lo, hi)) / 65535 or 1.0       # the same in every direction: normals stay true
    blob, views, accessors, prims, materials = bytearray(), [], [], [], []

    def add(data, stride=None, target=None):
        while len(blob) % 4:
            blob.append(0)
        view = {"buffer": 0, "byteOffset": len(blob), "byteLength": len(data)}
        if stride:
            view["byteStride"] = stride
        if target:
            view["target"] = target
        blob.extend(data)
        views.append(view)
        return len(views) - 1

    triangles = 0
    for col, parts in sorted(colours.items()):
        mat = {"pbrMetallicRoughness": {"baseColorFactor": list(col), "metallicFactor": 0.0,
                                        "roughnessFactor": ROUGHNESS}, "doubleSided": True}
        if col[3] < 1.0:
            mat["alphaMode"] = "BLEND"
        materials.append(mat)
        for p in parts:
            count = len(p.index)
            q = array.array("H")
            for v in range(count):
                q.extend(round((p.points[3 * v + i] - lo[i]) / step) for i in range(3))
                q.append(0)                                 # padding to 8 bytes a point
            nq = array.array("b")
            for v in range(count):
                nq.extend(max(-127, min(127, round(p.normals[3 * v + i] * 127))) for i in range(3))
                nq.append(0)                                # padding to 4 bytes a normal
            iq = array.array("H", p.indices)
            if sys.byteorder != "little":
                for a in (q, nq, iq):
                    a.byteswap()
            qmin = [min(q[i::4]) for i in range(3)]
            qmax = [max(q[i::4]) for i in range(3)]
            accessors.append({"bufferView": add(q.tobytes(), 8, 34962), "componentType": 5123, "count": count,
                              "type": "VEC3", "min": qmin, "max": qmax})
            accessors.append({"bufferView": add(nq.tobytes(), 4, 34962), "componentType": 5120, "normalized": True,
                              "count": count, "type": "VEC3"})
            accessors.append({"bufferView": add(iq.tobytes(), None, 34963), "componentType": 5123,
                              "count": len(iq), "type": "SCALAR"})
            prims.append({"attributes": {"POSITION": len(accessors) - 3, "NORMAL": len(accessors) - 2},
                          "indices": len(accessors) - 1, "material": len(materials) - 1, "mode": 4})
            triangles += len(iq) // 3
    while len(blob) % 4:
        blob.append(0)
    gltf = {"asset": {"version": "2.0", "generator": "OpenShortWave export3d.py, from KiCad " + pcbnew.Version()},
            "extensionsUsed": ["KHR_mesh_quantization"], "extensionsRequired": ["KHR_mesh_quantization"],
            "scene": 0, "scenes": [{"nodes": [0]}],
            "nodes": [{"name": name, "mesh": 0, "translation": lo, "scale": [step] * 3}],
            "meshes": [{"name": name, "primitives": prims}], "materials": materials, "accessors": accessors,
            "bufferViews": views, "buffers": [{"byteLength": len(blob)}]}
    js = json.dumps(gltf, separators=(",", ":")).encode()
    js += b" " * (-len(js) % 4)
    glb = (struct.pack("<4sII", b"glTF", 2, 12 + 8 + len(js) + 8 + len(blob))
           + struct.pack("<I4s", len(js), b"JSON") + js + struct.pack("<I4s", len(blob), b"BIN\x00") + blob)
    path.write_bytes(gzip.compress(glb, 9, mtime=0))
    return triangles, len(glb)


# ----------------------------------------------------------------------------------------------------------- main
def commit():
    """The commit the files come from, for the viewer's footnote."""
    if os.environ.get("GITHUB_SHA"):
        return os.environ["GITHUB_SHA"][:7]
    try:
        return subprocess.run(["git", "-C", str(HW), "rev-parse", "--short", "HEAD"], capture_output=True,
                              text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return None


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    tmp = PCB.with_name("osw-export.kicad_pcb")
    raw = OUT / "kicad.glb"
    board = pcbnew.LoadBoard(str(PCB))
    edge = board.GetBoardEdgesBoundingBox()
    centre = (pcbnew.ToMM(edge.GetCenter().x) / 1000, 0.0, pcbnew.ToMM(edge.GetCenter().y) / 1000)
    refs = {f.GetReference() for f in board.GetFootprints()}
    listed = []
    try:
        for file, en, de, shown, show, options in OBJECTS:
            b = pcbnew.LoadBoard(str(PCB))
            models = 0
            for f in b.GetFootprints():
                ms = f.Models()
                for i in range(len(ms)):                    # by index: iterating would change copies
                    ms[i].m_Show = ms[i].m_Show and show(f, ms[i].m_Filename)    # hidden in KiCad: stays hidden
                    models += ms[i].m_Show
            if not models and "--no-board-body" in options:
                print(f"{file}: no 3D model, left out")    # the 5 W board has no heat sink
                continue
            pcbnew.SaveBoard(str(tmp), b)
            run = subprocess.run([k.KICAD_CLI, "pcb", "export", "glb", "-f", *options, "-o", str(raw), str(tmp)],
                                 capture_output=True, text=True)
            if run.returncode:
                sys.exit(f"kicad-cli failed for {file}:\n{run.stdout}{run.stderr}")
            gltf, binary = read_glb(raw)
            colours = merge(gltf, binary, centre, refs)
            triangles, unpacked = write_glb(OUT / file, file.split(".")[0], colours)
            size = (OUT / file).stat().st_size
            print(f"{(OUT / file).relative_to(HW.parent)}: {size / 1e6:.1f} MB ({unpacked / 1e6:.1f} MB unpacked), "
                  f"{triangles} triangles in {sum(len(p) for p in colours.values())} pieces of {len(colours)} "
                  f"colours (kicad-cli: {raw.stat().st_size / 1e6:.1f} MB, "
                  f"{sum(len(m['primitives']) for m in gltf['meshes'])} parts)")
            entry = {"file": file, "en": en, "de": de, "shown": shown, "bytes": size, "triangles": triangles}
            if file == "display.glb.gz":            # the planned screens on its active area
                (MODELS / "ui").mkdir(exist_ok=True)
                for png, _, _ in SCREENS:
                    shutil.copyfile(UI / png, MODELS / "ui" / png)
                entry["screen"] = {"corners": screen_corners(colours),
                                   "images": [{"file": "../ui/" + png, "en": s_en, "de": s_de}
                                              for png, s_en, s_de in SCREENS]}
            listed.append(entry)
    finally:
        for f in PCB.parent.glob("osw-export.*"):
            f.unlink()
        raw.unlink(missing_ok=True)
    parts = case3d.parts(boards.this())
    for file, en, de, names in CASE if parts else ():
        triangles, unpacked = write_glb(OUT / file, file.split(".")[0], case_pieces(parts, names))
        size = (OUT / file).stat().st_size
        print(f"{(OUT / file).relative_to(HW.parent)}: {size / 1e6:.2f} MB ({unpacked / 1e6:.1f} MB unpacked), "
              f"{triangles} triangles")
        listed.append({"file": file, "en": en, "de": de, "shown": False, "set": "case", "bytes": size,
                       "triangles": triangles})
    tb = board.GetTitleBlock()
    (OUT / "models.json").write_text(json.dumps(
        {"board": tb.GetTitle(), "revision": tb.GetRevision(), "date": time.strftime("%Y-%m-%d"),
         "commit": commit(), "objects": listed}, indent=1) + "\n", encoding="utf-8")
    print(f"{(OUT / 'models.json').relative_to(HW.parent)}: {len(listed)} objects")


if __name__ == "__main__":
    main()
