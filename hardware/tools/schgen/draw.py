"""Drawing toolkit for hand-placed schematics.

Place the parts of design.py on a sheet, draw wires between their pins, and let finish() give every pin that
is not wired a short stub with a label or power symbol. The drawing is checked against the design while it
is made: a wire may only join pins of one net, every wired group of a net that also appears elsewhere needs a
label, no wire end may dangle and no label may float. check.py compares KiCad's netlist with design.py
afterwards.

Coordinates are millimetres on the sheet, y downwards, on the 1.27 mm grid. Rotations are KiCad's (degrees,
counter-clockwise). UUIDs are derived from names, so redrawing keeps the links to the PCB.
"""
import collections
import textwrap
import uuid as _uuid

import kisch as k
from kisch import Q
import build as b

NS = _uuid.UUID("0b5e7a1c-9f0e-4c6a-8a52-6f3f2d1e4b77")
CHAR_W = 1.1          # estimated width of a character of 1.27 mm text [mm]
LINE_H = 2.2          # line pitch of 1.27 mm text [mm]


def det_uuid(key):
    return str(_uuid.uuid5(NS, key))


def snap(v, g=1.27):
    return round(round(v / g) * g, 4)


def P(x, y):
    return (snap(x), snap(y))


class Drawing:
    def __init__(self, sheet, hier, project, root_uuid, pwr_start=0):
        self.sheet, self.hier, self.project, self.root_uuid = sheet, hier, project, root_uuid
        self.uuid = det_uuid(f"sheet:{sheet.file}")
        sheet.uuid = self.uuid
        self.path = f"/{root_uuid}/{self.uuid}"
        self.parts = {(p.ref, p.unit): p for p in sheet.parts()}
        self.pos = {}                      # (ref, unit) -> (x, y, rot)
        self.mirror = {}                   # (ref, unit) -> "x" (flipped top to bottom; only with rot 0)
        self.fields = {}                   # (ref, unit) -> (ref_xy, ref_just, val_xy, val_just)
        self.items = []
        self.segs = []                     # [(a, c, net)]
        self.wired = set()                 # (ref, pin number) that have a wire
        self.terms = []                    # (point, net, is_power)
        self.term_dirs = []                # (point, net, is_power, direction, kind) for the layout lint
        self.notes = []                    # text boxes of the group notes (x0, y0, x1, y1)
        self.ncs = set()
        self.em = b.Emitter(project, root_uuid)
        self.em.pwr = pwr_start
        self.n_item = 0
        self.paper = "A3"

    # ------------------------------------------------------------ lookup
    def uid(self):
        self.n_item += 1
        return Q(det_uuid(f"{self.sheet.file}:item{self.n_item}"))

    def _units(self, ref):
        return [p for (r, u), p in self.parts.items() if r == ref]

    def _part(self, ref, key=None, unit=None):
        cands = self._units(ref)
        if not cands:
            raise KeyError(f"{self.sheet.name}: no part {ref}")
        if unit is not None:
            return self.parts[(ref, unit)]
        if key is None:
            return cands[0]
        for p in cands:
            if any(pp["number"] == key for pp in p.pins):
                return p
        for p in cands:
            if sum(pp["name"] == key for pp in p.pins) == 1:
                return p
        raise KeyError(f"{ref}: no pin {key}")

    @staticmethod
    def _pin(p, key):
        for pp in p.pins:
            if pp["number"] == key:
                return pp
        named = [pp for pp in p.pins if pp["name"] == key]
        if len(named) == 1:
            return named[0]
        raise KeyError(f"{p.ref}: pin '{key}' not found or not unique")

    def pin(self, spec):
        """'R101.2' or 'U403.+' (number or unique name) -> (point, outward direction, net, (ref, number))."""
        ref, key = spec.split(".", 1)
        p = self._part(ref, key)
        if (p.ref, p.unit) not in self.pos:
            raise KeyError(f"{ref} unit {p.unit} not placed")
        x, y, _ = self.pos[(p.ref, p.unit)]
        pp = self._pin(p, key)
        (u, v), d = p.pin_geo(pp)
        if self.mirror.get((p.ref, p.unit)) == "x":
            v, d = -v, (d[0], -d[1])
        return (round(x + u, 4), round(y + v, 4)), d, p.net.get(pp["number"]), (p.ref, pp["number"])

    def xy(self, spec):
        return self.pin(spec)[0]

    # ------------------------------------------------------------ placement
    def put(self, ref, x, y, rot=0, unit=None, ref_at=None, val_at=None, mirror=None):
        """Place a part (unit= for multi-unit parts; mirror="x" flips it top to bottom, rot 0 only).
        ref_at / val_at = (dx, dy[, justify]) from the anchor override the automatic field position."""
        if unit is None and len(self._units(ref)) > 1:
            raise ValueError(f"{ref} has several units: give unit=")
        if mirror not in (None, "x") or (mirror and rot):
            raise ValueError(f"{ref}: only mirror='x' with rot 0")
        p = self._part(ref, unit=unit)
        p.rot = rot
        x, y = snap(x), snap(y)
        self.pos[(p.ref, p.unit)] = (x, y, rot)
        if mirror:
            self.mirror[(p.ref, p.unit)] = mirror
        (bx0, by0, bx1, by1), _ = p.extents()
        if mirror:
            by0, by1 = -by1, -by0
        sides = set()
        for pp in p.pins:
            _, d = p.pin_geo(pp)
            if mirror:
                d = (d[0], -d[1])
            sides.add({(-1, 0): "L", (1, 0): "R", (0, 1): "D", (0, -1): "U"}[d])
        cy = (by0 + by1) / 2
        cx = (bx0 + bx1) / 2
        if len(p.pins) <= 2 and sides <= {"L", "R"}:          # horizontal two-pin part: above and below
            dr, dv = (cx, by0 - 1.27, None), (cx, by1 + 1.27, None)
        elif "R" not in sides:                                  # to the right
            dr, dv = (bx1 + 1.27, cy - 1.27, "left"), (bx1 + 1.27, cy + 1.27, "left")
        elif "U" not in sides:                                  # above
            dr, dv = (cx, by0 - 3.81, None), (cx, by0 - 1.27, None)
        elif "D" not in sides:                                  # below
            dr, dv = (cx, by1 + 1.27, None), (cx, by1 + 3.81, None)
        else:                                                   # above the top right corner
            dr, dv = (bx1 + 1.27, by0 - 3.81, "left"), (bx1 + 1.27, by0 - 1.27, "left")
        dr, dv = ref_at or dr, val_at or dv
        self.fields[(p.ref, p.unit)] = ((x + dr[0], y + dr[1]), dr[2] if len(dr) > 2 else "left",
                                        (x + dv[0], y + dv[1]), dv[2] if len(dv) > 2 else "left")
        return p

    def two(self, ref, x, y, top=None, vertical=True, **kw):
        """Place a two-pin part vertically (or horizontally) with the pin of net `top` on top (or left)."""
        p = self._part(ref)
        rot = 0 if vertical else 90
        p.rot = rot
        first = sorted(p.pins, key=lambda q: q["number"])[0]
        (u, v), _ = p.pin_geo(first)
        first_leads = (v < 0) if vertical else (u < 0)
        if top is not None and (p.net[first["number"]] == top) != first_leads:
            rot = (rot + 180) % 360
        return self.put(ref, x, y, rot, **kw)

    def end(self, ref, side):
        """Pin spec of a two-pin part on side 'top', 'bottom', 'left' or 'right'."""
        best = None
        for q in self._part(ref).pins:
            pt = self.xy(f"{ref}.{q['number']}")
            key = {"top": pt[1], "bottom": -pt[1], "left": pt[0], "right": -pt[0]}[side]
            if best is None or key < best[0]:
                best = (key, f"{ref}.{q['number']}")
        return best[1]

    # ------------------------------------------------------------ wires and terminals
    def _net_at(self, pt):
        for a, c, net in self.segs:
            if _on_seg(pt, a, c):
                return net
        for q, net, _ in self.terms:
            if q == pt:
                return net
        return None

    def wire(self, *pts, route="hv"):
        """Wire through the points; a point is a pin spec ('C101.1') or (x, y). Two points that are not aligned
        get a corner: route 'hv' runs horizontally first, 'vh' vertically first. Returns the last point."""
        coords, nets = [], set()
        for pt in pts:
            if isinstance(pt, str):
                xy, _, net, key = self.pin(pt)
                self.wired.add(key)
                nets.add(net)
                coords.append(xy)
            else:
                xy = P(*pt)
                n = self._net_at(xy)
                if n:
                    nets.add(n)
                coords.append(xy)
        nets.discard(None)
        if len(nets) != 1:
            raise ValueError(f"{self.sheet.name}: wire {pts}: nets {nets}")
        net = nets.pop()
        full = [coords[0]]
        for c in coords[1:]:
            a = full[-1]
            if a[0] != c[0] and a[1] != c[1]:
                full.append((c[0], a[1]) if route == "hv" else (a[0], c[1]))
            full.append(c)
        for a, c in zip(full, full[1:]):
            if a != c:
                self.segs.append((a, c, net))
        return full[-1]

    def term(self, pt, net, d, kind=None):
        """Label or power symbol at a point; d is the direction it points to."""
        pt = P(*pt)
        if net in b.POWER:
            sym = self.em.power_sym(net, pt[0], pt[1], d, self.path)
            if net == "GND":                       # the symbol says it: no text
                for e in sym:
                    if isinstance(e, list) and e and e[0] == "property" and e[1] == "Value":
                        k.first(e, "effects").append(["hide", "yes"])
            self.items.append(sym)
            self.terms.append((pt, net, True))
            self.term_dirs.append((pt, net, True, d, "power"))
        else:
            kind = kind or ("hierarchical_label" if net in self.hier else "label")
            self.items.append(b.label_elem(kind, net, pt[0], pt[1], d))
            self.terms.append((pt, net, False))
            self.term_dirs.append((pt, net, False, d, kind))

    def stub(self, spec, length=2.54, kind=None, upright=True):
        """Short wire out of a pin in its own direction, ending in a label or power symbol. A power symbol on a
        sideways pin stands on (GND: hangs from) the stub end unless upright=False."""
        xy, (ou, ov), net, key = self.pin(spec)
        self.wired.add(key)
        end = (round(xy[0] + ou * length, 4), round(xy[1] + ov * length, 4))
        self.segs.append((xy, end, net))
        d = (ou, ov)
        if net in b.POWER and ov == 0 and upright:
            d = (0, 1) if net == "GND" else (0, -1)
        self.term(end, net, d, kind)
        return end

    def label(self, pt, net, d=(1, 0), kind=None):
        """Label (or power symbol) at a point on a wire of that net."""
        pt = P(*pt)
        n = self._net_at(pt)
        if n not in (None, net):
            raise ValueError(f"{self.sheet.name}: label {net} on a wire of {n}")
        self.term(pt, net, d, kind)

    def power(self, pt, net):
        """Power symbol at a point: GND pointing down, rails up."""
        self.label(pt, net, (0, 1) if net == "GND" else (0, -1))

    def nc(self, spec):
        _, _, net, key = self.pin(spec)
        assert net is None, spec
        self.ncs.add(key)

    def text(self, s, x, y, size=1.27, bold=False):
        self.items.append(b.note(s, snap(x), snap(y), size, bold))

    def block(self, i, x, y, width):
        """Title and note of group i, the note wrapped to width [mm]. Returns the y below the note."""
        title, note, _ = self.sheet.groups[i]
        self.text(title, x, y, 2.0, True)
        self.notes.append((x, y - 0.5, x + len(title) * 1.6, y + 2.5))
        y += 3.81
        if note:
            lines = textwrap.wrap(" ".join(note.split("\n")), int(width / CHAR_W))
            self.text("\n".join(lines), x, y)
            self.notes.append((x, y - 0.3, x + max(len(ln) for ln in lines) * 0.95, y + len(lines) * LINE_H))
            y += len(lines) * LINE_H
        return y

    # ------------------------------------------------------------ finish
    def _upright_ok(self, p, pp):
        """An upright power symbol on a sideways pin would touch the neighbour pin's stub (above for a rail,
        below for GND): then the symbol points sideways instead."""
        (u, v), (ou, ov) = p.pin_geo(pp)
        net = p.net.get(pp["number"])
        if ov != 0 or net not in b.POWER:
            return True
        m = -1 if self.mirror.get((p.ref, p.unit)) else 1
        want = 2.54 if net == "GND" else -2.54
        for q in p.pins:
            if q is pp or p.net.get(q["number"]) is None:
                continue
            (qu, qv), qd = p.pin_geo(q)
            if qd == (ou, ov) and abs(qu - u) < 0.01 and abs(m * (qv - v) - want) < 0.01:
                return False
        return True

    def _pin_points(self):
        pts = collections.defaultdict(list)          # point -> [(key, net)]
        for (ref, unit), p in self.parts.items():
            if (ref, unit) not in self.pos:
                raise ValueError(f"{self.sheet.name}: {ref} unit {unit} not placed")
            for pp in p.pins:
                xy, _, net, key = self.pin(f"{ref}.{pp['number']}")
                pts[xy].append((key, net))
        return pts

    def _normalize(self, pins):
        """Split wires at every node on them, and check that no two nets touch."""
        terms = collections.defaultdict(set)
        for pt, net, _ in self.terms:
            terms[pt].add(net)
        while True:
            nodes = collections.defaultdict(set)
            for a, c, n in self.segs:
                nodes[a].add(n)
                nodes[c].add(n)
            for pt, lst in pins.items():
                nodes[pt].update(net for _, net in lst)
            for pt, ns in terms.items():
                nodes[pt].update(ns)
            for pt, ns in nodes.items():
                if len(ns) > 1:
                    raise ValueError(f"{self.sheet.name}: nets {sorted(map(str, ns))} meet at {pt}")
            new, changed = [], False
            for a, c, n in self.segs:
                inside = sorted((pt for pt in nodes if pt not in (a, c) and _on_seg(pt, a, c)),
                                key=lambda q: abs(q[0] - a[0]) + abs(q[1] - a[1]))
                for pt in inside:
                    if nodes[pt] != {n}:
                        raise ValueError(f"{self.sheet.name}: wire of {n} runs over {nodes[pt]} at {pt}")
                if inside:
                    changed = True
                    pts = [a] + inside + [c]
                    new += [(p, q, n) for p, q in zip(pts, pts[1:])]
                else:
                    new.append((a, c, n))
            self.segs = new
            if not changed:
                break
        seen = set()
        for a, c, n in self.segs:
            key = (min(a, c), max(a, c))
            if key in seen:
                raise ValueError(f"{self.sheet.name}: double wire {key} ({n})")
            seen.add(key)
        for i, (a, c, n) in enumerate(self.segs):
            for a2, c2, n2 in self.segs[i + 1:]:
                if _overlap(a, c, a2, c2):
                    raise ValueError(f"{self.sheet.name}: wires overlap: {a}-{c} ({n}) and {a2}-{c2} ({n2})")

    def finish(self):
        """Terminate every unwired pin, check the drawing, and return the sheet items."""
        for (ref, unit), p in self.parts.items():
            if (ref, unit) not in self.pos:
                raise ValueError(f"{self.sheet.name}: {ref} unit {unit} not placed")
            for pp in p.pins:
                key = (ref, pp["number"])
                if key in self.wired or key in self.ncs:
                    continue
                if p.net.get(pp["number"]) is None:
                    self.ncs.add(key)
                    continue
                xy = self.xy(f"{ref}.{pp['number']}")
                if any(_on_seg(xy, a, c) for a, c, _ in self.segs) or any(q == xy for q, _, _ in self.terms):
                    self.wired.add(key)            # a wire or terminal already touches it
                    continue
                self.stub(f"{ref}.{pp['number']}", upright=self._upright_ok(p, pp))
        pins = self._pin_points()
        for key in self.ncs:
            xy = self.xy(f"{key[0]}.{key[1]}")
            if any(xy in (a, c) for a, c, _ in self.segs):
                raise ValueError(f"{self.sheet.name}: wire on the unconnected pin {key}")
        self._normalize(pins)
        self._auto_labels(pins)
        wdeg = collections.Counter()
        for a, c, _ in self.segs:
            wdeg[a] += 1
            wdeg[c] += 1
        termpts = {pt for pt, _, _ in self.terms}
        pwrpts = collections.Counter(pt for pt, _, isp in self.terms if isp)
        for pt, n in wdeg.items():
            others = len([1 for _, net in pins.get(pt, []) if net is not None]) + (1 if pt in termpts else 0)
            if n == 1 and others == 0:
                raise ValueError(f"{self.sheet.name}: dangling wire end at {pt}")
        for pt in termpts:
            if wdeg[pt] == 0 and not any(net is not None for _, net in pins.get(pt, [])):
                raise ValueError(f"{self.sheet.name}: label or power symbol not connected at {pt}")
        for pt, n in wdeg.items():
            total = n + len([1 for _, net in pins.get(pt, []) if net is not None]) + pwrpts[pt]
            if total >= 3:
                self.items.append(["junction", ["at", pt[0], pt[1]], ["diameter", 0], ["color", 0, 0, 0, 0],
                                   ["uuid", self.uid()]])
        adj = collections.defaultdict(set)
        for a, c, _ in self.segs:
            adj[a].add(c)
            adj[c].add(a)
        count = collections.Counter(net for lst in pins.values() for _, net in lst if net is not None)
        seen = set()
        for start in [pt for pt, lst in pins.items() if any(net for _, net in lst)] + sorted(termpts):
            if start in seen:
                continue
            comp, stack = set(), [start]
            while stack:
                q = stack.pop()
                if q in comp:
                    continue
                comp.add(q)
                stack.extend(adj.get(q, ()))
            seen |= comp
            nets = {net for q in comp for _, net in pins.get(q, []) if net is not None}
            nets |= {net for pt, net, _ in self.terms if pt in comp}
            net = nets.pop()
            members = sum(1 for q in comp for _, n in pins.get(q, []) if n is not None)
            labelled = bool(comp & termpts)
            if members == 0:
                raise ValueError(f"{self.sheet.name}: label {net} connects to no pin")
            if not labelled and (members < count[net] or net in self.hier or net in b.POWER):
                raise ValueError(f"{self.sheet.name}: a wired group of {net} has no label")
        return self._emit()

    def _auto_labels(self, pins):
        """A wired group of a named net without any label gets a local label where its text collides with
        nothing, so that the net keeps its name on the PCB (KiCad names unlabelled nets after a pin)."""
        termpts = {pt for pt, _, _ in self.terms}
        adj = collections.defaultdict(set)
        for a, c, _ in self.segs:
            adj[a].add(c)
            adj[c].add(a)
        todo, seen = [], set()
        for start in sorted(pt for pt, lst in pins.items() if any(net for _, net in lst)):
            if start in seen:
                continue
            comp, stack = set(), [start]
            while stack:
                q = stack.pop()
                if q not in comp:
                    comp.add(q)
                    stack.extend(adj.get(q, ()))
            seen |= comp
            nets = {net for q in comp for _, net in pins.get(q, []) if net is not None}
            net = next(iter(nets))
            if net in b.POWER or comp & termpts or not any(a in comp for a, _, _ in self.segs):
                continue
            todo.append((net, comp))
        texts, bodies, notes = self._geometry()
        obstacles = [bx for bx, _ in texts + bodies + notes]
        nodes = set(pins) | {a for a, _, _ in self.segs} | {c for _, c, _ in self.segs}
        self.unlabelled = []
        for net, comp in todo:
            best = None
            w = _tw(net) + 0.5
            for a, c, n in self.segs:
                if n != net or a not in comp:
                    continue
                horiz = a[1] == c[1]
                lo, hi = sorted((a[0], c[0])) if horiz else sorted((a[1], c[1]))
                length = hi - lo
                v = lo + 1.27
                while v <= hi - 1.27 + 1e-6:
                    pt = (round(v, 4), a[1]) if horiz else (a[0], round(v, 4))
                    for d in (((1, 0), (-1, 0)) if horiz else ((0, -1), (0, 1))):
                        box = _label_box(pt, net, d, "label")
                        if pt in nodes or any(_hit(box, o, 0.2) for o in obstacles) or any(
                                _hit(box, _segbox(s), 0.1) for s in self.segs if s[:2] != (a, c)):
                            continue
                        centre = (box[0] + box[2]) / 2 if horiz else (box[1] + box[3]) / 2
                        # rounded to 1 µm, so that a tie goes to the first candidate on every machine: unrounded,
                        # the last bit of a float decided it, and Windows put TCXO_VDD elsewhere than Linux
                        off = round(abs(centre - (lo + hi) / 2), 3)
                        score = (0 if horiz else 1, off > round(length / 2, 3), -round(length, 3), off)
                        if best is None or score < best[0]:
                            best = (score, pt, d, (a, c), box)
                    v += 1.27
            if best is None:
                self.unlabelled.append(net)
                continue
            _, pt, d, (a, c), box = best
            self.segs.remove((a, c, net))
            self.segs += [(a, pt, net), (pt, c, net)]
            self.term(pt, net, d, "label")
            obstacles.append(box)
            nodes.add(pt)

    # ------------------------------------------------------------ layout lint
    def _geometry(self):
        """Estimated boxes of all text and symbol bodies: ([(box, what)], [(box, what)], [(box, 'note')])."""
        texts, bodies = [], []                      # (box, what)
        tbox = _tbox
        for (ref, unit), p in self.parts.items():
            x, y, rot = self.pos[(ref, unit)]
            (bx0, by0, bx1, by1), _ = p.extents()
            if self.mirror.get((ref, unit)):
                by0, by1 = -by1, -by0
            bodies.append(((x + bx0, y + by0, x + bx1, y + by1), ref))
            rxy, rj, vxy, vj = self.fields[(ref, unit)]
            multi = len(self._units(ref)) > 1
            if not ref.startswith("#"):
                texts.append((tbox(*rxy, ref + ("ABCDEFGH"[unit - 1] if multi else ""), rj), f"{ref} ref"))
            if p.lib_id != "Connector:TestPoint":
                texts.append((tbox(*vxy, p.value, vj), f"{ref} value"))
        for pt, net, isp, d, kind in self.term_dirs:
            x, y = pt
            if isp:
                hw = 1.27 if net == "GND" else 0.8          # half width of the symbol across its direction
                ex, ey = x + d[0] * 2.54, y + d[1] * 2.54
                bodies.append(((min(x, ex) - (hw if d[0] == 0 else 0), min(y, ey) - (hw if d[1] == 0 else 0),
                                max(x, ex) + (hw if d[0] == 0 else 0), max(y, ey) + (hw if d[1] == 0 else 0)), net))
                if net != "GND":
                    tx, ty = x + d[0] * 3.81, y + d[1] * 3.81
                    texts.append((tbox(tx, ty, net, {1: "left", -1: "right"}.get(d[0])), f"{net} power"))
                continue
            texts.append((_label_box(pt, net, d, kind), f"label {net}"))
        return texts, bodies, [(bx, "note") for bx in self.notes]

    def lint(self):
        """Overlaps of text, symbol bodies and wires, estimated from the geometry: a guide, not a proof."""
        texts, bodies, notes = self._geometry()
        hit = _hit
        out = []
        for i, (a, wa) in enumerate(texts):
            for c, wc in texts[i + 1:] + notes:
                if hit(a, c):
                    out.append(f"text {wa} / {wc}")
            for c, wc in bodies:
                if hit(a, c, 0.3) and not (wa.startswith(wc + " ") and wa.endswith("power")):
                    out.append(f"text {wa} / body {wc}")
            for p0, p1, n in self.segs:
                seg = (min(p0[0], p1[0]), min(p0[1], p1[1]), max(p0[0], p1[0]), max(p0[1], p1[1]))
                if hit(a, seg, 0.25) and not (wa.startswith("label") and (p0 in _corners(a) or p1 in _corners(a))):
                    out.append(f"text {wa} / wire {n} {p0}-{p1}")
        for i, (a, wa) in enumerate(bodies):
            for c, wc in bodies[i + 1:] + notes:
                if wa != wc and hit(a, c, 0.4):
                    out.append(f"body {wa} / {wc}")
        lim = {"A4": (297, 210, 175.3, 165), "A3": (420, 297, 298.5, 251.5)}[self.paper]
        for bx, w in texts + bodies:
            if bx[0] < 12 or bx[1] < 12 or bx[2] > lim[0] - 12 or bx[3] > lim[1] - 12 or \
                    (bx[2] > lim[2] and bx[3] > lim[3]):
                out.append(f"outside the frame or on the title block: {w}")
        return sorted(set(out))

    def _emit(self):
        out = []
        for (ref, unit), p in sorted(self.parts.items()):
            x, y, rot = self.pos[(ref, unit)]
            rxy, rj, vxy, vj = self.fields[(ref, unit)]
            pwr = ref.startswith("#")
            sym = self.em.symbol_inst(p.lib_id, p.sym, ref, p.value, p.fp, x, y, rot, unit, self.path,
                                      dnp=p.dnp, fields=p.fields, ref_xy=(snap(rxy[0], 0.635), snap(rxy[1], 0.635)),
                                      val_xy=(snap(vxy[0], 0.635), snap(vxy[1], 0.635)), hide_ref=pwr, power=pwr)
            _fix_fields(sym, rot, rj, vj)
            if p.lib_id == "Connector:TestPoint":
                for e in sym:
                    if isinstance(e, list) and e and e[0] == "property" and e[1] == "Value":
                        k.first(e, "effects").append(["hide", "yes"])
            if self.mirror.get((ref, unit)):
                i = next(j for j, e in enumerate(sym) if isinstance(e, list) and e and e[0] == "at")
                sym.insert(i + 1, ["mirror", self.mirror[(ref, unit)]])
            for e in sym:
                if isinstance(e, list) and e and e[0] == "uuid":
                    e[1] = Q(det_uuid(f"{self.sheet.file}:sym:{ref}:{unit}"))
            out.append(sym)
        for key in sorted(self.ncs):
            xy = self.xy(f"{key[0]}.{key[1]}")
            out.append(["no_connect", ["at", xy[0], xy[1]], ["uuid", self.uid()]])
        for a, c, _ in self.segs:
            out.append(["wire", ["pts", ["xy", a[0], a[1]], ["xy", c[0], c[1]]],
                        ["stroke", ["width", 0], ["type", "default"]], ["uuid", self.uid()]])
        return out + self.items


