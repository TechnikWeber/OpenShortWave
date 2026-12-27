"""Prepare the PCB of OSW v0.3 (25 W) for placement and routing by hand.

    python3 board.py            # keeps the designators moved in KiCad; refuses after any other edit made there
    python3 board.py --force    # overwrite anyway: discards every edit made in KiCad except the designators

It refuses as well while KiCad has the project open. What it writes into hardware/osw-25w/:

- osw.kicad_pcb: outline 275 x 150 mm, four layers (JLCPCB stack-up JLC04161H-7628), mounting holes,
  ground zones on all copper layers, a rule area (Pico W antenna), the floor plan on User.Drawings, and
  every footprint, linked to its symbol, with the owner's text sizes and the designators of designators.json.
- osw.kicad_pro: net classes and design rules (the rest of the project file stays as it is).
- osw.kicad_dru: the custom rules (ground plane, fine pitch).

Next to this script it keeps designators.json, every designator placed in KiCad relative to its footprint (taken
over before each run, see guard()), and in generated.json the stamps that tell an edit in KiCad.

Parts, values, nets and symbol links come from the schematic, through a netlist that kicad-cli exports, so
"Update PCB from Schematic" finds nothing to change. The blocks that v0.3 takes over from v0.2 keep the places the
owner gave their parts on the routed board of v0.2 (placement-v02.json, the front blocks 30 mm further forward);
the PA stages, the class E networks, the low-pass bank and the envelope converter are placed here. Inside each
functional group the remaining parts keep the arrangement of their sheet, scaled into the group's area and pushed
apart until no courtyards overlap. hardware/osw-25w/LAYOUT.md explains the floor plan and the rules.
"""
import collections
import hashlib
import json
import math
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

import kisch as k
import parts3d
import pcbnew
import toroid3d as t3

HW = Path(__file__).resolve().parents[2]
PRJ = HW / "osw-25w"
NAME = "osw"
PCB = PRJ / f"{NAME}.kicad_pcb"
PRO = PRJ / f"{NAME}.kicad_pro"
DRU = PRJ / f"{NAME}.kicad_dru"
STAMP = Path(__file__).with_name("generated.json")
LIB3D = HW / "lib" / "kicad-3dmodels"     # copies of the KiCad 3D models the board uses (README there)
KICAD3D, REPO3D = "${KICAD10_3DMODEL_DIR}/", "${KIPRJMOD}/../lib/kicad-3dmodels/"
# footprints whose model the KiCad library lacks: file in lib/osw.3dshapes, offset [mm] in the model frame (y up)
# and rotation [°]. The Würth STEP models have their origin elsewhere than the KiCad footprints; the SMA jack
# comes upside down.
# KiCad's models of the two film capacitors' footprints are 21.0 and 15.0 mm high; the Würth parts of the BOM are
# 16.5 and 11.0 mm (±1 mm; WCAP-FTBP 890273326007CS for C704, WCAP-FTBE 890273425001CS for C705, data sheets):
# set_models scales the height of the model to them.
SCALE3D = {"C_Rect_L26.5mm_W7.0mm_P22.50mm_MKS4": 16.5 / 21.0, "C_Rect_L18.0mm_W5.0mm_P15.00mm_FKS3_FKP3": 11.0 / 15.0}
# footprints on the back (the owner, 22 December 2026): the accessory port, whose ribbon cable goes straight down to
# the stage under the board, such as the tuner
BOTTOM = {"J903"}
OWN3D = {"BarrelJack_Wuerth_6941xx301002": ("BarrelJack_Wuerth_6941xx301002.step", (0, -9.9, 5.35), (0, 0, 0)),
         "Fuse_2920_7451Metric": (parts3d.FUSE, (0, 0, 0), (0, 0, 0)),
         "Texas_DSBGA-6_0.855x1.255mm_Layout2x3_P0.4mm_LevelC": (parts3d.LMG1020, (0, 0, 0), (0, 0, 0)),
         "Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm": ("Oscillator_SMD_Abracon_ASE-4Pin_3.2x2.5mm.wrl", (0, 0, 0),
                                                       (0, 0, 0))}
# KiCad footprints whose model file the KiCad 3D library lacks: the model of the same body instead
SAME_BODY = {"Package_SO.3dshapes/HTSSOP-16-1EP_4.4x5mm_P0.65mm_EP3.4x5mm_Mask2.46x2.31mm.step":
             "Package_SO.3dshapes/HTSSOP-16-1EP_4.4x5mm_P0.65mm_EP3.4x5mm.step",
             "Inductor_SMD.3dshapes/L_Wuerth_WE-GF-1210.step": "Inductor_SMD.3dshapes/L_1210_3225Metric.step"}
DATE = "2026-12-22"
REV = "0.3-draft"
DESIGNATORS = Path(__file__).with_name("designators.json")
LAYOUT_KEY = f"{NAME}.kicad_pcb (layout)"     # stamps in generated.json: the board without designators and fills,
RULES_KEY = f"{NAME}.kicad_pro (rules)"       # and what write_rules() puts into the project
# The owner's text sizes of 9 December 2026, (width, height, stroke) in mm: designators on the silkscreen at the
# board's minimum (JLCPCB recommends >= 1 mm and >= 0.153 mm), values and the ${REFERENCE} texts on F.Fab small too
REF_SILK = (0.5, 0.8, 0.15)
VALUE_FAB = (0.5, 0.5, 0.1)
REF_FAB = (0.5, 0.8, 0.15)

W, H, RAD = 275.0, 150.0, 3.0       # board size and corner radius [mm]
X0, Y0 = 60.0, 45.0                 # top-left corner of the board on the A3 page
GAP = 0.8                           # free space between courtyards [mm]
EDGE = 0.5                          # courtyards stay this far inside the board edge [mm]
STEP = 0.25                         # placement grid [mm]
JACK_Y = H - 4.5                    # the 3.5 mm jacks bring their own piece of the front edge, 4.5 mm ahead
BYPASS_Y = JACK_Y - 10.1            # RF bypass capacitors: just above a jack's courtyard, by its tip and ring pads

# --------------------------------------------------------------------------- floor plan
# The 4" display MSP4021 (LCM outline of 26 April 2024): module 108.04 x 61.74 mm on 17 mm standoffs, its holes
# 102.04 x 54.90 mm apart, 3.00 and 3.42 mm in from the edges. It lies at the front left, turned so that its 14-pin
# header runs along the left short edge, 2.00 mm in, with pin 1 towards the rear edge (in the drawing's front view
# pin 1 is the left end of the header, 14.36 mm in). It stands on H3 (front left), H7 and H5 (rear left and right),
# which carry the stack as well, and H8 (front right), which holds only the display. Its glass lies 22.65 mm above
# the board, 3.9 mm above the tallest toroids, so that a flat front plate can lie on it (parts3d.STANDOFF_H). Below
# it only parts up to DISPLAY_MAX_H, as planned for the 11 mm standoffs of before: the parts on its back now reach
# down to about 14 mm (layoutcheck.py checks the heights).
DISPLAY_AT = (1.0, H - 4 - 58.32)             # rear left corner of the module
DISPLAY_SIZE = (108.04, 61.74)
DISPLAY_MAX_H = 7.0
# The flat front plate lies on the display glass, its top flush with it: PLATE_T thick, with at least PLATE_AIR
# between its underside and every part below it (layoutcheck.py); only the heat sink and the encoder go through it.
PLATE_T, PLATE_AIR = 2.0, 1.0
THROUGH_PLATE = {"HS801", "SW1001"}
DISPLAY_HOLES = {"H7": (3.0, 3.42), "H5": (105.04, 3.42), "H3": (3.0, 58.32), "H8": (105.04, 58.32)}
# 3D models standing on a footprint besides its own (parts3d.py), offset [mm] and rotation [°]: the display module
# on its socket J1005, lifted onto its standoffs, and those standoffs on its four holes. The model of the module has
# its origin at pin 1 of its header, like J1005, and its holes where DISPLAY_HOLES puts the standoffs.
MOUNTED3D = {"J1005": [(parts3d.DISPLAY, (0, 0, parts3d.STANDOFF_H), (0, 0, 0))],
             **{h: [(parts3d.STANDOFF, (0, 0, 0), (0, 0, 0))] for h in DISPLAY_HOLES}}
assert DISPLAY_SIZE == parts3d.LCM[:2] and sorted(DISPLAY_HOLES.values()) == sorted(parts3d.LCM_HOLES)
# The Pico 2 behind the display: pin 1 (USB end, front row) at PICO, the module 21 mm wide from y 34 to 55, its
# courtyard 1.5 mm from that of H7.
PICO = (3.7, 53.39)
HOLES = ["H1", "H2", "H3", "H4", "H5", "H6", "H7", "H8", "H9", "H10", "H11"]
MCU = ["U201", "SW201", "TP202", "R209", "R210", "R211", "R220", "JP201", "JP202", "U202", "C201", "C202"]
PORT_EXPANDER = ["U203", "C203", "U204", "C204", "R201", "R202", "R203", "R204", "R205", "R207", "R208", "JP203"]
MIC = ["J1002", "U1001"] + [f"R{n}" for n in range(1004, 1013)] + [f"C{n}" for n in range(1003, 1008)] + \
    ["C1012", "C1013", "MK1001", "C1016"]
PHONES = ["J1004"] + [f"R{n}" for n in range(1015, 1018)] + [f"C{n}" for n in range(1008, 1012)]
KEY = ["J1003", "R1013", "R1014", "C1014", "C1015"]
CONTROLS = ["SW1001", "SW1002", "SW1003", "R1001", "R1002", "R1003", "C1001", "C1002"]
DISPLAY = ["J1005", "Q1001", "R1022", "R1023", "R1024", "R1027", "C1021", "C1022", "C1023"]
TOUCH = ["U1003", "C1024", "R1028", "R1029", "R1030", "R1031"]   # I2C-SPI bridge of the resistive touch
SPEAKER = ["U1002"] + [f"R{n}" for n in range(1018, 1022)] + [f"C{n}" for n in range(1017, 1021)]
FRONT_SUPPLY = ["U105", "U106", "U107", "L102", "FB103", "TP106", "TP107"] + [f"C{n}" for n in range(118, 130)]
ACCESSORY = ["J903", "U901", "D904", "F901"] + [f"R{n}" for n in range(912, 918)] + \
    [f"C{n}" for n in range(912, 917)]
