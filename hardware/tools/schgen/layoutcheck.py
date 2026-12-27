"""Check what KiCad's DRC cannot check on the board of OSW v0.3 (hardware/osw-25w/LAYOUT.md):

1. The length of the critical ways against a target. A way is one net, or nets in a row through series resistors.
   As long as a net has no tracks, its length is the shortest tree of straight lines from pad to pad; a track that
   branches between the pads can be up to 13 % shorter than that tree. Once a net has tracks, it is the length of
   its tracks. The targets give the routed tracks room for detours of about half the straight distance of the
   floor plan; they follow the placement of v0.3 (22 December 2026). Once a section is routed: the copper of each
   drain node (F.Cu and B.Cu, at most 50 mm², about 11 pF of the 20 pF of strays the model of sim/pa allows) and
   the ground vias at the source bumps of its die (at least three within 2.5 mm); the gate loops on F.Cu without
   vias; the hot loop of the envelope buck; the Kelvin sense of R703.
2. The distance from the front buck to the receiver mixer: its harmonics must not reach the receiver input.
3. The height of every part under the display: at most board.DISPLAY_MAX_H. The height is that of the part's 3D
   model; its own socket J1005 and its standoffs are left out.
4. The height of every part under the heat sink: 0.1 mm below its base (board.SINK_GAP), but the transistors that
   press on the gap pads and the spacers it stands on.
5. The height of every other part on the front under the flat front plate, the options that are not fitted
   included: board.PLATE_AIR below its underside, which lies board.PLATE_T below the display glass. The heat sink
   and the encoder go through the plate (board.THROUGH_PLATE). The heights come from kicad-cli's GLB export, which
   places the bodies of a STEP assembly as KiCad does (the points of the Pico's model alone reach 58 mm).

    python3 layoutcheck.py              # the table; exit code 1 if the heights or the distance fail
    python3 layoutcheck.py --require-way "PA drain node, 20 m"   # check a finished section during routing
    python3 layoutcheck.py --require-way "Envelope hot loop"
    python3 layoutcheck.py --require-way "R703 Kelvin sense"
    python3 layoutcheck.py --require-way "PA gate drive"
    python3 layoutcheck.py --require-way "Si5351 clocks"
    python3 layoutcheck.py --require-way "PA matching networks"
    python3 layoutcheck.py --require-way "Low-pass bank"
    python3 layoutcheck.py --require-way "RF coupler and tap"
    python3 layoutcheck.py --require-way "Receiver band-pass"
    python3 layoutcheck.py --require-way "Receiver LO and IQ"
    python3 layoutcheck.py --require-way "U101 thermal copper"
    python3 layoutcheck.py --strict     # every listed way must be connected and meet its budget

Runs with the Python of KiCad (pcbnew), like board.py.
"""
import argparse
import math
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import pcbnew

import board as bd
import kisch as k

# name, nets in a row (their short names), target [mm]; the straight way in the floor plan in the comment
WAYS = [
    # the drain node of each stage: die, RF choke, shunt and series capacitors, test point; its copper adds to the
    # shunt capacitance (0.6 mm over In1 ≈ 0.15 pF/mm), so short; straight ways 33, 31, 26 and 27 mm
    ("PA drain node, 80 m", ["PA80_D"], 50),
    ("PA drain node, 40 m", ["PA40_D"], 50),
    ("PA drain node, 20 m", ["PA20_D"], 40),
    ("PA drain node, 10 m", ["PA10_D"], 40),
    ("Display SPI, SCK", ["LCD_SCK", "DISP_SCK"], 90),         # Pico GP2 - R209 - J1005, 63 mm (v0.2: 33 mm)
    ("Display SPI, MOSI", ["LCD_MOSI", "DISP_MOSI"], 90),
    ("Display D/C", ["LCD_DC", "DISP_DC"], 90),
    ("I²S BCK", ["I2S_BCK"], 55),                              # Pico GP10-13 - codec, 39 mm
    ("I²S LRCK", ["I2S_LRCK"], 55),
    ("I²S DIN", ["I2S_DIN"], 55),
    ("I²S DOUT", ["I2S_DOUT"], 55),
    ("Codec clock SCKI", ["CODEC_SCKI"], 60),                   # Pico GP21 - codec
    ("Si5351 bus, SDA", ["SI_SDA"], 80),                       # Pico GP18/19 - Si5351, 54 mm, with the pull-up
    ("Si5351 bus, SCL", ["SI_SCL"], 80),
    ("CLK_RX", ["CLK0_RAW", "CLK_RX"], 30),                    # Si5351 CLK0 - R301 - divider U401, 19 mm
    ("CLK_TX", ["CLK2_RAW", "CLK_TX"], 135),                   # Si5351 CLK2 - R303 - U802, 102 mm, around the
                                                               # envelope converter
    ("CLK_MON", ["CLK2_RAW", "CLK_MON"], 95),                  # Si5351 CLK2 - R304 - Pico GP20, 62 mm
    ("PA clock, 80 m", ["CK80", "IN80"], 75),                  # U802 - R815 - LMG1020 U811, 57 mm
    ("PA clock, 40 m", ["CK40", "IN40"], 35),                  # 23 mm
    ("PA clock, 20 m", ["CK20", "IN20"], 120),                 # 93 mm, under the heat sink behind the spacers
    ("PA clock, 10 m", ["CK10", "IN10"], 110),                 # 86 mm
    ("Envelope PWM, high side", ["ENV_PWM_H"], 90),            # Pico GP14/15 - U701, 65 mm
    ("Envelope PWM, low side", ["ENV_PWM_L"], 90),
    ("Front buck clock", ["CLK_5VF", "SYNC_5VF"], 55),          # Pico GP4 - R220 - U107, 39 mm (v0.2: 20 mm)
]
APART = [("Front buck U107 to the receiver mixer U402", "U107", "U402", 80)]     # at least [mm], centre to centre
EXEMPT = {"J1005", "H3", "H5", "H7", "H8"}       # the display's socket and standoffs
CLOCK_OUTPUTS = {"CLK_RX", "CLK_TX", "CLK_MON"}


def net_of(b, short):
    names = [n for n in b.GetNetsByName().keys() if str(n) == short or str(n).endswith("/" + short)]
    if len(names) != 1:
        sys.exit(f"net {short}: {len(names)} matches {names}")
    return str(names[0])


def tree(points):
    """Length of the minimum spanning tree through the points (Prim)."""
    if len(points) < 2:
        return 0.0
    inside, rest, total = [points[0]], list(points[1:]), 0.0
    best = [math.dist(points[0], p) for p in rest]
    while rest:
        i = min(range(len(rest)), key=best.__getitem__)
        total += best[i]
        p = rest.pop(i)
        best.pop(i)
        best = [min(d, math.dist(p, q)) for d, q in zip(best, rest)]
    return total


