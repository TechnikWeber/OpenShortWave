"""The fonts of the display: DejaVu Sans, Sans Bold and Sans Mono as LVGL bitmap fonts with 4 bits per pixel,
rendered with Pillow as tools/ui_mockup.py draws them, so that the screens of the firmware look like the mockup.

    python firmware/osw/tools/gen_fonts.py                        # writes src/gui/fonts.c and src/gui/fonts.h
    python firmware/osw/tools/gen_fonts.py --only pic_26 pic_40   # only these fonts anew, the others as they are:
                                                                  # another Pillow draws every glyph a little otherwise

The DejaVu fonts come with matplotlib (mpl-data/fonts/ttf), their licence is src/gui/LICENSE_DEJAVU: Bitstream Vera
with the DejaVu changes in the public domain. The glyphs are stored as LVGL's lv_font_fmt_txt fonts: plain bitmaps,
rows packed continuously, the advance in 1/16 px; no kerning.
SPDX-License-Identifier: MIT (this script)
"""
import argparse
import re
from pathlib import Path

import matplotlib
from fontTools.ttLib import TTFont
from PIL import Image, ImageDraw, ImageFont

FD = Path(matplotlib.get_data_path()) / "fonts" / "ttf"
OUT = Path(__file__).resolve().parents[1] / "src" / "gui"
ASCII = "".join(chr(c) for c in range(0x20, 0x7F))
EXTRA = "°±²³µ·×ßäöüÄÖÜ–—…−→←↑↓▲▼▸◂●○✓✗⌫≡Ω″′⏎⇧"
DIGITS = " +-.0123456789"
CAPITALS = "".join(chr(c) for c in range(0x20, 0x60))
FACES = {"sans": "DejaVuSans.ttf", "sans_bold": "DejaVuSans-Bold.ttf", "mono": "DejaVuSansMono.ttf",
         "mono_bold": "DejaVuSansMono-Bold.ttf"}
# name: face, size in px, characters. The sizes are those of the mockup; freq: the digits of the frequency; pic: the
# texts in a painted SSTV picture.
FONTS = [(f"sans_{s}", "sans", s, ASCII + EXTRA) for s in (7, 8, 9, 10, 11, 12)] + \
        [(f"sans_bold_{s}", "sans_bold", s, ASCII + EXTRA) for s in (8, 9, 10, 11, 12, 13, 14, 15, 17)] + \
        [(f"mono_{s}", "mono", s, ASCII + EXTRA) for s in (10, 11, 12, 14)] + \
        [(f"mono_bold_{s}", "mono_bold", s, ASCII + EXTRA) for s in (11, 12)] + \
        [(f"freq_{s}", "sans_bold", s, DIGITS) for s in (20, 26, 34, 44)] + \
        [(f"pic_{s}", "sans_bold", s, CAPITALS) for s in (26, 40)]


