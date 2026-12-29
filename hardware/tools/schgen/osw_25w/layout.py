"""Numbers of the layout of the 25 W board (OSW v0.3) that the scripts here need: where the display and the heat sink
lie, the critical ways and their targets (layoutcheck.py), the marks of the floor plan (floorplan.py) and the regions
that the router keeps clear (route.py). hardware/osw-25w/LAYOUT.md explains them. Numbers only, without pcbnew, so that
floorplan.py and route.py run on the host too. All positions are in mm from the rear left corner of the board.
"""
import parts3d

BANDS = ("80", "40", "20", "10")    # index of the band in the references: K1101 = 80 m, K1131 = 10 m
W, H, RAD = 280.0, 150.0, 3.0       # board size and corner radius [mm]; until 28 December 2026 275 mm, 5 more for H14
X0, Y0 = 60.0, 45.0                 # rear left corner of the board on the A3 page

# --------------------------------------------------------------------------- display, front plate, heat sink
# The 4" display MSP4021 (LCM outline of 26 April 2024): module 108.04 x 61.74 mm on 17 mm standoffs, its holes
# 102.04 x 54.90 mm apart, 3.00 and 3.42 mm in from the edges. It lies at the front left, turned so that its 14-pin
# header runs along the left short edge, 2.00 mm in, with pin 1 towards the rear edge (in the drawing's front view
# pin 1 is the left end of the header, 14.36 mm in). It stands on H3 (front left), H7 and H5 (rear left and right),
# and H8 (front right), which belong to it alone. Its glass lies 22.65 mm above
# the board, 3.9 mm above the tallest toroids, so that a flat front plate can lie on it (parts3d.STANDOFF_H). Below
# it only parts up to DISPLAY_MAX_H, as planned for the 11 mm standoffs of before: the parts on its back now reach
# down to about 14 mm (layoutcheck.py checks the heights).
DISPLAY_AT = (1.0, H - 4 - 58.32)             # rear left corner of the module
DISPLAY_SIZE = (108.04, 61.74)
DISPLAY_MAX_H = 7.0
DISPLAY_HOLES = {"H7": (3.0, 3.42), "H5": (105.04, 3.42), "H3": (3.0, 58.32), "H8": (105.04, 58.32)}
assert DISPLAY_SIZE == parts3d.LCM[:2] and sorted(DISPLAY_HOLES.values()) == sorted(parts3d.LCM_HOLES)
# The flat front plate lies on the display glass, its top flush with it: PLATE_T thick, with at least PLATE_AIR
# between its underside and every part below it (layoutcheck.py); only the heat sink and the encoder go through it.
PLATE_T, PLATE_AIR = 2.0, 1.0
THROUGH_PLATE = {"HS801", "SW1001"}
# The heat sink SK 04 (97 x 37.5 mm) at the front right on five spacers; under it only parts below 1 mm
SINK = (175.0, 108.0)                         # its rear left corner
SINK_SIZE, SINK_GAP = parts3d.SK04_SIZE[:2], parts3d.SINK_Z    # Fischer SK 04 cut to 37.5 mm, its base on the spacers

# --------------------------------------------------------------------------- the case (case.py, hardware/CASE.md)
# speaker: its type (SPEAKERS in parts3d.py) and its middle; screws: the wall and the place along it; snaps: the ridges at
# the front edge; top_slots and floor_slots: fields (x0, x1, y0, y1); wall_slots: wall, from, to along it, lower and
# upper end above the underside of the board; ribs under the top: across x or y at a place, from, to, lower edge; texts:
# the face, the text, its middle there, its size; the last two only for the case in halves
CASE = {
    "speaker": ("K 64 WP", (77.0, 50.0)),
    "screws": [("left", 27.0), ("left", 70.0), ("right", 27.0), ("right", 80.0), ("right", 126.0), ("rear", 70.0),
               ("rear", 225.0)],
    "snaps": [18.0, 108.0, 185.0, 250.0],
    "top_slots": [(8, 50, 6, 22), (126, 274, 8, 47), (126, 274, 58, 99)],
    # those in the front wall feed the fins of the heat sink with room air
    "wall_slots": [("left", 8, 32, 3, 18), ("rear", 36, 57, 3, 18), ("rear", 176, 274, 3, 20), ("right", 10, 47, 3, 20),
                   ("right", 57, 134, 3, 20), ("front", 176, 273, 3, 20)],
    "feet": [(12.0, 12.0), (268.0, 12.0), (12.0, 138.0), (268.0, 138.0)],
    "floor_slots": [(170, 270, 24, 46), (155, 270, 60, 96), (176, 270, 106, 134), (24, 66, 96, 134)],
    "ribs": [("x", 115.0, -1.5, 151.5, 17.5), ("y", 52.5, 114.0, 281.5, 21.9)],
    "texts": [("front", "OpenShortWave  25 W", (134.45, 10), 7.0), ("front", "MIC", (39, 12.6), 4.6),
              ("front", "PHONES", (63, 12.6), 4.6), ("front", "KEY", (84, 12.6), 4.6),
              ("top", "RESET", (39.5, 28.25), 4.6), ("top", "BOOTSEL", (30.8, 48.0), 4.6),
              ("top", "1", (154.25, 134.5), 4.6), ("top", "2", (166.25, 134.5), 4.6),
              ("rear", "13.8 V", (15, 21.6), 4.6), ("rear", "CENTRE +", (15, 17), 4.0),
              ("rear", "ANT", (162.5, 16.6), 4.6), ("left", "USB", (44.5, 14.6), 4.6)],
    "flange_screws": {"lid": (12.0, 52.0, 97.0, 138.0), "bottom": (12.0, 54.0, 96.0, 138.0)},
}