def length(b, net):
    """Length of a net [mm] and how it was measured: straight, tracks, or partly routed (the tracks so far)."""
    pads = [p for f in b.GetFootprints() for p in f.Pads() if p.GetNetname() == net]
    tracks = [t for t in b.GetTracks() if t.GetNetname() == net and t.GetClass() in ("PCB_TRACK", "PCB_ARC")]
    if not tracks:
        return tree([(pcbnew.ToMM(p.GetPosition().x), pcbnew.ToMM(p.GetPosition().y)) for p in pads]), "straight"
    reached = {i.m_Uuid.AsString() for i in b.GetConnectivity().GetConnectedItems(pads[0])}
    reached.add(pads[0].m_Uuid.AsString())
    copper = [t for t in b.GetTracks() if t.GetNetname() == net]
    joined = all(item.m_Uuid.AsString() in reached for item in pads + copper)
    return sum(pcbnew.ToMM(t.GetLength()) for t in tracks), "tracks" if joined else "partly routed"


def routed_reference(b, nets_and_widths, net_clearance, front_only=(), inner_ok=(), over_cutout=None):
    """Check widths and connectivity and project the tracks onto the adjoining ground plane: F.Cu onto In1, B.Cu
    onto In2; the nets of inner_ok may cross on In2, over the ground fill of B.Cu. over_cutout (net, width): within
    the rule area `PA_OUT cut-out` (no fill in In2) that net's B.Cu tracks take In1 as their plane, and its B.Cu
    tracks of that width (the trunk) must lie inside the cut-out, over no copper of another net in In2 (PA_OUT, P4
    of 23 December 2026)."""
    failed = []
    tracks = list(b.GetTracks())
    pads = [p for f in b.GetFootprints() for p in f.Pads() if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH]
    vias = [t for t in tracks if t.GetClass() == "PCB_VIA"]
    planes = {}
    for layer, plane in ((pcbnew.F_Cu, pcbnew.In1_Cu), (pcbnew.B_Cu, pcbnew.In2_Cu), (pcbnew.In2_Cu, pcbnew.B_Cu)):
        ground = pcbnew.SHAPE_POLY_SET()
        zones = [z for z in b.Zones() if z.GetNetname() == "GND" and z.GetLayerSet().Contains(plane)]
        for z in zones:
            ground.BooleanAdd(z.GetFilledPolysList(plane))
        planes[layer] = ground, max((z.GetLocalClearance() for z in zones), default=0)
    cut, in1, in2 = pcbnew.SHAPE_POLY_SET(), pcbnew.SHAPE_POLY_SET(), {}
    if over_cutout:
        for z in b.Zones():
            if z.GetIsRuleArea() and z.GetZoneName() == "PA_OUT cut-out":
                cut.BooleanAdd(z.Outline())
            elif z.GetNetname() == "GND" and z.GetLayerSet().Contains(pcbnew.In1_Cu):
                in1.BooleanAdd(z.GetFilledPolysList(pcbnew.In1_Cu))
        in1.BooleanIntersection(cut)
        # grown by four tolerances: where the openings of two lands of the net overlap (the two vias at K901), the
        # fill loses the thin wedge between them to its minimum width, about 0.0005 mm² beside each
        tol = b.GetDesignSettings().m_MaxError
        in1.Inflate(4 * tol, pcbnew.CORNER_STRATEGY_ROUND_ALL_CORNERS, tol)
        for z in b.Zones():                             # the copper of In2 by net: fills, tracks, pads
            if not z.GetIsRuleArea() and z.GetLayerSet().Contains(pcbnew.In2_Cu):
                in2.setdefault(z.GetNetname(), pcbnew.SHAPE_POLY_SET()).BooleanAdd(z.GetFilledPolysList(pcbnew.In2_Cu))
        for item in [t for t in tracks if t.IsOnLayer(pcbnew.In2_Cu)] + [
                p for f in b.GetFootprints() for p in f.Pads() if p.IsOnLayer(pcbnew.In2_Cu)]:
            item.TransformShapeToPolygon(in2.setdefault(item.GetNetname(), pcbnew.SHAPE_POLY_SET()), pcbnew.In2_Cu,
                                         0, 1000, pcbnew.ERROR_OUTSIDE)

    tolerance = b.GetDesignSettings().m_MaxError
    for short, width in nets_and_widths:
        net = net_of(b, short)
        copper = [t for t in tracks if t.GetNetname() == net and t.GetClass() != "PCB_VIA"]
        allowed = ((pcbnew.F_Cu,) if short in front_only else
                   (pcbnew.F_Cu, pcbnew.B_Cu) + ((pcbnew.In2_Cu,) if short in inner_ok else ()))
        wide = pcbnew.FromMM(over_cutout[1]) if over_cutout and short == over_cutout[0] else None
        trunk = [t for t in copper if wide and t.GetLayer() == pcbnew.B_Cu and t.GetWidth() == wide]
        route_ok = all(t.GetLayer() in allowed and t.GetWidth() == pcbnew.FromMM(width) for t in copper
                       if t not in trunk)
        if short in front_only and any(v.GetNetname() == net for v in vias):
            route_ok = False
        missing_area = 0
        for layer, (ground, clearance) in planes.items():
            if wide and layer == pcbnew.B_Cu:               # over the cut-out In1 is the plane
                ground = pcbnew.SHAPE_POLY_SET(ground)
                ground.BooleanAdd(in1)
            projection = pcbnew.SHAPE_POLY_SET()
            for t in copper:
                if t.GetLayer() == layer:
                    shape = pcbnew.SHAPE_POLY_SET()
                    t.TransformShapeToPolygon(shape, layer, 0, 1000, pcbnew.ERROR_OUTSIDE)
                    projection.BooleanAdd(shape)
            projection.BooleanSubtract(ground)
            # Only this net's own through lands can interrupt the reference at a launch.
            # Allow for polygon approximation of both the filled zone and the land.
            opening_clearance = max(clearance, pcbnew.FromMM(net_clearance)) + 2 * tolerance + 1000
            for item in pads + vias:
                if item.GetNetname() == net and item.IsOnLayer(layer):
                    opening = pcbnew.SHAPE_POLY_SET()
                    item.TransformShapeToPolygon(opening, layer, opening_clearance, 1000, pcbnew.ERROR_OUTSIDE)
                    projection.BooleanSubtract(opening)
            missing_area += projection.Area()
        outside = under = 0
        if trunk:
            projection = pcbnew.SHAPE_POLY_SET()
            for t in trunk:
                t.TransformShapeToPolygon(projection, pcbnew.B_Cu, 0, 1000, pcbnew.ERROR_OUTSIDE)
            rest = pcbnew.SHAPE_POLY_SET(projection)
            rest.BooleanSubtract(cut)
            outside = rest.Area()
            for name, copper_in2 in in2.items():
                if name != net:
                    hit = pcbnew.SHAPE_POLY_SET(projection)
                    hit.BooleanIntersection(copper_in2)
                    under += hit.Area()
        _, status = length(b, net)
        ok = status == "tracks" and route_ok and missing_area == 0 and (not wide or trunk and outside == under == 0)
        layers = "F.Cu" if short in front_only else "outer" + (" (In2 to cross)" if short in inner_ok else "")
        extra = (f", {len(trunk)} tracks of {over_cutout[1]:g} mm over the In2 cut-out (outside it"
                 f" {outside / 1e12:.5f} mm², over In2 copper {under / 1e12:.5f} mm²)" if wide else "")
        print(f"  {short}: {status}, {width:g} mm {layers} tracks: {route_ok}{extra},"
              f" missing reference {missing_area / 1e12:.5f} mm²: {'ok' if ok else 'CHECK'}")
        if not ok:
            failed.append(short)
    return failed