def glyph(font, ch):
    """(bitmap of 4-bit values, width, height, ofs_x, ofs_y, advance in 1/16 px); ofs_y: the bottom of the box
    above the baseline."""
    adv = round(font.getlength(ch) * 16)
    x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
    if x1 <= x0 or y1 <= y0:
        return [], 0, 0, 0, 0, adv
    im = Image.new("L", (x1 - x0, y1 - y0), 0)
    ImageDraw.Draw(im).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
    box = im.point(lambda v: 255 if v >= 9 else 0).getbbox()   # what is left after the 4-bit rounding
    if box is None:
        return [], 0, 0, 0, 0, adv
    im = im.crop(box)
    w, h = im.size
    left, top = x0 + box[0], y0 + box[1]
    px = [(v * 15 + 127) // 255 for v in im.getdata()]
    return px, w, h, left, -(top + h), adv


def cmaps(codes):
    """LVGL character maps for the sorted code points: the printable ASCII as one range, the rest sparse."""
    out, gid = [], 1
    asc = [c for c in codes if 0x20 <= c < 0x7F]
    rest = [c for c in codes if not 0x20 <= c < 0x7F]
    if asc != list(range(0x20, 0x7F)):     # not the whole of it (the digits of freq_*): all in the sparse list
        asc, rest = [], codes
    if asc:
        out.append((asc[0], len(asc), gid, None))
        gid += len(asc)
    if rest:
        out.append((rest[0], rest[-1] - rest[0] + 1, gid, [c - rest[0] for c in rest]))
    return out


def font_c(name, face, size, chars):
    path = FD / FACES[face]
    font = ImageFont.truetype(str(path), size)
    have = TTFont(str(path)).getBestCmap()
    codes = sorted({ord(c) for c in chars if ord(c) in have})
    ascent, descent = font.getmetrics()
    bitmap, dsc = [], ["    {.bitmap_index = 0, .adv_w = 0, .box_w = 0, .box_h = 0, .ofs_x = 0, .ofs_y = 0},"]
    for c in codes:
        px, w, h, ox, oy, adv = glyph(font, chr(c))
        dsc.append(f"    {{.bitmap_index = {len(bitmap) // 2}, .adv_w = {adv}, .box_w = {w}, .box_h = {h}, "
                   f".ofs_x = {ox}, .ofs_y = {oy}}},   /* U+{c:04X} */")
        if len(px) % 2:
            px.append(0)                 # the next glyph starts on a byte
        bitmap += px
    data = bytes((a << 4) | b for a, b in zip(bitmap[0::2], bitmap[1::2]))
    cm = cmaps(codes)
    lines = [f"/* {name}: {FACES[face]} {size} px, {len(codes)} glyphs */"]
    lines.append(f"static LV_ATTRIBUTE_LARGE_CONST const uint8_t {name}_bitmap[] = {{")
    for i in range(0, len(data), 24):
        lines.append("    " + ", ".join(f"0x{b:02x}" for b in data[i:i + 24]) + ",")
    lines.append("};")
    lines.append(f"static const lv_font_fmt_txt_glyph_dsc_t {name}_glyphs[] = {{")
    lines += dsc
    lines.append("};")
    for i, (start, length, gid, lst) in enumerate(cm):
        if lst:
            lines.append(f"static const uint16_t {name}_list{i}[] = {{{', '.join(str(v) for v in lst)}}};")
    lines.append(f"static const lv_font_fmt_txt_cmap_t {name}_cmaps[] = {{")
    for i, (start, length, gid, lst) in enumerate(cm):
        if lst:
            lines.append(f"    {{.range_start = {start}, .range_length = {length}, .glyph_id_start = {gid}, "
                         f".unicode_list = {name}_list{i}, .glyph_id_ofs_list = NULL, .list_length = {len(lst)}, "
                         f".type = LV_FONT_FMT_TXT_CMAP_SPARSE_TINY}},")
        else:
            lines.append(f"    {{.range_start = {start}, .range_length = {length}, .glyph_id_start = {gid}, "
                         f".unicode_list = NULL, .glyph_id_ofs_list = NULL, .list_length = 0, "
                         f".type = LV_FONT_FMT_TXT_CMAP_FORMAT0_TINY}},")
    lines.append("};")
    lines.append(f"static const lv_font_fmt_txt_dsc_t {name}_dsc = {{.glyph_bitmap = {name}_bitmap, "
                 f".glyph_dsc = {name}_glyphs, .cmaps = {name}_cmaps, .kern_dsc = NULL, .kern_scale = 0, "
                 f".cmap_num = {len(cm)}, .bpp = 4, .kern_classes = 0, .bitmap_format = 0}};")
    cap = -font.getbbox("H", anchor="ls")[1] if "H" in chars else ascent
    xh = -font.getbbox("x", anchor="ls")[1] if "x" in chars else ascent // 2
    lines.append(f"const lv_font_t osw_font_{name} = {{.get_glyph_dsc = lv_font_get_glyph_dsc_fmt_txt, "
                 f".get_glyph_bitmap = lv_font_get_bitmap_fmt_txt, .line_height = {ascent + descent}, "
                 f".base_line = {descent}, .cap_height = {cap}, .x_height = {xh}, .subpx = LV_FONT_SUBPX_NONE, "
                 f".underline_position = -1, .underline_thickness = 1, .static_bitmap = 1, "
                 f".dsc = &{name}_dsc, .fallback = NULL, .user_data = NULL}};")
    return "\n".join(lines) + "\n", len(data), len(codes)


def old_fonts():
    """The fonts as they stand in fonts.c: name -> text."""
    parts = re.split(r"(?m)^(?=/\* [a-z0-9_]+: DejaVu)", (OUT / "fonts.c").read_text(encoding="utf-8"))
    return {re.match(r"/\* ([a-z0-9_]+):", p).group(1): p.rstrip("\n") + "\n" for p in parts[1:]}


def main():
    ap = argparse.ArgumentParser(description="the fonts of the display")
    ap.add_argument("--only", nargs="+", metavar="FONT", help="only these anew (sans_12, pic_40, ...)")
    only = ap.parse_args().only
    old = old_fonts() if only else {}
    head = ("// Generated by tools/gen_fonts.py from the DejaVu fonts of matplotlib; do not edit. The glyphs keep the\n"
            "// DejaVu licence (Bitstream Vera, the DejaVu changes in the public domain): src/gui/LICENSE_DEJAVU.\n")
    parts, total = [], 0
    for name, face, size, chars in FONTS:
        if only and name not in only:
            parts.append(old[name])
            continue
        text, n, glyphs = font_c(name, face, size, chars)
        parts.append(text)
        total += n
        print(f"osw_font_{name}: {glyphs} glyphs, {n} bytes of bitmap")
    (OUT / "fonts.c").write_text(head + '#include "fonts.h"\n\n' + "\n".join(parts), encoding="utf-8", newline="\n")
    decl = "".join(f"extern const lv_font_t osw_font_{name};   // {FACES[face]} {size} px\n"
                   for name, face, size, _ in FONTS)
    (OUT / "fonts.h").write_text(head + "// SPDX-License-Identifier: MIT\n#pragma once\n#include \"lvgl.h\"\n\n" + decl,
                                 encoding="utf-8", newline="\n")
    lic = FD / "LICENSE_DEJAVU"
    (OUT / "LICENSE_DEJAVU").write_bytes(lic.read_bytes().replace(b"\r\n", b"\n"))
    print(f"{OUT / 'fonts.c'}: {len(FONTS)} fonts, {total} bytes of bitmaps written anew")


if __name__ == "__main__":
    main()
