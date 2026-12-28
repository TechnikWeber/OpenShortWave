// The workshop (web/workshop): the checks of tools/osw.py check and the guided calibrations of the console's group
// cal (src/app/txcal.c), over Web Serial or on the simulator, with reports in the format of tools/osw.py.
// SPDX-License-Identifier: MIT
import {SerialLink, SimLink, Console, boardName, download, stamp, sleep} from '../lib/osw.js';

const $ = id => document.getElementById(id);
let con = null, link = null, busy = false;

function say(text, cls) {
  $('status').textContent = text;
  $('status').className = cls || '';
}

function print(text) {
  const o = $('out');
  o.textContent = (o.textContent + text + '\n').slice(-60000);
  o.scrollTop = o.scrollHeight;
}

const MONTHS = ['January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October',
  'November', 'December'];
const p2 = n => String(n).padStart(2, '0');
const dateText = d => `${p2(d.getDate())} ${MONTHS[d.getMonth()]} ${d.getFullYear()} ${p2(d.getHours())}:${p2(d.getMinutes())}`;
const hex2 = a => '0x' + a.toString(16).toUpperCase().padStart(2, '0');
const fx = (v, n) => (typeof v === 'number' ? v.toFixed(n) : String(v ?? '–'));

// Every command of the page goes into the log of the report, except the polls of a running routine.
const cmd = (line, opts = {}) => con.cmd(line, Object.assign({log: true}, opts));

// ---------------------------------------------------------------- connecting
async function connect(kind) {
  await disconnect();
  let l;
  try {
    say(kind === 'sim' ? 'Starting the simulator …' : 'Pick the radio\'s console …');
    l = kind === 'sim' ? await SimLink.start() : await SerialLink.pick();
  } catch (e) {
    say(e.name === 'NotFoundError' ? 'No port picked.' : 'Not connected: ' + e.message,
      e.name === 'NotFoundError' ? '' : 'bad');
    return;
  }
  const c = new Console(l);
  c.onText = t => print(t);
  c.logEvents = true;
  l.onClose = why => {
    if (con !== c) return;
    offline();
    say(`The connection ended (${why}). Connect again once the radio is back.`, 'bad');
  };
  try {
    say('Connecting …');
    const info = await c.start();
    con = c;
    link = l;
    c.events.add(ev => print('event ' + JSON.stringify(ev)));
    c.events.add(ev => {   // the 13.8 V came or went
      if (ev.event !== 'supply' || con !== c || !session.info) return;
      session.info.supply = ev.data.on;
      showInfo(session.info);
    });
    // the radio keeps no time when it is off: UTC from this computer, for FT8, the WSPR beacon and the clock
    await cmd(`time ${(Date.now() / 1000).toFixed(3)}`);
    if (l.kind === 'sim') {   // a fresh simulated radio, like a new board, has no stage fitted
      await cmd('set stages 15');
      print('the simulator: all four PA stages fitted (set stages 15)');
    }
    await cmd('events on');
    session.t = new Date();
    session.info = info;
    session.link = l.name;
    showInfo(info);
    session.before = (await cmd('cal show')).data;
    session.steps = [];
    session.saved = null;
    for (const id of ['check', 'cal', 'report']) $(id).classList.remove('off');
    $('btnOff').hidden = false;
    say(`Connected to ${l.name}.`, 'good');
  } catch (e) {
    say('Not connected: ' + e.message, 'bad');
    if (con === c) con = link = null;
    await c.close();
  }
}

function offline() {
  con = link = null;
  busy = false;
  for (const id of ['check', 'cal', 'report']) $(id).classList.add('off');
  $('btnOff').hidden = true;
  $('radio').hidden = true;
}

async function disconnect() {
  if (!con) return;
  const c = con;
  offline();
  await c.cmd('cal stop', {timeout: 1000, check: false}).catch(() => {});
  await c.cmd('tx arm off', {timeout: 1000, check: false}).catch(() => {});
  await c.cmd('events off', {timeout: 1000, check: false}).catch(() => {});
  await c.close();
  say('Disconnected.');
}

// Which board it is: by its ID (U203), in the settings, and whose limits count (firmware/osw/src/core/boards.h).
function boardText(info) {
  if (!info.board) return 'the 25 W board (this firmware knows no other)';
  const no = ': it does not transmit';
  if (info.board_read === 'none') return `the ${boardName(info.board)} by its settings, without a known board ID${no}`;
  const by = `the ${boardName(info.board_read)} by its ID`;
  if (info.board_set === 'none') return `${by}, not named in the settings yet${no}`;
  return info.board_set === info.board_read ? by : `${by}, but the settings say ${boardName(info.board_set)}${no}`;
}

