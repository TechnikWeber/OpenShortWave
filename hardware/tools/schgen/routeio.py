#!/usr/bin/env python3
"""The KiCad side of the router route.py (runs with KiCad's Python: in the container or on Windows).

    python3 routeio.py export BOARD GEOM.json [NET ...]     copper, rules, net classes and islands for route.py
    python3 routeio.py apply BOARD ROUTES.json OUT [--nolock]  add the routed tracks and vias, refill, save
    python3 routeio.py gndvias BOARD OUT SPEC.json           a ground via with a short track at given ground pads
    python3 routeio.py fills BOARD FILLS.json                the ground fill, islands kept, for stitch.py

The board must lie next to the project file (osw.kicad_pro, osw.kicad_dru): the net classes and the clearances
come from it, and the zone fill uses them. OUT is saved without touching the project file. Every item it adds is
locked (apply --nolock leaves them free; the routing was unlocked for the review by hand on 15 December 2026).
gndvias SPEC:
    {"auto": ["C112.2", ...],                                   the nearest free spot next to the pad
     "manual": [{"pad": "C912.2", "via": [x, y], "w": 0.4}],    a fixed spot, checked like the others
     "block": [[[x, y], ...], ...]}                              polygons where no via may go
"""
import json
import math
import sys
from collections import defaultdict

import pcbnew


