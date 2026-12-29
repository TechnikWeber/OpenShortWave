"""Numbers of the layout of the 5 W board (OSW v0.3) that the scripts here need: where the display lies, the critical
ways and their targets (layoutcheck.py), the marks of the floor plan (floorplan.py) and the regions that the router
keeps clear (route.py). hardware/osw-5w/LAYOUT.md explains them. Numbers only, without pcbnew, so that floorplan.py and
route.py run on the host too. All positions are in mm from the rear left corner of the board.
"""
import parts3d

BANDS = ("80", "40", "20", "10")    # index of the band in the references: K1101 = 80 m, K1131 = 10 m
W, H, RAD = 225.0, 120.0, 3.0       # board size and corner radius [mm]
X0, Y0 = 60.0, 45.0                 # rear left corner of the board on the A3 page

# --------------------------------------------------------------------------- display
# The display lies at the front left as on the 25 W board, in the same way (osw_25w/layout.py)
DISPLAY_AT = (1.0, H - 4 - 58.32)             # rear left corner of the module
DISPLAY_SIZE = (108.04, 61.74)
DISPLAY_MAX_H = 7.0
DISPLAY_HOLES = {"H7": (3.0, 3.42), "H5": (105.04, 3.42), "H3": (3.0, 58.32), "H8": (105.04, 58.32)}
assert DISPLAY_SIZE == parts3d.LCM[:2] and sorted(DISPLAY_HOLES.values()) == sorted(parts3d.LCM_HOLES)
# The flat front plate on the display glass, as on the 25 W board; only the encoder goes through it
PLATE_T, PLATE_AIR = 2.0, 1.0
THROUGH_PLATE = {"SW1001"}
SINK = None                                   # the three BS170 need no heat sink

# --------------------------------------------------------------------------- the case (case.py, hardware/CASE.md)
# speaker: its type (SPEAKERS in parts3d.py) and its middle; screws: the wall and the place along it; snaps: the ridges at
# the front edge; top_slots and floor_slots: fields (x0, x1, y0, y1); wall_slots: wall, from, to along it, lower and
# upper end above the underside of the board; ribs under the top: across x or y at a place, from, to, lower edge; texts:
# the face, the text, its middle there, its size; the last two only for the case in halves
CASE = {
    "speaker": ("K 50 WP", (83.0, 28.0)),
    "screws": [("left", 27.0), ("right", 25.0), ("right", 72.0), ("rear", 70.0), ("rear", 181.0)],
    "snaps": [18.0, 108.0, 185.0],
    "top_slots": [(8, 50, 6, 22), (126, 222, 8, 47), (126, 222, 57, 87)],
    "wall_slots": [("left", 8, 32, 3, 18), ("rear", 36, 57, 3, 18), ("rear", 176, 222, 3, 20), ("right", 10, 47, 3, 20),
                   ("right", 57, 104, 3, 20)],
    "feet": [(12.0, 12.0), (213.0, 12.0), (12.0, 108.0), (203.0, 108.0)],
    "floor_slots": [(152, 206, 24, 48), (152, 206, 58, 92), (24, 66, 66, 104)],
    "ribs": [("x", 115.0, -1.5, 121.5, 17.5), ("y", 52.0, 114.0, 226.5, 21.9)],
    "texts": [("front", "OpenShortWave  5 W", (163, 10), 8.0), ("front", "MIC", (39, 12.6), 4.6),
              ("front", "PHONES", (63, 12.6), 4.6), ("front", "KEY", (84, 12.6), 4.6),
              ("top", "RESET", (39.5, 28.25), 4.6), ("top", "BOOTSEL", (30.8, 48.0), 4.6),
              ("top", "1", (154.25, 104.5), 4.6), ("top", "2", (166.25, 104.5), 4.6),
              ("rear", "13.8 V", (15, 21.6), 4.6), ("rear", "CENTRE +", (15, 17), 4.0),
              ("rear", "ANT", (162.5, 16.6), 4.6), ("left", "USB", (44.5, 14.6), 4.6)],
    "flange_screws": {"lid": (12.0, 45.0, 75.0, 108.0), "bottom": (12.0, 44.0, 76.0, 108.0)},
}

# --------------------------------------------------------------------------- the board file (update.py)
# the class E sources carry the switching current: solid to the ground zones, no thermal spokes
SOLID_GND = ["Q801", "Q802", "Q803"]

