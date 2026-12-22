#!/usr/bin/env python3
"""Grid router for OSW v0.2 and v0.3: a helper for the routing in KiCad (the KiCad file stays the source).

Reads the copper of the board (routeio.py export), routes nets island by island with A* on a raster of 0.05 mm over
the routable layers F.Cu, In2.Cu and B.Cu (In1 is the ground plane), and writes tracks and vias as JSON, which
routeio.py apply adds to the board. Clearances follow the net classes and the custom rules of osw.kicad_dru; check
every result with KiCad's DRC (with --schematic-parity) and layoutcheck.py --strict. Runs on the host
(numpy, Pillow: the .venv of the simulations), not in the KiCad container.

    python3 route.py route GEOM.json SPEC.json ROUTES.json [--refnets REFNETS.json] [--raster 0.1]
    python3 route.py refnets LAYOUTCHECK.txt GEOM.json REFNETS.json

SPEC: {"jobs": [{"net": "+5V", "lcost": [F.Cu, In2.Cu, B.Cu cost], "via_cost": 1.2,
                 "first": [["U101.3", "U205.10"], ...],   pairs of pads to join first, in this order
                 "skip": ["F901.1", ...],                  pads to leave alone
                 "via_points": [[x, y], ...]}, ...]}       a via near each point, for long nets (two shorter searches)
--raster: the raster in mm (0.05); 0.1 for long nets across the board, whose search would run out at 0.05.
REFNETS: the nets whose tracks layoutcheck.py checks for a ground reference (route.py refnets reads them from the
output of layoutcheck.py --strict); the router keeps vias and In2 copper of other nets off them.
"""
import json, math, heapq, time
from array import array
import numpy as np
from PIL import Image, ImageDraw

LAYERS = ['F.Cu', 'In1.Cu', 'In2.Cu', 'B.Cu']
CLASS = {  # width, clearance, via diameter, via drill (osw.kicad_pro, written by board.py CLASSES)
    'Default': (0.2, 0.2, 0.6, 0.3), 'Analog': (0.25, 0.25, 0.6, 0.3), 'Clock': (0.25, 0.25, 0.6, 0.3),
    'Gate': (0.3, 0.2, 0.6, 0.3), 'Switch': (1.2, 0.25, 0.8, 0.4),
    'HighCurrent': (2.0, 0.25, 0.8, 0.4), 'PA_HV': (0.6, 0.6, 0.8, 0.4), 'Power': (0.5, 0.2, 0.8, 0.4),
    'RF_PWR': (0.8, 0.6, 0.8, 0.4), 'RF_SIG': (0.36, 0.3, 0.6, 0.3)}
SI_CLOCKS = {'/CLK_RX', '/CLK_TX', '/CLK_MON', '/Synthesizer/CLK0_RAW', '/Synthesizer/CLK2_RAW',
             '/Synthesizer/TCXO_OUT', '/Synthesizer/XA_DRV', '/Synthesizer/XA'}
EDGE, HOLE2HOLE, HOLECLR = 0.5, 0.5, 0.25
SENSITIVE = {'Clock', 'RF_SIG', 'RF_PWR', 'PA_HV'}
# rule "Fine-pitch pins" of osw.kicad_dru: 0.15 mm; on v0.3 also the four EPC2052 and their LMG1020
FINE_PITCH = {'U301', 'U204', 'U901', 'Q811', 'Q821', 'Q831', 'Q841', 'U811', 'U821', 'U831', 'U841'}
NECK = 0.25  # width of a track at a pin narrower than its net class width
# switch nodes and other noisy or sensitive nets that unrelated routes should keep away from
SENSITIVE_NETS = {'/Envelope/SW_ENV', '/Power/SW_5VF', '/PA80_D', '/PA40_D', '/PA20_D', '/PA10_D', '/Receiver/I_N', '/Receiver/Q_N', '/Receiver/I_P',
                  '/Receiver/Q_P', '/Receiver/QSD_0', '/Receiver/QSD_90', '/Receiver/QSD_180', '/Receiver/QSD_270',
                  '/RX_I', '/RX_Q', '/Receiver/VBIAS', '/Receiver/I_AMP', '/Receiver/Q_AMP'}
# nets whose outer-layer tracks layoutcheck.py checks for an unbroken ground reference underneath (filled by
# main from --refnets, see route.py refnets)
REF_NETS = set()
ZONE_CLR = 0.3  # clearance of the ground zones
SQ2 = math.sqrt(2.0)
# 8 directions: E, SE, S, SW, W, NW, N, NE (k + 4 is the reverse)
DIRS = [(0, 1), (1, 1), (1, 0), (1, -1), (0, -1), (-1, -1), (-1, 0), (-1, 1)]


def clearance(net_a, cls_a, net_b, cls_b):
    c = max(CLASS[cls_a][1], CLASS.get(cls_b, CLASS['Default'])[1])
    if (net_a in SI_CLOCKS and cls_b in ('RF_SIG', 'Analog')) or (net_b in SI_CLOCKS and cls_a in ('RF_SIG', 'Analog')):
        c = max(c, 0.75)
    return c


# ---------------------------------------------------------------- exact geometry for short fanouts
def _d_pt_seg(px, py, ax, ay, bx, by):
    dx, dy = bx - ax, by - ay
    l2 = dx * dx + dy * dy
    t = 0.0 if l2 == 0 else max(0.0, min(1.0, ((px - ax) * dx + (py - ay) * dy) / l2))
    return math.hypot(px - ax - t * dx, py - ay - t * dy)


def _orient(p, q, r):
    return (q[0] - p[0]) * (r[1] - p[1]) - (q[1] - p[1]) * (r[0] - p[0])


def _d_seg_seg(a, b, c, d):
    if _orient(a, b, c) * _orient(a, b, d) < 0 and _orient(c, d, a) * _orient(c, d, b) < 0:
        return 0.0
    return min(_d_pt_seg(*a, *c, *d), _d_pt_seg(*b, *c, *d), _d_pt_seg(*c, *a, *b), _d_pt_seg(*d, *a, *b))


def _in_poly(x, y, poly):
    inside = False
    n = len(poly)
    for k in range(n):
        x1, y1 = poly[k]
        x2, y2 = poly[(k + 1) % n]
        if (y1 > y) != (y2 > y) and x < x1 + (y - y1) * (x2 - x1) / (y2 - y1):
            inside = not inside
    return inside


def _d_seg_poly(a, b, poly):
    if _in_poly(a[0], a[1], poly) or _in_poly(b[0], b[1], poly):
        return 0.0
    q = poly + poly[:1]
    return min(_d_seg_seg(a, b, p1, p2) for p1, p2 in zip(q, q[1:]))


def item_dist(it, layer, a, b):
    """Distance from the copper of item it on layer to the segment a-b (a point if a == b)."""
    if it['kind'] == 'via':
        x, y, d, _ = it['via']
        return _d_pt_seg(x, y, a[0], a[1], b[0], b[1]) - d / 2
    if it['kind'] == 'track':
        x1, y1, x2, y2, w = it['seg']
        return _d_seg_seg(a, b, (x1, y1), (x2, y2)) - w / 2
    polys = it.get('polys', {}).get(layer, [])
    return min((_d_seg_poly(a, b, p) for p in polys), default=float('inf'))


