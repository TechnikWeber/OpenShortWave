#!/usr/bin/env python3
# Core 0's stack on the RP2350, estimated from what GCC writes beside each object with -fstack-usage and
# -fcallgraph-info=su (CMakeLists.txt sets both for the firmware): every function's frame and its calls. The report
# gives the deepest chain from core 0's main loop and from each interrupt that can stop it (the USB worker, then
# TinyUSB's USBCTRL handler), each interrupt with the frame the core pushes for it, against the 4 kB of core 0.
#
# A call through a function pointer: GCC gives its place in the source, and what is called there (cmd->fn: the
# member fn of the struct cmd points to) has a type with parameters (cons_fn: out_t *, int, char **), found in the
# declarations of the sources; the call goes to every function with those parameters whose address the image takes
# (a word of the ELF that points at it). Where the type cannot be followed, every pointer of that name declared in the
# same part of the code (LVGL, TinyUSB, ft8_lib, the pico-sdk, the rest) counts. Recursion is followed once and
# listed, a call this cannot place is listed, and a function GCC wrote nothing for (newlib, assembly) counts with a
# guess: an estimate, not a bound. What the radio really used: `info`, stack_free.
#
#   python3 tools/stack_usage.py BUILD [--elf BUILD/osw.elf] [--summary FILE]
#   python3 tools/stack_usage.py BUILD --roots app_poll,lv_timer_handler   (any functions, e.g. of the PC build)
# SPDX-License-Identifier: MIT
import argparse
import os
import pathlib
import re
import struct
import sys
from collections import defaultdict

STACK = 4096       # core 0: PICO_STACK_SIZE, the whole of SCRATCH_Y
EXC_FRAME = 104    # what the core pushes for an interrupt with the FPU's registers (26 words; 32 bytes without)
CHAIN = 16         # the pico-sdk's dispatcher of a shared interrupt (irq_handler_chain, assembly), a guess
# Core 0's levels: the main loop, then what can stop it, lowest priority first; one handler of a level at a time
LEVELS = [
    ("the main loop", ["main"], 0),
    ("the USB worker (a user interrupt of the lowest priority, hal_rp2350.c)", ["usb_worker"], EXC_FRAME),
    ("USBCTRL (TinyUSB's handler, then usb_kick)", ["dcd_rp2040_irq", "usb_kick"], EXC_FRAME + CHAIN),
]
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
TYPED_DECL = re.compile(r"\b(\w+)\s*\**\s*(?:const\s+)?\b(\w+)\s*(?:\[[^\]]*\])?\s*[;,)=]")
QUALIFIERS = re.compile(r"\b(const|volatile|restrict|__restrict|__restrict__|struct|enum|union|register|"
                        r"LV_ATTRIBUTE_FAST_MEM|__not_in_flash_func)\b")
TYPE_WORDS = {"int", "char", "short", "long", "unsigned", "signed", "float", "double", "void", "bool", "_Bool"}
KEYWORDS = {"return", "sizeof", "case", "goto", "else", "if", "while", "for", "do", "switch", "break", "continue",
            "typedef", "static", "extern", "inline", "default"}
STRUCT_OPEN = re.compile(r"\b(typedef\s+)?(?:struct|union)\s+(\w+)?\s*\{")


def norm_params(text):
    """A parameter list without names and qualifiers: '(lv_obj_t * obj, const char *s)' -> ('lv_obj_t*', 'char*')."""
    text = re.sub(r"/\*.*?\*/", " ", text, flags=re.S)
    text = re.sub(r"//[^\n]*", " ", text)
    parts, depth, cur = [], 0, ""
    for ch in text:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        if ch == "," and depth == 0:
            parts.append(cur)
            cur = ""
        else:
            cur += ch
    parts.append(cur)
    out = []
    for p in parts:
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


