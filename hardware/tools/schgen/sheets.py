"""Placement and wiring of every sheet: one function per sheet, called by redraw.py with a draw.Drawing.

Conventions: signals run from left to right, rails at the top, GND at the bottom. Pins that are not wired here
get a short stub with a label or power symbol automatically (draw.Drawing.finish). Coordinates in mm on A3.
"""
import build as b


def hang(d, refs, x0, y_line, dx=7.62, top=None):
    """Two-pin parts hanging down from a horizontal wire at y_line, starting at x0 (pin 1 net on top)."""
    for i, r in enumerate(refs):
        x = x0 + i * dx
        p = d._part(r)
        net = top or p.net[sorted(p.net)[0]]
        d.two(r, x, y_line + 3.81, top=net)


def pull(d, ref, x, y, side=1):
    """Pull-up or pull-down resistor standing at x (anchor y): rail on its power symbol, the signal on a short
    stub with a label pointing to side."""
    p = d._part(ref)
    rail = next(n for n in p.net.values() if n in b.POWER)
    sig = next(n for n in p.net.values() if n not in b.POWER)
    d.two(ref, x, y, top=sig if rail == "GND" else rail)
    if rail == "GND":
        end = d.wire(d.end(ref, "top"), (x, y - 6.35))
    else:
        end = d.wire(d.end(ref, "bottom"), (x, y + 6.35))
    d.label(end, sig, (side, 0))


def tp_label(d, ref, x, y, side=1):
    """Test point at (x, y) whose pin runs down and sideways to a label or power symbol."""
    d.put(ref, x, y)
    net = d.pin(f"{ref}.1")[2]
    end = d.wire(f"{ref}.1", (x, y + 2.54), (x + side * 5.08, y + 2.54))
    if net in b.POWER:
        d.power(end, net)
    else:
        d.label(end, net, (side, 0))


def decouple(d, spec, caps, rise=7.62, x0=None, dx=10.16):
    """Supply pin `spec` (pointing up) wired up by `rise` to its power symbol; the capacitors hang from a line that
    runs to the right, the first at x0 (default 7.62 right of the pin)."""
    (px, py), _, net, _ = d.pin(spec)
    yl = py - rise
    x0 = px + 7.62 if x0 is None else x0
    xs = [x0 + i * dx for i in range(len(caps))]
    for r, x in zip(caps, xs):
        d.two(r, x, yl + 3.81, top=net)
    d.wire(spec, (px, yl), (xs[-1], yl))
    d.power((px, yl), net)
    return yl


def follower(d, u, unit, xo, yo, pn, po, label_x=None):
    """Unity-gain buffer drawn flipped (- input on top) with its feedback over the top."""
    d.put(u, xo, yo, unit=unit, mirror="x", ref_at=(0, 7.62, None), val_at=(0, 10.16, None))
    d.wire(f"{u}.{po}", (xo + 10.16, yo), (xo + 10.16, yo - 7.62), (xo - 10.16, yo - 7.62), (xo - 10.16, yo - 2.54),
           f"{u}.{pn}")
    if label_x:
        d.wire((xo + 10.16, yo), (label_x, yo))
        d.label((label_x, yo), d.pin(f"{u}.{po}")[2], (1, 0))


def johnson(d, ref, clk, x0, y, lo0):
    """Two D flip-flops of ref as a Johnson counter at y: clock label at the left, LO0 label on the Q1-D2 wire."""
    d.put(ref, x0, y, unit=1)
    d.put(ref, x0 + 30.48, y, unit=2)
    xc = x0 - 7.62
    d.wire((xc - 17.78, y), f"{ref}.3")
    d.label((xc - 17.78, y), clk, (-1, 0))
    d.wire((xc - 7.62, y), (xc - 7.62, y + 15.24), (xc + 25.4, y + 15.24), (xc + 25.4, y), f"{ref}.11")
    d.wire(f"{ref}.5", f"{ref}.12")
    d.label((x0 + 8.89, y - 2.54), lo0, (1, 0))


