"""Simple 3D models of the parts that have no model in the KiCad library or from the maker (VRML 2.0, like
toroid3d.py).

    python3 footprints.py       # writes them together with the footprints and the toroid models

- Fuse_2920_7451Metric.wrl: the polyfuse F101 of the 25 W board (2920 size, Littelfuse 2920L500/16MR), body 7.4 x 5.1 x 0.9 mm
  with tinned ends; Fuse_1812_4532Metric.wrl: that of the 5 W board, 4.5 x 3.2 x 1.0 mm.
- EPC2052.wrl: the GaN transistor of the PA stages (v0.3), a die of 1.5 x 1.5 mm, 0.685 mm high, on its nine solder
  bumps (EPC data sheet), the bumps at the pads of footprints.epc2052().
- Texas_DSBGA-6_0.855x1.255mm_Layout2x3_P0.4mm.wrl: the gate driver LMG1020 (YFF, TI data sheet: 0.855 x 1.255 mm,
  0.625 mm high) on its six balls; KiCad has no model for this footprint.
- Heatsink_Fischer_SK04_37.5mm.wrl: the heat sink of the PA, Fischer Elektronik SK 04 cut to 37.5 mm, black anodised,
  after the profile drawing of the Fischer catalogue: base 97 x 4 mm, ten fins up to 25 mm, five on each side of a
  36 mm wide middle, about 2.2 mm thick at the base and 1.2 mm at the top. It rests SINK_Z above the board on the
  spacers MP801-MP805.
- Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm.wrl: the TCXO X301 (the option X302 on v0.1), ceramic base
  3.2 x 2.5 mm with a metal lid, 1.0 mm high.
- Oscillator_SMD_IQD_IQXT-602-4Pin_2.0x1.6mm.wrl: the 2.0 x 1.6 mm TCXO X301 of v0.1 (not used on v0.2), ceramic
  base 2.05 x 1.65 mm with a metal lid, 0.75 mm high.
- TerminalBlock_Wuerth_691214110002_1x02_P3.50mm_Horizontal.wrl: the low WR-TBL terminals of J102 and J1006
  (series 2141, 2 pins at 3.50 mm, 7.05 x 7.4 mm, 8.5 mm high), after their datasheet (TBL): green body, the screw
  heads on top and the cable entries in front.
- Display_MSP4021_4.0in_ST7796S.wrl: the 4" display module MSP4021 as it stands on its socket J1005, after its LCM
  outline (LCDwiki, 26 April 2024): red board 108.04 x 61.74 x 1.6 mm, the LCD with the resistive touch on top
  (5.65 mm over all), its active area 83.52 x 55.68 mm a shade lighter than the black border, an M3 pan-head screw
  in each hole, and on the back the 14-pin header (2.5 mm plastic, pins 11.17 mm long) and the SD card slot, at
  3.0 mm the tallest part there.
- PinSocket_Samtec_ESW-114-23_1x14_P2.54mm_Vertical.wrl: the elevated socket strip J1005 for the display (Samtec
  ESW-114-23, print ESW-1XX-XX-X-X-XX-XX-MKT rev. BL): black body 36.07 x 2.41 mm, 13.59 mm high, its tails 4.83 mm
  long.
- Standoff_M3_Hex5.5_L17mm.wrl: an M3 hex standoff, female at both ends, 5.5 mm across flats, 17 mm long
  (STANDOFF_H; Würth WA-SSTII 970170321, steel with a gloss zinc finish), at each of the four holes of the display.

speaker() gives the loudspeaker of the case (case.py) to case3d.py; no footprint has it.

Typical sizes of the packages, not of one part number, except the loudspeaker, the display, the socket, the terminals,
the dies and the heat sink, which follow their drawings. board.py gives the fuses, the TCXO and the LMG1020 their models,
the display to J1005 and the standoffs to H3, H5, H7 and H8 (MOUNTED3D); the others are named in their footprints
(footprints.py).
"""
import math

import toroid3d as t3

