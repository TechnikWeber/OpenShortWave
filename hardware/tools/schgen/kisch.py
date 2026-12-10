"""Small toolkit to write KiCad schematics: s-expressions, library symbols, placement with label stubs."""
import copy, hashlib, json, os, re, shutil, sys, uuid
from pathlib import Path


def _share():
    """KiCad's shared data (symbols, footprints, templates): /usr/share/kicad on Linux and in the container; on
    Windows the share\\kicad folder of the KiCad installation whose Python runs the script."""
    if os.name == "nt":
        for base in (Path(sys.executable).resolve().parents[1],
                     Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / "KiCad" / "10.0"):
            if (base / "share" / "kicad" / "symbols").is_dir():
                return base / "share" / "kicad"
    return Path("/usr/share/kicad")


SHARE = _share()
SYMDIR = Path(os.environ.get("KICAD10_SYMBOL_DIR", SHARE / "symbols"))
FPDIR = Path(os.environ.get("KICAD10_FOOTPRINT_DIR", SHARE / "footprints"))
TEMPLATEDIR = Path(os.environ.get("KICAD10_TEMPLATE_DIR", SHARE / "template"))
# kicad-cli: on the PATH (Linux, the container), else next to KiCad's Python (Windows)
KICAD_CLI = shutil.which("kicad-cli") or next(
    (str(p) for p in (Path(sys.executable).with_name("kicad-cli.exe"), SHARE.parents[1] / "bin" / "kicad-cli.exe")
     if p.exists()), "kicad-cli")
G = 2.54


def sha(path):
    """SHA-256 of a generated file with LF line ends, so that a checkout with CRLF (git on Windows) hashes the same."""
    return hashlib.sha256(Path(path).read_bytes().replace(b"\r\n", b"\n")).hexdigest()


def refuse_if_open(prj):
    """Stop while KiCad has the project open. KiCad 10 keeps a lock file next to the project file while the project
    is open, and next to the schematic and the board while their editors have them (~osw-devboard.kicad_pro.lck and
    so on, removed on closing); kicad-cli and the pcbnew module write none. Unlike a look at the running processes,
    this works on every system and in the container, which cannot see a KiCad running on the host."""
    held = []
    for f in sorted(Path(prj).glob("*.lck")):
        try:
            who = json.loads(f.read_text(encoding="utf-8"))
            held.append(f"{f.name} ({who.get('username', '?')} on {who.get('hostname', '?')})")
        except (OSError, ValueError, AttributeError):
            held.append(f.name)
    if held:
        sys.exit("KiCad has the project open: " + ", ".join(held) + ". Close KiCad first, it would overwrite the "
                 "files when saving. If KiCad is not running, it crashed and left the lock file: delete it.")


class Q(str):
    """A quoted string in an s-expression."""


def parse(text):
    toks = re.findall(r'\(|\)|"(?:[^"\\]|\\.)*"|[^\s()"]+', text)
    stack, cur = [], []
    for t in toks:
        if t == "(":
            stack.append(cur); cur = []
        elif t == ")":
            done = cur; cur = stack.pop(); cur.append(done)
        elif t.startswith('"'):
            cur.append(Q(re.sub(r'\\(.)', lambda m: {"n": "\n"}.get(m.group(1), m.group(1)), t[1:-1])))
        else:
            cur.append(t)
    return cur[0]


def fmt_atom(a):
    if isinstance(a, Q):
        return '"' + a.replace("\\", "\\\\").replace('"', '\\"').replace("\n", "\\n") + '"'
    if isinstance(a, float):
        s = f"{a:.4f}".rstrip("0").rstrip(".")
        return "0" if s in ("-0", "") else s
    return str(a)


def dump(e, ind=0):
    if not isinstance(e, list):
        return fmt_atom(e)
    if not any(isinstance(x, list) for x in e):
        return "(" + " ".join(fmt_atom(x) for x in e) + ")"
    out = "(" + " ".join(fmt_atom(x) for x in e if not isinstance(x, list))
    for x in e:
        if isinstance(x, list):
            out += "\n" + "\t" * (ind + 1) + dump(x, ind + 1)
    return out + "\n" + "\t" * ind + ")"


def find(e, key):
    return [x for x in e if isinstance(x, list) and x and x[0] == key]


def first(e, key):
    r = find(e, key)
    return r[0] if r else None


def uid():
    return Q(str(uuid.uuid4()))


