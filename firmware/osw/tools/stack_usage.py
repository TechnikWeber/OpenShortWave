#!/usr/bin/env python3
# The stacks of the RP2350's two cores, estimated from what GCC writes beside each object with -fstack-usage and
# -fcallgraph-info=su (CMakeLists.txt sets both for the firmware): every function's frame and its calls. The report
# gives the deepest chain from each core's loop and from each interrupt that can stop it (core 0: the USB worker, then
# TinyUSB's USBCTRL handler or the pico-sdk's alarms; core 1: the transmitter's fast checks), each interrupt with the
# frame the core pushes for it, against each core's stack as the image has it (core 0: both scratch banks, 8 kB;
# core 1: 4 kB in main RAM).
#
# A call through a function pointer (GCC gives its place: cmd->fn(o, argc, argv)) goes to the functions the sources
# store in a pointer of that name: in an initializer (.fn = c_status, or by position in a table of cons_cmd), by an
# assignment (disp->flush_cb = flush_cb), and through the parameters of the functions that store them (flush_cb is the
# second parameter of lv_display_set_flush_cb, and lcd.c passes lcd_flush there); only functions whose address the
# image holds count, and where the pointer's type can be followed, only those with its parameters. A call this cannot
# place counts nothing and is listed, recursion is followed once and listed, and a function GCC wrote nothing for
# (newlib, assembly) counts with a guess. Only LVGL's walks down the tree of its objects (WALKS: it draws the children
# of an object by calling itself) count once for each level of the screens' deepest nesting, GUI_NEST of
# src/gui/gui.h, which test_gui.c holds against every screen. LVGL's events are followed one by one (SEND): what a
# touch calls, a redraw does not. Every chain the code allows counts, used or not (an image in a font, say): an
# estimate from above, but not a bound. So a second estimate leaves out what the screens never use: UNUSED, and the
# callbacks of LVGL's classes that the code never makes: no function that creates one, nor one of a class built on it,
# is reached by direct calls from the cores' roots or from a function whose address the image holds.
# (LVGL's default theme names lv_chart_class, say, which brings the chart's file with its callbacks into the image.)
# What the radio really used: `info`, stack_free and core1_stack_free.
#
#   python3 tools/stack_usage.py BUILD [--elf BUILD/osw.elf] [--summary FILE]
#   python3 tools/stack_usage.py BUILD --skip-part lvgl,gui   (a build that never starts the display: the bench)
#   python3 tools/stack_usage.py BUILD --roots app_poll,lv_timer_handler   (any functions, e.g. of the PC build)
# SPDX-License-Identifier: MIT
import argparse
import bisect
import os
import pathlib
import re
import struct
import sys
from collections import defaultdict

EXC_FRAME = 104    # what the core pushes for an interrupt with the FPU's registers (26 words; 32 bytes without)
CHAIN = 16         # the pico-sdk's dispatcher of a shared interrupt (irq_handler_chain, assembly), a guess
# Each core: its stack and its levels, the loop first, then what can stop it, lowest priority first; one handler of a
# level at a time. The stacks are those of the image when it is given (elf_stacks): core 0 from __StackBottom to
# __StackTop (PICO_STACK_SIZE, both scratch banks), core 1 the array g_core1_stack (hal_rp2350.c).
CORES = [
    ("core 0", 8192, [
        ("the main loop", ["main"], 0),
        ("the USB worker (a user interrupt of the lowest priority, hal_rp2350.c)", ["usb_worker"], EXC_FRAME),
        ("USBCTRL (TinyUSB's handler, then usb_kick) or the pico-sdk's alarms, of the same priority",
         ["dcd_rp2040_irq", "usb_kick", "alarm_pool_irq_handler"], EXC_FRAME + CHAIN),
    ]),
    ("core 1", 4096, [
        ("core 1's loop (main.c)", ["core1_main"], 0),
        ("the transmitter's fast checks (tx_isr, priority 0) or a flash write's lockout",
         ["tx_isr", "multicore_lockout_handler"], EXC_FRAME),
    ]),
]
# LVGL's features that neither the screens nor the default theme use, left out of the second estimate (as --cut: a
# name: its calls; >name: every call to it; caller>callee: that call). The screens make lv_obj, lv_label and
# lv_canvas (RGB565, like the display) and draw on the canvases only text (lv_draw_label), with Montserrat and DejaVu
# in bitmaps; they set no shadows, blur, transformations or recoloring, nor anything that draws a widget through a
# layer of its own, and the default theme gives shadows and clipped corners only to classes they never make.
UNUSED = [
    ([">lv_draw_layer_finish_drop_shadow", ">lv_draw_sw_box_shadow", ">lv_draw_sw_blur"],
     "shadows and blur (the theme gives box shadows only to buttons and LEDs)"),
    ([">lv_draw_sw_layer", ">lv_draw_sw_mask_rect"],
     "layers drawn onto their parent and the masks of clipped corners (clip_corner, opa_layered, blend modes, "
     "masks, transformations)"),
    ([">lv_draw_sw_blend_color_to_argb8888", ">lv_draw_sw_blend_image_to_argb8888", ">lv_draw_sw_blend_color_to_a8",
      ">lv_draw_sw_blend_image_to_a8"], "drawing into buffers of ARGB8888 or A8 (layers)"),
    ([">lv_draw_sw_transform"], "images drawn pixel by pixel (rotated or scaled, with a color key, or rounded and "
                                "recolored)"),
    (["draw_letter_cb>lv_draw_sw_image"], "rotated letters and letters that are images"),
    ([">lv_draw_sw_arc", ">lv_draw_sw_line", ">lv_draw_sw_triangle"],
     "arcs, lines and triangles (only the arc, chart, line and scale widgets draw them)"),
    (["lv_draw_finalize_task_creation>lv_obj_send_event"],
     "the events of each draw task (LV_OBJ_FLAG_SEND_DRAW_TASK_EVENTS, which only the calendar sets)"),
    (["keys_release_all>on_key", "keys_release_all>fire"],
     "the release of the held controls when their map changes (it ends a transmission and draws nothing)"),
]
# LVGL sends every event through the same functions: a chain would go from any event to any callback, an area to be
# drawn again would press the soft keys, and they would draw the screen for a screenshot. So a function that gets an
# event (a parameter lv_event_t *, or one of SEND, whose parameter 1 names it) has a copy here for each event: it calls
# only the callbacks given for that event (ADD; or for all of them, or for one the source does not name), and nothing
# in an if (code == LV_EVENT_X) for others. Events of objects and of the display or an input device stay apart.
SEND = {"lv_obj_send_event": "object", "lv_display_send_event": "display", "lv_indev_send_event": "display",
        "lv_event_push_and_send": "display"}
ADD = {"lv_obj_add_event_cb": "object", "lv_display_add_event_cb": "display", "lv_indev_add_event_cb": "display"}
EVENT = re.compile(r"(?:[^?:]*\?)?\s*(LV_EVENT_\w+)\s*(?::\s*(LV_EVENT_\w+)\s*)?")   # X, or was ? X : Y
CODE_IS = re.compile(r"[\s(]*(?:\w*code|lv_event_get_code\s*\(\s*\w+\s*\))\s*==\s*(LV_EVENT_\w+)[\s)]*")
# LVGL's functions that go down the tree of objects (event_send_core: up, to the parents) by calling themselves, or in
# turn: a chain that enters one counts all its functions once for each level (nesting). In the order of the calls.
WALKS = [
    ("lv_obj_refr", "lv_obj_redraw"),   # drawing
    ("lv_refr_get_top_obj",),           # the object that covers an area
    ("layout_update_core",), ("lv_obj_move_children_by",),
    ("refresh_children_style",), ("report_style_change_core",),
    ("obj_delete_core",), ("walk_core",), ("lv_indev_search_obj",), ("event_send_core",),
]
NEST = re.compile(r"^#define\s+GUI_NEST\s+(\d+)", re.M)
# where the main loop's deepest chains start, for the table of its parts
PARTS_OF_MAIN = ["app_init", "app_poll", "plat_usb_poll", "plat_gui_poll", "plat_service", "cons_exec",
                 "cat_input", "lv_timer_handler", "ft8rx_poll", "ft8tx_poll", "tx_poll"]