async function setBoard() {   // the settings name the board that its ID says, as set board on the console
  const id = session.info.board_read;
  try {
    await cmd(`set board ${id}`);
    await cmd('set save');
    session.info = (await cmd('info')).data;
    showInfo(session.info);
    say(`The settings name the ${boardName(id)} now, with its usual powers.`, 'good');
  } catch (e) {
    say('Not set: ' + e.message, 'bad');
  }
}

function showInfo(info) {
  const rows = [['Firmware', `${info.firmware} ${info.git || ''}`], ['Built', info.built], ['Platform',
    `${info.platform}${info.bench ? ' (bench build)' : ''}`], ['Board', boardText(info)],
  ['Chip id', info.board_id], ['Settings', info.settings],
  ['Calibration', info.calibration], ['Self-test', info.post_fail ? `failed (0x${info.post_fail.toString(16)})` : 'passed'],
  ['Transmitting', info.transmit ? 'built in' : 'not in this build'], ['Through', link.name]];
  if (info.supply === false) rows.splice(4, 0, ['Supply', NO_SUPPLY]);
  const dl = $('info');
  dl.textContent = '';
  for (const [k, v] of rows) {
    const dt = document.createElement('dt'), dd = document.createElement('dd');
    dt.textContent = k;
    dd.textContent = v;
    dl.append(dt, dd);
  }
  const known = info.board && info.board_read !== 'none';
  $('btnBoard').hidden = !known || info.board_set === info.board_read;
  $('btnBoard').textContent = known ? `Yes, it is the ${boardName(info.board_read)}: set it up as that` : '';
  $('radio').hidden = false;
}

// The PC's USB runs the radio's computer, but neither its receiver, its display nor its transmitter (info: supply).
const NO_SUPPLY = 'this computer\'s USB alone: connect the radio\'s 13.8 V for the checks and the calibration';

// ---------------------------------------------------------------- 1 · the checks (tools/osw.py, class Check)
const BAND_FREQS = [3.6e6, 5.36e6, 7.1e6, 10.12e6, 14.2e6, 18.1e6, 21.2e6, 24.95e6, 27.185e6, 28.5e6, 29.6e6];
let checkRun = null;