def power(d):
    # ---------------------------------------------------------------- input
    d.block(0, 15.24, 17.78, 190)
    y = 50.8
    d.put("J101", 25.4, y + 2.54)
    d.put("J102", 27.94, 71.12, 180)
    d.wire("J101.1", (40.64, y))
    d.wire("J102.2", (40.64, 68.58), (40.64, y))
    d.wire("J101.2", (36.83, 55.88), (36.83, 58.42))
    d.power((36.83, 58.42), "GND")
    d.wire("J102.1", (36.83, 71.12), (36.83, 73.66))
    d.power((36.83, 73.66), "GND")
    d.put("F101", 50.8, y, 90)
    d.wire((40.64, y), "F101.1")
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
    d.two("R101", 154.94, y + 3.81, top="+VIN")
    d.two("R102", 154.94, 66.04, top="VIN_SENSE")
    d.wire("R101.2", "R102.1")
    d.two("C104", 167.64, 66.04, top="VIN_SENSE")
    d.wire("R102.1", "C104.1", (175.26, 62.23))
    d.label((175.26, 62.23), "VIN_SENSE", (1, 0))
    d.put("TP102", 190.5, 60.96)
    d.put("#FLG02", 198.12, 60.96)

    # ---------------------------------------------------------------- 5 V linear
    x0 = 228.6
    d.block(1, x0, 17.78, 150)
    d.put("U101", 266.7, y)
    d.wire((236.22, y), "U101.IN")
    d.power((236.22, y), "+VIN")
    d.two("C105", 246.38, y + 3.81, top="+VIN")
    d.wire("U101.OUT", (325.12, y))
    hang(d, ["C106", "C107"], 284.48, y, dx=15.24)
    d.put("TP103", 312.42, y)
    d.power((325.12, y), "+5V")

    # ---------------------------------------------------------------- 5 V buck option
    yb = 121.92
    d.block(2, x0, 91.44, 150)
    d.put("U102", 271.78, yb)
    d.wire((236.22, yb - 2.54), "U102.IN")
    d.power((236.22, yb - 2.54), "+VIN")
    d.two("C108", 243.84, yb - 2.54 + 3.81, top="+VIN")
    d.wire((259.08, yb - 2.54), (259.08, yb + 2.54), "U102.EN")
    d.put("L101", 304.8, 111.76, 90)
    d.wire("U102.SW", (284.48, yb - 2.54), (284.48, 111.76), "L101.1")
    d.two("C109", 297.18, yb, top="BST_5V", vertical=False)
    d.wire("U102.BST", "C109.1")
    d.wire("C109.2", "L101.1")
    d.put("FB101", 340.36, 111.76, 90, ref_at=(0, -5.08, None), val_at=(0, -2.54, None))
    d.wire("L101.2", "FB101.1")
    hang(d, ["C110", "C111"], 311.15, 111.76, dx=12.7)
    d.wire("U102.FB", (284.48, yb + 2.54), (284.48, 134.62), (334.01, 134.62), (334.01, 111.76))
    d.put("JP101", 360.68, 111.76)
    d.wire("FB101.2", "JP101.A")
    d.wire("JP101.B", (370.84, 111.76))
    d.power((370.84, 111.76), "+5V")

    # ---------------------------------------------------------------- analog rails
    d.block(3, 15.24, 93.98, 190)
    ya = 124.46
    d.put("U103", 58.42, ya)
    d.wire((25.4, ya), "U103.IN")
    d.power((25.4, ya), "+VIN")
    d.two("C112", 35.56, ya + 3.81, top="+VIN")
    d.wire("U103.OUT", (119.38, ya))
    hang(d, ["C113", "C114"], 76.2, ya, dx=15.24)
    d.put("TP104", 106.68, ya)
    d.power((119.38, ya), "+5VA")
    yb2 = 154.94
    d.put("FB102", 33.02, yb2, 90)
    d.wire((25.4, yb2), "FB102.1")
    d.power((25.4, yb2), "+5V")
    d.put("U104", 73.66, yb2 + 2.54)
    d.wire("FB102.2", "U104.VIN")
    d.two("C115", 45.72, yb2 + 3.81, top="5V_LDO_IN")
    d.put("#FLG05", 53.34, yb2 - 2.54)
    d.wire("#FLG05.1", (53.34, yb2))
    d.wire((60.96, yb2), (60.96, yb2 + 2.54), "U104.EN")
    d.wire("U104.VOUT", (134.62, yb2))
    hang(d, ["C116", "C117"], 91.44, yb2, dx=15.24)
    d.put("TP105", 121.92, yb2)
    d.power((134.62, yb2), "+3.3VA")
    yc = 182.88
    d.put("D103", 38.1, yc, 180)
    d.wire((25.4, yc), "D103.A")
    d.power((25.4, yc), "+5V")
    d.wire("D103.K", (63.5, yc))
    d.put("#FLG04", 50.8, yc - 2.54)
    d.wire("#FLG04.1", (50.8, yc))
    d.label((63.5, yc), "VSYS", (1, 0))

    # ---------------------------------------------------------------- front supply (option)
    d.block(4, x0, 152.4, 150)
    yf = 187.96
    d.put("U105", 266.7, yf)
    d.wire((236.22, yf), "U105.IN")
    d.power((236.22, yf), "+VIN")
    d.two("C118", 246.38, yf + 3.81, top="+VIN")
    d.wire("U105.OUT", (330.2, yf))
    hang(d, ["C119", "C120"], 284.48, yf, dx=12.7)
    d.put("TP106", 314.96, yf)
    d.power((330.2, yf), "+5VF")
    yj = 208.28
    d.put("JP102", 266.7, yj)
    d.wire((243.84, yj), "JP102.A")
    d.power((243.84, yj), "+5V")
    d.wire("JP102.B", (289.56, yj))
    d.power((289.56, yj), "+5VF")
    yl = 231.14
    d.put("U106", 266.7, yl)
    d.wire((236.22, yl), "U106.VI")
    d.power((236.22, yl), "+5VF")
    d.two("C121", 246.38, yl + 3.81, top="+5VF")
    d.wire("U106.VO", (330.2, yl))
    hang(d, ["C122", "C123"], 284.48, yl, dx=12.7)
    d.put("TP107", 314.96, yl)
    d.power((330.2, yl), "+3V3F")