LIB = {   # frames of functions without GCC's data: newlib, libgcc and the pico-sdk's assembly (guesses)
    "memcpy": 16, "memset": 8, "memmove": 16, "memcmp": 8, "memchr": 8, "strlen": 0, "strcmp": 8, "strncmp": 8,
    "strchr": 8, "strrchr": 8, "strcpy": 8, "strncpy": 16, "strcat": 8, "strstr": 24, "strpbrk": 8, "strspn": 8,
    "strcspn": 8, "strtol": 48, "strtoul": 48, "strtoll": 48, "strtod": 160, "strtof": 160, "atoi": 48,
    "atof": 160, "abs": 0, "labs": 0, "qsort": 96, "isalpha": 0, "isdigit": 0, "isspace": 0, "toupper": 0,
    "tolower": 0, "isxdigit": 0, "isalnum": 0, "isupper": 0, "islower": 0, "isprint": 0, "ispunct": 0,
}
UNKNOWN = 64       # any other function GCC wrote nothing for
SKIP_DIRS = {".git", "test", "tests", "docs", "doc", "examples", "example", "hw", "tools", "bazel", "build",
             "node_modules", "web"}

NODE = re.compile(r'node: \{ title: "([^"]*)" label: "([^"]*)"( shape : ellipse)? \}')
EDGE = re.compile(r'edge: \{ sourcename: "([^"]*)" targetname: "([^"]*)"(?: label: "([^"]*)")? \}')
FRAME = re.compile(r'\\n(\d+) bytes \(([a-z,]+)\)')
INDIRECT = "__indirect_call"
TYPEDEF_FN = re.compile(r"typedef\s+[^;{}()]*?\(\s*\*\s*(\w+)\s*\)\s*\(((?:[^;{}()]|\([^()]*\))*)\)\s*;", re.S)
PTR_DECL = re.compile(r"\(\s*\*\s*(?:const\s+)?(\w+)\s*(?:\[[^\]]*\])?\s*\)\s*\(((?:[^;{}()]|\([^()]*\))*)\)", re.S)
TYPED_DECL = re.compile(r"\b(\w+)(?:\s*\*+\s*|\s+)(?:const\s+)?(\w+)\s*(?:\[[^\]]*\])?\s*[;,)=]")
GLOBAL_DECL = re.compile(r"^(?:extern\s+|static\s+)?(?:const\s+)?(\w+)\s*(?:\*\s*(?:const\s+)?)*(\w+)\s*"
                         r"(?:\[[^\]]*\])?\s*[;=]", re.M)
QUALIFIERS = re.compile(r"\b(const|volatile|restrict|__restrict|__restrict__|struct|enum|union|register|"
                        r"LV_ATTRIBUTE_FAST_MEM|__not_in_flash_func)\b")
QUAL_WORDS = {"const", "volatile", "restrict", "__restrict", "__restrict__", "struct", "enum", "union", "register"}
TYPE_WORDS = {"int", "char", "short", "long", "unsigned", "signed", "float", "double", "void", "bool", "_Bool"}
KEYWORDS = {"return", "sizeof", "case", "goto", "else", "if", "while", "for", "do", "switch", "break", "continue",
            "typedef", "static", "extern", "inline", "default", "const", "struct", "union", "enum"}
ATTR = r"(?:__attribute__\s*\(\(.*?\)\)|[A-Z_][A-Z0-9_]*(?:\s*\([^()]*\))?)"
STRUCT_OPEN = re.compile(r"\b(typedef\s+)?(?:struct|union)\s+(?:" + ATTR + r"\s*)*?(\w+)?\s*\{")
# comments to blanks, and the insides of strings and characters: the parsing below sees code only, at the same offsets
SCRUB = re.compile(r'//[^\n]*|/\*.*?\*/|"(?:[^"\\\n]|\\.)*"|\'(?:[^\'\\\n]|\\.)*\'', re.S)
CAST = r"(?:\(\s*(?:const\s+|struct\s+)?\w+(?:\s+\w+)*\s*\**\s*\)\s*)?"
DESIG = re.compile(r"\.\s*(\w+)\s*=\s*" + CAST + r"&?\s*([A-Za-z_]\w*)\s*(?=[,;}\n])")   # .fn = c_status, s.cb = f;
ARROW = re.compile(r"->\s*(\w+)\s*=\s*" + CAST + r"&?\s*([A-Za-z_]\w*)\s*;")             # disp->flush_cb = flush_cb;
PLAIN = re.compile(r"(?<![\w.>])([A-Za-z_]\w*)\s*=\s*" + CAST + r"&?\s*([A-Za-z_]\w*)\s*;")   # g_core1 = fn;
FNVAR = re.compile(r"\(\s*\*\s*(?:const\s+)?(\w+)\s*\)\s*\([^;{}]*?\)\s*=\s*" + CAST + r"&?\s*([A-Za-z_]\w*)\s*;")
ARRAY_INIT = re.compile(r"(?<![\w.>])([A-Za-z_]\w*)\s*(?:\[[^\]]*\]\s*)+(?:\)\s*\([^;{}]*?\)\s*)?=\s*\{")
STRUCT_INIT = re.compile(r"\b([A-Za-z_]\w*)\s+(?:const\s+)?([A-Za-z_]\w*)\s*(\[[^\]]*\])?\s*=\s*\{")
CHAIN_RX = r"(?:\w+\s*(?:\[[^\]]*\])?\s*(?:->|\.)\s*)*"   # obj->class_p. or g_app.cat.
BRACKETS = {"{": re.compile(r"[{}]"), "(": re.compile(r"[()]"), "[": re.compile(r"[\[\]]")}


def key(path):
    return os.path.normcase(os.path.normpath(path))


def scrub(text):
    def blank(m):
        s = m.group(0)
        if s[0] in "\"'":
            return s[0] + " " * (len(s) - 2) + s[0]
        return re.sub(r"[^\n]", " ", s)
    return SCRUB.sub(blank, text)


def block(text, i):
    """The end of the bracket that opens at text[i]: the index after its partner."""
    o, depth = text[i], 0
    for m in BRACKETS[o].finditer(text, i):
        depth += 1 if m.group(0) == o else -1
        if depth == 0:
            return m.end()
    return len(text)


def split_top(text):
    """text split at the commas outside brackets."""
    parts, depth, cur = [], 0, []
    for ch in text:
        if ch in "([{":
            depth += 1
        elif ch in ")]}":
            depth -= 1
        if ch == "," and depth == 0:
            parts.append("".join(cur).strip())
            cur = []
        else:
            cur.append(ch)
    parts.append("".join(cur).strip())
    return parts


def norm_params(text):
    """A parameter list without names and qualifiers: '(lv_obj_t * obj, const char *s)' -> ('lv_obj_t*', 'char*')."""
    out = []
    for p in split_top(scrub(text)):
        p = QUALIFIERS.sub(" ", p).strip()
        if not p or p == "void":
            continue
        if p == "...":
            out.append("...")
            continue
        if re.search(r"\(\s*\*", p):
            out.append("fn*")
            continue
        stars = p.count("*") + len(re.findall(r"\[[^\]]*\]", p))
        toks = re.sub(r"\[[^\]]*\]", " ", p).replace("*", " ").split()
        if len(toks) >= 2 and toks[-1] not in TYPE_WORDS:
            toks = toks[:-1]   # the name
        out.append(" ".join(toks) + "*" * stars)
    return tuple(out)


def part_of(path):
    p = path.replace("\\", "/").lower()
    for k, part in (("/lib/lvgl/", "lvgl"), ("/tinyusb/", "tinyusb"), ("/ft8_lib/", "ft8_lib"),
                    ("/pico-sdk/", "pico-sdk")):
        if k in p:
            return part
    return "osw"


def area_of(path):
    """part_of, with the screens (src/gui and the platform's gui_rp2350.c) apart from the rest of OSW: gui."""
    p = path.replace("\\", "/").lower()
    return "gui" if "/src/gui/" in p or p.endswith("/gui_rp2350.c") else part_of(path)


