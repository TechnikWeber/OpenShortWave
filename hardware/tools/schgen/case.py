"""The case of a board for a 3D printer: a bottom, a lid, two buttons and a knob (hardware/CASE.md explains it).

    .venv/bin/python hardware/tools/schgen/case.py --board 25w           # or 5w: writes hardware/osw-25w/case
    .venv/bin/python hardware/tools/schgen/case.py --board 25w --check   # only looks at the files there: closed meshes,
                                                                         # what overhangs in the print, and the room
                                                                         # to every part of the board

It takes the outline, the holes and the places of the jacks, the display, the encoder and the buttons from the board
file, so the case follows the board; the loudspeaker, the slots, the screws and the texts of each case are CASE in the
layout.py of the board. occt.py builds the solids (needs DRAWEXE of Open CASCADE); --check needs numpy, and the models
of the board that export3d.py writes to web/3d/models.

In hardware/osw-25w/case:

- one STL file for each printed part, lying as it is printed, without supports: osw-25w-case-bottom.stl, -lid.stl,
  -button.stl (two of them) and -knob.stl, which sits on the shaft of the encoder, sunk into the lid and flush with it;
- optional-raised-knob: for a knob that stands on the lid instead, a high one or a low one: a lid with a small opening,
  the coupler between the shaft of the encoder and the knob, and a ring that makes the opening of the other lid small;
- optional-halves: the bottom and the lid in two halves each (-bottom-left.stl and so on), for a printer whose bed is
  too short for them;
- osw-25w-case.step, all parts in their places, for a CAD program;
- README.md, the list of these files; case.json, which tells export3d.py and render3d.py the names, the colours and the
  places of the parts.

All numbers are in mm in the frame of the board: x to the right from its rear left corner, y towards its front edge, z
up from its underside. The bottom is a tray: a floor with a boss under every hole of the board, a rim that guides the
walls of the lid, and a tongue under each jack that sticks out of the board. The lid has the four walls and comes down
from above over the board, the jacks and the display.
"""
import hashlib
import json
import math
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).parent))
import boards                                                       # noqa: E402
import case3d                                                       # noqa: E402
import kisch as k                                                   # noqa: E402
import parts3d                                                      # noqa: E402

BOARD = boards.this()
L = BOARD.part("layout")
C = L.CASE
W, H, RAD = L.W, L.H, L.RAD
OUT = BOARD.prj / "case"
NAME = f"osw-{BOARD.name}-case"
WEB = boards.HW.parent / "web" / "3d" / "models" / BOARD.name

# ------------------------------------------------------------------------------------------- heights and walls [mm]
PCB = 1.6                       # thickness of the board: its upper side
UNDER = 8.0                     # from the floor to the board: the screws from below, the solder joints, the inserts
FLOOR, TOP, WALL = 3.0, 3.6, 2.4        # the walls are six lines of a 0.4 mm nozzle; the top ends 0.65 mm above the
#                                         shaft of the encoder, so that a knob flush with it still covers the shaft
GAP = 1.0                       # between the edge of the board and the walls
GLASS_AIR = 1.0                 # between the glass of the display and the lid: the lid must not press on the touch
GLASS = PCB + parts3d.STANDOFF_H + sum(parts3d.LCM[2:]) + parts3d.LCM_TAPE + parts3d.LCM_RTP_LCD
Z_FLOOR, Z_BASE = -UNDER, -UNDER - FLOOR
Z_IN = round(GLASS + GLASS_AIR, 3)      # the inner face of the lid
Z_TOP = Z_IN + TOP
EDGE = 1.5                      # the chamfer round the top of the lid, and inside where the walls meet it
FIT = 0.25                      # play on each side between parts that slide into each other
RIM = 1.6                       # the rim on the floor inside the walls of the lid
OUTER, ROOM = GAP + WALL, GAP   # offsets of the outer and the inner face of the walls from the edge of the board

# ------------------------------------------------------------------------------------------------ what is screwed [mm]
INSERT = 2.0                    # radius of the hole for a heat-set insert M3 (4.6 mm wide outside, 5.7 mm long)
INSERT_DEEP = 7.0
BOSS = 3.5                      # radius of a boss: the board gives it 7 mm (hardware/osw-25w/README.md)
REST = (5.0, 3.5, 3.4)          # under the display's holes: a ring round the screw head: outer and inner radius, depth
SCREW_Z = -3.9                  # the screws through the walls of the lid into the blocks on the floor
BLOCK = (10.0, 9.0)             # such a block: width and depth
CLEAR, HEAD = 1.7, 3.2          # radius of the hole for an M3 screw and of its countersunk head (1.5 mm deep)
SNAP = (14.0, -4.4)             # the ridges at the front edge that hold the lid there: length and height

# ------------------------------------------------------------------------------------------------ display and controls
LIP = (0.8, 0.6)                # the opening round the active area: how much wider, and its upright edge
BEVEL = 1.0                     # the wedge round the opening: how far it runs out for each mm it rises (45°)
SWITCH = (3.25, 2.25, 5.9)      # the middle of a push button from its pin 1, and its top
CAP, CAP_R, CAP_UP = (8.0, 9.0), 2.0, 2.0       # a button: width and depth, its corners, how far it stands out
CAP_AT = (1.0, 4.9)             # it sits this much further right and forward than the switch: room for the knob
FOOT = 2.2                      # thickness of its foot, which reaches back onto the switch
GUIDE = 1.6                     # wall round the guides of the buttons
RESET = (2.25, 3.6)             # the holes to the buttons RESET and BOOTSEL: inner and outer radius of their tubes
BOOTSEL = (5.41, 10.63, 7.7)    # the button of the Pico 2: its middle from pin 1 (data sheet, figure 3), and its top
SHAFT = (3.0, 1.5, 18.25, 28.2) # shaft of the encoder: radius, its flat from the axis, where the flat starts, its top;
#                                 the bushing under it ends at 15.2, and the shaft goes down by 0.5 when it is pressed
KNOB = (17.0, 16.25, 1.25)      # the knob, its top flush with the lid: radius, its underside, the room round it
KNOB_FOOT = (15.0, 21.25)       # it is narrower up to here: beside the board of the display
WELL = (1.6, 22.0, 0.6)         # its opening in the lid: a collar inside, how thick and down to where; the chamfer
WELL_AIR = 3.0                  # from the opening to the slots, whose ends make a bow round it
DIMPLE = (9.4, 6.0, 2.4)        # the hollow for the finger: distance from the axis, radius and depth
RAISED_KNOB = (18.0, 13.0, 8.0, 1.0)    # the two knobs that stand on the lid: radius, their heights, the gap under them
RAISED_DIMPLE = (10.4, 6.0, 2.4)
RING = (0.15, 5.0)              # the ring that makes the opening small for them: its play, its height
SHAFT_HOLE = 6.0                # radius of the hole in the ring
HEX = 9.0                       # the coupler between the shaft and such a knob: a hexagon, across flats
HEX_DEEP = 6.0                  # how far it reaches into the knob