# the logic of the PA beside the heat sink: clock gates U802, the delay U804 of the enable, the 5 V regulator U805
PA_CONTROL = ["U802", "U804", "U805", "C802", "C803", "C804", "C805", "C806", "C807", "R804", "R805", "R806",
              "TP802", "TP803"]
BANDS = ("80", "40", "20", "10")      # index of the band in the references: K1101 = 80 m, K1131 = 10 m
# v0.3 takes most blocks of v0.2 over unchanged: their parts keep the places the owner gave them on the routed board
# of v0.2 (main, f09f722), which placement-v02.json keeps (relative to the board's top-left corner). v0.3 is 30 mm
# deeper; the blocks at the front and under the display move forward by that much.
V02 = Path(__file__).with_name("placement-v02.json")
FRONT = 30.0

# --------------------------------------------------------------------------- PA of v0.3
# The heat sink SK 04 (97 x 37.5 mm) lies at the front right on five spacers, its rear edge at SINK[1]. The four
# EPC2052 sit 2 mm inside that edge under it, where sim/pa/heat25.py puts them, each with its gate driver right
# beside it; under the sink only parts below 1 mm. Behind the sink every band has a lane of 30.5 mm (a T106 is
# 30.2 mm wide): the drain row right at the sink with the shunt and series capacitors around the drain and the RF
# choke beside them, then the relay at the network's output with the output capacitors, then the T106. From the
# left 40, 80, 11+10 and 20 m, so that the two hot stages (80 m and 11+10 m) lie near the middle of the sink.
SINK = (175.0, 108.0)                  # rear left corner of the heat sink
SINK_SIZE, SINK_GAP = parts3d.SK04_SIZE[:2], parts3d.SINK_Z    # Fischer SK 04 cut to 37.5 mm, its base on the spacers
LANE = {"40": 167.9, "80": 198.4, "10": 228.9, "20": 259.4}    # centre of each band's lane: its T106
T106_Y, RELAY_Y, DRAIN_Y, DIE_Y = 73.07, 92.7, 102.37, SINK[1] + 2.0
DIE_DX = 9.77                          # the die right of its lane centre, the choke on the left; 20 m the other way
CHOKE_RIGHT = ("20",)                  # round, its die left of the lane centre (the sink ends at x 272)
SHUNTS = {"80": "1456", "40": "145", "20": "1", "10": "1"}      # the shunt capacitors C11x1, 4, 5, 6 (design.PA_NET)
# the spacers between the stages and at the front corners of the sink (heat25.py: 4.5 mm inside the rear edge and
# 5 mm from the side edges); MP804 and MP805 can carry a column of the case (design.py, sheet Mechanical)
SPACERS = {"MP801": (195.7, SINK[1] + 4.5), "MP802": (226.2, SINK[1] + 4.5), "MP803": (262.0, SINK[1] + 4.5),
           "MP804": (SINK[0] + 5.0, SINK[1] + 32.5), "MP805": (SINK[0] + 92.0, SINK[1] + 32.5)}


def die_x(b):
    return LANE[b] - DIE_DX if b in CHOKE_RIGHT else LANE[b] + DIE_DX


# the gate loop of a stage, from the die's centre (LAYOUT.md of the board, Gate loops): the driver 2 mm right of the die,
# so that their courtyards just miss; the resistor of OUTH stands right at the driver, the OUTL track runs under its
# body to the resistor of OUTL beside it (11+10 m: the second resistor of OUTH next to the first, the two of OUTL
# beyond them), their G pads at the bottom on the G track back to the die; the 100 nF lies right above VDD with its SK
# pad over the SK link, the 1 uF and the 1 nF of IN- above it. Turn-on loop 3.0 nH, turn-off 3.1 nH with a G track of
# 0.8 mm (the bodies keep 0.2 mm apart, the pads 0.15 mm; the courtyards overlap, DRU_TEXT)
DRV_DX = 2.0
GATE_R_AT = {"R{n}1": (DRV_DX + 1.05, 0.0, 270), "R{n}2": (DRV_DX + 2.15, 0.825, 270)}
GATE_R_10 = {"R841": (DRV_DX + 1.05, 0.0, 270), "R843": (DRV_DX + 2.15, 0.0, 270),
             "R842": (DRV_DX + 3.25, 0.825, 270), "R844": (DRV_DX + 4.35, 0.825, 270)}
DRV_PARTS_AT = {"C{n}1": (DRV_DX - 0.54, -1.1, 180), "C{n}2": (DRV_DX - 0.54, -1.9, 180),
                "C{n}4": (DRV_DX - 0.54, -2.75, 180), "R{n}5": (DRV_DX, 3.4, 0)}


def pa_stages():
    """The stages under the heat sink. The die turned so that its gate and Kelvin source face its gate driver on the
    right: SK runs straight from the die to the driver's GND ball; the gate resistors stand upright right of the
    driver (GATE_R_AT), the supply capacitors and the 1 nF of IN- above the driver at VDD, the 33 ohm of IN+ below the
    G track. The drain leaves the die towards the rear, into the drain row. The temperature sensor U803 sits on the
    ground copper 2 mm in front of the sink's middle (heat25.py)."""
    sx, sy = SINK
    fixed = {"HS801": (sx + 48.5, sy + 18.75, 0), "U803": (sx + 48.5, sy + 39.5, 0), "C808": (sx + 53.5, sy + 39.5, 0),
             **{r: (x, y, 0) for r, (x, y) in SPACERS.items()}}
    for i, b in enumerate(BANDS):
        n, xl, xd, y = f"8{i + 1}", LANE[b], die_x(b), DIE_Y
        fixed[f"Q{n}1"] = (xd, y, 180)
        fixed[f"U{n}1"] = (xd + DRV_DX, y, 0)
        for r, (dx, dy, o) in {**(GATE_R_10 if b == "10" else GATE_R_AT), **DRV_PARTS_AT}.items():
            fixed[r.format(n=n)] = (xd + dx, y + dy, o)
        # the RF choke lies along the drain row, its hot pin 2 towards the drain, the drain test point above that
        # pin; the 10 nF..47 nF at its cold end (20 m: in front of the relay, nearer to its choke than the lane's
        # left part)
        if b in CHOKE_RIGHT:
            fixed[f"L{n}1"], fixed[f"TP{n}1"], fixed[f"C{n}3"] = \
                (xl + 5.19, DRAIN_Y, 180), (xl + 1.38, 97.0, 0), (xl - 1.35, RELAY_Y, 90)
        else:
            fixed[f"L{n}1"], fixed[f"TP{n}1"], fixed[f"C{n}3"] = \
                (xl - 5.39, DRAIN_Y, 0), (xl - 1.58, 97.0, 0), (xl - 9.2, 96.0, 90)
    return fixed


def pa_networks():
    """Class E networks, one lane per band. The shunt and series capacitors lie in two columns of three right at the
    die: their drain pads face each other across a strip of copper that runs straight down to the die's drain, the
    column on the side of the T106 holds the series capacitors, whose other ends lead to its pad 1. The T106 lies
    flat with its pads towards the sink; the output capacitors stand at its pad 2, beside them the relay, turned so
    that its contacts 24 and 14 face the T106 and its coil the drain row."""
    fixed = {}
    for i, b in enumerate(BANDS):
        xl, xd = LANE[b], die_x(b)
        fixed[f"L11{i}1"] = (xl, T106_Y, 0)
        fixed[f"K11{i}1"] = (xl + 10.55, RELAY_Y, 180)
        fixed[f"C11{i}3"], fixed[f"C11{i}8"] = (xl + 4.3, RELAY_Y, 270), (xl + 1.5, RELAY_Y, 270)
        rows = (DRAIN_Y - 2.79, DRAIN_Y, DRAIN_Y + 2.79)
        left, right = (xd - 2.55, 180), (xd + 2.55, 0)      # drain pads (pin 1) towards the strip in the middle
        near, far = (right, left) if b in CHOKE_RIGHT else (left, right)
        # the series capacitors take the near column's two rows away from the die, the shunt capacitors the row at
        # the die and then the far column from the die outwards: the shunt capacitance as close to the drain as it goes
        slots = [(near, y) for y in rows] + [(far, y) for y in reversed(rows)]
        refs = [f"C11{i}2", f"C11{i}7"] + [f"C11{i}{k}" for k in SHUNTS[b]]
        for r, ((x, o), y) in zip(refs, slots):
            fixed[r] = (x, y, o)
    return fixed


def lowpass_bank():
    """Low-pass bank of T68 toroids: two bands per row, 10 and 20 m along the rear edge, 40 and 80 m behind the PA
    lanes, each band 45.7 mm long. The relay sits at the band's left end, turned so that contact 14 faces the ladder;
    the three toroids stand crosswise with the shunt capacitors between them, L1 and L3 with pad 1 at the top and L2
    the other way round, so that each junction has its two pads and its capacitor on the same side: C1 high between
    the relay and L1, C2 low between L1 and L2, C3 high between L2 and L3, C4 low after L3. The ladder's far end comes
    back to contact 24 on B.Cu (hardware/osw-25w/LAYOUT.md)."""
    fixed = {}
    spots = {"10": (175.3, 3.0), "20": (221.8, 3.0), "40": (175.3, 23.52), "80": (221.8, 23.52)}
    for b, (x0, y0) in spots.items():
        i = BANDS.index(b)
        yc, xr = y0 + 9.86, x0 + 4.7                        # 9.86: half a T68 standing crosswise
        fixed[f"K12{i}1"] = (xr, yc, 180)
        step = 3.51 + GAP + 1.2                             # toroid's half width, gap, capacitor's half width
        x = xr + 4.7 + GAP + 1.2
        for k, (ref, rot, high) in enumerate((("C12{}1", 90, True), ("L12{}1", 270, None), ("C12{}2", 270, False),
                                             ("L12{}2", 90, None), ("C12{}3", 90, True), ("L12{}3", 270, None),
                                             ("C12{}4", 270, False))):
            dy = 0 if high is None else (-5.0 if high else 5.0)
            fixed[ref.format(i)] = (x, yc + dy, rot)
            x += step
    return fixed


