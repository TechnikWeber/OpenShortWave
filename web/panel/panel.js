// The front panel (web/panel): the radio's console over Web Serial, or the simulator; the radio's USB sound card
// through the browser's audio; the space bar as PTT. Transmitting goes through CAT (cat send TX;), so the radio's
// PTT watchdog ends a transmission when the page stops talking for a second, and its protection decides as for its
// own PTT.
// SPDX-License-Identifier: MIT
import {SerialLink, SimLink, Console, boardName, fmtHz, parseHz, pepName} from '../lib/osw.js';

const $ = id => document.getElementById(id);
const MODES = [['lsb', 'LSB'], ['usb', 'USB'], ['cw', 'CW'], ['cwr', 'CW-R'], ['am', 'AM'], ['fm', 'FM'],
  ['digu', 'DIG-U'], ['digl', 'DIG-L']];
const WIDTHS = {ssb: [1800, 2100, 2400, 2700, 3000, 3600], cw: [150, 250, 500, 800, 1200, 2400],
  am: [4000, 6000, 8000, 9000, 10000], fm: [8000, 10000, 12000, 15000]};   // rx_filter_widths, src/app/rx.c
const widths = m => WIDTHS[m === 'cw' || m === 'cwr' ? 'cw' : m === 'am' || m === 'fm' ? m : 'ssb'];
const S9 = -73;   // dBm (RX_S9_DBM); 6 dB an S unit below, the bar ends at S9+60

let con = null, link = null, timer = null, polling = false, tick = 0;
const st = {radio: null, rx: null, tx: null, band: null, pep: null, rated: 25, ptt: false, target: null, tuning: false,
  volDrag: false, ana: null, anaDrawn: -1, wspr: null};

function say(text, bad) {
  $('status').textContent = text;
  $('status').classList.toggle('bad', !!bad);
}

function print(text) {
  const o = $('out');
  o.textContent = (o.textContent + text + '\n').slice(-20000);
  o.scrollTop = o.scrollHeight;
}

const khz = hz => hz >= 1000 ? `${(hz / 1000).toFixed(hz % 1000 ? 1 : 0)} kHz` : `${hz} Hz`;
const modeLabel = (m, sam) => m === 'am' && sam ? 'SAM' : (MODES.find(x => x[0] === m) || [m, (m || '–').toUpperCase()])[1];

// ---------------------------------------------------------------- connecting
async function connect(kind) {
  await disconnect();
  let l;
  try {
    say(kind === 'sim' ? 'Starting the simulator …' : 'Pick the radio\'s port …');
    l = kind === 'sim' ? await SimLink.start() : await SerialLink.pick();
  } catch (e) {
    if (e.name === 'NotFoundError') say('No port picked.');
    else say('Not connected: ' + e.message, true);
    return;
  }
  const c = new Console(l);
  c.onText = t => print(t);
  l.onClose = why => lost(c, why);
  try {
    say('Connecting …');
    const info = await c.start();
    con = c;
    link = l;
    print(`connected to ${l.name}: OSW ${info.firmware} ${info.git || ''} on ${info.platform}`);
    // the radio keeps no time when it is off: UTC from this computer, for FT8, the WSPR beacon and the clock
    await c.cmd(`time ${(Date.now() / 1000).toFixed(3)}`);
    if (l.kind === 'sim') {   // a fresh simulated radio, like a new board: not told which it is, no stage fitted
      await c.cmd(`set board ${l.board}`);
      await c.cmd('set stages 15');
      print(`the simulator: the ${boardName(l.board)}, all four PA stages fitted ` +
        `(set board ${l.board}, set stages 15)`);
    }
    st.rated = info.rated_w || 25;   // the board's power: the scale of the meter, the end of the slider
    $('pwr').min = $('pwr').step = st.rated > 10 ? 1 : 0.5;
    $('pwr').max = st.rated;
    await c.cmd('events on');
    c.events.add(onEvent);
    buildBands((await c.cmd('band')).data.bands);
    await poll(true);
    $('rig').classList.remove('off');
    $('tools').classList.remove('off');
    $('btnOff').hidden = false;
    if (info.supply === false) say(NO_SUPPLY, true);
    else say(`Connected to ${l.name}, firmware ${info.firmware}` +
      (info.transmit ? '.' : ': this build does not transmit.'));
    audioKind();
    timer = setInterval(poll, 250);
  } catch (e) {
    say('Not connected: ' + e.message, true);
    if (con === c) con = link = null;
    await c.close();
  }
}

// The PC's USB runs the radio's computer, but neither its receiver, its display nor its transmitter (info: supply).
const NO_SUPPLY = 'The radio runs on this computer\'s USB alone: it receives and transmits once its 13.8 V are there.';

