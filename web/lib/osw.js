// The console of an OSW transceiver for the pages in web/ (the front panel and the workshop): over Web Serial to
// the radio, or to the firmware compiled to WebAssembly (web/sim), so that a page can be tried without a radio.
// The protocol is that of tools/osw.py: after "json on" the radio answers every command with one line of JSON,
// {"cmd":..,"data":{..},"ok":true}, and reports events between the answers as {"event":..,"data":{..}}.
// SPDX-License-Identifier: MIT

export const PI_VID = 0x2e8a;   // Raspberry Pi: the radio uses the pico-sdk's ids until it has its own
const enc = new TextEncoder();

export const sleep = ms => new Promise(r => setTimeout(r, ms));
const hex4 = v => (v ?? 0).toString(16).padStart(4, '0');

export class DeviceError extends Error {
  constructor(message, reply) {
    super(message);
    this.reply = reply;
  }
}

// ---------------------------------------------------------------- the radio over Web Serial
export class SerialLink {
  static supported() {
    return 'serial' in navigator;
  }

  // The browser's port picker, Raspberry Pi devices only. The radio has two serial ports, its console and CAT;
  // Console.start tells them apart.
  static async pick() {
    return new SerialLink(await navigator.serial.requestPort({filters: [{usbVendorId: PI_VID}]}));
  }

  constructor(port) {
    this.port = port;
    this.kind = 'radio';
    this.onData = null;    // set by the Console
    this.onClose = null;   // the radio went away (unplugged, or a reset)
    this.closing = false;
  }

  get name() {
    const i = this.port.getInfo();
    return `the radio (USB ${hex4(i.usbVendorId)}:${hex4(i.usbProductId)})`;
  }

  async open() {
    await this.port.open({baudRate: 115200, bufferSize: 65536});
    await this.port.setSignals({dataTerminalReady: true, requestToSend: true});   // the firmware listens on DTR
    this.writer = this.port.writable.getWriter();
    this.done = this.pump();
  }

  async pump() {
    let why = 'the port closed';
    // A read error that is not fatal gives the port a new stream; a lost device leaves it without one.
    while (this.port.readable && !this.closing) {
      const reader = this.port.readable.getReader();
      this.reader = reader;
      try {
        for (;;) {
          const {value, done} = await reader.read();
          if (done) break;
          if (value && this.onData) this.onData(value);
        }
      } catch (e) {
        why = e.message;
      } finally {
        reader.releaseLock();
      }
    }
    if (!this.closing && this.onClose) this.onClose(why);
  }

  async write(text) {
    await this.writer.write(enc.encode(text));
  }

  async close() {
    this.closing = true;
    try { await this.reader?.cancel(); } catch (e) { /* gone already */ }
    try { await this.done; } catch (e) { /* the same */ }
    try { this.writer?.releaseLock(); } catch (e) { /* the same */ }
    try { await this.port.close(); } catch (e) { /* the same */ }
  }
}

// ---------------------------------------------------------------- the simulator
export const boardName = key => ({'25w': '25 W board', '5w': '5 W board'}[key] || 'no known board');

export class SimLink {
  // Loads the firmware compiled to WebAssembly (osw_web.js and osw_web.wasm, which the CI builds next to the
  // simulator's page) and lets its time run with the page's clock. It is the 25 W board, with ?board=5w in the page's
  // address the 5 W board.
  static async start(base = '../sim/') {
    if (typeof window.createOSW !== 'function') {
      await new Promise((resolve, reject) => {
        const s = document.createElement('script');
        s.src = base + 'osw_web.js';
        s.onload = resolve;
        s.onerror = () => reject(new Error('the simulator is not built here: the CI builds it for the project page'));
        document.head.append(s);
      });
    }
    const M = await window.createOSW({print: t => console.log(t), printErr: t => console.warn(t),
      locateFile: f => base + f});
    const board = new URLSearchParams(location.search).get('board') === '5w' ? '5w' : '25w';
    M._web_init(Date.now(), board === '5w' ? 2 : 1);   // firmware/osw/src/core/boards.h
    const l = new SimLink(M);
    l.board = board;
    return l;
  }

  constructor(M) {
    this.M = M;
    this.kind = 'sim';
    this.name = 'the simulator';
    this.onData = null;
    this.onClose = null;
    this.t = performance.now();
    this.timer = setInterval(() => this.step(), 10);
  }

  async open() {}

  step() {
    const now = performance.now();
    let ms = Math.floor(now - this.t);
    if (ms <= 0) return;
    if (ms > 200) {   // the page was hidden: the simulator does not catch up
      ms = 200;
      this.t = now;
    } else {
      this.t += ms;
    }
    this.M._web_step(ms);
    this.drain();
  }

  drain() {
    const n = this.M._web_out_len();
    if (!n) return;
    const p = this.M._web_out();
    const bytes = this.M.HEAPU8.slice(p, p + n);
    this.M._web_out_clear();
    if (this.onData) this.onData(bytes);
  }

  async write(text) {
    for (const line of text.split(/\r?\n/)) {
      if (!line) continue;
      const b = enc.encode(line).subarray(0, 200);   // CONS_LINE_MAX
      this.M.HEAPU8.set(b, this.M._web_line_buf());
      this.M._web_line(b.length);
      this.drain();
    }
  }

  // The simulator's loudspeaker: the samples since the last call (Float32Array, a view into its memory, valid until
  // the next call) at audioRate.
  get audioRate() {
    return this.M._web_audio_rate();
  }

  audioTake() {
    const n = this.M._web_audio_take();
    const p = this.M._web_audio_buf() >> 2;
    return this.M.HEAPF32.subarray(p, p + n);
  }

  async close() {
    clearInterval(this.timer);
  }
}

