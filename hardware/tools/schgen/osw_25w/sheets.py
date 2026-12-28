"""Placement and wiring of the sheets that only the 25 W board has, and DRAW, the function of every sheet of the board;
the shared sheets and the conventions are in sheets.py in the folder above."""
from functools import partial

import draw
import sheets as shared
from sheets import decouple, drive_delay, hang, pull


def protection(d, y):
    d.put("Q101", 68.58, y + 2.54, 90)                             # reverse polarity: drain to the input
    d.wire("F101.2", "Q101.D")
    d.two("R103", 68.58, y + 13.97, top="Q101_G")
    d.wire("Q101.G", d.end("R103", "top"))
    d.put("D104", 81.28, y + 6.35, 270)
    d.wire(d.end("R103", "top"), "D104.A")
    d.put("TP101", 180.34, y)
    d.wire("Q101.S", "TP101.1")
    d.wire("D104.K", (81.28, y))
    d.wire((78.74, y), (78.74, 45.72))
    d.power((78.74, 45.72), "+VIN")
    d.put("#FLG01", 83.82, 45.72)
    d.wire("#FLG01.1", (83.82, y))
    d.put("D102", 96.52, y + 3.81, 270)
    hang(d, ["C101", "C102", "C103"], 111.76, y, dx=16.51)