# --------------------------------------------------------------------------------------------------- jacks and openings
FRONT_JACK = (4.1, 3.5, 5.6, 1.1)       # height of the axis; radius round the collar (6 mm); the recess for the plug:
#                                         radius and depth, down to the end of the collar
FRONT_TONGUE, BNC_TONGUE = 12.0, 16.0   # width of the tongues of the bottom that close the walls under the jacks
BNC = (7.0, 5.4)                # height of the axis, radius round the tube (9.7 mm)
DC = (8.0, 6.0)                 # height of the axis; the plug goes through the wall into the jack behind it
VIN = (1.75, 8.0, 2.0, 6.6, 0.8)        # the terminal J102: its middle from pin 1; width, bottom and top of the
#                                         opening; the skin that closes it, to be cut out
USB = (-8.89, 13.0, 9.0, 6.4)   # the USB jack of the Pico: its middle from pin 1 of the Pico; width, height and middle
#                                 of the opening, for the body of the plug
MIC = (0.95, 8.0, 3.0, 0.8)     # the holes for the electret microphone MK1001: the middle of its capsule from pin 1; their
#                                 middle above the board's underside, just over the capsule; their distance and radius
SINK_AIR = 1.5                  # round the heat sink
GUARD = (1.0, 0.5, 2.0)         # the wall in the wide gap between its fins, so that no finger reaches the chokes
#                                 behind it: room to the fins and the base, how far behind the rear edge it begins,
#                                 thickness
ACC = (0.8, 1.0, 0.6)           # the accessory port on the bottom of the board: room round its header; the groove in
#                                 the floor along which the opening is cut out, its width and what is left under it
HEADER = (-3.16, 5.94, -15.3, 5.1)      # the body of that header from its pin 1, along the short and the long side
ENGRAVED = 0.6                  # depth of the letters
FOOT_AT = (6.25, 0.8)           # the recesses for rubber feet of 12 mm: radius and depth

# --------------------------------------------------------------------------------------------------------------- slots
SLOT, PITCH = 2.4, 5.0          # of the ventilation, and from one to the next
GRILLE = 4.6                    # the same for the loudspeaker

# ----------------------------------------------------------------------------------------------------------- in halves
HALVES, RAISED = "optional-halves", "optional-raised-knob"      # the folders of what is optional
SPLIT_LID, SPLIT_BOTTOM = 115.0, 144.0          # where the lid and the bottom are cut for a short bed
FLANGE = (4.0, 10.0, 6.0)       # the flanges inside that screw the halves together, each 4 mm thick: their height in
#                                 the lid and on the floor; M3 x 10 with a nut in a pocket
LUG = (4.0, 10.2, 4.6)          # the opening for the knob takes the lid's flange away at the front; the last screw sits
#                                 in a lug at the front wall, under the knob: how far from the wall, its height, the
#                                 plastic round it
SEAM = 0.5                      # depth of the groove along the seam outside
CONE = (2.2, 1.6, 0.2)          # two cones on the left flange centre the right one: radius, height, play

COLOURS = {"bottom": (0.20, 0.22, 0.25), "lid": (0.60, 0.63, 0.65), "button": (0.80, 0.30, 0.08),
           "knob": (0.16, 0.17, 0.19), "ring": (0.60, 0.63, 0.65), "coupler": (0.55, 0.57, 0.60)}


# ----------------------------------------------------------------------------------------------------------- the board
def board():
    """Place and rotation of every footprint, {ref: (x, y, rot)}, and the through-hole pads, [(ref, x, y, radius)]."""
    text = BOARD.pcb.read_text(encoding="utf-8")
    ox, oy = map(float, re.search(r"\(aux_axis_origin ([\d.\-]+) ([\d.\-]+)\)", text).groups())
    at, pads = {}, []
    for block in text.split("\n\t(footprint ")[1:]:
        ref = re.search(r'\(property "Reference" "([^"]+)"', block).group(1)
        x, y, rot = re.search(r"\n\t\t\(at ([\d.\-]+) ([\d.\-]+)(?: ([\d.\-]+))?\)", block).groups()
        x, y, rot = float(x) - ox, float(y) - oy, float(rot or 0)
        at[ref] = (round(x, 3), round(y, 3), rot)
        c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
        for pad in re.findall(r'\n\t\t\(pad "[^"]*" (?:np_)?thru_hole .*?\n\t\t\)', block, re.S):
            e = k.parse(pad)
            px, py = (float(v) for v in k.first(e, "at")[1:3])
            size = max(float(v) for v in k.first(e, "size")[1:3])
            pads.append((ref, x + px * c + py * s, y - px * s + py * c, size / 2))
    return at, pads


AT, PADS = board()


def place(ref, dx=0.0, dy=0.0):
    """A point given from the origin of a footprint, as in its KiCad drawing, on the board."""
    x, y, rot = AT[ref]
    c, s = math.cos(math.radians(rot)), math.sin(math.radians(rot))
    return x + dx * c + dy * s, y - dx * s + dy * c


BUTTONS = [place(r, *SWITCH[:2]) for r in ("SW1002", "SW1003")]
ENCODER = AT["SW1001"][:2]
FRONT_JACKS = [AT[r][0] for r in ("J1002", "J1004", "J1003")]
SPEAKER, SPEAKER_AT = parts3d.SPEAKERS[C["speaker"][0]], C["speaker"][1]
BOARD_HOLES = {r: p[:2] for r, p in AT.items() if re.fullmatch(r"H\d+", r) and r not in L.DISPLAY_HOLES}


def stamp():
    """What the case is built from, in short: the places on the board and the numbers above and in layout.py."""
    own = {n: v for n, v in globals().items()
           if re.fullmatch(r"[A-Z][A-Z_]*", n) and isinstance(v, (int, float, tuple))}
    used = {r: p for r, p in AT.items() if re.fullmatch(r"H\d+|SW\d+|J101|J102|J90[13]|J100[234]|MK1001|U201", r)}
    text = json.dumps([own, used, sorted(PADS), C, L.DISPLAY_AT, L.SINK, parts3d.LCM_AA], sort_keys=True, default=str)
    return hashlib.sha256(text.encode()).hexdigest()[:12]