class Func:
    __slots__ = ("title", "name", "file", "line", "col", "frame", "calls", "sites", "at")

    def __init__(self, title, name, loc, frame):
        self.title, self.name, self.frame = title, name, frame
        m = re.match(r"(.*):(\d+):(\d+)$", loc)
        self.file, self.line, self.col = (m.group(1), int(m.group(2)), int(m.group(3))) if m else (loc, 0, 0)
        self.calls, self.sites = set(), []
        self.at = defaultdict(set)   # the places of its calls: {the called function: file:line:col}


def read_ci(build):
    funcs = {}
    files = sorted(pathlib.Path(build).rglob("*.ci"))
    for ci in files:
        text = ci.read_text(encoding="utf-8", errors="replace")
        for title, label, ellipse in NODE.findall(text):
            m = FRAME.search(label)
            if ellipse or not m:
                continue
            parts = label.split("\\n")
            f = funcs.get(title)
            if f is None:
                funcs[title] = Func(title, parts[0], parts[1] if len(parts) > 1 else "", int(m.group(1)))
            else:   # a weak and a strong one, or an inline function in several objects: the larger
                f.frame = max(f.frame, int(m.group(1)))
        for src, dst, loc in EDGE.findall(text):
            f = funcs.get(src)
            if f is None:
                continue
            if dst == INDIRECT:
                f.sites.append(loc)
            else:
                f.calls.add(dst)
                f.at[dst] |= {loc} - {""}
    return funcs, len(files)


def flat_body(body):
    """A struct's body with the braces of nested structs and unions taken out (their members count as its own)."""
    body = re.sub(r"\b(?:struct|union)\s*\w*\s*\{", " ", body)
    return re.sub(r"\}\s*\w*\s*(?=;)", " ", body)


def parse_members(body):
    """name -> ("fn", parameters) or ("type", type name) for the members of a struct's body, in their order."""
    members = {}
    body = re.sub(r"^\s*#.*$", "", flat_body(body), flags=re.M)
    for decl in body.split(";"):
        decl = decl.strip()
        if not decl:
            continue
        m = PTR_DECL.search(decl)
        if m:
            members[m.group(1)] = ("fn", norm_params(m.group(2)))
            continue
        d = QUALIFIERS.sub(" ", decl)
        first, *more = d.split(",")
        m = re.match(r"\s*(\w+(?:\s+(?:int|char|long|short))*)\s*[\s*]\s*(\w+)\s*(?:\[[^\]]*\])*\s*(?::.*)?$", first)
        if not m:
            continue
        typ = m.group(1).split()[-1] if m.group(1).split()[0] in TYPE_WORDS else m.group(1).split()[0]
        members[m.group(2)] = ("type", typ)
        for n in more:
            k = re.match(r"[\s*]*(\w+)", n)
            if k:
                members[k.group(1)] = ("type", typ)
    return members


class Def:
    """A function definition found in the text: its name, where it starts and ends, its parameters' names."""
    __slots__ = ("name", "start", "end", "names")

    def __init__(self, name, start, end, names):
        self.name, self.start, self.end, self.names = name, start, end, names