function offline(text, bad) {
  clearInterval(timer);
  timer = null;
  con = link = null;
  st.ptt = false;
  st.target = null;
  $('ptt').classList.remove('down');
  $('rig').classList.add('off');
  $('tools').classList.add('off');
  st.ana = st.wspr = null;
  st.anaDrawn = -1;
  $('btnOff').hidden = true;
  $('lamp').textContent = 'RX';
  $('lamp').classList.remove('tx');
  audioStop();
  say(text, bad);
}

async function disconnect() {
  if (!con) return;
  const c = con;
  await ptt(false);
  offline('Disconnected.');
  await c.cmd('events off', {timeout: 1000}).catch(() => {});
  await c.close();
}

function lost(c, why) {
  if (con !== c) return;
  offline(`The connection to the radio ended (${why}). Connect again once it is back.`, true);
}

// ---------------------------------------------------------------- reading the radio
async function poll(first) {
  if (!con || (polling && !first)) return;
  polling = true;
  const c = con;
  try {
    const s = (await c.cmd('status', {timeout: 3000})).data;
    showRadio(s.radio);
    showTx(s.tx, s.sensors);
    showRx((await c.cmd('rx status', {timeout: 3000})).data);
    if (st.band !== s.radio.band) await bandChanged(s.radio.band);
    if ((first || ++tick % 8 === 0) && s.tx.state === 'rx')
      showVerdict((await c.cmd('tx check src=cat', {timeout: 3000})).data, s.tx);
    if (first || st.ana === 'sweeping' || tick % 8 === 0) await pollAna(c);
    if (first || tick % 4 === 0) showWspr((await c.cmd('wspr status', {timeout: 3000})).data);
  } catch (e) {
    if (con === c) say(e.message, true);
  } finally {
    polling = false;
  }
}

// ---------------------------------------------------------------- the antenna analyser and the WSPR beacon
async function pollAna(c) {
  const s = (await c.cmd('ana status', {timeout: 3000})).data;
  const was = st.ana;
  st.ana = s.state;
  $('anaBtn').textContent = s.state === 'sweeping' ? 'Stop the sweep' : 'Sweep the band';
  $('anaBtn').classList.toggle('on', s.state === 'sweeping');
  $('anaState').textContent = s.state === 'idle' ? '' : s.state === 'sweeping' ? `${s.done} of ${s.n} points` :
    s.state === 'stopped' ? `stopped: ${s.why || ''}` : `${s.done} points`;
  if (s.state !== 'idle' && (s.done !== st.anaDrawn || s.state !== was)) {
    const p = (await c.cmd('ana points', {timeout: 3000})).data.points || [];
    drawAna(s, p);
    st.anaDrawn = s.done;
  }
}

function drawAna(s, pts) {
  const svg = $('anaPlot'), W = 600, H = 250, X0 = 44, X1 = 590, Y0 = 220, Y1 = 10, GT = 0.75;
  const ns = 'http://www.w3.org/2000/svg';
  const g = swr => Math.min(swr > 1 ? (swr - 1) / (swr + 1) : 0, GT);
  const y = swr => Y0 - g(swr) / GT * (Y0 - Y1);
  const span = Math.max(s.to_hz - s.from_hz, 1);
  const x = f => X0 + (f - s.from_hz) / span * (X1 - X0);
  const el = (name, attrs, text) => {
    const e = document.createElementNS(ns, name);
    for (const [k, v] of Object.entries(attrs)) e.setAttribute(k, v);
    if (text != null) e.textContent = text;
    svg.appendChild(e);
    return e;
  };
  svg.replaceChildren();
  svg.setAttribute('viewBox', `0 0 ${W} ${H}`);
  for (const v of [1, 1.5, 2, 3, 5]) {
    el('line', {x1: X0, x2: X1, y1: y(v), y2: y(v), stroke: v === 2 ? '#f5b13d' : '#2a3848',
      'stroke-dasharray': v === 1 ? '' : '3 3'});
    el('text', {x: X0 - 6, y: y(v) + 4, 'text-anchor': 'end'}, v.toFixed(v < 2 ? 1 : 0));
  }
  const mhz = f => (f / 1e6).toFixed(3);
  for (const [f, a] of [[s.from_hz, 'start'], [s.from_hz + span / 2, 'middle'], [s.to_hz, 'end']])
    el('text', {x: x(f), y: H - 8, 'text-anchor': a}, mhz(f));
  const ok = pts.filter(p => p.swr > 0);
  if (ok.length > 1)
    el('polyline', {points: ok.map(p => `${x(p.f_hz).toFixed(1)},${y(p.swr).toFixed(1)}`).join(' '),
      fill: 'none', stroke: '#38bdf8', 'stroke-width': 2});
  for (const p of ok) el('circle', {cx: x(p.f_hz), cy: y(p.swr), r: 2.5, fill: '#38bdf8'}).appendChild(
    Object.assign(document.createElementNS(ns, 'title'), {textContent: `${mhz(p.f_hz)} MHz: SWR ${p.swr} ` +
      `(at most ${p.swr_max}), ${p.fwd_w} W`}));
  if (s.swr2_mid_hz)
    el('line', {x1: x(s.swr2_mid_hz), x2: x(s.swr2_mid_hz), y1: Y1, y2: Y0, stroke: '#3ccf7a',
      'stroke-dasharray': '4 3'});
  const low = s.best_hz ? `The lowest reading ${s.best_swr} at ${mhz(s.best_hz)} MHz.` : '';
  $('anaRes').textContent = s.state === 'sweeping' ? 'Sweeping …' :
    !s.best_hz ? 'No reading: too little forward power.' :
    s.swr2_mid_hz ? `SWR below 2 from ${mhz(s.swr2_lo_hz)} to ${mhz(s.swr2_hi_hz)} MHz, the middle ` +
      `${mhz(s.swr2_mid_hz)} MHz (the antenna's resonance). ${low}` :
    s.best_swr >= 2 ? `SWR 2 or more over the whole sweep. ${low}` :
    s.swr2_lo_hz ? `SWR below 2 from ${mhz(s.swr2_lo_hz)} MHz to the top of the sweep. ${low}` :
    s.swr2_hi_hz ? `SWR below 2 up to ${mhz(s.swr2_hi_hz)} MHz. ${low}` :
      `SWR below 2 over the whole sweep. ${low}`;
}