class Board:
    def __init__(self, geom):
        g = json.load(open(geom)) if isinstance(geom, str) else geom
        self.items = g['items']
        self.rules = g['rules']
        self.outline = g['outline']
        self.islands = g['islands']
        self.nc = g['netclass']
        self.fps = {f['ref']: f for f in g['fps']}
        for it in self.items:
            it['bbox'] = self._bbox(it)
        self.new_tracks, self.new_vias = [], []

    @staticmethod
    def _bbox(it):
        xs, ys = [], []
        if 'polys' in it:
            for ps in it['polys'].values():
                for p in ps:
                    xs += [q[0] for q in p]; ys += [q[1] for q in p]
        if 'seg' in it:
            x1, y1, x2, y2, w = it['seg']
            xs += [x1 - w / 2, x2 - w / 2, x1 + w / 2, x2 + w / 2]; ys += [y1 - w / 2, y2 - w / 2, y1 + w / 2, y2 + w / 2]
        if 'via' in it:
            x, y, d, _ = it['via']
            xs += [x - d / 2, x + d / 2]; ys += [y - d / 2, y + d / 2]
        if 'hole' in it:
            x, y, rr = it['hole']
            xs += [x - rr, x + rr]; ys += [y - rr, y + rr]
        return (min(xs), min(ys), max(xs), max(ys)) if xs else (0, 0, 0, 0)

    def cls(self, net):
        return self.nc.get(net, 'Default')

    def add_track(self, net, x1, y1, x2, y2, w, layer):
        it = {'kind': 'track', 'net': net, 'layers': [layer], 'seg': [x1, y1, x2, y2, w], 'new': True, 'id': len(self.items)}
        it['bbox'] = self._bbox(it)
        self.items.append(it)
        self.new_tracks.append(it)
        return it

    def add_via(self, net, x, y, d, drill):
        it = {'kind': 'via', 'net': net, 'layers': list(LAYERS), 'via': [x, y, d, drill], 'hole': [x, y, drill / 2],
              'new': True, 'id': len(self.items)}
        it['bbox'] = self._bbox(it)
        self.items.append(it)
        self.new_vias.append(it)
        return it


class Raster:
    """A window of the board, r mm per cell; cell (i, j) has its centre at (x0 + (j + .5) r, y0 + (i + .5) r)."""

    def __init__(self, x0, y0, x1, y1, r):
        self.r = r
        self.x0, self.y0 = x0, y0
        self.W = int(math.ceil((x1 - x0) / r)) + 2
        self.H = int(math.ceil((y1 - y0) / r)) + 2
        self.x0 -= r; self.y0 -= r          # one frame cell on every side, kept blocked

    def p(self, x, y):
        return ((x - self.x0) / self.r - 0.5, (y - self.y0) / self.r - 0.5)

    def cell(self, x, y):
        return (int(round((y - self.y0) / self.r - 0.5)), int(round((x - self.x0) / self.r - 0.5)))

    def xy(self, i, j):
        return (self.x0 + (j + 0.5) * self.r, self.y0 + (i + 0.5) * self.r)

    def image(self):
        im = Image.new('L', (self.W, self.H), 0)
        return im, ImageDraw.Draw(im)

    def draw_poly(self, dr, pts, d, val=255):
        r = self.r
        q = [self.p(x, y) for x, y in pts]
        if len(q) >= 3:
            dr.polygon(q, fill=val)
        if d > 0:
            wpx = max(1, int(math.ceil(2 * d / r)))
            for a, b in zip(q, q[1:] + q[:1]):
                dr.line([a, b], fill=val, width=wpx)
            rp = d / r
            for x, y in q:
                dr.ellipse([x - rp, y - rp, x + rp, y + rp], fill=val)

    def draw_seg(self, dr, x1, y1, x2, y2, half, val=255):
        r = self.r
        a, b = self.p(x1, y1), self.p(x2, y2)
        rp = half / r
        if (a[0] - b[0]) ** 2 + (a[1] - b[1]) ** 2 > 1e-9:
            dr.line([a, b], fill=val, width=max(1, int(math.ceil(2 * half / r))))
        for x, y in (a, b):
            dr.ellipse([x - rp, y - rp, x + rp, y + rp], fill=val)

    def draw_circle(self, dr, x, y, rad, val=255):
        cx, cy = self.p(x, y)
        rp = rad / self.r
        dr.ellipse([cx - rp, cy - rp, cx + rp, cy + rp], fill=val)


def item_draw(R, dr, it, layer, d, val=255):
    """Draw item it on layer, grown by d."""
    if it['kind'] in ('pad', 'arc', 'fpcopper'):
        for poly in it['polys'].get(layer, []):
            R.draw_poly(dr, poly, d, val)
    elif it['kind'] == 'track':
        x1, y1, x2, y2, w = it['seg']
        R.draw_seg(dr, x1, y1, x2, y2, w / 2 + d, val)
    elif it['kind'] == 'via':
        x, y, dia, _ = it['via']
        R.draw_circle(dr, x, y, dia / 2 + d, val)