# --------------------------------------------------------------------------- the board file (update.py)
SOLID_GND = []                      # through-hole pads whose ground connection must not use thermal spokes

# --------------------------------------------------------------------------- critical ways (layoutcheck.py)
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

# The drain nodes among them: {way: (drain net, series node, transistors)}. The copper of the node on DRAIN_FACES, in
# tracks and vias only, at most DRAIN_MAX [mm²]: about 11 pF of the 20 pF of strays the model of sim/pa allows. At each
# transistor's source pads (the bumps 7-9 of the EPC2052) at least "least" ground vias within "reach" [mm] of its middle
DRAINS = {f"PA drain node, {b} m": (f"PA{b}_D", f"PA{b}_S", [f"Q8{i}1"]) for i, b in enumerate(BANDS, 1)}
DRAIN_FACES, DRAIN_MAX = ("F.Cu", "B.Cu"), 50
SOURCE_VIAS = {"pads": ("7", "8", "9"), "least": 3, "reach": 2.5}
# The gate loops (LAYOUT.md, Tier 1, item 1): on F.Cu, no vias (SKb meets GND only inside the die), at least 0.2 mm
# where the tracks enter the 0.4 mm balls of the LMG1020
GATES = [(f"{n}{b}", 0.2) for b in BANDS for n in ("G", "OH", "OL", "SK")]
# The loop of the input capacitors next to the half bridge of the envelope converter: the capacitors, then of each side
# the net, the capacitors' pin, the transistor and its pins
ENVELOPE_CAPS = ("C713", "C703")
ENVELOPE_LOOP = [("+VIN", "1", "Q701", ("5",)), ("GND", "2", "Q702", ("1", "2", "3"))]
# Track widths of the matching networks up to K901, and what their nets may do besides the outer layers. The drain nodes
# PAb_D are among the ways above (their copper, not a width); PA_OUT may cross on In2, and its 2 mm trunk on B.Cu runs
# over the cut-out in In2 (P4 of 23 December 2026)
MATCHING = [(f"PA{b}_{s}", w) for b in BANDS for s, w in (("S", .6), ("O", .8))] + [("PA_OUT", .8)]
MATCHING_LAYERS = {"inner_ok": ("PA_OUT",), "over_cutout": ("PA_OUT", 2.0)}
LOWPASS_LAYERS = {"inner_ok": ("LPF_OUT",)}
COUPLER_FRONT = ("RX_PATH", "TAP_ATT")        # nets of the coupler and the receive tap that stay on F.Cu

# --------------------------------------------------------------------------- floor plan (floorplan.py)
# the critical spots of LAYOUT.md: number, the part the marker sits next to, and at which corner of its courtyard ("tl"
# top left, "tr" top right)
SPOTS = [(1, "U107", "tr"), (2, "Q841", "tl"), (3, "Q702", "tl"), (4, "R703", "tl"), (5, "U402", "tl"),
         (6, "U301", "tl"), (7, "L1222", "tl"), (8, "U101", "tl"), (9, "K901", "tl")]