async function anaClick() {
  if (!con) return;
  try {
    if (st.ana === 'sweeping') await con.cmd('ana stop');
    else {
      await con.cmd(`ana sweep n=${$('anaN').value}`);
      st.anaDrawn = -1;
      st.ana = 'sweeping';
    }
  } catch (e) {
    say(e.message, true);
  }
}

function showWspr(w) {
  st.wspr = w.state;
  $('wsprBtn').textContent = w.state === 'off' ? 'Start the beacon' : 'Stop the beacon';
  $('wsprBtn').classList.toggle('on', w.state !== 'off');
  const f = w.f_hz ? ` on ${fmtHz(w.f_hz)} Hz` : '';
  const t = s => s >= 3600 ? `${Math.floor(s / 3600)} h ${Math.floor(s / 60) % 60} min` :
    s >= 60 ? `${Math.floor(s / 60)} min ${s % 60} s` : `${s} s`;
  const next = w.next_s >= 0 ? `the next transmission in ${t(w.next_s)}` : 'no slot picked within 12 h';
  $('wsprState').textContent = w.state === 'sending' ? `sending${f}, symbol ${w.symbol} of 162` :
    w.state === 'waiting' ? `waiting${f}: ${next}, ${w.sent} sent` :
    `${w.callsign} ${w.locator} ${w.dbm} dBm` + (w.why ? ` · last stopped: ${w.why}` : '');
}

async function wsprClick() {
  if (!con) return;
  try {
    await con.cmd(st.wspr && st.wspr !== 'off' ? 'wspr stop' : 'wspr start');
    showWspr((await con.cmd('wspr status')).data);
  } catch (e) {
    say(e.message, true);
  }
}

function onEvent(ev) {
  const d = ev.data || {};
  // a sweep is a short transmission per point: the console says only when it ends (ana_end)
  if (st.ana === 'sweeping' && (ev.event === 'tx_start' || ev.event === 'tx_end' || ev.event === 'ana_point')) return;
  switch (ev.event) {
  case 'radio': showRadio(d); break;
  case 'tx_start': print(`transmitting (${d.source}) on ${fmtHz(d.f_hz)} Hz`); break;
  case 'tx_end': print(`transmission over after ${d.s} s: ${d.reason}`); break;
  case 'tx_trip': print(`the protection tripped: ${d.reason}`); say('The protection tripped: ' + d.reason, true); break;
  case 'tx_refused': print(`a transmission was refused: ${d.reason}`); break;
  case 'scan': print('scan: ' + JSON.stringify(d)); break;
  case 'supply':
    print(d.on ? `the 13.8 V are there (${d.vin_v} V)` : `the 13.8 V are gone (${d.vin_v} V)`);
    say(d.on ? 'The 13.8 V are there: the receiver runs.' : NO_SUPPLY, !d.on);
    break;
  case 'ana_end': print(`the sweep is ${d.state}: ${d.points} points${d.why ? ', ' + d.why : ''}`); break;
  case 'wspr': print(`the WSPR beacon stopped: ${d.why || ''}`); break;
  default: break;
  }
}