# ------------------------------------------------------------------ libraries
_libs = {}
EXTRA_LIBS = {}   # nickname -> path, for project libraries


def lib(nick):
    if nick not in _libs:
        p = EXTRA_LIBS.get(nick, SYMDIR / f"{nick}.kicad_sym")
        _libs[nick] = {x[1]: x for x in find(parse(Path(p).read_text(encoding="utf-8")), "symbol")}
    return _libs[nick]


def flat_symbol(lib_id):
    """Library symbol with 'extends' resolved, as a fresh copy named like the library entry."""
    nick, name = lib_id.split(":")
    sym = copy.deepcopy(lib(nick)[name])
    ext = first(sym, "extends")
    if ext:
        parent = flat_symbol(f"{nick}:{ext[1]}")
        pname = parent[1].split(":")[-1]
        props = {p[1]: p for p in find(sym, "property")}
        out = [x for x in parent if not (isinstance(x, list) and x and x[0] == "property" and x[1] in props)]
        out[1] = Q(name)
        # child properties replace the parent's, keep order: properties right after the header
        pos = max(i for i, x in enumerate(out) if isinstance(x, list) and x and x[0] in
                  ("pin_names", "pin_numbers", "exclude_from_sim", "in_bom", "on_board", "power", "property")) + 1
        out[pos:pos] = list(props.values())
        for s in find(out, "symbol"):
            s[1] = Q(name + s[1][len(pname):])
        sym = out
    else:
        sym[1] = Q(name)
    return sym


def embedded(lib_id, sym=None):
    s = copy.deepcopy(sym if sym is not None else flat_symbol(lib_id))
    s[1] = Q(lib_id)
    return s


def unit_of(subname):
    m = re.search(r"_(\d+)_(\d+)$", subname)
    return int(m.group(1)), int(m.group(2))


def pins(sym, unit=1):
    """Pins of one unit: dicts with number, name, type, x, y, angle, length, hidden."""
    out = []
    for s in find(sym, "symbol"):
        u, st = unit_of(s[1])
        if u not in (0, unit) or st not in (0, 1):
            continue
        for p in find(s, "pin"):
            at = first(p, "at")
            hidden = "hide" in p or any(isinstance(x, list) and x[:2] == ["hide", "yes"] for x in p)
            out.append({"number": str(first(p, "number")[1]), "name": str(first(p, "name")[1]),
                        "type": p[1], "x": float(at[1]), "y": float(at[2]), "angle": float(at[3]) if len(at) > 3 else 0.0,
                        "length": float(first(p, "length")[1]), "hidden": hidden})
    return out


def units(sym):
    return sorted({unit_of(s[1])[0] for s in find(sym, "symbol")} - {0}) or [1]


def bbox(sym, unit=1):
    xs, ys = [], []
    for s in find(sym, "symbol"):
        u, st = unit_of(s[1])
        if u not in (0, unit) or st not in (0, 1):
            continue
        for g in s:
            if not isinstance(g, list):
                continue
            if g[0] == "rectangle":
                for k in ("start", "end"):
                    v = first(g, k); xs.append(float(v[1])); ys.append(float(v[2]))
            elif g[0] in ("polyline", "bezier"):
                for xy in find(first(g, "pts"), "xy"):
                    xs.append(float(xy[1])); ys.append(float(xy[2]))
            elif g[0] == "circle":
                c = first(g, "center"); r = float(first(g, "radius")[1])
                xs += [float(c[1]) - r, float(c[1]) + r]; ys += [float(c[2]) - r, float(c[2]) + r]
            elif g[0] == "arc":
                for k in ("start", "mid", "end"):
                    v = first(g, k); xs.append(float(v[1])); ys.append(float(v[2]))
    for p in pins(sym, unit):
        xs.append(p["x"]); ys.append(p["y"])
    if not xs:
        return (-2.54, -2.54, 2.54, 2.54)
    return (min(xs), min(ys), max(xs), max(ys))


def footprint_exists(fp):
    nick, name = fp.split(":")
    if nick in FP_EXTRA:
        return (FP_EXTRA[nick] / f"{name}.kicad_mod").exists()
    return (FPDIR / f"{nick}.pretty" / f"{name}.kicad_mod").exists()


FP_EXTRA = {}

# outward direction (schematic coordinates, y down) of a pin, from its library angle
OUT = {0: (-1, 0), 180: (1, 0), 90: (0, 1), 270: (0, -1)}


def snap(v, g=G):
    return round(v / g) * g
