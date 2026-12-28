// The simulator of the web page (web/sim) without a browser: loads osw_web.js and osw_web.wasm as Emscripten built them
// and uses them as the page does: the clock, the mouse, the console, the frame, the sound. The radio tunes 20 m, hears
// its band and draws it; then a picture is painted with the mouse, sent in Robot 36, heard by the station Q1TV and
// received again, and the two pictures are compared on the display. Exits with 1 when something is wrong.
//   node firmware/osw/test/web_smoke.mjs <the folder with osw_web.js> [5w]
// SPDX-License-Identifier: MIT
import { readFileSync } from 'node:fs';
import { join } from 'node:path';
import vm from 'node:vm';

const dir = process.argv[2], five = process.argv[3] === '5w';
if (!dir) {
  console.error('usage: node web_smoke.mjs <folder with osw_web.js and osw_web.wasm> [5w]');
  process.exit(2);
}
const W = 480, H = 320, PIC_Y = 21;   // the display; the picture lies below the status line
globalThis.window ??= globalThis;     // it is built for the web only (-sENVIRONMENT=web) and fetches its other half
globalThis.fetch = async () => new Response(readFileSync(join(dir, 'osw_web.wasm')),
                                            { headers: { 'Content-Type': 'application/wasm' } });
vm.runInThisContext(readFileSync(join(dir, 'osw_web.js'), 'utf8') + '\n;globalThis.createOSW = createOSW;');
const M = await globalThis.createOSW({});

const dec = new TextDecoder(), enc = new TextEncoder(), t0 = Date.now();
let bad = 0, checks = 0, ms = 0, sound = 0, frame = null;

function check(ok, text) {
  checks++;
  if (!ok) bad++;
  console.log(`  ${ok ? 'ok  ' : 'FAIL'} ${text}`);
}

function run(n) {   // milliseconds, in the steps of a page at 50 frames a second
  for (; n > 0; n -= 20, ms += 20) {
    M._web_step(20);
    const k = M._web_audio_take();
    for (let i = 0, p = M._web_audio_buf() >> 2; i < k; i++) sound = Math.max(sound, Math.abs(M.HEAPF32[p + i]));
    const p = M._web_rgba();
    if (p) frame = M.HEAPU8.slice(p, p + W * H * 4);
  }
}

function say(line, wait = 200) {   // a console line; its answer as JSON
  M._web_out_clear();
  const b = enc.encode(line);
  M.HEAPU8.set(b, M._web_line_buf());
  M._web_line(b.length);
  run(20);
  const q = M._web_out(), text = dec.decode(M.HEAPU8.slice(q, q + M._web_out_len()));
  run(wait);
  const last = text.split('\n').filter(l => l.startsWith('{"cmd"')).pop();
  return last ? JSON.parse(last) : {};
}

function stroke(points) {   // the mouse, pressed
  for (const [x, y] of points) {
    M._web_touch(x, y, 1);
    run(20);
  }
  M._web_touch(...points.at(-1), 0);
  run(40);
}

function error(a, b, y0, y1) {   // the mean difference of the pictures on two frames, lines y0 to y1, of 255
  let e = 0;
  for (let y = PIC_Y + y0; y < PIC_Y + y1; y++)
    for (let x = 0; x < 320; x++)
      for (let c = 0; c < 3; c++) e += Math.abs(a[(y * W + x) * 4 + c] - b[(y * W + x) * 4 + c]);
  return e / (3 * 320 * (y1 - y0));
}

M._web_init(Date.now(), five ? 2 : 1);
run(300);
say('json on');
check(say('info').ok, `the firmware answers (${five ? '5 W' : '25 W'} board)`);
say('freq 14.2M', 2000);
check(frame && new Set(frame).size > 40, 'the receive screen is drawn');
check(sound > 0.001, 'there is sound');

for (const c of ['set callsign Q2OSW', 'set locator FN42', `set board ${five ? '5w' : '25w'}`, 'set stages 15',
                 'set sstv_mode 4', 'freq 14.23M', 'gui screen sstv', 'gui key 2', 'gui pick 1']) say(c, 300);
check(say('gui status').data?.view === 'paint', 'MENU, SSTV, PAINT, white');
stroke([[343, 91]]);   // red
stroke([[40, 60], [120, 200], [200, 60], [280, 200]]);
stroke([[343, 121]]);   // cyan
stroke([[40, 200], [280, 60]]);
say('gui key 4', 800);
const send = say('gui status').data;
check(send?.view === 'send' && send.text === 'ready' && send.button === 'START', `SEND: ${send?.text}, ${send?.power}`);
const mine = frame;
stroke([[400, 138]]);   // START
run(20000);
check(say('sstv status').data?.tx?.on_air, 'it is on the air');
run(18000);
check(say('sstv status').data?.tx?.sent === 1, 'and out');
let back;
for (let i = 0; i < 60; i++) {
  back = say('sstv status', 800).data;
  if (back?.state === 'complete') break;
}
check(back?.state === 'complete' && back.mode === 'robot36', `Q1TV sends it back: ${back?.state}, ${back?.snr_db} dB`);
const e = error(mine, frame, 16, 230), other = error(mine, frame, 0, 16);
check(e < 12, `the picture that came back is the one that was painted: off by ${e.toFixed(1)} of 255`);
check(other > e, `but with their callsign (${other.toFixed(1)})`);

console.log(`${checks} checks, ${bad} failed; ${(ms / 1000).toFixed(0)} s of the radio in ` +
            `${((Date.now() - t0) / 1000).toFixed(0)} s`);
process.exit(bad ? 1 : 0);
