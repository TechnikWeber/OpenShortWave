"""Sheet builder: parts with net maps -> KiCad schematic files with label stubs (and a root sheet)."""
import re
import copy, json
from pathlib import Path
import kisch as k
from kisch import Q, uid, G

POWER = {"GND": "power:GND", "+5V": "power:+5V", "+5VA": "power:+5VA", "+5VP": "power:+5VP", "+3V3": "power:+3V3",
         "+3.3VA": "power:+3.3VA", "+VIN": "osw:+VIN", "+5VF": "osw:+5VF", "+3V3F": "osw:+3V3F"}
CHAR = 1.0            # estimated label character width [mm]
STUB = 2 * G


def rot(u, v, r):
    for _ in range(int(r) // 90):
        u, v = v, -u
    return u, v


class Part:
    def __init__(self, lib_id, ref, value, fp, conns, unit=1, rot_=0, dnp=False, fields=None, sym=None):
        self.lib_id, self.ref, self.value, self.fp = lib_id, ref, value, fp
        self.conns, self.unit, self.rot, self.dnp = dict(conns), unit, rot_, dnp
        self.fields = fields or {}
        self.sym = sym if sym is not None else k.flat_symbol(lib_id)
        self.pins = [p for p in k.pins(self.sym, unit)]
        # hidden pins stacked on a visible pin are connected through it
        vis = {(p["x"], p["y"]): p["number"] for p in self.pins if not p["hidden"]}
        self.stacked = {}
        for p in self.pins:
            if p["hidden"] and p["type"] != "no_connect":
                if (p["x"], p["y"]) not in vis:
                    raise ValueError(f"{ref}: hidden pin {p['number']} {p['name']} not stacked")
                self.stacked[p["number"]] = vis[(p["x"], p["y"])]
        self.pins = [p for p in self.pins if not p["hidden"]]
        names = {}
        for p in self.pins:
            names.setdefault(p["name"], []).append(p["number"])
        self.net = {}
        for key, net in self.conns.items():
            nums = [key] if any(p["number"] == key for p in self.pins) else names.get(key)
            if not nums:
                raise KeyError(f"{ref} unit {unit}: no pin '{key}' ({sorted(names)})")
            for n in nums:
                self.net[n] = net
        for p in self.pins:
            if p["number"] not in self.net and p["type"] != "no_connect":
                raise KeyError(f"{ref} unit {unit}: pin {p['number']} {p['name']} not assigned")

    def pin_geo(self, p):
        u, v = rot(p["x"], -p["y"], self.rot)
        ou, ov = rot(*k.OUT[int(p["angle"]) % 360], self.rot)
        return (u, v), (ou, ov)

    def extents(self):
        """Body box relative to the anchor in sheet orientation, and label allowance per side."""
        x0, y0, x1, y1 = k.bbox(self.sym, self.unit)
        pts = [rot(x, -y, self.rot) for x in (x0, x1) for y in (y0, y1)]
        bx0, bx1 = min(p[0] for p in pts), max(p[0] for p in pts)
        by0, by1 = min(p[1] for p in pts), max(p[1] for p in pts)
        allow = {"l": 0.0, "r": 0.0, "u": 0.0, "d": 0.0}
        for p in self.pins:
            (u, v), (ou, ov) = self.pin_geo(p)
            net = self.net.get(p["number"])
            if net is None:
                continue
            ln = STUB + (6.0 if net in POWER else len(net) * CHAR + 1.5)
            side = "r" if ou > 0 else "l" if ou < 0 else "d" if ov > 0 else "u"
            reach = {"r": u + ln - bx1, "l": bx0 - (u - ln), "d": v + ln - by1, "u": by0 - (v - ln)}[side]
            allow[side] = max(allow[side], reach)
        return (bx0, by0, bx1, by1), allow


class Sheet:
    def __init__(self, name, file, title, groups):
        self.name, self.file, self.title, self.groups = name, file, title, groups
        self.uuid = str(__import__("uuid").uuid4())

    def parts(self):
        return [p for g in self.groups for p in g[2]]

    def nets(self):
        return {n for p in self.parts() for n in p.net.values() if n and n not in POWER}


def layout(sheet, width):
    """Place groups top to bottom, parts left to right; returns placements and used height."""
    x0, y = 15.24, 20.32
    placed, notes = [], []
    for title, note, parts in sheet.groups:
        notes.append((title, note, x0, y))
        y += 5.08 + (len(note.split("\n")) * 3.0 if note else 0)
        x, row_h = x0, 0.0
        for p in parts:
            (bx0, by0, bx1, by1), a = p.extents()
            w = (bx1 - bx0) + a["l"] + a["r"] + 7.62
            h = (by1 - by0) + a["u"] + a["d"] + 10.16
            if x + w > width - 10 and x > x0:
                x, y, row_h = x0, y + row_h, 0.0
            ax = k.snap(x + a["l"] - bx0 + 2.54)
            ay = k.snap(y + a["u"] - by0 + 5.08)
            placed.append((p, ax, ay, (bx0, by0, bx1, by1), a))
            x += w
            row_h = max(row_h, h)
        y += row_h + 5.08
    return placed, notes, y


def text_prop(name, value, x, y, hide=False, justify="left", angle=0):
    eff = ["effects", ["font", ["size", 1.27, 1.27]]]
    if justify:
        eff.append(["justify", justify])
    if hide:
        eff.append(["hide", "yes"])
    return ["property", Q(name), Q(value), ["at", x, y, angle], eff]


def not_bought(ref):
    """Mounting holes, solder jumpers and test points (bare pads since v0.2) are part of the board: they stay off
    the bill of materials."""
    return re.match(r"(H|JP|TP)\d", ref) is not None


class Emitter:
    def __init__(self, project, root_uuid):
        self.project, self.root_uuid = project, root_uuid
        self.pwr = 0
        self.lib_syms = {}

    def symbol_inst(self, lib_id, sym, ref, value, fp, x, y, r, unit, path, dnp=False, fields=None,
                    hide_ref=False, ref_xy=None, val_xy=None, power=False):
        self.lib_syms.setdefault(lib_id, sym)
        rx, ry = ref_xy or (x, y - 5)
        vx, vy = val_xy or (x, y + 5)
        e = ["symbol", ["lib_id", Q(lib_id)], ["at", x, y, r], ["unit", unit],
             ["exclude_from_sim", "no"], ["in_bom", "no" if power or not_bought(ref) else "yes"],
             ["on_board", "no" if power else "yes"],
             ["dnp", "yes" if dnp else "no"], ["uuid", uid()],
             text_prop("Reference", ref, rx, ry, hide=hide_ref, angle=(360 - r) % 360 if not power else 0),
             text_prop("Value", value, vx, vy, angle=(360 - r) % 360 if not power else 0),
             text_prop("Footprint", fp or "", x, y, hide=True),
             text_prop("Datasheet", self.datasheet(sym), x, y, hide=True),
             text_prop("Description", "", x, y, hide=True)]
        for kk, vv in (fields or {}).items():
            e.append(text_prop(kk, vv, x, y, hide=True))
        numbers = [p["number"] for p in k.pins(sym, unit)]
        for u in k.units(sym):          # KiCad lists the pins of every unit; written here, their uuids stay fixed
            numbers += [p["number"] for p in k.pins(sym, u) if p["number"] not in numbers]
        for n in numbers:
            e.append(["pin", Q(n), ["uuid", uid()]])
        e.append(["instances", ["project", Q(self.project), ["path", Q(path), ["reference", Q(ref)], ["unit", unit]]]])
        return e

    @staticmethod
    def datasheet(sym):
        for p in k.find(sym, "property"):
            if p[1] == "Datasheet":
                return str(p[2])
        return "~"

    def power_sym(self, net, x, y, out, path):
        lib_id = POWER[net]
        sym = k.flat_symbol(lib_id)
        self.pwr += 1
        ou, ov = out
        gnd = net == "GND"
        # GND hangs below its pin, the rails stand above; turn them to point away from the stub
        if gnd:
            r = {(0, 1): 0, (0, -1): 180, (1, 0): 90, (-1, 0): 270}[(ou, ov)]
        else:
            r = {(0, -1): 0, (0, 1): 180, (1, 0): 270, (-1, 0): 90}[(ou, ov)]
        tx, ty, just = {(0, -1): (x, y - 3.81, None), (0, 1): (x, y + 3.81, None),
                        (1, 0): (x + 3.81, y, "left"), (-1, 0): (x - 3.81, y, "right")}[(ou, ov)]
        e = self.symbol_inst(lib_id, sym, f"#PWR{self.pwr:03d}", net, "", x, y, r, 1, path, hide_ref=True,
                             ref_xy=(x, y), val_xy=(tx, ty), power=True)
        for f in e:
            if isinstance(f, list) and f and f[0] == "property" and f[1] == "Value":
                k.first(f, "at")[3] = (360 - r) % 360 if r in (90, 270) else 0
                eff = k.first(f, "effects")
                for j in [j for j in eff if isinstance(j, list) and j and j[0] == "justify"]:
                    eff.remove(j)
                if just:
                    eff.append(["justify", {"left": "right", "right": "left"}[just] if r == 180 else just])
        return e


def label_elem(kind, net, x, y, out):
    ou, ov = out
    ang, just = {(1, 0): (0, "left"), (-1, 0): (180, "right"), (0, -1): (90, "left"), (0, 1): (270, "right")}[(ou, ov)]
    eff = ["effects", ["font", ["size", 1.27, 1.27]], ["justify", just]]
    if kind == "label":
        return ["label", Q(net), ["at", x, y, ang], ["fields_autoplaced", "yes"], eff, ["uuid", uid()]]
    return ["hierarchical_label", Q(net), ["shape", "bidirectional"], ["at", x, y, ang], ["fields_autoplaced", "yes"],
            eff, ["uuid", uid()]]


def wire(x1, y1, x2, y2):
    return ["wire", ["pts", ["xy", x1, y1], ["xy", x2, y2]], ["stroke", ["width", 0], ["type", "default"]], ["uuid", uid()]]


def note(text, x, y, size=1.27, bold=False):
    font = ["font", ["size", size, size]]
    if bold:
        font.append(["bold", "yes"])
    return ["text", Q(text), ["exclude_from_sim", "no"], ["at", x, y, 0],
            ["effects", font, ["justify", "left", "top"]], ["uuid", uid()]]


PAPERS = [("A4", 297, 210), ("A3", 420, 297), ("A2", 594, 420), ("A1", 841, 594)]


def title_block(title, rev, date, comments):
    tb = ["title_block", ["title", Q(title)], ["date", Q(date)], ["rev", Q(rev)],
          ["company", Q("OpenShortWave OSW · CERN-OHL-P-2.0")]]
    for i, c in enumerate(comments, 1):
        tb.append(["comment", i, Q(c)])
    return tb


def emit_sheet(em, sheet, hier, path, meta):
    for paper, w, h in PAPERS:
        placed, notes, used = layout(sheet, w)
        if used < h - 45:
            break
    items = []
    for title, text, x, y in notes:
        items.append(note(title, x, y, 2.0, True))
        if text:
            items.append(note(text, x, y + 3.8))
    for p, ax, ay, (bx0, by0, bx1, by1), a in placed:
        ref_xy = (k.snap(ax + bx0, 1.27), ay + by0 - a["u"] - 1.27)
        val_xy = (k.snap(ax + bx0, 1.27), ay + by1 + a["d"] + 2.54)
        items.append(em.symbol_inst(p.lib_id, p.sym, p.ref, p.value, p.fp, ax, ay, p.rot, p.unit, path,
                                    dnp=p.dnp, fields=p.fields, ref_xy=ref_xy, val_xy=val_xy,
                                    hide_ref=p.ref.startswith("#"), power=p.ref.startswith("#")))
        for pin in p.pins:
            (u, v), (ou, ov) = p.pin_geo(pin)
            px, py = round(ax + u, 4), round(ay + v, 4)
            net = p.net.get(pin["number"])
            if net is None:
                items.append(["no_connect", ["at", px, py], ["uuid", uid()]])
                continue
            ex, ey = round(px + ou * STUB, 4), round(py + ov * STUB, 4)
            items.append(wire(px, py, ex, ey))
            if net in POWER:
                items.append(em.power_sym(net, ex, ey, (ou, ov), path))
            else:
                items.append(label_elem("hierarchical_label" if net in hier else "label", net, ex, ey, (ou, ov)))
    return paper, items


def lib_symbols_block(em):
    return ["lib_symbols"] + [k.embedded(lid, s) for lid, s in sorted(em.lib_syms.items())]


def write_sch(path, uuid_, paper, items, em, tb, root_extra=None):
    doc = ["kicad_sch", ["version", 20250114], ["generator", Q("eeschema")], ["generator_version", Q("9.0")],
           ["uuid", Q(uuid_)], ["paper", Q(paper)], tb, lib_symbols_block(em)] + items
    if root_extra:
        doc += root_extra
    doc.append(["embedded_fonts", "no"])
    Path(path).write_text(k.dump(doc) + "\n", encoding="utf-8", newline="\n")