function showRadio(r) {
  if (!r) return;
  const R = st.radio = Object.assign(st.radio || {}, r);
  R.dial = R.rx_hz - (R.rit_hz || 0);   // RIT moves the receiver only
  if (st.target == null) drawFreq(R.dial);
  $('vfo').textContent = (R.vfo || 'a').toUpperCase();
  $('mode').textContent = modeLabel(R.mode, st.rx && st.rx.sam);
  $('band').textContent = R.channel ? `11 m, channel ${R.channel}`
    : !R.band || R.band === 'none' ? 'general coverage' : R.band.replace('m', ' m');
  $('rit').textContent = R.rit_hz ? `RIT ${R.rit_hz > 0 ? '+' : ''}${R.rit_hz} Hz` : '';
  $('split').textContent = R.split ? 'split' : '';
  $('txf').textContent = R.split ? `transmits on ${fmtHz(R.tx_hz)} Hz` : '';
  for (const b of $('modes').children) b.setAttribute('aria-pressed', b.dataset.v === R.mode);
  for (const b of $('bands').children) b.setAttribute('aria-pressed', b.dataset.v === R.band);
  $('vfoA').setAttribute('aria-pressed', R.vfo !== 'b');
  $('vfoB').setAttribute('aria-pressed', R.vfo === 'b');
  $('splitB').setAttribute('aria-pressed', !!R.split);
  if (R.step_hz && document.activeElement !== $('step')) setSelect($('step'), R.step_hz, khz(R.step_hz));
  buildFilters(R.mode);
}

function drawFreq(hz) {
  const s = fmtHz(hz), step = st.radio ? st.radio.step_hz : 0;
  const f = $('freq');
  f.textContent = '';
  let p = s.replace(/\./g, '').length;
  for (const ch of s) {
    const e = document.createElement('span');
    e.textContent = ch;
    if (ch !== '.') {
      e.dataset.p = --p;
      if (10 ** p === step) e.className = 'step';
    }
    f.append(e);
  }
  const u = document.createElement('span');
  u.className = 'unit';
  u.textContent = 'Hz';
  f.append(u);
}

function showRx(rx) {
  st.rx = rx;
  const dbm = rx.s_dbm, tx = st.tx && st.tx.state !== 'rx';   // the receiver is off the antenna while it transmits
  const x = dbm <= S9 ? (dbm - (S9 - 54)) / 54 * 0.6 : 0.6 + (dbm - S9) / 60 * 0.4;
  $('mS').style.width = tx ? '0%' : `${Math.max(0, Math.min(1, x)) * 100}%`;
  $('vS').textContent = tx ? '–' : `${rx.s_meter} ${dbm > -200 ? Math.round(dbm) + ' dBm' : ''}`;
  $('filt').textContent = khz(rx.filter_hz);
  $('mode').textContent = modeLabel(rx.mode, rx.sam);
  if (document.activeElement !== $('agc')) $('agc').value = rx.agc;
  if (document.activeElement !== $('nr')) $('nr').value = String(rx.nr);
  $('nb').setAttribute('aria-pressed', !!rx.nb);
  $('anf').setAttribute('aria-pressed', !!rx.anf);
  $('sam').setAttribute('aria-pressed', !!rx.sam);
  $('sam').disabled = rx.mode !== 'am';
  $('anf').disabled = rx.mode === 'cw' || rx.mode === 'cwr';
  if (document.activeElement !== $('sql'))
    setSelect($('sql'), rx.sql_dbm === 'off' ? 'off' : Math.round(rx.sql_dbm), `${Math.round(rx.sql_dbm)} dBm`);
  if (!st.volDrag) $('vol').value = rx.vol;
  $('mute').setAttribute('aria-pressed', !!rx.mute);
  for (const b of $('filters').children) b.setAttribute('aria-pressed', +b.dataset.v === rx.filter_hz);
}

