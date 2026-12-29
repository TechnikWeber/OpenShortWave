"""The case of a board in the 3D view and in the 3D images: export3d.py and render3d.py take it from here. It reads the
STL files and case.json that case.py wrote, with nothing but Python, as the KiCad container has neither a CAD program
nor numpy.

parts() gives the triangles of every part in its place, in mm in the frame of the board (x to the right, y towards its
front edge, z up from its underside); smooth() the normals that make a round face look round; wrl() a VRML model for
KiCad, which hangs on a footprint.
"""
import json
import math
import struct

import parts3d
import toroid3d as t3

WHOLE = ("bottom", "lid", "button", "knob")     # without what is optional: the halves, the raised knob
INK = (0.13, 0.14, 0.16)                # of the letters in the lid, as if they were filled with paint
CREASE = math.cos(math.radians(30))     # faces that meet at less than this angle belong to one round surface


def read_stl(path):
    """The corners of every triangle of a binary STL file."""
    data = path.read_bytes()
    count = struct.unpack_from("<I", data, 80)[0]
    return [(v[0:3], v[3:6], v[6:9]) for v in struct.iter_unpack("<12x9f2x", data[84:84 + 50 * count])]


def parts(board):
    """[(name, colour, triangles)] of the whole case and its loudspeaker, as they are put together; nothing for a board
    without a case."""
    folder = board.prj / "case"
    if not (folder / "case.json").exists():
        return []
    listed = json.loads((folder / "case.json").read_text(encoding="utf-8"))
    out = []
    for part in listed["parts"]:
        if part["name"] not in WHOLE:
            continue
        tris = read_stl(folder / part["file"])
        placed = []
        for (a, b, c, d), (e, f, g, h), (i, j, k, l) in part["places"]:
            placed += [tuple((a * x + b * y + c * z + d, e * x + f * y + g * z + h, i * x + j * y + k * z + l)
                             for x, y, z in t) for t in tris]
        if part["name"] == "lid":
            letters, placed = lettering(placed, listed["engraved"])
            out.append(("lid", INK, letters))
        out.append((part["name"], tuple(part["colour"]), placed))
    kind, (x, y, z) = listed["speaker"]["type"], listed["speaker"]["at"]
    for points, faces, colour in parts3d.speaker(kind):
        placed = [(x + px, y - py, z + pz) for px, py, pz in points]
        out.append(("speaker", colour, [(placed[f[0]], placed[f[i]], placed[f[i + 1]]) for f in faces
                                        for i in range(1, len(f) - 1)]))
    return out


def lettering(tris, depth):
    """The letters, engraved that deep into the outer faces of the part: their floors and their walls, which stand
    upright on the face, while the chamfers of the holes slope; and the rest of its triangles."""
    points = [p for t in tris for p in t]
    faces = [(i, end, end + deep) for i in range(3)
             for end, deep in ((min(p[i] for p in points), depth), (max(p[i] for p in points), -depth))]
    letters, rest = [], []
    for t in tris:
        (letters if any(engraved(t, *face) for face in faces) else rest).append(t)
    return letters, rest


def engraved(t, i, outer, floor):
    """Whether a triangle is part of a letter in the outer face across the axis i."""
    at = [p[i] for p in t]
    if min(abs(v - floor) for v in at) > 1e-3 or any((v - floor) * (outer - floor) < -1e-3 or
                                                     (v - outer) * (floor - outer) < -1e-3 for v in at):
        return False
    if max(abs(v - floor) for v in at) < 1e-3:
        return True
    j, k = (i + 1) % 3, (i + 2) % 3
    (a, b, c), long = t, max(math.dist(p, q) for p, q in zip(t, t[1:] + t[:1]))
    flat = (b[j] - a[j]) * (c[k] - a[k]) - (b[k] - a[k]) * (c[j] - a[j])         # its area as seen on the face, twice
    return abs(flat) < 0.02 * long * abs(outer - floor)


def smooth(tris):
    """(points, normals, triangles as three numbers of points each): at a point, the faces that meet at less than CREASE
    share their normal, those behind an edge have their own point. The corners of a triangle run anticlockwise, seen
    from outside, in a right-handed frame."""
    faces, at = [], {}
    for t in tris:
        keys = tuple(tuple(round(c, 7) for c in p) for p in t)
        (ax, ay, az), (bx, by, bz), (cx, cy, cz) = t
        ux, uy, uz, vx, vy, vz = bx - ax, by - ay, bz - az, cx - ax, cy - ay, cz - az
        n = uy * vz - uz * vy, uz * vx - ux * vz, ux * vy - uy * vx
        size = math.sqrt(n[0] * n[0] + n[1] * n[1] + n[2] * n[2])
        if size == 0.0 or len(set(keys)) < 3:
            continue
        for key in keys:
            at.setdefault(key, []).append(len(faces))
        faces.append((keys, (n[0] / size, n[1] / size, n[2] / size), n))
    points, normals, index, out = [], [], {}, []
    for keys, (x, y, z), _ in faces:
        corners = []
        for key in keys:
            own = key, round(x, 3), round(y, 3), round(z, 3)
            if own not in index:
                s = [0.0, 0.0, 0.0]
                for g in at[key]:
                    _, (a, b, c), big = faces[g]
                    if a * x + b * y + c * z > CREASE:
                        s = [s[0] + big[0], s[1] + big[1], s[2] + big[2]]
                size = math.sqrt(s[0] * s[0] + s[1] * s[1] + s[2] * s[2])
                index[own] = len(points)
                points.append(key)
                normals.append((s[0] / size, s[1] / size, s[2] / size))
            corners.append(index[own])
        out.append(tuple(corners))
    return points, normals, out


def wrl(board, at, thickness, lift):
    """The case as a VRML model for a footprint at the point at on the board, unturned, on a board of that thickness:
    its frame has y to the rear and z = 0 on top of the board. lift: {name: mm} moves a part up or down."""
    text = ["#VRML V2.0 utf8\n"]
    for name, colour, tris in parts(board):
        index, faces = {}, []
        for t in tris:
            faces.append(tuple(index.setdefault((round(x - at[0], 3), round(at[1] - y, 3),
                                                 round(z - thickness + lift.get(name, 0.0), 3)), len(index))
                               for x, y, z in t))
        text.append(t3.shape(list(index), [f for f in faces if len(set(f)) == 3], colour, spec=0.08, shine=0.15,
                             crease=0.5))
    return "".join(text)
