"""Placement and wiring of the sheets that only the 5 W board has, and DRAW, the function of every sheet of the board;
the shared sheets and the conventions are in sheets.py in the folder above."""
from functools import partial

import sheets as shared
from sheets import band_sheet, decouple, drive_delay, hang


def protection(d, y):
    d.put("D101", 68.58, y, 180)
    d.wire("F101.2", "D101.A")
    d.put("TP101", 180.34, y)
    d.wire("D101.K", "TP101.1")
    d.wire((76.2, y), (76.2, 45.72))
    d.power((76.2, 45.72), "+VIN")
    d.put("#FLG01", 83.82, 45.72)
    d.wire("#FLG01.1", (83.82, y))
    d.put("D102", 93.98, y + 3.81, 270)
    hang(d, ["C101", "C102", "C103"], 109.22, y, dx=17.78)


# --------------------------------------------------------------------------- PA
def pa(d):
    d.block(0, 15.24, 17.78, 135)
    d.put("U802", 114.3, 81.28, ref_at=(13.97, 15.24, "left"), val_at=(13.97, 17.78, "left"))
    d.wire((68.58, 66.04), (93.98, 66.04), (93.98, 68.58), "U802.1A0")
    d.label((68.58, 66.04), "CLK_TX", (-1, 0))
    for pin in ("1A1", "1A2", "2A0", "2A1", "2A2"):
        yy = d.xy(f"U802.{pin}")[1]
        d.wire(f"U802.{pin}", (93.98, yy))
    d.wire((93.98, 68.58), (93.98, 83.82))
    d.two("R804", 81.28, 69.85, top="CLK_TX")                       # buffer inputs low while CLK2 is off
    d.wire("U802.1OE", (96.52, 91.44), (96.52, 93.98), "U802.2OE")
    d.wire((96.52, 91.44), (88.9, 91.44))
    d.label((88.9, 91.44), "DRV_DIS", (-1, 0))
    decouple(d, "U802.VCC", ["C802", "C803"], rise=15.24)
    drive_delay(d, 1, "TP803")

    d.block(2, 165.1, 17.78, 175)
    yb = 86.36
    for i, (q, r, g) in enumerate([("Q801", "R801", "G1"), ("Q802", "R802", "G2"), ("Q803", "R803", "G3")]):
        xt = 203.2 + i * 33.02
        d.put(q, xt, 99.06)
        d.wire((xt - 17.78, 99.06), f"{q}.G")
        d.label((xt - 17.78, 99.06), g, (-1, 0))
        d.two(r, xt - 10.16, 102.87, top=g, ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
        d.wire(f"{q}.D", (xt + 2.54, yb))
    d.wire((205.74, yb), (281.94, yb))
    d.put("TP802", 195.58, 99.06, ref_at=(-2.03, -2.03, "right"))
    d.two("L801", 220.98, 78.74, top="VENV", ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    d.wire(d.end("L801", "bottom"), (220.98, yb))
    d.wire(d.end("L801", "top"), (220.98, 66.04), (210.82, 66.04))
    d.label((210.82, 66.04), "VENV", (-1, 0))
    d.wire((220.98, 66.04), (231.14, 66.04))
    d.two("C804", 231.14, 69.85, top="VENV")
    d.put("TP801", 254.0, yb)
    d.two("C805", 281.94, yb + 3.81, top="DRAIN")
    d.wire((281.94, yb), (299.72, yb))
    d.label((299.72, yb), "DRAIN", (1, 0))
    d.put("U803", 215.9, 142.24)
    decouple(d, "U803.V_{DD}", ["C808"], rise=15.24)


# --------------------------------------------------------------------------- band filters
def panet(d):
    d.paper = "A4"

    def chain(i, x0, y0):
        band = ("80", "40", "20", "10")[i]
        return (f"K11{i}1", x0, y0, [("p", f"C11{i}1", x0 + 22.86), ("s", f"C11{i}2", x0 + 38.1),
                                     ("s", f"L11{i}1", x0 + 63.5), ("p", f"C11{i}3", x0 + 81.28)],
                f"PA{band}_O", x0 + 93.98)
    band_sheet(d, chain)


DRAW = {**shared.DRAW, "power.kicad_sch": partial(shared.power, protection=protection), "pa.kicad_sch": pa,
        "pa_net.kicad_sch": panet}