function showTx(tx, sensors) {
  st.tx = tx;
  const on = tx.state !== 'rx', m = tx.chain || {};
  $('lamp').textContent = on ? 'TX' : 'RX';
  $('lamp').classList.toggle('tx', on);
  for (const e of document.querySelectorAll('.txm')) e.classList.toggle('dim', !on);
  for (const e of document.querySelectorAll('.rxm')) e.classList.toggle('dim', on);
  const bar = (id, x) => { $(id).style.width = `${Math.max(0, Math.min(1, x)) * 100}%`; };
  const enough = on && m.fwd_w > Math.max(st.rated / 50, 0.25);   // the coupler needs so much to tell an SWR
  bar('mP', on ? m.fwd_w / st.rated : 0);
  $('vP').textContent = on ? `${m.fwd_w.toFixed(1)} W` : '–';
  bar('mR', enough ? (m.swr - 1) / 2 : 0);
  $('vR').textContent = enough ? m.swr.toFixed(2) : '–';
  const comp = m.comp_db > 0.05;
  $('nA').textContent = comp ? 'COMP' : 'ALC';
  bar('mA', on ? (comp ? m.comp_db / 20 : m.alc_db / 12) : 0);
  $('vA').textContent = on ? `${(comp ? m.comp_db : m.alc_db).toFixed(1)} dB` : '–';
  const s = sensors || {};
  $('sens').textContent = [s.vin_v != null ? `${s.vin_v.toFixed(1)} V` : '', s.pa_c != null ? `PA ${s.pa_c.toFixed(0)} °C` : '']
    .filter(Boolean).join(' · ');
  if (st.txWas && !on) tick = 7;   // the verdict again at the next poll
  st.txWas = on;
  if (on) {
    $('verdict').textContent = `Transmitting (${tx.source})` + (tx.limit ? `, limited by: ${tx.limit}` : '') +
      `. Junction ${tx.tj_c.toFixed(0)} °C.`;
    $('verdict').classList.remove('bad');
  } else if (tx.fault && tx.fault !== 'none') {
    $('verdict').textContent = `A fault is latched: ${tx.fault}. The console's tx clear acknowledges it.`;
    $('verdict').classList.add('bad');
  }
  if (!on && st.ptt && st.pttSince && performance.now() - st.pttSince > 1500) {
    // PTT is held, yet the radio does not transmit: it ended the transmission (the timeout, the protection)
    st.pttSince = performance.now();
    say(`The radio is not transmitting: ${tx.last}.`, true);
  }
}

function showVerdict(c, tx) {
  if (tx && tx.fault && tx.fault !== 'none') return;
  const v = $('verdict');
  v.classList.toggle('bad', !c.allowed);
  v.textContent = c.allowed ? 'A transmission would be allowed here.' : `No transmission here: ${c.reason}.`;
}

async function bandChanged(band) {
  st.band = band;
  const name = pepName(band);
  $('pwr').disabled = !name;
  if (!name) {
    $('pwrV').textContent = 'receive only';
    return;
  }
  const v = (await con.cmd(`set ${name}`)).data[name];
  st.pep = v;
  $('pwr').value = v;   // the slider takes its nearest step
  $('pwrV').textContent = `${v} W on ${band.replace('m', ' m')}`;
}

// ---------------------------------------------------------------- controls
function setSelect(sel, value, label) {
  const v = String(value);
  if (![...sel.options].some(o => o.value === v)) sel.add(new Option(label, v));
  sel.value = v;
}

async function act(line, then) {
  if (!con) return null;
  try {
    const r = await con.cmd(line);
    if (then) then(r.data);
    return r.data;
  } catch (e) {
    say(e.message, true);
    return null;
  }
}

function buildBands(bands) {
  const box = $('bands');
  box.textContent = '';
  for (const b of bands) {
    const e = document.createElement('button');
    e.textContent = b.replace('m', ' m');
    e.dataset.v = b;
    e.onclick = () => act(`band ${b}`, showRadio);
    box.append(e);
  }
}

function buildModes() {
  for (const [v, label] of MODES) {
    const e = document.createElement('button');
    e.textContent = label;
    e.dataset.v = v;
    e.onclick = () => act(`mode ${v}`, () => poll(true));
    $('modes').append(e);
  }
}

let filtersFor = null;
function buildFilters(mode) {
  const list = widths(mode);
  if (filtersFor === list) return;
  filtersFor = list;
  const box = $('filters');
  box.textContent = '';
  for (const w of list) {
    const e = document.createElement('button');
    e.textContent = khz(w);
    e.dataset.v = w;
    e.onclick = () => act(`rx filter ${w}`, showRx);
    box.append(e);
  }
}

function tuneBy(d, step) {
  if (!st.radio) return;
  step = step || st.radio.step_hz || 100;
  st.target = Math.max(0, (st.target ?? st.radio.dial) + d * step);
  drawFreq(st.target);
  sendTune();
}

async function sendTune() {   // one command at a time; the last turn wins
  if (st.tuning) return;
  st.tuning = true;
  try {
    while (st.target != null && con) {
      const f = st.target;
      const r = await con.cmd(`freq ${f}`, {check: false});
      if (st.target === f) st.target = null;
      if (!r.ok) {
        st.target = null;
        say(r.error, true);
      }
      showRadio(r.data && r.data.rx_hz ? r.data : null);
    }
  } catch (e) {
    st.target = null;
    say(e.message, true);
  } finally {
    st.tuning = false;
    if (st.radio) drawFreq(st.radio.dial);
  }
}