# --------------------------------------------------------------------------- critical ways (layoutcheck.py)
# name, nets in a row (their short names), target [mm]; the straight way in the floor plan in the comment
WAYS = [
    ("PA drain node", ["DRAIN"], 55),                          # every pF detunes 10 m: ≈ 55 mm of 0.6 mm track
    ("Display SPI, SCK", ["LCD_SCK", "DISP_SCK"], 50),         # Pico GP2 - R209 - J1005, 33 mm
    ("Display SPI, MOSI", ["LCD_MOSI", "DISP_MOSI"], 50),
    ("Display D/C", ["LCD_DC", "DISP_DC"], 50),
    ("I²S BCK", ["I2S_BCK"], 55),                              # Pico GP10-13 - codec, 36 mm
    ("I²S LRCK", ["I2S_LRCK"], 55),
    ("I²S DIN", ["I2S_DIN"], 55),
    ("I²S DOUT", ["I2S_DOUT"], 55),
    ("Codec clock SCKI", ["CODEC_SCKI"], 60),                   # Pico GP21 - codec
    ("Si5351 bus, SDA", ["SI_SDA"], 80),                       # Pico GP18/19 - Si5351, 54 mm, with the pull-up
    ("Si5351 bus, SCL", ["SI_SCL"], 80),
    ("CLK_RX", ["CLK0_RAW", "CLK_RX"], 30),                    # Si5351 CLK0 - R301 - divider U401, 19 mm
    ("CLK_TX", ["CLK2_RAW", "CLK_TX"], 80),                    # Si5351 CLK2 - R303 - PA driver U802, 51 mm
    ("CLK_MON", ["CLK2_RAW", "CLK_MON"], 95),                  # Si5351 CLK2 - R304 - Pico GP20, 62 mm
    ("Envelope PWM, high side", ["ENV_PWM_H"], 60),            # Pico GP14/15 - U701, 41 mm
    ("Envelope PWM, low side", ["ENV_PWM_L"], 60),
    ("Front buck clock", ["CLK_5VF", "SYNC_5VF"], 30),          # Pico GP4 - R220 - U107, 20 mm
]
APART = [("Front buck U107 to the receiver mixer U402", "U107", "U402", 80)]     # at least [mm], centre to centre

# The drain node among them: {way: (drain net, series node, transistors)}, the series node behind the band relay not
# counted. The copper of the node on DRAIN_FACES, here a bus on F.Cu in tracks without vias, at most DRAIN_MAX [mm²]. At
# each transistor's source pad at least "least" ground vias inside its courtyard ("reach" None)
DRAINS = {"PA drain node": ("DRAIN", None, ["Q801", "Q802", "Q803"])}
DRAIN_FACES, DRAIN_MAX = ("F.Cu",), 40
SOURCE_VIAS = {"pads": ("3",), "least": 2, "reach": None}
GATES = [("G1", 0.25), ("G2", 0.25), ("G3", 0.25)]             # on F.Cu, no vias
# The loop of the input capacitors next to the half bridge of the envelope converter: the capacitors, then of each side
# the net, the capacitors' pin, the transistor and its pins
ENVELOPE_CAPS = ("C713", "C703")
ENVELOPE_LOOP = [("+VIN", "1", "Q701", ("3",)), ("GND", "2", "Q702", ("2",))]
# Track widths of the matching networks up to K901, and what their nets may do besides the outer layers
MATCHING = [(f"PA{b}_{s}", w) for b in BANDS for s, w in (("D", .6), ("S", .6), ("O", .8))] + [("PA_OUT", .8)]
MATCHING_LAYERS = {"front_only": ("PA_OUT",)}
LOWPASS_LAYERS = {}
COUPLER_FRONT = ("CPL_A", "CPL_B", "RX_PATH", "TAP_ATT")       # nets of the coupler and the receive tap on F.Cu

# --------------------------------------------------------------------------- floor plan (floorplan.py)
# the critical spots of LAYOUT.md: number, the part the marker sits next to, and at which corner of its courtyard ("tl"
# top left, "tr" top right)
SPOTS = [(1, "U107", "tr"), (2, "Q802", "tl"), (3, "Q702", "tl"), (4, "R703", "tl"), (5, "U402", "tl"),
         (6, "U301", "tl"), (7, "L1222", "tl"), (8, "U101", "tl"), (9, "K901", "tl")]