class Sources:
    """The C sources: types, the values stored in function pointers, and the text at a call."""

    def __init__(self, roots, funcs):
        self.raw, self.text, self.starts = {}, {}, {}
        for r in roots:
            for dirpath, dirnames, filenames in os.walk(r):
                dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS]
                for f in filenames:
                    if f.endswith((".c", ".h")):
                        self.load(os.path.join(dirpath, f))
        self.nfiles = len(self.text)
        for f in {fn.file for fn in funcs.values() if fn.file}:   # a function's source outside the roots
            self.load(f)
        self.funcs = funcs
        self.fnames = {fn.name.split(".")[0] for fn in funcs.values()}
        self.fnames |= {n[len("__wrap_"):] for n in self.fnames if n.startswith("__wrap_")}
        self.typedefs, self.alias, self.structs, self.var_struct = {}, {}, defaultdict(dict), {}
        for k, t in self.text.items():
            self.read_types(k, t)
        self.ptr = defaultdict(lambda: defaultdict(set))   # part -> name -> parameter lists of pointers so named
        self.globals = defaultdict(set)                     # a variable at file scope -> its type names
        self.assign = defaultdict(list)                     # member -> [(value, file, offset, struct, offset)]
        self.var_assign = defaultdict(list)                 # variable -> [(value, file, offset)]
        for k, t in self.text.items():
            self.read_values(k, t)
        self.memo, self.calls_memo, self.sig_memo, self.owner_memo = {}, {}, {}, {}
        self.lines, self.braces, self.blocks, self.def_memo = {}, {}, {}, {}

    def load(self, path):
        k = key(path)
        if k not in self.text:
            try:
                raw = pathlib.Path(path).read_text(encoding="utf-8", errors="replace")
            except OSError:
                raw = ""
            self.raw[k], self.text[k] = raw, scrub(raw)
            self.starts[k] = [0] + [m.end() for m in re.finditer("\n", raw)]
        return k

    def read_types(self, k, t):
        for m in TYPEDEF_FN.finditer(t):
            self.typedefs[m.group(1)] = norm_params(m.group(2))
        for m in re.finditer(r"typedef\s+(?:struct|union)\s+(\w+)\s+(\w+)\s*;", t):
            self.alias[m.group(2)] = m.group(1)
        for m in re.finditer(r"typedef\s+(?:const\s+)?(\w+)\s+(\w+)\s*;", t):
            if m.group(1) not in ("struct", "union", "enum"):
                self.alias.setdefault(m.group(2), m.group(1))
        for m in STRUCT_OPEN.finditer(t):
            end = block(t, m.end() - 1)
            semi = t.find(";", end)
            after = re.findall(r"[A-Za-z_]\w*", t[end:semi]) if 0 <= semi - end < 200 else []
            keys = [m.group(2)] if m.group(2) else []
            if m.group(1):
                keys += after
            elif after:   # static struct { ... } SH;
                kk = keys[0] if keys else f"struct@{k}:{m.start()}"
                keys = [kk]
                for v in after:
                    if v not in KEYWORDS:
                        self.var_struct[v] = kk
            if keys:
                members = parse_members(t[m.end():end - 1])
                for kk in keys:
                    self.structs[kk].update(members)

    def read_values(self, k, t):
        part = part_of(k)
        for m in PTR_DECL.finditer(t):
            self.ptr[part][m.group(1)].add(norm_params(m.group(2)))
        for m in TYPED_DECL.finditer(t):
            if m.group(1) in self.typedefs:
                self.ptr[part][m.group(2)].add(self.typedefs[m.group(1)])
        for m in GLOBAL_DECL.finditer(t):
            if m.group(1) not in KEYWORDS:
                self.globals[m.group(2)].add(m.group(1))
        for rx in (DESIG, ARROW):   # the struct it belongs to: when it is asked for (entry_owner)
            for m in rx.finditer(t):
                self.assign[m.group(1)].append((m.group(2), k, m.start(2), None, m.start(1)))
        for rx in (PLAIN, FNVAR):
            for m in rx.finditer(t):
                self.var_assign[m.group(1)].append((m.group(2), k, m.start(2)))
        for m in FNVAR.finditer(t):   # uint32_t (*const lv_text_encoded_next)(...) = lv_text_utf8_next;
            self.globals[m.group(1)].add("fn")
        for m in ARRAY_INIT.finditer(t):   # a table of functions, or of structs with them
            end = block(t, m.end() - 1)
            for x in re.finditer(r"(?<![\w.>])[A-Za-z_]\w*(?![\w(])", t[m.end():end - 1]):
                if x.group(0) in self.fnames:
                    self.var_assign[m.group(1)].append((x.group(0), k, m.end() + x.start()))
        for m in STRUCT_INIT.finditer(t):   # values by position: {"status", "", "...", c_status}
            typ = m.group(1)
            if typ in KEYWORDS or typ in TYPE_WORDS or not self.struct_of(typ):
                continue
            end = block(t, m.end() - 1)
            body = t[m.end():end - 1]
            inits = [e[1:e.rfind("}")] for e in split_top(body) if e.startswith("{")] if m.group(3) else [body]
            for init in inits:
                self.positional(typ, init, k, m.end())

    def positional(self, typ, init, k, off):
        order, owner = list(self.struct_of(typ).items()), self.canon(typ)
        for i, v in enumerate(split_top(init)):
            if not v or v[0] in ".[" or i >= len(order):
                break
            name, (kind, what) = order[i]
            if kind == "fn" or (kind == "type" and what in self.typedefs):
                self.assign[name].append((v, k, off, owner, None))

    def canon(self, typ):
        """The name a struct type is known by here (typedef struct _lv_obj_t lv_obj_t: _lv_obj_t)."""
        seen = set()
        while typ not in self.structs and typ in self.alias and typ not in seen:
            seen.add(typ)
            typ = self.alias[typ]
        return typ if typ in self.structs else None

    def canon_sig(self, sig):
        if sig is None:
            return None
        out = []
        for q in sig:
            base, stars = re.fullmatch(r"(.*?)(\**)", q).groups()
            seen = set()
            while base in self.alias and base not in seen:
                seen.add(base)
                base = self.alias[base]
            out.append("fn*" if base in self.typedefs and not stars else base + stars)
        return tuple(out)

    def has_entries(self, member, owner):
        return any(owner is None or self.entry_owner(e) in (None, owner) for e in self.assign.get(member, ()))

    def name_known(self, name, k, off):
        """Whether the sources say what a variable at a place holds: a parameter, an assigned local or global."""
        f = self.enclosing(k, off)
        if f is not None:
            if name in f.names:
                return True
            if re.search(r"(?<![\w.>])" + re.escape(name) + r"\s*=[^=]", self.text[k][f.start:off]):
                return True
        return name in self.globals and bool(self.var_assign.get(name))

    def struct_of(self, typ):
        c = self.canon(typ)
        return self.structs[c] if c else None

    def chain_type(self, chain, k, off):
        """The struct a chain of members (obj, class_p) leads to at a place, or None."""
        g = self.enclosing(k, off)
        start = g.start if g else 0
        for typ in self.var_types(chain[0], k, start, off):
            t = self.canon(typ)
            for name in chain[1:]:
                ms = self.structs.get(t) if t else None
                if not ms:
                    t = None
                    break
                if name not in ms:
                    continue   # a nested struct's name: its members count as the parent's here (flat_body)
                kind, what = ms[name]
                t = self.canon(what) if kind == "type" else None
            if t:
                return t
        return None

    def open_brace(self, k, pos):
        """The innermost brace open at pos."""
        if k not in self.braces:
            br = [(m.start(), m.group(0)) for m in re.finditer(r"[{}]", self.text[k])]
            self.braces[k] = (br, [b[0] for b in br])
        br, at = self.braces[k]
        depth = 0
        for i in range(bisect.bisect_left(at, pos) - 1, -1, -1):
            if br[i][1] == "}":
                depth += 1
            elif depth == 0:
                return br[i][0]
            else:
                depth -= 1
        return None

    def init_type(self, k, pos, depth=0):
        """The struct an initializer around pos fills: T x = {..}, (T){..}, an element of T x[] = {..}."""
        q = self.open_brace(k, pos)
        if q is None or depth > 8:
            return None
        before = self.text[k][max(0, q - 300):q]
        m = re.search(r"\(\s*(?:const\s+)?(?:struct\s+)?(\w+)\s*\)\s*$", before)
        if m:
            return self.canon(m.group(1))
        m = re.search(r"(?<![\w.>])(\w+)\s+(?:const\s+)?(\**)\s*(?:const\s+)?\w+\s*(?:\[[^\]]*\]\s*)*=\s*$", before)
        if m:
            return None if m.group(2) else self.canon(m.group(1))
        m = re.search(r"\.\s*(\w+)\s*=\s*$", before)   # .member = {..}: a struct in a struct
        if m:
            ms = self.structs.get(self.init_type(k, q, depth + 1) or "")
            kind, what = (ms or {}).get(m.group(1), (None, None))
            return self.canon(what) if kind == "type" else None
        if re.search(r"(?:[,{]|\[[^\]]*\]\s*=)\s*$", before):   # an element of an array of them
            return self.init_type(k, q, depth + 1)
        return None

    def entry_owner(self, e):
        """The struct an assignment of the index stores into: its declared type, or the type of what is before it."""
        value, k, off, owner, pm = e
        if owner is not None or pm is None:
            return owner
        if (k, pm) not in self.owner_memo:
            t, res = self.text[k], None
            i = pm - 1
            while i > 0 and t[i].isspace():
                i -= 1
            if t[i] == ">" and t[i - 1] == "-":
                i -= 2
            elif t[i] == ".":
                i -= 1
            h = i
            while h > 0 and t[h].isspace():
                h -= 1
            if t[h] in "{,":   # .write = con_write in an initializer
                res = self.init_type(k, h + 1)
            else:              # g_app.cat.write = w;  disp->flush_cb = flush_cb;
                m = re.search(r"(" + CHAIN_RX + r"\w+)\s*(?:\[[^\]]*\])?\s*$", t[max(0, h - 300):h + 1])
                if m:
                    chain = [re.match(r"\w+", x).group(0) for x in re.split(r"->|\.", m.group(1)) if x.strip()]
                    res = self.chain_type(chain, k, h)
            self.owner_memo[(k, pm)] = res
        return self.owner_memo[(k, pm)]

    def member_sigs(self, typ, chain):
        """The parameters of the pointer reached from a value of type typ through the member names of chain."""
        for k, name in enumerate(chain):
            members = self.struct_of(typ)
            if members and name not in members and k < len(chain) - 1 and chain[-1] in members:
                continue   # dsc->target.create_cb: target is a nested union, its members are dsc's own here
            if not members or name not in members:
                return None
            kind, what = members[name]
            if k == len(chain) - 1:
                if kind == "fn":
                    return {what}
                return {self.typedefs[what]} if what in self.typedefs else None
            if kind != "type":
                return None
            typ = what
        return None

    # ------------------------------------------------------------ places
    def offset(self, k, line, col):
        st = self.starts[k]
        return st[line - 1] + col - 1 if 0 < line <= len(st) else None

    def enclosing(self, k, off):
        """The function definition around an offset of a file, from the text (an inlined one too): Def or None."""
        if k not in self.blocks:   # the blocks at file scope; extern "C" { of a header does not count
            t, starts, ends, depth = self.text[k], [], [], 0
            for m in re.finditer(r"[{}]", t):
                if m.group(0) == "{":
                    if depth == 0:
                        if re.search(r'extern\s*"[^"]*"\s*$', t[max(0, m.start() - 40):m.start()]):
                            continue
                        starts.append(m.start())
                    depth += 1
                elif depth > 0:
                    depth -= 1
                    if depth == 0:
                        ends.append(m.end())
            self.blocks[k] = (starts, ends + [len(t)] * (len(starts) - len(ends)))
        starts, ends = self.blocks[k]
        i = bisect.bisect_right(starts, off) - 1
        if i < 0 or off > ends[i]:
            return None
        if (k, i) not in self.def_memo:
            t, b, d = self.text[k], starts[i], None
            w = max(0, b - 3000)
            m = re.search(r"([A-Za-z_]\w*)\s*\(((?:[^()]|\([^()]*\))*)\)\s*$", t[w:b])
            if m and m.group(1) not in KEYWORDS:
                names = []
                for q in split_top(m.group(2)):
                    p = re.search(r"\(\s*\*\s*(?:const\s+)?(\w+)", q)
                    toks = re.findall(r"[A-Za-z_]\w*", re.sub(r"\[[^\]]*\]", " ", q))
                    toks = [x for x in toks if x not in QUAL_WORDS]
                    names.append(p.group(1) if p else toks[-1] if len(toks) >= 2 else None)
                d = Def(m.group(1), w + m.start(1), ends[i], names)
            self.def_memo[(k, i)] = d
        return self.def_memo[(k, i)]

    def place(self, loc):
        """file:line:col as (file, offset), or None."""
        m = re.match(r"(.*):(\d+):(\d+)$", loc)
        k = self.load(m.group(1)) if m else None
        off = self.offset(k, int(m.group(2)), int(m.group(3))) if m else None
        return None if off is None else (k, off)

    def body(self, f):
        """The text of a function between its braces: (file, start, end)."""
        k = self.load(f.file)
        b = self.text[k].find("{", self.offset(k, f.line, f.col) or 0)
        return k, b, block(self.text[k], b)

    def runs_for(self, k, start, off, event):
        """Whether the code at a place of a function's body can run for an event: no block around it belongs to an if
        (code == LV_EVENT_X, or several of them) for others."""
        t, opened = self.text[k], []
        for m in BRACKETS["{"].finditer(t, start, off):
            if m.group(0) == "{":
                opened.append(m.start())
            elif opened:
                opened.pop()
        for b in opened:
            m = re.search(r"\bif\s*\(((?:[^(){};]|\((?:[^(){};]|\([^(){};]*\))*\))*)\)\s*$", t[max(start, b - 600):b])
            if not m or ("&&" in m.group(1) and "||" in m.group(1)):
                continue
            tests = [CODE_IS.fullmatch(x) for x in re.split(r"&&|\|\|", m.group(1))]
            names = {x.group(1) for x in tests if x}
            if names and event not in names and ("&&" in m.group(1) or all(tests)):
                return False
        return True

    def def_params(self, f):
        """The text of a function's parameters, from its definition."""
        k = self.load(f.file)
        t, i = self.text[k], self.offset(k, f.line, f.col)
        m = re.compile(r"\s*(\w+)\s*\(").match(t, i) if i is not None else None
        return t[m.end():block(t, m.end() - 1) - 1] if m else None

    def params_of(self, f):
        if f.title not in self.sig_memo:
            p = self.def_params(f)
            self.sig_memo[f.title] = norm_params(p) if p is not None else None
        return self.sig_memo[f.title]

    def call_at(self, loc):
        """What a call through a pointer calls at file:line:col: (file, offset, [base, members...], its line)."""
        m = re.match(r"(.*):(\d+):(\d+)$", loc)
        if not m:
            return None
        k = self.load(m.group(1))
        n, col = int(m.group(2)), int(m.group(3))
        off = self.offset(k, n, col)
        if off is None:
            return None
        if k not in self.lines:
            self.lines[k] = self.raw[k].split("\n")
        lines, t = self.lines[k], self.text[k]
        i = off
        while i > 0 and (t[i - 1].isalnum() or t[i - 1] == "_"):
            i -= 1
        while True:   # back over the members before it: obj->class_p->event_cb
            b = re.search(r"(\w+\s*(?:\[[^\]]*\])?\s*(?:->|\.)\s*)$", t[max(0, i - 200):i])
            if not b:
                break
            i -= len(b.group(1))
        c = re.compile(r"\s*\(?\s*\*?\s*(" + CHAIN_RX + r")(\w+)\s*\)?\s*(?:\[[^\]]*\])?\s*\(").match(t, i)
        line = lines[n - 1].strip()
        if not c:
            return k, off, [], line, None
        chain = [re.match(r"\w+", x).group(0) for x in re.split(r"->|\.", c.group(1)) if x.strip()] + [c.group(2)]
        args = t[c.end():block(t, c.end() - 1) - 1].strip()
        return k, i, chain, line, len(split_top(args)) if args else 0

    def var_types(self, var, k, start, off):
        """The type names var is declared with before off: in its function first (the last first), else in the file."""
        pat = re.compile(r"\b(?:(?:const|struct|union|enum|volatile|static|register)\s+)*([A-Za-z_]\w*)"
                         r"(?:\s+const\b)?\s*(?:\*\s*(?:const\s*)?)*\b" + re.escape(var) +
                         r"\b\s*(?:\[[^\]]*\])*\s*[=;,)]")
        t = self.text[k]
        found = [m.group(1) for m in pat.finditer(t, start, off) if m.group(1) not in KEYWORDS]
        if not found:
            found = [m.group(1) for m in pat.finditer(t, 0, start) if m.group(1) not in KEYWORDS]
        out = found[::-1]
        if var in self.var_struct:
            out.append(self.var_struct[var])
        return out + sorted(self.globals.get(var, ()))

    def sigs_at(self, at):
        """The parameter lists of the pointer called at a place, and whether its type was followed there."""
        k, off, chain = at[:3]
        g = self.enclosing(k, off)
        start = g.start if g else 0
        base, members = chain[0], chain[1:]
        for typ in self.var_types(base, k, start, off):
            if not members:
                if typ in self.typedefs:
                    return {self.typedefs[typ]}, True
                continue
            s = self.member_sigs(typ, members)
            if s:
                return s, True
        if not members:   # a pointer declared in the function: void (*out)(char, void *, size_t, size_t)
            d = [norm_params(m.group(2)) for m in PTR_DECL.finditer(self.text[k], start, off) if m.group(1) == base]
            if d:
                return {d[-1]}, True
        return set(self.ptr[part_of(k)].get(chain[-1], set())), False

    # ------------------------------------------------------------ the values of function pointers
    def calls_of(self, name):
        """Every call of a function by name: (file, offset, its arguments)."""
        if name not in self.calls_memo:
            pat, out = re.compile(r"(?<![\w.>])" + re.escape(name) + r"\s*\("), []
            for k, t in self.text.items():
                if name in t:
                    for m in pat.finditer(t):
                        out.append((k, m.start(), split_top(t[m.end():block(t, m.end() - 1) - 1])))
            self.calls_memo[name] = out
        return self.calls_memo[name]

    def value(self, v, k, off, guard, depth):
        """The functions an expression at a place can stand for: {(name, file)}."""
        if depth > 16:
            return set()
        e = re.sub(r"^" + CAST, "", v.strip()).lstrip("&").strip()
        while e.startswith("(") and block(e, 0) == len(e):
            e = e[1:-1].strip()
        if re.fullmatch(r"[A-Za-z_]\w*", e):
            if e in self.fnames:
                return {(e, k)}
            return set() if e in ("NULL", "nullptr") else self.name_value(e, k, off, guard, depth)
        m = re.fullmatch(r"(.*?)(?:->|\.)\s*([A-Za-z_]\w*)", e, re.S)
        if m:
            c = re.fullmatch(r"\s*((?:\w+\s*(?:\[[^\]]*\])?\s*(?:->|\.)\s*)*\w+)\s*(?:\[[^\]]*\])?\s*", m.group(1))
            owner = self.chain_type([re.match(r"\w+", x).group(0) for x in re.split(r"->|\.", c.group(1)) if x.strip()],
                                    k, off) if c else None
            return self.member_value(m.group(2), owner, guard, depth)
        m = re.fullmatch(r"([A-Za-z_]\w*)\s*\[.*\]", e, re.S)
        return self.name_value(m.group(1), k, off, guard, depth) if m else set()

    def name_value(self, name, k, off, guard=None, depth=0):
        """A variable at a place: a parameter of the function there, one of its locals, or a variable at file scope."""
        guard = set() if guard is None else guard
        f, out = self.enclosing(k, off), set()
        if f is not None:
            if name in f.names:
                return self.param_value(f.name, f.names.index(name), guard, depth)
            start = f.start
            for m in re.finditer(r"(?<![\w.>])" + re.escape(name) + r"\s*=\s*([^;=][^;]*);", self.text[k][start:off]):
                if not re.search(r"(?<!\w)" + re.escape(name) + r"(?!\w)", m.group(1)):   # not p = p->next
                    out |= self.value(m.group(1), k, start + m.start(1), guard, depth + 1)
            if out:
                return out
        if name in self.globals:
            for v, k2, off2 in self.var_assign.get(name, ()):
                out |= self.value(v, k2, off2, guard, depth + 1)
        return out

    def param_value(self, fname, i, guard, depth):
        """What the callers of fname pass as its parameter i."""
        return self.memoized(("p", fname, i), guard, lambda: [
            self.value(args[i], k, off, guard, depth + 1) for k, off, args in self.calls_of(fname) if i < len(args)])

    def member_value(self, member, owner=None, guard=None, depth=0):
        """Everything stored in a member of that name: of that struct, where it is known on both sides."""
        guard = set() if guard is None else guard
        return self.memoized(("m", member, owner), guard, lambda: [
            self.value(e[0], e[1], e[2], guard, depth + 1) for e in self.assign.get(member, ())
            if owner is None or self.entry_owner(e) in (None, owner)])

    def memoized(self, k, guard, parts):
        if k in self.memo:
            return self.memo[k]
        if k in guard:
            return set()
        guard.add(k)
        out = set().union(*parts())
        guard.discard(k)
        self.memo[k] = out
        return out