function wire() {
  buildModes();
  $('btnRadio').onclick = () => connect('radio');
  $('btnSim').onclick = () => connect('sim');
  $('btnOff').onclick = () => disconnect();

  const f = $('freq');
  let wheel = 0;
  f.addEventListener('wheel', e => {   // a notch of a mouse wheel is one step; over a digit, that digit's step
    e.preventDefault();
    const p = e.target.dataset && e.target.dataset.p;
    wheel -= e.deltaMode === 1 ? e.deltaY * 33 : e.deltaY;
    while (Math.abs(wheel) >= 50) {
      const d = Math.sign(wheel);
      tuneBy(d, p != null ? 10 ** +p : 0);
      wheel = Math.sign(wheel - 100 * d) === d ? wheel - 100 * d : 0;
    }
  }, {passive: false});
  f.addEventListener('click', e => {
    const p = e.target.dataset && e.target.dataset.p;
    if (p != null) act(`step ${10 ** +p}`, d => { if (st.radio) { st.radio.step_hz = d.step_hz; drawFreq(st.radio.dial); } });
  });
  f.addEventListener('keydown', e => {
    const d = {ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 10, PageDown: -10}[e.key];
    if (d) {
      e.preventDefault();
      tuneBy(d);
    }
  });
  $('fin').addEventListener('keydown', e => {
    if (e.key !== 'Enter') return;
    const hz = parseHz(e.target.value);
    if (!(hz > 0)) return say('A frequency such as 7.074M, 14200k or 3600000.', true);
    e.target.value = '';
    act(`freq ${hz}`, showRadio);
  });
  $('step').onchange = e => act(`step ${e.target.value}`, () => poll(true));
  $('vfoA').onclick = () => act('vfo a', showRadio);
  $('anaBtn').onclick = anaClick;
  $('wsprBtn').onclick = wsprClick;
  $('vfoB').onclick = () => act('vfo b', showRadio);
  $('vfoSwap').onclick = () => act('vfo swap', showRadio);
  $('vfoEq').onclick = () => act('vfo equal', showRadio);
  $('splitB').onclick = () => act(`split ${st.radio && st.radio.split ? 'off' : 'on'}`, () => poll(true));
  $('ritIn').addEventListener('keydown', e => {
    if (e.key !== 'Enter') return;
    const v = parseInt(e.target.value, 10);
    if (!Number.isFinite(v) || Math.abs(v) > 9999) return say('RIT: a number of Hz within ±9999.', true);
    act(`rit ${v}`, () => poll(true));
  });
  $('ritOff').onclick = () => { $('ritIn').value = ''; act('rit off', () => poll(true)); };
  $('agc').onchange = e => act(`rx agc ${e.target.value}`, showRx);
  $('nr').onchange = e => act(`rx nr ${e.target.value}`, showRx);
  for (const id of ['nb', 'anf', 'sam', 'mute'])
    $(id).onclick = () => act(`rx ${id} ${$(id).getAttribute('aria-pressed') === 'true' ? 'off' : 'on'}`,
      d => { showRx(d); if (st.radio) showRadio({}); });
  $('sql').onchange = e => act(`rx sql ${e.target.value}`, showRx);
  $('vol').addEventListener('pointerdown', () => { st.volDrag = true; });
  $('vol').addEventListener('change', e => { st.volDrag = false; act(`rx vol ${e.target.value}`, showRx); });
  $('pwr').addEventListener('input', e => { $('pwrV').textContent = `${e.target.value} W`; });
  $('pwr').addEventListener('change', async e => {
    const band = st.band, name = pepName(band);
    if (!name) return;
    const d = await act(`set ${name} ${e.target.value}`);
    st.band = null;   // read back at the next poll
    if (d) say(`The power limit of ${band.replace('m', ' m')} is ${d[name]} W now (set save keeps it).`);
  });

  // PTT: the button, the space bar; the page losing the focus ends it
  const b = $('ptt');
  b.addEventListener('pointerdown', e => { b.setPointerCapture(e.pointerId); ptt(true); });
  for (const ev of ['pointerup', 'pointercancel', 'lostpointercapture']) b.addEventListener(ev, () => ptt(false));
  const typing = t => t && t.matches && t.matches('input[type=text], select, textarea');
  document.addEventListener('keydown', e => {
    if (e.code !== 'Space' || typing(e.target)) return;
    e.preventDefault();
    if (!e.repeat) ptt(true);
  });
  document.addEventListener('keyup', e => {
    if (e.code !== 'Space' || typing(e.target)) return;
    e.preventDefault();
    ptt(false);
  });
  window.addEventListener('blur', () => ptt(false));
  document.addEventListener('visibilitychange', () => { if (document.hidden) ptt(false); });

  // the console
  const hist = [];
  let hpos = 0;
  $('cmd').addEventListener('keydown', async e => {
    if (e.key === 'ArrowUp' && hpos > 0) {
      e.target.value = hist[--hpos];
      e.preventDefault();
      return;
    }
    if (e.key === 'ArrowDown') {
      hpos = Math.min(hist.length, hpos + 1);
      e.target.value = hist[hpos] || '';
      e.preventDefault();
      return;
    }
    if (e.key !== 'Enter' || !con) return;
    const line = e.target.value.trim();
    e.target.value = '';
    if (!line) return;
    hist.push(line);
    hpos = hist.length;
    print('osw> ' + line);
    if (/^(json|echo)\b/.test(line)) return print('the page needs the console in JSON; not sent');
    try {
      const r = await con.cmd(line, {check: false, timeout: 20000});
      print(r.ok ? JSON.stringify(r.data) : 'error: ' + (r.error || 'failed'));
    } catch (err) {
      print(err.message);
    }
  });
  wireAudio();
}

