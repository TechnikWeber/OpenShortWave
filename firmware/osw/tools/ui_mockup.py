"""Mockup of the planned display of the OSW firmware: six screens at the real 480 x 320 of the 4" display, drawn
with Pillow and DejaVu Sans (the fonts matplotlib brings). The signals, call signs and values are invented.

    python firmware/osw/tools/ui_mockup.py               # firmware/osw/docs/ui: screen1.png ... screen6.png,
                                                         # osw-ui-mockup.png, the six side by side, shown 2x, and
                                                         # screen1-5w.png, the first one of the 5 W radio
    python firmware/osw/tools/ui_mockup.py --blog F.jpg  # also the overview with German captions, for the blog

The screens feed the 3D images (hardware/tools/schgen/render3d.py puts screen 1 onto the display) and the 3D view on
the web page (export3d.py copies them, the viewer switches between them). The firmware draws its own screens with
LVGL; until they exist, these show the plan that the owner approved on 23 December 2026.
SPDX-License-Identifier: MIT
"""
import argparse
import os
from pathlib import Path

import matplotlib
import numpy as np
from PIL import Image, ImageDraw, ImageFont

FD = os.path.join(matplotlib.get_data_path(), "fonts", "ttf")
OUT = Path(__file__).resolve().parents[1] / "docs" / "ui"
_fc = {}


def F(size, bold=False, mono=False):
    key = (size, bold, mono)
    if key not in _fc:
        name = ("DejaVuSansMono" if mono else "DejaVuSans") + ("-Bold" if bold else "") + ".ttf"
        _fc[key] = ImageFont.truetype(os.path.join(FD, name), size)
    return _fc[key]


W, H = 480, 320
BG = (8, 11, 16)
PANEL = (16, 22, 30)
PANEL2 = (24, 33, 44)
BORDER = (42, 56, 72)
TEXT = (234, 239, 245)
DIM = (130, 146, 162)
FAINT = (66, 80, 96)
CYAN = (56, 189, 248)
AMBER = (255, 183, 3)
GREEN = (48, 209, 88)
RED = (255, 69, 58)
PURPLE = (167, 139, 250)
DARK = (10, 14, 20)

rng = np.random.default_rng(7)

# waterfall palette: dark navy, blue, cyan, yellow, orange, white
STOPS = [(0, (2, 4, 12)), (40, (6, 18, 52)), (90, (10, 60, 140)), (130, (0, 140, 200)), (170, (60, 210, 190)),
         (200, (200, 230, 90)), (225, (255, 190, 40)), (245, (255, 90, 40)), (255, (255, 240, 230))]
LUT = np.zeros((256, 3), np.uint8)
for (i0, c0), (i1, c1) in zip(STOPS, STOPS[1:]):
    for i in range(i0, i1 + 1):
        t = (i - i0) / max(1, i1 - i0)
        LUT[i] = [round(a + (b - a) * t) for a, b in zip(c0, c1)]


def screen():
    img = Image.new("RGBA", (W, H), BG + (255,))
    return img, ImageDraw.Draw(img)


def layer(img, fn):
    lay = Image.new("RGBA", img.size, (0, 0, 0, 0))
    fn(ImageDraw.Draw(lay))
    img.alpha_composite(lay)


def tw(text, font):
    return font.getlength(text)


