#!/usr/bin/env python3
"""Test program for the OSW transceiver firmware (firmware/osw) over its USB console.

  osw.py cmd "si status"          one command, the answer as JSON
  osw.py shell                    type commands, answers as JSON
  osw.py check                    the bring-up checks of milestone M0, with a report in measurements/
  osw.py flash FILE.uf2           boot loader over USB (1200 baud), copy the firmware, wait for it to answer
  osw.py shot [FILE.png]          a screenshot of the display (gui shot); --wait: one at each press of the button
                                  with the action screenshot, FILE-001.png, FILE-002.png, ... until Ctrl+C
  osw.py sstv                     the SSTV pictures the radio keeps: 1 to 8, 9 the painting under way
  osw.py sstv get [N] [FILE.png]  one of them as a PNG file (osw-sstv-N.png), all without N; 0: the one on its screen
  osw.py sstv put FILE [MODE]     a picture file into the radio, below the 16 lines of the callsign: cut to 4 : 3 and
                                  made 320 x 240 (one of 320 x 256 is taken as it is); MODE: martin1, robot36, ...
                                  (Pillow)
  osw.py sstv --selftest          a made-up picture to the radio and back, then it is deleted
  osw.py audio [--minutes 1]      the USB sound card both ways at once, with the console busy: the radio's test tone
                                  recorded and searched for gaps, a tone played to the radio and counted there; a
                                  report in measurements/ (numpy; ffmpeg on Windows, arecord and aplay on Linux)
  osw.py audio --selftest         the gap search and the drift fit on made-up recordings (numpy only)
  osw.py ... --sim PATH           against the console simulator osw_sim instead of a radio (--board 5w: the 5 W
                                  board; --bench: the bench build)
  osw.py ... --port COM5          a given serial port (otherwise the console of the first OSW found)

The firmware answers every command with one line of JSON after "json on": {"cmd":..,"data":{..},"ok":true}.
Requires pyserial for a radio; the simulator needs nothing but Python.
SPDX-License-Identifier: MIT
"""
import argparse
import base64
import datetime
import glob
import json
import os
import pathlib
import shutil
import string
import struct
import re
import subprocess
import sys
import threading
import time
import zlib

ROOT = pathlib.Path(__file__).resolve().parents[1]


class DeviceError(Exception):
    pass


# --------------------------------------------------------------------------
# connections
# --------------------------------------------------------------------------

def find_port():
    from serial.tools import list_ports
    ports = [p for p in list_ports.comports() if p.vid == 0x2E8A and (p.serial_number or "").startswith("OSW-")]
    if not ports:
        raise SystemExit("No OSW found. Is it plugged in and does it run firmware/osw? (see firmware/osw/README.md)")
    serials = sorted({p.serial_number for p in ports})
    if len(serials) > 1:
        raise SystemExit("Several OSW found, choose one with --port: " + ", ".join(p.device for p in ports))
    for p in ports:   # Linux names the interface
        if (getattr(p, "interface", None) or "") == "OSW console":
            return p.device

    def itf(p):   # the console is interface 0, CAT interface 2 (location "...:x.0"); Windows often omits it for 0
        loc = p.location or ""
        try:
            return int(loc.rsplit(".", 1)[1])
        except (IndexError, ValueError):
            return None
    first = [p for p in ports if itf(p) == 0]
    if first:
        return first[0].device
    rest = [p for p in ports if itf(p) != 2]
    if len(rest) == 1:
        return rest[0].device
    for p in ports:   # ask: the console answers "json on" in JSON, CAT with "?;"
        try:
            import serial
            with serial.Serial(p.device, 115200, timeout=0.3) as s:
                s.dtr = True
                s.write(b"\r\njson on\r\n")
                if b'"cmd":"json"' in s.read(512):
                    return p.device
        except OSError:
            continue
    raise SystemExit("Found the OSW, but not its console; choose it with --port: " + ", ".join(p.device for p in ports))


class Lines:
    """Line reader on top of a byte source with a timeout."""

    def __init__(self):
        self.buf = bytearray()

    def _read(self, timeout):
        raise NotImplementedError

    def line(self, deadline):
        start = 0   # where the search for the end of the line goes on: a screenshot is one line of 400 kB
        while True:
            i = self.buf.find(b"\n", start)
            if i >= 0:
                ln = bytes(self.buf[:i]).decode(errors="replace").strip("\r")
                del self.buf[:i + 1]
                return ln
            start = len(self.buf)
            if time.monotonic() > deadline:
                raise DeviceError("no answer (timeout)")
            self.buf += self._read(min(0.05, max(0.0, deadline - time.monotonic())))


class SerialLink(Lines):
    def __init__(self, port):
        super().__init__()
        import serial
        self.ser = serial.Serial(port, 115200, timeout=0.05)
        self.ser.dtr = True
        time.sleep(0.2)
        self.ser.reset_input_buffer()
        self.name = port

    def _read(self, timeout):
        return self.ser.read(max(1, self.ser.in_waiting))

    def write(self, data):
        self.ser.write(data)

    def close(self):
        self.ser.close()


class SimLink(Lines):
    """osw_sim --quiet: one command per line on stdin, its answer on stdout."""

    def __init__(self, path, bench, gui=False, board=None):
        super().__init__()
        import queue
        import threading
        args = ([path, "--quiet"] + (["--bench"] if bench else []) + (["--gui"] if gui else [])
                + (["--board", board] if board else []))
        self.p = subprocess.Popen(args, stdin=subprocess.PIPE, stdout=subprocess.PIPE)
        self.q = queue.Queue()

        def pump():   # whatever the simulator writes, as soon as it writes it
            fd = self.p.stdout.fileno()
            while True:
                chunk = os.read(fd, 4096)
                if not chunk:
                    break
                self.q.put(chunk)
        threading.Thread(target=pump, daemon=True).start()
        self.name = f"simulator {path}"

    def _read(self, timeout):
        import queue
        try:
            return self.q.get(timeout=timeout)
        except queue.Empty:
            return b""

    def write(self, data):
        self.p.stdin.write(data)
        self.p.stdin.flush()

    def close(self):
        self.p.stdin.close()
        self.p.wait(timeout=5)


class Console:
    def __init__(self, link):
        self.link = link
        self.log = []   # every command and answer, for the report
        link.write(b"\r\n")
        time.sleep(0.05)
        self.cmd("json on")    # the answers in JSON from here on (before, they are text)
        self.cmd("echo off")   # in JSON the console echoes nothing anyway; this keeps a terminal quiet afterwards

    def cmd(self, line, timeout=10.0, check=True):
        self.link.write((line + "\n").encode())
        deadline = time.monotonic() + timeout
        words = line.replace(".", " ", 1).split() if "." in line.split(" ", 1)[0] else line.split()
        names = {words[0], ".".join(words[:2])} if words else {""}   # "freq", or "si.status" for a group
        while True:
            ln = self.link.line(deadline)
            if not ln.startswith("{"):
                continue   # prompt, echo or greeting before JSON was on
            try:
                rep = json.loads(ln)
            except json.JSONDecodeError:
                continue
            if "event" in rep:
                self.log.append({"event": rep})
                continue
            if rep.get("cmd") not in names:
                self.log.append({"stale": rep})   # the late answer to an earlier command
                continue
            self.log.append({"cmd": line, "reply": rep})
            if check and not rep.get("ok"):
                raise DeviceError(f"{line}: {rep.get('error', 'failed')}")
            return rep


def connect(args):
    if args.sim:
        return Console(SimLink(args.sim, args.bench, gui=args.action == "shot", board=args.board))
    return Console(SerialLink(args.port or find_port()))