// ---------------------------------------------------------------- PTT
async function ptt(on) {
  if (on === st.ptt || (on && !con)) return;
  st.ptt = on;
  st.pttSince = on ? performance.now() : 0;
  $('ptt').classList.toggle('down', on);
  $('ptt').setAttribute('aria-pressed', on);
  audioPtt(on);
  if (!con) return;
  const c = con;
  if (on) {
    if (link.kind === 'sim') await c.cmd('sim mic 1000 db=-12').catch(() => {});
    const r = await c.cmd('cat send TX;').catch(() => null);
    if ((!r || r.data.reply === '?;') && st.ptt) {   // refused: say why
      const chk = await c.cmd('tx check src=cat').catch(() => null);
      say('Not transmitting: ' + (chk ? chk.data.reason : 'no answer') + '.', true);
      await ptt(false);
    }
  } else {
    await c.cmd('cat send RX;').catch(() => {});
    if (link && link.kind === 'sim') await c.cmd('sim mic off').catch(() => {});
  }
}

// ---------------------------------------------------------------- audio
const au = {on: false, rx: null, tx: null, sim: null};

function audioKind() {
  const sim = link && link.kind === 'sim';
  $('audioRadio').hidden = sim;
  $('audioSim').hidden = !sim;
  $('audioBtn').disabled = false;
}

function audioSay(text, bad) {
  $('audioState').textContent = text;
  $('audioState').classList.toggle('bad', !!bad);
}

function stopChain(ch) {
  if (!ch) return;
  if (ch.stream) for (const t of ch.stream.getTracks()) t.stop();
  ch.ctx.close().catch(() => {});
}

function audioStop() {
  stopChain(au.rx);
  stopChain(au.tx);
  stopChain(au.sim);
  au.rx = au.tx = au.sim = null;
  au.on = false;
  $('audioBtn').textContent = 'Start the audio';
  audioSay('');
}

function fill(sel, devs, pick, none) {
  const old = sel.value;
  sel.textContent = '';
  if (none) sel.add(new Option(none, ''));
  for (const d of devs) sel.add(new Option(d.label || d.deviceId, d.deviceId));
  const keep = old && devs.some(d => d.deviceId === old);
  const best = devs.find(pick);
  sel.value = keep ? old : best ? best.deviceId : (none ? '' : (devs[0] || {}).deviceId || '');
}

async function devices() {
  const all = await navigator.mediaDevices.enumerateDevices();
  const ins = all.filter(d => d.kind === 'audioinput'), outs = all.filter(d => d.kind === 'audiooutput');
  const osw = d => /OSW/i.test(d.label), pc = d => !osw(d);
  fill($('rxIn'), ins.filter(d => d.deviceId !== 'default' && d.deviceId !== 'communications'), osw, '(the radio not found)');
  fill($('txOut'), outs.filter(d => d.deviceId !== 'default' && d.deviceId !== 'communications'), osw, '(the radio not found)');
  fill($('txIn'), ins.filter(pc), d => d.deviceId === 'default');
  fill($('rxOut'), outs.filter(pc), d => d.deviceId === 'default');
  return ins.some(osw) && outs.some(osw);
}

async function chain(inId, outId, gain, opts) {
  const stream = await navigator.mediaDevices.getUserMedia({audio: Object.assign({deviceId: {exact: inId},
    echoCancellation: false, noiseSuppression: false, autoGainControl: false}, opts || {})});
  const ctx = new AudioContext({latencyHint: 'interactive'});
  if (ctx.setSinkId) await ctx.setSinkId(outId === 'default' ? '' : outId);
  const src = ctx.createMediaStreamSource(stream), g = ctx.createGain(), an = ctx.createAnalyser();
  an.fftSize = 1024;
  g.gain.value = gain;
  src.connect(an);
  src.connect(g).connect(ctx.destination);
  return {ctx, stream, gain: g, an, buf: new Float32Array(an.fftSize)};
}