def export(argv):
    src, out = argv[0], argv[1]
    want = set(argv[2:])
    b = pcbnew.LoadBoard(src)
    mm = pcbnew.ToMM
    LN = b.GetLayerName
    CU = [pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu]
    ERR = pcbnew.FromMM(0.003)

    def polys(sps):
        res = []
        for i in range(sps.OutlineCount()):
            o = sps.Outline(i)
            res.append([(round(mm(o.CPoint(j).x), 4), round(mm(o.CPoint(j).y), 4)) for j in range(o.PointCount())])
            # holes of the polygon are ignored (copper with holes is rare outside zones)
        return res

    items, idx = [], {}
    def add(obj, d):
        d['id'] = len(items)
        items.append(d)
        idx[obj.m_Uuid.AsString()] = d['id']
        return d

    nc = {}
    for name, ni in b.GetNetsByName().items():
        n = str(name)
        if n:
            nc[n] = ni.GetNetClassName()

    for fp in b.GetFootprints():
        ref = fp.GetReference()
        for p in fp.Pads():
            lays = [l for l in CU if p.IsOnLayer(l)]
            if not lays:
                continue
            d = {'kind': 'pad', 'ref': ref, 'pad': p.GetNumber(), 'net': p.GetNetname(), 'layers': [LN(l) for l in lays],
                 'center': [mm(p.GetPosition().x), mm(p.GetPosition().y)], 'smd': p.GetAttribute() == pcbnew.PAD_ATTRIB_SMD,
                 'orient': p.GetOrientationDegrees(), 'size': [mm(p.GetSizeX()), mm(p.GetSizeY())], 'polys': {}}
            for l in lays:
                sps = pcbnew.SHAPE_POLY_SET()
                p.TransformShapeToPolygon(sps, l, 0, ERR, pcbnew.ERROR_OUTSIDE)
                d['polys'][LN(l)] = polys(sps)
            if p.GetDrillSizeX() > 0:
                d['hole'] = [mm(p.GetPosition().x), mm(p.GetPosition().y), mm(max(p.GetDrillSizeX(), p.GetDrillSizeY())) / 2]
                if p.GetDrillSizeX() != p.GetDrillSizeY():
                    hs = p.GetEffectiveHoleShape()
                    d['hole_seg'] = [mm(hs.GetSeg().A.x), mm(hs.GetSeg().A.y), mm(hs.GetSeg().B.x), mm(hs.GetSeg().B.y), mm(hs.GetWidth()) / 2]
            add(p, d)
        for g in fp.GraphicalItems():
            if g.GetLayer() in CU and g.GetClass() in ('PCB_SHAPE', 'FP_SHAPE'):
                sps = pcbnew.SHAPE_POLY_SET()
                g.TransformShapeToPolygon(sps, g.GetLayer(), 0, ERR, pcbnew.ERROR_OUTSIDE)
                items.append({'id': len(items), 'kind': 'fpcopper', 'ref': ref, 'net': g.GetNetname() if hasattr(g, 'GetNetname') else '',
                              'layers': [LN(g.GetLayer())], 'polys': {LN(g.GetLayer()): polys(sps)}})

    for t in b.GetTracks():
        c = t.GetClass()
        if c == 'PCB_TRACK':
            add(t, {'kind': 'track', 'net': t.GetNetname(), 'layers': [LN(t.GetLayer())], 'locked': t.IsLocked(),
                    'seg': [mm(t.GetStart().x), mm(t.GetStart().y), mm(t.GetEnd().x), mm(t.GetEnd().y), mm(t.GetWidth())]})
        elif c == 'PCB_ARC':
            sps = pcbnew.SHAPE_POLY_SET()
            t.TransformShapeToPolygon(sps, t.GetLayer(), 0, ERR, pcbnew.ERROR_OUTSIDE)
            add(t, {'kind': 'arc', 'net': t.GetNetname(), 'layers': [LN(t.GetLayer())], 'polys': {LN(t.GetLayer()): polys(sps)},
                    'seg': [mm(t.GetStart().x), mm(t.GetStart().y), mm(t.GetEnd().x), mm(t.GetEnd().y), mm(t.GetWidth())]})
        elif c == 'PCB_VIA':
            add(t, {'kind': 'via', 'net': t.GetNetname(), 'layers': [LN(l) for l in CU],
                    'via': [mm(t.GetPosition().x), mm(t.GetPosition().y), mm(t.GetWidth(pcbnew.F_Cu)), mm(t.GetDrillValue())],
                    'hole': [mm(t.GetPosition().x), mm(t.GetPosition().y), mm(t.GetDrillValue()) / 2]})

    rules = []
    def zone_rule(z, owner=''):
        return {'name': z.GetZoneName(), 'owner': owner, 'layers': [LN(l) for l in z.GetLayerSet().Seq() if l in CU],
                'no_tracks': z.GetDoNotAllowTracks(), 'no_vias': z.GetDoNotAllowVias(), 'no_pads': z.GetDoNotAllowPads(),
                'polys': polys(z.Outline())}
    for z in b.Zones():
        if z.GetIsRuleArea():
            rules.append(zone_rule(z))
    for fp in b.GetFootprints():
        for z in fp.Zones():
            if z.GetIsRuleArea():
                rules.append(zone_rule(z, fp.GetReference()))

    ol = pcbnew.SHAPE_POLY_SET()
    b.GetBoardPolygonOutlines(ol, False)
    outline = polys(ol)

    # islands per net, from KiCad's connectivity
    conn = b.GetConnectivity()
    islands = {}
    bynet = {}
    for t in list(b.GetPads()) + list(b.GetTracks()):
        n = t.GetNetname()
        if not n or n == 'GND' or (want and n not in want):
            continue
        bynet.setdefault(n, []).append(t)
    for n, objs in bynet.items():
        seen, isl = set(), []
        for o in objs:
            u = o.m_Uuid.AsString()
            if u in seen:
                continue
            comp, stack = [], [o]
            seen.add(u)
            while stack:
                x = stack.pop()
                comp.append(idx.get(x.m_Uuid.AsString()))
                for y in conn.GetConnectedItems(x):
                    if y.GetNetname() != n:
                        continue
                    uy = y.m_Uuid.AsString()
                    if uy not in seen and uy in idx:
                        seen.add(uy)
                        stack.append(y)
            isl.append([c for c in comp if c is not None])
        islands[n] = isl

    fps = []
    for fp in b.GetFootprints():
        cy = fp.GetCourtyard(pcbnew.F_CrtYd if fp.GetLayer() == pcbnew.F_Cu else pcbnew.B_CrtYd)
        fps.append({'ref': fp.GetReference(), 'x': mm(fp.GetPosition().x), 'y': mm(fp.GetPosition().y), 'rot': fp.GetOrientationDegrees(),
                    'side': LN(fp.GetLayer()), 'crt': polys(cy), 'value': fp.GetValue()})
    json.dump({'items': items, 'rules': rules, 'outline': outline, 'islands': islands, 'netclass': nc, 'fps': fps}, open(out, 'w'))
    print('items', len(items), 'rules', len(rules), 'nets with islands', len(islands),
          'multi-island nets', sum(1 for v in islands.values() if len(v) > 1))


