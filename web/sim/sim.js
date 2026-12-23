// The page of the simulator: runs the firmware (osw_web.js and osw_web.wasm, built by the CI from firmware/osw
// with Emscripten), draws its display, and hands over mouse, wheel, keys and console lines.
// SPDX-License-Identifier: MIT
'use strict';

var simStart, simMissing;   // called by the script tag of osw_web.js

(() => {
  const W = 480, H = 320;
  const cv = document.getElementById('screen');
  const ctx = cv.getContext('2d');
  const img = ctx.createImageData(W, H);
  const out = document.getElementById('out');
  const cmd = document.getElementById('cmd');
  const status = document.getElementById('status');
  const dec = new TextDecoder(), enc = new TextEncoder();
  const history = [];
  let M = null, last = 0, acc = 0, wheel = 0, hpos = 0, synced = 0;

  function say(text, bad) {
    status.textContent = text;
    status.classList.toggle('bad', !!bad);
  }

  function print(text) {
    out.textContent = (out.textContent + text).slice(-30000);
    out.scrollTop = out.scrollHeight;
  }

  function frame(t) {
    const dt = last ? t - last : 16;
    if (dt > 200 || t - synced > 10000) {   // hidden for a while, or every 10 s: the radio's clock to the page's
      M._web_utc(Date.now());
      synced = t;
    }
    acc += Math.min(200, dt);
    last = t;
    const ms = Math.floor(acc);
    acc -= ms;
    if (ms > 0) M._web_step(ms);
    const p = M._web_rgba();
    if (p) {
      img.data.set(M.HEAPU8.subarray(p, p + W * H * 4));
      ctx.putImageData(img, 0, 0);
    }
    const n = M._web_out_len();
    if (n) {
      const q = M._web_out();
      print(dec.decode(M.HEAPU8.slice(q, q + n)));
      M._web_out_clear();
    }
    requestAnimationFrame(frame);
  }

  function send(line) {
    const b = enc.encode(line).subarray(0, 200);
    M.HEAPU8.set(b, M._web_line_buf());
    print('osw> ' + line + '\n');
    M._web_line(b.length);
  }

  function touch(e, down) {
    if (!M) return;
    const r = cv.getBoundingClientRect();
    M._web_touch(Math.round((e.clientX - r.left) * W / r.width), Math.round((e.clientY - r.top) * H / r.height), down);
  }

  cv.addEventListener('pointerdown', e => { cv.setPointerCapture(e.pointerId); touch(e, 1); });
  cv.addEventListener('pointermove', e => { if (e.buttons & 1) touch(e, 1); });
  cv.addEventListener('pointerup', e => touch(e, 0));
  cv.addEventListener('pointercancel', e => touch(e, 0));
  cv.addEventListener('wheel', e => {   // a notch of a mouse wheel is one detent of the knob
    e.preventDefault();
    if (!M) return;
    wheel -= e.deltaMode === 1 ? e.deltaY * 33 : e.deltaY;
    while (Math.abs(wheel) >= 50) {
      const d = Math.sign(wheel);
      M._web_wheel(d);
      wheel = Math.sign(wheel - 100 * d) === d ? wheel - 100 * d : 0;
    }
  }, { passive: false });

  document.addEventListener('keydown', e => {
    if (!M || e.target === cmd) return;
    const d = { ArrowUp: 1, ArrowRight: 1, ArrowDown: -1, ArrowLeft: -1, PageUp: 10, PageDown: -10 }[e.key];
    if (d) { e.preventDefault(); M._web_wheel(d); }
  });

  for (const b of document.querySelectorAll('button[data-btn]')) {
    const i = +b.dataset.btn;
    const set = down => { if (M) M._web_button(i, down); b.classList.toggle('down', !!down); };
    b.addEventListener('pointerdown', e => { b.setPointerCapture(e.pointerId); set(1); });
    b.addEventListener('pointerup', () => set(0));
    b.addEventListener('pointercancel', () => set(0));
  }

  cmd.addEventListener('keydown', e => {
    if (e.key === 'Enter' && M) {
      const line = cmd.value.trim();
      cmd.value = '';
      if (line) { history.push(line); hpos = history.length; send(line); }
    } else if (e.key === 'ArrowUp' && hpos > 0) {
      cmd.value = history[--hpos];
      e.preventDefault();
    } else if (e.key === 'ArrowDown') {
      hpos = Math.min(history.length, hpos + 1);
      cmd.value = history[hpos] || '';
      e.preventDefault();
    }
  });

  simMissing = () =>
    say('The simulator is not built here: the CI builds osw_web.js from firmware/osw for the project page.', true);

  simStart = () => {
    if (typeof WebAssembly !== 'object' || typeof createOSW !== 'function') return simMissing();
    createOSW({ print: t => console.log(t), printErr: t => console.warn(t) }).then(m => {
      M = m;
      M._web_init(Date.now());
      say('Running. Tap the keys at the bottom of the screen; tap or drag the spectrum to tune.');
      requestAnimationFrame(frame);
    }, err => say('The simulator did not start: ' + err, true));
  };
})();