class Router:
    def __init__(self, board, r=0.05, margin=None, log=print):
        self.B = board
        self.r = r
        self.margin = margin if margin is not None else r * 1.25 + 0.01
        self.log = log
        self.penalty_regions = []    # (polygon, layers or None, factor, nets exempt)
        self.in2_guard = 1.0          # mm of In2 kept free under B.Cu clock/RF/analog tracks
        self.stats = []

    # ------------------------------------------------------------------ masks
    def masks(self, R, net, width, via_d, via_drill, layers, extra_block=None):
        B, m = self.B, self.margin
        cls = B.cls(net)
        L = len(layers)
        free = np.zeros((L, R.H, R.W), dtype=bool)
        x0, y0 = R.x0, R.y0
        x1, y1 = x0 + R.W * R.r, y0 + R.H * R.r
        grow_max = 1.0 + width
        near = [it for it in B.items if not (it['bbox'][0] > x1 + grow_max or it['bbox'][2] < x0 - grow_max or
                                             it['bbox'][1] > y1 + grow_max or it['bbox'][3] < y0 - grow_max)]
        # board inside, minus the edge clearance
        inside_im, inside_dr = R.image()
        for poly in B.outline:
            R.draw_poly(inside_dr, poly, 0, 255)
        edge_im, edge_dr = R.image()
        for poly in B.outline:
            q = poly + poly[:1]
            for a, b in zip(q, q[1:]):
                R.draw_seg(edge_dr, a[0], a[1], b[0], b[1], EDGE + width / 2 + m, 255)
        inside = (np.asarray(inside_im) > 0) & ~(np.asarray(edge_im) > 0)
        soft_in2 = None
        for li, layer in enumerate(layers):
            im, dr = R.image()
            for it in near:
                if it['net'] == net or layer not in it['layers']:
                    continue
                c = clearance(net, cls, it['net'], B.cls(it['net']))
                if it['kind'] == 'pad' and it.get('ref') in FINE_PITCH and c < 0.75:
                    c = min(c, 0.15)
                item_draw(R, dr, it, layer, c + width / 2 + m)
                if 'hole' in it and it['kind'] == 'pad':
                    x, y, hr = it['hole']
                    R.draw_circle(dr, x, y, hr + HOLECLR + width / 2 + m)
            for ru in B.rules:
                if ru['no_tracks'] and layer in ru['layers']:
                    for poly in ru['polys']:
                        R.draw_poly(dr, poly, width / 2 + m)
            if layer == 'In2.Cu':
                # the reference plane of B.Cu signals stays whole
                # under sensitive and analog B.Cu tracks: blocked; under other signals: crossing costs, running along
                # them costs a lot (soft guard, applied to mult below)
                soft_im, soft_dr = R.image()
                for it in near:
                    if it['kind'] == 'track' and 'B.Cu' in it['layers'] and it['net'] != net and it['net'] != 'GND':
                        c_ = B.cls(it['net'])
                        if c_ in ('Power', 'HighCurrent', 'PA_HV') and it['net'] not in REF_NETS:
                            continue
                        x1_, y1_, x2_, y2_, w_ = it['seg']
                        if c_ in SENSITIVE or c_ == 'Analog' or it['net'] in SENSITIVE_NETS or it['net'] in REF_NETS:
                            R.draw_seg(dr, x1_, y1_, x2_, y2_, w_ / 2 + self.in2_guard + width / 2, 255)
                        else:
                            R.draw_seg(soft_dr, x1_, y1_, x2_, y2_, w_ / 2 + 0.5 + width / 2, 255)
                soft_in2 = (li, np.asarray(soft_im) > 0)
            if extra_block:
                for poly, lays in extra_block:
                    if lays == 'vias':
                        continue
                    if lays is None or layer in lays:
                        R.draw_poly(dr, poly, width / 2 + m)
            free[li] = inside & ~(np.asarray(im) > 0)
        # vias
        im, dr = R.image()
        for it in near:
            for layer in LAYERS:
                if layer in it['layers'] and it['net'] != net:
                    c = clearance(net, cls, it['net'], B.cls(it['net']))
                    if it['kind'] == 'track' and it['net'] in REF_NETS:
                        # the antipad of the via in the adjoining ground plane stays off the projection of the track
                        c = max(c, ZONE_CLR + 0.05)
                    item_draw(R, dr, it, layer, c + via_d / 2 + m)
            if 'hole' in it:
                x, y, hr = it['hole']
                R.draw_circle(dr, x, y, hr + HOLE2HOLE + via_drill / 2 + m)
            if it['kind'] == 'pad' and it.get('smd'):
                for layer in it['layers']:
                    item_draw(R, dr, it, layer, via_d / 2 + 0.05)
        for ru in B.rules:
            if ru['no_vias']:
                for poly in ru['polys']:
                    R.draw_poly(dr, poly, via_d / 2 + m)
        if extra_block:
            for poly, lays in extra_block:
                if lays is None or lays == 'vias':
                    R.draw_poly(dr, poly, via_d / 2 + m)
        eim, edr = R.image()
        for poly in B.outline:
            q = poly + poly[:1]
            for a, b in zip(q, q[1:]):
                R.draw_seg(edr, a[0], a[1], b[0], b[1], EDGE + via_d / 2 + m, 255)
        via_ok = (np.asarray(inside_im) > 0) & ~(np.asarray(im) > 0) & ~(np.asarray(eim) > 0)
        for a in (free,):
            a[:, 0, :] = a[:, -1, :] = False
            a[:, :, 0] = a[:, :, -1] = False
        via_ok[0, :] = via_ok[-1, :] = False
        via_ok[:, 0] = via_ok[:, -1] = False
        # penalties: keep away from clock, RF, switch nodes and the receiver
        mult = np.ones((L, R.H, R.W), dtype=np.float32)
        if soft_in2 is not None:
            mult[soft_in2[0]][soft_in2[1]] = 4.0
        for li, layer in enumerate(layers):
            im1, dr1 = R.image()
            im2, dr2 = R.image()
            for it in near:
                if it['net'] == net or layer not in it['layers'] or it['kind'] not in ('track', 'pad', 'via', 'arc'):
                    continue
                c_ = B.cls(it['net'])
                if c_ in ('RF_SIG', 'Clock') or it['net'] in SENSITIVE_NETS:
                    item_draw(R, dr1, it, layer, 3.0)
                    item_draw(R, dr2, it, layer, 1.2)
                elif c_ in SENSITIVE:
                    item_draw(R, dr1, it, layer, 1.6)
                    item_draw(R, dr2, it, layer, 0.8)
            mult[li][np.asarray(im1) > 0] = np.maximum(mult[li][np.asarray(im1) > 0], 3.0)
            mult[li][np.asarray(im2) > 0] = 8.0
            for poly, lays, fac, exempt in self.penalty_regions:
                if net in exempt or (lays is not None and layer not in lays):
                    continue
                pim, pdr = R.image()
                R.draw_poly(pdr, poly, 0, 255)
                sel = np.asarray(pim) > 0
                mult[li][sel] = np.maximum(mult[li][sel], fac)
        return free, via_ok, mult, near

    # ------------------------------------------------------------------ anchors
    def anchors(self, R, island_ids, net, layers, free, pad_only=False):
        """Cells (l, i, j) from which a route may start or end, with an exact point to snap to."""
        B = self.B
        res = []
        for iid in island_ids:
            it = B.items[iid]
            if it['kind'] == 'pad':
                x, y = it['center']
                for layer in it['layers']:
                    if layer in layers:
                        li = layers.index(layer)
                        i, j = R.cell(x, y)
                        if 0 < i < R.H - 1 and 0 < j < R.W - 1:
                            res.append((li, i, j, ('pt', x, y), iid))
            elif it['kind'] == 'via' and not pad_only:
                x, y = it['via'][:2]
                for li, layer in enumerate(layers):
                    i, j = R.cell(x, y)
                    if 0 < i < R.H - 1 and 0 < j < R.W - 1:
                        res.append((li, i, j, ('pt', x, y), iid))
            elif it['kind'] == 'track' and not pad_only:
                layer = it['layers'][0]
                if layer not in layers:
                    continue
                li = layers.index(layer)
                x1, y1, x2, y2, w = it['seg']
                n = max(1, int(math.hypot(x2 - x1, y2 - y1) / (R.r * 2)))
                for k in range(n + 1):
                    t = k / n
                    x, y = x1 + (x2 - x1) * t, y1 + (y2 - y1) * t
                    i, j = R.cell(x, y)
                    if 0 < i < R.H - 1 and 0 < j < R.W - 1:
                        res.append((li, i, j, ('seg', x1, y1, x2, y2), iid))
        return res

    # ------------------------------------------------------------------ search
    def astar(self, free, via_ok, mult, lcost, srcs, tmask, via_cost, max_exp=3_000_000, turn45=0.2, turn90=0.5, min_via_gap=20,
              hweight=1.0):
        L, H, W = free.shape
        N = H * W
        r = self.r
        freef = bytearray(free.reshape(-1).astype(np.uint8).tobytes())
        viaf = bytearray(via_ok.reshape(-1).astype(np.uint8).tobytes())
        multf = array('f', (mult * np.array(lcost, dtype=np.float32)[:, None, None]).reshape(-1).tobytes())
        tflat = bytearray(tmask.reshape(-1).astype(np.uint8).tobytes())
        ti, tj = np.nonzero(tmask.any(axis=0))
        if len(ti) == 0:
            return None
        ti0, ti1, tj0, tj1 = int(ti.min()), int(ti.max()), int(tj.min()), int(tj.max())
        hmin = r * float(min(lcost)) * hweight
        INF = float('inf')
        g = {}
        par = {}
        dirs = {}
        heap = []
        offs = [di * W + dj for di, dj in DIRS]
        base = [r * (SQ2 if di and dj else 1.0) for di, dj in DIRS]
        turn = [0.0, turn45, turn90, 5.0, 50.0, 5.0, turn90, turn45]

        def h(i, j):
            dy = ti0 - i if i < ti0 else (i - ti1 if i > ti1 else 0)
            dx = tj0 - j if j < tj0 else (j - tj1 if j > tj1 else 0)
            if dx < dy:
                dx, dy = dy, dx
            return (dx - dy + SQ2 * dy) * hmin

        since = {}
        for (l, i, j) in srcs:
            n = l * N + i * W + j
            if not freef[n] and not tflat[n]:
                continue
            g[n] = 0.0
            par[n] = -1
            dirs[n] = 8
            since[n] = 10 ** 6
            heapq.heappush(heap, (h(i, j), 0.0, n))
        exp = 0
        found = None
        while heap:
            f, gc, n = heapq.heappop(heap)
            if gc > g.get(n, INF):
                continue
            if tflat[n]:
                found = n
                break
            exp += 1
            if exp > max_exp:
                break
            l, rem = divmod(n, N)
            i, j = divmod(rem, W)
            if rem < W or rem >= N - W or j == 0 or j == W - 1:
                continue        # a cell on the border of the raster (a source can lie there): no neighbours
            d0 = dirs[n]
            mn = multf[n]
            for k in range(8):
                m = n + offs[k]
                if not freef[m]:
                    continue
                if k & 1:   # diagonal: both orthogonal neighbours must be free too (no corner cutting)
                    if not freef[n + offs[(k + 1) % 8]] and not freef[n + offs[(k + 7) % 8]]:
                        continue
                c = base[k] * (mn + multf[m]) * 0.5
                if d0 < 8 and d0 != k:
                    c += turn[(k - d0) % 8]
                ng = gc + c
                if ng < g.get(m, INF):
                    g[m] = ng
                    par[m] = n
                    dirs[m] = k
                    since[m] = since[n] + 1
                    di, dj = DIRS[k]
                    heapq.heappush(heap, (ng + h(i + di, j + dj), ng, m))
            if viaf[rem] and since[n] >= min_via_gap:
                for l2 in range(L):
                    if l2 == l:
                        continue
                    m = l2 * N + rem
                    if not freef[m]:
                        continue
                    ng = gc + via_cost
                    if ng < g.get(m, INF):
                        g[m] = ng
                        par[m] = n
                        dirs[m] = 8
                        since[m] = 0
                        heapq.heappush(heap, (ng + h(i, j), ng, m))
        self._last_exp = exp
        if found is None:
            return None
        path = []
        n = found
        while n != -1:
            l, rem = divmod(n, N)
            i, j = divmod(rem, W)
            path.append((l, i, j))
            n = par[n]
        path.reverse()
        return path

    # ------------------------------------------------------------------ geometry of a path
    def seg_free(self, fl, a, b):
        """Octilinear segment from cell a to cell b free on layer mask fl (H x W)?"""
        (i0, j0), (i1, j1) = a, b
        di, dj = i1 - i0, j1 - j0
        n = max(abs(di), abs(dj))
        if n == 0:
            return True
        if not (di == 0 or dj == 0 or abs(di) == abs(dj)):
            return False
        si, sj = (di > 0) - (di < 0), (dj > 0) - (dj < 0)
        for k in range(n + 1):
            if not fl[i0 + si * k, j0 + sj * k]:
                return False
            if si and sj and k < n:
                if not fl[i0 + si * k + si, j0 + sj * k] and not fl[i0 + si * k, j0 + sj * k + sj]:
                    return False
        return True

    def octi(self, fl, a, b):
        """Shortest octilinear connection a -> b with at most one bend that is free: list of cells or None."""
        (i0, j0), (i1, j1) = a, b
        di, dj = i1 - i0, j1 - j0
        if di == 0 or dj == 0 or abs(di) == abs(dj):
            return [a, b] if self.seg_free(fl, a, b) else None
        si, sj = (di > 0) - (di < 0), (dj > 0) - (dj < 0)
        dmin = min(abs(di), abs(dj))
        for c in ((i0 + si * dmin, j0 + sj * dmin), (i1 - si * dmin, j1 - sj * dmin)):
            if self.seg_free(fl, a, c) and self.seg_free(fl, c, b):
                return [a, c, b]
        return None

    def smooth(self, fl, cells):
        """Greedy shortcut of a run of cells into octilinear segments (corner list)."""
        if len(cells) <= 2:
            return list(cells)
        out = [cells[0]]
        k = 0
        n = len(cells)
        while k < n - 1:
            best = None
            t = k + 1
            misses = 0
            while t < n:
                pth = self.octi(fl, cells[k], cells[t])
                if pth is not None:
                    best = (t, pth)
                    misses = 0
                else:
                    misses += 1
                    if misses > 40:
                        break
                t += 1
            if best is None:
                out.append(cells[k + 1])
                k += 1
                continue
            t, pth = best
            out.extend(pth[1:])
            k = t
        # drop collinear points
        res = [out[0]]
        for c in out[1:]:
            if c == res[-1]:
                continue
            if len(res) >= 2:
                a, b = res[-2], res[-1]
                d1 = (np.sign(b[0] - a[0]), np.sign(b[1] - a[1]))
                d2 = (np.sign(c[0] - b[0]), np.sign(c[1] - b[1]))
                if d1 == d2:
                    res[-1] = c
                    continue
            res.append(c)
        return res

    # ------------------------------------------------------------------ one connection
    def _prepare(self, R, net, w, vd, vdr, layers, extra_block, src_ids, dst_ids, pad_only_dst):
        B = self.B
        free, via_ok, mult, near = self.masks(R, net, w, vd, vdr, layers, extra_block)
        src = self.anchors(R, src_ids, net, layers, free)
        dst = self.anchors(R, dst_ids, net, layers, free, pad_only=pad_only_dst)
        if not src or not dst:
            return None
        tmask = np.zeros_like(free)
        snap_dst = {}
        for (l, i, j, snap, iid) in dst:
            tmask[l, i, j] = True
            snap_dst[(l, i, j)] = snap
            free[l, i, j] = True
        snap_src = {}
        srcs = []
        for (l, i, j, snap, iid) in src:
            free[l, i, j] = True
            snap_src[(l, i, j)] = snap
            srcs.append((l, i, j))
        # let the route enter its own pads: free the pad copper of both islands on their layers
        for iid in list(src_ids) + list(dst_ids):
            it = B.items[iid]
            if it['kind'] != 'pad':
                continue
            for li, layer in enumerate(layers):
                if layer in it['layers']:
                    im, dr = R.image()
                    for poly in it['polys'][layer]:
                        R.draw_poly(dr, poly, 0, 255)
                    em, edr = R.image()
                    for poly in it['polys'][layer]:
                        q = poly + poly[:1]
                        for a_, b_ in zip(q, q[1:]):
                            R.draw_seg(edr, a_[0], a_[1], b_[0], b_[1], w / 2 + self.r, 255)
                    interior = (np.asarray(im) > 0) & ~(np.asarray(em) > 0)
                    free[li] |= interior
        return free, via_ok, mult, tmask, srcs, snap_src, snap_dst

    def narrow_only(self, ids, w):
        """True if the island is nothing but pads too narrow for a track of width w."""
        for iid in ids:
            it = self.B.items[iid]
            if it['kind'] != 'pad' or min(it['size']) >= w + 2 * self.r:
                return False
        return True

    @staticmethod
    def line_cells(a, b):
        (i0, j0), (i1, j1) = a, b
        n = max(abs(i1 - i0), abs(j1 - j0))
        if n == 0:
            return [a]
        si, sj = (i1 > i0) - (i1 < i0), (j1 > j0) - (j1 < j0)
        if (i1 - i0) and (j1 - j0) and abs(i1 - i0) != abs(j1 - j0):
            return [(round(i0 + (i1 - i0) * k / n), round(j0 + (j1 - j0) * k / n)) for k in range(n + 1)]
        return [(i0 + si * k, j0 + sj * k) for k in range(n + 1)]

    def connect(self, net, src_ids, dst_ids, layers=('F.Cu', 'In2.Cu', 'B.Cu'), lcost=None, width=None,
                via=None, margin_mm=8.0, via_cost=None, extra_block=None, max_exp=3_000_000, pad_only_dst=False,
                hweight=1.0):
        B = self.B
        cls = B.cls(net)
        w = width or CLASS[cls][0]
        vd, vdr = via or CLASS[cls][2:]
        layers = list(layers)
        lcost = lcost or [1.0] * len(layers)
        via_cost = via_cost if via_cost is not None else 2.0
        # a window around the nearest pair of points of the two islands
        P, Q = self.island_points(src_ids), self.island_points(dst_ids)
        d, p, q = min((math.hypot(a[0] - b[0], a[1] - b[1]), a, b) for a in P for b in Q)
        x0 = min(p[0], q[0]) - margin_mm
        y0 = min(p[1], q[1]) - margin_mm
        x1 = max(p[0], q[0]) + margin_mm
        y1 = max(p[1], q[1]) + margin_mm
        R = Raster(x0, y0, x1, y1, self.r)
        t0 = time.time()
        gap = int(math.ceil((HOLE2HOLE + vdr + 0.05) / self.r))
        path, wide, wr = None, None, w
        narrow = w > NECK + 1e-9 and (self.narrow_only(src_ids, w) or self.narrow_only(dst_ids, w))
        prep = self._prepare(R, net, w, vd, vdr, layers, extra_block, src_ids, dst_ids, pad_only_dst)
        if prep is not None and not narrow:
            free, via_ok, mult, tmask, srcs, snap_src, snap_dst = prep
            path = self.astar(free, via_ok, mult, lcost, srcs, tmask, via_cost, max_exp=max_exp, min_via_gap=gap,
                              hweight=hweight)
            if path is None and w > NECK + 1e-9 and self._last_exp < 2000:
                narrow = True
        if narrow:
            # neck down: route with the narrow width, then widen every stretch that has room for the full width
            wide = prep[0] if prep is not None else self.masks(R, net, w, vd, vdr, layers, extra_block)[0]
            vd, vdr = via or (min(vd, 0.6), min(vdr, 0.3))
            prep = self._prepare(R, net, NECK, vd, vdr, layers, extra_block, src_ids, dst_ids, pad_only_dst)
            if prep is not None:
                free, via_ok, mult, tmask, srcs, snap_src, snap_dst = prep
                wr = NECK
                path = self.astar(free, via_ok, mult, lcost, srcs, tmask, via_cost, max_exp=max_exp, min_via_gap=gap,
                                  hweight=hweight)
        dt = time.time() - t0
        if path is None:
            self.log(f'  FAIL {net}: no path ({self._last_exp} expansions, {dt:.1f} s, window {R.W}x{R.H})')
            return None
        # split into runs per layer
        runs, cur = [], [path[0]]
        for c in path[1:]:
            if c[0] != cur[-1][0]:
                runs.append(cur)
                cur = [c]
            else:
                cur.append(c)
        runs.append(cur)
        segs, vias = [], []
        minrun = int(0.8 / self.r)
        for ri, run in enumerate(runs):
            l = run[0][0]
            cells = [(i, j) for _, i, j in run]
            corners = self.smooth(free[l], cells)
            ptsxy = [list(R.xy(i, j)) for i, j in corners]
            if ri == 0:
                s = snap_src.get(run[0])
                if s:
                    ptsxy[0] = list(snap_point(s, ptsxy[0]))
            if ri == len(runs) - 1:
                s = snap_dst.get(run[-1])
                if s:
                    ptsxy[-1] = list(snap_point(s, ptsxy[-1]))
            for k_, (a, b) in enumerate(zip(ptsxy, ptsxy[1:])):
                if math.hypot(b[0] - a[0], b[1] - a[1]) <= 1e-6:
                    continue
                if wide is None:
                    segs.append((a[0], a[1], b[0], b[1], layers[l], wr))
                    continue
                lc = self.line_cells(corners[k_], corners[k_ + 1])
                n = len(lc) - 1
                ok = [bool(wide[l][i, j]) for i, j in lc]
                wruns, k = [], 0
                while k <= n:
                    if ok[k]:
                        s0 = k
                        while k + 1 <= n and ok[k + 1]:
                            k += 1
                        if k - s0 >= minrun or (s0 == 0 and k == n):
                            wruns.append((s0, k))
                    k += 1

                def pt(k):
                    t = k / n if n else 0.0
                    return a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t
                cur_k = 0
                for (s0, e0) in wruns:
                    if s0 > cur_k:
                        segs.append((*pt(cur_k), *pt(s0), layers[l], NECK))
                    if e0 > s0:
                        segs.append((*pt(s0), *pt(e0), layers[l], w))
                    cur_k = e0
                if cur_k < n:
                    segs.append((*pt(cur_k), *pt(n), layers[l], NECK))
            if ri < len(runs) - 1:
                vias.append(tuple(R.xy(run[-1][1], run[-1][2])))
        for (x1_, y1_, x2_, y2_, layer, ww) in segs:
            if math.hypot(x2_ - x1_, y2_ - y1_) > 1e-6:
                B.add_track(net, round(x1_, 4), round(y1_, 4), round(x2_, 4), round(y2_, 4), ww, layer)
        for (x, y) in vias:
            B.add_via(net, round(x, 4), round(y, 4), vd, vdr)
        length = sum(math.hypot(s_[2] - s_[0], s_[3] - s_[1]) for s_ in segs)
        self.stats.append((net, length, len(vias), dt))
        nk = sum(math.hypot(s_[2] - s_[0], s_[3] - s_[1]) for s_ in segs if s_[5] < w - 1e-9)
        self.log(f'  ok {net}: {length:.1f} mm' + (f' ({nk:.1f} mm necked to {NECK})' if nk > 0 else '') +
                 f', {len(vias)} vias, {self._last_exp} exp, {dt:.1f} s')
        return segs, vias


    def fanout(self, net, pad, extra_block=None, limit=6):
        """Escapes for a pin that the raster cannot leave, checked with exact distances: a short stub on the pin's
        layer (along the pin, out at 45 degrees, or square to it) and a via at its end. Best first."""
        B = self.B
        cls = B.cls(net)
        layer = pad['layers'][0]
        cx, cy = pad['center']
        pts = [p for poly in pad['polys'][layer] for p in poly]
        mx = sum(p[0] for p in pts) / len(pts)
        my = sum(p[1] for p in pts) / len(pts)
        sxx = sum((p[0] - mx) ** 2 for p in pts)
        syy = sum((p[1] - my) ** 2 for p in pts)
        sxy = sum((p[0] - mx) * (p[1] - my) for p in pts)
        ang = 0.5 * math.atan2(2 * sxy, sxx - syy)
        u = (math.cos(ang), math.sin(ang))
        v = (-u[1], u[0])
        hl = max(abs((p[0] - cx) * u[0] + (p[1] - cy) * u[1]) for p in pts)
        hw = max(abs((p[0] - cx) * v[0] + (p[1] - cy) * v[1]) for p in pts)
        fp = B.fps.get(pad['ref'])
        if fp and (cx - fp['x']) * u[0] + (cy - fp['y']) * u[1] < 0:
            u = (-u[0], -u[1])
        add = lambda p, d, k: (p[0] + d[0] * k, p[1] + d[1] * k)
        polylines = []
        for e in (0.15, 0.3, 0.5, 0.75, 1.0, 1.4, 1.8):
            polylines.append([(cx, cy), add((cx, cy), u, hl + e)])
        for e in (0.0, 0.2, 0.4):
            p1 = add((cx, cy), u, hl + e)
            for sgn in (1, -1):
                dg = ((u[0] + sgn * v[0]) / SQ2, (u[1] + sgn * v[1]) / SQ2)
                for L in (0.35, 0.6, 0.85, 1.1, 1.4):
                    polylines.append([(cx, cy), p1, add(p1, dg, L)])
        for sfrac in (0.0, 0.35, 0.7):
            p0 = add((cx, cy), u, sfrac * hl)
            for sgn in (1, -1):
                dv = (v[0] * sgn, v[1] * sgn)
                for L in (0.4, 0.6, 0.8, 1.0, 1.3):
                    polylines.append(([(cx, cy), p0] if sfrac else [(cx, cy)]) + [add(p0, dv, hw + L)])
        widths = [w for w in (min(NECK, CLASS[cls][0]), 0.2) if w <= CLASS[cls][0]]
        bbox = (cx - 4, cy - 4, cx + 4, cy + 4)
        near = [it for it in B.items if not (it['bbox'][0] > bbox[2] or it['bbox'][2] < bbox[0] or
                                             it['bbox'][1] > bbox[3] or it['bbox'][3] < bbox[1])]

        def clr(it):
            c = clearance(net, cls, it['net'], B.cls(it['net']))
            if it['kind'] == 'pad' and it.get('ref') in FINE_PITCH and c < 0.75:
                c = min(c, 0.15)
            return c

        def stub_ok(pl, w):
            for a, b in zip(pl, pl[1:]):
                for it in near:
                    if it['net'] == net or layer not in it['layers']:
                        continue
                    if item_dist(it, layer, a, b) < clr(it) + w / 2:
                        return False
                    if 'hole' in it and it['kind'] == 'pad':
                        hx, hy, hr = it['hole']
                        if _d_pt_seg(hx, hy, *a, *b) < hr + HOLECLR + w / 2:
                            return False
                for ru in B.rules:
                    if ru['no_tracks'] and layer in ru['layers']:
                        for poly in ru['polys']:
                            if _d_seg_poly(a, b, poly) < w / 2:
                                return False
                for poly, lays in (extra_block or []):
                    if lays != 'vias' and (lays is None or layer in lays) and _d_seg_poly(a, b, poly) < w / 2:
                        return False
                for poly in B.outline:
                    q = poly + poly[:1]
                    if min(_d_seg_seg(a, b, p1, p2) for p1, p2 in zip(q, q[1:])) < EDGE + w / 2:
                        return False
            return True

        def via_ok(p, d, drill):
            for it in near:
                if 'hole' in it:
                    hx, hy, hr = it['hole']
                    if math.hypot(hx - p[0], hy - p[1]) - hr - drill / 2 < HOLE2HOLE:
                        return False
                for lay in LAYERS:
                    if lay not in it['layers']:
                        continue
                    dist = item_dist(it, lay, p, p)
                    if it['net'] == net:
                        if it['kind'] == 'pad' and it.get('smd') and dist < d / 2 + 0.05:
                            return False
                        continue
                    if dist < clr(it) + d / 2:
                        return False
            for ru in B.rules:
                if ru['no_vias']:
                    for poly in ru['polys']:
                        if _in_poly(p[0], p[1], poly) or _d_seg_poly(p, p, poly) < d / 2:
                            return False
            for poly, lays in (extra_block or []):
                if (lays is None or lays == 'vias') and (_in_poly(p[0], p[1], poly) or _d_seg_poly(p, p, poly) < d / 2):
                    return False
            for poly in B.outline:
                q = poly + poly[:1]
                if min(_d_pt_seg(p[0], p[1], *p1, *p2) for p1, p2 in zip(q, q[1:])) < EDGE + d / 2:
                    return False
            return True

        cands = []
        for pl in polylines:
            length = sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(pl, pl[1:]))
            for w in widths:
                if not stub_ok(pl, w):
                    continue
                for (d, drill) in ((0.6, 0.3), (0.56, 0.3)):
                    if via_ok(pl[-1], d, drill):
                        cands.append((length + (0.3 if w < 0.25 else 0) + (0.2 if d < 0.6 else 0), pl, w, (d, drill), layer))
                        break
                break_w = any(c[1] is pl for c in cands)
                if break_w:
                    break
        cands.sort(key=lambda c: c[0])
        out, seen = [], []
        for c in cands:
            end = c[1][-1]
            if all(math.hypot(end[0] - e[0], end[1] - e[1]) > 0.3 for e in seen):
                out.append(c)
                seen.append(end)
            if len(out) >= limit:
                break
        return out

    def enclosed(self, net, ids, layers=('F.Cu', 'In2.Cu', 'B.Cu'), extra_block=None, half=3.0, **kw):
        """True if a lone pad cannot be left: a flood fill from it in a small window never reaches the border."""
        B = self.B
        it = B.items[ids[0]]
        cls = B.cls(net)
        w = CLASS[cls][0]
        vd, vdr = CLASS[cls][2:]
        if w > NECK + 1e-9 and self.narrow_only(ids, w):
            w, vd, vdr = NECK, min(vd, 0.6), min(vdr, 0.3)
        x, y = it['center']
        R = Raster(x - half, y - half, x + half, y + half, self.r)
        layers = list(layers)
        prep = self._prepare(R, net, w, vd, vdr, layers, extra_block, ids, ids, False)
        if prep is None:
            return True
        free, via_ok, mult, tmask, srcs, snap_src, snap_dst = prep
        L, H, W = free.shape
        seen = np.zeros_like(free)
        stack = list(srcs)
        for c in stack:
            seen[c] = True
        while stack:
            l, i, j = stack.pop()
            if i <= 1 or i >= H - 2 or j <= 1 or j >= W - 2:
                return False
            for di, dj in DIRS:
                a, b = i + di, j + dj
                if free[l, a, b] and not seen[l, a, b]:
                    seen[l, a, b] = True
                    stack.append((l, a, b))
            if via_ok[i, j]:
                for l2 in range(L):
                    if l2 != l and free[l2, i, j] and not seen[l2, i, j]:
                        seen[l2, i, j] = True
                        stack.append((l2, i, j))
        return True

    def _drop_items(self, n_before):
        B = self.B
        while len(B.items) > n_before:
            it = B.items.pop()
            if it in B.new_tracks:
                B.new_tracks.remove(it)
            if it in B.new_vias:
                B.new_vias.remove(it)

    def connect_fanout(self, net, src_ids, dst_ids, plain=True, **kw):
        """connect(), and if that fails and one side is a lone pin, try exact fanouts of that pin."""
        if plain:
            res = self.connect(net, src_ids, dst_ids, **kw)
            if res is not None:
                return res
        B = self.B
        for side in ('src', 'dst'):
            ids = src_ids if side == 'src' else dst_ids
            pads = [B.items[i] for i in ids if B.items[i]['kind'] == 'pad']
            if len(ids) != 1 or not pads or not pads[0].get('smd'):
                continue
            for cost, pl, w, (d, drill), layer in self.fanout(net, pads[0], kw.get('extra_block')):
                n0 = len(B.items)
                new = []
                for a, b in zip(pl, pl[1:]):
                    new.append(B.add_track(net, round(a[0], 4), round(a[1], 4), round(b[0], 4), round(b[1], 4), w, layer)['id'])
                new.append(B.add_via(net, round(pl[-1][0], 4), round(pl[-1][1], 4), d, drill)['id'])
                ids2 = list(ids) + new
                res = self.connect(net, ids2, dst_ids, **kw) if side == 'src' else self.connect(net, src_ids, ids2, **kw)
                if res is not None:
                    self.log(f'  fanout {pads[0]["ref"]}.{pads[0]["pad"]}: stub {cost:.2f} mm, width {w}, via {d}/{drill}')
                    return res
                self._drop_items(n0)
        return None

    # ------------------------------------------------------------------ whole nets
    def island_points(self, ids):
        pts = []
        for iid in ids:
            it = self.B.items[iid]
            if it['kind'] == 'pad':
                pts.append(tuple(it['center']))
            elif it['kind'] == 'via':
                pts.append(tuple(it['via'][:2]))
            elif it['kind'] == 'track':
                x1, y1, x2, y2, _ = it['seg']
                n = max(1, int(math.hypot(x2 - x1, y2 - y1) / 2.0))
                pts += [(x1 + (x2 - x1) * k / n, y1 + (y2 - y1) * k / n) for k in range(n + 1)]
        return pts

    def find_island(self, isl, refpad):
        ref, pad = refpad.split('.')
        for k, x in enumerate(isl):
            for iid in x:
                it = self.B.items[iid]
                if it['kind'] == 'pad' and it['ref'] == ref and it['pad'] == pad:
                    return k
        return None

    def waypoint(self, net, x, y, extra_block, layers, half=3.0):
        """A via of net at the free spot nearest to (x, y), as an island of its own: route_net then joins the pads
        through it, in two shorter searches. Returns its position, or None."""
        B = self.B
        cls = B.cls(net)
        w = CLASS[cls][0]
        vd, vdr = CLASS[cls][2:]
        R = Raster(x - half, y - half, x + half, y + half, self.r)
        free, via_ok, mult, near = self.masks(R, net, w, vd, vdr, list(layers), extra_block)
        cells = np.argwhere(via_ok & free.all(0))
        if not len(cells):
            return None
        ci, cj = R.cell(x, y)
        i, j = min(cells.tolist(), key=lambda c: (c[0] - ci) ** 2 + (c[1] - cj) ** 2)
        vx, vy = R.xy(i, j)
        vx, vy = round(vx, 4), round(vy, 4)
        it = B.add_via(net, vx, vy, vd, vdr)
        B.islands.setdefault(net, []).append([it['id']])
        return vx, vy

    def route_net(self, net, margins=(6.0, 15.0, 40.0), first=(), skip=(), **kw):
        """Connect all islands of net: the pairs in first (pad names like 'U101.3'), then nearest pair first.
        Islands holding a pad of skip stay out. Returns the number of connections that failed."""
        isl = [list(x) for x in self.B.islands.get(net, [])]
        skipped = []
        for refpad in skip:
            k = self.find_island(isl, refpad)
            if k is not None:
                skipped.append(isl.pop(k))
        fails = 0
        todo = list(first)
        while len(isl) > 1:
            best = None
            while todo and best is None:
                pa, pb = todo.pop(0)
                a, b = self.find_island(isl, pa), self.find_island(isl, pb)
                if a is not None and b is not None and a != b:
                    best = (0.0, a, b)
            if best is None:
                P = [self.island_points(x) for x in isl]
                for a in range(len(isl)):
                    for b in range(a + 1, len(isl)):
                        d = min(math.hypot(p[0] - q[0], p[1] - q[1]) for p in P[a] for q in P[b])
                        if best is None or d < best[0]:
                            best = (d, a, b)
            d, a, b = best
            # route from the bigger island to the smaller one
            if len(isl[a]) < len(isl[b]):
                a, b = b, a
            before = len(self.B.items)
            res = None
            lone = [ids for ids in (isl[a], isl[b]) if len(ids) == 1 and self.B.items[ids[0]]['kind'] == 'pad'
                    and self.B.items[ids[0]].get('smd')]
            boxed = any(self.enclosed(net, ids, **kw) for ids in lone)
            for mg in ([] if boxed else margins):
                res = self.connect(net, isl[a], isl[b], margin_mm=mg, **kw)
                if res is not None:
                    break
            if res is None:
                res = self.connect_fanout(net, isl[a], isl[b], margin_mm=margins[min(1, len(margins) - 1)], plain=False,
                                          **kw)
            if res is None:
                fails += 1
                # give up on this pair: merge them anyway so that the rest proceeds
                self.log(f'  -> {net}: islands {a} and {b} left unconnected ({d:.1f} mm apart)')
            new_ids = list(range(before, len(self.B.items)))
            merged = isl[a] + isl[b] + new_ids
            isl = [x for k, x in enumerate(isl) if k not in (a, b)] + [merged]
        self.B.islands[net] = isl + skipped
        return fails