def apply(argv):
    src, routes, out = argv[0:3]
    lock = '--nolock' not in argv
    b = pcbnew.LoadBoard(src)
    R = json.load(open(routes))
    F = pcbnew.FromMM
    nets = b.GetNetsByName()
    lay = {b.GetLayerName(l): l for l in (pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu)}
    n = 0
    for t in R['tracks']:
        x1, y1, x2, y2, w = t['seg']
        tr = pcbnew.PCB_TRACK(b)
        tr.SetStart(pcbnew.VECTOR2I(F(x1), F(y1))); tr.SetEnd(pcbnew.VECTOR2I(F(x2), F(y2)))
        tr.SetWidth(F(w)); tr.SetLayer(lay[t['layer']]); tr.SetNet(nets[t['net']])
        tr.SetLocked(lock)
        b.Add(tr); n += 1
    for v in R['vias']:
        x, y, d, dr = v['via']
        via = pcbnew.PCB_VIA(b)
        via.SetPosition(pcbnew.VECTOR2I(F(x), F(y)))
        via.SetViaType(pcbnew.VIATYPE_THROUGH)
        via.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
        via.SetWidth(F(d)); via.SetDrill(F(dr)); via.SetNet(nets[v['net']])
        via.SetLocked(lock)
        b.Add(via); n += 1
    filler = pcbnew.ZONE_FILLER(b)
    filler.Fill(b.Zones())
    pcbnew.SaveBoard(out, b, True)  # keep the project file untouched
    print('added', n, 'items; saved', out)


