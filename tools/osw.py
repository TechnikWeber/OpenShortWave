#!/usr/bin/env python3
"""Test program for the OSW transceiver firmware (firmware/osw) over its USB console.

  osw.py cmd "si status"          one command, the answer as JSON
  osw.py shell                    type commands, answers as JSON
  osw.py check                    the bring-up checks of milestone M0, with a report in measurements/
  osw.py flash FILE.uf2           boot loader over USB (1200 baud), copy the firmware, wait for it to answer
  osw.py shot [FILE.png]          a screenshot of the display (gui shot); --wait: one at each press of the button
                                  with the action screenshot, FILE-001.png, FILE-002.png, ... until Ctrl+C
  osw.py ... --sim PATH           against the console simulator osw_sim instead of a radio (--bench: bench build)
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
import subprocess
import sys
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

    def __init__(self, path, bench, gui=False):
        super().__init__()
        import queue
        import threading
        args = [path, "--quiet"] + (["--bench"] if bench else []) + (["--gui"] if gui else [])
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
        return Console(SimLink(args.sim, args.bench, gui=args.action == "shot"))
    return Console(SerialLink(args.port or find_port()))


# --------------------------------------------------------------------------
# the M0 checks
# --------------------------------------------------------------------------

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
        print(f"OSW {info['firmware']} on {info['platform']}, board {info['board_id']}")
        self.item("system", "firmware answers", True, info["firmware"] + " " + info.get("git", ""))
        self.item("system", "clock 150 MHz", info["sys_hz"] == 150_000_000, f"{info['sys_hz']} Hz")
        self.item("system", "program below the settings", info["flash_used"] <= info["store_offset"],
                  f"{info['flash_used'] // 1024} kB")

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
             f"Firmware {info.get('firmware')} ({info.get('git', '')}) on {info.get('platform')}, board "
             f"{info.get('board_id')}, through {con.link.name}. Run with `tools/osw.py check`.", "",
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
def shot_image(data):
    """Width, height and RGB bytes of the picture in a gui shot answer or a shot event (firmware/osw/src/gui/gui.c,
    gui_shot_band: bands of RGB565, the low byte first, in base64)."""
    if data.get("format") != "rgb565le":
        raise DeviceError(f"unknown picture format {data.get('format')!r}")
    w, h = data["w"], data["h"]
    rgb = bytearray(w * h * 3)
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
                v, o = px[2 * i] | px[2 * i + 1] << 8, (y * w + x) * 3
                rgb[o], rgb[o + 1], rgb[o + 2] = (v >> 11) * 255 // 31, (v >> 5 & 63) * 255 // 63, (v & 31) * 255 // 31
    return w, h, rgb


def png_write(path, w, h, rgb):
    def chunk(kind, d):
        return struct.pack(">I", len(d)) + kind + d + struct.pack(">I", zlib.crc32(kind + d) & 0xFFFFFFFF)
    rows = b"".join(b"\x00" + bytes(rgb[y * w * 3:(y + 1) * w * 3]) for y in range(h))
    pathlib.Path(path).write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0))
                                   + chunk(b"IDAT", zlib.compress(rows, 9)) + chunk(b"IEND", b""))


def save_shot(data, path):
    if "file" in data:   # the simulator without stream wrote the file itself
        print(f"the simulator wrote {data['file']}")
        return
    w, h, rgb = shot_image(data)
    colours = len({bytes(rgb[i:i + 3]) for i in range(0, len(rgb), 3 * 7)})
    if colours < 8:
        raise DeviceError(f"the picture is blank ({colours} colours)")
    png_write(path, w, h, rgb)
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


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("action", choices=["cmd", "shell", "check", "flash", "shot"])
    ap.add_argument("command", nargs="?", help="for cmd: the command line; for flash: the .uf2 file; for shot: the "
                                               "PNG file (osw-screen.png)")
    ap.add_argument("--wait", action="store_true", help="for shot: one at each press of the screenshot button")
    ap.add_argument("--port")
    ap.add_argument("--sim", help="path of osw_sim")
    ap.add_argument("--bench", action="store_true", help="with --sim: the bench build")
    ap.add_argument("--out", help="report folder (default measurements/osw-check-<date>)")
    args = ap.parse_args()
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
        elif args.action == "shell":
            print(f"connected to {con.link.name}; empty line ends")
            for line in iter(lambda: input("osw> "), ""):
                print(json.dumps(con.cmd(line, check=False), indent=1))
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