# the envelope converter beside the networks: the half bridge at the top left, its switching node straight into
# L701; C704 on the left, L702 below L701, C705 and the current sense R703 at the bottom right, where V_ENV leaves
# towards the RF chokes of the lanes. Its small parts may reach left into the free space in front of the codec and
# under the right end of the display (parts there up to 7 mm only)
ENVELOPE = {"L701": (140.2, 64.6, 0), "Q701": (124.2, 59.9, 180), "Q702": (124.2, 67.5, 0),
            # the input capacitors from the high side's drain (+VIN, above) to the low side's source (GND, below),
            # the 100 nF one next to the transistors
            "C713": (119.25, 63.5, 270), "C703": (116.5, 63.5, 270), "C708": (113.15, 63.5, 270),
            "C709": (109.8, 63.5, 270), "C710": (106.45, 63.5, 270),
            # the half-bridge driver above them with HB, HO and HS towards the high side, whose gate is its corner
            # next to L701: the bootstrap capacitor at HB/HS (HO passes between its pads), the gate resistor of the
            # high side above its gate, VDD's capacitors under the driver with R706 from +VIN; the gate resistor of
            # the low side at its gate, the snubber (DNP) and the test point of the switching node under it
            "U701": (116.3, 55.7, 180), "C711": (121.4, 55.065, 90), "R707": (124.2, 55.065, 0),
            "C701": (114.4, 59.75, 0), "C702": (118.0, 59.75, 180), "R706": (109.9, 59.85, 0),
            "R708": (119.6, 68.4, 270), "R709": (125.8, 72.0, 180), "C712": (121.7, 72.0, 180),
            "TP701": (126.3, 74.7, 0),
            # the pull-downs of the driver's inputs beside it; D701 (VENV_F to +VIN when the load drops away) at the
            # output filter
            "R701": (108.4, 57.3, 0), "R702": (104.6, 57.3, 0), "D701": (131.5, 105.4, 0),
            # the divider of V_ENV for the ADC (VENV_SENSE on one line, C707 at its end) and V_ENV's test point
            "R704": (123.0, 105.75, 270), "R705": (120.5, 105.75, 90), "C707": (126.0, 105.75, 90),
            "TP702": (117.2, 104.6, 0),
            # the current monitor at the sense resistor (IN+ next to its VENV_F end), its supply capacitor beside it
            "U702": (140.8, 105.4, 180), "C706": (137.6, 105.4, 90),
            "L702": (142.3, 87.0, 270), "C704": (128.2, 78.3, 270), "C705": (149.6, 100.2, 180),
            "R703": (147.0, 105.4, 0)}
DISPLAY_HOLE_AT = {h: (DISPLAY_AT[0] + dx, DISPLAY_AT[1] + dy, 0) for h, (dx, dy) in DISPLAY_HOLES.items()}

# (name, members: a sheet or a list of references, area (x0, y0, x1, y1) in mm from the board's top-left corner,
#  how the sheet's arrangement is turned to fit the signal flow on the board, fixed parts {ref: (x, y, orientation)},
#  offset of the places taken over from placement-v02.json or None). Transforms: fx/fy mirror, r90 turns left into
# bottom (signal flow upwards), r270 turns left into top.
GROUPS = [
    # H1 and H2 in the rear corners, H3, H5, H7 and H8 under the display (H8 only for the display), H6 in front of
    # the encoder; at the front right the spacer MP805 of the heat sink takes the place of H4; H9 beside the antenna
    # jack, H10 on the rear edge, H11 between the low-pass bank and the networks (sim/mech, 27 December 2026)
    ("Holes", HOLES, (0, 0, W, H), "", {"H1": (4, 4, 0), "H2": (W - 4, 4, 0), "H4": (W - 4, 50.5, 0),
                                       "H6": (135.5, H - 4, 0), "H9": (178, 4, 0), "H10": (119, 4, 0),
                                       "H11": (216, 52.5, 0),
                                        **DISPLAY_HOLE_AT}, None),
    # the blocks along the rear edge as on v0.2
    ("MCU", MCU, (0, 31, 64, 57), "", {}, (0, 0)),
    # the input fuse and the reverse-polarity P-FET of v0.3 (larger than the fuse and the diode of v0.2) in the free
    # space right of the 5 V regulator: VIN_RAW from the jacks through F101 into the tab of Q101, its gate parts
    # beside its pins
    ("Power", "Power", (0, 0, 60, 31), "", {"F101": (52.5, 4.0, 0), "Q101": (54.0, 13.5, 0),
                                            "D104": (45.9, 13.75, 90), "R103": (50.5, 8.5, 0)}, (0, 0)),
    ("Codec", "Codec", (64, 33, 84, 57), "", {}, (0, 0)),
    ("Synthesizer", "Synthesizer", (84, 33, 104, 57), "", {}, (0, 0)),
    # R207 (the pull-down of TR) and JP203 (the 11 m lock) leave their places of v0.2 above the high side of the
    # envelope converter to its driver
    ("Port expander", PORT_EXPANDER, (104, 33, 122, 57), "", {"R207": (107.5, 51.5, 90), "JP203": (108.6, 54.6, 0)},
     (0, 0)),
    ("Receiver", "Receiver", (72, 0, 122, 33), "fx", {}, (0, 0)),
    ("Band-pass", "Band-pass", (122, 0, 150, 40), "", {}, (0, 0)),
    ("Relay driver", ["U205", "C205"] + [f"R{n}" for n in range(212, 220)], (122, 40, 150, 52), "", {}, (0, 0)),
    # v0.3 has larger resistors in the coupler and the receive tap (2512 for 25 W): R901 and R902 in a row under
    # the coupler's toroid, their CPL_V ends meeting in the middle (the junction of v0.2, there under the toroid),
    # their ends to CPL_A and CPL_B equally long from the secondary; R908 beside the antenna socket, R911 again at
    # contact 24 of the T/R relay
    ("RF out", "RF out", (150, 0, 175, 56), "fy",
     {"R901": (166.4, 27.0, 180), "R902": (158.6, 27.0, 0), "R908": (153.25, 2.5, 180), "R911": (173.6, 49.7, 90),
      "R918": (174.1, 13.5, 90), "R919": (150.9, 13.5, 90)}, (0, 0)),
    ("Low-pass", "Low-pass", (175, 0, W, 44), "", lowpass_bank(), None),
    ("PA networks", "PA networks", (152.5, 57, W, 107.5), "", pa_networks(), None),
    ("PA", "PA", (175, 106.5, W, H), "", pa_stages(), None),
    # beside the sink, behind the buttons
    ("PA control", PA_CONTROL, (152.5, 106.5, 174.5, 122.8), "",
     {"U802": (158.0, 110.5, 90), "U805": (163.4, 118.5, 0)}, None),
    ("Envelope", "Envelope", (96, 52.6, 152.3, 107.8), "", ENVELOPE, None),
    # the accessory port behind the encoder: the box header lies along the edge, its parts around it
    ("Accessory", ACCESSORY, (110, 108, 152.3, 122.8), "", {"J903": (118.0, 117.0, 90)}, None),
    # under the display and along the front edge as on v0.2, 30 mm further forward
    ("Front supply", FRONT_SUPPLY, (16, 90, 44, 120), "", {}, (0, FRONT)),
    ("Display", DISPLAY, (6, 92, 16, 120), "", {}, (0, FRONT)),
    ("Touch", TOUCH, (6, 122, 26, 140), "", {}, (0, FRONT)),
    ("Speaker", SPEAKER, (44, 90, 72, 120), "", {}, (0, FRONT)),
    ("Microphone", MIC, (24, H - 28, 50, H), "", {}, (0, FRONT)),
    ("Phones", PHONES, (50, H - 28, 74, H), "", {}, (0, FRONT)),
    ("Key", KEY, (74, H - 28, 94, H), "", {}, (0, FRONT)),
    ("Speaker terminal", ["J1006"], (109, 126, 122, H - 2), "", {}, (0, FRONT)),
    ("Controls", CONTROLS, (124, H - 28, 172, H), "", {}, (0, FRONT)),
]
JACKS = ["J1002", "J1004", "J1003"]
SOLID_GND = []                      # through-hole pads whose ground connection must not use thermal spokes
# Rule area beyond the antenna end of the Pico, as wide as the module, up to the codec: no copper and no parts, so
# that a Pico 2 W can be tried. Its datasheet wants the antenna at the board edge with nothing near it; the Pico
# footprint keeps copper out under the antenna (9 x 14 mm).
ANTENNA_AREA = (PICO[0] + 50.13, PICO[1] - 19.39, PICO[0] + 58.3, PICO[1] + 1.61)