def snap_point(s, p):
    if s[0] == 'pt':
        return s[1], s[2]
    _, x1, y1, x2, y2 = s
    dx, dy = x2 - x1, y2 - y1
    L2 = dx * dx + dy * dy
    if L2 == 0:
        return x1, y1
    t = max(0.0, min(1.0, ((p[0] - x1) * dx + (p[1] - y1) * dy) / L2))
    return x1 + dx * t, y1 + dy * t


def save_routes(board, out):
    json.dump({'tracks': [{'net': t['net'], 'seg': t['seg'], 'layer': t['layers'][0]} for t in board.new_tracks],
               'vias': [{'net': v['net'], 'via': v['via']} for v in board.new_vias]}, open(out, 'w'), indent=0)


# ---------------------------------------------------------------- driver
def blocks(B):
    """Where no new copper goes, as (BLOCK, VIA_BLOCK): polygons with the layers they close to tracks, and polygons
    without vias. route() and stitch.py use them."""
    # the Pico sits flat on the board: no F.Cu tracks and no vias under its body (between the two rows of pins)
    PICO_BODY = [(62.6, 81.9), (113.6, 81.9), (113.6, 97.1), (62.6, 97.1)]
    BLOCK = [(PICO_BODY, ['F.Cu'])]
    VIA_BLOCK = [(PICO_BODY, None)]
    # U101 keeps its ground copper (layoutcheck.py: the F.Cu window around the tab and the B.Cu rule area): no new
    # F.Cu track of another net in the window, no new via in either
    tab = max((it for it in B.items if it['kind'] == 'pad' and it['ref'] == 'U101' and it['pad'] == '2'),
              key=lambda p: p['size'][0] * p['size'][1])
    tx, ty = tab['center']
    U101_WINDOW = [(tx - 7.5, ty - 3.55), (tx + 6.9, ty - 3.55), (tx + 6.9, ty + 7.45), (tx - 7.5, ty + 7.45)]
    U101_BACK = [ru for ru in B.rules if ru['name'] == 'U101 thermal copper'][0]['polys'][0]
    BLOCK += [(U101_WINDOW, ['F.Cu'])]
    VIA_BLOCK += [(U101_WINDOW, None), (U101_BACK, None)]
    return BLOCK, VIA_BLOCK