# --------------------------------------------------------------------------- pictures of REVIEW.md (reviewpics.py)
# As in osw_25w/layout.py: the part of the board, pixels per mm, layers, colours, designators, notes, bar of the scale
REVIEW = {
    "overview": dict(
        box=(-2.0, -2.0, 227.0, 122.0), px=7, layers=("F.Cu", "B.Cu"), bar=20, ground=False, outline=4.0,
        nets=[("dark", "supply and V_ENV", ("VIN_RAW", "VIN_F", "+VIN", "SW_ENV", "ENV1", "VENV_F", "VENV")),
              ("orange", "transmit", ("DRAIN", "PA_OUT", "LPF_IN", "LPF_OUT", "ANT",
                                      *(f"PA{b}_{n}" for b in BANDS for n in "DSO"),
                                      *(f"LPF{b}_{n}" for b in BANDS for n in "I23O"))),
              ("green", "clocks", ("CLK0_RAW", "CLK_RX", "CLK2_RAW", "CLK_TX", "G1", "G2", "G3")),
              ("blue", "receive", ("RX_PATH", "RX_RF", "BPF_OUT", "TAP1", "TAP_ATT", "QSD_IN", "QSD_0", "QSD_90",
                                   "QSD_180", "QSD_270", "I_N", "I_P", "Q_N", "Q_P", "I_AMP", "Q_AMP", "RX_I",
                                   "RX_Q", *(f"BPF{b}_{n}" for b in BANDS for n in "I1O")))],
        notes=[("1  PA stage\n5  its heat", (128, 89.5), (151.5, 81)), ("2  drive and its delay", (113, 70), (134, 59)),
               ("3  envelope\nconverter", (105, 85)), ("4  input", (48, 7)), ("6  K901", (158, 33)),
               ("6  low-pass bank", (197, 60)), ("6  class E networks", (190, 88)), ("7  receiver", (110, 27)),
               ("8  clocks (Si5351)", (79.5, 69), (98, 43)), ("8  front buck", (41, 70.5)), ("Pico 2", (28, 45)),
               ("codec", (70.5, 57.5)), ("the display\nstands above", (46, 89))]),
    "stage": dict(
        box=(132.0, 54.0, 178.0, 87.0), px=30, layers=("F.Cu", "B.Cu"), bar=5,
        nets=[("orange", "drain", ("DRAIN",)), ("blue", "gates", ("G1", "G2", "G3")), ("dark", "V_ENV", ("VENV",)),
              ("green", "networks and PA_OUT", ("PA_OUT", *(f"PA{b}_{n}" for b in BANDS for n in "DSO")))],
        refs=("Q801", "Q802", "Q803", "C805", "L801", "U802", "K1101", "K1111", "K1121", "K1131", "R801", "R802",
              "R803", "C802", "C803"),
        notes=[("two ground vias\nat each source", (133.0, 84.0), (151.2, 80.6))]),
    "converter": dict(
        box=(64.0, 69.5, 112.0, 113.5), px=27, layers=("F.Cu", "B.Cu"), bar=5,
        nets=[("dark", "+VIN", ("+VIN",)), ("orange", "switch node", ("SW_ENV",)),
              ("blue", "filter and V_ENV", ("ENV1", "VENV_F", "VENV")),
              ("green", "gates and PWM", ("GATE_H", "GATE_L", "HO_ENV", "LO_ENV", "ENV_PWM_H", "ENV_PWM_L"))],
        refs=("C703", "C713", "C711", "Q701", "Q702", "U701", "L701", "L702", "C704", "C705", "D701", "D702", "R703",
              "U702", "R707", "R708"),
        notes=[("the loop to keep small:\nC713, C703 → Q701\n→ Q702 → ground", (77.5, 91.5), (82.4, 79.0))]),
}

# --------------------------------------------------------------------------- router (route.py)
# regions that unrelated routes avoid on the outer layers, with the nets that belong there; those of the shared
# circuits are in route.py
REGIONS = {
    # the three transistors, the driver and the delay of the drive
    "pa": (["Q801", "Q802", "Q803", "C805", "L801", "U802"], {"+5V", "/PA/DRV_DIS"}),
    "envelope": (["Q701", "Q702", "C703", "C713", "U701", "L701"],
                 {"+VIN", "/Envelope/SW_ENV", "/Envelope/GATE_H", "/Envelope/GATE_L", "/Envelope/HO_ENV",
                  "/Envelope/LO_ENV", "/Envelope/HB_ENV", "/Envelope/VDD_ENV"}),
}