def outline(offset):
    """The outline of the board, that much larger: rectangle and radius of its corners."""
    return (-offset, W + offset, -offset, H + offset), max(RAD + offset, 0.5)


def solid_between(m, a, b, offset, offset_b=None):
    """An upright solid on the outline: straight, or with a slope to offset_b."""
    r0, c0 = outline(offset)
    if offset_b is None:
        return m.rprism("z", a, b, *r0, c0)
    return m.taper(a, b, r0, c0, *outline(offset_b))


def wall(side):
    """The axis across a wall, and the direction out of the case on it."""
    return {"front": ("y", 1), "rear": ("y", -1), "left": ("x", -1), "right": ("x", 1)}[side]


def across(side, offset):
    """Where the plane lies that is parallel to a wall, offset outside the edge of the board."""
    return {"front": H + offset, "rear": -offset, "left": -offset, "right": W + offset}[side]


def through(m, side, u0, u1, z0, z1, r=0.0, inner=None, outer=None):
    """A prism across a wall: from inner to outer, offsets from the edge of the board; right through if left out."""
    axis, _ = wall(side)
    a, b = sorted((across(side, ROOM - 1.0 if inner is None else inner), across(side, OUTER + 1.0 if outer is None
                                                                               else outer)))
    return m.rprism(axis, a, b, u0, u1, z0, z1, r)


def bore(m, side, u, z, r, inner, outer, r1=None):
    """A cylinder across a wall, or a cone: radius r at inner, r1 at outer."""
    a, b = across(side, inner), across(side, outer)
    return m.cylx(a, b, u, z, r, r1) if wall(side)[0] == "x" else m.cyly(u, a, b, z, r, r1)


