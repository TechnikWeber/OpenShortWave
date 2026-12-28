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