# --------------------------------------------------------------------------
# the M0 checks
# --------------------------------------------------------------------------

def board_text(info):
    """Which board it is, by its ID, the settings and the limits in use (firmware/osw/src/core/boards.h)."""
    chip = info.get("board_id")
    if "board" not in info:   # firmware from before the board ID
        return f"board {chip}"
    agree = info["board"] == info["board_read"] == info["board_set"]
    return f"{info['board']} board {chip}" + ("" if agree else
                                              f" (its ID: {info['board_read']}, set board: {info['board_set']})")


BAND_FREQS = [3.6e6, 5.36e6, 7.1e6, 10.12e6, 14.2e6, 18.1e6, 21.2e6, 24.95e6, 27.185e6, 28.5e6, 29.6e6]


class Check:
    def __init__(self, con):
        self.con = con
        self.results = []   # (group, name, ok, detail)
        self.data = {}

    def item(self, group, name, ok, detail=""):
        self.results.append({"group": group, "check": name, "ok": bool(ok), "detail": detail})
        mark = "ok  " if ok else "FAIL"
        print(f"  {mark} {group}: {name}" + (f" ({detail})" if detail else ""))

    def run(self):
        c = self.con
        info = c.cmd("info")["data"]
        self.data["info"] = info
        bench = info.get("bench", False)
        print(f"OSW {info['firmware']} on {info['platform']}, {board_text(info)}")
        if not info.get("supply", True):   # firmware from before it knew this: no such field
            raise DeviceError("the radio runs on the PC's USB alone: connect its 13.8 V for the check")
        self.item("system", "firmware answers", True, info["firmware"] + " " + info.get("git", ""))
        self.item("system", "clock 150 MHz", info["sys_hz"] == 150_000_000, f"{info['sys_hz']} Hz")
        room = info.get("data_offset", info["store_offset"])   # below the pictures, the voice memories, the settings
        self.item("system", "program below what the radio keeps", info["flash_used"] <= room,
                  f"{info['flash_used'] // 1024} of {room // 1024} kB")

        post = c.cmd("post")["data"]
        self.data["post"] = post
        for chk in post["checks"]:
            if chk["result"] != "skip":
                self.item("self-test", chk["check"], chk["result"] == "pass", chk.get("detail", ""))

        scan = c.cmd("i2c scan bus=si")["data"]["found"]
        self.item("si5351", "answers on its bus at 0x60", 0x60 in scan, " ".join(f"0x{a:02X}" for a in scan))
        if not bench:
            main = c.cmd("i2c scan")["data"]["found"]
            self.data["i2c_main"] = main
            for addr, name in [(0x20, "TCA9555"), (0x28, "SC18IS606"), (0x46, "PCM3060"), (0x48, "ADS1115")]:
                self.item("main bus", f"{name} at 0x{addr:02X}", addr in main)

        # the synthesizer across the receive range: every band locks, and the plan keeps its rules
        tune = []
        for f in BAND_FREQS:
            r = c.cmd(f"freq {f:.0f}")["data"]
            t0 = time.monotonic()
            s = c.cmd("si status")["data"]
            while not s["locked"] and time.monotonic() - t0 < 0.1:   # PLL B relocks within ms of a band change
                time.sleep(0.005)
                s = c.cmd("si status")["data"]
            settle_ms = (time.monotonic() - t0) * 1e3 if s["locked"] else None
            clk = s["clk0"]
            lo = f + s["lo_offset_hz"]
            ok = (s["locked"] and clk["ms"] % 2 == 0 and 600 <= clk["vco_mhz"] <= 875
                  and abs(clk["f_hz"] - 4 * lo) <= clk["step_hz"])
            tune.append({"f": f, "bank": r["bank"], "band": r["band"], "ms": clk["ms"], "vco_mhz": clk["vco_mhz"],
                         "step_hz": clk["step_hz"], "locked": s["locked"], "status": s["status"],
                         "settle_ms": settle_ms})
            self.item("si5351", f"{f / 1e6:.3f} MHz locked, plan in range", ok,
                      f"MS {clk['ms']}, VCO {clk['vco_mhz']:.1f} MHz, step {clk['step_hz']:.2f} Hz, bank {r['bank']}")
        self.data["tuning"] = tune

        # tuning within a band keeps the divider (no PLL reset), and the sticky bits stay clear
        c.cmd("freq 14.0M")
        ms = c.cmd("si status")["data"]
        resets = ms["pll_resets"]
        for k in range(20):
            c.cmd(f"freq {14.0e6 + k * 17_500:.0f}")
        s = c.cmd("si status")["data"]
        self.item("si5351", "20 steps across 20 m without a PLL reset", s["pll_resets"] == resets,
                  f"resets {resets} -> {s['pll_resets']}")
        self.item("si5351", "no loss of lock latched", s["sticky"] == 0, s["sticky_text"])

        if not bench:
            hk = c.cmd("hk read")["data"]
            self.data["hk"] = hk
            self.item("sensors", "supply 10.5-16 V", 10.5 <= hk.get("vin_v", 0) <= 16, f"{hk.get('vin_v', 0):.2f} V")
            self.item("sensors", "PA current at rest below 0.3 A", hk.get("ipa_a", 9) < 0.3, f"{hk.get('ipa_a', 0):.3f} A")
            self.item("sensors", "V_ENV at rest below 0.5 V", hk.get("venv_v", 9) < 0.5, f"{hk.get('venv_v', 0):.2f} V")
            self.item("sensors", "PA temperature plausible", -10 < hk.get("pa_c", -99) < 60, f"{hk.get('pa_c', 0):.1f} C")
            self.item("sensors", "detectors near zero without a carrier",
                      abs(hk["fwd_v"]) < 0.05 and abs(hk["ref_v"]) < 0.05, f"FWD {hk['fwd_v']:.3f} V, REF {hk['ref_v']:.3f} V")
            rt = c.cmd("relay test", timeout=20, check=False)
            self.data["relay_test"] = rt
            for r in rt["data"].get("relays", []):
                self.item("relays", f"{r['relay']} reads back", r["ok"])

        # the transmit protection: refusals as expected (the firmware refuses anyway before M2)
        tx = c.cmd("tx status")["data"]
        self.item("transmit", "outputs safe", not tx["out"]["drive"] and not tx["out"]["clk2"] and tx["state"] == "rx",
                  f"state {tx['state']}")
        r = c.cmd("tx check f=10.12M")["data"]
        self.item("transmit", "30 m is receive only", not r["allowed"], r["reason"])

        # controls and CAT
        c.cmd("freq 14.074M")
        rep = c.cmd("cat send FA;")["data"]
        self.item("cat", "FA answers the dial", rep["reply"] == "FA00014074000;", rep["reply"])
        rep = c.cmd("cat send ID;")["data"]
        self.item("cat", "identifies as a TS-480", rep["reply"] == "ID020;", rep["reply"])
        c.cmd("step 100")
        before = c.cmd("freq")["data"]["rx_hz"]
        after = c.cmd("keys turn 5")["data"]["rx_hz"]
        self.item("controls", "five detents of 100 Hz", after - before == 500, f"{before} -> {after}")
        c.cmd("freq 14.074M")

        # the USB sound card: the board's console has it, the simulator not
        usb = c.cmd("usb status", check=False)
        if usb.get("ok"):
            u = usb["data"]
            self.data["usb"] = u
            self.item("usb", "sound card answers", True,
                      f"to the PC {'streaming' if u['to_pc']['streaming'] else 'idle'}, "
                      f"from the PC {'streaming' if u['from_pc']['streaming'] else 'idle'}")
        self.data["log"] = c.cmd("log show")["data"]
        return self.results


# --------------------------------------------------------------------------
# flashing
# --------------------------------------------------------------------------