class Func:
    __slots__ = ("title", "name", "file", "line", "col", "frame", "calls", "sites", "part")

    def __init__(self, title, name, loc, frame):
        self.title, self.name, self.frame = title, name, frame
        m = re.match(r"(.*):(\d+):(\d+)$", loc)
        self.file, self.line, self.col = (m.group(1), int(m.group(2)), int(m.group(3))) if m else (loc, 0, 0)
        self.calls, self.sites, self.part = set(), [], part_of(self.file)


def part_of(path):
    p = path.replace("\\", "/")
    for key, part in (("/lib/lvgl/", "lvgl"), ("/tinyusb/", "tinyusb"), ("/ft8_lib/", "ft8_lib"),
                      ("/pico-sdk/", "pico-sdk")):
        if key in p:
            return part
    return "osw"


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
    return funcs, len(files)


def strip_comments(t):
    t = re.sub(r"/\*.*?\*/", lambda m: re.sub(r"[^\n]", " ", m.group(0)), t, flags=re.S)
    return re.sub(r"//[^\n]*", "", t)


def flat_body(body):
    """A struct's body with the braces of nested structs and unions taken out (their members count as its own)."""
    body = re.sub(r"\b(?:struct|union)\s*\w*\s*\{", " ", body)
    return re.sub(r"\}\s*\w*\s*(?=;)", " ", body)


def parse_members(body):
    """name -> ("fn", parameters) or ("type", type name) for the members of a struct's body."""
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