// ---------------------------------------------------------------- the console
export class Console {
  constructor(link) {
    this.link = link;
    this.dec = new TextDecoder();
    this.buf = '';
    this.raw = '';           // the first bytes, to recognise the CAT port
    this.queue = Promise.resolve();
    this.waiting = null;     // the command whose answer is due
    this.events = new Set(); // functions called with each event
    this.onText = null;      // lines that are not JSON (the greeting, a prompt)
    this.log = [];           // commands, answers and events, for a report (only those sent with log: true)
    link.onData = b => this.feed(b);
  }

  // Opens the link and switches the console to JSON. The radio's other port is CAT, which answers "?;".
  async start() {
    await this.link.open();
    await this.link.write('\r\n');
    await sleep(this.link.kind === 'sim' ? 0 : 150);
    try {
      await this.cmd('json on', {timeout: 2500});
    } catch (e) {
      if (this.raw.includes('?;'))
        throw new Error('this is the radio\'s CAT port. Pick the other port of the radio, its console.');
      throw new Error('no answer from an OSW console on this port. Does the radio run firmware/osw, and is no ' +
        'other program (a terminal, tools/osw.py, WSJT-X) holding this port?');
    }
    await this.cmd('echo off');
    this.info = (await this.cmd('info', {log: true})).data;
    return this.info;
  }

  feed(bytes) {
    const text = this.dec.decode(bytes, {stream: true});
    if (this.raw.length < 256) this.raw += text;
    this.buf += text;
    if (this.buf.length > (1 << 20)) this.buf = this.buf.slice(-65536);   // a line without an end: keep it bounded
    let i;
    while ((i = this.buf.indexOf('\n')) >= 0) {
      const ln = this.buf.slice(0, i).replace(/\r$/, '');
      this.buf = this.buf.slice(i + 1);
      this.line(ln);
    }
  }

  line(ln) {
    if (!ln.startsWith('{')) {
      if (ln.trim() && this.onText) this.onText(ln);
      return;
    }
    let rep;
    try {
      rep = JSON.parse(ln);
    } catch (e) {
      return;
    }
    if ('event' in rep) {
      if (this.logEvents) this.keep({event: rep});
      for (const f of this.events) f(rep);
      return;
    }
    const w = this.waiting;
    if (w && w.names.has(rep.cmd)) {
      this.waiting = null;
      clearTimeout(w.timer);
      if (w.log) this.keep({cmd: w.line, reply: rep});
      if (w.check && !rep.ok) w.reject(new DeviceError(`${w.line}: ${rep.error || 'failed'}`, rep));
      else w.resolve(rep);
    }
    // otherwise the late answer to a command that timed out
  }

  keep(entry) {
    entry.t = new Date().toISOString();
    this.log.push(entry);
    if (this.log.length > 20000) this.log.splice(0, 1000);
  }

  // One command and its answer. Commands go out one at a time, in order. check: an answer with ok false throws;
  // log: the command and its answer go into the log for the report.
  cmd(line, {timeout = 10000, check = true, log = false} = {}) {
    const run = () => new Promise((resolve, reject) => {
      const words = line.trim().split(/\s+/);
      const names = new Set([words[0], words.slice(0, 2).join('.')]);   // "freq", or "rx.status" for a group
      const w = {line, names, resolve, reject, check, log};
      w.timer = setTimeout(() => {
        if (this.waiting === w) this.waiting = null;
        reject(new DeviceError(`${line}: no answer (timeout)`));
      }, timeout);
      this.waiting = w;
      this.link.write(line + '\n').catch(e => {
        clearTimeout(w.timer);
        if (this.waiting === w) this.waiting = null;
        reject(new DeviceError(`${line}: ${e.message}`));
      });
    });
    const p = this.queue.then(run, run);
    this.queue = p.catch(() => {});
    return p;
  }

  async close() {
    await this.link.close();
  }
}

// ---------------------------------------------------------------- helpers
// 14074000 -> "14.074.000"
export function fmtHz(hz) {
  const s = String(Math.round(hz)).padStart(7, '0');
  return s.replace(/\B(?=(\d{3})+(?!\d))/g, '.');
}

// "14.074M", "7074k", "3600000" -> Hz, or NaN
export function parseHz(text) {
  const m = String(text).trim().replace(',', '.').match(/^(\d+(?:\.\d*)?)\s*([kKmM]?)(?:Hz)?$/);
  if (!m) return NaN;
  const v = parseFloat(m[1]) * ({k: 1e3, K: 1e3, m: 1e6, M: 1e6}[m[2]] || 1);
  return m[2] || v > 1e5 ? Math.round(v) : Math.round(v * 1e6);   // a bare "14.2" means MHz
}

// A file for the user to keep, made in the page.
export function download(name, text, type = 'text/plain') {
  const a = document.createElement('a');
  a.href = URL.createObjectURL(new Blob([text], {type: type + ';charset=utf-8'}));
  a.download = name;
  document.body.append(a);
  a.click();
  a.remove();
  setTimeout(() => URL.revokeObjectURL(a.href), 10000);
}

// 2026-12-24 09:15 -> "20261224-0915", as tools/osw.py names its report folders
export function stamp(d = new Date()) {
  const p = n => String(n).padStart(2, '0');
  return `${d.getFullYear()}${p(d.getMonth() + 1)}${p(d.getDate())}-${p(d.getHours())}${p(d.getMinutes())}`;
}

// The power limit of a band the radio transmits on (set pep80 ...), or null: a band it only receives
export function pepName(band) {
  return {'80m': 'pep80', '40m': 'pep40', '20m': 'pep20', '10m': 'pep10', '11m': 'pep11'}[band] || null;
}