# --------------------------------------------------------------------------- net classes
# name: (track, clearance, via diameter, via drill, colour, nets); the nets are full names as the PCB shows them
CLASSES = {
    "PA_HV": (0.6, 0.6, 0.8, 0.4, "rgb(230, 30, 30)",
              [f"/PA{b}_D" for b in BANDS] + [f"/PA networks/PA{b}_S" for b in BANDS]),
    "RF_PWR": (0.8, 0.6, 0.8, 0.4, "rgb(255, 130, 0)",
               ["/PA_OUT", "/LPF_IN", "/LPF_OUT", "/RF out/ANT"] + [f"/PA networks/PA{b}_O" for b in BANDS]
               + [f"/Low-pass/LPF{b}_{n}" for b in BANDS for n in ("I", "2", "3", "O")]),
    # about 3 A at a 25 W carrier, up to 7 A for milliseconds into SWR 3: 2 mm, on the outer layers only
    "HighCurrent": (2.0, 0.25, 0.8, 0.4, "rgb(170, 110, 40)",
                    ["+VIN", "/Power/VIN_RAW", "/Power/VIN_F", "/Envelope/ENV1", "/Envelope/VENV_F", "/VENV"]),
    # the switch nodes of both bucks: they carry the current too, but radiate with their copper; short, 1.2 mm
    "Switch": (1.2, 0.25, 0.8, 0.4, "rgb(140, 80, 20)", ["/Power/SW_5VF", "/Envelope/SW_ENV"]),
    "RF_SIG": (0.36, 0.3, 0.6, 0.3, "rgb(0, 170, 255)",
               ["/RX_RF", "/RF out/RX_PATH", "/RF out/TAP1", "/RF out/TAP_ATT", "/RF out/CPL_A", "/RF out/CPL_B",
                "/RF out/CPL_V", "/BPF_OUT", "/Receiver/QSD_IN"]
               + [f"/Band-pass/BPF{b}_{n}" for b in BANDS for n in ("I", "1", "O")]),
    "Clock": (0.25, 0.25, 0.6, 0.3, "rgb(70, 90, 255)",
              ["/CLK_RX", "/CLK_TX", "/CLK_MON", "/Synthesizer/CLK0_RAW", "/Synthesizer/CLK2_RAW",
               "/Synthesizer/TCXO_OUT", "/Synthesizer/XA", "/Synthesizer/XA_DRV", "/Receiver/LO_RX0",
               "/Receiver/LO_RX1", "/Receiver/LO_RX1N", "/MCU/CLK_5VF", "/SYNC_5VF", "/CODEC_SCKI", "/I2S_BCK",
               "/ENV_PWM_H", "/ENV_PWM_L", "/Envelope/GATE_H", "/Envelope/GATE_L", "/MCU/LCD_SCK", "/DISP_SCK"]
              + [f"/PA/{n}{b}" for b in BANDS for n in ("CK", "IN")]),
    # the gate loops of the PA stages: short and wide, between the 0.4 mm balls of the LMG1020
    "Gate": (0.3, 0.2, 0.6, 0.3, "rgb(150, 60, 255)",
             [f"/PA/{n}{b}" for b in BANDS for n in ("G", "OH", "OL", "SK")]),
    "Analog": (0.25, 0.25, 0.6, 0.3, "rgb(0, 160, 60)",
               ["/Receiver/QSD_0", "/Receiver/QSD_90", "/Receiver/QSD_180", "/Receiver/QSD_270", "/Receiver/I_P",
                "/Receiver/I_N", "/Receiver/Q_P", "/Receiver/Q_N", "/Receiver/I_AMP", "/Receiver/Q_AMP",
                "/Receiver/VBIAS", "/RX_I", "/RX_Q", "/Codec/VCOM", "/DAC_IP", "/Front/MIC_RAW", "/Front/MIC_AC",
                "/Front/MIC_AMP", "/Front/MIC_FB", "/Front/MIC_FBC", "/MIC_ADC", "/Front/VMID", "/Front/AF1",
                "/Front/MIC_INT", "/Front/SPK_IN", "/Front/SPK_AC", "/Front/SPK_N", "/Front/SPK_BYP",
                "/Front/AF_FILT", "/Front/AF_OUT", "/Front/AF_AC", "/Front/PHONES", "/VENV_SENSE", "/VIN_SENSE",
                "/I_PA", "/TEMP_PA", "/FWD", "/REF", "/RF out/FWD_DET", "/RF out/REF_DET"]),
    "Power": (0.5, 0.2, 0.8, 0.4, "rgb(200, 150, 0)",
              ["+5V", "+5VA", "+3.3VA", "+3V3", "/VSYS", "/MCU/3V3_EXT", "/Power/5V_LDO_IN", "/Power/5VF_IN",
               "/Synthesizer/TCXO_VDD", "/Front/MIC_VCC", "+5VF", "+3V3F", "/Front/SPK_O1", "/Front/SPK_O2",
               "/Front/LCD_LED", "/RF out/ACC_5V", "+5VP"]),
}
DEFAULT = (0.2, 0.2, 0.6, 0.3)
TRACK_WIDTHS = [0.2, 0.25, 0.36, 0.5, 0.8, 1.0, 1.2, 1.5, 2.0, 3.0]
VIAS = [(0.6, 0.3), (0.8, 0.4)]
RULES = {
    "max_error": 0.005, "min_clearance": 0.15, "min_connection": 0.0, "min_copper_edge_clearance": 0.5,
    "min_groove_width": 0.0, "min_hole_clearance": 0.25, "min_hole_to_hole": 0.5,
    "min_microvia_diameter": 0.2, "min_microvia_drill": 0.1, "min_resolved_spokes": 2,
    "min_silk_clearance": 0.0, "min_text_height": 0.8, "min_text_thickness": 0.12,
    "min_through_hole_diameter": 0.3, "min_track_width": 0.15, "min_via_annular_width": 0.13,
    "min_via_diameter": 0.5, "solder_mask_to_copper_clearance": 0.0, "use_height_for_length_calcs": True}

DRU_TEXT = """(version 1)
# Custom rules of OSW v0.3, on top of the net classes in osw.kicad_pro.
# Written by hardware/tools/schgen/board.py and explained in hardware/osw-25w/LAYOUT.md.

# In1 is the reference plane of every signal: no tracks on it, only the ground zone.
(rule "In1 is the ground plane"
\t(layer "In1.Cu")
\t(constraint disallow track))

# The spacers of the heat sink (Würth WA-SMST, KiCad's land pattern): their pad ring reaches the edge of the 4.4 mm
# hole, which the spacer's collar fills.
(rule "Heat sink spacers: the pad ring reaches the hole"
\t(constraint hole_clearance (min 0mm))
\t(condition "A.memberOfFootprint('MP80?') && B.memberOfFootprint('MP80?')"))

# Fine-pitch packages: their pins are closer than the net class clearances (MSOP-10 0.15 mm, TSSOP-10 0.2 mm,
# VSSOP-8 0.15 mm; the LMG1020 0.17 mm between its balls, the EPC2052 0.22 mm between its bumps, where the drain's
# 0.6 mm cannot apply). Not for zones: the ground pour keeps its 0.3 mm.
(rule "Fine-pitch pins of U301, U204, U901, the PA dies and their gate drivers"
\t(constraint clearance (min 0.15mm))
\t(condition "A.Type != 'Zone' && B.Type != 'Zone' && ((A.intersectsCourtyard('U301') && B.intersectsCourtyard('U301')) || (A.intersectsCourtyard('U204') && B.intersectsCourtyard('U204')) || (A.intersectsCourtyard('U901') && B.intersectsCourtyard('U901')) || (A.intersectsCourtyard('Q811') && B.intersectsCourtyard('Q811')) || (A.intersectsCourtyard('Q821') && B.intersectsCourtyard('Q821')) || (A.intersectsCourtyard('Q831') && B.intersectsCourtyard('Q831')) || (A.intersectsCourtyard('Q841') && B.intersectsCourtyard('Q841')) || (A.intersectsCourtyard('U811') && B.intersectsCourtyard('U811')) || (A.intersectsCourtyard('U821') && B.intersectsCourtyard('U821')) || (A.intersectsCourtyard('U831') && B.intersectsCourtyard('U831')) || (A.intersectsCourtyard('U841') && B.intersectsCourtyard('U841')))"))

# The gate loop of each stage: the driver, its capacitors and the gate resistors sit closer than their courtyards
# allow (the LMG1020's has 0.5 mm around its body), their bodies at least 0.2 mm apart (board.py, GATE_R_AT). A
# negative courtyard clearance lets the courtyards of one stage's parts overlap.
(rule "Gate loops: the parts of a stage may overlap their courtyards"
\t(constraint courtyard_clearance (min -2mm))
\t(condition "(A.Reference == '?81?' && B.Reference == '?81?') || (A.Reference == '?82?' && B.Reference == '?82?') || (A.Reference == '?83?' && B.Reference == '?83?') || (A.Reference == '?84?' && B.Reference == '?84?')"))
"""

# JLCPCB JLC04161H-7628: 1.6 mm, 7628 prepreg; check against JLCPCB's current table before ordering
STACKUP = [("F.Cu", 0.035), ("prepreg", 0.2104, 4.4), ("In1.Cu", 0.0152), ("core", 1.065, 4.6),
           ("In2.Cu", 0.0152), ("prepreg", 0.2104, 4.4), ("B.Cu", 0.035)]


def mm(x, y):
    return pcbnew.VECTOR2I(pcbnew.FromMM(X0 + x), pcbnew.FromMM(Y0 + y))


def digest(lines):
    return hashlib.sha256("\n".join(lines).encode("utf-8")).hexdigest()


def guard():
    """Refuse to overwrite edits made in KiCad since the last run, except the designators: capture() takes those
    into DESIGNATORS first. With --force every other edit is discarded."""
    if not PCB.exists():
        return
    stamps = json.loads(STAMP.read_text(encoding="utf-8")) if STAMP.exists() else {}
    board, edits = None, []
    if stamps.get(RULES_KEY) != digest(rules()):
        edits.append("net classes or design rules (Board Setup)")
    if stamps.get(PCB.name) != k.sha(PCB):
        board = pcbnew.LoadBoard(str(PCB))
        if stamps.get(LAYOUT_KEY) != digest(layout(board, PCB)):
            edits.append("the board beyond its designators (footprints, tracks, zones, drawings or other texts)")
    if LAYOUT_KEY not in stamps:
        edits = ["generated.json has no stamps of the layout and the rules yet (board.py of before 10 December 2026)"]
    if edits and "--force" not in sys.argv:
        sys.exit("edited in KiCad since the last run: " + "; ".join(edits) + ". --force discards that, the "
                 "designators moved in KiCad stay.")
    if board is not None:
        capture(board)