def pill(d, x, y, text, bg, fg=DARK, font=None, h=15, padx=6):
    font = font or F(10, True)
    w = tw(text, font) + 2 * padx
    d.rounded_rectangle((x, y, x + w, y + h), radius=h // 2, fill=bg)
    d.text((x + w / 2, y + h / 2 + 0.5), text, font=font, fill=fg, anchor="mm")
    return x + w


def status_bar(img, left, right, tx=False):
    d = ImageDraw.Draw(img)
    d.rectangle((0, 0, W, 20), fill=PANEL)
    d.line((0, 20, W, 20), fill=RED if tx else BORDER, width=2 if tx else 1)
    x = 5
    for item in left:
        kind, text = item[0], item[1]
        if kind == "pill":
            x = pill(d, x, 3, text, item[2], item[3] if len(item) > 3 else DARK) + 7
        else:
            col = {"txt": TEXT, "dim": DIM, "off": FAINT}[kind]
            f = F(11, kind == "txt")
            d.text((x, 10.5), text, font=f, fill=col, anchor="lm")
            x += tw(text, f) + 9
    x = W - 6
    for kind, text in right:
        if kind == "clock":
            f = F(11, True)
            d.text((x, 10.5), "UTC", font=F(8), fill=DIM, anchor="rm")
            x -= tw("UTC", F(8)) + 3
            d.text((x, 10.5), text, font=f, fill=TEXT, anchor="rm")
            x -= tw(text, f) + 10
        elif kind == "usb":
            f = F(8, True)
            w = tw("PC", f) + 8
            d.rounded_rectangle((x - w, 5, x, 16), radius=3, outline=CYAN, width=1)
            d.text((x - w / 2, 10.5), "PC", font=f, fill=CYAN, anchor="mm")
            x -= w + 9
        else:
            col = {"txt": TEXT, "dim": DIM, "warn": AMBER}[kind]
            f = F(11)
            d.text((x, 10.5), text, font=f, fill=col, anchor="rm")
            x -= tw(text, f) + 9


def softkeys(img, keys, y=274):
    d = ImageDraw.Draw(img)
    n = len(keys)
    gap = 4
    kw = (W - 4 - gap * (n - 1)) / n
    for i, k in enumerate(keys):
        label, value = k[0], k[1]
        style = k[2] if len(k) > 2 else None
        x0 = 2 + i * (kw + gap)
        fill, outline, lc, vc = PANEL2, BORDER, TEXT, DIM
        if style == "on":
            fill, outline, vc = (18, 46, 64), CYAN, CYAN
        if style == "tx":
            fill, outline, vc = (60, 20, 20), RED, (255, 150, 140)
        d.rounded_rectangle((x0, y, x0 + kw, y + 44), radius=7, fill=fill, outline=outline, width=1)
        d.text((x0 + kw / 2, y + 15), label, font=F(12, True), fill=lc, anchor="mm")
        d.text((x0 + kw / 2, y + 32), value, font=F(10), fill=vc, anchor="mm")


def frequency(img, big, small, y_base, step_idx=0, vfo="A", size=44, info=None, color=TEXT):
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((6, y_base - 30, 26, y_base - 13), radius=4, fill=PANEL2, outline=BORDER)
    d.text((16, y_base - 21), vfo, font=F(11, True), fill=CYAN, anchor="mm")
    d.text((16, y_base - 4), "VFO", font=F(7), fill=DIM, anchor="mm")
    fb, fs = F(size, True), F(int(size * 0.6), True)
    x = 34
    d.text((x, y_base), big, font=fb, fill=color, anchor="ls")
    x += tw(big, fb)
    d.text((x, y_base), small, font=fs, fill=color, anchor="ls")
    # underline the digit the encoder steps (index into the small part after its dot)
    xs = x + tw(small[:1 + step_idx], fs)
    wdig = tw("0", fs)
    d.line((xs + 1, y_base + 3, xs + wdig - 1, y_base + 3), fill=CYAN, width=2)
    if info:
        d.text((34, y_base + 15), info, font=F(10), fill=DIM, anchor="ls")


def smeter(img, x0, y0, x1, s_db, label, dbm):
    """s_db: level in dB above S0 (S9 = 54)."""
    d = ImageDraw.Draw(img)
    bw = x1 - x0
    s9x = x0 + bw * 0.6

    def xpos(v):  # v in dB above S0
        return x0 + (v / 54) * (s9x - x0) if v <= 54 else s9x + (v - 54) / 40 * (x1 - s9x)

    for s, t in ((6, "1"), (18, "3"), (30, "5"), (42, "7"), (54, "9"), (74, "+20"), (94, "+40")):
        d.text((xpos(s) if s < 94 else x1, y0 + 4), t, font=F(9, True), fill=AMBER if s > 54 else DIM,
               anchor="mm" if s < 94 else "rm")
    by = y0 + 12
    d.rectangle((x0, by, x1, by + 9), fill=PANEL2)
    x = x0
    while x < x1 - 2:
        v = (x - x0) / (s9x - x0) * 54 if x <= s9x else 54 + (x - s9x) / (x1 - s9x) * 40
        if v <= s_db:
            col = CYAN if v <= 54 else (AMBER if v < 80 else RED)
            d.rectangle((x, by + 1, x + 2, by + 8), fill=col)
        x += 4
    px = xpos(min(94, s_db + 6))
    d.line((px, by, px, by + 9), fill=TEXT, width=1)
    d.text((x0, by + 24), label, font=F(15, True), fill=TEXT, anchor="ls")
    d.text((x1, by + 24), dbm, font=F(11), fill=DIM, anchor="rs")


def bar_meter(d, x0, y, x1, label, frac, value, col, ticks=None):
    d.text((x0, y + 5), label, font=F(9, True), fill=DIM, anchor="lm")
    bx0, bx1 = x0 + 34, x1 - 44
    d.rectangle((bx0, y, bx1, y + 9), fill=PANEL2)
    x = bx0
    while x < bx1 - 2:
        if (x - bx0) / (bx1 - bx0) <= frac:
            d.rectangle((x, y + 1, x + 2, y + 8), fill=col)
        x += 4
    if ticks:
        for f, t in ticks:
            d.text((bx0 + f * (bx1 - bx0), y - 5), t, font=F(7), fill=FAINT, anchor="mm")
    d.text((x1, y + 5), value, font=F(11, True), fill=TEXT, anchor="rm")


# ------------------------------------------------------------------ synthetic band (invented signals)
NB = 480
F_LEFT, F_BIN = 14.176e6, 100.0
NROWS = 108


def speech(n, phrase_on=26, phrase_off=9):
    a = np.zeros(n)
    t, on = 0, rng.random() < 0.7
    while t < n:
        L = max(2, int(rng.exponential(phrase_on if on else phrase_off)))
        if on:
            u, s_on = t, True
            while u < min(n, t + L):
                l2 = max(1, int(rng.exponential(2.2 if s_on else 1.2)))
                if s_on:
                    a[u:u + l2] = rng.uniform(0.35, 1.0)
                u += l2
                s_on = not s_on
        t += L
        on = not on
    return np.convolve(a, [0.2, 0.6, 0.2], "same")


def morse_rows(n, text="CQ CQ DE", unit=1):
    code = {"C": "-.-.", "Q": "--.-", "D": "-..", "E": ".", " ": " "}
    seq = []
    for ch in text:
        if ch == " ":
            seq += [0] * (4 * unit)
            continue
        for s in code[ch]:
            seq += [1] * (unit * (3 if s == "-" else 1)) + [0] * unit
        seq += [0] * (2 * unit)
    seq = (seq * (n // len(seq) + 2))[:n]
    return np.array(seq, float)


def band_rows():
    fb = F_LEFT + (np.arange(NB) + 0.5) * F_BIN
    noise_db = -121 + 1.2 * np.cos(np.arange(NB) / 70.0) + 0.8 * np.cos(np.arange(NB) / 23.0 + 1)
    p = 10 ** (noise_db / 10) * rng.exponential(1.0, (NROWS, NB))
    ssb = [(14.2000e6, -66, 0.95), (14.1855e6, -96, 0.6), (14.2105e6, -88, 0.5), (14.2160e6, -104, 0.55),
           (14.1790e6, -82, 0.7)]
    for f0, lvl, busy in ssb:
        act = speech(NROWS, 26 if busy > 0.6 else 14, 6 if busy > 0.6 else 12)
        fa = fb - f0
        for r in range(NROWS):
            c1 = 600 + rng.normal(0, 90)
            c2 = 1300 + rng.normal(0, 160)
            shape = (np.exp(-((fa - c1) / 330) ** 2) + 0.5 * np.exp(-((fa - c2) / 480) ** 2)
                     + 0.22 * np.exp(-((fa - 2200) / 380) ** 2))
            shape *= (fa > 250) & (fa < 2800)
            p[r] += 10 ** (lvl / 10) * shape * act[r] * rng.exponential(1.0, NB) ** 0.5
    for f0, lvl, keyed in ((14.1925e6, -91, True), (14.2198e6, -109, False)):
        k = morse_rows(NROWS) if keyed else np.ones(NROWS)
        i = (f0 - F_LEFT) / F_BIN - 0.5
        sh = np.exp(-((np.arange(NB) - i) / 0.6) ** 2)
        p += 10 ** (lvl / 10) * np.outer(k, sh)
    return 10 * np.log10(p)


def draw_spectrum(img, box, sp_db, lo, hi, color=CYAN, grid_db=10, vgrid=None):
    x0, y0, x1, y1 = box
    d = ImageDraw.Draw(img)
    d.rectangle(box, fill=BG)
    for g in np.arange(np.ceil(lo / grid_db) * grid_db, hi, grid_db):
        y = y1 - (g - lo) / (hi - lo) * (y1 - y0)
        for xx in range(x0, x1, 4):
            d.point((xx, y), fill=FAINT)
    if vgrid:
        for xg in vgrid:
            for yy in range(y0, y1, 4):
                d.point((xg, yy), fill=FAINT)
    ys = y1 - (np.clip(sp_db, lo, hi) - lo) / (hi - lo) * (y1 - y0)
    pts = [(x0 + i, float(ys[i])) for i in range(len(sp_db))]
    mask = Image.new("L", img.size, 0)
    ImageDraw.Draw(mask).polygon(pts + [(x1 - 1, y1), (x0, y1)], fill=255)
    grad = Image.new("RGBA", img.size, (0, 0, 0, 0))
    gd = ImageDraw.Draw(grad)
    for yy in range(y0, y1 + 1):
        a = int(150 - 125 * (yy - y0) / max(1, y1 - y0))
        gd.line((x0, yy, x1, yy), fill=color + (a,))
    grad.putalpha(Image.fromarray(np.minimum(np.array(grad.getchannel("A")), np.array(mask))))
    img.alpha_composite(grad)
    d.line(pts, fill=color, width=1)


def draw_waterfall(img, box, rows_db, lo, hi):
    x0, y0, x1, y1 = box
    idx = np.clip((rows_db - lo) / (hi - lo) * 255, 0, 255).astype(np.uint8)
    rgb = LUT[idx[: y1 - y0, : x1 - x0]]
    img.paste(Image.fromarray(rgb, "RGB"), (x0, y0))


def scale_strip(img, y, labels, ticks, center_x=None):
    d = ImageDraw.Draw(img)
    d.rectangle((0, y, W, y + 12), fill=PANEL)
    for x in ticks:
        d.line((x, y, x, y + 2), fill=FAINT)
    for x, t, hl in labels:
        d.text((x, y + 7), t, font=F(9, hl), fill=AMBER if hl else DIM, anchor="mm")


# ------------------------------------------------------------------ screen 1: receive SSB
ROWS = band_rows()


def main_screen(power="25 W"):
    img, d = screen()
    status_bar(img, [("pill", "RX", GREEN), ("txt", "20 m"), ("pill", "USB", CYAN), ("txt", "2.7k"),
                     ("dim", "AGC M"), ("dim", "NR 2"), ("off", "NB")],
               [("clock", "14:32:07"), ("usb", ""), ("dim", "41°C"), ("dim", "13.8 V")])
    frequency(img, "14.200", ".000", 64, step_idx=0, info="RIT +0.12   ·   step 100 Hz   ·   split off")
    smeter(img, 296, 26, 474, 64, "S9+10", "−63 dBm")
    sp = 10 * np.log10(np.mean(10 ** (ROWS[0:3] / 10), axis=0))
    sp = np.convolve(sp, [0.25, 0.5, 0.25], "same")
    xc = int((14.2e6 - F_LEFT) / F_BIN)
    vg = [int((f - F_LEFT) / F_BIN) for f in np.arange(14.180e6, 14.2241e6, 5e3)]
    draw_spectrum(img, (0, 84, W, 149), sp, -130, -58, vgrid=vg)
    layer(img, lambda L: (L.rectangle((xc + 3, 84, xc + 27, 149), fill=CYAN + (38,)),
                          L.line((xc + 3, 84, xc + 3, 149), fill=CYAN + (120,)),
                          L.line((xc + 27, 84, xc + 27, 149), fill=CYAN + (120,))))
    d.line((xc, 84, xc, 149), fill=AMBER, width=1)
    d.polygon([(xc - 4, 84), (xc + 4, 84), (xc, 89)], fill=AMBER)
    d.text((6, 89), "−60", font=F(8), fill=FAINT, anchor="lm")
    d.text((6, 143), "−130 dBm", font=F(8), fill=FAINT, anchor="lm")
    d.text((W - 6, 89), "48 kHz  ·  avg 3", font=F(8), fill=FAINT, anchor="rm")
    labels = [(int((f - F_LEFT) / F_BIN), f"{f / 1e6:.3f}", abs(f - 14.2e6) < 1) for f in
              np.arange(14.180e6, 14.2241e6, 10e3)]
    scale_strip(img, 150, labels, [int((f - F_LEFT) / F_BIN) for f in np.arange(14.177e6, 14.224e6, 1e3)])
    draw_waterfall(img, (0, 162, W, 270), ROWS, -126, -66)
    layer(img, lambda L: [L.point((xc, yy), fill=AMBER + (150,)) for yy in range(162, 270, 3)])
    # band plan strip under the waterfall: 20 m all-mode segment (IARU Region 1)
    d.rectangle((0, 270, W, 272), fill=(36, 120, 70))
    softkeys(img, [("BAND", "20 m"), ("MODE", "USB"), ("FILTER", "2.7 kHz"), ("DSP", "NR · notch", "on"),
                   ("TX", power), ("MENU", "≡")])
    return img


# ------------------------------------------------------------------ screen 2: transmit with the TX monitor
def tx_screen():
    img, d = screen()
    status_bar(img, [("pill", "TX", RED, (255, 255, 255)), ("txt", "20 m"), ("pill", "USB", CYAN), ("txt", "2.7k"),
                     ("dim", "COMP 6 dB"), ("dim", "EQ")],
               [("clock", "14:33:41"), ("usb", ""), ("warn", "58°C"), ("dim", "13.4 V")], tx=True)
    frequency(img, "14.200", ".000", 64, step_idx=0, info="TX = RX   ·   split off   ·   VOX off")
    bar_meter(d, 296, 27, 474, "PWR", 14 / 30, "14 W", RED, ticks=None)
    bar_meter(d, 296, 45, 474, "SWR", (2.1 - 1) / 2, "2.1", AMBER, ticks=None)
    bar_meter(d, 296, 63, 474, "COMP", 6 / 20, "6 dB", CYAN, ticks=None)
    # own signal through the tap, relative to the peak
    fa = (np.arange(NB) - 120) * 12.5  # 6 kHz over 480 px, the carrier at x = 120
    sig = np.full(NB, -78.0) + rng.normal(0, 1.2, NB)
    shape = -2 - 5 * np.abs((fa - 750) / 450) ** 1.5 * (fa < 750) - 14 * ((fa - 750) / 1950) ** 2 * (fa >= 750)
    voice = np.where((fa > 300) & (fa < 2700), shape + 2.5 * np.sin(fa / 95) + rng.normal(0, 1.2, NB), -200)
    skirt_hi = np.where(fa >= 2700, -44 - (fa - 2700) / 60, -200)
    skirt_lo = np.where((fa <= 300) & (fa > -300), -50 - (300 - fa) / 40, -200)
    opp = np.where((fa < -300) & (fa > -2700), -58 + rng.normal(0, 1.5, NB), -200)
    sp = 10 * np.log10(10 ** (sig / 10) + 10 ** (voice / 10) + 10 ** (skirt_hi / 10) + 10 ** (skirt_lo / 10)
                       + 10 ** (opp / 10))
    sp[118:122] = np.maximum(sp[118:122], -57)
    draw_spectrum(img, (0, 84, W, 196), np.convolve(sp, [0.25, 0.5, 0.25], "same"), -80, 4, color=RED,
                  vgrid=[int(120 + k * 80) for k in (-1, 0, 1, 2, 3, 4)])
    d.text((6, 92), "TX MONITOR  ·  own signal through the tap", font=F(9, True), fill=(255, 150, 140), anchor="lm")
    for v in (0, -20, -40, -60):
        y = 196 - (v + 80) / 84 * 112
        d.text((W - 4, y), f"{v} dBc" if v else "0 dBc", font=F(8), fill=FAINT, anchor="rm")
    d.text((372, 132), "IMD3 −44 dBc", font=F(9, True), fill=AMBER, anchor="lm")
    d.line((380, 138, 356, 156), fill=AMBER)
    d.text((8, 150), "opposite", font=F(9), fill=DIM, anchor="lm")
    d.text((8, 161), "sideband −58 dBc", font=F(9), fill=DIM, anchor="lm")
    d.text((126, 176), "carrier −57 dBc", font=F(9), fill=DIM, anchor="lm")
    scale_strip(img, 196, [(120 + k * 80, f"{k:+d} kHz" if k else "14.200", k == 0) for k in (-1, 0, 1, 2, 3, 4)],
                [120 + k * 40 for k in range(-3, 10)])
    # PA panel
    d.rounded_rectangle((4, 212, W - 4, 268), radius=7, fill=PANEL, outline=BORDER)
    d.text((14, 226), "PA 20 m", font=F(11, True), fill=TEXT, anchor="lm")
    d.text((80, 226), "V_ENV 7.9 V   ·   I 1.8 A   ·   η 83 %   ·   die 121 °C est. (limit 125)", font=F(10),
           fill=DIM, anchor="lm")
    d.rounded_rectangle((12, 238, W - 12, 260), radius=5, fill=(58, 42, 6), outline=AMBER)
    d.text((24, 249), "▲", font=F(10, True), fill=AMBER, anchor="lm")
    d.text((40, 249), "Power limited to 14 W:  SWR 2.1 heats the transistor  ·  a tuner helps", font=F(10, True),
           fill=(255, 214, 120), anchor="lm")
    softkeys(img, [("MIC", "gain 6"), ("COMP", "6 dB", "on"), ("EQ", "+3 / 0 / −2"), ("PWR", "25 W"),
                   ("VOX", "off"), ("MENU", "≡")])
    return img


# ------------------------------------------------------------------ screen 3: FT8 without a PC
def ft8_screen():
    img, d = screen()
    status_bar(img, [("pill", "RX", GREEN), ("txt", "20 m"), ("pill", "FT8", PURPLE), ("txt", "14.074"),
                     ("dim", "slot 9.3 / 15 s")],
               [("clock", "14:32:24"), ("usb", ""), ("dim", "38°C"), ("dim", "13.8 V")])
    d.rectangle((0, 21, int(W * 9.3 / 15), 22), fill=PURPLE)
    # waterfall 0-3 kHz, one row per second, newest at the top, slot borders every 15 rows
    rows, nb = 58, NB
    wf = -124 + rng.exponential(1.0, (rows, nb)) * 0 + 10 * np.log10(rng.exponential(1.0, (rows, nb)))
    hz = (np.arange(nb) + 0.5) * 3000 / nb
    sigs_by_slot = {}
    for slot in range(5):
        k = int(rng.integers(9, 15))
        sigs_by_slot[slot] = [(float(rng.uniform(250, 2850)), float(rng.uniform(-24, 8))) for _ in range(k)]
    sigs_by_slot[1] += [(612, 3)]          # Q4GHI, previous slot of theirs
    sigs_by_slot[0] += [(612, 2)]          # their current slot
    for r in range(rows):
        t_now = 9.3 - r                    # seconds into the current slot (negative: earlier slots)
        slot = int(np.floor(-(t_now - 9.3 - 9.3) / 15)) if t_now < 0 else 0
        t_in = t_now % 15
        slot = 0 if t_now >= 0 else int((-t_now + 15 - 1e-9) // 15)
        if slot == 2:                      # our own TX slot: nothing decoded, our signal at 1520 Hz
            if 0.5 <= t_in <= 13.1:
                wf[r] = np.maximum(wf[r], np.where(np.abs(hz - 1545) < 25, -76, -200))
            continue
        if 0.5 <= t_in <= 13.1:
            for f0, snr in sigs_by_slot.get(slot, []):
                tone = int(rng.integers(0, 8))
                for j in range(8):
                    lvl = -118 + snr + (14 if j == tone else 0) + 6
                    m = np.abs(hz - (f0 + j * 6.25)) < 3.2
                    wf[r] = np.where(m, np.maximum(wf[r], lvl + rng.normal(0, 2)), wf[r])
    big = np.repeat(wf, 1, axis=0)
    draw_waterfall(img, (0, 24, W, 24 + rows), big, -126, -78)
    for r in range(rows):
        t_now = 9.3 - r
        if t_now < 0 and abs((t_now % 15)) < 0.5:
            for xx in range(0, W, 3):
                d.point((xx, 24 + r), fill=(90, 100, 120))
    xtx, xrx = int(1520 / 3000 * W), int(612 / 3000 * W)
    d.rectangle((xtx, 24, xtx + 8, 81), outline=RED)
    d.text((xtx + 11, 30), "TX", font=F(8, True), fill=RED, anchor="lm")
    d.rectangle((xrx, 24, xrx + 8, 81), outline=GREEN)
    d.text((xrx + 11, 30), "RX", font=F(8, True), fill=GREEN, anchor="lm")
    scale_strip(img, 82, [(int(h / 3000 * W), f"{h}", False) for h in (500, 1000, 1500, 2000, 2500)],
                [int(h / 3000 * W) for h in range(100, 3000, 100)])
    # decode list
    y = 98
    cols = (8, 64, 96, 128, 168)
    for x, t in zip(cols, ("UTC", "dB", "DT", "Hz", "Message")):
        d.text((x, y), t, font=F(9, True), fill=FAINT, anchor="lm")
    rowsd = [("143130", "−08", "0.2", "1234", "CQ Q1ABC JO62", "cq"),
             ("143130", "−15", "0.1", "845", "Q2XYZ Q3DEF −12", ""),
             ("143130", "−19", "0.3", "2011", "Q5JKL Q6MNO RR73", ""),
             ("143145", "+03", "0.0", "612", "CQ DX Q4GHI IO91", "sel"),
             ("143145", "−11", "0.2", "1703", "Q9VWX Q5JKL JN58", ""),
             ("143145", "−21", "0.4", "2390", "CQ POTA Q7PQR FN31", "cq"),
             ("143145", "−02", "0.0", "977", "Q8STU Q2XYZ 73", ""),
             ("143200", "TX", "", "1520", "Q4GHI N0CALL JO62", "tx")]
    y = 108
    for utc, db, dt, f, msg, kind in rowsd:
        if kind == "cq":
            d.rectangle((2, y, W - 2, y + 16), fill=(14, 44, 26))
        elif kind == "sel":
            d.rectangle((2, y, W - 2, y + 16), fill=(16, 58, 34), outline=GREEN)
        elif kind == "tx":
            d.rectangle((2, y, W - 2, y + 16), fill=(58, 20, 18))
        mc = {"cq": (150, 240, 170), "sel": (190, 255, 205), "tx": (255, 160, 150)}.get(kind, TEXT)
        fm = F(11, kind in ("sel", "tx"), mono=True)
        d.text((cols[0], y + 8.5), utc, font=F(10, mono=True), fill=DIM, anchor="lm")
        d.text((cols[1] + 22, y + 8.5), db, font=F(10, mono=True), fill=RED if kind == "tx" else DIM, anchor="rm")
        d.text((cols[2] + 20, y + 8.5), dt, font=F(10, mono=True), fill=DIM, anchor="rm")
        d.text((cols[3] + 30, y + 8.5), f, font=F(10, mono=True), fill=DIM, anchor="rm")
        d.text((cols[4], y + 8.5), msg, font=fm, fill=mc, anchor="lm")
        if kind == "sel":
            pill(d, 400, y + 1, "NEW DXCC", AMBER, font=F(8, True), h=14, padx=5)
        y += 18
    d.rounded_rectangle((4, 252, W - 4, 270), radius=5, fill=PANEL, outline=BORDER)
    d.text((12, 261), "● QSO Q4GHI", font=F(10, True), fill=GREEN, anchor="lm")
    d.text((104, 261), "sent  Q4GHI N0CALL JO62   ·   waiting for the report   ·   auto sequence on",
           font=F(10), fill=DIM, anchor="lm")
    softkeys(img, [("CQ", "call"), ("REPLY", "Q4GHI", "on"), ("AUTO", "on", "on"), ("TX Hz", "1520"),
                   ("LOG", "12 QSOs"), ("MENU", "≡")])
    return img


# ------------------------------------------------------------------ screen 4: CW with decoder and keyboard
def cw_screen():
    img, d = screen()
    status_bar(img, [("pill", "RX", GREEN), ("txt", "40 m"), ("pill", "CW", AMBER), ("txt", "500 Hz"),
                     ("dim", "22 WPM"), ("dim", "iambic B")],
               [("clock", "07:58:31"), ("usb", ""), ("dim", "36°C"), ("dim", "13.8 V")])
    frequency(img, "7.025", ".400", 54, step_idx=1, size=34)
    smeter(img, 296, 24, 474, 44, "S7", "−85 dBm")
    # zoomed spectrum, 3 kHz over 480 px, CW pitch at the centre
    off = (np.arange(NB) - 240) * 6.25
    p = 10 ** ((-120 + rng.normal(0, 0.0, NB)) / 10) * rng.exponential(1.0, NB)
    for f0, lvl in ((0, -85), (700, -97), (-900, -104), (1250, -110)):
        p += 10 ** (lvl / 10) * np.exp(-((off - f0) / 9) ** 2)
    sp = np.convolve(10 * np.log10(p), [0.25, 0.5, 0.25], "same")
    draw_spectrum(img, (0, 62, W, 108), sp, -128, -78, color=AMBER, vgrid=[80, 160, 240, 320, 400])
    layer(img, lambda L: (L.rectangle((200, 62, 280, 108), fill=AMBER + (34,)),
                          L.line((200, 62, 200, 108), fill=AMBER + (110,)), L.line((280, 62, 280, 108), fill=AMBER + (110,))))
    d.line((240, 62, 240, 108), fill=AMBER)
    d.text((6, 69), "±1.5 kHz  ·  CW filter 500 Hz  ·  APF on", font=F(8), fill=FAINT, anchor="lm")
    # decoded text
    d.rounded_rectangle((4, 112, W - 4, 166), radius=6, fill=PANEL, outline=BORDER)
    d.text((12, 121), "DECODER  ·  21 WPM  ·  pitch 600 Hz  ·  locked", font=F(9, True), fill=DIM, anchor="lm")
    fm = F(14, mono=True)
    d.text((12, 139), "CQ CQ DE Q3DEF Q3DEF PSE K", font=fm, fill=TEXT, anchor="lm")
    line2 = "N0CALL DE Q3DEF GM UR 579 579 NAME JO"
    d.text((12, 156), line2, font=fm, fill=TEXT, anchor="lm")
    cx = 12 + tw(line2 + " ", fm)
    d.rectangle((cx, 149, cx + 8, 163), fill=AMBER)
    # TX buffer
    sent, pending = "Q3DEF DE N0CALL GM JO ", "TNX FER CALL UR 599 599 BK"
    d.text((8, 177), "TX ▸", font=F(10, True), fill=AMBER, anchor="lm")
    fx = F(12, mono=True)
    d.text((40, 177), sent, font=fx, fill=(140, 104, 30), anchor="lm")
    d.text((40 + tw(sent, fx), 177), pending, font=F(12, True, mono=True), fill=AMBER, anchor="lm")
    # keyboard
    rows = ["QWERTYUIOP", "ASDFGHJKL⌫", "ZXCVBNM/?."]
    y = 188
    for r in rows:
        for i, ch in enumerate(r):
            x0 = 2 + i * 47.8
            d.rounded_rectangle((x0, y, x0 + 45.8, y + 29), radius=5, fill=PANEL2, outline=BORDER)
            d.text((x0 + 22.9, y + 15), ch, font=F(13, True), fill=TEXT, anchor="mm")
        y += 32
    last = [("123", 46, None), ("CQ", 46, "m"), ("599", 46, "m"), ("TU", 46, "m"), ("SPACE", 140, None),
            ("SEND", 94, "on"), ("ESC", 46, None)]
    x = 2
    for label, w, st in last:
        fill, outl, col = PANEL2, BORDER, TEXT
        if st == "m":
            fill, col = (40, 32, 10), AMBER
        if st == "on":
            fill, outl, col = (70, 50, 6), AMBER, (255, 220, 140)
        d.rounded_rectangle((x, y, x + w, y + 29), radius=5, fill=fill, outline=outl)
        d.text((x + w / 2, y + 15), label, font=F(11, True), fill=col, anchor="mm")
        x += w + 2
    return img


# ------------------------------------------------------------------ screen 5: band sheet over the main screen
def band_screen():
    img = main_screen()
    layer(img, lambda L: L.rectangle((0, 0, W, H), fill=(0, 0, 0, 165)))
    d = ImageDraw.Draw(img)
    d.rounded_rectangle((0, 92, W, H + 12), radius=12, fill=PANEL, outline=BORDER)
    d.rounded_rectangle((W / 2 - 18, 97, W / 2 + 18, 100), radius=2, fill=FAINT)
    d.text((16, 114), "Band", font=F(15, True), fill=TEXT, anchor="lm")
    d.text((W - 16, 114), "tap to switch  ·  hold for the band stack", font=F(9), fill=DIM, anchor="rm")
    tiles = [("80 m", "3.573  FT8", "RX only  ·  stage not fitted", "rx"),
             ("40 m", "7.025  CW", "RX only  ·  stage not fitted", "rx"),
             ("20 m", "14.200  USB", "TX 25 W", "on"),
             ("11 m", "27.205  FM", "RX  ·  TX locked (JP203)", "lock"),
             ("10 m", "28.074  FT8", "TX 25 W", ""),
             ("SWL", "9.650  AM", "receive 2.5–33 MHz", "")]
    tw_, th = 145, 64
    for i, (b, fm, st, kind) in enumerate(tiles):
        cx, cy = i % 3, i // 3
        x0, y0 = 14 + cx * (tw_ + 7), 126 + cy * (th + 8)
        fill, outl, wdt = PANEL2, BORDER, 1
        if kind == "on":
            fill, outl, wdt = (16, 44, 62), CYAN, 2
        d.rounded_rectangle((x0, y0, x0 + tw_, y0 + th), radius=8, fill=fill, outline=outl, width=wdt)
        d.text((x0 + 10, y0 + 15), b, font=F(17, True), fill=CYAN if kind == "on" else TEXT, anchor="lm")
        d.text((x0 + 10, y0 + 35), fm, font=F(11, True), fill=TEXT, anchor="lm")
        col = {"rx": DIM, "lock": AMBER}.get(kind, GREEN)
        d.text((x0 + 10, y0 + 52), st, font=F(9), fill=col, anchor="lm")
    softkeys(img, [("MEMORY", "24 channels"), ("SCAN", "memories"), ("ENTER", "frequency"), ("CLOSE", "")],
             y=272)
    return img


# ------------------------------------------------------------------ screen 6: guided self-test
def test_screen():
    img, d = screen()
    status_bar(img, [("pill", "SERVICE", AMBER), ("txt", "self-test"), ("dim", "firmware 1.0.0")],
               [("clock", "10:12:55"), ("usb", ""), ("dim", "27°C"), ("dim", "13.8 V")])
    d.text((10, 34), "Self-test after assembly", font=F(14, True), fill=TEXT, anchor="lm")
    d.text((W - 10, 34), "8 of 12  ·  about 2 min left", font=F(10), fill=DIM, anchor="rm")
    d.rounded_rectangle((10, 45, W - 10, 49), radius=2, fill=PANEL2)
    d.rounded_rectangle((10, 45, 10 + (W - 20) * 8 / 12, 49), radius=2, fill=AMBER)
    items = [("ok", "Supply", "13.79 V · 0.41 A"), ("ok", "Rails 5 V / 3.3 V", "5.02 V · 3.31 V"),
             ("ok", "I²C devices", "5 of 5"), ("ok", "Si5351", "PLL A and B locked"),
             ("ok", "Codec", "93.75 kS/s · −108 dBFS"), ("ok", "Relays", "13 of 13 · coil 4.7 V"),
             ("ok", "Display, touch, encoder, buttons", "confirmed"),
             ("ok", "Loudspeaker → internal microphone", "1 kHz at −31 dBFS"),
             ("run", "Receiver 10 m", "measuring the noise floor …"),
             ("wait", "Receivers 20 m, 40 m, 80 m", "waiting"),
             ("need", "Transmitter 20 m, 1 W into a dummy load", "needs your OK"),
             ("need", "Frequency calibration", "needs a reference station")]
    y = 56
    for st, name, val in items:
        if st == "run":
            d.rectangle((4, y - 1, W - 4, y + 15), fill=(14, 38, 54))
        icon, col = {"ok": ("✓", GREEN), "run": ("●", CYAN), "wait": ("–", FAINT), "need": ("!", AMBER)}[st]
        d.text((14, y + 7), icon, font=F(12, True), fill=col, anchor="mm")
        d.text((28, y + 7), name, font=F(11, st == "run"), fill=TEXT if st != "wait" else DIM, anchor="lm")
        vc = {"ok": DIM, "run": CYAN, "wait": FAINT, "need": AMBER}[st]
        d.text((W - 10, y + 7), val, font=F(10), fill=vc, anchor="rm")
        y += 17
    d.rounded_rectangle((4, 260, W - 4, 271), radius=4, fill=(58, 42, 6))
    d.text((W / 2, 265.5), "Next: a 50 Ω dummy load on the antenna jack, then START", font=F(9, True),
           fill=(255, 214, 120), anchor="mm")
    softkeys(img, [("START", "TX test", "on"), ("SKIP", "step"), ("REPEAT", "step"), ("REPORT", "→ PC"),
                   ("CALIB.", "menu"), ("BACK", "")], y=275)
    return img


# ------------------------------------------------------------------ sheet
SC = 2
CAPTIONS = {
    "en": ("OpenShortWave · the planned display",
           "4″ display, 480 × 320 pixels, shown twice the size (each pixel of the display = 2 × 2 pixels)",
           ("1 · Receive SSB, the main screen: spectrum, waterfall, passband, S-meter in dBm",
            "2 · Transmit: the own signal through the tap, power, SWR, the reason for a limit",
            "3 · FT8 without a PC: tap a line to answer, the QSO runs by itself",
            "4 · CW: decoder, transmit buffer, keyboard on the screen (the knob sets the speed)",
            "5 · Bands: the last frequency of each band, what is fitted and what is locked",
            "6 · Service: the guided self-test with instructions"),
           "Mockup: the signals, call signs (Q prefixes belong to no country, N0CALL stands for one) and every value "
           "are invented.",
           "Font DejaVu Sans (free licence). Soft keys 44 px high, keyboard keys 46 × 30 px (resistive touch); "
           "everything also works with the knob and the two buttons."),
    "de": ("OpenShortWave · Entwurf der Bedienoberfläche",
           "4″-Display 480 × 320 Pixel, hier zweifach vergrößert (jeder Pixel des Displays = 2 × 2 Pixel)",
           ("1 · Empfang SSB, Startbildschirm: Spektrum, Wasserfall, Durchlassbereich, S-Meter in dBm",
            "2 · Senden: das eigene Signal über den Messabgriff, Leistung, SWR, Grund der Begrenzung",
            "3 · FT8 ohne PC: Zeile antippen zum Antworten, automatischer QSO-Ablauf",
            "4 · CW: Decoder, Sendepuffer, Bildschirmtastatur (Drehgeber = Tempo)",
            "5 · Bandwahl: letzte Frequenz je Band, Bestückung und Sperren sichtbar",
            "6 · Service: geführter Selbsttest mit Anweisungen"),
           "Mockup: Signale, Rufzeichen (Q-Präfixe sind keinem Land zugeteilt, N0CALL ist ein Platzhalter) und alle "
           "Messwerte sind erfunden.",
           "Schrift DejaVu Sans (freie Lizenz). Softkeys 44 px hoch, Tastaturtasten 46 × 30 px (resistiver Touch); "
           "alles auch mit Drehgeber und zwei Tasten bedienbar."),
}


def sheet_of(screens, lang):
    title, sub, caps, note1, note2 = CAPTIONS[lang]
    M, G, TH = 44, 44, 40
    cw_, ch_ = W * SC, H * SC
    sheet_w = M * 2 + cw_ * 2 + G
    sheet_h = M + 70 + 3 * (TH + ch_) + 2 * G + 90
    sheet = Image.new("RGB", (sheet_w, sheet_h), (26, 29, 34))
    sd = ImageDraw.Draw(sheet)
    sd.text((M, M + 14), title, font=F(30, True), fill=(240, 240, 240), anchor="lm")
    sd.text((M, M + 50), sub, font=F(17), fill=(170, 176, 186), anchor="lm")
    for i, (img, cap) in enumerate(zip(screens, caps)):
        cx, cy = i % 2, i // 2
        x0 = M + cx * (cw_ + G)
        y0 = M + 70 + cy * (TH + ch_ + G)
        sd.text((x0, y0 + TH / 2 - 2), cap, font=F(17, True), fill=(225, 228, 232), anchor="lm")
        sd.rounded_rectangle((x0 - 8, y0 + TH - 8, x0 + cw_ + 8, y0 + TH + ch_ + 8), radius=14, fill=(4, 5, 7))
        sheet.paste(img.convert("RGB").resize((cw_, ch_), Image.NEAREST), (x0, y0 + TH))
    sd.text((M, sheet_h - 50), note1, font=F(16), fill=(170, 176, 186), anchor="lm")
    sd.text((M, sheet_h - 24), note2, font=F(16), fill=(170, 176, 186), anchor="lm")
    return sheet


def main():
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("--blog", type=Path, metavar="FILE", help="also the overview with German captions (JPEG)")
    args = ap.parse_args()
    screens = [main_screen(), tx_screen(), ft8_screen(), cw_screen(), band_screen(), test_screen()]
    OUT.mkdir(parents=True, exist_ok=True)
    for i, img in enumerate(screens):
        img.convert("RGB").save(OUT / f"screen{i + 1}.png", optimize=True)
    main_screen("5 W").convert("RGB").save(OUT / "screen1-5w.png", optimize=True)
    sheet = sheet_of(screens, "en")
    sheet.save(OUT / "osw-ui-mockup.png", optimize=True)
    print(f"{OUT}: screen1-6.png, screen1-5w.png, osw-ui-mockup.png {sheet.size[0]} x {sheet.size[1]}")
    if args.blog:
        sheet_of(screens, "de").save(args.blog, quality=85)
        print(f"{args.blog}: the overview with German captions")


if __name__ == "__main__":
    main()
