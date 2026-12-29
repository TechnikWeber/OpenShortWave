#!/usr/bin/env python3
"""Ground stitching: vias on GND, placed with the clearances of route.py and written as a routes file (vias only)
that routeio.py apply adds, locked like the rest of the routing.

    # KiCad's Python (in the container or on Windows), in hardware/tools/schgen, KiCad closed; for the 5 W board osw-5w
    python3 routeio.py export ../../osw-25w/osw.kicad_pcb geom.json
    python3 routeio.py fills ../../osw-25w/osw.kicad_pcb fills.json
    # on the host, with numpy and Pillow; refnets.json as for route.py (route.py refnets)
    python3 stitch.py --board 25w geom.json refnets.json fills.json stitch.json [--D 10] [--edge 6] [--track 4]
        [--ret 1.5] [--passes 0123] [--png PNG]
    # KiCad's Python again: add the vias, refill
    python3 routeio.py apply ../../osw-25w/osw.kicad_pcb stitch.json ../../osw-25w/osw.kicad_pcb

Four passes, each counting the vias of the ones before (--passes picks some of them, say 0 alone during routing):
0. Signal vias: every via of a reference net of layoutcheck.py (a signal that changes layers; not the detector
   lines) gets a ground via within RET mm, so that its return current changes between In1 and In2 beside it, in the
   ground fill of In2. A via with a larger clearance gets it within its radius, the clearance, the radius of the
   ground via and 0.7 mm, if that is more (2 mm for the 0.8 mm vias of RF_PWR). These vias may stand inside a
   courtyard (tented, under the body of a part, never in a pad). A via without a legal spot within that distance
   plus 0.5 mm is listed. Where a ground via already stands as close as the nearest legal spot, none is added.
1. The board edge: a via about every EDGE mm, 1 to 2.5 mm inside the edge, where no ground via is near yet.
2. Clock and RF tracks (the reference nets of layoutcheck.py named as clock or RF lines, KEYS): a ground via within
   TRACK mm of every point of the track, in the ground fill of its layer.
3. The ground fill of F.Cu, In2.Cu and B.Cu: every point of the fill within D mm of a ground via or a ground
   through-hole pad, measured inside the fill. fills.json is filled without removing islands, so the pieces that
   KiCad removes count, and a via brings them back. Strips narrower than about 0.7 mm do not count.
Every via is 0.6/0.3 mm (the Default class), outside every courtyard (but those of pass 0), not under the Pico and not in the copper of
U101 (route.blocks), only where route.py would put a GND via, 2 mm from the other new vias and 1.5 mm from the ground
vias and through-hole pads already there. Each via in the output names its pass ("why"). --png draws the fill
(F.Cu red, B.Cu blue), what stays beyond D (yellow), the ground vias and pads before (grey) and the new vias (edge
green, track cyan, fill white, return magenta).

The stitching of 15 December 2026 used D 10, EDGE 6 and TRACK 4 (174 vias). Run it again after a change of the
routing, then the DRC.
"""
import json
import math
import sys

import numpy as np
from PIL import Image, ImageDraw

import route as R

LAYERS = ['F.Cu', 'In2.Cu', 'B.Cu']
VD, VDR = 0.6, 0.3                   # via of the Default class [mm]
SPACING, OLD_SPACING = 2.0, 1.5      # from the other new vias, from the ground vias and pads already there [mm]
RASTER = 0.1                         # [mm] per cell
# clock and RF nets among the reference nets (not the detector lines)
KEYS = ('CLK', 'LO_RX', 'QSD_', 'TCXO', 'XA', 'Band-pass/', 'BPF_OUT', 'Low-pass/', 'LPF_', 'PA networks/',
        'PA_OUT', 'RF out/', 'RX_RF')


def grow(m, diagonal=False):
    """m grown by one cell, to the four neighbours and with diagonal to the corners as well."""
    n = m.copy()
    n[1:, :] |= m[:-1, :]; n[:-1, :] |= m[1:, :]; n[:, 1:] |= m[:, :-1]; n[:, :-1] |= m[:, 1:]
    if diagonal:
        n[1:, 1:] |= m[:-1, :-1]; n[1:, :-1] |= m[:-1, 1:]; n[:-1, 1:] |= m[1:, :-1]; n[:-1, :-1] |= m[1:, 1:]
    return n


