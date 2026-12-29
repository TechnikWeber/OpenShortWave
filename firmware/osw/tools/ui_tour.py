"""A tour of the radio's display: every screen as the firmware draws it, on the simulated radio (osw_sim).

    cmake -S firmware/osw -B build/osw-host -G Ninja -DOSW_HOST=ON && cmake --build build/osw-host
    .venv/bin/python firmware/osw/tools/ui_tour.py                  # about a minute; writes firmware/osw/docs/ui
    .venv/bin/python firmware/osw/tools/ui_tour.py --check          # ... compares them with it instead (the CI);
                                                                    # with --out DIR it keeps what it has drawn
    .venv/bin/python firmware/osw/tools/ui_tour.py --only ft8 --out DIR     # one scene, to look at it

It writes, all from the same run:

- 25w/<screen>.png and 5w/<screen>.png: the screens of either board, 480 x 320, and screens.json with their names: the
  3D view on the web page shows them on the display (export3d.py), the 3D pictures the first of them (render3d.py);
- osw-ui.png: all of them on one page, for the documents;
- osw-ui.gif: one after the other, with what moves on them, for the main page;
- osw-ui-sstv.png: a picture painted, sent and come back.

A new screen of the firmware is a line in SCREENS and its steps in a scene below: everything else follows. --check
fails when a screen in the repository no longer shows what the firmware draws, or when the menu has an entry that the
tour leaves out. The signals come out a little different with another C library, whose sines round differently: a peak
of the spectrum, the order of two decoded stations. So the check looks closely at everything but them (SIGNALS), and at
the screen as a whole only roughly.

The simulator's clock starts at the same second every time, so that every run gives the same pictures. The band, its
stations and their call signs (Q...: no country has them) are invented (platform/host/simband.c).
SPDX-License-Identifier: MIT
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

FW = Path(__file__).resolve().parents[1]
OUT = FW / "docs" / "ui"
SIM = FW.parents[1] / "build" / "osw-host" / "osw_sim"
BOARDS = ("25w", "5w")
UTC = 1798036327                    # 23 December 2026, 14:32:07
W, H = 480, 320
LIMIT, ROUGH = 0.6, 5.0             # --check: how far the mean colour of 16 x 16 pixels may be off, of 255, without
                                    # the signals (a label moved by 3 pixels: 3), and that of 80 x 80 pixels with them
                                    # (another C library: 3)

SCREENS = (                         # in the order of the overview, the animation and the 3D view: the file, its name
                                    # in English and German, and the line under the animation
    ("receive", "Receive", "Empfang", "48 kHz of the band, the S-meter in dBm; a tap tunes"),
    ("bands", "Bands", "Bänder", "what each band allows, and its last frequency"),
    ("frequency", "Frequency", "Frequenz", "any frequency from 2.5 to 33 MHz"),
    ("cb", "CB channels", "CB-Kanäle", "on 11 m the knob steps through the channels, 1 to 80"),
    ("memory", "Memory", "Speicher", "sixteen channels, and a scan through them"),
    ("dsp", "DSP", "DSP", "noise reduction, blanker, notch, AGC, squelch"),
    ("transmit", "Transmit", "Senden", "your own signal, as the tap at the antenna sees it"),
    ("voice", "Voice", "Sprache", "the microphone, the PC, or a recorded CQ"),
    ("cw", "CW", "CW", "a decoder, and a keyboard to send"),
    ("ft8", "FT8", "FT8", "decodes and makes the contact, without a PC"),
    ("ft4", "FT4", "FT4", "the same in slots of 7.5 seconds"),
    ("wspr", "WSPR", "WSPR", "a beacon that shows how far you get"),
    ("sstv-paint", "SSTV: paint", "SSTV: malen", "paint a picture with the finger ..."),
    ("sstv-send", "SSTV: send", "SSTV: senden", "... and send it"),
    ("sstv-receive", "SSTV: receive", "SSTV: Empfang", "a picture comes in, line by line"),
    ("sstv-pictures", "SSTV: pictures", "SSTV: Bilder", "the eight that the radio keeps"),
    ("analyser", "Antenna", "Antenne", "the SWR of the antenna over the band"),
    ("menu", "Menu", "Menü", "everything within two taps"),
    ("settings", "Settings", "Einstellungen", "all of them in the radio"),
    ("self-test", "Self-test", "Selbsttest", "checks itself at every start, and guides through the calibration"),
    ("touch", "Touch", "Touch", "four taps calibrate the panel"),
)
MENU = {                            # the entries of the firmware's menu (k_menu in gui.c), the screens that show them
    "Receive": "receive", "Transmit": "transmit", "FT8": "ft8", "FT4": "ft4", "CW": "cw", "Self-test": "self-test",
    "Band": "bands", "Frequency": "frequency", "Settings": "settings", "Touch": "touch", "Analyser": "analyser",
    "WSPR": "wspr", "SSTV": "sstv-receive",
}
ALIKE = {"ft4": "ft8"}              # the overview shows only the second of the two, which look the same
METER = (290, 22, 480, 82)          # the S-meter, or the three bars while transmitting
PICTURE = (0, 21, 320, 274)
SIGNALS = {                         # what a screen shows of the invented band and of the values measured, as
                                    # (x0, y0, x1, y1); under a sheet, down to its edge
    "receive": [METER, (0, 84, 480, 270)],
    "bands": [METER],
    "frequency": [METER, (0, 84, 480, 130)],
    "cb": [METER, (0, 84, 480, 270)],
    "memory": [METER, (0, 84, 480, 114)],
    "dsp": [METER, (0, 84, 480, 202)],
    "transmit": [METER, (0, 84, 480, 196), (70, 214, 480, 234)],
    "voice": [METER],
    "cw": [METER, (0, 62, 480, 160)],
    "ft8": [(0, 22, 480, 256)],
    "ft4": [(0, 22, 480, 256)],
    "wspr": [METER, (0, 84, 480, 202)],
    "sstv-paint": [PICTURE],
    "sstv-send": [PICTURE, (400, 52, 480, 100)],
    "sstv-receive": [PICTURE, (400, 52, 480, 100), (322, 100, 480, 158), (322, 190, 480, 236)],
    "sstv-pictures": [PICTURE],
    "analyser": [(0, 22, 480, 234)],
    "menu": [METER, (0, 84, 480, 150)],
}
STILL = 1500                        # ms: how long the animation shows a screen on which nothing moves


# ------------------------------------------------------------------------------------------------ driving the radio
class Radio:
    """The lines a scene types into osw_sim's console, and the pictures it takes on the way."""

    def __init__(self, board, folder):
        self.board, self.folder = board, folder
        self.lines, self.stills, self.films = [], {}, {}        # {screen: file}, {screen: [(file, ms), ...]}
        self.say("set callsign Q2OSW", "set locator JO62", f"set board {board}", "set stages 15")

    def say(self, *lines):
        self.lines += lines

    def wait(self, ms):             # an empty line lets 20 ms pass
        self.lines += [""] * (ms // 20)

    def sheet(self, *lines):        # keys and picks, each with the time a sheet needs to slide in or out
        for line in lines:
            self.say(line)
            self.wait(400)

    def tap(self, x, y):
        self.say(f"gui tap x={x} y={y}")
        self.wait(200)

    def stroke(self, *points, step=4):      # the finger down along these points
        last = None
        for x, y in points:
            for i in range(1, step + 1) if last else (1,):
                x0, y0 = last or (x, y)
                self.say(f"gui touch x={x0 + (x - x0) * i // step} y={y0 + (y - y0) * i // step}" if last
                         else f"gui touch x={x} y={y}")
                self.wait(20)
            last = (x, y)
        self.say("gui touch up")
        self.wait(40)

    def shot(self):
        self.count = getattr(self, "count", 0) + 1
        path = self.folder / f"{self.board}-{id(self):x}-{self.count}.png"
        self.say(f"gui shot file={path.name}")
        return path

    def still(self, screen):        # the screen as the documents show it
        self.stills[screen] = self.shot()

    def frame(self, screen, ms):    # one picture of the animation, shown for ms
        self.films.setdefault(screen, []).append((self.shot(), ms))

    def film(self, screen, count, every, ms=250):       # count pictures, one for each `every` ms of the radio's time
        for _ in range(count):
            self.frame(screen, ms)
            self.wait(every - 20)

    def run(self, sim):
        done = subprocess.run([str(sim), "--gui", "--quiet", "--utc", str(UTC), "--board", self.board],
                              input="\n".join(self.lines) + "\n", capture_output=True, text=True, encoding="utf-8",
                              cwd=self.folder)
        errors = [line for line in done.stdout.splitlines() if line.startswith("error")]
        if done.returncode or errors:
            sys.exit(f"osw_sim ended with {done.returncode}: " + "; ".join(errors) + done.stderr)
        return self


# ------------------------------------------------------------------------------------------------------- the scenes
def scene_receive(r):
    r.say("freq 14.2M", "mode usb", "step 100")
    r.wait(8000)
    r.film("receive", 6, 260)
    r.still("receive")
    r.film("receive", 3, 260)
    r.sheet("gui key 1")
    r.still("bands")
    r.sheet("gui close", "gui key 4", "gui pick 1", "gui pick 3")
    r.wait(400)
    r.still("dsp")
    r.sheet("gui close", "gui key 6")
    r.still("menu")
    r.sheet("gui pick 8")                                       # Frequency
    for key, ms in ((1, 300), (4, 300), (12, 300), (2, 900)):   # 14.2
        r.say(f"gui pick {key}")
        r.wait(100)
        r.frame("frequency", ms)
    r.still("frequency")
    r.sheet("gui close")
    channels = (("3.69M", "lsb"), ("3.573M", "digu"), ("7.0305M", "cw"), ("7.121M", "lsb"), ("7.235M", "am"),
                ("14.074M", "digu"), ("14.2M", "usb"), ("14.23M", "usb"), ("28.4M", "usb"), ("29.6M", "fm"))
    for i, (f, mode) in enumerate(channels):
        r.say(f"freq {f}", f"mode {mode}", f"mem store {i + 1}")
    r.say("freq 14.2M", "mode usb")
    r.wait(4000)
    r.sheet("gui key 1")
    r.tap(60, 294)                                              # MEMORY
    r.wait(400)
    r.still("memory")


def scene_cb(r):
    r.say("mode fm", "channel 13")
    r.wait(3000)
    for _ in range(6):                                          # up to channel 19
        r.frame("cb", 300)
        r.say("keys turn 1")
        r.wait(400)
    r.wait(2400)
    r.film("cb", 3, 260)
    r.still("cb")


def scene_transmit(r):
    r.say("freq 14.2M", "mode usb", "gui screen transmit", "set vox 1", "set anti_vox 0", "set comp 10",
          "sim mic voice db=-2")
    r.wait(1400)
    r.film("transmit", 7, 200, 200)
    r.still("transmit")
    r.film("transmit", 3, 200, 200)
    r.say("set vox 0")
    r.wait(1500)
    for memory, ms in ((1, 4600), (2, 7300)):                   # "CQ CQ ..."
        r.say(f"vmem rec {memory}")
        r.wait(ms)
        r.say("vmem stop")
        r.wait(200)
    r.say("sim mic off")
    r.wait(1000)
    r.sheet("gui key 1", "gui pick 4")                          # MIC, then its voice memories
    r.still("voice")


def scene_cw(r):
    r.say("gui screen cw", "freq 14.0235M")
    r.wait(13000)
    r.film("cw", 9, 1300, 260)
    for x in (60, 121):                                         # the keys CQ and 599
        r.tap(x, 299)
    r.wait(600)                                                 # until the knob works again
    r.still("cw")


def scene_ft8(r):
    r.say("freq 14.074M", "gui screen ft8")
    r.wait(38000)                                               # the first whole slot is decoded
    r.frame("ft8", 1100)
    r.say("ft8 cq")
    for wait, ms in ((14500, 900), (15000, 900), (15000, 900)):
        r.wait(wait)
        r.frame("ft8", ms)
    r.wait(15000)                                               # RR73, and the contact is in the log
    r.frame("ft8", 1300)
    r.still("ft8")


def scene_ft4(r):
    r.say("freq 14.08M", "gui screen ft4")
    r.wait(21000)
    r.say("ft8 cq")
    r.wait(39000)
    r.still("ft4")
    r.say("ft8 stop", "gui screen receive")
    r.sheet("gui key 6", "gui pick 12", "gui pick 1")           # WSPR, START
    r.wait(9000)
    r.still("wspr")


def scene_sstv(r):
    """A painting, its way to the station Q1TV and back, then the pictures this station sends by itself."""
    def colour(k):
        r.tap(343 + 38 * (k % 4), 61 + 30 * (k // 4))

    def width(k):
        r.tap(343 + 38 * k, 157)

    white, yellow, green, cyan, blue = 0, 6, 7, 8, 9
    r.say("set sstv_mode 0", "freq 14.23M")
    r.wait(300)
    r.sheet("gui screen sstv", "gui key 2", "gui pick 2")       # PAINT, on black
    r.frame("sstv-paint", 500)
    colour(blue)
    width(2)
    for i, y in enumerate(range(44, 213, 14)):                  # the sky
        r.stroke((0, y), (320, y))
        if i in (2, 5, 8, 12):
            r.frame("sstv-paint", 180)
    colour(green)
    for i, y in enumerate((0, 14, 28, 42)):                     # hills
        r.stroke((0, 236 + y), (50, 226 + y), (110, 222 + y), (170, 232 + y), (230, 228 + y), (320, 214 + y))
        if i % 2:
            r.frame("sstv-paint", 180)
    colour(yellow)
    r.stroke((272, 74), (280, 74), (280, 82), (272, 82), (272, 74))
    r.frame("sstv-paint", 220)
    width(1)
    colour(white)                                               # the mast, its rungs, the antenna
    r.stroke((66, 224), (88, 104))
    r.stroke((110, 224), (88, 104))
    r.frame("sstv-paint", 180)
    for x0, x1, y in ((70, 106, 200), (74, 102, 178), (78, 98, 156), (82, 94, 134)):
        r.stroke((x0, y), (x1, y))
    r.frame("sstv-paint", 180)
    for a, b in (((44, 104), (134, 104)), ((48, 90), (48, 118)), ((70, 91), (70, 117)), ((92, 92), (92, 116)),
                 ((113, 93), (113, 115)), ((131, 94), (131, 114))):
        r.stroke(a, b)
    r.frame("sstv-paint", 220)
    colour(cyan)                                                # the waves
    for wave in (((154, 90), (160, 104), (154, 118)), ((172, 80), (180, 104), (172, 128)),
                 ((190, 70), (200, 104), (190, 138))):
        r.stroke(*wave)
        r.frame("sstv-paint", 180)
    colour(yellow)
    width(2)
    r.tap(440, 193)                                             # TEXT: the word CQ SSTV, OK
    r.wait(300)
    r.sheet("gui pick 32")
    r.frame("sstv-paint", 700)
    r.sheet("gui pick 40")
    r.frame("sstv-paint", 400)
    r.stroke((160, 146), (178, 234), step=8)
    r.wait(200)
    r.still("sstv-paint")
    r.frame("sstv-paint", 1100)
    r.tap(362, 193)                                             # PUT
    r.wait(300)
    r.sheet("gui key 4")
    r.wait(400)
    r.say("gui key 4")                                          # on the air
    r.wait(16000)
    for _ in range(5):
        r.frame("sstv-send", 260)
        r.wait(11000)
    r.still("sstv-send")
    r.frame("sstv-send", 700)
    r.wait(128000)                                              # Q1TV sends it back
    r.still("back")
    r.wait(47000)                                               # ... and goes on with its own: the sunset
    for _ in range(10):
        r.frame("sstv-receive", 260)
        r.wait(9500)
    r.still("sstv-receive")
    r.frame("sstv-receive", 900)
    r.wait(180000)                                              # ... an antenna in the mountains, the test card
    r.sheet("gui key 3")
    r.wait(1500)
    r.still("sstv-pictures")


def scene_service(r):
    r.say("sim antenna res=14.15M q=40", "freq 14.2M")
    r.wait(200)
    r.sheet("gui screen analyser")
    r.say("gui key 1")
    r.wait(500)
    r.film("analyser", 7, 420)
    r.wait(600)
    r.still("analyser")
    r.frame("analyser", 1100)
    r.say("sim antenna swr=1", "gui screen settings")
    r.wait(300)
    r.say("gui key 2", "gui key 2", "gui key 2")
    r.wait(300)
    r.still("settings")
    r.say("gui screen touchcal")
    r.wait(300)
    for x, y in ((41, 39), (439, 41), (441, 281), (39, 279)):   # the four crosses
        r.frame("touch", 300)
        r.tap(x, y)
        r.wait(100)
    r.tap(300, 180)                                             # and where a tap lands now
    r.still("touch")
    r.frame("touch", 1000)
    r.sheet("gui key 1")                                        # SAVE
    r.say("tx arm on")                                          # what the guided steps do, on every band
    for f in ("3.7M", "7.1M", "14.2M", "28.4M"):
        for step, ms in (("iqtap", 3000), ("smtap", 3000), ("polar", 7000)):
            r.say(f"freq {f}", f"mode {'lsb' if f < '1' or f > '3' and f < '8' else 'usb'}", "tx arm on", f"cal {step}")
            r.wait(ms)
    r.say("tx arm off", "freq 14.2M", "mode usb", "gui screen selftest")
    r.wait(300)
    r.sheet("gui key 3")
    r.still("self-test")


SCENES = {"receive": scene_receive, "cb": scene_cb, "transmit": scene_transmit, "cw": scene_cw, "ft8": scene_ft8,
          "ft4": scene_ft4, "sstv": scene_sstv, "service": scene_service}


def tour(sim, names, boards):
    """{board: ({screen: picture}, {screen: [(picture, ms), ...]})} of these scenes, several at a time."""
    result = {b: ({}, {}) for b in boards}
    with tempfile.TemporaryDirectory(prefix="osw-tour-") as tmp:
        jobs = []
        for name in sorted(names, key=lambda n: n != "sstv"):   # the longest one first
            for board in boards:
                r = Radio(board, Path(tmp))
                SCENES[name](r)
                jobs.append(r)
        with ThreadPoolExecutor(max(1, min(4, os.cpu_count() or 1))) as pool:
            for r in pool.map(lambda job: job.run(sim), jobs):
                stills, films = result[r.board]
                stills.update({k: Image.open(p).convert("RGB") for k, p in r.stills.items()})
                films.update({k: [(Image.open(p).convert("RGB"), ms) for p, ms in f] for k, f in r.films.items()})
    return result


# --------------------------------------------------------------------------------------- the overview, the animation
INK, SOFT, GROUND, EDGE = (240, 240, 240), (150, 158, 168), (26, 29, 34), (4, 5, 7)


def font(size, bold=False):
    import matplotlib                                           # it brings the DejaVu fonts, those of the display
    name = "DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf"
    return ImageFont.truetype(str(Path(matplotlib.get_data_path()) / "fonts" / "ttf" / name), size)


def overview(stills, columns=4):
    gap, cap, head = 30, 46, 104
    names = {key: name for key, name, _, _ in SCREENS}
    shown = [(key, " and ".join([name] + [names[k] for k, other in ALIKE.items() if other == key]))
             for key, name in names.items() if key not in ALIKE]
    rows = -(-len(shown) // columns)
    sheet = Image.new("RGB", (gap + columns * (W + gap), head + rows * (cap + H + gap) + 12), GROUND)
    d = ImageDraw.Draw(sheet)
    d.text((gap, 46), "Every screen of the radio", font=font(38, True), fill=INK, anchor="lm")
    d.text((sheet.width - gap, 48), "as the firmware draws them, 480 × 320 pixels · the stations are invented",
           font=font(22), fill=SOFT, anchor="rm")
    for i, (key, name) in enumerate(shown):
        x, y = gap + i % columns * (W + gap), head + i // columns * (cap + H + gap)
        d.text((x, y + cap / 2 - 5), name, font=font(28, True), fill=INK, anchor="lm")
        d.rounded_rectangle((x - 7, y + cap - 7, x + W + 6, y + cap + H + 6), radius=11, fill=EDGE)
        sheet.paste(stills[key], (x, y + cap))
    return sheet


def animation(path, stills, films):
    """The screens in turn, each in a dark frame with its name; one palette for the pictures of a screen."""
    edge, foot = 8, 30
    frames, times = [], []
    for i, (key, name, _, text) in enumerate(SCREENS):
        pictures = films.get(key) or [(stills[key], STILL)]
        sheets = []
        for picture, _ in pictures:
            sheet = Image.new("RGB", (W + 2 * edge, H + edge + foot), EDGE)
            sheet.paste(picture, (edge, edge))
            d = ImageDraw.Draw(sheet)
            y = H + edge + foot / 2 + 1
            d.text((edge + 2, y), name, font=font(14, True), fill=INK, anchor="lm")
            x = edge + 12 + d.textlength(name, font=font(14, True))
            d.text((x, y), text, font=font(13), fill=SOFT, anchor="lm")
            d.text((W + edge - 2, y), f"{i + 1}/{len(SCREENS)}", font=font(12), fill=SOFT, anchor="rm")
            sheets.append(sheet)
        both = Image.fromarray(np.vstack([np.asarray(s) for s in sheets]))
        palette = both.quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        frames += [s.quantize(palette=palette, dither=Image.Dither.NONE) for s in sheets]
        times += [ms for _, ms in pictures]
    frames[0].save(path, save_all=True, append_images=frames[1:], duration=times, loop=0, optimize=False, disposal=1)
    return len(frames), sum(times) / 1000


def side_by_side(pictures, gap=20):
    sheet = Image.new("RGB", (len(pictures) * (W + gap) - gap, H), (255, 255, 255))
    for i, picture in enumerate(pictures):
        sheet.paste(picture, (i * (W + gap), 0))
    return sheet


# ------------------------------------------------------------------------------------------------------- the check
def largest(d, size):
    """The largest difference of the mean colour of size x size pixels, and where it is."""
    d = np.abs(d.reshape(H // size, size, W // size, size, 3).mean(axis=(1, 3))).max(axis=2)
    y, x = np.unravel_index(d.argmax(), d.shape)
    return float(d.max()), (int(x) * size, int(y) * size)


def compare(key, drawn, kept):
    """The two differences of a screen, without the signals and with them, and what is wrong with it."""
    d = np.asarray(drawn, float) - np.asarray(kept, float)
    rough, there = largest(d, 80)
    for x0, y0, x1, y1 in SIGNALS.get(key, []):
        d[y0:y1, x0:x1] = 0
    close, here = largest(d, 16)
    return close, rough, (f"off by {close:.1f} at {here[0]}, {here[1]}" if close > LIMIT else
                          f"its signals off by {rough:.0f} at {there[0]}, {there[1]}" if rough > ROUGH else None)


def check(result, keep=None):
    if keep:                                                    # to look at what differs
        for board, (stills, _) in result.items():
            (keep / board).mkdir(parents=True, exist_ok=True)
            for key, picture in stills.items():
                picture.save(keep / board / f"{key}.png")
    bad = []
    source = (FW / "src" / "gui" / "gui.c").read_text(encoding="utf-8")
    entries = re.findall(r'\{"([^"]+)", ', re.search(r"\} k_menu\[\] = \{(.*?)\n\};", source, re.S).group(1))
    bad += [f"the menu's entry {e} is not on the tour (MENU and SCREENS)" for e in entries if e not in MENU]
    listed = json.loads((OUT / "screens.json").read_text(encoding="utf-8"))
    if [s["file"] for s in listed] != [key + ".png" for key, *_ in SCREENS]:
        bad.append("screens.json lists other screens than SCREENS")
    for board, (stills, _) in result.items():
        for key, *_ in SCREENS:
            path = OUT / board / f"{key}.png"
            if not path.exists():
                bad.append(f"{board}/{key}.png is missing")
                continue
            close, rough, wrong = compare(key, stills[key], Image.open(path).convert("RGB"))
            print(f"  {board}/{key}.png: {close:.2f}, with the signals {rough:.1f}")
            if wrong:
                bad.append(f"{board}/{key}.png no longer shows what the firmware draws ({wrong})")
    if bad:
        sys.exit("ui_tour: " + "\n         ".join(bad) + "\nWrite them again: python firmware/osw/tools/ui_tour.py")
    print(f"ui_tour: the {len(SCREENS)} screens of {' and '.join(result)} are as the firmware draws them")


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--sim", type=Path, default=SIM, help="the simulator (build/osw-host/osw_sim)")
    ap.add_argument("--check", action="store_true", help="compare the screens in the repository with the firmware's")
    ap.add_argument("--only", choices=SCENES, action="append", help="only this scene, its pictures into --out")
    ap.add_argument("--board", choices=BOARDS, action="append", help="with --only: only this board")
    ap.add_argument("--out", type=Path, default=OUT, help="another folder")
    args = ap.parse_args()
    if not args.sim.exists():
        sys.exit(f"{args.sim} is missing: build the simulator first (firmware/osw/README.md, Building)")
    if args.only and args.out == OUT:
        ap.error("--only needs --out: a single scene is not the tour")
    boards = args.board or BOARDS
    result = tour(args.sim.resolve(), args.only or SCENES, boards)
    if args.check:
        check(result, None if args.out == OUT else args.out)
        return
    size = 0
    for board, (stills, films) in result.items():
        (args.out / board).mkdir(parents=True, exist_ok=True)
        for key, picture in stills.items():
            if key != "back" or args.only:
                picture.save(args.out / board / f"{key}.png", optimize=True)
                size += (args.out / board / f"{key}.png").stat().st_size
        if args.only:                                           # the pictures of the animation as well
            for key, film in films.items():
                for i, (picture, _) in enumerate(film):
                    picture.save(args.out / board / f"{key}-{i:02}.png")
    if args.only:
        return
    stills, films = result["25w"]
    listed = [{"file": key + ".png", "en": en, "de": de} for key, en, de, _ in SCREENS]
    (args.out / "screens.json").write_text(json.dumps(listed, ensure_ascii=False, indent=1) + "\n", encoding="utf-8",
                                           newline="\n")
    overview(stills).save(args.out / "osw-ui.png", optimize=True)
    side_by_side([stills["sstv-paint"], stills["sstv-send"], stills["back"]]).save(args.out / "osw-ui-sstv.png",
                                                                                   optimize=True)
    count, seconds = animation(args.out / "osw-ui.gif", stills, films)
    print(f"{args.out}: {len(SCREENS)} screens of either board ({size / 1e6:.1f} MB), "
          f"osw-ui.png ({(args.out / 'osw-ui.png').stat().st_size / 1e6:.1f} MB), "
          f"osw-ui.gif ({count} pictures, {seconds:.0f} s, {(args.out / 'osw-ui.gif').stat().st_size / 1e6:.1f} MB)")


if __name__ == "__main__":
    main()
