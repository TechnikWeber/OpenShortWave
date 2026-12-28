#!/usr/bin/env python3
"""Take the changes of the schematic onto the routed board, as F8 does in the PCB editor.

    python3 update.py --board 25w                               (or 5w) show what differs, change nothing
    python3 update.py --board 25w --apply [REF=X,Y[,ANGLE] ...]  take it over, then refill the zones, save the board

It compares the netlist of the schematic (board.netlist(), from kicad-cli) with osw.kicad_pcb: values, fields, DNP
and BOM marks, the link of each part to its symbol, footprints, the nets of the pads and the 3D model of a hand-wound
toroid, which follows the turns in its value (F8 leaves it). A part that is new in the
schematic needs its place, in mm from the rear left corner of the board as in its LAYOUT.md; it gets the owner's
text sizes. A part that is gone from the schematic is removed, one with another footprint gets the new one in its
place. Tracks and vias stay as they are: those that end on a pad which has changed its net are listed, and new
connections are routed in KiCad or with route.py. The project file stays untouched, and the script refuses while
KiCad has the project open. Run the DRC with --schematic-parity afterwards (README.md of the board).
"""
import os
import re
import sys

import board as bd
import kisch as k
import pcbnew

SKIP = {"Reference", "Value", "Footprint", "Datasheet", "Description", ""}      # not among the free fields
KEEP = {"KiLib_Generator"}                                                    # comes with the library footprint


def free_fields(f):
    return {x.GetName(): x.GetText() for x in f.GetFields() if x.GetName() not in SKIP | KEEP}


def pad_net(ref, number, pinnet):
    return pinnet.get((ref, number), "") if number else ""


def differences(f, c, pinnet, in_bom):
    """What the footprint f lacks against its symbol c: [(what, board, schematic)]."""
    ref = f.GetReference()
    out = []
    want = {key: v for key, v in c["fields"].items() if key not in SKIP}
    have = free_fields(f)
    path = f.GetPath().AsString()
    for what, a, b in (("value", f.GetValue(), c["value"]),
                       ("datasheet", f.GetFieldText("Datasheet"), c["fields"].get("Datasheet", "")),
                       ("footprint", f.GetFPIDAsString(), c["fp"]),
                       ("symbol", path, path if path in c["paths"] else c["path"]),        # any unit of it will do
                       ("sheet", (f.GetSheetname(), f.GetSheetfile()), (c["sheetname"], c["sheetfile"])),
                       ("DNP", f.IsDNP(), c["dnp"]), ("not in the BOM", f.IsExcludedFromBOM(), not in_bom)):
        if a != b:
            out.append((what, a, b))
    for key in sorted(set(want) | set(have)):
        if want.get(key) != have.get(key):
            out.append((key, have.get(key), want.get(key)))
    for p in f.Pads():
        a, b = p.GetNetname(), pad_net(ref, p.GetNumber(), pinnet)
        if a != b:
            out.append((f"pad {p.GetNumber()}", a, b))
    a, b = f.Models()[0].m_Filename if len(f.Models()) else None, bd.winding_model(c)
    if b and a != b:
        out.append(("3D model", os.path.basename(a or ""), os.path.basename(b)))
    return out


def take(b, f, c, pinnet, in_bom):
    """Give the footprint f everything its symbol c says. Returns the pads with a new net."""
    f.SetValue(c["value"])
    if f.GetPath().AsString() not in c["paths"]:
        f.SetPath(pcbnew.KIID_PATH(c["path"]))
    f.SetSheetname(c["sheetname"])
    f.SetSheetfile(c["sheetfile"])
    f.SetDNP(c["dnp"])
    f.SetExcludedFromBOM(not in_bom)
    f.SetField("Datasheet", c["fields"].get("Datasheet", ""))
    want = {key: v for key, v in c["fields"].items() if key not in SKIP}
    for key in set(free_fields(f)) - set(want):
        f.Delete(f.GetField(key))               # Remove() breaks the Python side of pcbnew here
    for key, v in want.items():
        new = not f.HasField(key)
        f.SetField(key, v)
        if new:
            f.GetField(key).SetVisible(False)
    if bd.winding_model(c):
        f.Models()[0].m_Filename = bd.winding_model(c)
    moved = []
    for p in f.Pads():
        name = pad_net(f.GetReference(), p.GetNumber(), pinnet)
        if p.GetNetname() == name:
            continue
        ni = b.FindNet(name)
        if ni is None:
            ni = pcbnew.NETINFO_ITEM(b, name)
            b.Add(ni)
        p.SetNet(ni)
        if f.GetReference() in bd.layout.SOLID_GND and name == "GND":
            p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
        moved.append(p)
    return moved