FUSE, FUSE_1812 = "Fuse_2920_7451Metric.wrl", "Fuse_1812_4532Metric.wrl"
EPC2052 = "EPC2052.wrl"
LMG1020 = "Texas_DSBGA-6_0.855x1.255mm_Layout2x3_P0.4mm.wrl"
SK04 = "Heatsink_Fischer_SK04_37.5mm.wrl"
SINK_Z = 1.0                # the base of the heat sink above the board: the height of the spacers WA-SMST [mm]
# SK 04 (Fischer catalogue, profile drawing): width, length as cut, base, height over all [mm], and the fins: centre
# from the left edge, thickness at the base and at the top
SK04_SIZE = (97.0, 37.5, 4.0, 25.0)
SK04_FINS = [(1.2, 2.4, 1.4), (8.7, 2.2, 1.2), (15.5, 2.2, 1.2), (22.5, 2.2, 1.2), (29.6, 2.2, 1.2),
             (67.5, 2.2, 1.2), (74.5, 2.2, 1.2), (81.5, 2.2, 1.2), (88.5, 2.2, 1.2), (95.8, 2.4, 1.4)]
OSC = "Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm.wrl"
OSC2016 = "Oscillator_SMD_IQD_IQXT-602-4Pin_2.0x1.6mm.wrl"
DISPLAY = "Display_MSP4021_4.0in_ST7796S.wrl"
ESW = "PinSocket_Samtec_ESW-114-23_1x14_P2.54mm_Vertical.wrl"
STANDOFF = "Standoff_M3_Hex5.5_L17mm.wrl"
# [mm] under the display, Würth 970170321. The module sits on its socket J1005 when the plastic of its header (2.5 mm)
# rests on the socket (ESW_H): 16.09 mm. The 0.91 mm left leave its pins 4.9 mm deep in the socket, inside the 3.68 to
# 6.35 mm Samtec gives for the ESW; the glass then lies 22.65 mm above the board, 3.9 mm above the tallest toroids.
STANDOFF_H = 17.0
# the loudspeakers for the cases, Visaton, 8 ohms (data sheets): diameter, thickness of the rim, depth over all, width of
# the square magnet [mm]
SPEAKERS = {"K 50 WP": (50.0, 2.5, 18.0, 31.5), "K 64 WP": (64.0, 3.0, 19.3, 31.0)}
ESW_H, ESW_TAIL, ESW_SIZE = 13.59, 4.83, (2.41, 36.07)     # Samtec ESW-114-23: body height, tails, width x length
# WR-TBL terminal blocks with the cable entry parallel to the board, after their Würth datasheets, in mm: series, pins,
# pitch, length L of the body (centred on the pins), its depth ahead of the pins (cable entry) and behind them, height,
# pins below the board, drill, screw head diameter, and the size of a cable entry
TBL = {"691214110002": ("2141", 2, 3.50, 7.05, 3.40, 4.00, 8.5, 3.7, 1.3, 2.6, 2.2)}
TIN = (0.80, 0.80, 0.78)
FUSE_BODY = (0.36, 0.42, 0.30)          # olive, like most polyfuses
ANODISED = (0.07, 0.07, 0.08)           # black anodised aluminium
DIE = (0.16, 0.16, 0.18)                # the back of a bare die
SOLDER = (0.75, 0.75, 0.76)
CERAMIC = (0.86, 0.84, 0.78)
LID = (0.74, 0.74, 0.76)
TBL_GREEN = (0.16, 0.50, 0.28)
DARK = (0.10, 0.10, 0.10)
CONE = (0.20, 0.20, 0.21)   # of the loudspeaker
METAL = (0.78, 0.78, 0.80)
RED_PCB = (0.62, 0.08, 0.07)            # the common red display modules
BACKLIGHT = (0.84, 0.84, 0.84)
GLASS = (0.03, 0.03, 0.035)
SCREEN = (0.08, 0.10, 0.15)
GOLD = (0.83, 0.68, 0.30)
ZINC = (0.74, 0.76, 0.80)                # gloss zinc on steel
STEEL = (0.56, 0.57, 0.60)