# --------------------------------------------------------------------------- texts
def mm6(v):
    return round(pcbnew.ToMM(v), 6) + 0.0


def nm(v):
    """mm to KiCad's units, rounded: pcbnew.FromMM truncates, which loses a nanometre on the way back."""
    return int(round(v * 1e6))


def text_size(t, size):
    t.SetTextSize(pcbnew.VECTOR2I(nm(size[0]), nm(size[1])))
    t.SetTextThickness(nm(size[2]))


def default_texts(f):
    """The owner's text sizes on a new footprint: designator, value and the ${REFERENCE} text on F.Fab."""
    text_size(f.Reference(), REF_SILK)
    text_size(f.Value(), VALUE_FAB)
    for g in f.GraphicalItems():
        if isinstance(g, pcbnew.PCB_TEXT) and g.GetText() == "${REFERENCE}" and g.GetLayer() == pcbnew.F_Fab:
            text_size(g, REF_FAB)


def designator(f):
    """The designator of footprint f as DESIGNATORS keeps it: position and angle relative to the footprint."""
    r = f.Reference()
    p, s = r.GetFPRelativePosition(), r.GetTextSize()
    angle = round((r.GetTextAngleDegrees() - f.GetOrientationDegrees()) % 360, 3) % 360
    return {"at": [mm6(p.x), mm6(p.y)], "angle": angle, "size": [mm6(s.x), mm6(s.y)], "stroke": mm6(r.GetTextThickness()),
            "layer": pcbnew.BOARD.GetStandardLayerName(r.GetLayer()), "hidden": not r.IsVisible(),
            "justify": [int(r.GetHorizJustify()), int(r.GetVertJustify())], "upright": r.IsKeepUpright(),
            "mirrored": r.IsMirrored(), "bold": r.IsBold(), "italic": r.IsItalic()}


_base = {}


def default_designator(fpid, orientation):
    """The designator board.py gives a new footprint at this orientation."""
    if (fpid, orientation) not in _base:
        f = load(fpid)
        f.SetOrientationDegrees(orientation)
        default_texts(f)
        _base[(fpid, orientation)] = designator(f)
    return _base[(fpid, orientation)]


def set_designator(f, e):
    """Give the designator of footprint f what DESIGNATORS keeps for it: the keys that differ from the default."""
    r = f.Reference()
    for key, fn in (("upright", r.SetKeepUpright), ("mirrored", r.SetMirrored), ("bold", r.SetBold),
                    ("italic", r.SetItalic)):
        if key in e:
            fn(e[key])
    if "layer" in e:
        r.SetLayer(f.GetBoard().GetLayerID(e["layer"]))
    if "hidden" in e:
        r.SetVisible(not e["hidden"])
    if "justify" in e:
        r.SetHorizJustify(e["justify"][0])
        r.SetVertJustify(e["justify"][1])
    if "at" in e:
        r.SetFPRelativePosition(pcbnew.VECTOR2I(nm(e["at"][0]), nm(e["at"][1])))
    if "angle" in e:
        r.SetTextAngleDegrees((f.GetOrientationDegrees() + e["angle"]) % 360)
    if "size" in e:
        r.SetTextSize(pcbnew.VECTOR2I(nm(e["size"][0]), nm(e["size"][1])))
    if "stroke" in e:
        r.SetTextThickness(nm(e["stroke"]))


def load_designators():
    return json.loads(DESIGNATORS.read_text(encoding="utf-8")) if DESIGNATORS.exists() else {}


def capture(board):
    """Take the designators of the board into DESIGNATORS: each one that differs from the default of board.py, with
    its footprint, so that it falls back to the default when the footprint changes. A footprint on the back keeps
    its entry (board.py flips only those of BOTTOM; the guard refuses one flipped in KiCad, --force puts it back)."""
    old, table = load_designators(), {}
    for f in board.GetFootprints():
        ref, fpid = f.GetReference(), f.GetFPIDAsString()
        if f.GetLayer() != pcbnew.F_Cu:
            if ref in old:
                table[ref] = old[ref]
            continue
        base = default_designator(fpid, f.GetOrientationDegrees())
        e = {key: v for key, v in designator(f).items() if v != base[key]}
        if e:
            table[ref] = {"fp": fpid, **e}
    rows = [f" {json.dumps(r)}: {json.dumps(table[r])}" for r in sorted(table, key=natural)]
    DESIGNATORS.write_text("{\n" + ",\n".join(rows) + "\n}\n" if rows else "{}\n", encoding="utf-8", newline="\n")
    changed = sorted((r for r in set(table) | set(old) if table.get(r) != old.get(r)), key=natural)
    if changed:
        print(f"designators taken over from KiCad: {len(changed)} ({', '.join(changed[:10])}"
              f"{', ...' if len(changed) > 10 else ''})")


# --------------------------------------------------------------------------- stamps
def layout(b, path):
    """The board as lines of text without its designators and zone fills: guard() compares their hash with the last
    run's, so that moved designators are taken over and any other edit made in KiCad stops the run."""
    def xy(v):
        return f"{v.x},{v.y}"

    def box(item):
        r = item.GetBoundingBox()
        return f"{r.GetX()},{r.GetY()},{r.GetWidth()},{r.GetHeight()}"

    def item(g):
        if isinstance(g, pcbnew.PCB_TEXT):                    # board texts, footprint fields and texts
            s = g.GetTextSize()
            return (f"text {g.GetText()!r} {g.GetLayer()} {xy(g.GetPosition())} {g.GetTextAngleDegrees():.3f} "
                    f"{s.x},{s.y},{g.GetTextThickness()} {int(g.IsVisible())} {int(g.IsMirrored())}")
        if isinstance(g, pcbnew.PCB_SHAPE):
            return (f"shape {g.GetShape()} {g.GetLayer()} {xy(g.GetStart())} {xy(g.GetEnd())} {g.GetWidth()} "
                    f"{g.GetFillMode()} {box(g)}")
        return f"{g.GetClass()} {g.GetLayer()} {box(g)}"

    def zone(z):
        o = z.Outline()
        keep = "".join(str(int(getattr(z, f"GetDoNotAllow{n}")()))
                       for n in ("Footprints", "Pads", "Tracks", "Vias", "ZoneFills"))
        return (f"zone {z.GetZoneName()!r} {z.GetNetname()} {z.GetLayerSet().FmtHex()} {z.GetAssignedPriority()} "
                f"{int(z.GetIsRuleArea())} {keep} {z.GetLocalClearance()} {z.GetMinThickness()} "
                f"{z.GetPadConnection()} {z.GetThermalReliefGap()} {z.GetThermalReliefSpokeWidth()} "
                f"{z.GetIslandRemovalMode()} " + " ".join(xy(o.CVertex(i)) for i in range(o.TotalVertices())))

    text = path.read_text(encoding="utf-8")                   # paper, title block, layers, setup with stack-up
    cut = [i for i in (text.find("\n\t(net "), text.find("\n\t(footprint ")) if i > 0]
    out = ["head " + " ".join(text[text.find("(general"):min(cut) if cut else len(text)].split())]
    for f in sorted(b.GetFootprints(), key=lambda f: natural(f.GetReference())):
        out.append(f"footprint {f.GetReference()} {f.GetFPIDAsString()} {f.GetPath().AsString()} "
                   f"{xy(f.GetPosition())} {f.GetOrientationDegrees():.3f} {f.GetLayer()} {int(f.IsLocked())} "
                   f"{int(f.IsDNP())} {f.GetAttributes()}")
        rows = [item(g) for g in f.GetFields() if not g.IsReference()] + [item(g) for g in f.GraphicalItems()]
        rows += [f"pad {p.GetNumber()} {p.GetNetname()} {p.GetAttribute()} {p.GetLocalZoneConnection()} {box(p)}"
                 for p in f.Pads()]
        rows += [zone(z) for z in f.Zones()]
        out += ["  " + r for r in sorted(rows)]
    rest = [item(g) for g in b.GetDrawings()] + [zone(z) for z in b.Zones()]
    for t in b.GetTracks():
        t = t.Cast()
        if isinstance(t, pcbnew.PCB_VIA):
            rest.append(f"via {t.GetNetname()} {xy(t.GetPosition())} {t.GetDrillValue()} {box(t)}")
        else:
            rest.append(f"{t.GetClass()} {t.GetNetname()} {t.GetLayer()} {xy(t.GetStart())} {xy(t.GetEnd())} "
                        f"{t.GetWidth()} {box(t)}")
    rest += [f"group {g.GetName()!r} {len(g.GetItems())}" for g in b.Groups()]
    return out + sorted(rest)


def rules():
    """What write_rules() puts into the project, and the custom rules, as lines of text. KiCad sorts the net classes
    its own way and adds its defaults to the project file; neither counts as an edit."""
    pro = json.loads(PRO.read_text(encoding="utf-8")) if PRO.exists() else {}
    ns, dsg = pro.get("net_settings") or {}, (pro.get("board") or {}).get("design_settings") or {}
    keys = sorted(netclass("", 0, 0, 0, 0, "", 0))
    out = [f"class {json.dumps([c.get(key) for key in keys])}"
           for c in sorted(ns.get("classes") or [], key=lambda c: str(c.get("name")))]
    out += sorted(f"pattern {p.get('netclass')} {p.get('pattern')}" for p in ns.get("netclass_patterns") or [])
    out.append("rules " + json.dumps([(dsg.get("rules") or {}).get(key) for key in sorted(RULES)]))
    out.append("widths " + json.dumps(dsg.get("track_widths")))
    out.append("vias " + json.dumps(dsg.get("via_dimensions")))
    out.append("dru " + (k.sha(DRU) if DRU.exists() else "-"))
    return out