def elf_read(path):
    """A 32-bit little-endian ELF: (its bytes, its section headers, its symbols as (name, value, size, info))."""
    data = pathlib.Path(path).read_bytes()
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        raise SystemExit(f"{path}: not a 32-bit little-endian ELF")
    shoff, = struct.unpack_from("<I", data, 0x20)
    shentsize, shnum = struct.unpack_from("<HH", data, 0x2E)
    secs = [struct.unpack_from("<10I", data, shoff + i * shentsize) for i in range(shnum)]
    syms = []
    for s in secs:
        if s[1] != 2:   # SHT_SYMTAB
            continue
        stroff = secs[s[6]][4]
        for off in range(s[4], s[4] + s[5], 16):
            st_name, st_value, st_size, st_info, _, _ = struct.unpack_from("<IIIBBH", data, off)
            end = data.index(b"\0", stroff + st_name)
            syms.append((data[stroff + st_name:end].decode(errors="replace"), st_value, st_size, st_info))
    return data, secs, syms


def elf_stacks(elf):
    """The cores' stacks in the image (elf_read), {core: bytes}, those it has: core 0's from __StackBottom to
    __StackTop, core 1's the array g_core1_stack (hal_rp2350.c)."""
    v = {name: (value, size) for name, value, size, _ in elf[2]}
    out = {}
    if "__StackTop" in v and "__StackBottom" in v:
        out["core 0"] = v["__StackTop"][0] - v["__StackBottom"][0]
    if "g_core1_stack" in v:
        out["core 1"] = v["g_core1_stack"][1]
    return out