def bandpass_ground_returns(b, fps):
    """Find a dedicated ground via linked directly to each RF shunt and each clamp ground pad."""
    tracks = [t for t in b.GetTracks() if t.GetNetname() == "GND"]
    fills = [[z.GetFilledPolysList(layer) for z in b.Zones()
              if z.GetNetname() == "GND" and z.GetLayerSet().Contains(layer)]
             for layer in (pcbnew.In1_Cu, pcbnew.In2_Cu)]
    vias = {tuple(t.GetPosition()) for t in tracks if t.GetClass() == "PCB_VIA"
            and all(any(p.Contains(t.GetPosition()) for p in planes) for planes in fills)}
    links = {}
    for t in tracks:
        if t.GetClass() == "PCB_TRACK" and t.GetLayer() == pcbnew.F_Cu:
            a, z = tuple(t.GetStart()), tuple(t.GetEnd())
            links.setdefault(a, set()).add(z)
            links.setdefault(z, set()).add(a)
    pins = [(f"{kind}13{i}2", "2") for i in range(4) for kind in ("L", "C")]
    pins += [("D401", "1"), ("D401", "2")]
    claimed = set()
    issues = []
    for ref, pin in pins:
        p = fps[ref].FindPadByNumber(pin)
        at = tuple(p.GetPosition())
        mates = links.get(at, set()) & vias
        if p.GetNetname() != "GND" or not mates or mates & claimed:
            issues.append(f"{ref}.{pin} ground return")
        claimed.update(mates)
    return issues


def coupler_symmetry(b, fps):
    """Compare the two secondary traces and their diode and burden lands in transformer coordinates."""
    origin_a, origin_b = (fps["T901"].FindPadByNumber(n).GetPosition() for n in ("3", "4"))
    dx, dy = origin_a.x - origin_b.x, origin_a.y - origin_b.y
    axis = math.hypot(dx, dy)
    if not axis:
        return False
    ox, oy = (origin_a.x + origin_b.x) / 2, (origin_a.y + origin_b.y) / 2

    def branch(net, sign, diode, burden):
        def point(p):
            x, y = p.x - ox, p.y - oy
            return (round(sign * (x * dx + y * dy) / axis / 1000),
                    round((y * dx - x * dy) / axis / 1000))

        segments = []
        for t in b.GetTracks():
            if t.GetNetname() != net or t.GetClass() not in ("PCB_TRACK", "PCB_ARC"):
                continue
            ends = sorted((point(t.GetStart()), point(t.GetEnd())))
            if t.GetClass() == "PCB_ARC":
                ends.append(point(t.GetMid()))
            segments.append(ends)
        lands = [point(fps[r].FindPadByNumber(pin).GetPosition()) for r, pin in ((diode, "2"), (burden, "1"))]
        return sorted(segments), lands

    return (branch(net_of(b, "CPL_A"), 1, "D902", "R901") ==
            branch(net_of(b, "CPL_B"), -1, "D903", "R902"))


def tr_copper_pf(b, pitch=.2):
    """Direct outer-face coupling between K901's two closed TX-state poles, using the present copper."""
    import lpfcoupling
    names = [net_of(b, short) for short in ("PA_OUT", "LPF_IN", "RX_RF", "TAP_ATT")]
    total = 0
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        p = lpfcoupling.panels(b, layer, pcbnew.FromMM(pitch), names)
        total += lpfcoupling.mutual_pf(p[names[0]] | p[names[1]], p[names[2]] | p[names[3]], pitch)
    return total


def lowpass_return(b, coil, relay):
    """Prove that the filter output reaches its relay through continuous back copper."""
    net = coil.GetNetname()
    tracks = [t for t in b.GetTracks() if t.GetNetname() == net]
    pads = [p for f in b.GetFootprints() for p in f.Pads() if p.GetNetname() == net]
    portals = [p.GetPosition() for p in pads if p.GetAttribute() == pcbnew.PAD_ATTRIB_PTH]
    portals += [t.GetPosition() for t in tracks if t.GetClass() == "PCB_VIA"]
    faces = []
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        face = pcbnew.SHAPE_POLY_SET()
        for item in tracks + pads:
            if item.IsOnLayer(layer):
                shape = pcbnew.SHAPE_POLY_SET()
                item.TransformShapeToPolygon(shape, layer, 0, 1000, pcbnew.ERROR_INSIDE)
                face.BooleanAdd(shape)
        faces.append(face)
    front, back = faces
    coil_side, relay_side = [], []
    for i in range(front.OutlineCount()):
        at_coil = front.Contains(coil.GetPosition(), i)
        at_relay = front.Contains(relay.GetPosition(), i)
        if at_coil and at_relay:
            return False
        if at_coil or at_relay:
            (coil_side if at_coil else relay_side).extend(p for p in portals if front.Contains(p, i))
    return any(any(back.Contains(p, i) for p in coil_side) and any(back.Contains(q, i) for q in relay_side)
               for i in range(back.OutlineCount()))


def drain_copper(b, short):
    """Copper of a drain node on F.Cu (over In1) and B.Cu (over In2), each face counting overlaps once, without the
    drilled holes; and whether it is tracks, arcs and vias only (LAYOUT.md: the choke joins the strip on B.Cu, no
    areas)."""
    net = net_of(b, short)
    pads = [p for f in b.GetFootprints() for p in f.Pads() if p.GetNetname() == net]
    tracks = [t for t in b.GetTracks() if t.GetNetname() == net]
    shapes = [s for s in b.GetDrawings() if hasattr(s, "GetNetname") and s.GetNetname() == net]
    plain = all(t.GetClass() in ("PCB_TRACK", "PCB_ARC", "PCB_VIA") for t in tracks) and not shapes
    plain = plain and not any(z.GetNetname() == net for z in b.Zones())
    error = pcbnew.FromMM(0.001)
    holes = pcbnew.SHAPE_POLY_SET()
    for item in pads + [t for t in tracks if t.GetClass() == "PCB_VIA"]:
        hole = pcbnew.SHAPE_POLY_SET()
        if item.GetClass() == "PCB_VIA":
            pcbnew.SHAPE_CIRCLE(item.GetPosition(), item.GetDrill() // 2).TransformToPolygon(hole, error,
                                                                                            pcbnew.ERROR_INSIDE)
            holes.BooleanAdd(hole)
        elif item.TransformHoleToPolygon(hole, 0, error, pcbnew.ERROR_INSIDE):
            holes.BooleanAdd(hole)
    areas = []
    for layer in (pcbnew.F_Cu, pcbnew.B_Cu):
        copper = pcbnew.SHAPE_POLY_SET()
        for item in pads + tracks:
            if item.IsOnLayer(layer):
                outline = pcbnew.SHAPE_POLY_SET()
                item.TransformShapeToPolygon(outline, layer, 0, error, pcbnew.ERROR_OUTSIDE)
                copper.BooleanAdd(outline)
        copper.BooleanSubtract(holes)
        areas.append(copper.Area() / pcbnew.FromMM(1)**2)
    return areas[0], areas[1], plain


