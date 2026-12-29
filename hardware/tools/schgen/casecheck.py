"""The check of a case, for case.py --check. It looks at the files in the folder case of the board, not at the script
that made them, and needs numpy but no CAD program:

- they belong to the board as it is: case.json keeps the places and the numbers they were built from;
- every printed part is one closed body, so that a slicer takes it as it is;
- no part needs supports: every face that hangs over more than 45° is a bridge short enough to print in the air;
- the bottom, the lid, the buttons, the knob and the loudspeaker have room to every part of the board, on the way of the
  lid down over the board too: at each point, the lowest place of the lid is above the highest of the parts under it,
  and the parts are above the bottom. The knob is compared without the encoder that it sits on. The parts come from
  web/3d/models, where export3d.py writes them (hardware/README.md); without them this step is left out, and the check
  says so.
"""
import gzip
import json
import math
import struct

import case3d
import numpy as np

CELL = 0.3                      # of the maps of heights [mm]: what is closer than this sideways is compared too
MARGIN = 25.0                   # round the board in the maps
AIR = 0.3                       # least room between the case and a part [mm]
STEEP = math.sin(math.radians(47.0))        # a face over this hangs: 45° and what the facets add
BRIDGE = 13.5                   # the widest bridge that is let through [mm]
SMALL = 1.6                     # a ledge up to here prints without a bridge [mm]
ENCODER = 7.5                   # radius round its axis in which the knob touches it [mm]
DTYPE = {5120: "<i1", 5121: "<u1", 5122: "<i2", 5123: "<u2", 5125: "<u4", 5126: "<f4"}


def read_stl(path):
    """The triangles of a binary STL file: (n, 3, 3)."""
    data = path.read_bytes()
    n = int.from_bytes(data[80:84], "little")
    if len(data) != 84 + 50 * n:
        raise ValueError(f"{path.name}: not a binary STL file")
    kind = np.dtype([("normal", "<3f4"), ("corners", "<9f4"), ("extra", "<u2")])
    return np.frombuffer(data, kind, n, 84)["corners"].reshape(-1, 3, 3).astype(float)


def read_model(path):
    """The triangles of a model of export3d.py, in metres in its frame."""
    data = gzip.decompress(path.read_bytes())
    size = struct.unpack_from("<I", data, 12)[0]
    gltf, blob = json.loads(data[20:20 + size]), data[28 + size:]
    node = gltf["nodes"][0]

    def get(index, width):
        a = gltf["accessors"][index]
        v = gltf["bufferViews"][a["bufferView"]]
        kind = np.dtype(DTYPE[a["componentType"]])
        step = v.get("byteStride", kind.itemsize * width) // kind.itemsize
        flat = np.frombuffer(blob, kind, (a["count"] - 1) * step + width, v["byteOffset"])
        return flat[np.arange(a["count"])[:, None] * step + np.arange(width)]

    out = [get(p["attributes"]["POSITION"], 3)[get(p["indices"], 1).reshape(-1, 3)]
           for p in gltf["meshes"][0]["primitives"]]
    return np.concatenate(out) * node["scale"][0] + np.array(node["translation"])


def weld(tris):
    """The triangles as three numbers of points each, points closer than a micrometre being one."""
    points, index = np.unique(np.round(tris.reshape(-1, 3), 3), axis=0, return_inverse=True)
    faces = index.reshape(-1, 3)
    flat = (faces[:, 0] == faces[:, 1]) | (faces[:, 1] == faces[:, 2]) | (faces[:, 2] == faces[:, 0])
    return points, faces[~flat], ~flat


def groups(faces, n):
    """A number for each triangle, the same for all that hang together over their points."""
    root = np.arange(n)
    while True:
        low = np.min(root[faces], axis=1)
        new = root.copy()
        for i in range(3):
            np.minimum.at(new, faces[:, i], low)
        new = new[new]
        if (new == root).all():
            return root[faces[:, 0]]
        root = new


def open_edges(faces):
    """The edges that do not have as many triangles on the one side as on the other."""
    a = np.concatenate([faces[:, [0, 1]], faces[:, [1, 2]], faces[:, [2, 0]]])
    sign = np.where(a[:, 0] < a[:, 1], 1, -1)
    _, index = np.unique(np.sort(a, axis=1), axis=0, return_inverse=True)
    return int((np.bincount(index.reshape(-1), sign) != 0).sum())


def ceilings(tris):
    """The faces that hang in the air in the print: [(width, length, x, y, z)] of each, the widest first."""
    across = np.cross(tris[:, 1] - tris[:, 0], tris[:, 2] - tris[:, 0])
    size = np.linalg.norm(across, axis=1)
    keep = size > 1e-9
    tris, down = tris[keep], -across[keep, 2] / size[keep]
    hang = tris[(down > STEEP) & (tris[:, :, 2].max(1) > 0.05)]
    if not len(hang):
        return []
    points, faces, _ = weld(hang)
    which = groups(faces, len(points))
    out = []
    for g in np.unique(which):
        p = points[faces[which == g]].reshape(-1, 3)
        w = [float(np.ptp(p @ (math.cos(a), math.sin(a), 0.0))) for a in np.radians(np.arange(0, 180, 5))]
        out.append((min(w), max(w), *(float(v) for v in (p.min(0) + p.max(0)) / 2)))
    return sorted(out, reverse=True)