def erode(m, k):
    """m shrunk by k cells (four neighbours)."""
    e = m.copy()
    for _ in range(k):
        n = e.copy()
        n[1:, :] &= e[:-1, :]; n[:-1, :] &= e[1:, :]; n[:, 1:] &= e[:, :-1]; n[:, :-1] &= e[:, 1:]
        e = n
    return e


def geo(seed, mask, steps):
    """The cells of mask within steps cells of seed, measured inside mask (a diagonal step every second cell, close
    to a round distance)."""
    reach = seed & mask
    for s in range(steps):
        reach = grow(reach, s % 2 == 1) & mask
    return reach


def fill_masks(fills, Ra):
    """The ground fill of each layer on the raster: outlines filled, then their holes cleared, in file order."""
    masks = {}
    for layer in LAYERS:
        im, dr = Ra.image()
        for piece in fills[layer]:
            for chain, val in [(piece['outline'], 255)] + [(h, 0) for h in piece['holes']]:
                q = [Ra.p(x, y) for x, y in chain]
                if len(q) >= 3:
                    dr.polygon(q, fill=val)
        masks[layer] = np.asarray(im) > 0
    return masks


def main(argv):
    geom, refnets, fillsf, out = argv[:4]
    opt = {argv[k]: argv[k + 1] for k in range(4, len(argv) - 1) if argv[k].startswith('--')}
    D = float(opt.get('--D', 10.0))
    EDGE_STEP = float(opt.get('--edge', 6.0))
    TRACK = float(opt.get('--track', 4.0))
    RET = float(opt.get('--ret', 1.5))
    PASSES = opt.get('--passes', '0123')
    r = RASTER

    R.REF_NETS.update(json.load(open(refnets)))
    B = R.Board(geom)
    rt = R.Router(B, r=r)
    outline = B.outline[0]
    xs, ys = [p[0] for p in outline], [p[1] for p in outline]
    Ra = R.Raster(min(xs) - 1, min(ys) - 1, max(xs) + 1, max(ys) + 1, r)
    _, via_block = R.blocks(B)
    free, via_ok, mult, near = rt.masks(Ra, 'GND', 0.2, VD, VDR, LAYERS, [(p, 'vias') for p, _ in via_block])
    H, W = via_ok.shape
    print('raster', W, 'x', H, 'cells, a GND via possible in', int(via_ok.sum()))

    cim, cdr = Ra.image()                # courtyards, grown by the via radius: the via stays outside
    for f in B.fps.values():
        for poly in f.get('crt', []):
            Ra.draw_poly(cdr, poly, VD / 2)
    crt = np.asarray(cim) > 0
    fill = fill_masks(json.load(open(fillsf)), Ra)
    fillE = {layer: erode(fill[layer], 3) for layer in LAYERS}   # strips narrower than about 0.7 mm do not count

    def disk(i, j, rad_mm):
        rc = int(math.ceil(rad_mm / r))
        i0, i1, j0, j1 = max(0, i - rc), min(H, i + rc + 1), max(0, j - rc), min(W, j + rc + 1)
        ii, jj = np.mgrid[i0:i1, j0:j1]
        return (slice(i0, i1), slice(j0, j1)), (ii - i) ** 2 + (jj - j) ** 2 <= (rad_mm / r) ** 2

    ok = via_ok & ~crt
    ok_ret = via_ok.copy()               # pass 0 may use the courtyards
    anchors = [(it['via'][0], it['via'][1]) for it in B.items if it['kind'] == 'via' and it['net'] == 'GND']
    anchors += [tuple(it['center'][:2]) for it in B.items
                if it['kind'] == 'pad' and it['net'] == 'GND' and not it.get('smd')]
    print('ground vias and through-hole pads', len(anchors))
    for x, y in anchors:
        sl, dm = disk(*Ra.cell(x, y), OLD_SPACING)
        ok[sl] &= ~dm
        ok_ret[sl] &= ~dm
    STEPS = int(round(D / r))
    seed = np.zeros((H, W), dtype=bool)
    for x, y in anchors:
        sl, dm = disk(*Ra.cell(x, y), 0.8)
        seed[sl] |= dm
    reach = {layer: geo(seed, fillE[layer], STEPS) for layer in LAYERS}
    NEAR = max(TRACK, 2.5)               # a ground via this close counts for the edge and the tracks
    near_anchor = np.zeros((H, W), dtype=bool)
    for x, y in anchors:
        sl, dm = disk(*Ra.cell(x, y), NEAR)
        near_anchor[sl] |= dm

    new = []

    def place(i, j, why):
        x, y = Ra.xy(i, j)
        new.append((round(x, 3), round(y, 3), why))
        sl, dm = disk(i, j, SPACING)
        ok[sl] &= ~dm
        ok_ret[sl] &= ~dm
        sl, dm = disk(i, j, NEAR)
        near_anchor[sl] |= dm
        rc = STEPS + 10
        i0, i1, j0, j1 = max(0, i - rc), min(H, i + rc + 1), max(0, j - rc), min(W, j + rc + 1)
        s = np.zeros((i1 - i0, j1 - j0), dtype=bool)
        sl, dm = disk(i, j, 0.8)
        s[sl[0].start - i0:sl[0].stop - i0, sl[1].start - j0:sl[1].stop - j0] |= dm
        for layer in LAYERS:
            reach[layer][i0:i1, j0:j1] |= geo(s, fillE[layer][i0:i1, j0:j1], STEPS)

    # (0) signal vias: a ground via beside each, for the return current between the planes
    rnets = {n for n in R.REF_NETS if 'DET' not in n} if '0' in PASSES else set()
    ret, ret_far = 0, []
    for it in B.items:
        if it['kind'] != 'via' or it['net'] not in rnets:
            continue
        x, y = it['via'][:2]
        rv = max(RET, it['via'][2] / 2 + R.clearance('GND', B.cls('GND'), it['net'], B.cls(it['net'])) + VD / 2 + 0.7)
        nearest = min((math.hypot(x - ax, y - ay) for ax, ay in anchors + [(a, b) for a, b, _ in new]), default=1e9)
        if nearest <= rv:
            continue
        i, j = Ra.cell(x, y)
        sl, dm = disk(i, j, rv + 0.5)
        cand = ok_ret[sl] & fill['In2.Cu'][sl] & dm
        if not cand.any():
            ret_far.append((round(x, 2), round(y, 2), it['net'].split('/')[-1]))
            continue
        ii, jj = np.nonzero(cand)
        ii += sl[0].start; jj += sl[1].start
        best = np.argmin((ii - i) ** 2 + (jj - j) ** 2)
        if math.hypot(ii[best] - i, jj[best] - j) * r > nearest - r:
            continue                 # a ground via stands as close already (an earlier run put it beyond RET)
        place(ii[best], jj[best], 'return ' + it['net'].split('/')[-1])
        ret += 1
    print(f'(0) signal vias: {ret} return vias; no spot near {len(ret_far)}', ret_far)

    # (1) the board edge, walked in steps of 0.25 mm
    area = sum(p[0] * q[1] - q[0] * p[1] for p, q in zip(outline, outline[1:] + outline[:1])) / 2
    sgn = 1 if area > 0 else -1          # inward normal of an edge (ux, uy): sgn * (-uy, ux)
    anyfill = fill['F.Cu'] | fill['B.Cu']
    s_total, s_last, gaps, logged = 0.0, -1e9, [], False
    pts = outline + outline[:1] if '1' in PASSES else []
    for p, q in zip(pts, pts[1:]):
        L = math.hypot(q[0] - p[0], q[1] - p[1])
        if L < 1e-6:
            continue
        ux, uy = (q[0] - p[0]) / L, (q[1] - p[1]) / L
        nx, ny = -uy * sgn, ux * sgn
        t = 0.0
        while t < L:
            s = s_total + t
            bx, by = p[0] + ux * t, p[1] + uy * t
            ci, cj = Ra.cell(bx + nx * 1.5, by + ny * 1.5)
            if 0 <= ci < H and 0 <= cj < W and near_anchor[ci, cj]:
                s_last, logged = s, False       # a ground via near the edge here counts
            if s - s_last >= EDGE_STEP:
                for d in (1.0, 1.25, 1.5, 1.75, 2.0, 2.5):
                    i, j = Ra.cell(bx + nx * d, by + ny * d)
                    if 0 <= i < H and 0 <= j < W and ok[i, j] and anyfill[i, j]:
                        place(i, j, 'edge')
                        s_last, logged = s, False
                        break
                if s - s_last > 10.0 and not logged:
                    gaps.append((round(bx, 1), round(by, 1)))
                    logged = True
            t += 0.25
        s_total += L
    print(f'(1) edge: {len(new) - ret} vias on {s_total:.0f} mm; places without a via for more than 10 mm: {len(gaps)}',
          gaps)

    # (2) clock and RF tracks
    cnets = {n for n in R.REF_NETS if any(k in n for k in KEYS) and 'DET' not in n} if '2' in PASSES else set()
    cnt = 0
    for it in B.items:
        if it['kind'] != 'track' or it['net'] not in cnets:
            continue
        x1, y1, x2, y2 = it['seg'][:4]
        layer = it['layers'][0]
        n = max(1, int(math.hypot(x2 - x1, y2 - y1) / 0.5))
        for k in range(n + 1):
            i, j = Ra.cell(x1 + (x2 - x1) * k / n, y1 + (y2 - y1) * k / n)
            if near_anchor[i, j]:
                continue
            sl, dm = disk(i, j, 2.0)
            cand = ok[sl] & fill[layer][sl] & dm
            if not cand.any():
                continue
            ii, jj = np.nonzero(cand)
            ii += sl[0].start; jj += sl[1].start
            best = np.argmin((ii - i) ** 2 + (jj - j) ** 2)
            place(ii[best], jj[best], 'track ' + it['net'].split('/')[-1])
            cnt += 1
    print(f'(2) clock and RF tracks: {cnt} vias along {len(cnets)} nets')

    # (3) cover the fill: take the first cell beyond D, put a via near the middle of the far part of its piece
    ignored = {layer: np.zeros((H, W), dtype=bool) for layer in LAYERS}
    cov = 0
    for layer in ('F.Cu', 'B.Cu', 'In2.Cu') if '3' in PASSES else ():
        while True:
            far = fillE[layer] & ~reach[layer] & ~ignored[layer]
            idx = np.flatnonzero(far)
            if not len(idx):
                break
            i, j = divmod(int(idx[0]), W)
            rc = int(D / r) + 6
            i0, i1, j0, j1 = max(0, i - rc), min(H, i + rc + 1), max(0, j - rc), min(W, j + rc + 1)
            s = np.zeros((i1 - i0, j1 - j0), dtype=bool)
            s[i - i0, j - j0] = True
            comp = geo(s, fillE[layer][i0:i1, j0:j1], int(0.7 * D / r))   # its piece within 0.7 D, inside the fill
            compd = comp
            for _ in range(4):
                compd = grow(compd)
            cand = ok[i0:i1, j0:j1] & fill[layer][i0:i1, j0:j1] & compd
            farc = far[i0:i1, j0:j1] & comp
            if not cand.any():
                ignored[layer][i0:i1, j0:j1] |= farc
                ignored[layer][i, j] = True
                continue
            fi, fj = np.nonzero(farc)
            ii, jj = np.nonzero(cand)
            best = np.argmin((ii - fi.mean()) ** 2 + (jj - fj.mean()) ** 2)
            place(int(ii[best]) + i0, int(jj[best]) + j0, 'fill ' + layer)
            cov += 1
            if not reach[layer][i, j]:
                ignored[layer][i, j] = True
        left = fillE[layer] & ~reach[layer]
        print(f'(3) fill vias so far {cov}; {layer} fill still beyond {D:g} mm: {left.sum() * r * r:.1f} mm²')

    json.dump({'tracks': [], 'vias': [{'net': 'GND', 'via': [x, y, VD, VDR], 'why': why} for x, y, why in new]},
              open(out, 'w'), indent=0)
    print('new vias', len(new), '->', out)
    if '--png' in opt:
        img = np.zeros((H, W, 3), dtype=np.uint8)
        img[fill['B.Cu']] = (40, 60, 110)
        img[fill['F.Cu']] = (110, 50, 50)
        img[fill['F.Cu'] & fill['B.Cu']] = (90, 70, 90)
        for layer in LAYERS:
            img[fillE[layer] & ~reach[layer]] = (255, 220, 0)
        im = Image.fromarray(img).resize((W // 2, H // 2), Image.NEAREST)
        d = ImageDraw.Draw(im)
        for x, y in anchors:
            i, j = Ra.cell(x, y)
            d.ellipse([j / 2 - 1, i / 2 - 1, j / 2 + 1, i / 2 + 1], fill=(180, 180, 180))
        col = {'edge': (0, 255, 0), 'track': (0, 255, 255), 'fill': (255, 255, 255), 'return': (255, 0, 255)}
        for x, y, why in new:
            i, j = Ra.cell(x, y)
            d.ellipse([j / 2 - 3, i / 2 - 3, j / 2 + 3, i / 2 + 3], outline=col[why.split()[0]], width=2)
        im.save(opt['--png'])
        print('picture', opt['--png'])


if __name__ == '__main__':
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    main(sys.argv[1:])