async function runCheck() {
  if (!con || busy) return;
  if (session.info && session.info.supply === false) {
    say(`The radio runs on ${NO_SUPPLY}.`, 'bad');
    return;
  }
  busy = true;
  $('runCheck').disabled = true;
  $('checkSave').hidden = true;
  const results = [], data = {}, t = new Date(), log0 = con.log.length;
  const tb = $('checkTab').tBodies[0];
  tb.textContent = '';
  $('checkTab').hidden = false;
  const item = (group, check, ok, detail = '') => {
    results.push({group, check, ok: !!ok, detail});
    const tr = tb.insertRow();
    for (const v of [group, check, ok ? 'pass' : 'fail', detail]) tr.insertCell().textContent = v;
    tr.cells[2].className = ok ? 'good' : 'bad';
    $('checkSum').textContent = `${results.filter(r => r.ok).length} of ${results.length} passed so far …`;
  };
  try {
    const info = (await cmd('info')).data;
    data.info = info;
    const bench = !!info.bench;
    item('system', 'firmware answers', true, `${info.firmware} ${info.git || ''}`);
    item('system', 'clock 150 MHz', info.sys_hz === 150000000, `${info.sys_hz} Hz`);
    item('system', 'program below the settings', info.flash_used <= info.store_offset,
      `${Math.floor(info.flash_used / 1024)} kB`);

    const post = (await cmd('post')).data;
    data.post = post;
    for (const chk of post.checks)
      if (chk.result !== 'skip') item('self-test', chk.check, chk.result === 'pass', chk.detail || '');

    const scan = (await cmd('i2c scan bus=si')).data.found;
    item('si5351', 'answers on its bus at 0x60', scan.includes(0x60), scan.map(hex2).join(' '));
    if (!bench) {
      const main = (await cmd('i2c scan')).data.found;
      data.i2c_main = main;
      for (const [addr, name] of [[0x20, 'TCA9555'], [0x28, 'SC18IS606'], [0x46, 'PCM3060'], [0x48, 'ADS1115']])
        item('main bus', `${name} at ${hex2(addr)}`, main.includes(addr));
    }

    // the synthesizer across the receive range: every band locks, and the plan keeps its rules
    const tune = [];
    for (const f of BAND_FREQS) {
      const r = (await cmd(`freq ${f}`)).data;
      const s = (await cmd('si status')).data;
      const clk = s.clk0, lo = f + s.lo_offset_hz;
      const ok = s.locked && clk.ms % 2 === 0 && clk.vco_mhz >= 600 && clk.vco_mhz <= 875 &&
        Math.abs(clk.f_hz - 4 * lo) <= clk.step_hz;
      tune.push({f, bank: r.bank, band: r.band, ms: clk.ms, vco_mhz: clk.vco_mhz, step_hz: clk.step_hz,
        locked: s.locked, status: s.status});
      item('si5351', `${(f / 1e6).toFixed(3)} MHz locked, plan in range`, ok,
        `MS ${clk.ms}, VCO ${clk.vco_mhz.toFixed(1)} MHz, step ${clk.step_hz.toFixed(2)} Hz, bank ${r.bank}`);
    }
    data.tuning = tune;

    // tuning within a band keeps the divider (no PLL reset), and the sticky bits stay clear
    await cmd('freq 14.0M');
    const resets = (await cmd('si status')).data.pll_resets;
    for (let k = 0; k < 20; k++) await cmd(`freq ${14.0e6 + k * 17500}`);
    const s = (await cmd('si status')).data;
    item('si5351', '20 steps across 20 m without a PLL reset', s.pll_resets === resets,
      `resets ${resets} -> ${s.pll_resets}`);
    item('si5351', 'no loss of lock latched', s.sticky === 0, s.sticky_text);

    if (!bench) {
      const hk = (await cmd('hk read')).data;
      data.hk = hk;
      const v = (k, d) => (typeof hk[k] === 'number' ? hk[k] : d);
      item('sensors', 'supply 10.5-16 V', v('vin_v', 0) >= 10.5 && v('vin_v', 0) <= 16, `${v('vin_v', 0).toFixed(2)} V`);
      item('sensors', 'PA current at rest below 0.3 A', v('ipa_a', 9) < 0.3, `${v('ipa_a', 0).toFixed(3)} A`);
      item('sensors', 'V_ENV at rest below 0.5 V', v('venv_v', 9) < 0.5, `${v('venv_v', 0).toFixed(2)} V`);
      item('sensors', 'PA temperature plausible', v('pa_c', -99) > -10 && v('pa_c', -99) < 60, `${v('pa_c', 0).toFixed(1)} C`);
      item('sensors', 'detectors near zero without a carrier', Math.abs(hk.fwd_v) < 0.05 && Math.abs(hk.ref_v) < 0.05,
        `FWD ${hk.fwd_v.toFixed(3)} V, REF ${hk.ref_v.toFixed(3)} V`);
      const rt = await cmd('relay test', {timeout: 20000, check: false});
      data.relay_test = rt;
      for (const r of (rt.data && rt.data.relays) || []) item('relays', `${r.relay} reads back`, r.ok);
    }

    // the transmit protection: refusals as expected
    const tx = (await cmd('tx status')).data;
    item('transmit', 'outputs safe', !tx.out.drive && !tx.out.clk2 && tx.state === 'rx', `state ${tx.state}`);
    const r30 = (await cmd('tx check f=10.12M')).data;
    item('transmit', '30 m is receive only', !r30.allowed, r30.reason);

    // controls and CAT
    await cmd('freq 14.074M');
    let rep = (await cmd('cat send FA;')).data;
    item('cat', 'FA answers the dial', rep.reply === 'FA00014074000;', rep.reply);
    rep = (await cmd('cat send ID;')).data;
    item('cat', 'identifies as a TS-480', rep.reply === 'ID020;', rep.reply);
    await cmd('step 100');
    const before = (await cmd('freq')).data.rx_hz;
    const after = (await cmd('keys turn 5')).data.rx_hz;
    item('controls', 'five detents of 100 Hz', after - before === 500, `${before} -> ${after}`);
    await cmd('freq 14.074M');

    // the USB sound card: the board's console has it, the simulator not
    const usb = await cmd('usb status', {check: false});
    if (usb.ok) {
      const u = usb.data;
      data.usb = u;
      item('usb', 'sound card answers', true, `to the PC ${u.to_pc.streaming ? 'streaming' : 'idle'}, ` +
        `from the PC ${u.from_pc.streaming ? 'streaming' : 'idle'}`);
    }
    data.log = (await cmd('log show')).data;
  } catch (e) {
    item('page', 'the checks ran to the end', false, e.message);
  }
  const ok = results.filter(r => r.ok).length;
  $('checkSum').textContent = `${ok} of ${results.length} checks passed.`;
  $('checkSum').className = ok === results.length ? 'good' : 'bad';
  checkRun = {results, data, log: con ? con.log.slice(log0) : [], t, through: link ? link.name : ''};
  for (const e of document.querySelectorAll('.stampC')) e.textContent = stamp(t);
  $('checkSave').hidden = false;
  $('runCheck').disabled = false;
  busy = false;
}