def _tw(s):
    """Width of 1.27 mm text, measured on KiCad 10 renders [mm]."""
    return sum(1.27 if c.isupper() or c.isdigit() or c == " " else 0.6 if c in ".,:;!|()[]{}'`" else 1.1 for c in s)


def _tbox(x, y, s, just):
    w = _tw(s)
    x0 = x if just == "left" else x - w if just == "right" else x - w / 2
    return (x0, y - 0.6, x0 + w, y + 0.6)


def _label_box(pt, net, d, kind):
    """Text box of a label at pt pointing to d (local labels sit above, or left of, their wire)."""
    x, y = pt
    w = _tw(net) + (1.9 if kind == "hierarchical_label" else 0.5)
    if d[1] == 0:
        x0, x1 = (x, x + w) if d[0] > 0 else (x - w, x)
        return (x0, y - 0.7, x1, y + 0.7) if kind == "hierarchical_label" else (x0, y - 1.7, x1, y - 0.2)
    y0, y1 = (y, y + w) if d[1] > 0 else (y - w, y)
    return (x - 0.7, y0, x + 0.7, y1) if kind == "hierarchical_label" else (x - 1.7, y0, x - 0.2, y1)


def _hit(a, c, m=0.15):
    return a[0] + m < c[2] and c[0] + m < a[2] and a[1] + m < c[3] and c[1] + m < a[3]