def mcu(d):
    X, Y = 116.84, 106.68
    d.block(0, 15.24, 17.78, 185)
    d.put("U201", X, Y)
    d.wire("U201.VSYS", (111.76, 63.5), (104.14, 63.5))
    d.label((104.14, 63.5), "VSYS", (-1, 0))
    d.put("TP202", 129.54, 63.5)
    d.wire("U201.3V3", (121.92, 63.5), "TP202.1")
    d.power((121.92, 63.5), "+3V3")
    d.put("SW201", 68.58, 60.96, 180)
    d.wire("U201.RUN", (88.9, 83.82), (88.9, 60.96), "SW201.1")
    d.wire("SW201.2", (60.96, 60.96), (60.96, 63.5))
    d.power((60.96, 63.5), "GND")
    d.wire("U201.AGND", (142.24, 129.54), (142.24, 132.08))
    d.power((142.24, 132.08), "GND")
    for i, r in enumerate(("R209", "R210", "R211")):     # source termination of the display lines
        d.two(r, 40.64, 132.08 + i * 7.62, top=d._part(r).net["1"], vertical=False)

    d.block(1, 15.24, 162.56, 125)
    yo = 193.04
    d.put("JP201", 35.56, yo)
    d.wire("JP201.B", (43.18, yo), (43.18, yo + 2.54))
    d.power((43.18, yo + 2.54), "GND")
    d.put("U202", 88.9, yo + 2.54)
    d.wire((60.96, yo), "U202.VIN")
    d.power((60.96, yo), "+5V")
    d.two("C201", 68.58, yo + 3.81, top="+5V")
    d.wire((78.74, yo), (78.74, yo + 2.54), "U202.EN")
    d.put("JP202", 119.38, yo)
    d.wire("U202.VOUT", "JP202.A")
    d.two("C202", 104.14, yo + 3.81, top="3V3_EXT")
    d.wire("JP202.B", (129.54, yo))
    d.power((129.54, yo), "+3V3")

    d.block(2, 152.4, 162.56, 95)
    for i, r in enumerate(["R201", "R202", "R203", "R204", "R205", "R206", "R207"]):
        pull(d, r, 160.02 + i * 12.7, 196.85)

    d.block(3, 228.6, 17.78, 150)
    d.put("U203", 287.02, 81.28)
    d.wire("U203.A2", (266.7, 96.52), (266.7, 104.14))
    d.wire("U203.A1", (266.7, 99.06))
    d.wire("U203.A0", (266.7, 101.6))
    d.power((266.7, 104.14), "GND")
    decouple(d, "U203.VCC", ["C203"], rise=15.24)
    yu = 152.4
    d.put("U204", 287.02, yu)
    d.wire("U204.ADDR", (299.72, yu + 5.08), (299.72, yu + 7.62))
    d.power((299.72, yu + 7.62), "GND")
    decouple(d, "U204.VDD", ["C204"], rise=15.24)

    d.block(4, 335.28, 17.78, 75)
    d.put("U205", 370.84, 81.28)
    d.wire("U205.COM", (386.08, 73.66), (386.08, 58.42), (396.24, 58.42))
    d.power((386.08, 58.42), "+5V")
    d.two("C205", 396.24, 62.23, top="+5V")
    for i in range(8):          # pull-downs at the inputs of U205: BAND80-BAND10 in the first row, PAN80-PAN10 below
        pull(d, f"R{212 + i}", 345.44 + (i % 4) * 12.7, 116.84 + (i // 4) * 20.32)
    d.block(5, 335.28, 152.4, 75)
    d.two("R208", 360.68, 182.88, top="+3V3")
    d.wire(d.end("R208", "top"), (360.68, 176.53))
    d.power((360.68, 176.53), "+3V3")
    d.put("JP203", 360.68, 199.39, 270)
    d.wire(d.end("R208", "bottom"), "JP203.A")
    d.wire((360.68, 190.5), (350.52, 190.5))
    d.label((350.52, 190.5), "TX11_EN", (-1, 0))
    d.wire("JP203.B", (360.68, 207.01))
    d.power((360.68, 207.01), "GND")


def synth(d):
    d.paper = "A4"
    d.block(1, 15.24, 17.78, 115)
    d.block(0, 139.7, 17.78, 140)
    y0 = 55.88                      # supply lines; the signal line runs 15.24 lower
    ys = y0 + 15.24
    d.put("X301", 66.04, ys)
    d.put("R305", 30.48, y0, 90)
    d.wire((22.86, y0), "R305.1")
    d.power((22.86, y0), "+3.3VA")
    d.wire("R305.2", (66.04, y0), "X301.VDD")
    d.two("C303", 50.8, y0 + 3.81, top="TCXO_VDD")
    d.put("#FLG06", 55.88, y0 - 2.54)
    d.wire("#FLG06.1", (55.88, y0))
    d.two("R306", 44.45, y0 + 3.81, top="TCXO_VDD", ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    d.wire("R306.2", (44.45, ys), "X301.VC")
    d.two("R309", 44.45, ys + 3.81, top="TCXO_P1")      # divider for a VCTCXO in X302, under R306
    d.put("X302", 66.04, ys + 27.94)                    # 3.2 x 2.5 mm option: labels join it to X301's nets
    d.wire("X302.VDD", (66.04, ys + 17.78), (60.96, ys + 17.78))
    d.label((60.96, ys + 17.78), "TCXO_VDD", (-1, 0))
    d.put("R307", 91.44, ys, 90)
    d.wire("X301.OUT", "R307.1")
    d.put("C304", 109.22, ys, 90)
    d.wire("R307.2", "C304.1")
    d.two("R308", 99.06, ys + 3.81, top="XA_DRV")
    d.put("U301", 190.5, ys + 7.62)
    d.wire("C304.2", "U301.XA")
    d.put("Y301", 157.48, ys + 7.62, ref_at=(-5.08, -1.27, "right"), val_at=(-5.08, 1.27, "right"))
    d.wire("Y301.1", (153.67, ys))
    d.wire("Y301.3", (172.72, ys + 7.62), (172.72, ys + 5.08), "U301.XB")
    d.wire("U301.VDD", (187.96, y0), (157.48, y0))
    d.wire("U301.VDDO", (193.04, y0), (187.96, y0))
    d.power((157.48, y0), "+3.3VA")
    hang(d, ["C302", "C301"], 162.56, y0, dx=10.16)
    for i, (clk, r, tp, jog) in enumerate([("CLK0", "R301", "TP301", None), ("CLK1", "R302", "TP302", 208.28),
                                          ("CLK2", "R303", "TP303", 205.74)]):
        y = ys + 2.54 + i * 12.7
        d.put(r, 220.98, y, 90)
        if jog:
            d.wire(f"U301.{clk}", (jog, d.xy(f"U301.{clk}")[1]), (jog, y), f"{r}.1")
        else:
            d.wire(f"U301.{clk}", f"{r}.1")
        d.put(tp, 233.68, y)
        d.wire(f"{r}.2", f"{tp}.1", (246.38, y))
        d.label((246.38, y), d.pin(f"{r}.2")[2], (1, 0))
    yt = ys + 2.54 + 25.4
    d.put("R304", 220.98, yt + 10.16, 90)
    d.wire((210.82, yt), (210.82, yt + 10.16), "R304.1")


def codec(d):
    d.paper = "A4"
    d.block(0, 15.24, 17.78, 190)
    d.put("U501", 139.7, 101.6)
    d.wire("U501.~{RST}", (99.06, 88.9))
    d.two("R501", 99.06, 85.09, top="+3.3VA")
    d.two("C501", 99.06, 92.71, top="CODEC_RST_N")
    d.wire("U501.V_{DD}", (137.16, 55.88), (104.14, 55.88))
    d.power((104.14, 55.88), "+3.3VA")
    hang(d, ["C506", "C507"], 114.3, 55.88, dx=12.7)
    d.wire("U501.V_{CC}", (142.24, 55.88), (172.72, 55.88))
    d.power((172.72, 55.88), "+5VA")
    hang(d, ["C505", "C504"], 152.4, 55.88, dx=12.7)
    d.wire("U501.DGND", (134.62, 132.08), (144.78, 132.08), "U501.AGND2")
    d.wire("U501.SGND", (137.16, 132.08))
    d.wire("U501.AGND1", (142.24, 132.08))
    d.power((139.7, 132.08), "GND")
    d.wire("U501.V_{COM}", (172.72, 114.3))
    hang(d, ["C503", "C502"], 162.56, 114.3, dx=10.16)


# --------------------------------------------------------------------------- receiver
def receiver(d):
    d.block(0, 15.24, 17.78, 115)
    y = 50.8
    d.put("C403", 109.22, y, 90)
    d.wire((66.04, y), "C403.1")
    d.label((66.04, y), "BPF_OUT", (-1, 0))
    xd = 93.98
    d.put("D401", xd, y + 5.08, 180, ref_at=(0, 2.54, None), val_at=(0, 5.08, None))
    d.wire("D401.2", (xd - 10.16, y + 5.08), (xd - 10.16, y + 12.7), (xd + 10.16, y + 12.7),
           (xd + 10.16, y + 5.08), "D401.1")
    d.power((xd, y + 12.7), "GND")
    d.put("U402", 152.4, y + 10.16)
    d.wire("C403.2", "U402.1A")
    d.two("R411", 121.92, y + 3.81, top="QSD_IN")
    d.wire(d.end("R411", "bottom"), (121.92, y + 10.16))
    d.label((121.92, y + 10.16), "VBIAS", (1, 0))
    decouple(d, "U402.VCC", ["C405"], rise=15.24)

    d.block(2, 139.7, 17.78, 110)
    caps = {"QSD_0": "C406", "QSD_90": "C407", "QSD_270": "C409", "QSD_180": "C408"}
    outs = [("1B1", "QSD_0", None), ("1B2", "QSD_90", 170.18), ("1B3", "QSD_270", 167.64), ("1B4", "QSD_180", 165.1)]
    for i, (pin, net, jog) in enumerate(outs):
        yy = y + i * 12.7
        d.put(caps[net], 187.96, yy, 90)
        if jog:
            d.wire(f"U402.{pin}", (jog, d.xy(f"U402.{pin}")[1]), (jog, yy), f"{caps[net]}.1")
        else:
            d.wire(f"U402.{pin}", f"{caps[net]}.1")
        d.label((173.99, yy), net, (1, 0))
        d.wire(f"{caps[net]}.2", (194.31, yy))
    d.wire((194.31, y), (194.31, y + 53.34), (226.06, y + 53.34))
    yb = y + 53.34
    d.two("R401", 199.39, yb - 3.81, top="+5VA")
    d.two("R402", 199.39, yb + 3.81, top="VBIAS")
    hang(d, ["C410", "C411"], 209.55, yb, dx=10.16)
    d.label((226.06, yb), "VBIAS", (1, 0))

    d.block(1, 15.24, 83.82, 115)
    johnson(d, "U401", "CLK_RX", 55.88, 109.22, "LO_RX0")
    d.put("U401", 127.0, 109.22, unit=3)
    decouple(d, "U401.VCC", ["C404"])

    d.block(3, 241.3, 17.78, 150)
    xo = 299.72

    def other(r, net):
        return next(m for m in d._part(r).net.values() if m != net)

    for u, p, n, o, rin_p, rin_n, rbias, rfb, cfb, cout, tp, yo in (
            (1, "3", "2", "1", "R404", "R403", "R406", "R405", "C413", "C415", "TP401", 60.96),
            (2, "5", "6", "7", "R408", "R407", "R410", "R409", "C414", "C416", "TP402", 114.3)):
        d.put("U403", xo, yo, unit=u)
        inp, inn = d.pin(f"U403.{p}")[2], d.pin(f"U403.{n}")[2]
        d.two(rin_p, xo - 22.86, yo - 2.54, top=other(rin_p, inp), vertical=False)
        d.wire(d.end(rin_p, "right"), f"U403.{p}")
        d.two(rbias, xo - 15.24, yo - 6.35, top="VBIAS")
        d.wire(d.end(rbias, "top"), (xo - 15.24, yo - 12.7))
        d.label((xo - 15.24, yo - 12.7), "VBIAS", (1, 0))
        d.two(rin_n, xo - 30.48, yo + 2.54, top=other(rin_n, inn), vertical=False)
        d.wire(d.end(rin_n, "right"), f"U403.{n}")
        yf1, yf2 = yo + 12.7, yo + 20.32
        d.two(rfb, xo, yf1, top=inn, vertical=False)
        d.two(cfb, xo, yf2, top=inn, vertical=False)
        d.wire((xo - 10.16, yo + 2.54), (xo - 10.16, yf2), d.end(cfb, "left"))
        d.wire((xo - 10.16, yf1), d.end(rfb, "left"))
        d.wire(f"U403.{o}", (xo + 10.16, yo), (xo + 10.16, yf2), d.end(cfb, "right"))
        d.wire(d.end(rfb, "right"), (xo + 10.16, yf1))
        d.put(tp, xo + 15.24, yo)
        d.two(cout, xo + 27.94, yo, top=d.pin(f"U403.{o}")[2], vertical=False)
        d.wire((xo + 10.16, yo), f"{tp}.1", d.end(cout, "left"))
        d.wire(d.end(cout, "right"), (xo + 38.1, yo))
        d.label((xo + 38.1, yo), d.pin(d.end(cout, "right"))[2], (1, 0))
    d.put("U403", 358.14, 91.44, unit=3)
    decouple(d, "U403.V+", ["C412"])


# --------------------------------------------------------------------------- hybrid
def hybrid(d):
    d.block(0, 15.24, 17.78, 140)
    chans = [("R601", "C601", "U601", 1, "3", "2", "1"), ("R602", "C602", "U601", 2, "5", "6", "7"),
             ("R603", "C603", "U602", 1, "3", "2", "1"), ("R604", "C604", "U602", 2, "5", "6", "7")]
    xo = 101.6
    for i, (r, c, u, unit, pp, pn, po) in enumerate(chans):
        yo = 50.8 + i * 25.4
        follower(d, u, unit, xo, yo, pn, po, label_x=xo + 17.78)
        d.put(r, 71.12, yo + 2.54, 90)
        d.wire(f"{r}.2", f"{u}.{pp}")
        d.two(c, 81.28, yo + 6.35, top=d._part(c).net["1"])
    d.put("U601", 134.62, 63.5, unit=3)
    decouple(d, "U601.V+", ["C605"])
    d.put("U602", 134.62, 114.3, unit=3)
    decouple(d, "U602.V+", ["C606"])

    d.block(1, 165.1, 17.78, 120)
    d.put("U604", 220.98, 66.04)
    d.put("TP601", 203.2, 55.88, ref_at=(-2.03, -2.03, "right"))
    d.wire("U604.1A", "TP601.1", (193.04, 55.88))
    d.label((193.04, 55.88), "QSE_OUT", (-1, 0))
    d.wire("U604.1~{OE}", (180.34, 73.66))
    d.label((180.34, 73.66), "QSE_EN_N", (-1, 0))
    d.two("R605", 187.96, 69.85, top="+3V3")
    decouple(d, "U604.VCC", ["C608"], rise=15.24)
    johnson(d, "U603", "CLK_QSE", 195.58, 111.76, "LO_QSE0")
    d.put("U603", 266.7, 111.76, unit=3)
    decouple(d, "U603.VCC", ["C607"])

    d.block(2, 15.24, 160.02, 150)
    y = 190.5
    d.put("R606", 35.56, y, 90)
    d.wire((25.4, y), "R606.1")
    d.label((25.4, y), "QSE_OUT", (-1, 0))
    d.put("C610", 63.5, y, 90)
    d.wire("R606.2", "C610.1")
    d.two("C609", 45.72, y + 3.81, top="QSE_LP")
    d.two("C613", 53.34, y - 3.81, top="LINPA_OUT", ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    d.put("J601", 71.12, y - 15.24)
    d.wire(d.end("C613", "top"), (53.34, y - 15.24), "J601.1")
    d.put("U605", 106.68, y + 2.54, ref_at=(8.89, 3.81, "left"), val_at=(8.89, 6.35, "left"))
    d.wire("C610.2", "U605.+")
    d.two("R607", 78.74, y + 3.81, top="LIM_IN", ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    d.wire(d.end("R607", "bottom"), (78.74, y + 15.24), (96.52, y + 15.24), (96.52, y + 5.08), "U605.-")
    d.two("R608", 86.36, y + 11.43, top="+3.3VA")
    d.power(d.xy(d.end("R608", "top")), "+3.3VA")
    d.two("R609", 86.36, y + 19.05, top="LIM_REF", ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    d.two("C611", 91.44, y + 19.05, top="LIM_REF")
    decouple(d, "U605.V+", ["C612"], x0=119.38)
    d.wire("U605.SHDN", (106.68, y + 17.78), (121.92, y + 17.78))
    d.label((121.92, y + 17.78), "LIM_SHDN", (1, 0))
    d.two("R610", 114.3, y + 21.59, top="LIM_SHDN")
    d.put("R611", 129.54, y + 2.54, 90)
    d.wire("U605.5", "R611.1")
    d.put("TP602", 139.7, y + 2.54)
    d.wire("R611.2", "TP602.1", (147.32, y + 2.54))
    d.label((147.32, y + 2.54), "LIM_OUT", (1, 0))
    d.put("SH601", 170.18, 187.96)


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
    d.put("U801", 55.88, 66.04, 180, unit=1)
    d.put("U802", 114.3, 81.28, ref_at=(13.97, 15.24, "left"), val_at=(13.97, 17.78, "left"))
    d.wire("U801.4", (93.98, 66.04), (93.98, 68.58), "U802.1A0")
    for pin in ("1A1", "1A2", "2A0", "2A1", "2A2"):
        yy = d.xy(f"U802.{pin}")[1]
        d.wire(f"U802.{pin}", (93.98, yy))
    d.wire((93.98, 68.58), (93.98, 83.82))
    d.two("R804", 81.28, 69.85, top="DRV_IN")                       # buffer inputs low while CLK2 is off
    d.wire("U802.1OE", (96.52, 91.44), (96.52, 93.98), "U802.2OE")
    d.wire((96.52, 91.44), (88.9, 91.44))
    d.label((88.9, 91.44), "PA_EN_N", (-1, 0))
    decouple(d, "U802.VCC", ["C802", "C803"], rise=15.24)
    d.put("U801", 45.72, 106.68, unit=2)
    decouple(d, "U801.VCC", ["C801"])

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


# --------------------------------------------------------------------------- RF out
def rfout(d):
    d.block(0, 15.24, 17.78, 75)
    d.put("K901", 73.66, 66.04)
    d.wire("K901.12", (71.12, 45.72), (81.28, 45.72), "K901.22")
    d.put("D901", 53.34, 66.04, 270, ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    d.put("Q901", 60.96, 93.98)
    d.wire("K901.A2", (63.5, 83.82), "Q901.D")
    d.wire("D901.A", (53.34, 83.82), (63.5, 83.82))
    d.wire("K901.21", (83.82, 76.2), (91.44, 76.2))
    d.label((91.44, 76.2), "RX_RF", (1, 0))

    y = 88.9
    d.wire("K901.11", (73.66, y), (83.82, y))
    d.label((83.82, y), "LPF_IN", (1, 0))

    d.block(1, 140.97, 17.78, 170)
    d.put("T901", 190.5, y + 5.08)
    xa, ya_ = d.xy("T901.AA")
    d.wire("T901.AA", (xa - 12.7, ya_))
    d.label((xa - 12.7, ya_), "LPF_OUT", (-1, 0))
    ya = 147.32
    d.wire("T901.AB", (175.26, y + 10.16), (175.26, ya), (299.72, ya))
    d.put("J901", 304.8, ya)
    d.wire((299.72, ya), "J901.1")
    for chain, yy, sec, dio, cdet, rdet, rser, cout, net in (
            ("REF", y, "T901.SB", "D903", "C908", "R905", "R906", "C910", "REF"),
            ("FWD", y + 22.86, "T901.SA", "D902", "C907", "R903", "R904", "C909", "FWD")):
        d.put(dio, 233.68, yy, 180)
        if chain == "REF":
            d.wire(sec, f"{dio}.A")
        else:
            d.wire(sec, (203.2, y + 10.16), (203.2, yy), f"{dio}.A")
        d.put(rser, 266.7, yy, 90)
        d.wire(f"{dio}.K", f"{rser}.1")
        d.two(cdet, 243.84, yy + 3.81, top=d._part(cdet).net["1"])
        d.two(rdet, 254.0, yy + 3.81, top=d._part(rdet).net["1"])
        d.wire(f"{rser}.2", (287.02, yy))
        d.two(cout, 276.86, yy + 3.81, top=net)
        d.label((287.02, yy), net, (1, 0))
    d.two("R902", 210.82, y + 3.81, top="CPL_B")
    d.two("R901", 210.82, y + 19.05, top="CPL_V")
    d.wire("R902.2", "R901.2")
    d.label((210.82, y + 11.43), "CPL_V", (1, 0))
    d.two("C905", 218.44, ya - 3.81, top="CPL_V")
    d.wire(d.end("C905", "top"), (218.44, 127.0), (228.6, 127.0))
    d.label((218.44, 127.0), "CPL_V", (-1, 0))
    d.two("C906", 228.6, 130.81, top="CPL_V")
    d.two("R907", 289.56, ya + 3.81, top="ANT")

    d.block(2, 101.6, 152.4, 80)
    d.two("R908", 190.5, ya + 3.81, top="ANT")
    d.two("R909", 190.5, ya + 15.24, top="TAP1")
    d.wire("R908.2", "R909.1")
    d.put("R910", 205.74, ya + 11.43, 90)
    d.wire("R909.1", "R910.1")
    d.two("R911", 215.9, ya + 15.24, top="TAP_ATT")
    d.wire("R910.2", "R911.1", (223.52, ya + 11.43))
    d.label((223.52, ya + 11.43), "TAP_ATT", (1, 0))

    # ---------------------------------------------------------------- accessory port
    d.block(3, 15.24, 182.88, 280)
    yk = 213.36                                     # keying: TR -> Q902 -> RCA
    d.put("Q902", 45.72, yk + 12.7)
    d.wire("Q902.G", (33.02, yk + 12.7))
    d.label((33.02, yk + 12.7), "TR", (-1, 0))
    d.put("J902", 87.63, yk)
    d.wire("Q902.D", (48.26, yk), "J902.1")
    d.two("C911", 58.42, yk + 3.81, top="TX_OUT")
    d.put("D905", 71.12, yk + 3.81, 270)            # TVS at the jack: cathode on TX_OUT
    d.put("U901", 127.0, yk + 7.62, ref_at=(-10.16, 12.7, "right"), val_at=(-10.16, 15.24, "right"))  # I2C buffer
    decouple(d, "U901.VCC", ["C912"], rise=10.16, x0=144.78)
    d.wire("U901.READY", (157.48, yk + 10.16))
    d.two("R912", 157.48, yk + 6.35, top="+3V3")
    ys, yc = 208.28, 228.6                          # SDA and SCL towards the terminal
    for net_b, rp, rs, cap, net, yy in (("ACC_SDA_B", "R913", "R915", "C913", "ACC_SDA", ys),
                                        ("ACC_SCL_B", "R914", "R916", "C914", "ACC_SCL", yc)):
        d.label((175.26, yy), net_b, (-1, 0))
        d.two(rp, 180.34, yy - 3.81, top="+3V3")
        d.put(rs, 193.04, yy, 90)
        d.wire((175.26, yy), d.end(rs, "left"))
        d.wire(d.end(rs, "right"), (226.06, yy))
        d.two(cap, 210.82, yy + 3.81, top=net)
        d.label((226.06, yy), net, (1, 0))
    yf = 243.84
    d.two("F901", 193.04, yf, top="+5V", vertical=False)
    d.wire((180.34, yf), d.end("F901", "left"))
    d.power((180.34, yf), "+5V")
    d.wire(d.end("F901", "right"), (226.06, yf))
    d.two("C915", 210.82, yf + 3.81, top="ACC_5V")
    d.label((226.06, yf), "ACC_5V", (1, 0))
    d.put("D904", 256.54, 218.44, 90)               # on its side: GND straight down
    (x1, y1), (x2, y2), (x3, y3) = d.xy("D904.1"), d.xy("D904.2"), d.xy("D904.3")
    d.wire("D904.1", (x1, y1 + 5.08), (x1 - 7.62, y1 + 5.08))
    d.label((x1 - 7.62, y1 + 5.08), "ACC_SDA", (-1, 0))
    d.wire("D904.3", (x3, y3 + 5.08), (x3 + 7.62, y3 + 5.08))
    d.label((x3 + 7.62, y3 + 5.08), "ACC_SCL", (1, 0))
    d.wire("D904.2", (x2, y2 + 2.54))
    d.power((x2, y2 + 2.54), "GND")
    d.put("J903", 304.8, 218.44, mirror="x")         # pin 1 (GND) at the bottom


# --------------------------------------------------------------------------- band filters


def band_row(d, relay, x0, y0, chain, out_net, x_end):
    """Band relay on its side (rot 270): its commons 11 and 21 face left, the band side right. The filter runs to the
    right from normally open contact 14; its far end, out_net at x_end, comes back to contact 24 by label.
    chain: (kind, ref, x) with kind "s" for a series part centred at x, "p" for a shunt part standing at x."""
    d.put(relay, x0, y0, 270, ref_at=(-5.08, 19.05, "left"), val_at=(-5.08, 21.59, "left"))
    yf = d.xy(f"{relay}.14")[1]
    prev = f"{relay}.14"
    for kind, ref, x in chain:
        if kind == "s":
            d.put(ref, x, yf, 90, ref_at=(0, -5.08, None), val_at=(0, -2.54, None))
            d.wire(prev, f"{ref}.1")
            prev = f"{ref}.2"
        else:
            top = next(n for n in d._part(ref).net.values() if n != "GND")
            d.two(ref, x, yf + 3.81, top=top)
    d.wire(prev, (x_end, yf))
    d.label((x_end, yf), out_net, (1, 0))


def band_sheet(d, chains, xs=(15.24, 152.4), ys=(17.78, 96.52), width=125):
    """Four blocks, two by two (80 m, 40 m / 20 m, 10 m); chains(i, x0, y0) gives the band_row arguments."""
    for i in range(4):
        bx, by = xs[i % 2], ys[i // 2]
        y0 = d.block(i, bx, by, width) + 20.32
        x0 = bx + 25.4
        band_row(d, *chains(i, x0, y0))


def panet(d):
    d.paper = "A4"

    def chain(i, x0, y0):
        band = ("80", "40", "20", "10")[i]
        return (f"K11{i}1", x0, y0, [("p", f"C11{i}1", x0 + 22.86), ("s", f"C11{i}2", x0 + 38.1),
                                     ("s", f"L11{i}1", x0 + 63.5), ("p", f"C11{i}3", x0 + 81.28)],
                f"PA{band}_O", x0 + 93.98)
    band_sheet(d, chain)


def lowpass(d):
    def chain(i, x0, y0):
        band = ("80", "40", "20", "10")[i]
        refs = [f"C12{i}1", f"L12{i}1", f"C12{i}2", f"L12{i}2", f"C12{i}3", f"L12{i}3", f"C12{i}4"]
        xs = [x0 + 22.86 + j * 12.7 for j in range(7)]
        return (f"K12{i}1", x0, y0, [("p" if j % 2 == 0 else "s", r, x) for j, (r, x) in enumerate(zip(refs, xs))],
                f"LPF{band}_O", xs[-1] + 12.7)
    band_sheet(d, chain, xs=(15.24, 215.9), ys=(17.78, 152.4), width=185)


def bandpass(d):
    d.paper = "A4"

    def chain(i, x0, y0):
        band = ("80", "40", "20", "10")[i]
        return (f"K13{i}1", x0, y0, [("s", f"L13{i}1", x0 + 22.86), ("s", f"C13{i}1", x0 + 48.26),
                                     ("p", f"L13{i}2", x0 + 60.96), ("p", f"C13{i}2", x0 + 73.66)],
                f"BPF{band}_O", x0 + 86.36)
    band_sheet(d, chain)


# --------------------------------------------------------------------------- front
def front(d):
    d.block(0, 15.24, 17.78, 130)
    d.put("SW1001", 76.2, 66.04)
    d.wire("SW1001.A", (66.04, 63.5), (66.04, 50.8), (27.94, 50.8))
    d.label((27.94, 50.8), "ENC_A", (-1, 0))
    d.two("R1001", 50.8, 46.99, top="+3V3")
    d.two("C1001", 40.64, 54.61, top="ENC_A")
    d.wire("SW1001.B", (66.04, 68.58), (66.04, 81.28), (27.94, 81.28))
    d.label((27.94, 81.28), "ENC_B", (-1, 0))
    d.two("R1002", 50.8, 77.47, top="+3V3")
    d.two("C1002", 40.64, 85.09, top="ENC_B")
    d.wire("SW1001.C", (60.96, 66.04))
    d.power((60.96, 66.04), "GND")
    d.wire("SW1001.S1", (114.3, 63.5))
    d.label((114.3, 63.5), "ENC_SW", (1, 0))
    d.two("R1003", 99.06, 59.69, top="+3V3")
    d.wire("SW1001.S2", (86.36, 68.58), (86.36, 71.12))
    d.power((86.36, 71.12), "GND")
    for sw, yy in (("SW1002", 101.6), ("SW1003", 114.3)):
        d.put(sw, 66.04, yy)
        d.wire(f"{sw}.2", (73.66, yy), (73.66, yy + 2.54))
        d.power((73.66, yy + 2.54), "GND")
    d.put("J1001", 109.22, 104.14)

    d.block(1, 15.24, 127.0, 130)
    y = 160.02
    d.put("J1002", 25.4, y + 5.08, mirror="x")         # TN (internal electret) above the tip
    d.wire("J1002.S", (33.02, y + 7.62), (33.02, y + 10.16))
    d.power((33.02, y + 10.16), "GND")
    d.wire("J1002.R", (38.1, y + 5.08), (38.1, y + 22.86), (63.5, y + 22.86))
    d.label((63.5, y + 22.86), "PTT_N", (1, 0))
    d.two("R1012", 50.8, y + 19.05, top="+3V3")
    d.two("C1012", 45.72, y + 3.81, top="MIC_RAW")      # RF bypass at the jack
    d.two("C1013", 58.42, y + 26.67, top="PTT_N")
    d.put("C1004", 66.04, y, 90)
    d.wire("J1002.T", "C1004.1")
    d.two("R1005", 53.34, y - 3.81, top="MIC_VCC")
    d.put("R1004", 35.56, 142.24, 90)
    d.wire((25.4, 142.24), "R1004.1")
    d.power((25.4, 142.24), "+3.3VA")
    d.wire("R1004.2", (53.34, 142.24), d.end("R1005", "top"))
    d.two("C1003", 43.18, 146.05, top="MIC_VCC")
    d.put("U1001", 91.44, y + 2.54, unit=1)
    d.wire("C1004.2", "U1001.3")
    d.two("R1006", 77.47, y + 3.81, top="MIC_AC", ref_at=(-2.29, -1.27, "right"), val_at=(-2.29, 1.27, "right"))
    d.wire(d.end("R1006", "bottom"), (77.47, y + 10.16))
    d.label((77.47, y + 10.16), "VMID", (-1, 0))
    d.two("R1009", 91.44, y + 12.7, top="MIC_FB", vertical=False)
    d.wire("U1001.1", (101.6, y + 2.54), (101.6, y + 12.7), d.end("R1009", "right"))
    d.wire(d.end("R1009", "left"), (81.28, y + 12.7), (81.28, y + 5.08), "U1001.2")
    d.two("R1010", 81.28, y + 17.78, top="MIC_FB")
    d.wire((81.28, y + 12.7), d.end("R1010", "top"))
    d.two("C1006", 81.28, y + 36.83, top="MIC_FBC")
    d.wire(d.end("R1010", "bottom"), d.end("C1006", "top"))
    d.put("R1011", 116.84, y + 2.54, 90)
    d.wire((101.6, y + 2.54), "R1011.1")
    d.two("C1007", 125.73, y + 6.35, top="MIC_ADC")
    d.wire("R1011.2", (132.08, y + 2.54))
    d.label((132.08, y + 2.54), "MIC_ADC", (1, 0))
    d.two("R1007", 144.78, y - 3.81, top="+3.3VA")
    d.two("R1008", 144.78, y + 3.81, top="VMID")
    d.two("C1005", 157.48, y + 3.81, top="VMID")
    d.wire("R1008.1", (165.1, y))
    d.label((165.1, y), "VMID", (1, 0))
    yk = 200.66
    d.put("J1003", 25.4, yk, mirror="x")
    d.wire("J1003.S", (33.02, yk + 2.54), (33.02, yk + 5.08))
    d.power((33.02, yk + 5.08), "GND")
    d.wire("J1003.T", (55.88, yk - 2.54))
    d.label((55.88, yk - 2.54), "KEY_N", (1, 0))
    d.two("R1013", 45.72, yk - 6.35, top="+3V3")
    d.wire("J1003.R", (38.1, yk), (38.1, yk + 20.32), (55.88, yk + 20.32))
    d.label((55.88, yk + 20.32), "KEY2_N", (1, 0))
    d.two("R1014", 45.72, yk + 16.51, top="+3V3")
    d.two("C1014", 50.8, yk + 1.27, top="KEY_N")         # RF bypass at the jack
    d.two("C1015", 43.18, yk + 24.13, top="KEY2_N")
    d.put("MK1001", 106.68, 208.28)                    # internal electret, not fitted
    d.wire("MK1001.2", (106.68, 200.66), (99.06, 200.66))
    d.label((99.06, 200.66), "MIC_INT", (-1, 0))
    d.two("C1016", 124.46, 207.01, top="MIC_INT")
    d.wire((106.68, 200.66), (124.46, 200.66), d.end("C1016", "top"))

    d.block(2, 165.1, 17.78, 130)
    y = 60.96                       # input line = + input of the flipped buffer
    yo = y - 2.54
    d.put("R1015", 182.88, y, 90)
    d.wire((172.72, y), "R1015.1")
    d.label((172.72, y), "AUDIO_PWM", (-1, 0))
    d.put("R1016", 203.2, y, 90)
    d.wire("R1015.2", "R1016.1")
    d.two("C1009", 190.5, y + 3.81, top="AF1")
    follower(d, "U1001", 2, 228.6, yo, "6", "7")
    d.wire("R1016.2", "U1001.5")
    d.two("C1010", 210.82, y + 3.81, top="AF_FILT")
    d.put("C1011", 251.46, yo, 90)
    d.wire((238.76, yo), "C1011.1")
    d.put("R1017", 269.24, yo, 90)
    d.wire("C1011.2", "R1017.1")
    d.put("J1004", 292.1, yo + 5.08, 180)              # TN (to the loudspeaker) above the tip
    d.wire("R1017.2", "J1004.T")
    d.wire("J1004.R", (284.48, yo + 5.08), (284.48, yo))
    d.wire("J1004.S", (281.94, yo + 7.62), (281.94, yo + 10.16))
    d.power((281.94, yo + 10.16), "GND")
    d.put("U1001", 241.3, 96.52, unit=3)
    decouple(d, "U1001.V+", ["C1008"])

    # ---------------------------------------------------------------- loudspeaker amplifier
    d.block(3, 165.1, 127.0, 130)
    X, Y = 241.3, 177.8             # U1002: - input and VO1 on the row Y - 2.54, + and VO2 on Y, SHUTDOWN, BYPASS below
    yi = Y - 2.54
    d.put("U1002", X, Y, ref_at=(-3.81, 12.7, "right"), val_at=(-3.81, 15.24, "right"))
    d.label((172.72, yi), "SPK_IN", (-1, 0))
    d.two("R1018", 177.8, yi + 3.81, top="SPK_IN")
    d.put("C1017", 190.5, yi, 90)
    d.put("R1019", 208.28, yi, 90)
    d.wire((172.72, yi), "C1017.1")
    d.wire("C1017.2", "R1019.1")
    d.wire("R1019.2", "U1002.4")
    yf = 160.02                     # feedback R1020 over the top, from VO1 back to the - input
    d.put("R1020", 228.6, yf, 90)
    d.wire((215.9, yi), (215.9, yf), "R1020.1")
    d.wire("R1020.2", (259.08, yf), (259.08, yi))
    d.put("J1006", 271.78, yi)
    d.wire("U1002.5", "J1006.1")
    d.wire("U1002.8", "J1006.2")
    d.wire("U1002.2", (256.54, Y + 2.54), (256.54, Y + 5.08), (266.7, Y + 5.08))
    d.two("C1018", 261.62, Y + 8.89, top="SPK_BYP")
    d.label((266.7, Y + 5.08), "SPK_BYP", (1, 0))
    d.wire("U1002.1", (218.44, Y + 2.54))
    d.two("R1021", 218.44, Y + 6.35, top="SPK_SD")
    hang(d, ["C1019", "C1020"], 193.04, 147.32, dx=12.7)      # decoupling of VDD (+5VF)
    d.wire((185.42, 147.32), d.end("C1020", "top"))
    d.power((185.42, 147.32), "+5VF")

    # ---------------------------------------------------------------- display connector
    d.block(4, 304.8, 17.78, 100)
    d.put("J1005", 391.16, 71.12)
    yr = 50.8                       # +3V3F line along the top
    hang(d, ["C1022", "C1023"], 312.42, yr, dx=12.7)
    d.two("R1024", 337.82, yr + 3.81, top="+3V3F")
    d.wire((312.42, yr), (378.46, yr), (378.46, 55.88), "J1005.1")
    d.power((312.42, yr), "+3V3F")
    yg = 68.58                      # backlight switch
    d.put("Q1001", 345.44, yg, mirror="x")
    d.wire("Q1001.S", (347.98, yr))
    d.put("R1023", 322.58, yg, 90)
    d.wire((312.42, yg), "R1023.1")
    d.label((312.42, yg), "LCD_BL", (-1, 0))
    d.wire("R1023.2", (330.2, yg))
    d.wire((330.2, yg), "Q1001.G")
    d.label((330.2, yg), "LCD_BL_G", (0, -1))
    d.wire(d.end("R1024", "bottom"), (337.82, yg))
    d.wire("Q1001.D", "J1005.8")
    d.wire("J1005.4", (373.38, 63.5))                 # clear of the GND symbols of pins 2 and 3
    d.label((373.38, 63.5), "LCD_RST", (-1, 0))
    d.two("R1022", 322.58, 87.63, top="+3V3F")      # reset
    d.two("C1021", 322.58, 99.06, top="LCD_RST")
    d.wire(d.end("R1022", "bottom"), d.end("C1021", "top"), (335.28, 95.25))
    d.label((335.28, 95.25), "LCD_RST", (1, 0))
    # pins 10-14: capacitive touch on I2C1 (R1025/R1026 not fitted), the module's SD card held off by R1027
    d.two("R1025", 355.6, 106.68, top="I2C_SCL")
    d.two("R1026", 365.76, 106.68, top="I2C_SDA")
    d.two("R1027", 375.92, 106.68, top="+3V3F")

    # ---------------------------------------------------------------- resistive touch: I2C-SPI bridge (not fitted)
    d.block(5, 304.8, 127.0, 100)
    xu, yu = 337.82, 180.34                                         # pins 10-14 and I2C on labels
    d.put("U1003", xu, yu)
    decouple(d, "U1003.15", ["C1024"], rise=12.7, x0=345.44)        # VREFP and VDD on +3V3
    d.wire("U1003.12", (xu - 2.54, yu - 27.94), (xu, yu - 27.94))
    d.wire("U1003.A0", (xu - 15.24, yu + 5.08), (xu - 15.24, yu + 12.7))
    d.wire("U1003.A1", (xu - 15.24, yu + 7.62))
    d.wire("U1003.A2", (xu - 15.24, yu + 10.16))
    d.power((xu - 15.24, yu + 12.7), "GND")
    pull(d, "R1030", 307.34, yu + 8.89)                             # INT pull-up, the data sheet asks for one
    d.two("R1028", 370.84, yu - 2.54, top="RTP_CLK")               # series resistors towards pins 10 and 12
    d.two("R1029", 381.0, yu - 2.54, top="RTP_MOSI")
    d.put("JP1001", 360.68, yu + 25.4, 180)                         # pin 11: LCD_RST as delivered, or CS0

    d.block(6, 304.8, 220.98, 100)
    for i, h in enumerate(("H1", "H2", "H3", "H4", "H5", "H6")):
        d.put(h, 314.96 + i * 15.24, 236.22)


DRAW = {"power.kicad_sch": power, "mcu.kicad_sch": mcu, "synth.kicad_sch": synth, "codec.kicad_sch": codec,
        "receiver.kicad_sch": receiver, "hybrid.kicad_sch": hybrid, "envelope.kicad_sch": envelope,
        "pa.kicad_sch": pa, "rfout.kicad_sch": rfout, "front.kicad_sch": front, "pa_net.kicad_sch": panet,
        "lowpass.kicad_sch": lowpass, "bandpass.kicad_sch": bandpass}