# --------------------------------------------------------------------------- schematic
def netlist():
    """Components {ref: dict} and pin nets {(ref, pin): net} of the schematic."""
    with tempfile.TemporaryDirectory() as td:
        out = Path(td) / "osw.net"
        subprocess.run([k.KICAD_CLI, "sch", "export", "netlist", "-o", str(out), str(PRJ / f"{NAME}.kicad_sch")],
                       check=True, capture_output=True)
        t = k.parse(out.read_text(encoding="utf-8"))
    comps = {}
    for c in k.find(k.first(t, "components"), "comp"):
        ref = str(k.first(c, "ref")[1])
        props = {str(k.first(p, "name")[1]): (str(k.first(p, "value")[1]) if k.first(p, "value") else "")
                 for p in k.find(c, "property")}
        fields = {}
        for f in k.find(k.first(c, "fields") or [], "field"):
            fields[str(k.first(f, "name")[1])] = str(f[2]) if len(f) > 2 else ""
        sp = k.first(c, "sheetpath")
        comps[ref] = {
            "value": str(k.first(c, "value")[1]),
            "fp": str(k.first(c, "footprint")[1]),
            "fields": fields,
            "sheet": str(k.first(sp, "names")[1]).strip("/"),
            "path": str(k.first(sp, "tstamps")[1]) + str(k.first(c, "tstamps")[1]),
            "sheetname": props.get("Sheetname", ""),
            "sheetfile": props.get("Sheetfile", ""),
            "dnp": "dnp" in props,
        }
    pinnet = {}
    for n in k.find(k.first(t, "nets"), "net"):
        name = str(k.first(n, "name")[1])
        for node in k.find(n, "node"):
            pinnet[(str(k.first(node, "ref")[1]), str(k.first(node, "pin")[1]))] = name
    return comps, pinnet


def sheet_positions():
    """Position and rotation of unit 1 of every symbol on its sheet: {ref: (x, y, rot, lib_id, in_bom)}."""
    pos = {}
    for f in PRJ.glob("*.kicad_sch"):
        for s in k.find(k.parse(f.read_text(encoding="utf-8")), "symbol"):
            lib = k.first(s, "lib_id")
            if not lib:
                continue
            ref = [str(p[2]) for p in k.find(s, "property") if p[1] == "Reference"][0]
            unit = k.first(s, "unit")
            if ref.startswith("#") or (unit and int(unit[1]) != 1):
                continue
            at = k.first(s, "at")
            bom = k.first(s, "in_bom")
            pos[ref] = (float(at[1]), float(at[2]), int(float(at[3])) % 360 if len(at) > 3 else 0, str(lib[1]),
                        not bom or bom[1] == "yes")
    return pos


# --------------------------------------------------------------------------- footprints
def libpath(lib):
    return str(HW / "lib" / "osw.pretty") if lib == "osw" else str(Path(k.FPDIR) / f"{lib}.pretty")


def load(fpid):
    lib, name = fpid.split(":", 1)
    f = pcbnew.FootprintLoad(libpath(lib), name)
    if f is None:
        sys.exit(f"footprint not found: {fpid}")
    f.SetFPID(pcbnew.LIB_ID(lib, name))
    return f


_court = {}


def courtyard(fpid):
    """Courtyard box of a footprint at orientation 0, relative to its anchor [mm]."""
    if fpid not in _court:
        f = load(fpid)
        cy = f.GetCourtyard(pcbnew.F_CrtYd)
        bb = cy.BBox() if cy.OutlineCount() else f.GetBoundingBox(False)
        _court[fpid] = tuple(pcbnew.ToMM(v) for v in (bb.GetLeft(), bb.GetTop(), bb.GetRight(), bb.GetBottom()))
    return _court[fpid]


def turn(box, rot):
    """Box turned by rot (0/90/180/270, counter-clockwise on screen) about the anchor."""
    x0, y0, x1, y1 = box
    return {0: (x0, y0, x1, y1), 90: (y0, -x1, y1, -x0), 180: (-x1, -y1, -x0, -y0), 270: (-y1, x0, -y0, x1)}[rot % 360]


def pcb_rotation(ref, comp, sch):
    """Two-pin parts lie like their symbol: the resistor, capacitor and inductor symbols stand upright at 0°,
    their footprints lie flat; diode symbols lie flat. Everything else keeps orientation 0."""
    if ref.startswith(("TP", "H", "J", "SW", "SH", "Y", "X")) or ref not in sch:
        return 0
    rot, lib = sch[ref][2], sch[ref][3]
    if comp["npads"] != 2:
        return 0
    upright = rot in (90, 270) if lib.startswith("Device:D") or lib.startswith("Diode:") else rot in (0, 180)
    return 90 if upright else 0


# --------------------------------------------------------------------------- placement
class Floor:
    """Courtyard boxes already placed (grown by GAP / 2), bucketed for quick overlap tests."""
    B = 5.0

    def __init__(self):
        self.buckets = collections.defaultdict(list)

    def _keys(self, r):
        for i in range(int(math.floor(r[0] / self.B)), int(math.floor(r[2] / self.B)) + 1):
            for j in range(int(math.floor(r[1] / self.B)), int(math.floor(r[3] / self.B)) + 1):
                yield i, j

    def free(self, r):
        for key in self._keys(r):
            for q in self.buckets.get(key, ()):
                if r[0] < q[2] - 1e-6 and q[0] < r[2] - 1e-6 and r[1] < q[3] - 1e-6 and q[1] < r[3] - 1e-6:
                    return False
        return True

    def add(self, r):
        for key in self._keys(r):
            self.buckets[key].append(r)


def grow(box, x, y, g=GAP / 2):
    return (box[0] + x - g, box[1] + y - g, box[2] + x + g, box[3] + y + g)


def inside(r, region):
    return r[0] >= region[0] - 1e-6 and r[1] >= region[1] - 1e-6 and r[2] <= region[2] + 1e-6 and r[3] <= region[3] + 1e-6


def nearest(floor, box, tx, ty, region, limit=60.0):
    """Anchor on the grid nearest to (tx, ty) whose grown courtyard lies in region and overlaps nothing."""
    gx, gy = round(tx / STEP) * STEP, round(ty / STEP) * STEP
    best = None
    for ring in range(int(limit / STEP)):
        if best is not None and ring * STEP > best[0]:
            break
        if ring == 0:
            cands = [(0, 0)]
        else:
            cands = [(i, -ring) for i in range(-ring, ring + 1)] + [(i, ring) for i in range(-ring, ring + 1)] + \
                    [(-ring, j) for j in range(-ring + 1, ring)] + [(ring, j) for j in range(-ring + 1, ring)]
        for i, j in cands:
            d = math.hypot(i, j) * STEP
            if best is not None and d >= best[0]:
                continue
            x, y = gx + i * STEP, gy + j * STEP
            r = grow(box, x, y)
            if inside(grow(box, x, y, 0), region) and floor.free(r):
                best = (d, x, y)
    return None if best is None else (best[1], best[2])


def transform(u, v, tf):
    for op in tf.split():
        if op == "fx":
            u = 1 - u
        elif op == "fy":
            v = 1 - v
        elif op == "r90":
            u, v = v, 1 - u
        elif op == "r270":
            u, v = 1 - v, u
    return u, v


def targets(refs, sch, rect, tf, inset=3.0):
    """Sheet positions of refs mapped into rect: {ref: (x, y)} for the courtyard centre."""
    pts = {r: sch[r][:2] for r in refs if r in sch}
    xs, ys = [p[0] for p in pts.values()], [p[1] for p in pts.values()]
    sx0, sx1, sy0, sy1 = min(xs), max(xs), min(ys), max(ys)
    out = {}
    for r, (x, y) in pts.items():
        u = (x - sx0) / (sx1 - sx0) if sx1 > sx0 else 0.5
        v = (y - sy0) / (sy1 - sy0) if sy1 > sy0 else 0.5
        u, v = transform(u, v, tf)
        out[r] = (rect[0] + inset + u * (rect[2] - rect[0] - 2 * inset),
                  rect[1] + inset + v * (rect[3] - rect[1] - 2 * inset))
    return out


def plan(comps, sch):
    """Board position (x, y, orientation) of every part, from the floor plan."""
    members, claimed = {}, set()
    for name, sel, *_ in GROUPS:
        if isinstance(sel, list):
            members[name] = list(sel)
            claimed |= set(sel)
    for name, sel, *_ in GROUPS:
        if isinstance(sel, str):
            members[name] = sorted(r for r, c in comps.items() if c["sheet"] == sel and r not in claimed)
            claimed |= set(members[name])
    missing = sorted(set(comps) - claimed)
    unknown = sorted(claimed - set(comps))
    if missing or unknown:
        sys.exit(f"floor plan: parts without a group {missing}, unknown parts {unknown}")
    group_of = {r: name for name, refs in members.items() for r in refs}

    keepin = (EDGE, EDGE, W - EDGE, H - EDGE)
    floor, placed, boxes = Floor(), {}, {}
    rot = {r: pcb_rotation(r, c, sch) for r, c in comps.items()}

    def box(r):
        return turn(courtyard(comps[r]["fp"]), rot[r])

    # fixed parts first, then the places of v0.2 (a part whose footprint changed since is placed anew)
    v02 = json.loads(V02.read_text(encoding="utf-8"))
    for name, sel, rect, tf, pins, keep in GROUPS:
        for r, (x, y, o) in pins.items():
            if r not in comps:
                sys.exit(f"floor plan: {r} ({name}) is not in the schematic")
            rot[r] = o
            placed[r] = (x, y, o)
            floor.add(grow(box(r), x, y))
    for name, sel, rect, tf, pins, keep in GROUPS:
        for r in members[name] if keep else ():
            e = v02.get(r)
            if r in placed or not e or e["fp"] != comps[r]["fp"]:
                continue
            rot[r] = e["rot"]
            placed[r] = (e["at"][0] + keep[0], e["at"][1] + keep[1], e["rot"])
            floor.add(grow(box(r), *placed[r][:2]))
    floor.add(ANTENNA_AREA)

    for name, sel, rect, tf, pins, keep in GROUPS:
        refs = [r for r in members[name] if r not in placed]
        if not refs:
            continue
        tg = targets(members[name], sch, rect, tf)
        region = (max(rect[0] - 2, keepin[0]), max(rect[1] - 2, keepin[1]),
                  min(rect[2] + 2, keepin[2]), min(rect[3] + 2, keepin[3]))
        for r in sorted(refs, key=lambda r: -area(box(r))):
            b = box(r)
            cx, cy = (b[0] + b[2]) / 2, (b[1] + b[3]) / 2
            tx, ty = tg.get(r, ((rect[0] + rect[2]) / 2, (rect[1] + rect[3]) / 2))
            spot = nearest(floor, b, tx - cx, ty - cy, region, limit=25) or \
                nearest(floor, b, tx - cx, ty - cy, keepin, limit=80)
            if spot is None:
                sys.exit(f"no room for {r} ({name})")
            placed[r] = (spot[0], spot[1], rot[r])
            floor.add(grow(b, *spot))
    return placed, members, group_of