def _segbox(s):
    (x0, y0), (x1, y1) = s[0], s[1]
    return (min(x0, x1), min(y0, y1), max(x0, x1), max(y0, y1))


def _corners(box):
    """Label anchor candidates: the points of a label box where its wire may end."""
    x0, y0, x1, y1 = box
    return {(round(x, 4), round(y, 4)) for x in (x0, x1) for y in (y0, y1, (y0 + y1) / 2, y1 + 0.2)}


def _on_seg(p, a, c):
    if a[0] == c[0] == p[0]:
        return min(a[1], c[1]) <= p[1] <= max(a[1], c[1])
    if a[1] == c[1] == p[1]:
        return min(a[0], c[0]) <= p[0] <= max(a[0], c[0])
    return False


def _overlap(a, c, a2, c2):
    """Collinear segments sharing more than one point."""
    if a[0] == c[0] == a2[0] == c2[0]:
        lo, hi = max(min(a[1], c[1]), min(a2[1], c2[1])), min(max(a[1], c[1]), max(a2[1], c2[1]))
        return hi - lo > 1e-6
    if a[1] == c[1] == a2[1] == c2[1]:
        lo, hi = max(min(a[0], c[0]), min(a2[0], c2[0])), min(max(a[0], c[0]), max(a2[0], c2[0]))
        return hi - lo > 1e-6
    return False


def _fix_fields(sym, rot, rj, vj):
    """Horizontal field text whatever the symbol rotation, with the requested justification."""
    for e in sym:
        if isinstance(e, list) and e and e[0] == "property" and e[1] in ("Reference", "Value"):
            just = rj if e[1] == "Reference" else vj
            at = k.first(e, "at")
            # KiCad shows a field horizontal when its angle undoes a 90/270 rotation; at 180 the angle stays 0
            # and the justification is mirrored (tested with kicad-cli 10.0.8)
            if rot == 180:
                at[3] = 0
                just = {"left": "right", "right": "left"}.get(just, just)
            else:
                at[3] = (360 - rot) % 360
            eff = k.first(e, "effects")
            for x in [x for x in eff if isinstance(x, list) and x and x[0] == "justify"]:
                eff.remove(x)
            if just:
                eff.append(["justify", just])