class Sources:
    """The C sources: the types of function pointers, struct members and definitions, and the text at a call."""

    def __init__(self, roots):
        self.text = {}
        self.typedefs, self.alias, self.structs = {}, {}, defaultdict(dict)
        self.ptr = defaultdict(lambda: defaultdict(set))   # part -> name -> parameter lists
        self.globals = defaultdict(set)                     # a variable at file scope -> its type names
        self.var_struct = {}                                # a variable declared with a struct's body -> its key
        files = []
        for r in roots:
            for dirpath, dirnames, filenames in os.walk(r):
                dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS]
                files += [os.path.join(dirpath, f) for f in filenames if f.endswith((".c", ".h"))]
        texts = [(f, strip_comments(self.read(f))) for f in files]
        for f, t in texts:
            for m in TYPEDEF_FN.finditer(t):
                self.typedefs[m.group(1)] = norm_params(m.group(2))
            for m in re.finditer(r"typedef\s+(?:struct|union)\s+(\w+)\s+(\w+)\s*;", t):
                self.alias[m.group(2)] = m.group(1)
            for m in re.finditer(r"typedef\s+(?:const\s+)?(\w+)\s+(\w+)\s*;", t):
                if m.group(1) not in ("struct", "union", "enum"):
                    self.alias.setdefault(m.group(2), m.group(1))
            for m in STRUCT_OPEN.finditer(t):
                i, depth = m.end(), 1
                while i < len(t) and depth:
                    depth += {"{": 1, "}": -1}.get(t[i], 0)
                    i += 1
                keys = [m.group(2)] if m.group(2) else []
                after = re.findall(r"\w+", t[i:t.find(";", i)]) if t.find(";", i) - i < 200 else []
                if m.group(1):
                    keys += after
                elif after:   # static struct { ... } SH;
                    key = keys[0] if keys else f"struct@{f}:{m.start()}"
                    keys = [key]
                    for v in after:
                        if v not in KEYWORDS and v != "const":
                            self.var_struct[v] = key
                if keys:
                    members = parse_members(t[m.end():i - 1])
                    for k in keys:
                        self.structs[k].update(members)
        for f, t in texts:
            part = part_of(f)
            for m in PTR_DECL.finditer(t):
                self.ptr[part][m.group(1)].add(norm_params(m.group(2)))
            for m in TYPED_DECL.finditer(t):
                if m.group(1) in self.typedefs:
                    self.ptr[part][m.group(2)].add(self.typedefs[m.group(1)])
            for m in re.finditer(r"^(?:extern\s+|static\s+)?(?:const\s+)?(\w+)\s*(?:\*\s*(?:const\s+)?)*(\w+)\s*"
                                 r"(?:\[[^\]]*\])?\s*[;=]", t, flags=re.M):
                if m.group(1) not in KEYWORDS:
                    self.globals[m.group(2)].add(m.group(1))
        self.nfiles = len(files)

    def struct_of(self, typ):
        seen = set()
        while typ not in self.structs and typ in self.alias and typ not in seen:
            seen.add(typ)
            typ = self.alias[typ]
        return self.structs.get(typ)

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

    def var_types(self, var, text):
        """The type names var is declared with in text (the last first), else at file scope anywhere."""
        pat = re.compile(r"\b(?:(?:const|struct|union|enum|volatile|static|register)\s+)*([A-Za-z_]\w*)\s*"
                         r"(?:\*\s*(?:const\s*)?)*\b" + re.escape(var) + r"\b\s*(?:\[[^\]]*\])*\s*[=;,)]")
        found = [m.group(1) for m in pat.finditer(text) if m.group(1) not in KEYWORDS]
        if var in self.var_struct:
            found.append(self.var_struct[var])
        return found[::-1] + sorted(self.globals.get(var, ()))

    def read(self, path):
        p = os.path.normpath(path)
        if p not in self.text:
            try:
                self.text[p] = pathlib.Path(p).read_text(encoding="utf-8", errors="replace")
            except OSError:
                self.text[p] = ""
        return self.text[p]

    def lines(self, path):
        return self.read(path).split("\n")

    def params_of(self, f):
        """The parameters of a function's definition, from its place in the source."""
        lines = self.lines(f.file)
        if not 0 < f.line <= len(lines):
            return None
        rest = "\n".join(lines[f.line - 1:f.line + 15])[max(f.col - 1, 0):]
        m = re.match(r"\s*(\w+)\s*\(", rest)
        if not m:
            return None
        i, depth = m.end(), 1
        while i < len(rest) and depth:
            depth += {"(": 1, ")": -1}.get(rest[i], 0)
            i += 1
        return norm_params(rest[m.end():i - 1]) if depth == 0 else None

    def call_at(self, loc):
        """What a call through a pointer calls at file:line:col: (file, line number, [base, members...], line)."""
        m = re.match(r"(.*):(\d+):(\d+)$", loc)
        if not m:
            return None
        lines = self.lines(m.group(1))
        n, col = int(m.group(2)), int(m.group(3))
        if not 0 < n <= len(lines):
            return None
        line = lines[n - 1]
        i = min(max(col - 1, 0), len(line))
        while i > 0 and (line[i - 1].isalnum() or line[i - 1] == "_"):
            i -= 1
        while True:   # back over the members before it: obj->class_p->event_cb
            k = re.search(r"(\w+\s*(?:\[[^\]]*\])?\s*(?:->|\.)\s*)$", line[:i])
            if not k:
                break
            i = k.start()
        rest = line[i:] + " " + (lines[n] if n < len(lines) else "")
        c = re.match(r"\s*\(?\s*\*?\s*((?:\w+\s*(?:\[[^\]]*\])?\s*(?:->|\.)\s*)*)(\w+)\s*\)?\s*(?:\[[^\]]*\])?\s*\(",
                     rest)
        if not c:
            return m.group(1), n, [], line.strip()
        chain = [re.match(r"\w+", x).group(0) for x in re.split(r"->|\.", c.group(1)) if x.strip()] + [c.group(2)]
        return m.group(1), n, chain, line.strip()

    def sigs_at(self, f, loc):
        """The parameter lists of what the call at loc in function f calls, and whether its type was followed."""
        at = self.call_at(loc)
        if not at or not at[2]:
            return set(), False, at[3] if at else ""
        file, n, chain, line = at
        body = strip_comments("\n".join(self.lines(file)[:n]))
        base, members = chain[0], chain[1:]
        for typ in self.var_types(base, body):
            if not members:
                if typ in self.typedefs:
                    return {self.typedefs[typ]}, True, line
                continue
            s = self.member_sigs(typ, members)
            if s:
                return s, True, line
        if not members:   # a pointer declared in the function: void (*out)(char, void *, size_t, size_t)
            d = [norm_params(m.group(2)) for m in PTR_DECL.finditer(body) if m.group(1) == base]
            if d:
                return {d[-1]}, True, line
        return set(self.ptr[part_of(file)].get(chain[-1], set())), False, line