class Map:
    """The highest place at each point of a grid over the board."""

    def __init__(self, w, h):
        self.shape = (int((h + 2 * MARGIN) / CELL), int((w + 2 * MARGIN) / CELL))

    def highest(self, tris):
        """The greatest z over each cell, by points on every triangle closer than a cell."""
        out = np.full(self.shape, -np.inf)
        a, b, c = tris[:, 0], tris[:, 1], tris[:, 2]
        longest = np.max([np.linalg.norm((q - p)[:, :2], axis=1) for p, q in ((a, b), (b, c), (c, a))], axis=0)
        steps = np.maximum(np.ceil(longest / (0.8 * CELL)).astype(int), 1)
        for n in np.unique(steps):
            u, v = np.meshgrid(np.arange(n + 1) / n, np.arange(n + 1) / n)
            inside = u + v <= 1 + 1e-9
            u, v, which = u[inside][:, None, None], v[inside][:, None, None], np.flatnonzero(steps == n)
            for part in np.array_split(which, len(which) * len(u) // 2000000 + 1):
                p = (a[None, part] + u * (b - a)[None, part] + v * (c - a)[None, part]).reshape(-1, 3)
                x, y = (((p[:, i] + MARGIN) / CELL).astype(int) for i in (0, 1))
                ok = (x >= 0) & (y >= 0) & (x < self.shape[1]) & (y < self.shape[0])
                np.maximum.at(out, (y[ok], x[ok]), p[ok, 2])
        return out


def closest(gap, height, count=3):
    """The places with the least room: [(gap, x, y, z)], some way apart."""
    out = []
    for i in np.argsort(gap, axis=None)[:40000]:
        y, x = np.unravel_index(i, gap.shape)
        at = x * CELL - MARGIN + CELL / 2, y * CELL - MARGIN + CELL / 2
        if not np.isfinite(gap[y, x]) or len(out) == count:
            break
        if all(math.dist(at, o[1:3]) > 15 for o in out):
            out.append((float(gap[y, x]), *at, float(height[y, x])))
    return out


def main(board, models, w, h, stamp):
    """Check the case of the board; returns the number of things that are wrong."""
    case = board.prj / "case"
    listed = json.loads((case / "case.json").read_text(encoding="utf-8"))
    wrong = []
    if listed["stamp"] != stamp:
        wrong.append("the board or the numbers of the case have changed since these files were written: run case.py")
    there = {f.relative_to(case).as_posix() for f in case.rglob("*.stl")}
    wrong += [f"{f}: left over from an earlier case, delete it" for f in
              sorted(there - {part["file"] for part in listed["parts"]})]
    bodies = {}
    for part in listed["parts"]:
        tris = read_stl(case / part["file"])
        bodies[part["name"]] = np.concatenate([tris @ np.array(m)[:, :3].T + np.array(m)[:, 3] for m in part["places"]])
        points, faces, _ = weld(tris)
        pieces, gaps = len(np.unique(groups(faces, len(points)))), open_edges(faces)
        over = [c for c in ceilings(tris) if c[0] > SMALL]
        size = " x ".join(f"{np.ptp(points[:, i]):.1f}" for i in range(3))
        print(f"{part['file']}: {size} mm, {pieces} closed body, "
              + (f"bridges up to {over[0][0]:.1f} mm" if over else "no bridge"))
        if pieces != 1 or gaps:
            wrong.append(f"{part['file']}: {pieces} pieces, {gaps} open edges")
        if abs(points[:, 2].min()) > 0.01:
            wrong.append(f"{part['file']} does not lie on the bed")
        wrong += [f"{part['file']}: {c[0]:.1f} x {c[1]:.1f} mm hang in the air at x {c[2]:.1f}, y {c[3]:.1f}, "
                  f"z {c[4]:.1f}" for c in over if c[0] > BRIDGE]

    bodies["speaker"] = np.concatenate([np.array(t) for n, _, t in case3d.parts(board) if n == "speaker"])

    files = sorted(models.glob("*.glb.gz"))
    if not files:
        print(f"no models of the board in {models}: the room to its parts is not checked (run export3d.py first)")
    else:
        grid = Map(w, h)
        every = {f.name.split(".")[0]: read_model(f)[:, :, [0, 2, 1]] * 1000 + (w / 2, h / 2, 0.0) for f in files
                 if not f.name.startswith("case")}
        parts = np.concatenate(list(every.values()))
        above = grid.highest(parts)
        away = np.linalg.norm(parts[:, :, :2] - np.array(listed["encoder"]), axis=2).max(1) > ENCODER
        beside = grid.highest(parts[away])                  # the parts without the encoder
        # the bosses touch the board, and the accessory port goes through the floor, once it is fitted
        under = [t for n, t in every.items() if n not in ("board", "accessory")]
        under = grid.highest(np.concatenate(under) * (1, 1, -1))
        for name, tris in bodies.items():
            if name == "coupler":                           # inside the opening, on the shaft
                continue
            low = name.startswith("bottom")
            other = under if low else beside if name == "knob" else above
            gap = -grid.highest(tris * (1, 1, 1 if low else -1)) - other
            gap[~np.isfinite(gap)] = np.inf
            places = closest(gap, -under if low else other)
            places = [(round(g, 2) + 0.0, *at) for g, *at in places]        # + 0.0 turns -0.0 into 0.0
            print(f"{name}: " + (", ".join(f"{g:.2f} mm at x {x:.0f} y {y:.0f} z {z:.1f}" for g, x, y, z in places)
                                 or "over no part"))
            least = -0.05 if name == "button" else AIR      # it rests on its switch
            wrong += [f"{name}: only {g:.2f} mm to a part at x {x:.1f}, y {y:.1f}, z {z:.1f}" for g, x, y, z in places
                      if g < least]
    for line in wrong:
        print("WRONG:", line)
    print(f"{len(wrong)} wrong" if wrong else "the case is right")
    return len(wrong)