# The MSP4021 after its LCM outline, in mm. Frame of the module: x along its long edge from the short edge with the
# 14-pin header, y along its short edge from the long edge at pin 1, z up from the back of its board. Outlines as
# (x0, x1, y0, y1); the drawing gives their sizes and the gaps to the far short edge and to the long edges.
LCM = (108.04, 61.74, 1.60)                         # board: length, width, thickness
LCM_PIN1 = (2.00, 14.36)                            # pin 1 of the header; pins 2-14 follow towards +y
LCM_HOLES = [(3.00, 3.42), (105.04, 3.42), (3.00, 58.32), (105.04, 58.32)]
LCM_BL = (6.72, 101.29, 0.43, 61.31)                # LCD with backlight 94.57 x 60.88, 6.75 from the far edge
LCM_RTP = (7.22, 101.09, 0.63, 61.11)               # touch panel 93.87 x 60.48, 6.95 from the far edge
LCM_AA = (15.12, 98.64, 3.03, 58.71)                # active area 83.52 x 55.68, 9.40 from the far edge
LCM_SD = (51.24, 80.44, 4.23, 23.29)                # SD card slot on the back: 4.23 from the long edge, the rest
#                                                     scaled from the drawing
LCM_TAPE, LCM_LCD, LCM_RTP_LCD = 0.50, 2.50, 3.55   # thickness of the tape under the LCD, the LCD, LCD and touch
LCM_HEADER = (2.50, 8.34, 11.17)                    # its plastic, its pins below the board, their length
LCM_BACK = 3.00                                     # the tallest part on the back


def box(x0, x1, y0, y1, z0, z1):
    """Cuboid [mm]: vertices and outward quads."""
    v = [(x, y, z) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]
    faces = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    return v, faces


def lathe(cx, cy, prof, n=32):
    """Upright solid of revolution about the axis through (cx, cy): prof [(r, z), ...] runs up its outside from the
    rim of its flat bottom to the rim of its flat top. n = 6 makes a hexagonal prism, its flats parallel to x."""
    m = len(prof)
    ring = [(math.cos(2 * math.pi * j / n), math.sin(2 * math.pi * j / n)) for j in range(n)]
    v = [(cx + r * c, cy + r * s, z) for r, z in prof for c, s in ring] + [(cx, cy, prof[0][1]), (cx, cy, prof[-1][1])]
    faces = [(i * n + j, i * n + (j + 1) % n, (i + 1) * n + (j + 1) % n, (i + 1) * n + j)
             for i in range(m - 1) for j in range(n)]
    faces += [(m * n, (j + 1) % n, j) for j in range(n)]                                    # bottom
    faces += [(m * n + 1, (m - 1) * n + j, (m - 1) * n + (j + 1) % n) for j in range(n)]    # top
    return v, faces