def elf_taken(path):
    """The names of the functions whose address a word of the image holds (a pointer to a Thumb function)."""
    data = pathlib.Path(path).read_bytes()
    if data[:4] != b"\x7fELF" or data[4] != 1 or data[5] != 1:
        raise SystemExit(f"{path}: not a 32-bit little-endian ELF")
    shoff, = struct.unpack_from("<I", data, 0x20)
    shentsize, shnum = struct.unpack_from("<HH", data, 0x2E)
    secs = [struct.unpack_from("<10I", data, shoff + i * shentsize) for i in range(shnum)]
    at = defaultdict(set)
    for s in secs:
        if s[1] != 2:   # SHT_SYMTAB
            continue
        stroff = secs[s[6]][4]
        for off in range(s[4], s[4] + s[5], 16):
            st_name, st_value, _, st_info, _, _ = struct.unpack_from("<IIIBBH", data, off)
            if st_info & 0xF == 2 and st_value:   # STT_FUNC
                end = data.index(b"\0", stroff + st_name)
                at[st_value & ~1].add(data[stroff + st_name:end].decode(errors="replace"))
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


class Graph:
    def __init__(self, funcs, src, taken):
        self.f, self.src = funcs, src
        self.by_name = defaultdict(list)
        for t, fn in funcs.items():
            self.by_name[fn.name].append(t)
        called = set()
        for fn in funcs.values():
            called |= fn.calls
        if taken is None:   # no image: the functions nobody calls by name
            pool = [t for t, fn in funcs.items() if t not in called and fn.name != "main"]
        else:
            pool = [t for n in taken for t in self.by_name.get(n, [])]
        self.by_sig = defaultdict(list)
        for t in pool:
            p = src.params_of(funcs[t])
            if p is not None:
                self.by_sig[p].append(t)
        self.npool = len(pool)
        self.memo, self.on_path, self.cycles, self.unknown, self.unplaced = {}, set(), set(), {}, {}
        self.site_memo, self.by_name_only = {}, {}

    def resolve(self, name):
        if name in self.f:
            return name
        if "__wrap_" + name in self.f:   # the pico-sdk's printf and friends
            return "__wrap_" + name
        return None

    def site_targets(self, t, loc):
        key = (t, loc)
        if key not in self.site_memo:
            sigs, typed, line = self.src.sigs_at(self.f[t], loc)
            targets = sorted({x for s in sigs for x in self.by_sig.get(s, [])})
            if not targets:
                self.unplaced[loc] = (self.f[t].name, line)
            elif not typed:
                self.by_name_only[loc] = (self.f[t].name, line, len(targets))
            self.site_memo[key] = targets
        return self.site_memo[key]

    def callees(self, t):
        fn = self.f[t]
        out = [(self.resolve(c), c, False) for c in sorted(fn.calls)]
        for loc in fn.sites:
            out += [(x, self.f[x].name, True) for x in self.site_targets(t, loc)]
        return out

    def depth(self, t):
        """The deepest chain from t: (bytes, [(title or name, frame, through a pointer)])."""
        if t in self.memo:
            return self.memo[t]
        fn = self.f[t]
        self.on_path.add(t)
        best, chain = 0, []
        for r, name, ptr in self.callees(t):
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