def route(geom, spec, out, r=0.05):
    B = Board(geom)
    rt = Router(B, r=r)

    def box_of(refs, grow=1.5):
        xs, ys = [], []
        for r in refs:
            if r not in B.fps:
                continue
            for poly in B.fps[r]['crt']:
                xs += [p[0] for p in poly]; ys += [p[1] for p in poly]
        x0, y0, x1, y1 = min(xs) - grow, min(ys) - grow, max(xs) + grow, max(ys) + grow
        return [(x0, y0), (x1, y0), (x1, y1), (x0, y1)]

    BLOCK, VIA_BLOCK = blocks(B)
    # regions that unrelated routes avoid on the outer layers (factor), with the nets that belong there
    REGIONS = {
        'receiver': (['U401', 'U402', 'U403', 'C406', 'C407', 'C408', 'C409', 'R405', 'R406', 'R407', 'R408', 'R409', 'R410'],
                     {'+5VA', '+3.3VA'}),
        'synth': (['U301', 'X301', 'X302', 'R301', 'R303', 'R304', 'C301', 'C302', 'C303', 'C304'], {'+3.3VA'}),
        # v0.3: the four stages under the heat sink, their drivers and the clock gate
        'pa': ([f'{k}8{i}1' for k in ('Q', 'U') for i in range(1, 5)] + ['U802', 'U804', 'U805'],
               {'+5VP', '/PA/DRV_DIS', '/CLK_TX', '/VENV'} | {f'/PA/{n}{b}' for n in ('CK', 'IN', 'G', 'OH', 'OL', 'SK')
                                                               for b in ('80', '40', '20', '10')}
               | {f'/PA{b}_D' for b in ('80', '40', '20', '10')}),
        'envelope': (['Q701', 'Q702', 'C703', 'C708', 'C709', 'C710', 'C713', 'U701', 'L701'],
                     {'+VIN', '/Envelope/SW_ENV', '/Envelope/GATE_H', '/Envelope/GATE_L', '/Envelope/HO_ENV',
                      '/Envelope/LO_ENV', '/Envelope/HB_ENV', '/Envelope/VDD_ENV'}),
        'frontbuck': (['U107', 'L102', 'C124', 'C125', 'C126', 'C128', 'C129'], {'+5VF', '+VIN'}),
    }
    for name, (refs, nets) in REGIONS.items():
        rt.penalty_regions.append((box_of(refs), ['F.Cu', 'B.Cu'], 6.0, nets))

    S = json.load(open(spec))
    t0 = time.time()
    fails = {}
    for job in S['jobs']:
        net = job['net']
        kw = {k: v for k, v in job.items() if k != 'net'}
        kw.setdefault('layers', ['F.Cu', 'In2.Cu', 'B.Cu'])
        if 'extra_block' not in kw:
            kw['extra_block'] = BLOCK + [(p, 'vias') for p, _ in VIA_BLOCK]
        for px, py in kw.pop('via_points', []):
            print(f'   waypoint of {net} near ({px}, {py}): {rt.waypoint(net, px, py, kw["extra_block"], kw["layers"])}')
        print(f'== {net} ({len(B.islands.get(net, []))} islands)')
        f = rt.route_net(net, **kw)
        if f:
            fails[net] = f
    save_routes(B, out)
    tot = sum(s[1] for s in rt.stats)
    print(f'done in {time.time() - t0:.0f} s: {len(B.new_tracks)} tracks, {len(B.new_vias)} vias, {tot:.0f} mm; fails {fails}')


def refnets(layoutcheck_txt, geom, out):
    """The nets layoutcheck.py checks for a ground reference, with their full names from the geometry."""
    import re
    txt = open(layoutcheck_txt, encoding='utf-8').read()
    shorts = re.findall(r'^\s+(\S+): \w+, [\d.]+ mm .*missing reference', txt, re.M)
    nets = set(json.load(open(geom))['netclass'])
    full = set()
    for s in shorts:
        m = [n for n in nets if n == s or n.endswith('/' + s)]
        if len(m) != 1:
            print('ambiguous or unknown:', s, m)
        full.update(m)
    json.dump(sorted(full), open(out, 'w'), indent=0)
    print(len(full), 'nets')


if __name__ == '__main__':
    import sys
    a = sys.argv[1:]
    if a[:1] == ['route'] and len(a) >= 4:
        if '--refnets' in a:
            REF_NETS.update(json.load(open(a[a.index('--refnets') + 1])))
        route(a[1], a[2], a[3], float(a[a.index('--raster') + 1]) if '--raster' in a else 0.05)
    elif a[:1] == ['refnets'] and len(a) == 4:
        refnets(a[1], a[2], a[3])
    else:
        sys.exit(__doc__)