def gndvias(argv):
    F, mm = pcbnew.FromMM, pcbnew.ToMM
    src, out, specf = argv[0:3]
    S = json.load(open(specf))
    b = pcbnew.LoadBoard(src)
    GND = b.FindNet('GND')
    GNDC = GND.GetNetCode()
    CU = [pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu]
    VD, VDR = 0.6, 0.3       # via of the Default class
    PAD_GAP = 0.15           # via copper to any pad, its own included: no via in or at a pad
    HOLE2HOLE = 0.5          # osw.kicad_pro
    EDGE = 0.5
    MINCLR = 0.2
    CELL = 2.0

    # ------------------------------------------------------------------ obstacles with a coarse grid index
    obst = []                # (item, x0, y0, x1, y1)
    grid = defaultdict(list)


    def index(it):
        bb = it.GetBoundingBox()
        x0, y0 = mm(bb.GetX()), mm(bb.GetY())
        x1, y1 = x0 + mm(bb.GetWidth()), y0 + mm(bb.GetHeight())
        k = len(obst)
        obst.append((it, x0, y0, x1, y1))
        for i in range(int(math.floor(x0 / CELL)), int(math.floor(x1 / CELL)) + 1):
            for j in range(int(math.floor(y0 / CELL)), int(math.floor(y1 / CELL)) + 1):
                grid[(i, j)].append(k)


    def near(x0, y0, x1, y1):
        seen = set()
        for i in range(int(math.floor(x0 / CELL)), int(math.floor(x1 / CELL)) + 1):
            for j in range(int(math.floor(y0 / CELL)), int(math.floor(y1 / CELL)) + 1):
                for k in grid.get((i, j), ()):
                    if k in seen:
                        continue
                    seen.add(k)
                    it, a0, b0, a1, b1 = obst[k]
                    if a1 >= x0 and a0 <= x1 and b1 >= y0 and b0 <= y1:
                        yield it


    for fp in b.GetFootprints():
        for p in fp.Pads():
            index(p)
        for g in fp.GraphicalItems():
            if g.GetLayer() in CU:
                index(g)
    for t in b.GetTracks():
        index(t)
    for d in b.GetDrawings():
        if d.GetLayer() in CU:
            index(d)

    blocks = []
    for z in b.Zones():
        if z.GetIsRuleArea() and z.GetDoNotAllowVias():
            blocks.append(('rule area ' + z.GetZoneName(), z.Outline()))
    for poly in S.get('block', []):
        sps = pcbnew.SHAPE_POLY_SET()
        sps.NewOutline()
        for x, y in poly:
            sps.Append(F(x), F(y))
        blocks.append(('block', sps))

    edge = pcbnew.SHAPE_POLY_SET()
    b.GetBoardPolygonOutlines(edge, False)
    EDGE_PTS = []
    for i in range(edge.OutlineCount()):
        ol = edge.Outline(i)
        EDGE_PTS.append([(mm(ol.CPoint(j).x), mm(ol.CPoint(j).y)) for j in range(ol.PointCount())])


    def d_pt_seg(px, py, ax, ay, bx, by):
        dx, dy = bx - ax, by - ay
        l2 = dx * dx + dy * dy
        t = 0.0 if l2 == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / l2))
        return math.hypot(px - ax - t * dx, py - ay - t * dy)


    def edge_dist(x, y):
        return min(d_pt_seg(x, y, *pts[j], *pts[(j + 1) % len(pts)]) for pts in EDGE_PTS for j in range(len(pts)))


    def is_net(it, code):
        return hasattr(it, 'GetNetCode') and it.GetNetCode() == code


    def holes(it):
        """(x, y, radius) of the drilled hole of a via or a through-hole pad, or None"""
        if it.Type() == pcbnew.PCB_VIA_T:
            return mm(it.GetPosition().x), mm(it.GetPosition().y), mm(it.GetDrillValue()) / 2
        if it.Type() == pcbnew.PCB_PAD_T and it.GetDrillSizeX() > 0:
            return mm(it.GetPosition().x), mm(it.GetPosition().y), mm(max(it.GetDrillSizeX(), it.GetDrillSizeY())) / 2
        return None


    def via_problem(x, y):
        """None if a ground via fits at (x, y), else the reason"""
        r = VD / 2
        if edge_dist(x, y) < EDGE + r or not edge.Contains(pcbnew.VECTOR2I(F(x), F(y))):
            return 'edge'
        for name, sps in blocks:
            if sps.Contains(pcbnew.VECTOR2I(F(x), F(y))) or sps.Collide(pcbnew.VECTOR2I(F(x), F(y)), F(r)):
                return name
        v = pcbnew.PCB_VIA(b)
        v.SetPosition(pcbnew.VECTOR2I(F(x), F(y)))
        v.SetViaType(pcbnew.VIATYPE_THROUGH)
        v.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
        v.SetWidth(F(VD))
        v.SetDrill(F(VDR))
        v.SetNet(GND)
        m = r + 1.0
        for it in near(x - m, y - m, x + m, y + m):
            h = holes(it)
            if h and math.hypot(h[0] - x, h[1] - y) - h[2] - VDR / 2 < HOLE2HOLE:
                return 'hole to hole'
            same = is_net(it, GNDC)
            if same and it.Type() != pcbnew.PCB_PAD_T:
                continue
            for L in CU:
                if not it.IsOnLayer(L):
                    continue
                clr = PAD_GAP if same else max(MINCLR, mm(it.GetOwnClearance(L)))
                if it.GetEffectiveShape(L).Collide(v.GetEffectiveShape(L), F(clr) - 1):
                    return f'clearance to {describe(it)} on {b.GetLayerName(L)}'
        return None


    def stub_problem(pad, x, y, w):
        L = pcbnew.F_Cu if pad.IsOnLayer(pcbnew.F_Cu) else pcbnew.B_Cu
        t = pcbnew.PCB_TRACK(b)
        t.SetStart(pad.GetPosition())
        t.SetEnd(pcbnew.VECTOR2I(F(x), F(y)))
        t.SetWidth(F(w))
        t.SetLayer(L)
        t.SetNet(GND)
        px, py = mm(pad.GetPosition().x), mm(pad.GetPosition().y)
        m = w / 2 + 1.0
        for it in near(min(px, x) - m, min(py, y) - m, max(px, x) + m, max(py, y) + m):
            if is_net(it, GNDC) or not it.IsOnLayer(L):
                continue
            clr = max(MINCLR, mm(it.GetOwnClearance(L)))
            if it.GetEffectiveShape(L).Collide(t.GetEffectiveShape(L), F(clr) - 1):
                return f'stub clearance to {describe(it)}'
        return None


    def describe(it):
        if it.Type() == pcbnew.PCB_PAD_T:
            return f'{it.GetParentFootprint().GetReference()}.{it.GetNumber()}'
        return f'{it.GetClass()} {it.GetNetname()}'


    def add(pad, x, y, w):
        L = pcbnew.F_Cu if pad.IsOnLayer(pcbnew.F_Cu) else pcbnew.B_Cu
        v = pcbnew.PCB_VIA(b)
        v.SetPosition(pcbnew.VECTOR2I(F(x), F(y)))
        v.SetViaType(pcbnew.VIATYPE_THROUGH)
        v.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
        v.SetWidth(F(VD))
        v.SetDrill(F(VDR))
        v.SetNet(GND)
        v.SetLocked(True)  # like every routed item of the board
        b.Add(v)
        index(v)
        t = pcbnew.PCB_TRACK(b)
        t.SetStart(pad.GetPosition())
        t.SetEnd(pcbnew.VECTOR2I(F(x), F(y)))
        t.SetWidth(F(w))
        t.SetLayer(L)
        t.SetNet(GND)
        t.SetLocked(True)
        b.Add(t)
        index(t)


    def find_pad(name):
        ref, num = name.rsplit('.', 1)
        fp = b.FindFootprintByReference(ref)
        ps = [p for p in fp.Pads() if p.GetNumber() == num and p.GetNetCode() == GNDC]
        if not ps:
            raise SystemExit(f'{name}: no ground pad')
        return fp, ps


    def stub_width(pad):
        s = pad.GetSize()
        return round(min(0.4, 0.8 * mm(min(s.x, s.y))), 2)


    ok = True
    for m in S.get('manual', []):
        fp, ps = find_pad(m['pad'])
        pad = ps[0]
        x, y = m['via']
        w = m.get('w', stub_width(pad))
        why = via_problem(x, y) or stub_problem(pad, x, y, w)
        if why:
            print(f"{m['pad']}: manual via at ({x}, {y}) does not fit: {why}")
            ok = False
            continue
        add(pad, x, y, w)
        print(f"{m['pad']}: via at ({x:.3f}, {y:.3f}), stub {w} mm (manual)")

    for name in S.get('auto', []):
        fp, ps = find_pad(name)
        for pad in ps:
            px, py = mm(pad.GetPosition().x), mm(pad.GetPosition().y)
            fx, fy = mm(fp.GetPosition().x), mm(fp.GetPosition().y)
            ox, oy = px - fx, py - fy
            ol = math.hypot(ox, oy) or 1.0
            ox, oy = ox / ol, oy / ol
            w = stub_width(pad)
            ps_shape = pad.GetEffectiveShape(pcbnew.F_Cu if pad.IsOnLayer(pcbnew.F_Cu) else pcbnew.B_Cu)
            cands = []
            for k in range(36):
                a = math.radians(k * 10)
                ux, uy = math.cos(a), math.sin(a)
                s = 0.2
                while s < 4.0:
                    c = pcbnew.SHAPE_CIRCLE(pcbnew.VECTOR2I(F(px + s * ux), F(py + s * uy)), F(VD / 2))
                    if not ps_shape.Collide(c, F(PAD_GAP)):
                        break
                    s += 0.05
                out_pen = 0.4 * (1 - (ux * ox + uy * oy))   # prefer the side away from the part
                for j in range(25):
                    cands.append((s + 0.1 * j + out_pen, px + (s + 0.1 * j) * ux, py + (s + 0.1 * j) * uy))
            cands.sort()
            for cost, x, y in cands:
                if via_problem(x, y) or stub_problem(pad, x, y, w):
                    continue
                x, y = round(x, 3), round(y, 3)
                add(pad, x, y, w)
                print(f'{name}: via at ({x:.3f}, {y:.3f}), {math.hypot(x - px, y - py):.2f} mm from the pad centre, stub {w} mm')
                break
            else:
                print(f'{name}: no spot found')
                ok = False

    filler = pcbnew.ZONE_FILLER(b)
    filler.Fill(b.Zones())
    pcbnew.SaveBoard(out, b, True)
    print('saved', out, '' if ok else '(with problems)')