# --------------------------------------------------------------------------- pictures of REVIEW.md (reviewpics.py)
# name: the part of the board (x0, y0, x1, y1), pixels per mm, the layers, the nets of each colour with its name in the
# legend, the designators, the notes (text, where, the points it means), the bar of the scale [mm]
REVIEW = {
    "overview": dict(
        box=(-2.0, -2.0, 282.0, 152.0), px=6, layers=("F.Cu", "B.Cu"), bar=20, ground=False, outline=4.0,
        nets=[("dark", "supply and V_ENV", ("VIN_RAW", "VIN_F", "+VIN", "SW_ENV", "ENV1", "VENV_F", "VENV")),
              ("orange", "transmit", ("PA_OUT", "LPF_IN", "LPF_OUT", "ANT",
                                      *(f"PA{b}_{n}" for b in BANDS for n in "DSO"),
                                      *(f"LPF{b}_{n}" for b in BANDS for n in "I23O"))),
              ("green", "clocks", ("CLK0_RAW", "CLK_RX", "CLK2_RAW", "CLK_TX",
                                   *(f"{n}{b}" for b in BANDS for n in ("CK", "IN")))),
              ("blue", "receive", ("RX_PATH", "RX_RF", "BPF_OUT", "TAP1", "TAP_ATT", "QSD_IN", "QSD_0", "QSD_90",
                                   "QSD_180", "QSD_270", "I_N", "I_P", "Q_N", "Q_P", "I_AMP", "Q_AMP", "RX_I",
                                   "RX_Q", *(f"BPF{b}_{n}" for b in BANDS for n in "I1O")))],
        notes=[("1  GaN stages", (198, 131)), ("2  drive and its delay", (198, 124), (161.5, 119)),
               ("5  heat sink", (198, 138)),
               ("3  envelope\nconverter", (107, 84)), ("4  input", (62, 7)), ("6  low-pass bank", (222, 46.5)),
               ("6  antenna relay,\ncoupler, tap", (175, 50)), ("6  class E networks", (222, 55)),
               ("7  receiver", (111, 29)),
               ("8  clocks (Si5351)", (68, 70), (98, 43)), ("8  front buck", (31, 105)), ("Pico 2", (28, 45)),
               ("codec", (70.5, 57.5)), ("the display\nstands above", (68, 88))]),
    "stage": dict(
        box=(229.5, 97.2, 248.5, 114.4), px=72, layers=("F.Cu",), bar=1,
        nets=[("orange", "drain and network", ("PA10_D", "PA10_S")), ("blue", "gate", ("G10", "OH10", "OL10")),
              ("green", "Kelvin source", ("SK10",)), ("dark", "+5 V of the driver", ("+5VP",))],
        refs=("C1131", "C1132", "C1137", "C841", "C842", "C844", "R841", "R842", "R843", "R844", "R845"),
        notes=[("to L1131", (229.8, 99.5)), ("0.3 mm wide only\nbetween the bumps", (229.8, 106.4), (238.62, 109.77)),
               ("EPC2052 (Q841), its\nback to the heat sink", (229.8, 110.17), (238.0, 110.17)),
               ("six ground vias at\nthe source bumps", (231.4, 113.3), (236.6, 111.5)),
               ("two vias: to the choke\nL841, on the bottom", (241.6, 101.4), (238.7, 101.9)),
               ("LMG1020 (U841)", (243.8, 105.6), (241.0, 109.5)),
               ("rear edge of the heat sink", (243.6, 108.0))]),
    "converter": dict(
        box=(96.0, 51.5, 156.0, 109.5), px=22, layers=("F.Cu", "B.Cu"), bar=5,
        nets=[("dark", "+VIN", ("+VIN",)), ("orange", "switch node", ("SW_ENV",)),
              ("blue", "filter and V_ENV", ("ENV1", "VENV_F", "VENV")),
              ("green", "gates and PWM", ("GATE_H", "GATE_L", "HO_ENV", "LO_ENV", "ENV_PWM_H", "ENV_PWM_L"))],
        refs=("C703", "C708", "C709", "C710", "C713", "C711", "Q701", "Q702", "U701", "L701", "L702", "C704", "C705",
              "D701", "R703", "U702", "R707", "R708"),
        notes=[("the loop to keep small:\nC713, C703 → Q701 → Q702 → ground", (97.0, 80.0), (117.1, 66.6)),
               ("+VIN on the bottom,\nto D701", (106.0, 98.5), (130.6, 98.8)), ("from the input", (96.6, 58.6)),
               ("Kelvin taps\nof the shunt", (146.2, 92.5), (143.3, 106.6)), ("V_ENV to the stages", (143.6, 108.0))]),
}

# --------------------------------------------------------------------------- router (route.py)
# regions that unrelated routes avoid on the outer layers, with the nets that belong there; those of the shared
# circuits are in route.py
REGIONS = {
    # the four stages under the heat sink, their drivers and the clock gate
    "pa": ([f"{k}8{i}1" for k in ("Q", "U") for i in range(1, 5)] + ["U802", "U804", "U805"],
           {"+5VP", "/PA/DRV_DIS", "/CLK_TX", "/VENV"} | {f"/PA{b}_D" for b in BANDS}
           | {f"/PA/{n}{b}" for n in ("CK", "IN", "G", "OH", "OL", "SK") for b in BANDS}),
    "envelope": (["Q701", "Q702", "C703", "C708", "C709", "C710", "C713", "U701", "L701"],
                 {"+VIN", "/Envelope/SW_ENV", "/Envelope/GATE_H", "/Envelope/GATE_L", "/Envelope/HO_ENV",
                  "/Envelope/LO_ENV", "/Envelope/HB_ENV", "/Envelope/VDD_ENV"}),
}