def source_vias(b, footprints, reach=2.5):
    """Ground vias at the source bumps 7-9 of each EPC2052: through vias landing in the filled In1 plane, joined to
    the bumps by F.Cu copper (ground tracks, the bumps' pads, the ground fill) within `reach` mm of the die's centre.
    Their distances from the die's centre, nearest first."""
    zones = [z for z in b.Zones() if z.GetNetname() == "GND" and z.IsFilled()]
    inner = [z.GetFilledPolysList(pcbnew.In1_Cu) for z in zones if z.GetLayerSet().Contains(pcbnew.In1_Cu)]
    top = [z.GetFilledPolysList(pcbnew.F_Cu) for z in zones if z.GetLayerSet().Contains(pcbnew.F_Cu)]
    tracks = [t for t in b.GetTracks() if t.GetNetname() == "GND" and t.IsOnLayer(pcbnew.F_Cu)]
    vias = [t for t in tracks if t.GetClass() == "PCB_VIA" and t.GetViaType() == pcbnew.VIATYPE_THROUGH
            and any(plane.Contains(t.GetPosition()) for plane in inner)]
    distances = {}
    for ref in sorted(r for r, f in footprints.items() if f.GetValue() == "EPC2052"):
        f = footprints[ref]
        centre, r = f.GetPosition(), pcbnew.FromMM(reach)
        corners = pcbnew.SHAPE_LINE_CHAIN()
        for dx, dy in ((-r, -r), (r, -r), (r, r), (-r, r)):
            corners.Append(centre.x + dx, centre.y + dy)
        corners.SetClosed(True)
        window = pcbnew.SHAPE_POLY_SET()
        window.AddOutline(corners)
        copper, bounds = pcbnew.SHAPE_POLY_SET(), window.BBox()
        for plane in top:                                # only what lies in the window: the fill covers the board
            local = pcbnew.SHAPE_POLY_SET()
            local.BooleanIntersection(plane, window)
            copper.BooleanAdd(local)
        bumps = [p for p in f.Pads() if p.GetNumber() in ("7", "8", "9")]
        for item in bumps + [t for t in tracks if bounds.Intersects(t.GetBoundingBox())]:
            polygon = pcbnew.SHAPE_POLY_SET()
            item.TransformShapeToPolygon(polygon, pcbnew.F_Cu, 0, pcbnew.FromMM(0.001), pcbnew.ERROR_INSIDE)
            copper.BooleanAdd(polygon)
        copper.BooleanIntersection(window)
        reached = [i for i in range(copper.OutlineCount()) if any(copper.Contains(p.GetPosition(), i) for p in bumps)]
        distances[ref] = sorted(pcbnew.ToMM(math.dist(centre, v.GetPosition())) for v in vias
                                if any(copper.Contains(v.GetPosition(), i) for i in reached))
    return distances


def top_nets(b, nets):
    """Each net connected on F.Cu alone, without vias: tracks and arcs at least as wide as given, areas of its own
    allowed on F.Cu. Its length counts the tracks, branches included."""
    failed = []
    for short, width in nets:
        net = net_of(b, short)
        total, status = length(b, net)
        items = [t for t in b.GetTracks() if t.GetNetname() == net]
        geometry = all(t.GetClass() in ("PCB_TRACK", "PCB_ARC") and t.GetLayer() == pcbnew.F_Cu
                       and t.GetWidth() >= pcbnew.FromMM(width) - 1 for t in items)
        geometry = geometry and all(not any(z.GetLayerSet().Contains(layer) for layer in
                                            (pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu))
                                    for z in b.Zones() if z.GetNetname() == net)
        ok = status == "tracks" and geometry
        print(f"  {short}: {total:.2f} mm ({status}), at least {width:g} mm on F.Cu, no vias: {'ok' if ok else 'CHECK'}")
        if not ok:
            failed.append(short)
    return failed


def envelope_hot_loop(b, fps):
    """The switch node and the two gates on F.Cu alone, then the loop of the input capacitors next to the half bridge
    (C713, C703): +VIN from their pin 1 to the tab of Q701 and ground from their pin 2 to the sources of Q702, each
    joined by F.Cu copper within the parts' outline: tracks of at least 1.2 mm or the net's own fill."""
    failed = top_nets(b, (("SW_ENV", 1.2), ("GATE_H", 0.25), ("GATE_L", 0.25)))

    refs = ("C713", "C703", "Q701", "Q702")
    bounds = fps[refs[0]].GetCourtyard(pcbnew.F_CrtYd).BBox()
    for ref in refs[1:]:
        bounds.Merge(fps[ref].GetCourtyard(pcbnew.F_CrtYd).BBox())
    corners = pcbnew.SHAPE_LINE_CHAIN()
    for x, y in ((bounds.GetLeft(), bounds.GetTop()), (bounds.GetRight(), bounds.GetTop()),
                 (bounds.GetRight(), bounds.GetBottom()), (bounds.GetLeft(), bounds.GetBottom())):
        corners.Append(x, y)
    corners.SetClosed(True)
    window = pcbnew.SHAPE_POLY_SET()
    window.AddOutline(corners)
    for net, cap_pin, fet, fet_pins in (("+VIN", "1", "Q701", ("5",)), ("GND", "2", "Q702", ("1", "2", "3"))):
        pads = [fps[r].FindPadByNumber(cap_pin) for r in ("C713", "C703")]
        pads += [p for p in fps[fet].Pads() if p.GetNumber() in fet_pins]
        copper = pcbnew.SHAPE_POLY_SET()
        tracks = [t for t in b.GetTracks() if t.GetNetname() == net and t.GetLayer() == pcbnew.F_Cu
                  and t.GetClass() in ("PCB_TRACK", "PCB_ARC") and t.GetWidth() >= pcbnew.FromMM(1.2)
                  and bounds.Intersects(t.GetBoundingBox())]
        for item in tracks + pads:
            polygon = pcbnew.SHAPE_POLY_SET()
            item.TransformShapeToPolygon(polygon, pcbnew.F_Cu, 0, pcbnew.FromMM(.001), pcbnew.ERROR_INSIDE)
            copper.BooleanAdd(polygon)
        for z in b.Zones():
            if z.GetNetname() == net and z.IsFilled() and z.GetLayerSet().Contains(pcbnew.F_Cu):
                copper.BooleanAdd(z.GetFilledPolysList(pcbnew.F_Cu))
        copper.BooleanIntersection(window)
        joined = all(p.GetNetname() == net for p in pads) and any(
            all(copper.Contains(p.GetPosition(), i) for p in pads) for i in range(copper.OutlineCount()))
        print(f"  {net}, C713/C703 to {fet} on local F.Cu (1.2 mm or wider, or its fill): {'ok' if joined else 'OPEN'}")
        if not joined:
            failed.append(f"envelope local {net}")
    return failed


