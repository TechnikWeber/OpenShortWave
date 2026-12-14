"""Simple 3D models of the parts that have no model in the KiCad library or from the maker (VRML 2.0, like
toroid3d.py).

    python3 footprints.py       # writes them together with the footprints and the toroid models

- Fuse_1812_4532Metric.wrl: the polyfuse F101, body 4.5 x 3.2 x 1.0 mm with tinned ends.
- Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm.wrl: the TCXO X301 (the option X302 on v0.1), ceramic base
  3.2 x 2.5 mm with a metal lid, 1.0 mm high.
- Oscillator_SMD_IQD_IQXT-602-4Pin_2.0x1.6mm.wrl: the 2.0 x 1.6 mm TCXO X301 of v0.1 (not used on v0.2), ceramic
  base 2.05 x 1.65 mm with a metal lid, 0.75 mm high.
- TerminalBlock_Wuerth_691214110002_1x02_P3.50mm_Horizontal.wrl and
  TerminalBlock_Wuerth_691210910004_1x04_P2.54mm_Horizontal.wrl: the low WR-TBL terminals of J102 and J1006 (series
  2141, 2 pins at 3.50 mm, 7.05 x 7.4 mm) and of the former accessory terminal (series 2109, 4 pins at 2.54 mm,
  10.56 x 6.5 mm; not used on v0.2 since 14 December 2026), both 8.5 mm high, after their datasheets (TBL): green
  body, the screw heads on top and the cable entries in front.
- RCA_SameSky_RCJ-01x_Horizontal.wrl: the RCA jack of the former keying output (not used on v0.2 since 14 December
  2026), black body 11 x 6.5 x 12 mm, tinned socket 8.3 mm.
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

Typical sizes of the packages, not of one part number, except the display, the socket and the terminals, which follow
their drawings. board.py gives the first two footprints their models, the display to J1005 and the standoffs to H3,
H5, H7 and H8 (MOUNTED3D); the others are named in their footprints (footprints.py).
"""
import math

import toroid3d as t3

FUSE = "Fuse_1812_4532Metric.wrl"
OSC = "Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm.wrl"
OSC2016 = "Oscillator_SMD_IQD_IQXT-602-4Pin_2.0x1.6mm.wrl"
RCA = "RCA_SameSky_RCJ-01x_Horizontal.wrl"
DISPLAY = "Display_MSP4021_4.0in_ST7796S.wrl"
ESW = "PinSocket_Samtec_ESW-114-23_1x14_P2.54mm_Vertical.wrl"
STANDOFF = "Standoff_M3_Hex5.5_L17mm.wrl"
# [mm] under the display, Würth 970170321. The module sits on its socket J1005 when the plastic of its header (2.5 mm)
# rests on the socket (ESW_H): 16.09 mm. The 0.91 mm left leave its pins 4.9 mm deep in the socket, inside the 3.68 to
# 6.35 mm Samtec gives for the ESW; the glass then lies 22.65 mm above the board, 3.9 mm above the tallest toroids.
STANDOFF_H = 17.0
ESW_H, ESW_TAIL, ESW_SIZE = 13.59, 4.83, (2.41, 36.07)     # Samtec ESW-114-23: body height, tails, width x length
# WR-TBL terminal blocks with the cable entry parallel to the board, after their Würth datasheets, in mm: series, pins,
# pitch, length L of the body (centred on the pins), its depth ahead of the pins (cable entry) and behind them, height,
# pins below the board, drill, screw head diameter, and the size of a cable entry
TBL = {"691214110002": ("2141", 2, 3.50, 7.05, 3.40, 4.00, 8.5, 3.7, 1.3, 2.6, 2.2),
       "691210910004": ("2109", 4, 2.54, 10.56, 3.25, 3.25, 8.5, 3.5, 1.3, 1.9, 1.5)}
TIN = (0.80, 0.80, 0.78)
FUSE_BODY = (0.36, 0.42, 0.30)          # olive, like most polyfuses
CERAMIC = (0.86, 0.84, 0.78)
LID = (0.74, 0.74, 0.76)
TBL_GREEN = (0.16, 0.50, 0.28)
DARK = (0.10, 0.10, 0.10)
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


def fuse():
    ln, w, h, cap = 4.5, 3.2, 1.0, 0.5
    body = box(-ln / 2 + cap, ln / 2 - cap, -w / 2, w / 2, 0.0, h)
    ends = t3.merge([box(-ln / 2, -ln / 2 + cap, -w / 2 - 0.02, w / 2 + 0.02, 0.0, h + 0.02),
                     box(ln / 2 - cap, ln / 2, -w / 2 - 0.02, w / 2 + 0.02, 0.0, h + 0.02)])
    return ["#VRML V2.0 utf8\n", "# polyfuse 1812 (hardware/tools/schgen/parts3d.py)\n",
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


def rca():
    """Footprint origin at the leg row. VRML y points up the footprint: the body spans y -1.25..5.25, the socket
    (footprint -y, over the board edge) reaches y = 13.25, its axis 6.6 mm above the board."""
    body = box(-5.5, 5.5, -1.25, 5.25, 0.0, 12.0)
    zc = 6.6
    # revolve() turns a profile (radius, y) about the y axis through z = zc
    shell = t3.revolve([(3.1, 5.25), (4.15, 5.25), (4.15, 13.25), (3.1, 13.25)], zc)
    insert = t3.revolve([(1.0, 5.25), (3.1, 5.25), (3.1, 13.0), (1.0, 13.0)], zc)
    pin = t3.revolve([(0.0, 5.25), (1.0, 5.25), (1.0, 12.5), (0.0, 12.5)], zc, 24)
    legs = t3.merge([box(x - 0.2, x + 0.2, -1.2, 1.2, -3.5, 0.5) for x in (-5.0, 5.0)] +
                    [box(-0.65, 0.65, 4.35, 4.65, -3.5, 0.5), box(-0.4, 0.4, -0.4, 0.4, -3.5, 0.5)])
    return ["#VRML V2.0 utf8\n", "# RCA jack RCJ-01x (hardware/tools/schgen/parts3d.py)\n",
            t3.shape(*body, DARK, spec=0.1, shine=0.2), t3.shape(*shell, METAL, spec=0.6, shine=0.6),
            t3.shape(*insert, DARK, spec=0.1, shine=0.1), t3.shape(*pin, METAL, spec=0.6, shine=0.6),
            t3.shape(*legs, TIN, spec=0.5, shine=0.5)]


def display():
    """Origin at pin 1 of the header, on the back of the module's board; VRML y points up the footprint, towards the
    long edge at pin 1. board.py lifts it by STANDOFF_H onto the standoffs."""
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
            t3.shape(*lbox(*LCM_AA, skin, z_top), SCREEN, spec=0.5, shine=0.8),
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


def write():
    t3.DIR3D.mkdir(parents=True, exist_ok=True)
    models = ((FUSE, fuse()), (OSC, oscillator()), (OSC2016, oscillator2016()), (RCA, rca()), (DISPLAY, display()),
              (ESW, socket_esw()), (STANDOFF, standoff()), *((tbl_name(o) + ".wrl", terminal(o)) for o in TBL))
    for name, parts in models:
        (t3.DIR3D / name).write_text("".join(parts), encoding="utf-8", newline="\n")
    return [name for name, _ in models]


if __name__ == "__main__":
    print(write())
