"""Solids for case.py: a thin layer over DRAWEXE, the command line of Open CASCADE, the CAD kernel that KiCad and
FreeCAD use too. It collects commands, runs them in one go and gives back exact solids as STEP and STL.

DRAWEXE comes with the Linux distributions (Fedora: opencascade-draw, Debian and Ubuntu: occt-draw). The environment
variable DRAWEXE names another one, OCCT_RESOURCES its folder of resources (the one with DrawResources in it).

Every coordinate here is in the frame of the board, in mm: x to the right from its rear left corner, y towards its front
edge, z up from its underside. That frame is left-handed, so the solids are built with y turned round (rear is up in a
view from above), and what this module writes is right.
"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

RESOURCES = ("/usr/share/opencascade/resources", "/usr/share/opencascade/src", "/usr/share/occt/src")
LIBRARIES = ("/usr/lib64", "/usr/lib/x86_64-linux-gnu", "/usr/lib")
FONT = "Liberation Sans"            # open and on nearly every Linux; Open CASCADE takes another one if it is missing
PLANES = {"x": (0, 1, 2), "y": (1, 0, 2), "z": (2, 0, 1)}        # normal: which axis it is, and the two in the plane


def num(v):
    return f"{v:.5f}".rstrip("0").rstrip(".") if v % 1 else str(int(v))


def linear(c):
    """A colour channel as it is seen (sRGB) made linear, as Open CASCADE wants it."""
    return round(c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4, 4)


class Model:
    """Collects the commands; run() executes them. Every method that makes a solid returns its name."""

    def __init__(self):
        self.lines, self.count, self.asked = [], 0, []

    def new(self):
        self.count += 1
        return f"s{self.count}"

    def do(self, *words):
        self.lines.append(" ".join(num(w) if isinstance(w, (int, float)) else str(w) for w in words))

    # ------------------------------------------------------------------------------------------------- solids
    def box(self, x0, x1, y0, y1, z0, z1):
        s = self.new()
        self.do("box", s, x0, -y1, z0, x1 - x0, y1 - y0, z1 - z0)
        return s

    def _round(self, cx, cy, cz, d, r, h, r1=None):
        """A cylinder of radius r, or a cone from r to r1, from the point (cx, cy, cz) along d, h long."""
        s, p = self.new(), self.new()
        dx, dy, dz = d
        self.do("plane", p, cx, -cy, cz, dx, -dy, dz)
        if r1 is None:
            self.do("pcylinder", s, p, r, h)
        else:
            self.do("pcone", s, p, r, r1, h)
        return s

    def cyl(self, x, y, z0, z1, r, r1=None):
        """An upright cylinder, or a cone with the radius r1 at z1."""
        return self._round(x, y, z0, (0, 0, 1), r, z1 - z0, r1)

    def cylx(self, x0, x1, y, z, r, r1=None):
        return self._round(x0, y, z, (1 if x1 > x0 else -1, 0, 0), r, abs(x1 - x0), r1)

    def cyly(self, x, y0, y1, z, r, r1=None):
        return self._round(x, y0, z, (0, 1 if y1 > y0 else -1, 0), r, abs(y1 - y0), r1)

    def ball(self, x, y, z, r):
        s = self.new()
        self.do("psphere", s, r)
        self.do("ttranslate", s, x, -y, z)
        return s

    def _wire(self, axis, at, u0, u1, v0, v1, r):
        """A rectangle with rounded corners across the axis at the given place: u and v are the other two axes."""
        if axis == "z":                                     # u = x, v = y
            origin, plane, v0, v1 = (0, 0, at), (0, 0, 1, 1, 0, 0), -v1, -v0
        elif axis == "y":                                   # u = x, v = z
            origin, plane = (0, -at, 0), (0, -1, 0, 1, 0, 0)
        else:                                               # u = y, v = z
            origin, plane, u0, u1 = (at, 0, 0), (1, 0, 0, 0, 1, 0), -u1, -u0
        w, h = u1 - u0, v1 - v0
        r = min(r, w / 2, h / 2)
        s = self.new()
        path = ["f", u0 + r, v0]
        for side in (w, h, w, h):
            if side - 2 * r > 1e-6:
                path += ["l", side - 2 * r]
            path += ["c", r, 90] if r > 1e-6 else ["r", 90]
        self.do("profile", s, "o", *origin, "p", *plane, *path, "w")
        return s

    def rprism(self, axis, a, b, u0, u1, v0, v1, r=0.0):
        """A prism along the axis from a to b on a rectangle with rounded corners in the other two axes, in the order
        x, y, z."""
        wire, face, s = self._wire(axis, a, u0, u1, v0, v1, r), self.new(), self.new()
        self.do("mkplane", face, wire)
        d = b - a
        self.do("prism", s, face, *((d, 0, 0) if axis == "x" else (0, -d, 0) if axis == "y" else (0, 0, d)))
        return s

    def taper(self, a, b, rect0, r0, rect1, r1):
        """An upright solid between two rounded rectangles (x0, x1, y0, y1) at the heights a and b: a chamfer, a
        bevel."""
        w0, w1, s = self._wire("z", a, *rect0, r0), self._wire("z", b, *rect1, r1), self.new()
        self.do("thrusections", "-N", s, 1, 1, w0, w1)
        return s

    def _polygon(self, points, axis, at):
        """A closed line across the axis at the given place: its points in the other two axes, in the order x, y, z."""
        wire = self.new()
        turned = [{"x": (at, -p[0], p[1]), "y": (p[0], -at, p[1]), "z": (p[0], -p[1], at)}[axis] for p in points]
        self.do("polyline", wire, *(c for p in [*turned, turned[0]] for c in p))
        return wire

    def loft(self, points0, points1, axis, a, b):
        """A solid with flat sides between two polygons of as many points, across the axis at a and at b."""
        w0, w1, s = self._polygon(points0, axis, a), self._polygon(points1, axis, b), self.new()
        self.do("thrusections", "-N", s, 1, 1, w0, w1)
        return s

    def prism(self, points, axis, a, b):
        """A prism on a polygon: its points in the other two axes, in the order x, y, z."""
        wire, face, s = self._polygon(points, axis, a), self.new(), self.new()
        self.do("mkplane", face, wire)
        d = b - a
        self.do("prism", s, face, *((d, 0, 0) if axis == "x" else (0, -d, 0) if axis == "y" else (0, 0, d)))
        return s

    def text(self, string, side, at, size, depth):
        """Letters cut depth into a face, or standing out by -depth: side is the face they are read on, at their
        middle as (x, y, z) in that face, size the height of the font."""
        n = {"top": (0, 0, 1), "front": (0, -1, 0), "rear": (0, 1, 0), "left": (-1, 0, 0), "right": (1, 0, 0)}[side]
        d = (1, 0, 0) if side == "top" else (-n[1], n[0], 0)
        faces, s = self.new(), self.new()
        x, y, z = at
        self.do("text2brep", faces, f'"{string}"', "-font", f'"{FONT}"', "-aspect bold -height", size,
                "-halign center -valign center -pos", x, -y, z, "-plane", *n, *d)
        self.do("ttranslate", faces, *(0.5 * c for c in n))        # starts outside, so that the cut is clean
        self.do("prism", s, faces, *(-(0.5 + depth) * c for c in n))
        return s

    # --------------------------------------------------------------------------------------------- operations
    def _bool(self, kind, objects, tools):
        s = self.new()
        self.do("bclearobjects")
        self.do("bcleartools")
        self.do("baddobjects", *objects)
        self.do("baddtools", *tools)
        self.do("bfillds")
        self.do("bbop", s, kind)
        return s

    def fuse(self, *solids):
        return solids[0] if len(solids) == 1 else self._bool(1, solids[:1], solids[1:])

    def cut(self, solid, *tools):
        return self._bool(2, [solid], tools) if tools else solid

    def common(self, a, b):
        return self._bool(0, [a], [b])

    def clean(self, solid):
        """Faces that lie in one plane, or on one cylinder, made one."""
        s = self.new()
        self.do("unifysamedom", s, solid)
        return s

    def moved(self, solid, dx=0.0, dy=0.0, dz=0.0):
        s = self.new()
        self.do("copy", solid, s)
        self.do("ttranslate", s, dx, -dy, dz)
        return s

    def turned(self, solid, axis, angle, x=0.0, y=0.0, z=0.0):
        """Turned about an axis through the point, right-handed in the frame of the CAD file (y to the rear)."""
        s = self.new()
        self.do("copy", solid, s)
        self.do("trotate", s, x, -y, z, *{"x": (1, 0, 0), "y": (0, 1, 0), "z": (0, 0, 1)}[axis], angle)
        return s

    # -------------------------------------------------------------------------------------------------- output
    def ask(self, solid, key, empty=False):
        """The check, the volume and the box of a solid come back from run() under this key; empty: it may be nothing,
        and only its volume is asked."""
        self.asked.append(key)
        if empty:
            self.lines.append(f'puts "@{key} volume [lindex [vprops {solid}] 2]"')
            return
        self.lines += [f'puts "@{key} valid [checkshape {solid}]"',
                       f'puts "@{key} solids [regexp -inline {{SOLID +: +[0-9]+}} [nbshapes {solid}]]"',
                       f'puts "@{key} volume [lindex [vprops {solid}] 2]"',
                       f'puts "@{key} box [bounding {solid}]"']

    def stl(self, solid, path, deflection=0.04, angle=20.0):
        """A binary STL file: at most deflection beside the true surface, at most angle [°] from one facet to the
        next."""
        self.do("tclean", solid)
        self.do("incmesh", solid, num(deflection), "-angular", num(angle), "-ai", num(angle), "-parallel 1")
        self.do("writestl", solid, f'"{path}"', 1)

    def step(self, parts, path):
        """A STEP file with the solids of parts, {name: (solid, colour)}, side by side."""
        d = f"D{self.new()}"
        self.do("param", "write.surfacecurve.mode", 0)      # without the curves in the faces: half the size
        self.do("XNewDoc", d)
        for name, (solid, colour) in parts.items():
            self.lines += [f"explode {solid} so",               # the solid itself, out of the compound of a boolean
                           f"set label [XAddShape {d} [expr {{[isdraw {solid}_2] ? {{{solid}}} : {{{solid}_1}}}}]]"]
            self.do("SetName", d, "$label", f'"{name}"')
            self.do("XSetColor", d, "$label", *(linear(c) for c in colour))
        self.do("WriteStep", d, f'"{path}"')

    def run(self, timeout=1800):
        """Execute what was collected: {key: {"valid": bool, "solids": n, "volume": mm³, "box": six numbers}}."""
        exe = os.environ.get("DRAWEXE") or shutil.which("DRAWEXE")
        if not exe:
            sys.exit("DRAWEXE is missing: install Open CASCADE's Draw (Fedora: opencascade-draw, Debian: occt-draw)")
        found = [p for p in (os.environ.get("OCCT_RESOURCES"), *RESOURCES) if p and Path(p, "DrawResources").is_dir()]
        if not found:
            sys.exit("the resources of Open CASCADE are missing: name their folder in OCCT_RESOURCES")
        with tempfile.TemporaryDirectory(prefix="osw-occt-") as tmp:
            tmp = Path(tmp)
            (tmp / "src").symlink_to(found[0])
            (tmp / "lib").mkdir()                           # Draw loads its parts by names without a version, which
            for f in sorted(f for d in LIBRARIES for f in Path(d).glob("libTK*.so.*")):     # only the development
                name = tmp / "lib" / (f.name.split(".so")[0] + ".so")                       # packages have
                name.unlink(missing_ok=True)
                name.symlink_to(f)
            script = tmp / "case.tcl"
            script.write_text("\n".join(["pload MODELING XDE AISV DCAF", *self.lines,
                                         'puts "@done"', "exit"]) + "\n", encoding="utf-8")
            env = dict(os.environ, CASROOT=str(tmp), CSF_DrawPluginDefaults=str(tmp / "src" / "DrawResources"),
                       LD_LIBRARY_PATH=f"{tmp / 'lib'}:{os.environ.get('LD_LIBRARY_PATH', '')}")
            env.pop("DISPLAY", None)
            r = subprocess.run([exe, "-b", "-f", str(script)], env=env, capture_output=True, timeout=timeout, cwd=tmp)
            log = r.stdout.decode("utf-8", "replace") + r.stderr.decode("utf-8", "replace")
        if "@done" not in log:
            n = len(self.lines)
            sys.exit(f"Open CASCADE stopped (exit {r.returncode}, {n} commands):\n" + log[-3000:])
        out = {}
        for key in self.asked:
            get = lambda what: (re.search(rf"^@{re.escape(key)} {what} (.*)$", log, re.M) or [0, ""])[1]    # noqa: E731
            solids = re.search(r"SOLID +: +(\d+)", get("solids"))
            out[key] = {"valid": "seems to be valid" in get("valid"), "solids": int(solids[1]) if solids else 0,
                        "volume": float(get("volume") or 0), "box": [float(v) for v in get("box").split()]}
        self.log = log
        return out