def kelvin_sense(b, fps):
    """Prove that each sense trace reaches its INA180 input from the inward half of the shunt land: 0.25 mm tracks
    on F.Cu or B.Cu and the vias between them (LAYOUT.md: the IN- track runs on B.Cu), starting on F.Cu in the half
    of the land towards the other one, that touch no other copper of the net (the current path).

    Compare copper polygons because a shared segment on the same net passes ordinary DRC.
    """
    failed = []
    error = pcbnew.FromMM(0.001)
    layers = (pcbnew.F_Cu, pcbnew.B_Cu)

    def poly(item, layer):
        shape = pcbnew.SHAPE_POLY_SET()
        item.TransformShapeToPolygon(shape, layer, 0, error, pcbnew.ERROR_OUTSIDE)
        return shape

    for shunt_pin, other_pin, input_pin in (("1", "2", "3"), ("2", "1", "4")):
        pad = fps["R703"].FindPadByNumber(shunt_pin)
        other = fps["R703"].FindPadByNumber(other_pin)
        amp = fps["U702"].FindPadByNumber(input_pin)
        net = pad.GetNetname()
        tracks = [t for t in b.GetTracks() if t.GetNetname() == net]
        sense = [t for t in tracks if (t.GetClass() in ("PCB_TRACK", "PCB_ARC") and t.GetWidth() == pcbnew.FromMM(0.25)
                                       and t.GetLayer() in layers) or t.GetClass() == "PCB_VIA"]
        power = {layer: pcbnew.SHAPE_POLY_SET() for layer in layers}
        for item in [t for t in tracks if t not in sense] + [p for f in b.GetFootprints() for p in f.Pads()
                                                              if p.GetNetname() == net
                                                              and p.m_Uuid not in (pad.m_Uuid, amp.m_Uuid)]:
            for layer in layers:
                if item.IsOnLayer(layer):
                    power[layer].BooleanAdd(poly(item, layer))
        for z in b.Zones():
            for layer in layers:
                if z.GetNetname() == net and z.IsFilled() and z.GetLayerSet().Contains(layer):
                    power[layer].BooleanAdd(z.GetFilledPolysList(layer))
        land = poly(pad, pcbnew.F_Cu)
        centre, inward = pad.GetPosition(), other.GetPosition() - pad.GetPosition()

        def starts(t):
            if t.GetClass() == "PCB_VIA" or t.GetLayer() != pcbnew.F_Cu:
                return False
            contact = pcbnew.SHAPE_POLY_SET()
            contact.BooleanIntersection(poly(t, pcbnew.F_Cu), land)
            points = [p for j in range(contact.OutlineCount()) for p in contact.Outline(j).CPoints()]
            return bool(points) and all((p.x - centre.x) * inward.x + (p.y - centre.y) * inward.y > 0 for p in points)

        def clean(t):
            for layer in layers:
                if t.IsOnLayer(layer):
                    shape = poly(t, layer)
                    if layer == pcbnew.F_Cu:
                        shape.BooleanSubtract(land)
                    if shape.OutlineCount() and power[layer].OutlineCount() and shape.Collide(power[layer]):
                        return False
            return True

        def touch(s, t):
            return any(s.IsOnLayer(layer) and t.IsOnLayer(layer) and poly(s, layer).Collide(poly(t, layer))
                       for layer in layers)

        seen = [t for t in sense if starts(t)]
        todo = list(seen)
        while todo:
            s = todo.pop()
            for t in sense:
                if t not in seen and touch(s, t):
                    seen.append(t)
                    todo.append(t)
        reaches = any(t.IsOnLayer(pcbnew.F_Cu) and poly(t, pcbnew.F_Cu).Collide(poly(amp, pcbnew.F_Cu)) for t in seen)
        ok = reaches and all(clean(t) for t in seen) and amp.GetNetname() == net
        where = "/".join(sorted({b.GetLayerName(t.GetLayer()) for t in seen if t.GetClass() != "PCB_VIA"})) or "-"
        print(f"  R703.{shunt_pin} to U702.{input_pin}, separate 0.25 mm sense trace ({where}): {'ok' if ok else 'CHECK'}")
        if not ok:
            failed.append(f"R703.{shunt_pin} Kelvin")
    return failed


# ------------------------------------------------------------------------------------------- heights of 3D models
POINT_STEP = re.compile(r"CARTESIAN_POINT\s*\(\s*'[^']*'\s*,\s*\(\s*([-0-9.Ee+]+)\s*,\s*([-0-9.Ee+]+)\s*,"
                        r"\s*([-0-9.Ee+]+)")
_points = {}


def model_points(path):
    """The points of a STEP or VRML model in mm (KiCad reads VRML in units of 0.1 inch)."""
    if path not in _points:
        text = path.read_text(encoding="latin-1", errors="replace")
        if path.suffix.lower() in (".step", ".stp"):
            pts = [tuple(map(float, m.groups())) for m in POINT_STEP.finditer(text)]
        else:
            pts = []
            for block in re.findall(r"point\s*\[([^\]]*)\]", text):
                v = [float(x) for x in re.findall(r"[-0-9.Ee+]+", block)]
                pts += [(v[i] * 2.54, v[i + 1] * 2.54, v[i + 2] * 2.54) for i in range(0, len(v) - 2, 3)]
        _points[path] = pts
    return _points[path]


def resolve(name):
    for var, base in (("${KIPRJMOD}", bd.PRJ), ("${KICAD10_3DMODEL_DIR}", bd.LIB3D)):
        if name.startswith(var):
            p = (base / name[len(var):].lstrip("/")).resolve()
            return p if p.exists() else None
    p = Path(name)
    return p if p.exists() else None


def rotate(p, rot):
    """KiCad turns a model about x, then y, then z, each by minus the angle given."""
    x, y, z = p
    for axis, a in zip("xyz", rot):
        if not a:
            continue
        c, s = math.cos(math.radians(-a)), math.sin(math.radians(-a))
        if axis == "x":
            y, z = y * c - z * s, y * s + z * c
        elif axis == "y":
            x, z = x * c + z * s, -x * s + z * c
        else:
            x, y = x * c - y * s, x * s + y * c
    return x, y, z


def model_heights(pcb, thickness):
    """The height above the board of the 3D models of every footprint [mm], {reference: height}, from kicad-cli's
    GLB export of the shown models, DNP parts included: y is up from the bottom of the board."""
    import export3d as e3
    with tempfile.TemporaryDirectory() as tmp:
        glb = Path(tmp) / "heights.glb"
        run = subprocess.run([k.KICAD_CLI, "pcb", "export", "glb", "-f", "--no-board-body", "-o", str(glb), str(pcb)],
                             capture_output=True, text=True)
        if run.returncode or not glb.exists():
            sys.exit(f"kicad-cli could not export the 3D models:\n{run.stdout}{run.stderr}")
        gltf, _ = e3.read_glb(glb)
    tops = {}
    for m, mesh, name in e3.meshes(gltf):
        for prim in gltf["meshes"][mesh]["primitives"]:
            acc = gltf["accessors"][prim["attributes"]["POSITION"]]
            lo, hi = acc["min"], acc["max"]
            for c in ((x, y, z) for x in (lo[0], hi[0]) for y in (lo[1], hi[1]) for z in (lo[2], hi[2])):
                top = m[1][0] * c[0] + m[1][1] * c[1] + m[1][2] * c[2] + m[1][3]
                tops[name] = max(tops.get(name, -1.0), top)
    return {name: top * 1000 - thickness for name, top in tops.items()}