UF2_RP2350_ARM_S, UF2_ABSOLUTE = 0xE48BFF59, 0xE48BFF57


def uf2_check(path):
    data = pathlib.Path(path).read_bytes()
    if not data or len(data) % 512:
        raise SystemExit(f"{path}: not a UF2 file")
    fams = set()
    for off in range(0, len(data), 512):
        m0, m1, _flags, _addr, _size, _blk, _n, fam = struct.unpack_from("<8I", data, off)
        if m0 != 0x0A324655 or m1 != 0x9E5D5157:
            raise SystemExit(f"{path}: not a UF2 file")
        fams.add(fam)
    if UF2_RP2350_ARM_S not in fams or fams - {UF2_RP2350_ARM_S, UF2_ABSOLUTE}:
        raise SystemExit(f"{path}: not a firmware for the RP2350 (Arm) (families {sorted(hex(f) for f in fams)})")
    return len(data) // 512


def boot_drives():
    """Mounted RP2350 boot loaders: the folders with an INFO_UF2.TXT that names the RP2350."""
    if os.name == "nt":
        cands = [f"{d}:\\" for d in string.ascii_uppercase]
    else:
        cands = glob.glob("/media/*/*/") + glob.glob("/media/*/") + glob.glob("/run/media/*/*/") + glob.glob("/Volumes/*/")
    found = []
    for c in cands:
        try:
            info = pathlib.Path(c, "INFO_UF2.TXT")
            if info.is_file() and "RP2350" in info.read_text(errors="replace"):
                found.append(c)
        except OSError:
            continue
    return found


def wait_for(fn, seconds):
    t0 = time.monotonic()
    while time.monotonic() - t0 < seconds:
        r = fn()
        if r:
            return r
        time.sleep(0.25)
    return None


def flash(path, port):
    from serial.tools import list_ports
    blocks = uf2_check(path)
    drives = boot_drives()
    if not drives:
        if not port:   # this firmware, or another one with a pico-sdk serial port (the quick test)
            osw = [p for p in list_ports.comports() if (p.serial_number or "").startswith("OSW-")]
            pico = [p for p in list_ports.comports() if p.vid == 0x2E8A]
            if not (osw or pico):
                raise SystemExit("No Pico found: plug it in holding BOOTSEL, or give --port")
            port = (osw or pico)[0].device
        import serial
        s = serial.Serial()
        s.port, s.baudrate = port, 1200
        try:   # setting 1200 baud is the request; the Pico drops off the bus at once
            s.open()
            s.close()
        except serial.SerialException:
            pass
        print(f"{port}: boot loader requested")
        drives = wait_for(boot_drives, 20)
        if not drives:
            raise SystemExit("No boot drive appeared; hold BOOTSEL while plugging the Pico in, then run this again")
    dest = pathlib.Path(drives[0], pathlib.Path(path).name)
    shutil.copyfile(path, dest)
    print(f"{blocks} blocks copied to {drives[0]}")
    up = wait_for(lambda: [p for p in list_ports.comports() if (p.serial_number or "").startswith("OSW-")], 20)
    if not up:
        print("The firmware did not show up as an OSW (a firmware other than firmware/osw?)")
        return
    time.sleep(0.5)
    con = Console(SerialLink(find_port()))
    info = con.cmd("info")["data"]
    print(f"OSW {info['firmware']} ({info.get('git', '')}) on {info['platform']}, settings {info['settings']}, "
          f"self-test {'passed' if not info['post_fail'] else 'failed: 0x%X' % info['post_fail']}")
    con.link.close()


def report(chk, con, out, args):
    out.mkdir(parents=True, exist_ok=True)
    info = chk.data.get("info", {})
    ok = sum(r["ok"] for r in chk.results)
    lines = [f"# OSW firmware check, {datetime.datetime.now():%d %B %Y %H:%M}", "",
             f"Firmware {info.get('firmware')} ({info.get('git', '')}) on {info.get('platform')}, "
             f"{board_text(info)}, through {con.link.name}. Run with `tools/osw.py check`.", "",
             f"**{ok} of {len(chk.results)} checks passed.**", "",
             "| Group | Check | Result | Detail |", "|---|---|---|---|"]
    for r in chk.results:
        lines.append(f"| {r['group']} | {r['check']} | {'pass' if r['ok'] else '**fail**'} | {r['detail']} |")
    if chk.data.get("tuning"):
        lines += ["", "## Synthesizer plans", "", "| f | band | bank | MS | VCO | step |", "|---:|---|---|---:|---:|---:|"]
        for t in chk.data["tuning"]:
            lines.append(f"| {t['f'] / 1e6:.3f} MHz | {t['band']} | {t['bank']} | {t['ms']} | {t['vco_mhz']:.1f} MHz "
                         f"| {t['step_hz']:.2f} Hz |")
    lines += ["", "[results.json](results.json): every command and its answer.", ""]
    (out / "report.md").write_text("\n".join(lines), encoding="utf-8", newline="\n")
    (out / "results.json").write_text(json.dumps({"results": chk.results, "data": chk.data, "log": con.log},
                                                 indent=1), encoding="utf-8", newline="\n")
    print(f"{ok} of {len(chk.results)} checks passed; report in {out}")
    return ok == len(chk.results)


