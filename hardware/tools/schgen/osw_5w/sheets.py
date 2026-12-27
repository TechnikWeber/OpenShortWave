"""Placement and wiring of the sheets that only the 5 W board has, and DRAW, the function of every sheet of the board;
the shared sheets and the conventions are in sheets.py in the folder above."""
from functools import partial

import sheets as shared
from sheets import band_sheet, decouple, hang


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


# --------------------------------------------------------------------------- envelope
def envelope(d):
    d.block(0, 15.24, 17.78, 90)
    d.block(1, 116.84, 17.78, 150)
    y = 68.58                       # driver inputs; the switch node and the filter run on ys
    yr = 43.18                      # +VIN rail of the half bridge
    d.put("U701", 71.12, y + 2.54)
    d.wire("U701.IN_A", (35.56, y))
    d.label((35.56, y), "ENV_PWM_H", (-1, 0))
    d.two("R701", 43.18, y + 3.81, top="ENV_PWM_H")                # pull-downs: both FETs off until the PWM runs
    d.wire((35.56, y + 15.24), (50.8, y + 15.24), (50.8, y + 5.08), "U701.IN_B")
    d.label((35.56, y + 15.24), "ENV_PWM_L", (-1, 0))
    d.two("R702", 53.34, y + 8.89, top="ENV_PWM_L")
    d.put("Q701", 101.6, y - 5.08, mirror="x")
    d.put("Q702", 101.6, y + 10.16)
    d.wire("Q701.D", "Q702.D")
    d.wire("U701.7", (88.9, y), (88.9, y - 5.08), "Q701.G")
    d.wire("U701.OUT_B", (91.44, y + 5.08), (91.44, y + 10.16), "Q702.G")
    hang(d, ["C701", "C702"], 78.74, yr, dx=12.7)
    hang(d, ["C703"], 111.76, yr)
    d.wire("U701.V_{DD}", (71.12, yr), "C703.1")
    d.wire("Q701.S", (104.14, yr))
    d.power((71.12, yr), "+VIN")
    ys = y + 2.54
    d.put("TP701", 109.22, ys)
    d.put("L701", 127.0, ys, 90)
    d.wire((104.14, ys), "TP701.1", "L701.1")
    d.put("L702", 147.32, ys, 90)
    d.wire("L701.2", "L702.1")
    d.two("C704", 134.62, ys + 3.81, top="ENV1", ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    d.put("R703", 170.18, ys, 90)
    d.wire("L702.2", "R703.1")
    d.two("C705", 156.21, ys + 3.81, top="VENV_F")
    d.put("D701", 161.29, ys - 3.81, 270, ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    # current sense: Kelvin taps at the shunt ends, amplifier above the line
    xu, yu = 190.5, 53.34
    d.put("U702", xu, yu)
    d.wire("R703.1", (166.37, yu - 2.54), "U702.+")
    d.wire("R703.2", (173.99, yu + 2.54), "U702.-")
    d.two("C706", 180.34, 39.37, top="+3V3", ref_at=(-3.3, -1.27, "right"), val_at=(-3.3, 1.27, "right"))
    d.wire("U702.V+", (187.96, 35.56), "C706.1")
    d.power((187.96, 35.56), "+3V3")
    d.wire("U702.1", (213.36, yu))
    d.label((213.36, yu), "I_PA", (1, 0))
    d.two("R704", 193.04, ys + 3.81, top="VENV")
    d.put("TP702", 200.66, ys)
    d.wire("R703.2", "TP702.1", (213.36, ys))
    d.label((213.36, ys), "VENV", (1, 0))
    d.two("R705", 193.04, ys + 15.24, top="VENV_SENSE")
    d.wire("R704.2", "R705.1")
    d.two("C707", 203.2, ys + 15.24, top="VENV_SENSE")
    d.wire("R705.1", "C707.1", (213.36, ys + 11.43))
    d.label((213.36, ys + 11.43), "VENV_SENSE", (1, 0))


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
    d.label((88.9, 91.44), "PA_EN_N", (-1, 0))
    decouple(d, "U802.VCC", ["C802", "C803"], rise=15.24)

    d.block(1, 165.1, 17.78, 175)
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


DRAW = {**shared.DRAW, "power.kicad_sch": partial(shared.power, protection=protection), "envelope.kicad_sch": envelope,
        "pa.kicad_sch": pa, "pa_net.kicad_sch": panet}