function checkReport() {   // tools/osw.py, report()
  const {results, data, t, through} = checkRun, info = data.info || {};
  const ok = results.filter(r => r.ok).length;
  const lines = [`# OSW firmware check, ${dateText(t)}`, '',
    `Firmware ${info.firmware} (${info.git || ''}) on ${info.platform}, ${boardText(info)} ` +
    `(${info.board_id}), through ${through}. ` +
    'Run with the workshop page (web/workshop).', '',
    `**${ok} of ${results.length} checks passed.**`, '',
    '| Group | Check | Result | Detail |', '|---|---|---|---|'];
  for (const r of results) lines.push(`| ${r.group} | ${r.check} | ${r.ok ? 'pass' : '**fail**'} | ${r.detail} |`);
  if (data.tuning) {
    lines.push('', '## Synthesizer plans', '', '| f | band | bank | MS | VCO | step |', '|---:|---|---|---:|---:|---:|');
    for (const x of data.tuning)
      lines.push(`| ${(x.f / 1e6).toFixed(3)} MHz | ${x.band} | ${x.bank} | ${x.ms} | ${x.vco_mhz.toFixed(1)} MHz ` +
        `| ${x.step_hz.toFixed(2)} Hz |`);
  }
  lines.push('', '[results.json](results.json): every command and its answer.', '');
  return lines.join('\n');
}

// ---------------------------------------------------------------- 2 · the calibrations
const BANKS = ['80m', '40m', '20m', '10m'];
const STATIONS = [['WWV 5 MHz', 5000000], ['WWV 10 MHz', 10000000], ['WWV 15 MHz', 15000000],
  ['CHU 7.85 MHz', 7850000], ['RWM 9.996 MHz', 9996000], ['RWM 14.996 MHz', 14996000]];
const session = {t: null, info: null, link: '', before: null, after: null, steps: [], saved: null};
let calBand = '20m', running = null;

const polarText = d => [
  d.before && d.after ? `two tones: IMD3 ${d.before.imd3_dbc} → ${d.after.imd3_dbc} dBc, IMD5 ${d.before.imd5_dbc} → ` +
    `${d.after.imd5_dbc} dBc` : '',
  d.si_lat ? `Si5351 latency ${d.si_lat_before} → ${d.si_lat} PIO cycles (${d.delay_us} µs later)` : '',
  d.vtop ? `the stage: AM-PM ${d.ampm_deg}° over the supply, feedthrough ${d.feedthrough_db} dB` : '',
].filter(Boolean).join('\n');

const stageText = d => `${d.verdict || d.why || ''}\n${d.v_env ? `at ${d.v_env} V: ${d.a} A (as designed ${d.a_design}), ` +
  `${d.w} W (${d.w_design})` : ''}`.trim();
const sweepRows = d => (d.f_w_eta_db_swr_venv || []).map(([f, w, eta, db, swr, venv]) => ({f, w, eta, db, swr, venv}));
const sweepText = d => (d.verdict ? `verdict: ${d.verdict}` : '');