async function audioStart() {
  if (link && link.kind === 'sim') return simAudioStart();
  if (!navigator.mediaDevices || !navigator.mediaDevices.getUserMedia) return audioSay('This browser has no audio input.', true);
  try {   // the permission first: the devices have names only after it
    const s = await navigator.mediaDevices.getUserMedia({audio: true});
    for (const t of s.getTracks()) t.stop();
  } catch (e) {
    return audioSay('No access to the audio devices: ' + e.message, true);
  }
  const found = await devices();
  await audioRestart();
  if (!found) audioSay('The radio\'s sound card was not found: is the radio plugged in? Pick it by hand if it has another name.', true);
}

async function audioRestart() {
  stopChain(au.rx);
  stopChain(au.tx);
  au.rx = au.tx = null;
  au.on = true;
  $('audioBtn').textContent = 'Stop the audio';
  const vol = $('pcVol').value / 100;
  try {
    if ($('rxIn').value) au.rx = await chain($('rxIn').value, $('rxOut').value, st.ptt ? 0 : vol);
    if ($('txIn').value && $('txOut').value) au.tx = await chain($('txIn').value, $('txOut').value, st.ptt ? 1 : 0);
    audioSay(au.rx && au.tx ? 'The receiver plays here; the microphone goes to the radio while PTT is held.'
      : au.rx ? 'The receiver plays here; no way to the radio\'s transmit audio picked.' : 'No receiver picked.',
      !(au.rx && au.tx));
  } catch (e) {
    audioSay('The audio did not start: ' + e.message, true);
  }
}

function audioPtt(on) {   // the microphone to the radio while PTT is held; the receiver quiet meanwhile
  const t = c => c.ctx.currentTime;
  if (au.tx) au.tx.gain.gain.setTargetAtTime(on ? 1 : 0, t(au.tx), 0.005);
  if (au.rx) au.rx.gain.gain.setTargetAtTime(on ? 0 : $('pcVol').value / 100, t(au.rx), 0.005);
  if (au.sim) au.sim.gain.gain.setTargetAtTime(on ? 0 : $('simVol').value / 100, t(au.sim), 0.005);
}

function simAudioStart() {
  const rate = link.audioRate;
  let ctx;
  try {   // at the simulator's own rate: the browser resamples once
    ctx = new AudioContext({sampleRate: rate});
  } catch (e) {
    ctx = new AudioContext();
  }
  const g = ctx.createGain();
  g.gain.value = $('simVol').value / 100;
  g.connect(ctx.destination);
  link.audioTake();   // what piled up before
  au.sim = {ctx, gain: g, at: 0, rate, level: 0};
  au.on = true;
  $('audioBtn').textContent = 'Stop the audio';
  audioSay('The simulator\'s receiver plays here.');
}

function simAudioPump() {   // each frame's samples right after the last ones, 0.12 s ahead (as web/sim does)
  const a = au.sim, x = link.audioTake(), n = x.length;
  if (!n || a.ctx.state !== 'running') return;
  let e = 0;
  for (let i = 0; i < n; i++) e += x[i] * x[i];
  a.level = Math.sqrt(e / n);
  const buf = a.ctx.createBuffer(1, n, a.rate);
  buf.copyToChannel(x, 0);
  const src = a.ctx.createBufferSource();
  src.buffer = buf;
  src.connect(a.gain);
  const now = a.ctx.currentTime;
  if (a.at < now + 0.03 || a.at > now + 0.5) a.at = now + 0.12;
  src.start(a.at);
  a.at += n / a.rate;
}

function rms(ch) {
  if (!ch) return 0;
  ch.an.getFloatTimeDomainData(ch.buf);
  let e = 0;
  for (const v of ch.buf) e += v * v;
  return Math.sqrt(e / ch.buf.length);
}

function levelBar(id, r) {   // -60..0 dBFS
  const db = r > 0 ? 20 * Math.log10(r) : -100;
  $(id).style.width = `${Math.max(0, Math.min(1, (db + 60) / 60)) * 100}%`;
}

function frame() {
  if (au.sim && link && link.kind === 'sim') simAudioPump();
  levelBar('lvRx', au.sim ? au.sim.level : rms(au.rx));
  levelBar('lvTx', rms(au.tx));
  requestAnimationFrame(frame);
}

function wireAudio() {
  $('audioBtn').disabled = true;
  $('audioBtn').onclick = () => (au.on ? audioStop() : audioStart());
  for (const id of ['rxIn', 'rxOut', 'txIn', 'txOut']) $(id).onchange = () => { if (au.on) audioRestart(); };
  $('pcVol').oninput = () => { if (au.rx && !st.ptt) au.rx.gain.gain.value = $('pcVol').value / 100; };
  $('simVol').oninput = () => { if (au.sim && !st.ptt) au.sim.gain.gain.value = $('simVol').value / 100; };
  requestAnimationFrame(frame);
}

if (!SerialLink.supported()) {
  $('unsupported').hidden = false;
  $('btnRadio').disabled = true;
}
wire();