def area(b):
    return (b[2] - b[0]) * (b[3] - b[1])


# --------------------------------------------------------------------------- board
def outline(b, jacks):
    """Edge.Cuts: rounded rectangle; the front edge leaves room for the edge pieces of the jack footprints."""
    def seg(a, c):
        s = pcbnew.PCB_SHAPE(b)
        s.SetShape(pcbnew.SHAPE_T_SEGMENT)
        s.SetStart(mm(*a))
        s.SetEnd(mm(*c))
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(pcbnew.FromMM(0.05))
        b.Add(s)

    def arc(a, m, c):
        s = pcbnew.PCB_SHAPE(b)
        s.SetShape(pcbnew.SHAPE_T_ARC)
        s.SetArcGeometry(mm(*a), mm(*m), mm(*c))
        s.SetLayer(pcbnew.Edge_Cuts)
        s.SetWidth(pcbnew.FromMM(0.05))
        b.Add(s)

    q = RAD * (1 - math.sqrt(0.5))
    seg((RAD, 0), (W - RAD, 0))
    arc((W - RAD, 0), (W - q, q), (W, RAD))
    seg((W, RAD), (W, H - RAD))
    arc((W, H - RAD), (W - q, H - q), (W - RAD, H))
    x = W - RAD
    for jx in sorted(jacks, reverse=True):
        seg((x, H), (jx + 6.5, H))
        x = jx - 6.5
    seg((x, H), (RAD, H))
    arc((RAD, H), (q, H - q), (0, H - RAD))
    seg((0, H - RAD), (0, RAD))
    arc((0, RAD), (q, q), (RAD, 0))


def drawing(b, members, placed):
    """The floor plan on User.Drawings: one box and name per group."""
    for name, sel, rect, tf, pins, keep in GROUPS:
        if name == "Holes":
            continue
        s = pcbnew.PCB_SHAPE(b)
        s.SetShape(pcbnew.SHAPE_T_RECTANGLE)
        s.SetStart(mm(rect[0] + 0.3, rect[1] + 0.3))
        s.SetEnd(mm(rect[2] - 0.3, rect[3] - 0.3))
        s.SetLayer(pcbnew.Dwgs_User)
        s.SetWidth(pcbnew.FromMM(0.1))
        b.Add(s)
        t = pcbnew.PCB_TEXT(b)
        t.SetText(name)
        t.SetLayer(pcbnew.Dwgs_User)
        t.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(1.2), pcbnew.FromMM(1.2)))
        t.SetTextThickness(pcbnew.FromMM(0.15))
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_LEFT)
        t.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_TOP)
        t.SetPosition(mm(rect[0] + 0.8, rect[1] + 0.8))
        b.Add(t)
    # the display module above the board, on User.Comments
    x0, y0 = DISPLAY_AT
    x1, y1 = x0 + DISPLAY_SIZE[0], y0 + DISPLAY_SIZE[1]
    s = pcbnew.PCB_SHAPE(b)
    s.SetShape(pcbnew.SHAPE_T_RECTANGLE)
    s.SetStart(mm(x0, y0))
    s.SetEnd(mm(x1, y1))
    s.SetLayer(pcbnew.Cmts_User)
    s.SetWidth(pcbnew.FromMM(0.2))
    b.Add(s)
    t = pcbnew.PCB_TEXT(b)
    t.SetText(f"4 inch display above (MSP4021): parts below at most {DISPLAY_MAX_H:g} mm high")
    t.SetLayer(pcbnew.Cmts_User)
    t.SetTextSize(pcbnew.VECTOR2I(pcbnew.FromMM(1.2), pcbnew.FromMM(1.2)))
    t.SetTextThickness(pcbnew.FromMM(0.15))
    t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_RIGHT)
    t.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_BOTTOM)
    t.SetPosition(mm(x1 - 0.8, y0 - 0.6))
    b.Add(t)


def poly(z, rect):
    o = z.Outline()
    o.NewOutline()
    for x, y in ((rect[0], rect[1]), (rect[2], rect[1]), (rect[2], rect[3]), (rect[0], rect[3])):
        o.Append(pcbnew.FromMM(X0 + x), pcbnew.FromMM(Y0 + y))


def zones(b, gnd):
    for layer in (pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu):
        z = pcbnew.ZONE(b)
        z.SetLayer(layer)
        z.SetNet(gnd)
        z.SetZoneName(f"GND {b.GetLayerName(layer)}")
        poly(z, (0, 0, W, H))
        z.SetAssignedPriority(0)
        z.SetLocalClearance(pcbnew.FromMM(0.3))
        z.SetMinThickness(pcbnew.FromMM(0.25))
        z.SetPadConnection(pcbnew.ZONE_CONNECTION_THT_THERMAL)
        z.SetThermalReliefGap(pcbnew.FromMM(0.5))
        z.SetThermalReliefSpokeWidth(pcbnew.FromMM(0.5))
        z.SetIslandRemovalMode(pcbnew.ISLAND_REMOVAL_MODE_ALWAYS)
        b.Add(z)
    rule_area(b, "PICO_W_ANTENNA", ANTENNA_AREA, True)
    u101_copper(b)


# U101 (L78M05, ≈ 1.3 W) needs 6 cm² of ground copper (design.py): on B.Cu an area below and around it without
# tracks, from its tab (pad 2 at the footprint's origin) as on v0.2; layoutcheck.py measures the copper
U101_COPPER = [(-8.15, -3.4), (9.3, -3.4), (9.3, 1.5), (14.15, 1.5), (14.15, 19.35), (-11.15, 19.35), (-11.15, 1.5),
               (-8.15, 1.5)]


def u101_copper(b):
    at = b.FindFootprintByReference("U101").GetPosition()
    ra = pcbnew.ZONE(b)
    ra.SetIsRuleArea(True)
    ra.SetLayer(pcbnew.B_Cu)
    ra.SetZoneName("U101 thermal copper")
    ra.SetDoNotAllowTracks(True)
    for fn in ("SetDoNotAllowZoneFills", "SetDoNotAllowVias", "SetDoNotAllowPads", "SetDoNotAllowFootprints"):
        getattr(ra, fn)(False)
    o = ra.Outline()
    o.NewOutline()
    for dx, dy in U101_COPPER:
        o.Append(at.x + pcbnew.FromMM(dx), at.y + pcbnew.FromMM(dy))
    b.Add(ra)


def rule_area(b, name, rect, keepout):
    """Rule area on every copper layer. keepout: no tracks, vias, pads or zone fill inside; footprints stay allowed,
    because the courtyard of the Pico touches the antenna area."""
    ra = pcbnew.ZONE(b)
    ra.SetIsRuleArea(True)
    ra.SetLayerSet(pcbnew.LSET.AllCuMask())
    ra.SetZoneName(name)
    for fn in ("SetDoNotAllowZoneFills", "SetDoNotAllowVias", "SetDoNotAllowTracks", "SetDoNotAllowPads"):
        getattr(ra, fn)(keepout)
    ra.SetDoNotAllowFootprints(False)
    poly(ra, rect)
    b.Add(ra)


def set_models(f, c, missing):
    """3D models from the repository: the toroid's own winding (toroid3d.py), a model of lib/osw.3dshapes, or the
    copy of the KiCad model in lib/kicad-3dmodels. A shown KiCad model without a copy keeps its library path and
    goes into missing. Then the models that stand on the footprint (MOUNTED3D)."""
    name = c["fp"].split(":", 1)[1]
    ms = f.Models()
    for i in range(len(ms)):                  # by index: iterating would change copies
        if "Toroid" in c["fp"]:
            ms[i].m_Filename = f"{t3.PATH3D}/{t3.model_name(c['value'])}"
        elif name in OWN3D:
            fn, off, rot = OWN3D[name]
            ms[i].m_Filename = f"{t3.PATH3D}/{fn}"
            ms[i].m_Offset = pcbnew.VECTOR3D(*off)
            ms[i].m_Rotation = pcbnew.VECTOR3D(*rot)
        elif ms[i].m_Filename.startswith(KICAD3D) and ms[i].m_Show:
            rel = ms[i].m_Filename[len(KICAD3D):]
            rel = SAME_BODY.get(rel, rel)
            if (LIB3D / rel).exists():
                ms[i].m_Filename = REPO3D + rel
            else:
                missing.add(rel)
            if name in SCALE3D:
                ms[i].m_Scale = pcbnew.VECTOR3D(1.0, 1.0, SCALE3D[name])
    for fn, off, rot in MOUNTED3D.get(f.GetReference(), ()):
        m = pcbnew.FP_3DMODEL()
        m.m_Filename = f"{t3.PATH3D}/{fn}"
        m.m_Offset, m.m_Rotation = pcbnew.VECTOR3D(*off), pcbnew.VECTOR3D(*rot)
        ms.push_back(m)