# --------------------------------------------------------------------------- PA
def pa_stage(d, i, bx, by):
    """Class E stage of band i in a block at (bx, by): clock and DRV_DIS from the left, the driver U8x1 on its Kelvin
    source SKb (the line at the bottom; its capacitors by label), gate resistors, Q8x1, drain line with the choke to
    the label PAb_D."""
    band = ("80", "40", "20", "10")[i]
    n = f"8{i + 1}"
    u, q = f"U{n}1", f"Q{n}1"
    y0 = d.block(3 + i, bx, by, 130)
    ux, uy = draw.snap(bx + 40.64), draw.snap(y0 + 36)
    d.put(u, ux, uy, ref_at=(1.27, 10.16, "left"), val_at=(1.27, 12.7, "left"))
    d.two(f"R{n}5", ux - 22.86, uy - 2.54, top=f"CK{band}", vertical=False)
    d.wire(d.end(f"R{n}5", "right"), f"{u}.IN+")
    d.wire(f"{u}.IN-", (ux - 27.94, uy + 2.54))
    d.label((ux - 27.94, uy + 2.54), "DRV_DIS", (-1, 0))
    d.two(f"C{n}4", ux - 15.24, uy + 6.35, top="DRV_DIS", ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    ysk = uy + 22.86                                                # Kelvin source line
    d.wire(d.end(f"C{n}4", "bottom"), (ux - 15.24, ysk), (ux + 40.64, ysk))
    d.wire(f"{u}.GND", (ux, ysk))
    yp = uy - 25.4                                                  # +5VP, the capacitors return on SKb
    d.wire(f"{u}.V_{{DD}}", (ux, yp), (ux - 22.86, yp))
    d.power((ux, yp), "+5VP")
    for c, x in ((f"C{n}1", ux - 7.62), (f"C{n}2", ux - 22.86)):
        d.two(c, x, yp + 3.81, top="+5VP", ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    xg = ux + 30.48                                                 # gate resistors, OUTH above, OUTL below
    d.two(f"R{n}1", ux + 22.86, uy - 2.54, top=f"OH{band}", vertical=False)
    d.wire(f"{u}.OUTH", d.end(f"R{n}1", "left"))
    d.two(f"R{n}2", ux + 22.86, uy + 7.62, top=f"OL{band}", vertical=False)
    d.wire(f"{u}.OUTL", (ux + 11.43, uy + 2.54), (ux + 11.43, uy + 7.62), d.end(f"R{n}2", "left"))
    d.wire(d.end(f"R{n}1", "right"), (xg, uy - 2.54))
    d.wire(d.end(f"R{n}2", "right"), (xg, uy + 7.62))
    top, bot = uy - 2.54, uy + 7.62
    if band == "10":                                                # two in parallel each
        d.two(f"R{n}3", ux + 22.86, uy - 10.16, top=f"OH{band}", vertical=False)
        d.wire((ux + 11.43, uy - 2.54), (ux + 11.43, uy - 10.16), d.end(f"R{n}3", "left"))
        d.two(f"R{n}4", ux + 22.86, uy + 15.24, top=f"OL{band}", vertical=False)
        d.wire((ux + 11.43, uy + 7.62), (ux + 11.43, uy + 15.24), d.end(f"R{n}4", "left"))
        d.wire(d.end(f"R{n}3", "right"), (xg, uy - 10.16))
        d.wire(d.end(f"R{n}4", "right"), (xg, uy + 15.24))
        top, bot = uy - 10.16, uy + 15.24
    d.wire((xg, top), (xg, bot))
    xq = ux + 40.64
    d.put(q, xq, uy + 2.54)
    d.wire((xg, uy + 2.54), f"{q}.1")
    d.wire(f"{q}.2", (xq, ysk))
    d.put(f"#FLG{8 + i:02d}", ux + 22.86, ysk, 180)                # hanging below the line
    yd = uy - 10.16                                                 # drain line to the network
    d.wire(f"{q}.4", (xq + 2.54, yd), (xq + 35.56, yd))
    d.label((xq + 35.56, yd), f"PA{band}_D", (1, 0))
    d.two(f"L{n}1", xq + 10.16, yd - 3.81, top="VENV", ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    d.two(f"C{n}3", xq + 22.86, yd - 11.43, top="VENV")
    d.put(f"TP{n}1", xq + 27.94, yd)


def pa(d):
    # ---------------------------------------------------------------- drive and interlock
    d.block(0, 15.24, 17.78, 110)
    xu = 63.5
    for j in range(4):                                              # CLK_TX, PANxx and CKxx by label
        d.put("U802", xu, 48.26 + j * 15.24, unit=j + 1)
    d.put("U802", 96.52, 71.12, unit=5)
    decouple(d, "U802.14", ["C802"], rise=7.62)
    pull(d, "R804", 30.48, 58.42)
    # ---------------------------------------------------------------- +5VP
    d.block(1, 15.24, 109.22, 110)
    y1 = 134.62
    d.put("U805", 50.8, y1)
    d.wire("U805.IN", (22.86, y1))
    d.power((22.86, y1), "+VIN")
    d.two("C804", 30.48, y1 + 3.81, top="+VIN")
    d.wire("U805.OUT", (106.68, y1))
    hang(d, ["C805", "C803"], 66.04, y1, dx=12.7)
    d.put("TP803", 91.44, y1)
    d.power((106.68, y1), "+5VP")
    drive_delay(d, 2, "TP802")
    # ---------------------------------------------------------------- the four stages, two by two
    for i in range(4):
        pa_stage(d, i, 138.43 + (i % 2) * 134.62, 17.78 + (i // 2) * 88.9)
    # ---------------------------------------------------------------- temperature and heat sink
    d.block(7, 138.43, 193.04, 155)
    d.put("U803", 162.56, 233.68, ref_at=(11.43, 3.81, "left"), val_at=(11.43, 6.35, "left"))
    decouple(d, "U803.V_{DD}", ["C808"], rise=7.62, x0=177.8)
    d.put("HS801", 203.2, 233.68)
    for j in range(5):
        d.put(f"MP80{j + 1}", 218.44 + j * 19.05, 231.14)


# --------------------------------------------------------------------------- band filters
def panet(d):
    """One band per row, the signal from the drain (label PAb_D, left) through the shunt capacitors (up to four), the
    series capacitors (two in parallel), the series inductor and the output capacitors to the relay on its side
    (rot 90: the band side 14/24 faces left, the commons 11/21 with PA_OUT right; both contacts in parallel)."""
    for i, band in enumerate(("80", "40", "20", "10")):
        y0 = d.block(i, 15.24, 17.78 + i * 55.88, 380)
        yl = draw.snap(y0 + 17.78)
        drain, out = f"PA{band}_D", f"PA{band}_O"
        shunt = [f"C11{i}{m}" for m in (1, 4, 5, 6) if (f"C11{i}{m}", 1) in d.parts]
        xs, xl, xk = 132.08, 151.13, 215.9
        hi, lo = f"C11{i}2", f"C11{i}7"                             # series capacitors, two in parallel
        d.two(hi, xs, yl, top=drain, vertical=False)
        d.two(lo, xs, yl + 10.16, top=drain, vertical=False)
        d.wire(d.end(hi, "left"), (25.4, yl))
        d.label((25.4, yl), drain, (-1, 0))
        for j, c in enumerate(shunt):
            d.two(c, 33.02 + j * 22.86, yl + 3.81, top=drain)
        d.wire(d.end(lo, "left"), (xs - 8.89, yl + 10.16), (xs - 8.89, yl))
        d.put(f"L11{i}1", xl, yl, 90)
        d.wire(d.end(hi, "right"), f"L11{i}1.1")
        d.wire(d.end(lo, "right"), (xs + 8.89, yl + 10.16), (xs + 8.89, yl))
        k = f"K11{i}1"
        d.put(k, xk, yl + 2.54, 90, ref_at=(-6.35, 19.05, "left"), val_at=(-6.35, 21.59, "left"))
        d.wire(f"L11{i}1.2", f"{k}.14")
        for j, c in enumerate((f"C11{i}3", f"C11{i}8")):
            d.two(c, xl + 12.7 + j * 22.86, yl + 3.81, top=out)
        d.wire(f"{k}.24", (xk - 10.16, yl - 10.16), (xk - 10.16, yl))
        d.wire(f"{k}.21", (xk + 10.16, yl - 7.62), (xk + 10.16, yl + 2.54))
        d.wire(f"{k}.11", (xk + 15.24, yl + 2.54))
        d.label((xk + 15.24, yl + 2.54), "PA_OUT", (1, 0))


DRAW = {**shared.DRAW, "power.kicad_sch": partial(shared.power, protection=protection), "pa.kicad_sch": pa,
        "pa_net.kicad_sch": panet}