def main():
    ap = argparse.ArgumentParser(description="core 0's stack, estimated from GCC's .su and .ci files")
    ap.add_argument("build", help="the build folder with GCC's .ci files")
    ap.add_argument("--elf", help="the image, for the targets of function pointers (default: BUILD/osw.elf)")
    ap.add_argument("--roots", help="comma-separated functions instead of core 0's levels")
    ap.add_argument("--summary", help="also append the result to this file (GitHub's step summary)")
    ap.add_argument("--chain", type=int, default=40, help="print at most this many links of each chain")
    a = ap.parse_args()
    sys.setrecursionlimit(1_000_000)
    funcs, nfiles = read_ci(a.build)
    if not funcs:
        raise SystemExit(f"no .ci files with frames in {a.build}: build with -fstack-usage -fcallgraph-info=su")
    firmware = pathlib.Path(__file__).resolve().parents[1]
    src = Sources(roots_of(funcs, firmware))
    elf = a.elf or (str(pathlib.Path(a.build) / "osw.elf") if (pathlib.Path(a.build) / "osw.elf").exists() else None)
    g = Graph(funcs, src, elf_taken(elf) if elf else None)
    print(f"{len(funcs)} functions from {nfiles} objects, {src.nfiles} sources read; {g.npool} functions as targets "
          f"of pointers ({'taken in ' + elf if elf else 'no image: those nobody calls by name'})")
    levels = [(r, [r], 0) for r in a.roots.split(",")] if a.roots else LEVELS
    total, rows = 0, []
    for what, names, extra in levels:
        best = None
        for n in names:
            for t in g.by_name.get(n, []):
                d = g.depth(t)
                if best is None or d[0] > best[0]:
                    best = d
        if best is None:
            print(f"\n{what}: {', '.join(names)} not found")
            continue
        total += best[0] + extra
        rows.append((what, best[0] + extra))
        print(f"\n{what}: {best[0]} bytes" + (f" + {extra} for the interrupt's entry" if extra else ""))
        for title, b, ptr in best[1][:a.chain]:
            print(f"  {b:5d}  {'-> ' if ptr else ''}{g.show(title)}")
        if len(best[1]) > a.chain:
            print(f"  ... {len(best[1]) - a.chain} more")
    if not a.roots:
        print(f"\ncore 0 at worst: {total} of {STACK} bytes, {STACK - total} left")
        print("\nparts of the main loop, each with what it calls:")
        for n in PARTS_OF_MAIN:
            ts = g.by_name.get(n)
            if ts:
                print(f"  {max(g.depth(t)[0] for t in ts):5d}  {n}")
    print(f"\n(-> a call through a pointer) recursion, followed once: {len(g.cycles)} calls back into a chain, e.g.")
    for x, y in sorted(g.cycles, key=lambda c: g.show(c[0]))[:10]:
        print(f"  {g.show(x)} -> {g.show(y)}")
    print(f"calls through a pointer placed by the name alone: {len(g.by_name_only)}, e.g.")
    for loc, (caller, line, n) in sorted(g.by_name_only.items(), key=lambda x: -x[1][2])[:10]:
        print(f"  {caller}: {line[:80]}  ({n} targets)")
    print(f"calls through a pointer this could not place: {len(g.unplaced)}, e.g.")
    for loc, (caller, line) in sorted(g.unplaced.items(), key=lambda x: x[1][0])[:10]:
        print(f"  {caller}: {line[:90]}")
    unk = sorted(g.unknown.items(), key=lambda x: -x[1])
    print(f"without GCC's data, guessed: {len(unk)} functions, e.g. " + ", ".join(f"{n} {b}" for n, b in unk[:10]))
    if a.summary and not a.roots:
        with open(a.summary, "a", encoding="utf-8") as s:
            s.write("### Core 0's stack (an estimate: firmware/osw/tools/stack_usage.py)\n\n| | bytes |\n|---|---|\n")
            for what, b in rows:
                s.write(f"| {what} | {b} |\n")
            s.write(f"| **at worst** | **{total} of {STACK}** |\n\n")


if __name__ == "__main__":
    main()