def fuse(size, ln, w, h, cap):
    """Polyfuse: length, width and height of the body, the length of its ends."""
    body = box(-ln / 2 + cap, ln / 2 - cap, -w / 2, w / 2, 0.0, h)
    ends = t3.merge([box(-ln / 2, -ln / 2 + cap, -w / 2 - 0.02, w / 2 + 0.02, 0.0, h + 0.02),
                     box(ln / 2 - cap, ln / 2, -w / 2 - 0.02, w / 2 + 0.02, 0.0, h + 0.02)])
    return ["#VRML V2.0 utf8\n", f"# polyfuse {size} (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*body, FUSE_BODY, spec=0.1, shine=0.2), t3.shape(*ends, TIN, spec=0.5, shine=0.5)]


def oscillator():
    ln, w, base, h, rim = 3.2, 2.5, 0.35, 1.0, 0.15
    pads = t3.merge([box(sx * 1.05 - 0.45, sx * 1.05 + 0.45, sy * 0.825 - 0.35, sy * 0.825 + 0.35, 0.0, 0.03)
                     for sx in (-1, 1) for sy in (-1, 1)])
    return ["#VRML V2.0 utf8\n", "# TCXO 3.2 x 2.5 mm (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*box(-ln / 2, ln / 2, -w / 2, w / 2, 0.03, base), CERAMIC, spec=0.1, shine=0.2),
            t3.shape(*box(-ln / 2 + rim, ln / 2 - rim, -w / 2 + rim, w / 2 - rim, base, h), LID, spec=0.6, shine=0.6),
            t3.shape(*pads, TIN, spec=0.5, shine=0.5)]


def oscillator2016():
    """IQD IQXT-602: terminals 0.43 x 0.63 mm in the corners, 1.20 and 0.40 mm apart."""
    ln, w, base, h, rim = 2.05, 1.65, 0.3, 0.75, 0.12
    pads = t3.merge([box(sx * 0.815 - 0.215, sx * 0.815 + 0.215, sy * 0.515 - 0.315, sy * 0.515 + 0.315, 0.0, 0.03)
                     for sx in (-1, 1) for sy in (-1, 1)])
    return ["#VRML V2.0 utf8\n", "# TCXO 2.0 x 1.6 mm (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*box(-ln / 2, ln / 2, -w / 2, w / 2, 0.03, base), CERAMIC, spec=0.1, shine=0.2),
            t3.shape(*box(-ln / 2 + rim, ln / 2 - rim, -w / 2 + rim, w / 2 - rim, base, h), LID, spec=0.6, shine=0.6),
            t3.shape(*pads, TIN, spec=0.5, shine=0.5)]


def die(name, size, height, bumps, bump, stand):
    """A bare die of size (x, y) and height on its solder bumps at the footprint positions bumps (footprint y points
    down, VRML y up), bump wide and stand high."""
    w, ln = size
    balls = t3.merge([box(x - bump / 2, x + bump / 2, -y - bump / 2, -y + bump / 2, 0.0, stand + 0.02)
                      for x, y in bumps])
    return ["#VRML V2.0 utf8\n", f"# {name} (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*box(-w / 2, w / 2, -ln / 2, ln / 2, stand, height), DIE, spec=0.4, shine=0.5),
            t3.shape(*balls, SOLDER, spec=0.5, shine=0.5)]


def epc2052():
    pads = [(x, y) for x in (-0.5, 0.0, 0.5) for y in (-0.45, 0.0, 0.45)]
    return die("EPC2052, 1.5 x 1.5 mm, nine bumps", (1.5, 1.5), 0.685, pads, 0.22, 0.12)


def lmg1020():
    balls = [(x, y) for x in (-0.2, 0.2) for y in (-0.4, 0.0, 0.4)]
    return die("LMG1020 DSBGA-6 (YFF), 0.855 x 1.255 mm", (0.855, 1.255), 0.625, balls, 0.22, 0.18)


def heatsink():
    """SK 04 with the origin at the middle of its base, the fins along y (its length) and up; the base SINK_Z above
    the board."""
    w, ln, base, h = SK04_SIZE
    z0 = SINK_Z
    parts = [box(-w / 2, w / 2, -ln / 2, ln / 2, z0, z0 + base)]
    for xc, t0, t1 in SK04_FINS:                        # each fin a prism with a trapezoid section, base to top
        x = xc - w / 2
        v = [(x + sx * t / 2, y, z) for z, t in ((z0 + base, t0), (z0 + h, t1)) for y in (-ln / 2, ln / 2)
             for sx in (-1, 1)]
        parts.append((v, [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]))
    return ["#VRML V2.0 utf8\n", "# Fischer Elektronik SK 04, 37.5 mm, black anodised (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*t3.merge(parts), ANODISED, spec=0.25, shine=0.3)]


def tbl_name(order):
    """Name of the footprint and of the model of a WR-TBL terminal of TBL."""
    _, pins, pitch = TBL[order][:3]
    return f"TerminalBlock_Wuerth_{order}_1x{pins:02d}_P{pitch:.2f}mm_Horizontal"


def terminal(order):
    """WR-TBL terminal of TBL. Pins along x from 0 (footprint origin at pin 1). VRML y points up the footprint, so the
    cable entry (footprint -y) lies at +y here."""
    _, pins, pitch, length, front, back, h, below, _, head, entry = TBL[order]
    x0 = ((pins - 1) * pitch - length) / 2
    x1 = x0 + length
    v, f = t3.revolve([(0.0, 0.0), (head / 2, 0.0), (head / 2, 0.3), (0.0, 0.3)], 0.0, 24)   # disc, axis along y
    yc = (front - back) / 2                             # the screws sit over the middle of the body
    # screw heads in the top of the body, flush with it (h is the height of the drawing): the disc turned upright
    heads = [([(x + i * pitch, z + yc, h + 0.01 - y) for x, y, z in v], f) for i in range(pins)]
    slots = t3.merge([box(i * pitch - head * 0.4, i * pitch + head * 0.4, yc - 0.15, yc + 0.15, h + 0.01, h + 0.04)
                      for i in range(pins)])
    entries = t3.merge([box(i * pitch - entry / 2, i * pitch + entry / 2, front, front + 0.05, 1.5, 1.5 + entry)
                        for i in range(pins)])
    legs = t3.merge([box(i * pitch - 0.45, i * pitch + 0.45, -0.25, 0.25, -below, 0.0) for i in range(pins)])
    return ["#VRML V2.0 utf8\n", f"# WR-TBL {order}, {pins} pins (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*box(x0, x1, -back, front, 0.0, h), TBL_GREEN, spec=0.1, shine=0.2),
            t3.shape(*t3.merge(heads), METAL, spec=0.6, shine=0.5), t3.shape(*slots, DARK, spec=0.1, shine=0.1),
            t3.shape(*entries, DARK, spec=0.1, shine=0.1), t3.shape(*legs, TIN, spec=0.5, shine=0.5)]


def socket_esw():
    """Samtec ESW-114-23: pin 1 at the origin, the row towards footprint +y (VRML -y) like the KiCad pin sockets, so
    the display model, which has its origin at pin 1 of its header, stands on it."""
    w, ln = ESW_SIZE
    over = (ln - 14 * 2.54) / 2 + 1.27                 # body beyond the outer pins
    body = box(-w / 2, w / 2, -13 * 2.54 - over, over, 0.0, ESW_H)
    holes = t3.merge([box(-0.5, 0.5, -i * 2.54 - 0.5, -i * 2.54 + 0.5, ESW_H, ESW_H + 0.03) for i in range(14)])
    tails = t3.merge([box(-0.205, 0.205, -i * 2.54 - 0.395, -i * 2.54 + 0.395, -ESW_TAIL, 0.0) for i in range(14)])
    return ["#VRML V2.0 utf8\n", "# Samtec ESW-114-23 elevated socket strip (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*body, DARK, spec=0.1, shine=0.2), t3.shape(*holes, (0.02, 0.02, 0.02), spec=0.0, shine=0.0),
            t3.shape(*tails, GOLD, spec=0.6, shine=0.5)]


def display(key=False):
    """Origin at pin 1 of the header, on the back of the module's board; VRML y points up the footprint, towards the
    long edge at pin 1. board.py lifts it by STANDOFF_H onto the standoffs. key: the active area pure green and
    without highlights, for render3d.py, which finds the screen in its image by that."""
    px, py = LCM_PIN1

    def lbox(x0, x1, y0, y1, z0, z1):                   # a box in the frame of the module
        return box(x0 - px, x1 - px, py - y1, py - y0, z0, z1)

    th = LCM[2]
    z_lcd, z_top = th + LCM_TAPE + LCM_LCD, th + LCM_TAPE + LCM_RTP_LCD
    skin = z_top - 0.05                                 # the face of the touch panel: black border, active area
    t0, t1, s0, s1 = LCM_RTP
    a0, a1, b0, b1 = LCM_AA
    border = t3.merge([lbox(t0, a0, s0, s1, skin, z_top), lbox(a1, t1, s0, s1, skin, z_top),
                       lbox(a0, a1, s0, b0, skin, z_top), lbox(a0, a1, b1, s1, skin, z_top)])
    # M3 pan head (ISO 7045): 5.6 mm across, 2.4 mm high, with its cross
    heads = t3.merge([lathe(hx - px, py - hy, [(2.8, th), (2.8, th + 1.5), (2.6, th + 2.0), (2.1, th + 2.3),
                                               (1.4, th + 2.4)]) for hx, hy in LCM_HOLES])
    cross = t3.merge([lbox(hx - w, hx + w, hy - d, hy + d, th + 2.4, th + 2.45)
                      for hx, hy in LCM_HOLES for w, d in ((1.2, 0.3), (0.3, 1.2))])
    plastic, below, length = LCM_HEADER
    pins = t3.merge([box(-0.32, 0.32, -i * 2.54 - 0.32, -i * 2.54 + 0.32, -below, length - below) for i in range(14)])
    return ["#VRML V2.0 utf8\n", "# 4\" display module MSP4021 on its header (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*lbox(0.0, LCM[0], 0.0, LCM[1], 0.0, th), RED_PCB, spec=0.2, shine=0.3),
            t3.shape(*lbox(*LCM_BL, th, z_lcd - 0.6), BACKLIGHT, spec=0.3, shine=0.3),
            t3.shape(*t3.merge([lbox(*LCM_BL, z_lcd - 0.6, z_lcd), lbox(*LCM_RTP, z_lcd, skin), border]), GLASS,
                     spec=0.5, shine=0.8),
            t3.shape(*lbox(*LCM_AA, skin, z_top), (0.0, 1.0, 0.0) if key else SCREEN, spec=0.0 if key else 0.5,
                     shine=0.0 if key else 0.8),
            t3.shape(*heads, STEEL, spec=0.4, shine=0.5), t3.shape(*cross, DARK, spec=0.1, shine=0.1),
            t3.shape(*box(-1.27, 1.27, -13 * 2.54 - 1.27, 1.27, -plastic, 0.0), DARK, spec=0.1, shine=0.2),
            t3.shape(*pins, GOLD, spec=0.6, shine=0.5),
            t3.shape(*lbox(*LCM_SD, -LCM_BACK, 0.0), METAL, spec=0.5, shine=0.5)]


def standoff():
    """M3 hex standoff of zinc-plated steel, female at both ends: 5.5 mm across flats, STANDOFF_H long, its flats
    parallel to x; the thread shows on its top when the display is left out."""
    r = 5.5 / math.sqrt(3)                              # corner radius of the hexagon
    return ["#VRML V2.0 utf8\n", f"# M3 hex standoff 5.5 mm, {STANDOFF_H:g} mm long (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*lathe(0.0, 0.0, [(r, 0.0), (r, STANDOFF_H)], 6), ZINC, spec=0.5, shine=0.5),
            t3.shape(*lathe(0.0, 0.0, [(1.25, STANDOFF_H), (1.25, STANDOFF_H + 0.05)], 24), DARK, spec=0.1, shine=0.1)]


def speaker(kind):
    """The loudspeaker of SPEAKERS that hangs in the lid of the case, as (points, faces, colour) of each of its bodies:
    the origin in the middle of its front, which looks up."""
    size, rim, deep, magnet = SPEAKERS[kind]
    m = magnet / 2
    return [(*lathe(0.0, 0.0, [(size / 2 - 6.0, -rim - 5.5), (size / 2 - 2.5, -rim), (size / 2, -rim), (size / 2, -0.4)],
                    72), METAL),
            (*lathe(0.0, 0.0, [(size / 2, -0.4), (size / 2, 0.0)], 72), DARK),
            (*lathe(0.0, 0.0, [(size / 2 - 4.0, 0.0), (size / 2 - 5.0, 0.1)], 72), CONE),
            (*lathe(0.0, 0.0, [(size / 6, 0.1), (size / 7, 0.4)], 48), DARK),
            (*box(-m, m, -m, m, -deep, -rim - 5.5), STEEL)]


def write():
    t3.DIR3D.mkdir(parents=True, exist_ok=True)
    models = ((FUSE, fuse("2920", 7.4, 5.1, 0.9, 0.8)), (FUSE_1812, fuse("1812", 4.5, 3.2, 1.0, 0.5)), (OSC, oscillator()), (OSC2016, oscillator2016()), (DISPLAY, display()),
              (ESW, socket_esw()), (STANDOFF, standoff()), (EPC2052, epc2052()), (LMG1020, lmg1020()),
              (SK04, heatsink()), *((tbl_name(o) + ".wrl", terminal(o)) for o in TBL))
    for name, parts in models:
        (t3.DIR3D / name).write_text("".join(parts), encoding="utf-8", newline="\n")
    return [name for name, _ in models]


if __name__ == "__main__":
    print(write())