# ---------------------------------------------------------------- screenshots
def rgb(v):   # a pixel of the display, RGB565
    return (v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31


def shot_image(data):
    """Width, height and RGB bytes of the picture in a gui shot answer or a shot event (firmware/osw/src/gui/gui.c,
    gui_shot_band: bands of RGB565, the low byte first, in base64)."""
    if data.get("format") != "rgb565le":
        raise DeviceError(f"unknown picture format {data.get('format')!r}")
    w, h = data["w"], data["h"]
    out = bytearray(w * h * 3)
    for b in data["bands"]:
        bw = b["w"]
        try:
            px = base64.b64decode(b["px"], validate=True)
        except ValueError:
            px = b""
        if len(px) != 2 * bw * b["h"]:   # the radio drops what the PC does not take within 0.2 s
            raise DeviceError(f"the band at y={b['y']} came incomplete: read the port without pauses")
        for i in range(bw * b["h"]):
            x, y = b["x"] + i % bw, b["y"] + i // bw
            if x < w and y < h:
                o = (y * w + x) * 3
                out[o:o + 3] = bytes(rgb(px[2 * i] | px[2 * i + 1] << 8))
    return w, h, out


def png_write(path, w, h, px):
    def chunk(kind, d):
        return struct.pack(">I", len(d)) + kind + d + struct.pack(">I", zlib.crc32(kind + d) & 0xFFFFFFFF)
    rows = b"".join(b"\x00" + bytes(px[y * w * 3:(y + 1) * w * 3]) for y in range(h))
    pathlib.Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                                   + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def save_shot(data, path):
    if "file" in data:   # the simulator without stream wrote the file itself
        print(f"the simulator wrote {data['file']}")
        return
    w, h, px = shot_image(data)
    colours = len({bytes(px[i:i + 3]) for i in range(0, len(px), 3 * 7)})
    if colours < 8:
        raise DeviceError(f"the picture is blank ({colours} colours)")
    png_write(path, w, h, px)
    print(f"{path}: {w} x {h}, {colours} colours or more")


def shot(con, path, wait):
    if not wait:
        save_shot(con.cmd("gui shot stream", timeout=30.0)["data"], path)
        return
    con.cmd("events on")
    stem, n = pathlib.Path(path), 0
    print("waiting for the button with the action screenshot; Ctrl+C ends")
    try:
        while True:
            try:
                ln = con.link.line(time.monotonic() + 3600.0)
            except DeviceError:
                continue
            if not ln.startswith("{"):
                continue
            try:
                rep = json.loads(ln)
            except json.JSONDecodeError:
                continue
            if rep.get("event") != "shot":
                continue
            if "error" in rep.get("data", {}):
                print("no screenshot:", rep["data"]["error"])
                continue
            n += 1
            save_shot(rep["data"], stem.with_name(f"{stem.stem}-{n:03d}{stem.suffix or '.png'}"))
    except KeyboardInterrupt:
        print(f"{n} screenshots")


# ---------------------------------------------------------------- the SSTV pictures
SSTV_W, SSTV_H, SSTV_HEAD = 320, 256, 16   # the upper 16 lines belong to the callsign
SSTV_PART = 128                            # bytes a command (firmware/osw/src/app/pics.h, PICS_PUT_N)


def sstv_text(p):
    t = f"{p['n']}: {p['kind']}"
    if "utc" in p:
        t += f" {p['utc']} UTC"
    if "f_hz" in p:
        t += f" on {p['f_hz'] / 1e6:.3f} MHz, {p['lines']} lines, {p['snr_db']} dB"
    return t + (f", {p['mode']}" if "mode" in p else "") + (", marked" if p.get("marked") else "")


def sstv_get(con, n):
    """What the radio says about the picture, and its pixels: RGB565, the low byte first."""
    d = con.cmd(f"sstv get {n}", timeout=60.0)["data"]
    if d.get("format") != "rgb565le":
        raise DeviceError(f"unknown picture format {d.get('format')!r}")
    try:
        px = base64.b64decode(d.pop("px"), validate=True)
    except ValueError:
        px = b""
    if len(px) != 2 * d["w"] * d["h"]:
        raise DeviceError(f"picture {n} came incomplete: read the port without pauses")
    return d, px


def sstv_put(con, px, mode=None):
    """The place the radio put it into."""
    n = con.cmd("sstv put begin")["data"]["n"]
    for at in range(0, len(px), SSTV_PART):
        con.cmd(f"sstv put {at} {base64.b64encode(px[at:at + SSTV_PART]).decode()}")
    con.cmd("sstv put end" + (f" mode={mode}" if mode else ""))
    return n


def sstv_image(path):
    """A picture file as the radio has it."""
    try:
        from PIL import Image, ImageOps
    except ImportError:
        raise SystemExit("sstv put reads the file with Pillow: pip install pillow")
    im = ImageOps.exif_transpose(Image.open(path)).convert("RGBA")
    im = Image.alpha_composite(Image.new("RGBA", im.size, "white"), im).convert("RGB")
    if im.size != (SSTV_W, SSTV_H):
        whole = Image.new("RGB", (SSTV_W, SSTV_H), (24, 32, 80))
        whole.paste(ImageOps.fit(im, (SSTV_W, SSTV_H - SSTV_HEAD), Image.Resampling.LANCZOS), (0, SSTV_HEAD))
        im = whole
    b = im.tobytes()
    return b"".join(struct.pack("<H", (b[i] * 31 + 127) // 255 << 11 | (b[i + 1] * 63 + 127) // 255 << 5
                                | (b[i + 2] * 31 + 127) // 255) for i in range(0, len(b), 3))


def sstv_selftest(con):
    px = b"".join(struct.pack("<H", (x * 205 + y * 1237 ^ x * y) & 0xFFFF) for y in range(SSTV_H) for x in range(SSTV_W))
    n = sstv_put(con, px, "robot36")
    d, back = sstv_get(con, n)
    ok = back == px and d["kind"] == "from the PC" and d["mode"] == "robot36" and (d["w"], d["h"]) == (SSTV_W, SSTV_H)
    con.cmd(f"sstv delete {n}")
    ok = ok and all(p["n"] != n for p in con.cmd("sstv list")["data"]["list"])
    print(f"a picture into place {n} and back: {'passed' if ok else 'FAILED'}")
    return ok


def sstv(con, what, more, ap):
    kept = con.cmd("sstv list")["data"]["list"]
    if what is None:
        print("\n".join(sstv_text(p) for p in kept) or "the radio keeps no pictures")
    elif what == "get" and len(more) <= 2:
        numbers = [more[0]] if more else [str(p["n"]) for p in kept if p["n"]]
        if not numbers:
            print("the radio keeps no pictures")
        for n in numbers:
            d, px = sstv_get(con, n)
            path = more[1] if len(more) > 1 else f"osw-sstv-{n}.png"
            png_write(path, d["w"], d["h"], b"".join(bytes(rgb(v)) for v, in struct.iter_unpack("<H", px)))
            print(f"{path}: {sstv_text(d)}")
    elif what == "put" and 1 <= len(more) <= 2:
        n = sstv_put(con, sstv_image(more[0]), more[1] if len(more) > 1 else None)
        print(f"{more[0]}: in place {n}")
    else:
        ap.error("sstv | sstv get [N] [FILE.png] | sstv put FILE [MODE]")


# ---------------------------------------------------------------- the USB sound card
AUDIO_FS = 48000
TONE_TO_PC = 1031     # the radio's test tone; 1031 is prime: a jump of k samples turns its phase by its own step
TONE_FROM_PC = 1000   # the computer's tone: 1000 whole periods a second, so a loop of one second has no seam
TONE_AMP = 8192       # -12.04 dBFS
TONE_DBFS = -12.04
POLL_S, INFO_S = 2.0, 30.0     # usb status every 2 s (it measures the PC's audio on core 0), info every 30 s
CHUNK_S, EDGE_S = 10.0, 0.5    # the recording is searched in pieces of 10 s, each with 0.5 s of its neighbours


def need_numpy():
    try:
        import numpy
    except ImportError:
        raise SystemExit("osw.py audio needs numpy (pip install numpy)")
    return numpy


def tone_gaps(x, fs=AUDIO_FS, hz=TONE_TO_PC):
    """The tone's frequency as recorded, its level in dBFS and every gap in x (samples as floats): a list of
    (sample, phase step, k, residual, k2, residual2, samples under half the level), with k the samples inserted (+) or
    lost (-) that explain the step best and k2 the next best (several k can come close: the level's dip tells
    inserted silence apart)."""
    np = need_numpy()
    n = len(x)
    spec = np.fft.rfft(x)
    h = np.zeros(n, complex)
    h[:len(spec)] = spec
    h[1:(n + 1) // 2] *= 2
    z = np.fft.ifft(h)   # the analytic signal: the tone's phase and level, sample by sample
    del h, spec
    i = np.arange(n)
    nb = n // 480 * 480   # the tone's frequency as recorded (the radio's clock against the PC's): the phase's slope
    zb = (z[:nb] * np.exp(-2j * np.pi * hz / fs * i[:nb])).reshape(-1, 480).mean(axis=1)
    w0 = 2 * np.pi * hz / fs + np.median(np.diff(np.unwrap(np.angle(zb)))) / 480
    y = z * np.exp(-1j * w0 * i)
    amp = np.abs(y)
    a0 = np.median(amp)
    ym = y[:n // 48 * 48].reshape(-1, 48).mean(axis=1)   # 1 ms each
    pm = np.unwrap(np.angle(ym))
    bad = np.flatnonzero((np.abs(np.diff(pm)) > 0.01) | (np.abs(ym[1:]) < 0.97 * a0))
    events = []
    for j in bad:
        if events and j - events[-1][-1] <= 30:
            events[-1].append(j)
        else:
            events.append([j])
    out, ks = [], np.arange(-24000, 24001)
    for ev in events:
        j0, j1 = ev[0], ev[-1] + 1
        pre, post = pm[max(0, j0 - 150):max(1, j0 - 5)], pm[j1 + 5:j1 + 150]
        if len(pre) < 20 or len(post) < 20:
            continue   # at the edge of the piece: its neighbour has it
        step = float(np.median(post) - np.median(pre))
        res = np.abs(np.angle(np.exp(1j * (step + w0 * ks))))   # k inserted samples turn the phase by -w0 k
        o = np.argsort(res)[:2]
        dip = int((amp[j0 * 48:(j1 + 1) * 48] < 0.5 * a0).sum())
        out.append((int(j0 * 48), step, int(ks[o[0]]), float(res[o[0]]), int(ks[o[1]]), float(res[o[1]]), dip))
    return float(w0 * fs / (2 * np.pi)), float(20 * np.log10(a0 / 32768)), out


class GapSearch:
    """The recording searched piece by piece as it comes: an event counts in the piece that holds its start."""

    def __init__(self, fs=AUDIO_FS, hz=TONE_TO_PC, chunk_s=CHUNK_S, skip_s=1.0):
        self.fs, self.hz = fs, hz
        self.chunk, self.edge = int(chunk_s * fs), int(EDGE_S * fs)
        self.next = int(skip_s * fs)   # where the next piece starts (the first second: the stream starting)
        self.events, self.pieces = [], []

    def feed(self, rec, final=False):
        while True:
            have = rec.have()
            end = self.next + self.chunk
            if have < end + self.edge:
                if not final or have - self.next < 2 * self.fs:
                    return
                end = have
            a, b = max(0, self.next - self.edge), min(have, end + self.edge)
            hz, db, evs = tone_gaps(rec.take(a, b), self.fs, self.hz)
            self.events += [((a + e[0]) / self.fs,) + e[1:] for e in evs if self.next <= a + e[0] < end]
            self.pieces.append((self.next / self.fs, (end - self.next) / self.fs, hz, db))
            rec.drop(end - self.edge)
            self.next = end

    def seconds(self):
        return sum(p[1] for p in self.pieces)


def drift(ts, ds):
    """The change of played minus received over the polls, from a straight line through them, and its standard
    error, both in samples: the buffers between stay, each packet lost on the way adds 48."""
    np = need_numpy()
    t, d = np.asarray(ts, float), np.asarray(ds, float)
    if len(t) < 3:
        return None, None
    tc = t - t.mean()
    slope = (tc * (d - d.mean())).sum() / (tc ** 2).sum()
    resid = d - d.mean() - slope * tc
    se = np.sqrt((resid ** 2).sum() / (len(t) - 2) / (tc ** 2).sum())
    span = t[-1] - t[0]
    return float(slope * span), float(se * span)


class Recorder:
    """The radio's tone as the computer records it: raw 16-bit samples at 48 kHz from ffmpeg (Windows) or arecord
    (Linux), read as they come."""

    def __init__(self, device, secs):
        if os.name == "nt":
            argv = [shutil.which("ffmpeg") or "ffmpeg", "-hide_banner", "-nostdin", "-loglevel", "error",
                    "-f", "dshow", "-sample_rate", "48000", "-channels", "1", "-sample_size", "16",
                    "-i", "audio=" + device, "-t", f"{secs:.0f}", "-f", "s16le", "-acodec", "pcm_s16le", "pipe:1"]
        else:
            argv = ["arecord", "-q", "-D", device, "-t", "raw", "-f", "S16_LE", "-r", "48000", "-c", "1",
                    "-d", f"{secs:.0f}", "--buffer-time=500000"]
        self.p = subprocess.Popen(argv, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        self.buf, self.base, self.errors, self.t_first = bytearray(), 0, [], None
        self.lock = threading.Lock()
        self.threads = [threading.Thread(target=self._out, daemon=True),
                        threading.Thread(target=self._err, daemon=True)]
        for t in self.threads:
            t.start()

    def _out(self):
        while True:
            b = self.p.stdout.read1(19200)
            if not b:
                return
            with self.lock:
                self.t_first = self.t_first or time.monotonic()
                self.buf += b

    def _err(self):
        for ln in self.p.stderr:
            self.errors.append(ln.decode(errors="replace").rstrip())

    def have(self):
        with self.lock:
            return self.base + len(self.buf) // 2

    def take(self, a, b):
        np = need_numpy()
        with self.lock:
            raw = bytes(self.buf[2 * (a - self.base):2 * (b - self.base)])
        return np.frombuffer(raw, "<i2").astype(float)

    def drop(self, a):
        with self.lock:
            if a > self.base:
                del self.buf[:2 * (a - self.base)]
                self.base = a

    def finish(self, timeout):
        try:
            self.p.wait(timeout)
        except subprocess.TimeoutExpired:
            self.p.terminate()
            self.p.wait(5)
        for t in self.threads:
            t.join(5)
        return self.p.returncode


class WinmmPlayer:
    """A tone looped by winmm's waveOut straight to the OSW's playback device (the default device stays as it is);
    pos(): the samples Windows has played."""

    def __init__(self, dev, tone, secs):
        import ctypes
        import ctypes.wintypes as wt

        class WAVEFORMATEX(ctypes.Structure):
            _fields_ = [("wFormatTag", wt.WORD), ("nChannels", wt.WORD), ("nSamplesPerSec", wt.DWORD),
                        ("nAvgBytesPerSec", wt.DWORD), ("nBlockAlign", wt.WORD), ("wBitsPerSample", wt.WORD),
                        ("cbSize", wt.WORD)]

        class WAVEHDR(ctypes.Structure):
            _fields_ = [("lpData", ctypes.c_void_p), ("dwBufferLength", wt.DWORD), ("dwBytesRecorded", wt.DWORD),
                        ("dwUser", ctypes.c_size_t), ("dwFlags", wt.DWORD), ("dwLoops", wt.DWORD),
                        ("lpNext", ctypes.c_void_p), ("reserved", ctypes.c_size_t)]

        class MMTIME(ctypes.Structure):
            _fields_ = [("wType", wt.UINT), ("u", ctypes.c_uint32 * 2)]

        self.ct, self.MMTIME, self.winmm, self.errors = ctypes, MMTIME, ctypes.WinDLL("winmm"), []
        fmt = WAVEFORMATEX(1, 1, AUDIO_FS, 2 * AUDIO_FS, 2, 16, 0)
        self.h = wt.HANDLE()
        r = self.winmm.waveOutOpen(ctypes.byref(self.h), dev, ctypes.byref(fmt), 0, 0, 0)
        if r:
            raise DeviceError(f"waveOutOpen: error {r}")
        self.buf = ctypes.create_string_buffer(tone, len(tone))
        self.hdr = WAVEHDR(ctypes.cast(self.buf, ctypes.c_void_p), len(tone), 0, 0, 0, 0, None, 0)
        self.winmm.waveOutPrepareHeader(self.h, ctypes.byref(self.hdr), ctypes.sizeof(self.hdr))
        self.hdr.dwFlags |= 0x4 | 0x8   # WHDR_BEGINLOOP | WHDR_ENDLOOP
        self.hdr.dwLoops = int(secs * AUDIO_FS / (len(tone) // 2)) + 1
        self.winmm.waveOutWrite(self.h, ctypes.byref(self.hdr), ctypes.sizeof(self.hdr))

    @staticmethod
    def devices():
        import ctypes
        import ctypes.wintypes as wt

        class WAVEOUTCAPSW(ctypes.Structure):
            _fields_ = [("wMid", wt.WORD), ("wPid", wt.WORD), ("vDriverVersion", wt.UINT),
                        ("szPname", wt.WCHAR * 32), ("dwFormats", wt.DWORD), ("wChannels", wt.WORD),
                        ("wReserved1", wt.WORD), ("dwSupport", wt.DWORD)]
        winmm, out = ctypes.WinDLL("winmm"), []
        for i in range(winmm.waveOutGetNumDevs()):
            c = WAVEOUTCAPSW()
            if not winmm.waveOutGetDevCapsW(i, ctypes.byref(c), ctypes.sizeof(c)):
                out.append((i, c.szPname))
        return out

    def pos(self):
        t = self.MMTIME(2, (0, 0))   # TIME_SAMPLES
        self.winmm.waveOutGetPosition(self.h, self.ct.byref(t), self.ct.sizeof(t))
        return int(t.u[0])

    def close(self):
        self.winmm.waveOutReset(self.h)
        self.winmm.waveOutUnprepareHeader(self.h, self.ct.byref(self.hdr), self.ct.sizeof(self.hdr))
        self.winmm.waveOutClose(self.h)


class AplayPlayer:
    """The tone fed to aplay in blocks of 10 ms; pos(): the samples written, which run ahead of those played by
    the buffers (a constant, but for the jitter of aplay's periods of 20 ms)."""

    def __init__(self, dev, tone, secs):
        self.p = subprocess.Popen(["aplay", "-q", "-D", dev, "-t", "raw", "-f", "S16_LE", "-r", "48000", "-c", "1",
                                   "--buffer-time=200000", "--period-time=20000"],
                                  stdin=subprocess.PIPE, stderr=subprocess.PIPE, bufsize=0)
        self.block, self.written, self.stopped, self.errors = tone[:960], 0, False, []
        self.threads = [threading.Thread(target=self._feed, args=(secs,), daemon=True),
                        threading.Thread(target=self._err, daemon=True)]
        for t in self.threads:
            t.start()

    def _feed(self, secs):
        try:
            while not self.stopped and self.written < secs * AUDIO_FS:
                self.p.stdin.write(self.block)
                self.written += len(self.block) // 2
        except OSError:
            pass

    def _err(self):
        for ln in self.p.stderr:
            self.errors.append(ln.decode(errors="replace").rstrip())

    def pos(self):
        return self.written

    def close(self):
        self.stopped = True
        try:
            self.p.stdin.close()
        except OSError:
            pass
        try:
            self.p.wait(5)
        except subprocess.TimeoutExpired:
            self.p.terminate()


def alsa_devices(tool):
    """ALSA's devices: [(plughw:CARD=..,DEV=.., the card's and the device's names)]."""
    r = subprocess.run([tool, "-l"], capture_output=True, text=True, timeout=20)
    return [(f"plughw:CARD={m.group(2)},DEV={m.group(4)}", f"{m.group(3)}, {m.group(5).strip()}")
            for m in re.finditer(r"^card (\d+): (\S+) \[([^\]]*)\], device (\d+): (.*)$", r.stdout, re.M)]


def audio_endpoints(args):
    """The OSW's capture and playback devices: ((device, name), (device, name)); --capture and --playback pick
    by part of the name (or an ALSA device such as plughw:2,0)."""
    def pick(found, want, what):
        if want and ":" in want and os.name != "nt":
            return want, want
        osw = [d for d in found if (want or "OSW").lower() in d[1].lower()]
        if not osw:
            seen = "; ".join(d[1] for d in found) or "none"
            raise SystemExit(f"no {what} device of the OSW found (seen: {seen}); --{what} picks one by part of "
                             f"its name")
        return osw[0]
    if os.name == "nt":
        if not shutil.which("ffmpeg"):
            raise SystemExit("osw.py audio needs ffmpeg on Windows (winget install ffmpeg)")
        r = subprocess.run(["ffmpeg", "-hide_banner", "-list_devices", "true", "-f", "dshow", "-i", "dummy"],
                           capture_output=True, text=True, encoding="utf-8", errors="replace", timeout=30)
        caps = [(n, n) for n in re.findall(r'"([^"]+)" \(audio\)', r.stderr)]
        return pick(caps, args.capture, "capture"), pick(WinmmPlayer.devices(), args.playback, "playback")
    if not (shutil.which("arecord") and shutil.which("aplay")):
        raise SystemExit("osw.py audio needs arecord and aplay on Linux (alsa-utils)")
    return (pick(alsa_devices("arecord"), args.capture, "capture"),
            pick(alsa_devices("aplay"), args.playback, "playback"))


def audio(con, args, out):
    """Both directions of the sound card at once for --minutes, with the console busy; the report in out."""
    np = need_numpy()
    secs = max(10.0, args.minutes * 60.0)
    settle = min(15.0, secs / 4)   # the radio's loop finds the PC's clock first
    (cap_dev, cap_name), (play_dev, play_name) = audio_endpoints(args)
    started = datetime.datetime.now()
    info0, st0 = con.cmd("info")["data"], con.cmd("usb status")["data"]
    con.cmd(f"usb tone {TONE_TO_PC}")
    tone = np.round(TONE_AMP * np.sin(2 * np.pi * TONE_FROM_PC / AUDIO_FS * np.arange(AUDIO_FS))).astype("<i2")
    print(f"{secs:.0f} s: recording from {cap_name}, playing to {play_name}; Ctrl+C ends early")
    rec = Recorder(cap_dev, secs)
    player = (WinmmPlayer if os.name == "nt" else AplayPlayer)(play_dev, tone.tobytes(), secs + 20)
    search, polls, infos, notes, error = GapSearch(), [], [], [], None
    t0 = time.monotonic()
    next_poll, next_info, next_print = POLL_S, 0.0, 30.0
    try:
        while rec.p.poll() is None and time.monotonic() - t0 < secs + 20:
            el = time.monotonic() - t0
            if el < next_poll:
                time.sleep(min(0.2, next_poll - el))
                continue
            next_poll += POLL_S
            st = con.cmd("usb status")["data"]
            polls.append({"t": round(el, 2), "played": player.pos(), "to_pc": st.get("to_pc", {}),
                          "from_pc": st.get("from_pc", {})})
            if el >= next_info:
                inf = con.cmd("info")["data"]
                infos.append({"t": round(el, 2), "uptime_s": inf.get("uptime_s"), "stack_free": inf.get("stack_free"),
                              "core1_stack_free": inf.get("core1_stack_free"), "before_reset": inf.get("before_reset")})
                next_info += INFO_S
            notes += [e for e in con.log if "cmd" not in e]   # events and late answers; the answers are in polls
            con.log.clear()
            search.feed(rec)
            if el >= next_print:
                fp = polls[-1]["from_pc"]
                print(f"{el:6.0f} s  radio -> PC: {len(search.events)} gaps in {search.seconds():.0f} s;  "
                      f"PC -> radio: dropped {fp.get('dropped')}, missing {fp.get('missing')}, "
                      f"{fp.get('clock_ppm')} ppm")
                next_print += 30.0
    except KeyboardInterrupt:
        error = f"stopped by hand after {time.monotonic() - t0:.0f} s"
    except (DeviceError, OSError) as e:
        error = f"the console failed after {time.monotonic() - t0:.0f} s: {e}"
    if error:
        rec.p.terminate()
    rc = rec.finish(30)
    search.feed(rec, final=True)
    player.close()
    end = {}
    try:
        con.cmd("usb tone off")
        end = {"status": con.cmd("usb status")["data"], "info": con.cmd("info")["data"]}
    except (DeviceError, OSError) as e:
        error = error or f"the console failed at the end: {e}"
    return audio_report(out, args, con, dict(
        secs=secs, settle=settle, capture=cap_name, playback=play_name, recorder_rc=rc, recorder_errors=rec.errors,
        player_errors=player.errors, events=search.events, pieces=search.pieces, analysed_s=search.seconds(),
        polls=polls, infos=infos, notes=notes, error=error, info0=info0, status0=st0, end=end,
        started=started.isoformat(timespec="seconds")))


def audio_checks(d):
    """The checks of a run: [(group, check, ok, detail)]."""
    np = need_numpy()
    res = []
    late = [p for p in d["polls"] if p["t"] >= d["settle"]]
    pieces, events = d["pieces"], d["events"]
    # radio -> PC
    rec_ok = d["analysed_s"] >= 0.9 * (d["secs"] - 1) and d["error"] is None
    res.append(("radio -> PC", "recording", rec_ok,
                f"{d['analysed_s']:.0f} of {d['secs'] - 1:.0f} s searched, from {d['capture']}"
                + (f"; the recorder: {'; '.join(d['recorder_errors'][:3])}" if d["recorder_errors"] else "")))
    if pieces:
        hz, db = float(np.median([p[2] for p in pieces])), float(np.median([p[3] for p in pieces]))
        ppm = (hz / TONE_TO_PC - 1) * 1e6
        res.append(("radio -> PC", "the tone", abs(ppm) < 200,
                    f"{hz:.4f} Hz in the recording ({ppm:+.1f} ppm; the radio makes it at exactly {TONE_TO_PC} Hz "
                    f"of its own samples, so a resampler on the way would show here)"))
        res.append(("radio -> PC", "its level", abs(db - TONE_DBFS) < 1.0,
                    f"{db:.2f} dBFS, the radio sends {TONE_DBFS} (lower: the recording level of the device in the "
                    f"computer's sound settings)"))
    res.append(("radio -> PC", "gaps", bool(pieces) and not events,
                "none" if not events else f"{len(events)}: " + ", ".join(
                    f"{e[0]:.3f} s {e[2]:+d} samples" + (f" ({e[6]} silent)" if e[6] else "") for e in events[:6])))
    if len(late) >= 2:
        sk = late[-1]["to_pc"].get("skips", 0) - late[0]["to_pc"].get("skips", 0)
        res.append(("radio -> PC", "the radio's skips", sk == 0,
                    f"{sk} after the first {d['settle']:.0f} s (the radio drops its oldest 16 ms when the computer "
                    f"stops taking them)"))
    # PC -> radio
    streaming = [p for p in late if p["from_pc"].get("streaming")]
    res.append(("PC -> radio", "playing", bool(late) and len(streaming) == len(late),
                f"to {d['playback']}; the radio saw the stream in {len(streaming)} of {len(late)} polls"
                + (f"; the player: {'; '.join(d['player_errors'][:3])}" if d["player_errors"] else "")))
    tones = [(p["from_pc"]["tone_hz"], p["from_pc"].get("tone_dbfs")) for p in streaming
             if p["from_pc"].get("tone_hz") is not None and p["from_pc"].get("tone_dbfs") is not None]
    if tones:
        hz, db = float(np.median([x[0] for x in tones])), float(np.median([x[1] for x in tones]))
        fp = late[-1]["from_pc"]
        res.append(("PC -> radio", "the tone at the radio", abs(hz - TONE_FROM_PC) < 2 and abs(db - TONE_DBFS) < 1.0,
                    f"{hz:.1f} Hz, {db:.1f} dBFS, the median of {len(tones)} polls (sent: {TONE_FROM_PC} Hz, "
                    f"{TONE_DBFS} dBFS; the computer's volume for the device: {fp.get('pc_volume_db')} dB"
                    f"{', muted' if fp.get('pc_mute') else ''})"))
    pts = [(p["t"], p["played"] - p["from_pc"]["samples"]) for p in streaming if "samples" in p["from_pc"]]
    change, se = drift([t for t, _ in pts], [x for _, x in pts])
    if change is not None:
        lim = max(480.0, 3 * se)
        res.append(("PC -> radio", "packets lost on the way", abs(change) <= lim,
                    f"played minus received changed by {change:+.0f} samples ({change / 48:+.1f} packets of 1 ms, "
                    f"± {se / 48:.1f}) in {pts[-1][0] - pts[0][0]:.0f} s; allowed {lim / 48:.0f} packets"))
    if len(late) >= 2:
        a, b = late[0]["from_pc"], late[-1]["from_pc"]
        dr, mi = b.get("dropped", 0) - a.get("dropped", 0), b.get("missing", 0) - a.get("missing", 0)
        res.append(("PC -> radio", "the radio's buffer", dr == 0 and mi == 0,
                    f"dropped {dr}, missing {mi} after the first {d['settle']:.0f} s (the buffer overflowing or "
                    f"running dry)"))
        ppms = [p["from_pc"]["clock_ppm"] for p in late if p["from_pc"].get("clock_ppm") is not None]
        if ppms:
            res.append(("PC -> radio", "the computer's clock", abs(ppms[-1]) < 300,
                        f"{ppms[-1]:.1f} ppm at the end ({min(ppms):.1f} to {max(ppms):.1f} after the first "
                        f"{d['settle']:.0f} s), as the radio's loop finds it"))
    # the radio
    ups = [i["uptime_s"] for i in d["infos"]] + [d["end"].get("info", {}).get("uptime_s")]
    ups = [u for u in ups if u is not None]
    restarts = sum(1 for x, y in zip(ups, ups[1:]) if y < x)
    detail = f"uptime {ups[0]:.0f} to {ups[-1]:.0f} s" if ups else "no answer to info"
    res.append(("radio", "no restart", bool(ups) and restarts == 0 and d["error"] is None,
                f"{d['error']}; {detail}" if d["error"] else detail))
    for key, core in (("stack_free", "core 0"), ("core1_stack_free", "core 1")):   # core 1's since 25 December 2026
        sf = [i[key] for i in d["infos"] + [d["end"].get("info", {})] if i.get(key) is not None]
        if sf:
            res.append(("radio", f"{core}'s stack", min(sf) >= 512, f"at least {min(sf)} bytes never used"))
    return res


def audio_report(out, args, con, d):
    out.mkdir(parents=True, exist_ok=True)
    checks = audio_checks(d)
    ok = sum(c[2] for c in checks)
    info = d["info0"]
    lines = [f"# OSW sound card test, {datetime.datetime.fromisoformat(d['started']):%d %B %Y %H:%M}", "",
             f"Firmware {info.get('firmware')} ({info.get('git', '')}) on {info.get('platform')}, "
             f"{board_text(info)}, through {con.link.name}. Both directions at once for {d['secs']:.0f} s; "
             f"meanwhile the console asked `usb status` every {POLL_S:.0f} s and `info` every {INFO_S:.0f} s. Run "
             f"with `tools/osw.py audio --minutes {args.minutes:g}` on {sys.platform}.", "",
             f"**{ok} of {len(checks)} checks passed.**", "",
             "| Group | Check | Result | Detail |", "|---|---|---|---|"]
    lines += [f"| {g} | {c} | {'pass' if k else '**fail**'} | {t} |" for g, c, k, t in checks]
    if d["events"]:
        lines += ["", "## Gaps in the recording", "",
                  "Time from the start of the recording; k: the samples inserted (+) or lost (-) that explain the step "
                  "of the tone's phase best, then the next best (residual in rad); silent: samples under half the "
                  "level.", "", "| t | step | k | next | silent |", "|---:|---:|---:|---:|---:|"]
        lines += [f"| {e[0]:.3f} s | {e[1]:+.3f} rad | {e[2]:+d} ({e[3]:.4f}) | {e[4]:+d} ({e[5]:.4f}) | {e[6]} |"
                  for e in d["events"][:50]]
    every, rows, nxt = max(10.0, d["secs"] / 30), [], 0.0
    for p in d["polls"]:
        if p["t"] >= nxt:
            rows.append(p)
            nxt = p["t"] + every - POLL_S / 2
    if rows:
        t0, f0 = d["status0"].get("to_pc", {}), d["status0"].get("from_pc", {})   # the counters run since the start

        def since(now, then, k):
            return now.get(k, 0) - then.get(k, 0)
        lines += ["", "## The radio's counters", "",
                  "Since the test began; played: the samples the computer played, received: those the radio took; "
                  "fill: the radio's buffer in its samples of 15.625 kHz; ppm: the computer's clock as the radio's "
                  "loop finds it.", "",
                  "| t | to PC: skips | from PC: received | played - received | dropped | missing | fill | ppm |",
                  "|---:|---:|---:|---:|---:|---:|---:|---:|"]
        for p in rows:
            fp, tp = p["from_pc"], p["to_pc"]
            got = since(fp, f0, "samples")
            lines.append(f"| {p['t']:.0f} s | {since(tp, t0, 'skips')} | {got} | {p['played'] - got} | "
                         f"{since(fp, f0, 'dropped')} | {since(fp, f0, 'missing')} | {fp.get('fill')} | "
                         f"{fp.get('clock_ppm')} |")
    lines += ["", "[results.json](results.json): every poll, the pieces of the recording and the gaps.", ""]
    (out / "report.md").write_text("\n".join(lines), encoding="utf-8", newline="\n")
    data = dict(d, checks=[dict(group=g, check=c, ok=k, detail=t) for g, c, k, t in checks])
    (out / "results.json").write_text(json.dumps(data, indent=1), encoding="utf-8", newline="\n")
    for g, c, k, t in checks:
        print(f"  {'pass' if k else 'FAIL'}  {g}: {c}: {t}")
    print(f"{ok} of {len(checks)} checks passed; report in {out}")
    return ok == len(checks)


def audio_selftest():
    """The gap search and the drift fit on made-up recordings: known gaps must be found where they are."""
    np = need_numpy()
    fs, rng = AUDIO_FS, np.random.default_rng(1)
    x = TONE_AMP * np.sin(2 * np.pi * TONE_TO_PC / fs * np.arange(int(20.5 * fs)) + 0.3)
    cuts = [(4.0, -48), (8.0, +48), (12.95, -768), (15.5, +3)]   # (s, samples inserted or lost): one at a seam
    parts, last, shift, want = [], 0, 0, []
    for s, k in cuts:
        at = int(s * fs)
        parts.append(x[last:at])
        last = at - k if k < 0 else at
        if k > 0:
            parts.append(np.zeros(k))
        want.append(((at + shift) / fs, k))
        shift += k
    parts.append(x[last:])
    y = np.round(np.concatenate(parts) + rng.uniform(-0.5, 0.5, sum(map(len, parts)))).astype("<i2")

    class Finished:   # a recording that is over, as Recorder gives it
        def have(self):
            return len(y)

        def take(self, a, b):
            return y[a:b].astype(float)

        def drop(self, a):
            pass

    g = GapSearch(chunk_s=6.0)
    g.feed(Finished(), final=True)
    fails = []
    if len(g.events) != len(want):
        fails.append(f"{len(g.events)} gaps found, {len(want)} made: {g.events}")
    for (t, k), e in zip(want, g.events):
        if abs(e[0] - t) > 0.005 or k not in (e[2], e[4]):
            fails.append(f"the gap at {t:.3f} s ({k:+d}) found at {e[0]:.3f} s as {e[2]:+d} or {e[4]:+d}")
    clean = np.round(TONE_AMP * np.sin(2 * np.pi * TONE_TO_PC / fs * np.arange(12 * fs))).astype(float)
    hz, db, ev = tone_gaps(clean)
    if ev or abs(hz - TONE_TO_PC) > 1e-4 or abs(db - TONE_DBFS) > 0.02:
        fails.append(f"a clean tone: {hz:.6f} Hz, {db:.3f} dBFS, {len(ev)} gaps")
    t = np.arange(0.0, 60.0, 2.0)
    for lost, name in ((0, "no loss"), (144, "three packets a poll")):
        dd = 40000 + rng.normal(0, 400, len(t)) + lost * np.arange(len(t))
        change, se = drift(t, dd)
        if (abs(change) > max(480, 3 * se)) != bool(lost):
            fails.append(f"the drift with {name}: {change:+.0f} ± {se:.0f} samples")
    for f in fails:
        print("FAIL", f)
    print(f"audio self-test: {len(cuts)} made-up gaps, a clean tone and two drifts: "
          f"{'passed' if not fails else f'{len(fails)} failed'}")
    return not fails


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("action", choices=["cmd", "shell", "check", "flash", "shot", "sstv", "audio"])
    ap.add_argument("command", nargs="?", help="for cmd: the command line; for flash: the .uf2 file; for shot: the "
                                               "PNG file (osw-screen.png); for sstv: get or put")
    ap.add_argument("more", nargs="*", help="for sstv get: the picture and the PNG file; for sstv put: the picture file "
                                            "and the mode")
    ap.add_argument("--wait", action="store_true", help="for shot: one at each press of the screenshot button")
    ap.add_argument("--port")
    ap.add_argument("--sim", help="path of osw_sim")
    ap.add_argument("--board", choices=["25w", "5w"], help="with --sim: which board (25w without it)")
    ap.add_argument("--bench", action="store_true", help="with --sim: the bench build")
    ap.add_argument("--out", help="report folder (default measurements/osw-check-<date> or osw-audio-<date>)")
    ap.add_argument("--minutes", type=float, default=1.0, help="for audio: how long (default 1)")
    ap.add_argument("--capture", help="for audio: the recording device, by part of its name (or an ALSA device)")
    ap.add_argument("--playback", help="for audio: the playback device, by part of its name (or an ALSA device)")
    ap.add_argument("--selftest", action="store_true", help="for audio: test the analysis on made-up recordings; for "
                                                              "sstv: a made-up picture to the radio and back")
    args = ap.parse_args()
    if args.more and args.action != "sstv":
        ap.error("too many arguments (a command with spaces goes into quotes)")
    if args.action == "audio" and args.selftest:
        sys.exit(0 if audio_selftest() else 1)
    if args.action == "audio" and args.sim:
        ap.error("audio needs a radio: the simulator has no sound card")
    if args.action == "flash":
        if not args.command:
            ap.error("flash needs a .uf2 file")
        flash(args.command, args.port)
        return
    try:
        con = connect(args)
        if args.action == "cmd":
            if not args.command:
                ap.error("cmd needs a command")
            print(json.dumps(con.cmd(args.command, check=False), indent=1))
        elif args.action == "shot":
            shot(con, args.command or "osw-screen.png", args.wait)
        elif args.action == "sstv" and args.selftest:
            if not sstv_selftest(con):
                sys.exit(1)
        elif args.action == "sstv":
            sstv(con, args.command, args.more, ap)
        elif args.action == "shell":
            print(f"connected to {con.link.name}; empty line ends")
            for line in iter(lambda: input("osw> "), ""):
                print(json.dumps(con.cmd(line, check=False), indent=1))
        elif args.action == "audio":
            out = pathlib.Path(args.out) if args.out else ROOT / "measurements" / \
                f"osw-audio-{datetime.datetime.now():%Y%m%d-%H%M}"
            if not audio(con, args, out):
                sys.exit(1)
        else:
            chk = Check(con)
            chk.run()
            out = pathlib.Path(args.out) if args.out else ROOT / "measurements" / \
                f"osw-check-{datetime.datetime.now():%Y%m%d-%H%M}"
            if not report(chk, con, out, args):
                sys.exit(1)
        con.link.close()
    except DeviceError as e:
        sys.exit(f"error: {e}")


if __name__ == "__main__":
    main()