def elf_taken(elf):
    """The names of the functions whose address a word of the image (elf_read) holds (a pointer to a Thumb
    function)."""
    data, secs, syms = elf
    at = defaultdict(set)
    for name, value, _, info in syms:
        if info & 0xF == 2 and value:   # STT_FUNC
            at[value & ~1].add(name)
    taken = set()
    for s in secs:
        if s[1] != 1 or not s[2] & 2:   # SHT_PROGBITS with SHF_ALLOC
            continue
        start = (4 - s[3] % 4) % 4
        body = data[s[4] + start:s[4] + s[5]]
        for (w,) in struct.iter_unpack("<I", body[:len(body) // 4 * 4]):
            if w & 1 and (w & ~1) in at:
                taken |= at[w & ~1]
    return taken


def obj_classes(src):
    """LVGL's object classes in the sources: {class: (base class, its callbacks)}, and {class: the functions that
    create one} (lv_obj_class_create_obj with it, also through a macro of the file: MY_CLASS)."""
    classes, makers = {}, defaultdict(set)
    for k, t in src.text.items():
        if "lv_obj_class" not in t:
            continue
        macros = dict(re.findall(r"#\s*define\s+(\w+)\s+\(?\s*&\s*(\w+_class)\b", t))
        for m in re.finditer(r"\blv_obj_class_t\s+(\w+)\s*=\s*\{", t):
            body = t[m.end():t.find("}", m.end())]
            base = re.search(r"\.base_class\s*=\s*&\s*(\w+)", body)
            cbs = set(re.findall(r"\.(?:event_cb|constructor_cb|destructor_cb)\s*=\s*(\w+)", body))
            classes[m.group(1)] = (base.group(1) if base else None, cbs)
        for m in re.finditer(r"\blv_obj_class_create_obj\s*\(\s*(?:\(?\s*&\s*(\w+)|(\w+))", t):
            cls = m.group(1) or macros.get(m.group(2))
            d = src.enclosing(k, m.start())
            if cls and d:
                makers[cls].add(d.name)
    return classes, makers


class Graph:
    HOW = ["stored", "stored, none in the image", "nothing stored found", "unplaced"]

    def __init__(self, funcs, src, taken, cut=(), live_from=None, skip_parts=(), nest=1):
        """taken: the functions whose address the image holds; live_from: the roots, to leave out the callbacks of
        LVGL's classes the code never makes (None: keep them); cut: what does not count (name: its calls; >name: every
        call to it; caller>callee: that call); skip_parts: parts whose functions do not count (area_of); nest: the
        levels of the screens' objects (WALKS)."""
        self.f, self.src, self.have_elf = dict(funcs), src, taken is not None   # its own: the copies for events
        self.cut = {c for c in cut if ">" not in c}
        self.cut_to = {c[1:] for c in cut if c.startswith(">")}
        self.cut_calls = {tuple(c.split(">", 1)) for c in cut if ">" in c[1:]}
        self.skip_parts = set(skip_parts)
        self.by_name = defaultdict(list)
        for t, fn in funcs.items():
            self.by_name[fn.name].append(t)
        called = set()
        for fn in funcs.values():
            called |= fn.calls
        if taken is None:   # no image: the functions nobody calls by name
            self.pool = {t for t, fn in funcs.items() if t not in called and fn.name != "main"}
        else:
            self.pool = {t for n in taken for t in self.by_name.get(n, [])}
        self.memo, self.on_path, self.cycles, self.unknown = {}, set(), set(), {}
        self.site_memo, self.sites = {}, {h: {} for h in self.HOW}
        self.walk, self.more = {}, {}   # a function's walk; what the levels below the first add to it, for the report
        self.walk_missing = [n for w in WALKS for n in w if not self.add_walk(w, nest)]
        self.event_of, self.takes, self.run_memo = {}, {}, {}   # event_of: a copy's (whose event it is, its name)
        self.given = {"object": self.given_to("object"), "display": self.given_to("display")}
        self.cb_classes, self.made = defaultdict(set), None
        if live_from is not None:
            self.made_classes(set(live_from) | set(taken or ()))

    def given_to(self, whose):
        """The callbacks given to the functions of ADD for events of objects or displays: {title: the events, "" for
        any}."""
        out = defaultdict(set)
        for k, off, args in (c for n, w in ADD.items() if w == whose for c in self.src.calls_of(n)):
            for name, kk in self.src.value(args[1], k, off, set(), 0) if len(args) > 2 else ():
                m = EVENT.fullmatch(args[2].replace("| LV_EVENT_PREPROCESS", ""))
                for t in self.titles(name, kk):
                    out[t] |= {"" if e == "LV_EVENT_ALL" else e for e in m.groups() if e} if m else {""}
        return out

    def takes_event(self, t):
        if t not in self.takes:
            self.takes[t] = self.base(t) in SEND or bool(
                re.search(r"\blv_event_t\s*\*", self.src.def_params(self.f[t]) or ""))
        return self.takes[t]

    def for_event(self, r, ev):
        """The copy of a function that gets an event for ev: (whose it is, its name or "" for any); None: itself."""
        if ev is None or not self.takes_event(r):
            return r
        t = f"{r} [{ev[0]}: {ev[1] or 'any event'}]"
        if t not in self.f:
            self.f[t], self.event_of[t] = self.f[r], ev
            if r in self.walk:
                self.walk[t] = self.walk[r]
        return t

    def runs(self, t, loc):
        """Whether the copy of a function for an event makes the call at a place (Sources.runs_for). One in a function
        that GCC built into it runs if the function calls that one where the event comes."""
        ev = self.event_of.get(t)
        if ev is None or not ev[1]:
            return True
        if (t, loc) not in self.run_memo:
            at, (k, b, end) = self.src.place(loc), self.src.body(self.f[t])
            offs = []
            if at and at[0] == k and b <= at[1] < end:
                offs = [at[1]]
            elif at:
                d = self.src.enclosing(*at)
                offs = [m.start() for m in re.compile(r"\b" + d.name + r"\s*\(").finditer(
                    self.src.text[k], b, end)] if d else []
            self.run_memo[(t, loc)] = not offs or any(self.src.runs_for(k, b, off, ev[1]) for off in offs)
        return self.run_memo[(t, loc)]

    def sent(self, t, loc):
        """The events that t sends with its call of a function of SEND at a place, "" for one the source does not name
        there. A place in another function of SEND is one that GCC built into t: then those of t's calls of it."""
        at, out = self.src.call_at(loc), set()
        if not at or not at[2] or at[2][-1] not in SEND:
            return {""}
        k, start, name = at[0], at[1], at[2][-1]
        end, d = start + len(name), self.src.enclosing(k, start)
        if d and d.name in SEND and d.name != self.base(t):
            (k, start, end), name = self.src.body(self.f[t]), d.name
        text = self.src.text[k]
        for m in re.compile(r"\b" + name + r"\b").finditer(text, start, end):
            i = text.index("(", m.end())
            args = split_top(text[i + 1:block(text, i) - 1])
            e = EVENT.fullmatch(args[1]) if len(args) > 1 else None
            out |= {x for x in e.groups() if x} if e else {""}
        return out or {""}

    def made_classes(self, start):
        """The LVGL classes the code makes: a function that creates one is reached by direct calls from start (the
        roots and the functions whose address the image holds, without the classes' callbacks), or from the
        callbacks of a class made, or a class built on it is made."""
        classes, makers = obj_classes(self.src)
        children = defaultdict(set)
        for c, (base, cbs) in classes.items():
            children[base].add(c)
            for cb in cbs:
                self.cb_classes[cb].add(c)
        start = start - set(self.cb_classes)
        made = set()
        while True:
            live = self.reach(start | {cb for c in made for cb in classes[c][1]})
            memo = {}

            def is_made(c):
                if c not in memo:
                    memo[c] = False   # a class built on itself (LVGL's template, lv_templ.c) ends here
                    memo[c] = bool(makers[c] & live) or any(is_made(x) for x in children[c])
                return memo[c]
            new = {c for c in classes if is_made(c)}
            if new == made:
                break
            made = new
        self.made = made

    def reach(self, names):
        """The names of the functions that the given ones reach by direct calls, themselves included."""
        todo, seen = [t for n in names for t in self.by_name.get(n, [])], set()
        while todo:
            t = todo.pop()
            if t in seen:
                continue
            seen.add(t)
            for c in self.f[t].calls:
                r = self.resolve(c)
                if r is not None and r not in seen:
                    todo.append(r)
        return {self.f[t].name for t in seen}

    def resolve(self, name):
        if name in self.f:
            return name
        if "__wrap_" + name in self.f:   # the pico-sdk's printf and friends
            return "__wrap_" + name
        return None

    def titles(self, name, k):
        """The functions a name in a file means: the static one of that file, else the global one."""
        ts = self.by_name.get(name) or self.by_name.get("__wrap_" + name) or []
        if len(ts) <= 1:
            return set(ts)
        here = {t for t in ts if key(self.f[t].file) == k}
        return here or ({name} & set(ts)) or set(ts)

    def arity_ok(self, t, n):
        p = self.src.params_of(self.f[t])
        if p is None or n is None:
            return True
        return len(p) - 1 <= n if "..." in p else len(p) == n

    def site_targets(self, t, loc):
        """The functions a call through a pointer can reach: what the sources store in it, of its parameters and
        with as many as the call passes (where nothing is stored, nothing: listed, to be checked by hand)."""
        if (t, loc) in self.site_memo:
            return self.site_memo[(t, loc)]
        src = self.src
        at = src.call_at(loc)
        ts, how, line = set(), "unplaced", at[3] if at else loc
        if at and at[2]:
            k, off, chain, line, nargs = at
            sigs, typed = src.sigs_at(at)
            sigs = {src.canon_sig(s) for s in sigs}
            if len(chain) > 1:
                owner = src.chain_type(chain[:-1], k, off)
                known, cands = src.has_entries(chain[-1], owner), src.member_value(chain[-1], owner)
            else:
                known, cands = src.name_known(chain[0], k, off), src.name_value(chain[0], k, off)
            if known:
                for name, kk in cands:
                    ts |= self.titles(name, kk)
                if self.have_elf:
                    ts &= self.pool
                ts = {x for x in ts if self.arity_ok(x, nargs)}
                if typed:
                    ts = {x for x in ts if src.canon_sig(src.params_of(self.f[x])) in sigs} or ts
                how = "stored" if ts else "stored, none in the image"
            else:
                how = "nothing stored found"
        self.sites[how][loc] = (self.f[t].name, line, len(ts))
        self.site_memo[(t, loc)] = sorted(ts)
        return self.site_memo[(t, loc)]

    def base(self, t):
        """A function's name in the source, without GCC's endings (lv_obj_refr.part.0)."""
        return self.f[t].name.split(".")[0]

    def add_walk(self, w, nest):
        """The functions of a walk that come back to themselves: not GCC's shell around lv_obj_refr.part.0, say, which
        only starts it. False when this build has none."""
        ts = {t for t in self.f if self.base(t) in w}
        while True:
            to = {t: {self.resolve(c) for c in self.f[t].calls} & ts for t in ts}
            loop = {t for t in ts if to[t] and any(t in x for x in to.values())}
            if loop == ts:
                break
            ts = loop
        self.walk.update((t, w) for t in ts)
        if ts and nest > 1:
            self.more[w] = (f"{nest - 1} more levels of objects: " + ", ".join(w),
                            (nest - 1) * sum(self.f[t].frame for t in ts), False)
        return bool(ts)

    def entered(self, t, r):
        """What a call from t (None: a root) to r adds when it starts a walk down the tree of objects, or None."""
        w = self.walk.get(r)
        return self.more.get(w) if w and self.walk.get(t) != w else None

    def callees(self, t):
        fn, ev, out = self.f[t], self.event_of.get(t), []
        for c in sorted(fn.calls):
            r, at = self.resolve(c), [loc for loc in fn.at[c] if self.runs(t, loc)]
            if fn.at[c] and not at:
                continue   # only for other events
            whose = SEND.get(self.base(r)) if r else None
            if whose and not (ev and self.base(t) in SEND):   # it sends events, or else it passes on the one it got
                out += [(self.for_event(r, (whose, e)), c, False)
                        for e in sorted(set().union(*(self.sent(t, loc) for loc in at)) or {""})]
            else:
                out.append((self.for_event(r, ev) if r else r, c, False))
        for loc in fn.sites:
            if self.runs(t, loc):
                out += [(self.for_event(x, ev), self.f[x].name, True) for x in self.site_targets(t, loc)
                        if self.class_made(x) and self.wants(t, loc, x)]
        keep = []
        for r, n, ptr in out:
            n = self.f[r].name if r else n
            if n in self.cut_to or (fn.name, n) in self.cut_calls:
                continue
            if r and self.skip_parts and area_of(self.f[r].file) in self.skip_parts:
                continue
            keep.append((r, n, ptr))
        return keep

    def wants(self, t, loc, x):
        """Whether x can be a callback for the event of t's copy, where t calls those given to ADD: dsc->cb(e)."""
        ev = self.event_of.get(t)
        if ev is None or (self.src.call_at(loc) or [0, 0, [""]])[2][-1:] != ["cb"]:
            return True
        own = self.given[ev[0]].get(x)
        if own is None:
            return x not in self.given["object" if ev[0] == "display" else "display"]
        return not ev[1] or bool(own & {ev[1], ""})

    def class_made(self, t):
        """Whether t can run as a callback of an LVGL class: always, unless it is one only of classes that the image
        never makes."""
        cls = self.cb_classes.get(self.f[t].name)
        return self.made is None or not cls or bool(cls & self.made)

    def depth(self, t):
        """The deepest chain from t: (bytes, [(title or name, frame, through a pointer)])."""
        if t in self.memo:
            return self.memo[t]
        fn = self.f[t]
        self.on_path.add(t)
        best, chain = 0, []
        for r, name, ptr in ([] if fn.name in self.cut else self.callees(t)):
            if r is None:
                b = LIB.get(name, UNKNOWN)
                self.unknown[name] = b
                if b > best:
                    best, chain = b, [(name + " (no data, guessed)", b, ptr)]
                continue
            if r in self.on_path:
                self.cycles.add((t, r))
                continue
            b, c = self.depth(r)
            more = self.entered(t, r)
            if more:
                b, c = b + more[1], [c[0], more] + c[1:]
            if b > best:
                best, chain = b, [(c[0][0], c[0][1], ptr)] + c[1:]
        self.on_path.discard(t)
        self.memo[t] = (fn.frame + best, [(t, fn.frame, False)] + chain)
        return self.memo[t]

    def show(self, title):
        f = self.f.get(title)
        return f"{f.name} ({pathlib.Path(f.file).name})" if f else title


def roots_of(funcs, firmware):
    roots = {str(firmware)}
    for f in funcs.values():
        p = f.file.replace("\\", "/")
        i = p.find("/pico-sdk/")
        if i >= 0:
            roots.add(p[:i + len("/pico-sdk")])
    return sorted(roots)


def nesting(firmware):
    """GUI_NEST of src/gui/gui.h: the deepest nesting of objects on any screen."""
    m = NEST.search((firmware / "src/gui/gui.h").read_text(encoding="utf-8"))
    if not m:
        raise SystemExit("no GUI_NEST in src/gui/gui.h")
    return int(m.group(1))


def estimate(g, cores, chain):
    """Print each core's levels with their deepest chains; [(core, stack, [(level, bytes)], total)]."""
    out = []
    for core, stack, levels in cores:
        total, rows = 0, []
        for what, names, extra in levels:
            best = None
            for n in names:
                for t in g.by_name.get(n, []):
                    d, more = g.depth(t), g.entered(None, t)
                    if more:
                        d = (d[0] + more[1], [d[1][0], more] + d[1][1:])
                    if best is None or d[0] > best[0]:
                        best = d
            label = f"{core}, {what}" if core else what
            if best is None:
                print(f"\n{label}: {', '.join(names)} not found")
                continue
            total += best[0] + extra
            rows.append((what, best[0] + extra))
            print(f"\n{label}: {best[0]} bytes" + (f" + {extra} for the interrupt's entry" if extra else ""))
            for title, b, ptr in best[1][:chain]:
                print(f"  {b:5d}  {'-> ' if ptr else ''}{g.show(title)}")
            if len(best[1]) > chain:
                print(f"  ... {len(best[1]) - chain} more")
        if stack:
            print(f"\n{core} at worst: {total} of {stack} bytes, {stack - total} left")
        out.append((core, stack, rows, total))
    return out


def main():
    ap = argparse.ArgumentParser(description="the cores' stacks, estimated from GCC's .su and .ci files")
    ap.add_argument("build", help="the build folder with GCC's .ci files")
    ap.add_argument("--elf", help="the image, for the targets of function pointers (default: BUILD/osw.elf)")
    ap.add_argument("--roots", help="comma-separated functions instead of the cores' levels")
    ap.add_argument("--summary", help="also append the result to this file (GitHub's step summary)")
    ap.add_argument("--chain", type=int, default=40, help="print at most this many links of each chain")
    ap.add_argument("--cut", default="", help="comma-separated: a function whose calls do not count, >function: "
                    "every call to it, caller>callee: that call")
    ap.add_argument("--skip-part", default="", help="comma-separated parts whose functions do not count (lvgl, "
                    "gui, tinyusb, ft8_lib, pico-sdk, osw): lvgl,gui for a build that never starts the display")
    a = ap.parse_args()
    sys.setrecursionlimit(1_000_000)
    funcs, nfiles = read_ci(a.build)
    if not funcs:
        raise SystemExit(f"no .ci files with frames in {a.build}: build with -fstack-usage -fcallgraph-info=su")
    firmware = pathlib.Path(__file__).resolve().parents[1]
    nest = nesting(firmware)
    src = Sources(roots_of(funcs, firmware), funcs)
    elf = a.elf or (str(pathlib.Path(a.build) / "osw.elf") if (pathlib.Path(a.build) / "osw.elf").exists() else None)
    image = elf_read(elf) if elf else None
    taken = elf_taken(image) if image else None
    cut, skip = [c for c in a.cut.split(",") if c], [s for s in a.skip_part.split(",") if s]
    g = Graph(funcs, src, taken, cut, skip_parts=skip, nest=nest)
    print(f"{len(funcs)} functions from {nfiles} objects, {src.nfiles} sources read; {len(g.pool)} functions as "
          f"targets of pointers ({'taken in ' + elf if elf else 'no image: those nobody calls by name'})")
    cores = [("", 0, [(r, [r], 0) for r in a.roots.split(",")])] if a.roots else CORES
    if image and not a.roots:
        sizes = elf_stacks(image)
        cores = [(c, sizes.get(c, b), levels) for c, b, levels in CORES]
        print("the stacks: " + ", ".join(f"{c} {b} bytes" + ("" if c in sizes else " (not in the image: the default)")
                                         for c, b, _ in cores))
    print(f"the screens' objects: {nest} levels at the deepest (GUI_NEST), counted in LVGL's walks down their tree"
          + (f"; NOT FOUND in this build, see WALKS: {', '.join(g.walk_missing)}" if g.walk_missing else ""))
    print("\n=== every chain the code allows")
    full = estimate(g, cores, a.chain)
    if not a.roots:
        print("\nparts of core 0's main loop, each with what it calls:")
        for n in PARTS_OF_MAIN:
            ts = g.by_name.get(n)
            if ts:
                print(f"  {max(g.depth(t)[0] for t in ts):5d}  {n}")
    used = None
    if taken is not None:
        print("\n=== without what the screens never use: " + "; ".join(what for _, what in UNUSED) +
              "; the callbacks of LVGL's classes that the code never makes")
        roots = ["main"] + [n for _, _, levels in cores for _, names, _ in levels for n in names]
        gu = Graph(funcs, src, taken, cut + [c for cuts, _ in UNUSED for c in cuts], roots, skip, nest)
        print("LVGL's classes the code makes: " + ", ".join(sorted(gu.made)))
        used = estimate(gu, cores, a.chain)
        if not a.roots:
            print("\nparts of core 0's main loop, each with what it calls:")
            for n in PARTS_OF_MAIN:
                ts = gu.by_name.get(n)
                if ts:
                    print(f"  {max(gu.depth(t)[0] for t in ts):5d}  {n}")
        for core, stack, _, total in used:
            if stack and total > stack:   # shown by GitHub on the run's page
                print(("::warning::" if os.environ.get("GITHUB_ACTIONS") else "") + f"{core}'s stack may run over: "
                      f"{total} of {stack} bytes estimated, the screens' objects {nest} levels deep")
    print(f"\n(-> a call through a pointer) recursion, followed once: {len(g.cycles)} calls back into a chain, e.g.")
    for x, y in sorted(g.cycles, key=lambda c: g.show(c[0]))[:8]:
        print(f"  {g.show(x)} -> {g.show(y)}")
    print("calls through a pointer, " + ", ".join(f"{h}: {len(g.sites[h])}" for h in g.HOW))
    for h in g.HOW[1:]:
        if g.sites[h]:
            print(f"  {h}, e.g.")
            for _, (caller, line, n) in sorted(g.sites[h].items(), key=lambda x: (-x[1][2], x[1][0]))[:6]:
                print(f"    {caller}: {line[:84]}" + (f"  ({n} targets)" if n else ""))
    unk = sorted(g.unknown.items(), key=lambda x: -x[1])
    print(f"without GCC's data, guessed: {len(unk)} functions, e.g. " + ", ".join(f"{n} {b}" for n, b in unk[:10]))
    if a.summary and not a.roots:
        with open(a.summary, "a", encoding="utf-8") as s:
            s.write("### The cores' stacks (an estimate: firmware/osw/tools/stack_usage.py)\n\n"
                    "| | every chain | without what the screens never use |\n|---|---:|---:|\n")
            for i, (core, stack, rows, total) in enumerate(full):
                urows, utotal = (used[i][2], used[i][3]) if used else (rows, None)
                for (what, b), (_, ub) in zip(rows, urows):
                    s.write(f"| {core}: {what} | {b} | {ub if used else ''} |\n")
                s.write(f"| **{core} at worst, of {stack}** | **{total}** | **{utotal if used else ''}** |\n")
            s.write("\n")


if __name__ == "__main__":
    main()