const STEPS = [
  {id: 'zero', title: 'Detectors at rest', tags: ['receive'],
    text: 'The zero of the forward and reflected power detectors, with nothing transmitting.',
    run: async () => Object.assign({state: 'done'}, (await cmd('cal zero')).data),
    show: d => `FWD ${d.fwd_zero_v} V, REF ${d.ref_zero_v} V`},
  {id: 'ipa', title: 'PA current sensor at rest', tags: ['receive'],
    text: 'The zero of the current sensor in the PA\'s supply, with nothing transmitting.',
    run: () => routine('cal ipa'), show: d => `offset ${d.ipa_offset_v} V (before ${d.before})`},
  {id: 'vin', title: 'Supply voltage', tags: ['receive', 'multimeter'],
    text: 'A multimeter on the supply input: type its reading, and the radio\'s voltage reading follows it.',
    input: {label: 'The multimeter reads', unit: 'V', ph: '13.80', need: true},
    run: v => routine(`cal vin ${v}`), show: d => `scale ${d.vin_gain} (before ${d.before}) for ${d.reference} V`},
  {id: 'freq', title: 'Crystal', tags: ['receive', 'antenna'],
    text: 'The radio tunes to a standard-frequency station in AM, measures its carrier for some seconds and sets the ' +
      'Si5351\'s crystal by it. Pick one you hear well, with an antenna on the socket. (The simulator has no such ' +
      'station: there the page puts a carrier on it.)',
    stations: true, run: hz => freqRoutine(hz),
    show: d => `crystal ${d.xtal_ppb_before} → ${d.xtal_ppb} ppb (the carrier ${d.error_hz} Hz off, ` +
      `phase ${d.phase_rms_deg}° rms)`},
  {id: 'stage', title: 'First power on the PA stage', tags: ['transmits 0.6–0.8 W, the 5 W board 0.15 W'], band: true,
    text: 'Is the band\'s transistor soldered well, and does its driver work? The stage gets 0.3 V, then 1.9 V, where ' +
      'nothing breaks: a short, an open joint or a network without a way out shows in its current and its power. ' +
      'Before the heat sink goes on is the best time.', run: () => routine('cal stage', true), show: stageText},
  {id: 'iqtap', title: 'Receiver I/Q balance', tags: ['transmits 1 W, the 5 W board 0.2 W'], band: true,
    text: 'The balance of the receiver\'s I and Q on the own carrier through the tap: it takes the mirror images of ' +
      'strong stations away.', run: () => routine('cal iqtap', true),
    show: d => `image ${d.image_raw_db} → ${d.image_new_db} dB (gain ${d.gain}, phase ${d.phase_deg}°)`},
  {id: 'smtap', title: 'S-meter', tags: ['transmits 2 W, the 5 W board 0.4 W'], band: true,
    text: 'The S-meter on the own carrier through the tap, which is a known attenuator.',
    run: () => routine('cal smtap', true),
    show: d => `correction ${d.smeter_db} dB (${d.fwd_w} W, ${d.rx_dbm} dBm at the receiver)`},
  {id: 'polar', title: 'Polar transmitter', tags: ['transmits at the band\'s power, about 3 s'], band: true,
    text: 'The stage\'s output over its supply, in magnitude and phase, from a carrier in steps, and the Si5351\'s ' +
      'latency from the distortion of two tones: the transmitter\'s linearity. The band keeps the result only if the ' +
      'distortion is not worse.', run: () => routine('cal polar', true), show: polarText},
  {id: 'sweep', title: 'Windings and the class E stage', tags: ['transmits at the band\'s power'], band: true,
    text: 'Power and efficiency at points across the band: a winding or a capacitor of the stage or the low-pass ' +
      'filter that is off shows as a low point. Run it again while tuning a stage.',
    input: {label: 'Points', unit: '(3–15)', ph: '7'},
    run: n => routine(`cal sweep${n ? ' n=' + n : ''}`, true), show: sweepText, table: sweepRows},
  {id: 'meters', title: 'Power and V_ENV against meters', tags: ['transmits a carrier, up to 60 s', 'wattmeter',
    'multimeter'], band: true, meters: true,
    text: 'A wattmeter between the radio and the dummy load, a multimeter on V_ENV (the stage\'s supply). The radio ' +
      'holds a carrier; type each meter\'s reading and take it. The page ends the carrier, or it ends after 60 s.'},
];

function buildCal() {
  const box = $('calBands');
  for (const b of BANKS) {
    const e = document.createElement('button');
    e.className = 'quiet';
    e.textContent = b.replace('m', ' m');
    e.dataset.v = b;
    e.setAttribute('aria-pressed', b === calBand);
    e.onclick = () => {
      calBand = b;
      for (const x of box.children) x.setAttribute('aria-pressed', x.dataset.v === b);
    };
    box.append(e);
  }
  const steps = $('steps');
  for (const s of STEPS) {
    const d = document.createElement('div');
    d.className = 'step';
    d.id = 'step-' + s.id;
    const head = document.createElement('div');
    head.className = 'head';
    const h = document.createElement('h3');
    h.textContent = s.title;
    head.append(h);
    for (const t of s.tags) {
      const g = document.createElement('span');
      g.className = 'tag' + (/transmits/.test(t) ? ' tx' : '');
      g.textContent = t;
      head.append(g);
    }
    if (s.band) {
      const g = document.createElement('span');
      g.className = 'tag';
      g.textContent = 'per band';
      head.append(g);
    }
    const p = document.createElement('p');
    p.textContent = s.text;
    const row = document.createElement('div');
    row.className = 'row';
    s.ui = {row, res: document.createElement('div'), prog: document.createElement('progress'),
      state: document.createElement('span')};
    s.ui.res.className = 'res';
    s.ui.prog.max = 100;
    s.ui.prog.hidden = true;
    s.ui.state.className = 'hint';
    if (s.meters) buildMeters(s, row);
    else buildRun(s, row);
    row.append(s.ui.prog, s.ui.state);
    d.append(head, p, row);
    if (s.ui.row2) d.append(s.ui.row2);
    d.append(s.ui.res);
    steps.append(d);
  }
  $('dummy').onchange = enableSteps;
  $('calStop').onclick = () => { if (con) cmd('cal stop', {check: false}).catch(() => {}); };
  $('calSave').onclick = async () => {
    try {
      await cmd('cal save');
      session.saved = new Date();
      $('calState').textContent = 'Kept in the flash.';
      $('calSave').disabled = true;
    } catch (e) {
      $('calState').textContent = 'Not kept: ' + e.message;
    }
  };
  enableSteps();
}