# --------------------------------------------------------------------------------------------------------------- slots
def slots(field, keep=(), pitch=PITCH, bow=None):
    """The slots of a field (x0, x1, y0, y1), along y, spread evenly over it: [(x, y0, y1)]. keep: rectangles they stay
    clear of; bow: a circle (x, y, radius) that their round ends follow."""
    x0, x1, y0, y1 = field
    n = int((x1 - x0 - SLOT) // pitch) + 1
    out = []
    for i in range(n):
        x = (x0 + x1) / 2 + (i - (n - 1) / 2) * pitch
        free, near = [(y0, y1)], list(keep)
        if bow and abs(x - bow[0]) < bow[2] + SLOT / 2:
            half = math.sqrt((bow[2] + SLOT / 2) ** 2 - (x - bow[0]) ** 2) - SLOT / 2
            near.append((x, x, bow[1] - half, bow[1] + half))
        for a, b, c, d in near:
            if a < x + SLOT / 2 and b > x - SLOT / 2:
                free = [p for f0, f1 in free for p in ((f0, min(f1, c)), (max(f0, d), f1)) if p[1] - p[0] > 0]
        out += [(x, a, b) for a, b in free if b - a >= 4 * SLOT]
    return out


def round_keep(x, y, r):
    return x - r, x + r, y - r, y + r


# ---------------------------------------------------------------------------------------------------------------- lid
def lid(m, halves=False, sunk=True):
    """The lid in its place. halves: with the flanges that screw its two halves together. sunk: with the opening for the
    knob, otherwise with the small one under a knob that stands on the lid."""
    shell = m.cut(m.fuse(solid_between(m, Z_FLOOR + 0.1, Z_TOP - EDGE, OUTER),
                         solid_between(m, Z_TOP - EDGE, Z_TOP, OUTER, OUTER - EDGE)),
                  m.fuse(solid_between(m, Z_FLOOR - 1.0, Z_IN - EDGE, ROOM),
                         solid_between(m, Z_IN - EDGE, Z_IN, ROOM, ROOM - EDGE)),
                  solid_between(m, Z_FLOOR, Z_FLOOR + 1.0, ROOM + 0.8, ROOM - 0.2))        # leads it onto the rim
    add, cut, late = [], [], []

    # the display: an upright lip over its black border, then the wedge up to the outside
    dx, dy = L.DISPLAY_AT
    a0, a1, b0, b1 = parts3d.LCM_AA
    more, up = LIP
    view = (dx + a0 - more, dx + a1 + more, dy + b0 - more, dy + b1 + more)
    grow = lambda g: (view[0] - g, view[1] + g, view[2] - g, view[3] + g)                  # noqa: E731
    out = (Z_TOP + 0.5 - Z_IN - up) * BEVEL
    cut += [m.rprism("z", Z_IN - 1.0, Z_IN + up, *view, 1.0),
            m.taper(Z_IN + up, Z_TOP + 0.5, view, 1.0, grow(out), 1.0 + out)]

    # the opening for the knob, with a collar that stiffens its edge and hides the inside; it goes through a rib. Beside
    # it the guides of the two buttons in one block at the front wall
    ex, ey = ENCODER
    thick, low, slope = WELL
    r = KNOB[0] + KNOB[2]
    if sunk:
        add.append(m.cyl(ex, ey, low, Z_IN + 0.5, r + thick))
        cut += [m.cyl(ex, ey, KNOB[1] - 2.0, Z_TOP + 1.0, r),
                m.cyl(ex, ey, Z_TOP - slope, Z_TOP + 0.2, r, r + slope + 0.2)]
    else:
        cut += small_opening(m)
    w, d, z_guide = CAP[0] / 2 + FIT, CAP[1] / 2 + FIT, SWITCH[2] + FOOT + 0.5
    caps = [(x + CAP_AT[0], y + CAP_AT[1]) for x, y in BUTTONS]
    cy = caps[0][1]
    add.append(m.rprism("z", z_guide, Z_IN + 0.5, caps[0][0] - w - GUIDE, caps[1][0] + w + GUIDE, cy - d - GUIDE,
                        H + ROOM + 0.5, 1.0))
    cut += [m.rprism("z", z_guide - 1.0, Z_TOP + 1.0, x - w, x + w, cy - d, cy + d, CAP_R + FIT) for x, _ in caps]

    # RESET and BOOTSEL: a tube that leads a thin screwdriver onto each of the buttons
    r, r_out = RESET
    for (x, y), top in ((place("SW201", *SWITCH[:2]), SWITCH[2]), (place("U201", *BOOTSEL[:2]), BOOTSEL[2])):
        add.append(m.cyl(x, y, top + 2.5, Z_IN + 0.5, r_out))
        cut += [m.cyl(x, y, top, Z_TOP + 1.0, r), m.cyl(x, y, Z_TOP - 1.35, Z_TOP + 0.05, r, r + 1.4)]

    # the loudspeaker: a collar round its rim, four posts whose screws hold it with a washer, the grille
    sx, sy = SPEAKER_AT
    size, rim = SPEAKER[:2]
    collar, post = size / 2 + 0.4, rim + 0.3
    add.append(m.cut(m.cyl(sx, sy, Z_IN - rim + 0.5, Z_IN + 0.5, collar + 1.6),
                     m.cyl(sx, sy, Z_IN - rim - 1.0, Z_IN + 1.0, collar)))
    for i in range(4):
        a = math.radians(45 + 90 * i)
        px, py = sx + (size / 2 + 2.4) * math.cos(a), sy + (size / 2 + 2.4) * math.sin(a)
        add.append(m.cut(m.cyl(px, py, Z_IN - post, Z_IN + 0.5, 3.4), m.cyl(sx, sy, Z_IN - post - 1.0, Z_IN + 1.0,
                                                                            collar)))
        cut.append(m.cyl(px, py, Z_IN - post - 1.0, Z_TOP - 0.8, 1.25))
    r = size / 2 - 4.0
    n = int(r // GRILLE)
    for i in range(-n, n + 1):
        x = i * GRILLE
        half_y = math.sqrt(r * r - (abs(x) + SLOT / 2) ** 2) if abs(x) + SLOT / 2 < r else 0.0
        if half_y > 4.0:                                    # a bar across the middle keeps the strips stiff
            cut += [m.rprism("z", Z_IN - 1.0, Z_TOP + 1.0, sx + x - SLOT / 2, sx + x + SLOT / 2, *y, SLOT / 2)
                    for y in ((sy - half_y, sy - 1.2), (sy + 1.2, sy + half_y))]

    # ventilation in the top and in the walls, the cutout for the heat sink
    for field in C["top_slots"]:
        cut += [m.rprism("z", Z_IN - 1.0, Z_TOP + 1.0, x - SLOT / 2, x + SLOT / 2, a, b, SLOT / 2)
                for x, a, b in slots(field, bow=(ex, ey, KNOB[0] + KNOB[2] + slope + WELL_AIR))]
    for side, u0, u1, z0, z1 in C["wall_slots"]:
        cut += [through(m, side, u - SLOT / 2, u + SLOT / 2, a, b, SLOT / 2) for u, a, b in slots((u0, u1, z0, z1))]
    if L.SINK:
        x, y = L.SINK
        w, d = L.SINK_SIZE
        hole = (x - SINK_AIR, x + w + SINK_AIR, y - SINK_AIR, y + d + SINK_AIR)
        wide = (hole[0] - 2.0, hole[1] + 2.0, hole[2] - 2.0, hole[3] + 2.0)
        cut += [m.rprism("z", Z_IN - 1.0, Z_TOP + 1.0, *hole, 2.0), m.taper(Z_TOP - 1.5, Z_TOP + 0.5, hole, 2.0, wide,
                                                                           4.0)]
        fins, (room, behind, thick) = parts3d.SK04_FINS, GUARD
        a, b = max(((p[0] + p[1] / 2, q[0] - q[1] / 2) for p, q in zip(fins, fins[1:])), key=lambda g: g[1] - g[0])
        a, b, front = x + a + room, x + b - room, y - behind + thick
        base = PCB + L.SINK_GAP + parts3d.SK04_SIZE[2]
        late = [m.box(a, b, front - thick, front, base + room, Z_IN + 0.5),
                m.rprism("z", Z_IN, Z_TOP, a, b, wide[2] - 0.5, front, 1.0)]

    # the walls: the jacks that stick out come in from below, the others lie behind an opening
    z, r, plug, deep = FRONT_JACK
    for x in FRONT_JACKS:
        cut += [through(m, "front", x - FRONT_TONGUE / 2, x + FRONT_TONGUE / 2, Z_FLOOR - 1.0, z),
                bore(m, "front", x, z, r, ROOM - 1.0, OUTER + 1.0), bore(m, "front", x, z, plug, OUTER - deep,
                                                                        OUTER + 1.0)]
    x = AT["J901"][0]
    cut += [through(m, "rear", x - BNC_TONGUE / 2, x + BNC_TONGUE / 2, Z_FLOOR - 1.0, BNC[0]),
            bore(m, "rear", x, BNC[0], BNC[1], ROOM - 1.0, OUTER + 1.0)]
    x = AT["J101"][0]
    cut += [bore(m, "rear", x, DC[0], DC[1], ROOM - 1.0, OUTER + 1.0),
            bore(m, "rear", x, DC[0], DC[1], OUTER - 0.6, OUTER + 0.2, DC[1] + 0.8)]
    mid, width, z0, z1, skin = VIN
    x = place("J102", mid)[0]
    cut.append(through(m, "rear", x - width / 2, x + width / 2, z0, z1, 0.5, outer=OUTER - skin))
    mid, width, height, z = USB
    y = AT["U201"][1] + mid
    cut.append(through(m, "left", y - width / 2, y + width / 2, z - height / 2, z + height / 2, 2.0))
    mid, z, apart, r = MIC
    x = place("MK1001", mid)[0]
    cut += [bore(m, "front", x + u, z + v, r, ROOM - 1.0, OUTER + 1.0) for u, v in
            [(0.0, 0.0)] + [(apart * math.cos(a), apart * math.sin(a)) for a in (math.radians(60 * i) for i in range(6))]]

    # the screws at the sides and at the rear, the grooves for the ridges at the front
    for side, u in C["screws"]:
        cut += [bore(m, side, u, SCREW_Z, CLEAR, ROOM - 0.5, OUTER + 1.0),
                bore(m, side, u, SCREW_Z, CLEAR, OUTER - 1.5, OUTER + 0.1, HEAD + 0.1)]
    long, z = SNAP
    for x in C["snaps"]:
        y = H + ROOM
        cut.append(m.prism([(y - 0.1, z - 0.95), (y + 0.65, z - 0.2), (y + 0.65, z + 0.2), (y - 0.1, z + 0.95)], "x",
                           x - long / 2 - 0.4, x + long / 2 + 0.4))

    # ribs under the top; the halves have flanges in place of the first one
    for axis, at, u0, u1, z in C["ribs"]:
        if halves and axis == "x" and at == SPLIT_LID:
            continue
        add.append(m.box(at - 1.2, at + 1.2, u0, u1, z, Z_IN + 0.5) if axis == "x" else
                   m.box(u0, u1, at - 1.2, at + 1.2, z, Z_IN + 0.5))
    if halves:
        thick, high, _ = FLANGE
        wall_y, (away, z_lug, size) = H + ROOM, LUG
        y0, y1 = wall_y - away - size, wall_y + 0.5
        add += [m.box(SPLIT_LID - thick, SPLIT_LID + thick, -ROOM - 0.5, y1, Z_IN - high, Z_IN + 0.5),
                m.prism([(y1, z_lug - size), (y0, z_lug - size), (y0, z_lug + size / 2),
                         (y1, z_lug + size / 2 + y1 - y0)], "x", SPLIT_LID - thick, SPLIT_LID + thick)]
        for y, z in [(y, Z_IN - high + 4.2) for y in C["flange_screws"]["lid"]] + [(wall_y - away, z_lug)]:
            cut += [m.cylx(SPLIT_LID - thick - 1.0, SPLIT_LID + thick + 1.0, y, z, CLEAR),
                    m.prism(hexagon(y, z, 5.7), "x", SPLIT_LID - thick - 1.0, SPLIT_LID - thick + 1.6)]
        cut.append(seam(m, SPLIT_LID, Z_TOP, -1, EDGE, Z_FLOOR - 1.0))

    for side, text, at, size in C["texts"]:
        u, v = at
        where = {"top": (u, v, Z_TOP), "front": (u, across("front", OUTER), v), "rear": (u, across("rear", OUTER), v),
                 "left": (across("left", OUTER), u, v), "right": (across("right", OUTER), u, v)}[side]
        cut.append(m.text(text, side, where, size, ENGRAVED))
    body = m.cut(m.fuse(shell, *add), *cut)
    return m.clean(m.fuse(body, *late) if late else body)


def hexagon(u, v, flats):
    """Corners of a hexagon, two of its flats at the left and the right."""
    r = flats / math.sqrt(3)
    return [(u + r * math.cos(a), v + r * math.sin(a)) for a in (math.radians(30 + 60 * i) for i in range(6))]


def seam(m, x, z, up, edge, end):
    """The groove along the outside of the seam at x, to cut away: from the face at the height z over its chamfer edge
    and down the walls to the height end; up: the way into the part. The first layers of a print spread a little, and
    without the groove they would keep the halves apart; it also makes the seam look like a line that belongs there."""
    def inside(d):                                          # the outline of the part, that much smaller
        q = (math.sqrt(2) - 1) * d
        half = [(-OUTER + d, end), (-OUTER + d, z + up * (edge + q)), (-OUTER + edge + q, z + up * d)]
        return half + [(H - y, v) for y, v in reversed(half)]
    more = 0.2                                              # the slopes begin outside, so that the cut is clean
    return m.cut(m.box(x - SEAM, x + SEAM, -OUTER - 1.0, H + OUTER + 1.0, *sorted((z - up, end - up))),
                 m.loft(inside(-more), inside(SEAM), "x", x - SEAM - more, x),
                 m.loft(inside(SEAM), inside(-more), "x", x, x + SEAM + more))


def halves(m, solid, x, z, ys):
    """The left and the right half of a part whose seam is at x. Cones between its flange screws ys, at the height z,
    bring them in line."""
    far = 1000.0
    r, high, play = CONE
    mid = [(a + b) / 2 for a, b in ((ys[0], ys[1]), (ys[-2], ys[-1]))]
    cone = lambda y, more: m.cylx(x - 0.5, x + high + more, y, z, r + 0.5 + more, r - high)              # noqa: E731
    return (m.clean(m.fuse(m.cut(solid, m.box(x - 0.05, far, -far, far, -far, far)), *(cone(y, 0.0) for y in mid))),
            m.clean(m.cut(solid, m.box(-far, x + 0.05, -far, far, -far, far), *(cone(y, play) for y in mid))))


# ------------------------------------------------------------------------------------------------------------- bottom
def pin_room(m, halves, margin=0.7):
    """Room for the solder joints of the through-hole pads that lie near the rim, a block, a ring or a flange."""
    near = []
    for ref, x, y, r in PADS:
        if re.fullmatch(r"H\d+|MP\d+", ref):
            continue
        edge = min(x, W - x, y, H - y) - r - margin < RIM - ROOM + 0.4
        block = any(math.hypot(max(abs(along - u) - BLOCK[0] / 2, 0),
                               max(abs(across(s, 0) - deep) - BLOCK[1] + 0.7, 0)) < r + margin
                    for s, u in C["screws"] for along, deep in [(y, x) if wall(s)[0] == "x" else (x, y)])
        ring = any(math.hypot(x - AT[h][0], y - AT[h][1]) < REST[0] + r + margin for h in L.DISPLAY_HOLES)
        flange = halves and abs(x - SPLIT_BOTTOM) < FLANGE[0] + r + margin
        if edge or block or ring or flange:
            near.append((x, y, r + margin))
    return [m.cyl(x, y, -4.5, 1.0, r) for x, y, r in near]


def bottom(m, halves=False):
    """The bottom in its place. halves: with the flanges that screw its two halves together."""
    plate = m.fuse(solid_between(m, Z_BASE, Z_BASE + 1.0, OUTER - 1.0, OUTER),
                   solid_between(m, Z_BASE + 1.0, Z_FLOOR, OUTER))
    top = -0.6                                              # the rim and the blocks end below the board
    rim = m.cut(m.fuse(solid_between(m, Z_FLOOR - 0.5, top - 0.6, ROOM - FIT),
                       solid_between(m, top - 0.6, top, ROOM - FIT, ROOM - FIT - 0.6)),
                solid_between(m, Z_FLOOR - 1.0, 1.0, ROOM - FIT - RIM))
    add, cut, ridges = [], [], []
    for side, u in C["screws"]:
        w, d = BLOCK
        add.append(through(m, side, u - w / 2, u + w / 2, Z_FLOOR - 0.5, top, 0.0, ROOM - FIT - d, ROOM - FIT))
        cut.append(bore(m, side, u, SCREW_Z, INSERT, ROOM - FIT - INSERT_DEEP, ROOM + 1.0))
    long, z = SNAP
    for x in C["snaps"]:
        y = H + ROOM - FIT
        ridges.append(m.prism([(y - 0.4, z - 1.05), (y + 0.65, z - 0.1), (y + 0.65, z + 0.1), (y - 0.4, z + 1.05)],
                              "x", x - long / 2, x + long / 2))
    cut += pin_room(m, halves)

    # bosses under the board's own holes, rings under the screw heads of the display's standoffs
    late, holes, tongues = [], [], []
    for x, y in BOARD_HOLES.values():
        late += [m.cyl(x, y, Z_FLOOR - 0.5, 0.0, BOSS), m.cyl(x, y, Z_FLOOR, Z_FLOOR + 2.5, BOSS + 2.0, BOSS)]
        holes += [m.cyl(x, y, -INSERT_DEEP, 1.0, INSERT), m.cyl(x, y, -0.5, 0.01, INSERT, INSERT + 0.4)]
    for h in L.DISPLAY_HOLES:
        x, y = AT[h][:2]
        add.append(m.cyl(x, y, Z_FLOOR - 0.5, 0.0, REST[0]))
        holes.append(m.cyl(x, y, -REST[2], 1.0, REST[1]))

    # tongues that close the walls under the jacks
    z, r, plug, deep = FRONT_JACK
    for x in FRONT_JACKS:
        w = FRONT_TONGUE / 2 - 0.2
        tongues.append(m.cut(through(m, "front", x - w, x + w, Z_FLOOR - 0.5, z - 0.1, 0.0, ROOM - 0.5, OUTER),
                          bore(m, "front", x, z, r, -1.0, OUTER + 1.0), bore(m, "front", x, z, plug, OUTER - deep,
                                                                                OUTER + 1.0)))
    x, w = AT["J901"][0], BNC_TONGUE / 2 - 0.2
    tongues.append(m.cut(through(m, "rear", x - w, x + w, Z_FLOOR - 0.5, BNC[0] - 0.1, 0.0, ROOM - 0.5, OUTER),
                      bore(m, "rear", x, BNC[0], BNC[1], -1.0, OUTER + 1.0)))

    # the floor: feet, slots, the opening for the ribbon cable of the accessory port, to be cut out
    r, deep = FOOT_AT
    holes += [m.cyl(x, y, Z_BASE - 1.0, Z_BASE + deep, r) for x, y in C["feet"]]
    a0, a1, b0, b1 = HEADER
    corners = [place("J903", a, b) for a in (a0, a1) for b in (b0, b1)]
    room, groove, left = ACC
    acc = (min(c[0] for c in corners) - room, max(c[0] for c in corners) + room, min(c[1] for c in corners) - room,
           max(c[1] for c in corners) + room)
    big = (acc[0] - groove, acc[1] + groove, acc[2] - groove, acc[3] + groove)
    holes += [m.cut(m.rprism("z", Z_BASE + left, Z_FLOOR + 1.0, *big, 2.0 + groove),
                    m.rprism("z", Z_BASE + left - 1.0, Z_FLOOR + 2.0, *acc, 2.0)),
              m.rprism("z", Z_FLOOR, 1.0, *acc, 2.0)]                   # nothing stands in the way of the header
    keep = [round_keep(x, y, r + 1.5) for x, y in C["feet"]]
    keep += [round_keep(*p, BOSS + 1.5) for p in BOARD_HOLES.values()]
    keep += [round_keep(*AT[h][:2], REST[0] + 1.5) for h in L.DISPLAY_HOLES]
    keep.append((big[0] - 2.0, big[1] + 2.0, big[2] - 2.0, big[3] + 2.0))
    keep.append((SPLIT_BOTTOM - FLANGE[0] - 2.0, SPLIT_BOTTOM + FLANGE[0] + 2.0, -OUTER, H + OUTER))
    for side, u in C["screws"]:
        lo, hi = sorted((across(side, ROOM), across(side, ROOM - FIT - BLOCK[1] - 1.5)))
        half = BLOCK[0] / 2 + 1.5
        keep.append((lo, hi, u - half, u + half) if wall(side)[0] == "x" else (u - half, u + half, lo, hi))
    for field in C["floor_slots"]:
        holes += [m.rprism("z", Z_BASE - 1.0, Z_FLOOR + 1.0, x - SLOT / 2, x + SLOT / 2, a, b, SLOT / 2)
                  for x, a, b in slots(field, keep)]
    if halves:
        thick, _, high = FLANGE
        x, z = SPLIT_BOTTOM, Z_FLOOR + high / 2
        add.append(m.box(x - thick, x + thick, RIM - ROOM, H - RIM + ROOM, Z_FLOOR - 0.5, Z_FLOOR + high))
        for y in C["flange_screws"]["bottom"]:
            holes += [m.cylx(x - thick - 1.0, x + thick + 1.0, y, z, CLEAR),
                      m.box(x - thick - 1.0, x - thick + 1.6, y - 2.85, y + 2.85, z - 2.9, 1.0)]
        holes.append(seam(m, x, Z_BASE, 1, 1.0, Z_FLOOR + 2.0))
    inside = solid_between(m, Z_FLOOR - 1.0, 1.0, ROOM - FIT)           # the lid's walls slide down round all this
    body = m.cut(m.fuse(plate, m.common(m.fuse(rim, *add), inside), *ridges), *cut)
    return m.clean(m.cut(m.fuse(body, m.common(m.fuse(*late), inside), *tongues), *holes))


# ----------------------------------------------------------------------------------------------------------- controls
def button(m, x, y):
    """A button for the switch at (x, y): a cap with a hollow, which slides in its guide in the lid, and a foot that
    reaches back onto the switch and keeps it from falling out."""
    z0, z1, cx, cy, w, d = SWITCH[2], Z_TOP + CAP_UP, x + CAP_AT[0], y + CAP_AT[1], CAP[0] / 2, CAP[1] / 2
    rect = lambda g: (cx - w + g, cx + w - g, cy - d + g, cy + d - g)                      # noqa: E731
    body = m.fuse(m.rprism("z", z0, z0 + FOOT, cx - w, cx + w, y - 2.6, cy + d, 1.2),
                  m.rprism("z", z0 + FOOT - 0.5, z1 - 0.8, *rect(0), CAP_R),
                  m.taper(z1 - 0.8, z1, rect(0), CAP_R, rect(0.8), CAP_R - 0.8))
    return m.clean(m.cut(body, m.ball(cx, cy, z1 - 0.6 + 12.0, 12.0)))


def small_opening(m):
    """What the coupler to a raised knob goes through, to cut away."""
    return m.cyl(*ENCODER, Z_IN - 5.0, Z_TOP + 1.0, SHAFT_HOLE), m.cyl(*ENCODER, Z_TOP - 0.6, Z_TOP + 0.2, SHAFT_HOLE,
                                                                       SHAFT_HOLE + 0.8)


def shaft_bore(m, low, end):
    """What the shaft takes up, to cut away from low to end: round first and then with the flat, 0.1 mm larger."""
    x, y = ENCODER
    r, flat, z_flat, _ = SHAFT
    r, flat = r + 0.1, flat + 0.1
    return m.cut(m.cyl(x, y, low - 1.0, end, r), m.box(x + flat, x + r + 1.0, y - r - 1.0, y + r + 1.0, z_flat + 0.1,
                                                       end + 1.0))


def grip(m, r, low, high):
    """Grooves for the fingers round a knob of the radius r."""
    x, y = ENCODER
    n = round(2 * math.pi * r / 2.7)
    turns = (2 * math.pi * i / n for i in range(n))
    return [m.cyl(x + (r + 0.35) * math.cos(a), y + (r + 0.35) * math.sin(a), low, high, 0.9) for a in turns]


def hollow(m, top, away, wide, deep):
    """The hollow in the top of a knob, to turn it with one finger."""
    ball = (wide * wide + deep * deep) / (2 * deep)
    return m.ball(ENCODER[0], ENCODER[1] + away, top - deep + ball, ball)


def knob(m):
    """The knob, sunk into the lid and flush with it, so that a hand on the display does not lie on it. It sits on the
    shaft itself, whose end carries it, and is lower than the coupler and a raised knob together. The lid goes over
    it."""
    x, y = ENCODER
    (r, low, _), (foot, up), end = KNOB, KNOB_FOOT, SHAFT[3]
    body = m.fuse(m.cyl(x, y, low, low + 0.6, foot - 0.6, foot), m.cyl(x, y, low + 0.6, up - r + foot, foot),
                  m.cyl(x, y, up - r + foot, up, foot, r), m.cyl(x, y, up, Z_TOP - 1.0, r),
                  m.cyl(x, y, Z_TOP - 1.0, Z_TOP, r, r - 1.0))
    return m.clean(m.cut(body, *grip(m, r, low - 1.0, Z_TOP + 1.0), hollow(m, Z_TOP, *DIMPLE),
                         shaft_bore(m, low, end + 0.05)))


def ring(m):
    """The ring that makes the opening for the knob small again: it hangs in the chamfer of the opening, flush with the
    lid, and small ribs hold it there."""
    x, y = ENCODER
    play, high = RING
    r, low, slope = KNOB[0] + KNOB[2] - play, Z_TOP - high, WELL[2] + play - 0.05        # 0.05 below the lid
    ribs = [m.cyl(x + (r - 0.6) * math.cos(a), y + (r - 0.6) * math.sin(a), low + 0.6, Z_TOP - slope, 0.8)
            for a in (math.radians(60 * i + 30) for i in range(6))]
    body = m.fuse(m.cyl(x, y, low, low + 0.6, r - 0.6, r), m.cyl(x, y, low + 0.6, Z_TOP - slope, r),
                  m.cyl(x, y, Z_TOP - slope, Z_TOP, r, r + slope), *ribs)
    return m.clean(m.cut(body, *small_opening(m)))


def coupler(m):
    """Between the shaft and a raised knob: a hexagon with the bore for the shaft."""
    low = SHAFT[2] - 2.2
    return m.clean(m.cut(m.prism(hexagon(*ENCODER, HEX), "z", low, Z_TOP + RAISED_KNOB[3] + HEX_DEEP),
                         shaft_bore(m, low, SHAFT[3] + 0.4)))


def raised_knob(m, high):
    """A knob that stands on the lid, on the coupler."""
    x, y = ENCODER
    r, low = RAISED_KNOB[0], Z_TOP + RAISED_KNOB[3]
    top = low + high
    body = m.fuse(m.cyl(x, y, low + 0.6, top - 1.2, r), m.cyl(x, y, top - 1.2, top, r, r - 1.2),
                  m.cyl(x, y, low, low + 0.6, r - 0.6, r))
    return m.clean(m.cut(body, *grip(m, r, low - 1.0, top - 2.4), hollow(m, top, *RAISED_DIMPLE),
                         m.prism(hexagon(x, y, HEX + 0.2), "z", low - 1.0, low + HEX_DEEP + 0.3)))


def speaker(m):
    """The loudspeaker as a simple body for the STEP file (parts3d.speaker() is that of the pictures)."""
    x, y = SPEAKER_AT
    size, rim, deep, magnet = SPEAKER
    return m.fuse(m.cyl(x, y, Z_IN - rim, Z_IN, size / 2), m.cyl(x, y, Z_IN - rim - 5.5, Z_IN - rim + 0.1,
                                                                size / 2 - 6.0, size / 2 - 2.5),
                  m.rprism("z", Z_IN - deep, Z_IN - rim, x - magnet / 2, x + magnet / 2, y - magnet / 2, y + magnet / 2,
                           2.0))


# ------------------------------------------------------------------------------------------------------------- writing
FLAT = "flat"                   # printed as it stands
OVER = "over"                   # printed upside down


def place_matrix(how, x, y, z):
    """The rows (3 × 4) that take a point of an STL file to its place: the file has x to the right, y to the rear and z
    up, the place is in the frame of the board. x, y: where the middle of the file goes, z: the height of the side it
    is printed on."""
    if how == FLAT:
        return [[1, 0, 0, x], [0, -1, 0, y], [0, 0, 1, z]]
    return [[1, 0, 0, x], [0, 1, 0, y], [0, 0, -1, z]]


def print_pose(m, solid, how, x, y, z):
    """The solid moved so that it lies on z = 0 as it is printed, its middle (x, y) at the origin."""
    if how == FLAT:
        return m.moved(solid, -x, -y, -z)
    return m.turned(m.moved(solid, -x, -y, -z), "x", 180)


def readme(parts, got):
    """README.md in the folder of the files: what each of them is."""
    bed = " × ".join(str(5 * math.ceil((v + 2) / 5)) for v in parts[0]["size"][:2])
    images = "../images/osw-3d-case"

    def table(group):
        rows = ["| File | Pieces | Size as printed | Plastic |", "|---|---|---|---|"]
        for p in (p for p in parts if p["group"] == group):
            rows.append(f"| [`{Path(p['file']).name}`]({p['file']}) | {len(p['places'])} | "
                        + " × ".join(f"{v:.0f}" for v in p["size"]) + f" mm | {got[p['name']]['volume'] / 1000:.0f} cm³ |")
        return "\n".join(rows)

    return f"""# The printed case of the {BOARD.name.upper().replace("W", " W")} board

A first draft, not printed yet. How to print it, what else it needs and how to put it together:
[hardware/CASE.md](../../CASE.md). [`case.py`](../../tools/schgen/case.py) writes these files, this one too.

![The board in its case]({images}.png)

## The case

Every file lies as it is printed and needs no supports. The bottom and the lid need a bed of {bed} mm.

{table("")}

For a CAD program, all parts in their places: [`{NAME}.step`]({NAME}.step).

## Optional: a knob that stands on the lid

The knob above is sunk into the lid. Here is the lid with a small opening instead, over which a knob of 36 mm stands,
the high or the low one, on the coupler to the encoder. If the lid above is printed already, or comes in halves, the
ring makes its opening small ([CASE.md](../../CASE.md#the-knob-sunk-or-raised)).

{table(RAISED)}

## Optional: bottom and lid in halves

Only for a printer whose bed is too short: they fit on 180 × 180 mm and replace the bottom and the lid above. Screws
hold the halves together inside ([CASE.md](../../CASE.md#printing)).

{table(HALVES)}
"""


def build():
    import occt
    for group in (HALVES, RAISED):
        (OUT / group).mkdir(parents=True, exist_ok=True)
    m = occt.Model()
    middle = (W / 2, H / 2)
    parts = []

    def part(name, how, at, solid, places=None, group=""):
        parts.append({"name": name, "colour": COLOURS[name.split("-")[0]], "how": how, "at": at, "solid": solid,
                      "places": places or [at], "group": group})

    part("bottom", FLAT, (*middle, Z_BASE), bottom(m))
    part("lid", OVER, (*middle, Z_TOP), lid(m))
    places = [(x, y, SWITCH[2]) for x, y in BUTTONS]
    part("button", FLAT, places[0], button(m, *BUTTONS[0]), places)
    part("knob", FLAT, (*ENCODER, KNOB[1]), knob(m))
    high, low, gap = RAISED_KNOB[1:]
    small = "lid-small-opening"
    part(small, OVER, (*middle, Z_TOP), lid(m, sunk=False), group=RAISED)
    part("coupler", OVER, (*ENCODER, Z_TOP + gap + HEX_DEEP), coupler(m), group=RAISED)
    part("knob-raised", FLAT, (*ENCODER, Z_TOP + gap), raised_knob(m, high), group=RAISED)
    part("knob-raised-low", FLAT, (*ENCODER, Z_TOP + gap), raised_knob(m, low), group=RAISED)
    part("ring", OVER, (*ENCODER, Z_TOP), ring(m), group=RAISED)
    whole = {p["name"]: p["solid"] for p in parts}
    apart = [("lid", "bottom"), ("lid", "button"), ("lid", "knob"), ("knob", "button"), (small, "bottom"),
             (small, "button"), (small, "coupler"), (small, "knob-raised"), ("knob-raised", "coupler"),
             ("knob-raised", "button"), ("knob-raised-low", "coupler"), ("ring", "coupler"), ("ring", "knob-raised")]

    for name, solid, how, x, z, mid in (
            ("bottom", bottom(m, True), FLAT, SPLIT_BOTTOM, Z_BASE, Z_FLOOR + FLANGE[2] / 2),
            ("lid", lid(m, True), OVER, SPLIT_LID, Z_TOP, Z_IN - FLANGE[1] / 2)):
        left, right = halves(m, solid, x, mid, C["flange_screws"][name])
        whole |= {name + " in halves": solid, name + "-left": left, name + "-right": right}
        part(name + "-left", how, ((x - OUTER) / 2, H / 2, z), left, group=HALVES)
        part(name + "-right", how, ((x + W + OUTER) / 2, H / 2, z), right, group=HALVES)
        apart.append((name + "-left", name + "-right"))
    apart.append(("lid in halves", "bottom in halves"))

    for p in parts:
        m.ask(p["solid"], p["name"])
        p["file"] = f"{p['group']}/" * bool(p["group"]) + f"{NAME}-{p['name']}.stl"
        m.stl(print_pose(m, p["solid"], p["how"], *p["at"]), OUT / p["file"])
    step = {}
    for p in parts:
        if not p["group"]:
            for i, at in enumerate(p["places"]):
                name = p["name"].capitalize() + (f" {i + 1}" if len(p["places"]) > 1 else "")
                step[name] = (p["solid"] if i == 0 else m.moved(p["solid"], *(a - b for a, b in zip(at, p["at"]))),
                              p["colour"])
    step[f"Loudspeaker {C['speaker'][0]}"] = speaker(m), (0.10, 0.10, 0.11)
    m.step(step, OUT / f"{NAME}.step")
    for a, b in apart:
        m.ask(m.common(whole[a], whole[b]), f"{a} and {b}", empty=True)
    got = m.run()

    bad = [f"{p['name']} is not one sound solid" for p in parts
           if not got[p["name"]]["valid"] or got[p["name"]]["solids"] != 1]
    bad += [f"{a} and {b} overlap" for a, b in apart if got[f"{a} and {b}"]["volume"] > 1e-3]
    lines = []
    for p in parts:
        g = got[p["name"]]
        points = [q for t in case3d.read_stl(OUT / p["file"]) for q in t]
        p["size"] = [max(q[i] for q in points) - min(q[i] for q in points) for i in range(3)]
        print(f"{p['file']}: " + " x ".join(f"{v:.1f}" for v in p["size"])
              + f" mm, {g['volume'] / 1000:.1f} cm³, {(OUT / p['file']).stat().st_size / 1e6:.2f} MB")
        lines.append(json.dumps({"name": p["name"], "file": p["file"], "colour": p["colour"],
                                 "volume_cm3": round(g["volume"] / 1000, 1),
                                 "places": [place_matrix(p["how"], *at) for at in p["places"]]}))
    (OUT / "case.json").write_text(
        f'{{"stamp": "{stamp()}",\n "engraved": {ENGRAVED},\n "encoder": {json.dumps(ENCODER)},\n "speaker": '
        + json.dumps({"type": C["speaker"][0], "at": [*SPEAKER_AT, Z_IN]})
        + ',\n "parts": [\n  ' + ",\n  ".join(lines) + "\n ]}\n", encoding="utf-8")
    (OUT / "README.md").write_text(readme(parts, got), encoding="utf-8", newline="\n")
    return bad


if __name__ == "__main__":
    if "--check" in sys.argv[1:]:
        import casecheck
        sys.exit(1 if casecheck.main(BOARD, WEB, W, H, stamp()) else 0)
    wrong = build()
    if wrong:
        sys.exit("WRONG: " + "; ".join(wrong))