def height(f):
    """Height of the shown 3D models of a footprint above the board [mm]; None if a model file is missing."""
    top = 0.0
    for m in f.Models():
        if not m.m_Show:
            continue
        path = resolve(m.m_Filename)
        if path is None:
            return None
        sc, rot = (m.m_Scale.x, m.m_Scale.y, m.m_Scale.z), (m.m_Rotation.x, m.m_Rotation.y, m.m_Rotation.z)
        zs = [rotate((p[0] * sc[0], p[1] * sc[1], p[2] * sc[2]), rot)[2] for p in model_points(path)]
        if zs:
            top = max(top, max(zs) + m.m_Offset.z)
    return top


def u101_thermal_copper(b, regulator):
    """Measure only contiguous local ground pour, after subtracting the drilled holes."""
    zones = list(b.Zones())
    reserves = [z for z in zones if z.GetZoneName() == "U101 thermal copper" and z.GetIsRuleArea()
                and z.GetLayerSet().Contains(pcbnew.B_Cu) and z.GetDoNotAllowTracks()]
    if len(reserves) != 1:
        print("  Missing B.Cu track keepout below U101")
        return False
    back = reserves[0].Outline()
    tab = max((p for p in regulator.Pads() if p.GetNumber() == "2"), key=lambda p: p.GetSize().x * p.GetSize().y)
    mm = pcbnew.FromMM
    front = pcbnew.SHAPE_POLY_SET()
    corner = tab.GetPosition() - pcbnew.VECTOR2I(mm(7.5), mm(3.55))
    pcbnew.SHAPE_RECT(corner, mm(14.4), mm(11.0)).TransformToPolygon(front, 1000, pcbnew.ERROR_INSIDE)
    tab_land = pcbnew.SHAPE_POLY_SET()
    tab.TransformShapeToPolygon(tab_land, pcbnew.F_Cu, 0, 1000, pcbnew.ERROR_INSIDE)
    holes = pcbnew.SHAPE_POLY_SET()
    local_vias = []
    bounds = back.BBox()
    bounds.Merge(front.BBox())
    for t in b.GetTracks():
        if t.GetClass() != "PCB_VIA" or not bounds.Intersects(t.GetBoundingBox()):
            continue
        # Subtracting all bores from each face is conservative for blind vias.
        bore = pcbnew.SHAPE_POLY_SET()
        pcbnew.SHAPE_CIRCLE(t.GetPosition(), t.GetDrill() // 2).TransformToPolygon(bore, 1000, pcbnew.ERROR_OUTSIDE)
        holes.BooleanAdd(bore)
        if (t.GetNetname() == "GND" and t.GetViaType() == pcbnew.VIATYPE_THROUGH
                and tab.GetBoundingBox().GetInflated(mm(1)).Contains(t.GetPosition())):
            local_vias.append(t)
    for pad in (p for f in b.GetFootprints() for p in f.Pads() if bounds.Intersects(p.GetBoundingBox())):
        bore = pcbnew.SHAPE_POLY_SET()
        if pad.TransformHoleToPolygon(bore, 0, 1000, pcbnew.ERROR_OUTSIDE):
            holes.BooleanAdd(bore)

    areas = {}
    for layer in (pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu):
        area = pcbnew.SHAPE_POLY_SET()
        for z in zones:
            if z.GetNetname() == "GND" and z.GetLayerSet().Contains(layer):
                shape = pcbnew.SHAPE_POLY_SET(z.GetFilledPolysList(layer))
                shape.BooleanIntersection(front if layer == pcbnew.F_Cu else back)
                area.BooleanAdd(shape)
        area.BooleanSubtract(holes)
        # Select the single copper island beneath the tab. A remote island within the window cannot add area.
        connected = pcbnew.SHAPE_POLY_SET()
        for i in range(area.OutlineCount()):
            overlap = area.UnitSet(i)
            overlap.BooleanIntersection(tab_land)
            if overlap.Area() > tab_land.Area() / 2:
                connected = area.UnitSet(i)
                break
        areas[layer] = connected.Area() / 1e14  # square internal units to cm²
        # Sample the annulus, outside the bore, on each of the four ground planes.
        local_vias = [v for v in local_vias if connected.Contains(v.GetPosition() + pcbnew.VECTOR2I(
            (v.GetDrill() + v.GetWidth(layer)) // 4, 0))]
    inside = sum(tab.HitTest(v.GetPosition()) for v in local_vias)
    outside = len(local_vias) - inside
    bottom = areas[pcbnew.B_Cu]
    total = areas[pcbnew.F_Cu] + bottom
    print(f"  U101 ground copper: F.Cu {areas[pcbnew.F_Cu]:.3f}, B.Cu {bottom:.3f}, total {total:.3f} cm²;"
          f" four-layer GND vias in/around the tab: {inside}/{outside}")
    xs = [v.GetPosition().x for v in local_vias]
    ys = [v.GetPosition().y for v in local_vias]
    pad_box = tab.GetBoundingBox()
    surrounds_tab = (outside and min(xs) < pad_box.GetLeft() and max(xs) > pad_box.GetRight()
                     and min(ys) < pad_box.GetTop() and max(ys) > pad_box.GetBottom())
    return bottom >= 5 and total >= 6 and inside > 0 and surrounds_tab


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--board", type=Path, default=bd.PCB, help="check a local routing candidate")
    ap.add_argument("--require-way", action="append", default=[],
                    choices=[w[0] for w in WAYS] + ["PA gate drive", "Envelope hot loop", "R703 Kelvin sense",
                                                   "Si5351 clocks", "PA matching networks", "Low-pass bank",
                                                   "RF coupler and tap", "Receiver band-pass", "Receiver LO and IQ",
                                                   "Envelope ADC feedback", "U101 thermal copper"],
                    help="require this way to be fully routed within budget (repeatable)")
    ap.add_argument("--strict", action="store_true", help="require every listed way to be fully routed within budget")
    args = ap.parse_args()
    b = pcbnew.LoadBoard(str(args.board.resolve()))
    b.BuildConnectivity()
    failed = []
    fps = {f.GetReference(): f for f in b.GetFootprints()}
    if args.strict or "U101 thermal copper" in args.require_way:
        if not u101_thermal_copper(b, fps["U101"]):
            failed.append("U101 thermal copper")
    clocks_required = args.strict or "Si5351 clocks" in args.require_way

    print(f"{'Way':28s} {'length':>8s} {'target':>7s}")
    for name, nets, target in WAYS:
        parts = [length(b, net_of(b, n)) for n in nets]
        total = sum(v for v, _ in parts)
        kinds = {k for _, k in parts}
        kind = kinds.pop() if len(kinds) == 1 else "partly routed"
        complete = kind == "tracks"
        required = args.strict or name in args.require_way or (clocks_required and name in CLOCK_OUTPUTS)
        result = "ok" if complete else "OPEN"
        if total > target:
            result = "TOO LONG"
        print(f"{name:28s} {total:6.1f} mm {target:4d} mm  {result}  ({kind})")
        if required and (not complete or total > target):
            failed.append(name)
        if name.startswith("PA drain node") and (kind != "straight" or required):
            front, back, plain = drain_copper(b, nets[0])
            # 7628 prepreg, 0.21 mm to the next plane: 0.19 pF/mm², about a fifth more with the fringe
            print(f"  Drain copper {front:.2f} mm² on F.Cu and {back:.2f} mm² on B.Cu after drilling, about"
                  f" {0.19 * 1.2 * (front + back):.1f} pF, budget 50 mm² together; tracks and vias only: {plain}")
            if required and (front + back > 50 or not plain):
                failed.append(f"{name} copper")
            band = name.split(", ")[1].split()[0]
            sf, sb, _ = drain_copper(b, f"PA{band}_S")
            # the series capacitors are a few ohms at the band, so the series node's copper acts at the drain too
            print(f"  Series node PA{band}_S {sf:.2f} mm² on F.Cu and {sb:.2f} mm² on B.Cu, about"
                  f" {0.19 * 1.2 * (sf + sb):.1f} pF more at the drain through the series capacitors")
            die = f"Q8{bd.BANDS.index(band) + 1}1"
            ds = source_vias(b, {die: fps[die]})[die]
            values = ", ".join(f"{d:.2f}" for d in ds[:6]) or "none"
            print(f"  {die} ground vias at the source bumps, joined on F.Cu, landing in In1: {values} mm from the die,"
                  f" at least three within 2.5 mm")
            if required and len(ds) < 3:
                failed.append(f"{die} source vias")

    for width, bus_nets in ((.25, ("I2S_BCK", "I2S_LRCK", "CODEC_SCKI", "LCD_SCK", "DISP_SCK",
                                   "ENV_PWM_H", "ENV_PWM_L")),
                            (.20, ("I2S_DIN", "I2S_DOUT", "SI_SDA", "SI_SCL", "LCD_MOSI", "DISP_MOSI",
                                   "LCD_DC", "DISP_DC"))):
        selected = [(net, width) for way, nets, _ in WAYS if args.strict or way in args.require_way
                    for net in nets if net in bus_nets]
        if selected:
            failed.extend(routed_reference(b, selected, width))

    if args.strict or "Envelope ADC feedback" in args.require_way:
        failed.extend(routed_reference(b, [("I_PA", .25), ("VENV_SENSE", .25)], .25))

    if clocks_required or any(t.GetNetname() == "/CLK_RX" for t in b.GetTracks()):
        print("Si5351 reference on In1 under F.Cu and In2 under B.Cu")
        clock_nets = ("TCXO_OUT", "XA_DRV", "XA", "CLK0_RAW", "CLK2_RAW", "CLK_RX", "CLK_TX", "CLK_MON")
        issues = routed_reference(b, [(n, .25) for n in clock_nets], .25)
        if clocks_required:
            failed.extend(issues)

    matching_required = args.strict or "PA matching networks" in args.require_way
    if matching_required or any(t.GetNetname() == "/PA_OUT" for t in b.GetTracks()):
        print("PA matching networks and PA_OUT to K901")
        # the drain nodes PAb_D are the PA drain node ways above (their copper, not a width)
        nets = [(f"PA{band}_{suffix}", width) for band in bd.BANDS for suffix, width in (("S", .6), ("O", .8))]
        issues = routed_reference(b, nets + [("PA_OUT", .8)], .6, inner_ok=("PA_OUT",), over_cutout=("PA_OUT", 2.0))
        if matching_required:
            failed.extend(issues)

    lpf_required = args.strict or "Low-pass bank" in args.require_way
    if lpf_required or any(t.GetNetname() == "/LPF_IN" for t in b.GetTracks()):
        print("Low-pass bank from K901 to T901")
        nets = [(f"LPF{band}_{s}", .8) for band in bd.BANDS for s in ("I", "2", "3", "O")]
        issues = routed_reference(b, nets + [("LPF_IN", .8), ("LPF_OUT", .8)], .6, inner_ok=("LPF_OUT",))
        for i, band in enumerate(bd.BANDS):
            ok = lowpass_return(b, fps[f"L12{i}3"].FindPadByNumber("2"), fps[f"K12{i}1"].FindPadByNumber("24"))
            print(f"  {band} m B.Cu return from L12{i}3 to K12{i}1: {'ok' if ok else 'CHECK'}")
            if not ok:
                issues.append(f"{band} m low-pass return")
        if lpf_required:
            failed.extend(issues)
            if not issues:
                import lpfcoupling
                totals = lpfcoupling.estimate(b)
                failed.extend(f"{band} m LPF coupling estimate" for band, pf in totals.items() if pf > 1)

    coupler_required = args.strict or "RF coupler and tap" in args.require_way
    if coupler_required or any(t.GetNetname() == "/RF out/ANT" for t in b.GetTracks()):
        print("RF coupler and measurement tap from T901 to J901 and K901")
        issues = routed_reference(b, [("ANT", .8)], .6, front_only=("ANT",))
        signals = ("CPL_A", "CPL_B", "CPL_V", "RX_PATH", "TAP1", "TAP_ATT")
        issues += routed_reference(b, [(n, .36) for n in signals], .3, front_only=("RX_PATH", "TAP_ATT"))
        detectors = ("FWD_DET", "REF_DET")
        issues += routed_reference(b, [(n, .25) for n in detectors], .25, front_only=detectors)
        symmetric = coupler_symmetry(b, fps)
        print(f"  Mirrored tracks and lands from T901 to both diodes and burdens: {symmetric}")
        if not symmetric:
            issues.append("coupler secondary symmetry")
        if coupler_required:
            failed.extend(issues)
            if not issues:
                copper = tr_copper_pf(b)
                print(f"  K901 TX-state direct copper estimate {copper:.3f} pF on the present layout"
                      " (relay package estimate ~0.09 pF separately)")
                if copper >= .09:
                    failed.append("K901 copper coupling reaches relay estimate")

    bpf_required = args.strict or "Receiver band-pass" in args.require_way
    if bpf_required or any(t.GetNetname() == "/RX_RF" for t in b.GetTracks()):
        print("Receiver input, four band-pass filters and the clamp to U402")
        bank = ["BPF_OUT", "QSD_IN"] + [f"BPF{band}_{s}" for band in bd.BANDS for s in ("I", "1", "O")]
        issues = routed_reference(b, [(n, .36) for n in ["RX_RF"] + bank], .3, front_only=bank)
        grounds = bandpass_ground_returns(b, fps)
        print("  Dedicated ground vias on both clamp pins and all eight filter shunts:",
              ", ".join(grounds) if grounds else "ok")
        if bpf_required:
            failed.extend(issues + grounds)

    iq_required = args.strict or "Receiver LO and IQ" in args.require_way
    if iq_required or any(t.GetNetname() == "/Receiver/LO_RX0" for t in b.GetTracks()):
        print("U401 divider, U402 sampling phases, U403 feedback and PCM3060 inputs")
        front = ("I_N", "Q_N", "I_P", "Q_P", "I_AMP", "Q_AMP", "RX_I", "RX_Q")
        clocks = ("LO_RX0", "LO_RX1", "LO_RX1N")
        sampling = ("QSD_0", "QSD_90", "QSD_180", "QSD_270", "VBIAS")
        issues = routed_reference(b, [(n, .25) for n in clocks + sampling + front], .25, front_only=front)
        for i_net, q_net in (("I_N", "Q_N"), ("I_P", "Q_P"), ("RX_I", "RX_Q")):
            i_mm, q_mm = (length(b, net_of(b, short))[0] for short in (i_net, q_net))
            print(f"  {i_net} / {q_net} copper lengths: {i_mm:.3f} / {q_mm:.3f} mm")
        if iq_required:
            failed.extend(issues)

    # the gate loops (LAYOUT.md, Tier 1, item 1): on F.Cu, no vias (SKb meets GND only inside the die), at least
    # 0.2 mm where the tracks enter the 0.4 mm balls of the LMG1020
    gate_nets = tuple((f"{n}{band}", 0.2) for band in bd.BANDS for n in ("G", "OH", "OL", "SK"))
    gates_required = args.strict or "PA gate drive" in args.require_way
    if gates_required or any(t.GetNetname() in {f"/PA/G{band}" for band in bd.BANDS} for t in b.GetTracks()):
        print("PA gate drive (total copper length on each net, including branches)")
        issues = top_nets(b, gate_nets)
        if gates_required:
            failed.extend(issues)

    envelope_required = args.strict or "Envelope hot loop" in args.require_way
    if envelope_required or any(t.GetNetname() == "/Envelope/SW_ENV" for t in b.GetTracks()):
        print("Envelope hot loop")
        issues = envelope_hot_loop(b, fps)
        if envelope_required:
            failed.extend(issues)

    kelvin_required = args.strict or "R703 Kelvin sense" in args.require_way
    if kelvin_required or any(t.GetNetname() == "/Envelope/VENV_F" for t in b.GetTracks()):
        print("R703 Kelvin sense")
        issues = kelvin_sense(b, fps)
        if kelvin_required:
            failed.extend(issues)

    for name, a, c, least in APART:
        pa, pc = fps[a].GetPosition(), fps[c].GetPosition()
        d = pcbnew.ToMM(math.hypot(pa.x - pc.x, pa.y - pc.y))
        ok = d >= least
        print(f"{name}: {d:.0f} mm, at least {least} mm  {'ok' if ok else 'TOO CLOSE'}")
        if not ok:
            failed.append(name)

    x0, y0 = bd.X0 + bd.DISPLAY_AT[0], bd.Y0 + bd.DISPLAY_AT[1]
    x1, y1 = x0 + bd.DISPLAY_SIZE[0], y0 + bd.DISPLAY_SIZE[1]
    under, high = [], []
    for ref, f in sorted(fps.items()):
        crt = f.GetCourtyard(pcbnew.F_CrtYd)
        if ref in EXEMPT or not crt.OutlineCount():
            continue
        bb = crt.BBox()
        if pcbnew.ToMM(bb.GetRight()) <= x0 or pcbnew.ToMM(bb.GetLeft()) >= x1 or \
                pcbnew.ToMM(bb.GetBottom()) <= y0 or pcbnew.ToMM(bb.GetTop()) >= y1:
            continue
        h = height(f)
        under.append((ref, h))
        if h is None or h > bd.DISPLAY_MAX_H:
            high.append(f"{ref} {'without a 3D model file' if h is None else f'{h:.1f} mm'}")
    tallest = max((h for _, h in under if h is not None), default=0.0)
    print(f"Under the display: {len(under)} parts, the tallest {tallest:.1f} mm, at most {bd.DISPLAY_MAX_H:g} mm  "
          f"{'ok' if not high else 'TOO HIGH: ' + ', '.join(high)}")
    if high:
        failed.append("heights under the display")

    x0, y0 = bd.X0 + bd.SINK[0], bd.Y0 + bd.SINK[1]
    x1, y1 = x0 + bd.SINK_SIZE[0], y0 + bd.SINK_SIZE[1]
    under, high = [], []
    for ref, f in sorted(fps.items()):
        crt = f.GetCourtyard(pcbnew.F_CrtYd)
        if ref == "HS801" or ref.startswith("MP80") or f.GetValue() == "EPC2052" or not crt.OutlineCount():
            continue
        bb = crt.BBox()
        if pcbnew.ToMM(bb.GetRight()) <= x0 or pcbnew.ToMM(bb.GetLeft()) >= x1 or \
                pcbnew.ToMM(bb.GetBottom()) <= y0 or pcbnew.ToMM(bb.GetTop()) >= y1:
            continue
        h = height(f)
        under.append((ref, h))
        if h is None or h > bd.SINK_GAP - 0.1:
            high.append(f"{ref} {'without a 3D model file' if h is None else f'{h:.2f} mm'}")
    tallest = max((h for _, h in under if h is not None), default=0.0)
    print(f"Under the heat sink: {len(under)} parts, the tallest {tallest:.2f} mm, at most "
          f"{bd.SINK_GAP - 0.1:g} mm  {'ok' if not high else 'TOO HIGH: ' + ', '.join(high)}")
    if high:
        failed.append("heights under the heat sink")

    glass = height(fps["J1005"])                        # the display on its socket: the top of the plate
    limit = glass - bd.PLATE_T - bd.PLATE_AIR
    tops = model_heights(args.board.resolve(), pcbnew.ToMM(b.GetDesignSettings().GetBoardThickness()))
    areas = [(bd.X0 + bd.DISPLAY_AT[0], bd.Y0 + bd.DISPLAY_AT[1], bd.DISPLAY_SIZE),
             (bd.X0 + bd.SINK[0], bd.Y0 + bd.SINK[1], bd.SINK_SIZE)]
    under, high = [], []
    for ref, f in sorted(fps.items()):
        crt = f.GetCourtyard(pcbnew.F_CrtYd)
        if ref in bd.THROUGH_PLATE or ref in EXEMPT or not crt.OutlineCount() or not f.Models().size():
            continue
        bb = crt.BBox()
        if any(pcbnew.ToMM(bb.GetRight()) > x0 and pcbnew.ToMM(bb.GetLeft()) < x0 + w and
               pcbnew.ToMM(bb.GetBottom()) > y0 and pcbnew.ToMM(bb.GetTop()) < y0 + h for x0, y0, (w, h) in areas):
            continue                                    # under the display or the heat sink: checked above
        h = tops.get(ref)
        under.append((h if h is not None else 0.0, ref))
        if h is None or h > limit:
            high.append(f"{ref} {'not in the 3D export' if h is None else f'{h:.1f} mm'}")
    top_h, top_ref = max(under, default=(0.0, "-"))
    print(f"Under the front plate: {len(under)} parts, the tallest {top_h:.1f} mm ({top_ref}), at most {limit:.2f} mm "
          f"({glass:.2f} mm glass - {bd.PLATE_T:g} mm plate - {bd.PLATE_AIR:g} mm air)  "
          f"{'ok' if not high else 'TOO HIGH: ' + ', '.join(high)}")
    if high:
        failed.append("heights under the front plate")
    if failed:
        sys.exit("failed: " + "; ".join(failed))


if __name__ == "__main__":
    main()