function buildRun(s, row) {
  if (s.input) {
    const l = document.createElement('label');
    l.textContent = s.input.label + ' ';
    s.ui.input = document.createElement('input');
    s.ui.input.type = 'text';
    s.ui.input.placeholder = s.input.ph;
    s.ui.input.inputMode = 'decimal';
    l.append(s.ui.input, ' ' + s.input.unit);
    row.append(l);
  }
  if (s.stations) {
    s.ui.select = document.createElement('select');
    for (const [name, hz] of STATIONS) s.ui.select.add(new Option(name, hz));
    s.ui.select.value = '10000000';
    row.append(s.ui.select);
  }
  s.ui.btn = document.createElement('button');
  s.ui.btn.textContent = 'Run';
  s.ui.btn.onclick = () => runStep(s);
  row.prepend(s.ui.btn);
}

function enableSteps() {
  const dummy = $('dummy').checked;
  for (const s of STEPS) {
    const tx = s.tags.some(t => /transmits/.test(t));
    const can = !running && (!tx || dummy);
    if (s.ui.btn) s.ui.btn.disabled = !can;
    if (s.ui.start) s.ui.start.disabled = !can || meterHold;
    s.ui.state.textContent = tx && !dummy && !running ? 'needs the dummy load' : s.ui.state.textContent.replace('needs the dummy load', '');
  }
  $('calStop').disabled = !running;
}

async function runStep(s) {
  if (!con || running || busy) return;
  let arg = '';
  if (s.input) {
    arg = s.ui.input.value.trim().replace(',', '.');
    if (s.input.need && !(parseFloat(arg) > 0)) {
      s.ui.state.textContent = 'type the reading first';
      return;
    }
    if (arg && !/^\d+(\.\d+)?$/.test(arg)) {
      s.ui.state.textContent = 'a number, please';
      return;
    }
  }
  if (s.stations) arg = s.ui.select.value;
  running = s;
  busy = true;
  enableSteps();
  s.ui.res.textContent = '';
  s.ui.res.className = 'res';
  const old = s.ui.res.nextSibling;
  if (old && old.tagName === 'TABLE') old.remove();
  s.ui.prog.hidden = false;
  s.ui.prog.value = 0;
  s.ui.state.textContent = 'starting …';
  const entry = {id: s.id, title: s.title, band: s.band ? calBand : '', t: new Date().toISOString()};
  try {
    if (s.band) await cmd(`band ${calBand}`);
    const d = await s.run(arg);
    entry.result = d;
    entry.ok = d.state === 'done';
    const said = entry.ok || (s.id === 'stage' && d.why) ? s.show(d) : (d.why || d.state);
    entry.text = said.replace(/\n/g, '; ');
    s.ui.res.textContent = entry.ok ? said : 'failed: ' + said;
    s.ui.res.className = 'res ' + (entry.ok ? 'good' : 'bad');
    if (entry.ok && s.table) showTable(s, s.table(d));
    if (entry.ok) $('calSave').disabled = false;
  } catch (e) {
    entry.ok = false;
    entry.text = e.message;
    s.ui.res.textContent = e.message;
    s.ui.res.className = 'res bad';
  }
  session.steps.push(entry);
  s.ui.prog.hidden = true;
  s.ui.state.textContent = entry.ok ? `done${s.band ? ' on ' + calBand.replace('m', ' m') : ''}` : '';
  running = null;
  busy = false;
  enableSteps();
}

// A routine of txcal.c: start it, follow cal status until it ends. One that transmits is armed around it (tx arm),
// as the console asks for every test transmission; it gives the heartbeat itself.
async function routine(line, tx) {
  if (tx) await cmd('tx arm on');
  try {
    await cmd(line);
    return await follow();
  } finally {
    if (tx) await cmd('tx arm off', {check: false}).catch(() => {});
  }
}

async function follow(until) {
  for (;;) {
    await sleep(250);
    const d = (await con.cmd('cal status')).data;   // not logged: the last one is in the report
    if (running) {
      running.ui.prog.value = d.percent || 0;
      running.ui.state.textContent = d.state === 'running' ? (d.step || 'running') : d.state;
    }
    if (d.state !== 'running' || (until && until(d))) return d;
  }
}

async function freqRoutine(hz) {   // as the self-test screen does: the dial on the station in AM, then the routine
  const sim = link && link.kind === 'sim';
  if (sim) await cmd(`sim carrier ${hz} dbm=-73`);   // the invented band has no standard station: a carrier there
  try {
    await cmd(`freq ${hz}`);
    await cmd('mode am');
    await sleep(600);   // the synthesizer and the receiver settle
    return await routine(`cal freq ${hz} apply`);
  } finally {
    if (sim) await cmd('sim carrier off', {check: false}).catch(() => {});
  }
}