def build(comps, pinnet, placed, sch, table):
    b = pcbnew.BOARD()
    b.SetCopperLayerCount(4)
    b.SetLayerType(pcbnew.In1_Cu, pcbnew.LT_POWER)
    b.SetLayerType(pcbnew.In2_Cu, pcbnew.LT_MIXED)
    tb = b.GetTitleBlock()
    tb.SetTitle("OpenShortWave OSW")
    tb.SetRevision(REV)
    tb.SetDate(DATE)
    tb.SetComment(0, "Draft v0.3 (25 W): placed, not yet routed (hardware/osw-25w/LAYOUT.md)")
    tb.SetComment(1, "Stack-up JLC04161H-7628, 1.6 mm, 4 layers: F.Cu, In1 = GND, In2, B.Cu")
    tb.SetComment(2, "CERN-OHL-P-2.0")
    ds = b.GetDesignSettings()
    ds.SetAuxOrigin(mm(0, 0))
    ds.SetGridOrigin(mm(0, 0))

    nets = {}

    def net(name):
        if name not in nets:
            ni = pcbnew.NETINFO_ITEM(b, name)
            b.Add(ni)
            nets[name] = ni
        return nets[name]

    for name in sorted(set(pinnet.values())):
        net(name)
    missing, dropped = set(), []
    for ref in sorted(comps, key=natural):
        c = comps[ref]
        f = load(c["fp"])
        b.Add(f)
        x, y, o = placed[ref]
        f.SetOrientationDegrees(o)
        f.SetPosition(mm(x, y))
        f.SetReference(ref)
        f.SetValue(c["value"])
        f.SetPath(pcbnew.KIID_PATH(c["path"]))
        f.SetSheetname(c["sheetname"])
        f.SetSheetfile(c["sheetfile"])
        f.SetDNP(c["dnp"])
        default_texts(f)
        e = table.get(ref)
        if e and e.get("fp") == c["fp"]:
            set_designator(f, e)
        elif e:
            dropped.append(ref)
        set_models(f, c, missing)
        if ref in BOTTOM:                   # mirrored about its own middle, so that it keeps its place
            f.Flip(f.GetCourtyard(pcbnew.F_CrtYd).BBox().GetCenter(), pcbnew.FLIP_DIRECTION_LEFT_RIGHT)
        f.SetExcludedFromBOM(not sch[ref][4])     # some library footprints exclude themselves (the jacks)
        f.SetField("Datasheet", c["fields"].get("Datasheet", ""))
        for key, v in c["fields"].items():
            if key in ("Reference", "Value", "Footprint", "Datasheet", "Description") or not key:
                continue
            f.SetField(key, v)
            fld = f.GetField(key)
            if fld is not None:
                fld.SetVisible(False)
        for p in f.Pads():
            n = p.GetNumber()
            if n and (ref, n) in pinnet:
                p.SetNet(net(pinnet[(ref, n)]))
                # the class E sources carry the switching current: solid to the ground zones, no thermal spokes
                if ref in SOLID_GND and pinnet[(ref, n)] == "GND":
                    p.SetLocalZoneConnection(pcbnew.ZONE_CONNECTION_FULL)
    if missing:
        print("3D models to copy into lib/kicad-3dmodels:", ", ".join(sorted(missing)))
    if dropped:
        print("designators back at the default, their footprint changed:", ", ".join(dropped))
    return b, nets


def natural(s):
    return [int(t) if t.isdigit() else t for t in re.split(r"(\d+)", s)]


def stackup_text():
    out = ['\t\t(stackup',
           '\t\t\t(layer "F.SilkS" (type "Top Silk Screen"))',
           '\t\t\t(layer "F.Paste" (type "Top Solder Paste"))',
           '\t\t\t(layer "F.Mask" (type "Top Solder Mask") (thickness 0.01))']
    n = 0
    for item in STACKUP:
        if item[0].endswith(".Cu"):
            out.append(f'\t\t\t(layer "{item[0]}" (type "copper") (thickness {item[1]}))')
        else:
            n += 1
            out.append(f'\t\t\t(layer "dielectric {n}" (type "{item[0]}") (thickness {item[1]}) (material "FR4") '
                       f'(epsilon_r {item[2]}) (loss_tangent 0.02))')
    out += ['\t\t\t(layer "B.Mask" (type "Bottom Solder Mask") (thickness 0.01))',
            '\t\t\t(layer "B.Paste" (type "Bottom Solder Paste"))',
            '\t\t\t(layer "B.SilkS" (type "Bottom Silk Screen"))',
            '\t\t\t(copper_finish "ENIG")',
            '\t\t\t(dielectric_constraints no)',
            '\t\t)']
    return "\n".join(out) + "\n"


def write_stackup():
    s = PCB.read_text(encoding="utf-8")
    assert "(stackup" not in s
    s = s.replace("\t(setup\n", "\t(setup\n" + stackup_text(), 1)
    s = s.replace('(paper "A4")', '(paper "A3")', 1)          # the board does not fit on A4
    total = sum(item[1] for item in STACKUP) + 0.02
    s = re.sub(r"\(thickness 1\.6\)", f"(thickness {total:.4f})", s, count=1)
    PCB.write_text(s, encoding="utf-8", newline="\n")


def write_rules(net_names, pro_text):
    pro = json.loads(pro_text)
    known = set(net_names)
    patterns, classes = [], []
    for i, (name, (tw, cl, vd, vh, col, nets)) in enumerate(CLASSES.items()):
        bad = [n for n in nets if n not in known]
        if bad:
            sys.exit(f"net class {name}: no such nets {bad}")
        classes.append(netclass(name, tw, cl, vd, vh, col, i))
        patterns += [{"netclass": name, "pattern": n} for n in nets]
    classes.insert(0, netclass("Default", *DEFAULT, "rgba(0, 0, 0, 0.000)", 2147483647))
    pro["net_settings"] = {"classes": classes, "meta": {"version": 5}, "net_colors": None,
                           "netclass_assignments": None, "netclass_patterns": patterns}
    dsg = pro.setdefault("board", {}).setdefault("design_settings", {})
    dsg["rules"] = dict(RULES)
    dsg["track_widths"] = [0.0] + TRACK_WIDTHS
    dsg["via_dimensions"] = [{"diameter": 0.0, "drill": 0.0}] + [{"diameter": d, "drill": h} for d, h in VIAS]
    dsg.setdefault("diff_pair_dimensions", [])
    dsg.setdefault("drc_exclusions", [])
    PRO.write_text(json.dumps(pro, indent=2) + "\n", encoding="utf-8", newline="\n")
    DRU.write_text(DRU_TEXT, encoding="utf-8", newline="\n")


def netclass(name, tw, cl, vd, vh, col, prio):
    return {"bus_width": 12, "clearance": cl, "diff_pair_gap": 0.25, "diff_pair_via_gap": 0.25,
            "diff_pair_width": 0.2, "line_style": 0, "microvia_diameter": 0.3, "microvia_drill": 0.1,
            "name": name, "pcb_color": col, "priority": prio, "schematic_color": "rgba(0, 0, 0, 0.000)",
            "track_width": tw, "tuning_profile": "", "via_diameter": vd, "via_drill": vh, "wire_width": 6}


def drc():
    with tempfile.TemporaryDirectory() as td:
        out = Path(td) / "drc.json"
        subprocess.run([k.KICAD_CLI, "pcb", "drc", "--schematic-parity", "--severity-all", "--refill-zones",
                        "--save-board", "--format", "json", "-o", str(out), str(PCB)], capture_output=True,
                       env=dict(os.environ, LANG="C.UTF-8", LC_ALL="C.UTF-8", LANGUAGE="en"))
        return json.loads(out.read_text(encoding="utf-8"))


def main():
    k.refuse_if_open(PRJ)
    guard()
    table = load_designators()
    comps, pinnet = netlist()
    for ref, c in comps.items():
        f = load(c["fp"])
        c["npads"] = len({p.GetNumber() for p in f.Pads() if p.GetNumber()})
    sch = sheet_positions()
    placed, members, group_of = plan(comps, sch)
    b, nets = build(comps, pinnet, placed, sch, table)
    outline(b, [placed[j][0] for j in JACKS])
    drawing(b, members, placed)
    zones(b, nets["GND"])
    pro_text = PRO.read_text(encoding="utf-8")
    if not pcbnew.SaveBoard(str(PCB), b, True):
        sys.exit("saving the board failed")
    write_stackup()
    write_rules(list(nets), pro_text)
    for lck in PRJ.glob("*.lck"):
        lck.unlink()
    report = drc()
    stamps = json.loads(STAMP.read_text(encoding="utf-8")) if STAMP.exists() else {}
    stamps[PCB.name] = k.sha(PCB)
    stamps[LAYOUT_KEY] = digest(layout(pcbnew.LoadBoard(str(PCB)), PCB))
    stamps[RULES_KEY] = digest(rules())
    STAMP.write_text(json.dumps(dict(sorted(stamps.items())), indent=1) + "\n", encoding="utf-8", newline="\n")
    cnt = collections.Counter((v["severity"], v["type"]) for v in report["violations"])
    print(f"{len(comps)} footprints, {len(nets)} nets, {sum(1 for r in comps if r in table)} designators from "
          f"{DESIGNATORS.name}")
    print("DRC:", dict(sorted(cnt.items())))
    print("unconnected:", len(report.get("unconnected_items", [])))
    par = collections.Counter(v["type"] for v in report.get("schematic_parity", []))
    print("parity:", dict(par))
    shown = collections.Counter()
    for v in report["violations"] + report.get("schematic_parity", []):
        if shown[v["type"]] >= int(os.environ.get("SHOW", "8")):
            continue
        shown[v["type"]] += 1
        print(f"  [{v['type']}] {v['description'][:80]} | " + " ; ".join(i["description"][:70] for i in v["items"]))
    sys.stdout.flush()
    os._exit(0)          # pcbnew can crash while Python tears down its objects


if __name__ == "__main__":
    main()