def fills(argv):
    """The ground fill of F.Cu, In2.Cu and B.Cu as polygons for stitch.py (outlines with their holes, in mm). The
    zones are filled in memory without removing islands, so the pieces that KiCad removes count as fill: a stitching
    via brings them back. The board file is not changed."""
    src, out = argv[0:2]
    mm = pcbnew.ToMM
    b = pcbnew.LoadBoard(src)
    zones = [z for z in b.Zones() if not z.GetIsRuleArea() and z.GetNetname() == 'GND']
    for z in zones:
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_NEVER)
    pcbnew.ZONE_FILLER(b).Fill(b.Zones())

    def pts(chain):
        return [[round(mm(chain.CPoint(i).x), 4), round(mm(chain.CPoint(i).y), 4)] for i in range(chain.PointCount())]

    res = {}
    for name in ('F.Cu', 'In2.Cu', 'B.Cu'):
        lid = b.GetLayerID(name)
        res[name] = []
        for z in zones:
            if z.IsOnLayer(lid):
                ps = z.GetFilledPolysList(lid)
                for k in range(ps.OutlineCount()):
                    res[name].append({'outline': pts(ps.Outline(k)),
                                      'holes': [pts(ps.Hole(k, h)) for h in range(ps.HoleCount(k))]})
    json.dump(res, open(out, 'w'))
    print('ground fill pieces:', ', '.join(f'{name} {len(p)}' for name, p in res.items()), '->', out)


if __name__ == "__main__":
    cmds = {"export": export, "apply": apply, "gndvias": gndvias, "fills": fills}
    if len(sys.argv) < 3 or sys.argv[1] not in cmds:
        sys.exit(__doc__)
    cmds[sys.argv[1]](sys.argv[2:])