function showTable(s, rows) {
  const t = document.createElement('table');
  t.innerHTML = '<thead><tr><th class=num>MHz<th class=num>W<th class=num>efficiency<th class=num>dB<th class=num>SWR' +
    '<th class=num>V_ENV</thead>';
  const tb = t.createTBody();
  for (const r of rows) {
    const tr = tb.insertRow();
    for (const v of [(r.f / 1e6).toFixed(4), fx(r.w, 2), fx(r.eta, 1) + ' %', fx(r.db, 2), fx(r.swr, 2), fx(r.venv, 2) + ' V']) {
      const c = tr.insertCell();
      c.className = 'num';
      c.textContent = v;
    }
    if (r.db < -2 || r.eta < 60) tr.className = 'bad';
  }
  s.ui.res.after(t);
}

// the meters: a carrier held, the wattmeter's and the multimeter's readings taken during it
let meterHold = false;

function buildMeters(s, row) {
  const mk = (label, unit, ph) => {
    const l = document.createElement('label');
    l.textContent = label + ' ';
    const i = document.createElement('input');
    i.type = 'text';
    i.placeholder = ph;
    i.inputMode = 'decimal';
    l.append(i, ' ' + unit);
    return [l, i];
  };
  const [lw, iw] = mk('Carrier', 'W', '10');
  s.ui.start = document.createElement('button');
  s.ui.start.textContent = 'Start the carrier';
  s.ui.end = document.createElement('button');
  s.ui.end.textContent = 'End the carrier';
  s.ui.end.className = 'quiet';
  s.ui.end.disabled = true;
  const [lp, ip] = mk('wattmeter', 'W', '10.0');
  const [lv, iv] = mk('V_ENV', 'V', '11.5');
  const tp = document.createElement('button'), tv = document.createElement('button');
  tp.textContent = 'Take';
  tv.textContent = 'Take';
  tp.className = tv.className = 'quiet';
  tp.disabled = tv.disabled = true;
  row.append(s.ui.start, lw, s.ui.end);
  const row2 = s.ui.row2 = document.createElement('div');   // buildCal puts it under the first row
  row2.className = 'row';
  row2.style.marginTop = '.4rem';
  row2.append(lp, tp, lv, tv);
  const setHold = on => {
    meterHold = on;
    s.ui.end.disabled = !on;
    tp.disabled = tv.disabled = !on;
    enableSteps();
  };
  s.ui.start.onclick = async () => {
    if (!con || running || busy) return;
    const w = iw.value.trim().replace(',', '.');
    if (w && !/^\d+(\.\d+)?$/.test(w)) return (s.ui.state.textContent = 'the carrier: a number of W');
    running = s;
    enableSteps();
    s.ui.res.textContent = '';
    let ended = '';
    try {
      await cmd(`band ${calBand}`);
      await cmd('tx arm on');
      await cmd(`cal hold${w ? ' w=' + w : ''}`);
      setHold(true);
      s.ui.state.textContent = 'the carrier is on: read the meters';
      const d = await follow(x => !meterHold);   // until it ends, or the page ends it
      ended = d.state !== 'running' ? (d.why ? 'the carrier ended: ' + d.why : 'the carrier ended after 60 s') : '';
    } catch (e) {
      s.ui.res.textContent = e.message;
      s.ui.res.className = 'res bad';
    } finally {
      await cmd('cal stop', {check: false}).catch(() => {});
      await cmd('tx arm off', {check: false}).catch(() => {});
      setHold(false);
      running = null;
      enableSteps();
      s.ui.state.textContent = ended || 'the carrier is off';
    }
  };
  s.ui.end.onclick = () => setHold(false);
  const take = async (what, input, unit) => {
    const v = input.value.trim().replace(',', '.');
    if (!(parseFloat(v) > 0)) return (s.ui.state.textContent = `type the ${what === 'pwr' ? 'wattmeter' : 'multimeter'}'s reading`);
    const entry = {id: 'meters-' + what, title: what === 'pwr' ? 'Power against a wattmeter' : 'V_ENV against a multimeter',
      band: calBand, t: new Date().toISOString()};
    try {
      await cmd(`cal ${what} ${v}`);
      let d;
      do {
        await sleep(250);
        d = (await con.cmd('cal status')).data;
      } while (d.measured === 'running' && d.state === 'running');
      entry.result = d;
      entry.ok = d.measured === 'done';
      const key = what === 'pwr' ? 'fwd_gain' : 'venv_gain';
      entry.text = entry.ok ? `${key} ${d[key]} (before ${d.before}) for ${d.reference} ${unit}` : (d.why || 'not measured');
      $('calSave').disabled = !entry.ok && $('calSave').disabled;
    } catch (e) {
      entry.ok = false;
      entry.text = e.message;
    }
    session.steps.push(entry);
    s.ui.res.textContent = (s.ui.res.textContent ? s.ui.res.textContent + '\n' : '') + `${entry.title}: ${entry.text}`;
    s.ui.res.className = 'res ' + (entry.ok ? 'good' : 'bad');
  };
  tp.onclick = () => take('pwr', ip, 'W');
  tv.onclick = () => take('venv', iv, 'V');
}