def add(b, ref, c, place):
    """A new footprint at place (x, y, angle), with the owner's text sizes."""
    x, y, angle = place
    f = bd.load(c["fp"])
    b.Add(f)
    f.SetOrientationDegrees(angle)
    f.SetPosition(bd.mm(x, y))
    f.SetReference(ref)
    bd.default_texts(f)
    r = f.Reference()                             # a designator beyond the edge goes to the other side of its part
    box, edge = r.GetBoundingBox(), b.GetBoardEdgesBoundingBox()
    if not edge.Contains(box):
        q = r.GetFPRelativePosition()
        r.SetFPRelativePosition(pcbnew.VECTOR2I(-q.x, -q.y))
    missing = set()
    bd.set_models(f, c, missing)
    if missing:
        print("3D models to copy into lib/kicad-3dmodels:", ", ".join(sorted(missing)))
    return f


def main():
    do = "--apply" in sys.argv
    places = {}
    for a in sys.argv[1:]:
        if a == "--apply":
            continue
        m = re.fullmatch(r"([A-Z]+\d+)=(-?[\d.]+),(-?[\d.]+)(?:,(-?[\d.]+))?", a)
        if not m:
            sys.exit(f"not a place: {a}\n\n{__doc__}")
        places[m[1]] = (float(m[2]), float(m[3]), float(m[4] or 0))
    if do:
        k.refuse_if_open(bd.PRJ)
    comps, pinnet = bd.netlist()
    sch = bd.sheet_positions()
    b = pcbnew.LoadBoard(str(bd.PCB))
    on = {f.GetReference(): f for f in b.GetFootprints()}
    new = sorted(set(comps) - set(on), key=bd.natural)
    gone = sorted(set(on) - set(comps), key=bd.natural)
    changed = {}
    for ref in sorted(set(comps) & set(on), key=bd.natural):
        d = differences(on[ref], comps[ref], pinnet, sch[ref][4])
        if d:
            changed[ref] = d
    for ref in new:
        print(f"new      {ref}: {comps[ref]['value']}, {comps[ref]['fp']}"
              + (f" at {places[ref]}" if ref in places else ""))
    for ref in gone:
        print(f"gone     {ref}: {on[ref].GetValue()}, {on[ref].GetFPIDAsString()}")
    for ref, d in changed.items():
        print(f"changed  {ref}: " + "; ".join(f"{what} {a!r} -> {c!r}" for what, a, c in d))
    print(f"{bd.PRJ.name}: {len(new)} new, {len(gone)} gone, {len(changed)} changed")
    if not do:
        return
    no_place = [ref for ref in new if ref not in places]
    stray = [ref for ref in places if ref not in new]
    if no_place or stray:
        sys.exit("nothing saved: " + "; ".join(
            ([f"no place given for {', '.join(no_place)}"] if no_place else [])
            + ([f"not new in the schematic: {', '.join(stray)}"] if stray else [])))
    moved = []
    for ref in gone:
        b.Remove(on[ref])
    for ref in changed:
        f, c = on[ref], comps[ref]
        if f.GetFPIDAsString() != c["fp"]:
            p, angle, back = f.GetPosition(), f.GetOrientationDegrees(), f.IsFlipped()
            b.Remove(f)
            f = add(b, ref, c, (pcbnew.ToMM(p.x) - bd.layout.X0, pcbnew.ToMM(p.y) - bd.layout.Y0,
                                0 if back else angle))
            if back:
                f.Flip(f.GetPosition(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
                f.SetOrientationDegrees(angle)
        moved += take(b, f, c, pinnet, sch[ref][4])
    for ref in new:
        take(b, add(b, ref, comps[ref], places[ref]), comps[ref], pinnet, sch[ref][4])
    for p in moved:
        for t in b.GetTracks():
            ends = [t.GetStart()] if t.Type() == pcbnew.PCB_VIA_T else [t.GetStart(), t.GetEnd()]
            if t.GetNetname() != p.GetNetname() and p.IsOnLayer(t.GetLayer()) and any(p.HitTest(q) for q in ends):
                print(f"{p.GetParentFootprint().GetReference()}.{p.GetNumber()} is on {p.GetNetname()} now, a track of "
                      f"{t.GetNetname()} still ends there")
    pcbnew.ZONE_FILLER(b).Fill(b.Zones())
    if not pcbnew.SaveBoard(str(bd.PCB), b, True):          # True: the project file stays as it is
        sys.exit("saving the board failed")
    print("saved", bd.PCB.relative_to(bd.HW))


if __name__ == "__main__":
    main()
    sys.stdout.flush()
    os._exit(0)              # pcbnew can crash while Python tears down its objects