// ---------------------------------------------------------------- 3 · the report
function calTable(c) {
  if (!c) return [];
  const L = ['| Band | I/Q gain | I/Q phase | S-meter | measured | polar | Si5351 latency | top |',
    '|---|---:|---:|---:|---|---|---:|---:|'];
  for (let i = 0; i < BANKS.length; i++) {
    const p = (c.polar || [])[i] || {};
    const m = c.rx_cal ? c.rx_cal[i] : 0;
    L.push(`| ${BANKS[i]} | ${fx(c.rx_iq_gain && c.rx_iq_gain[i], 4)} | ${fx(c.rx_iq_phase && c.rx_iq_phase[i], 3)}° ` +
      `| ${fx(c.smeter_db && c.smeter_db[i], 2)} dB | ${[m & 1 ? 'I/Q' : '', m & 2 ? 'S-meter' : ''].filter(Boolean).join(', ') || '–'} ` +
      `| ${p.valid ? 'yes' : 'no'} | ${p.valid ? p.si_lat : '–'} | ${p.valid ? fx(p.vtop, 3) : '–'} |`);
  }
  L.push('', `Crystal ${c.xtal_ppb} ppb (${fx(c.xtal_hz, 1)} Hz); detectors at rest FWD ${c.fwd_zero_v} V, REF ` +
    `${c.ref_zero_v} V; V_ENV scale ${c.venv_gain}; stored: ${c.stored}.`);
  return L;
}

async function calReport() {
  if (con) session.after = (await cmd('cal show')).data;
  const info = session.info || {};
  const lines = [`# OSW calibration, ${dateText(session.t || new Date())}`, '',
    `Firmware ${info.firmware} (${info.git || ''}) on ${info.platform}, ${boardText(info)} ` +
    `(${info.board_id}), through ` +
    `${session.link}. Made with the workshop page (web/workshop).`, ''];
  if (!session.steps.length) lines.push('No routine was run.', '');
  else {
    lines.push('| Routine | Band | Result | Detail |', '|---|---|---|---|');
    for (const s of session.steps) lines.push(`| ${s.title} | ${s.band} | ${s.ok ? 'done' : '**failed**'} | ${s.text} |`);
    lines.push('');
  }
  lines.push(session.saved ? `Kept in the flash (cal save) at ${p2(session.saved.getHours())}:${p2(session.saved.getMinutes())}.`
    : 'Not kept in the flash: the results last until the radio restarts.');
  for (const s of session.steps.filter(x => x.ok && x.id === 'sweep')) {
    lines.push('', `## Sweep of ${s.band}`, '', '| f | W | efficiency | dB | SWR | V_ENV |', '|---:|---:|---:|---:|---:|---:|');
    for (const r of sweepRows(s.result))
      lines.push(`| ${(r.f / 1e6).toFixed(4)} MHz | ${fx(r.w, 2)} | ${fx(r.eta, 1)} % | ${fx(r.db, 2)} | ${fx(r.swr, 2)} | ${fx(r.venv, 2)} V |`);
  }
  lines.push('', '## The calibration before', '', ...calTable(session.before), '', '## The calibration after', '',
    ...calTable(session.after), '', '[results.json](results.json): every command and its answer.', '');
  return lines.join('\n');
}

// ---------------------------------------------------------------- wiring
$('btnRadio').onclick = () => connect('radio');
$('btnSim').onclick = () => connect('sim');
$('btnOff').onclick = () => disconnect();
$('btnBoard').onclick = () => setBoard();
$('runCheck').onclick = () => runCheck();
$('checkMd').onclick = () => download('report.md', checkReport(), 'text/markdown');
$('checkJson').onclick = () => download('results.json', JSON.stringify({results: checkRun.results, data: checkRun.data,
  log: checkRun.log}, null, 1), 'application/json');
$('calMd').onclick = async () => {
  for (const e of document.querySelectorAll('.stampK')) e.textContent = stamp(session.t || new Date());
  download('report.md', await calReport(), 'text/markdown');
};
$('calJson').onclick = () => download('results.json', JSON.stringify({session: {t: session.t, info: session.info,
  through: session.link, before: session.before, after: session.after, saved: session.saved, steps: session.steps},
log: con ? con.log : []}, null, 1), 'application/json');
for (const e of document.querySelectorAll('.stampK')) e.textContent = 'YYYYMMDD-HHMM';
if (!SerialLink.supported()) {
  $('unsupported').hidden = false;
  $('btnRadio').disabled = true;
}
buildCal();
