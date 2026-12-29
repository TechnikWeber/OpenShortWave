// The 3D viewer of the two OpenShortWave boards. models/25w/models.json and models/5w/models.json list the objects that
// hardware/tools/schgen/export3d.py exports from KiCad, one GLB file each (gzip compressed), all in the frame of the
// board: x to the right, y up from its bottom, z towards its front edge, in metres.
// A board is shown "light", as it is first built, or "full", with every part, and on request in its printed case or one
// half of it: an object with "build": "full" belongs to the full board alone, one with "case" to that half of the case.
// The display object also gives the corners of its active area and the screens of the firmware, which the viewer lays
// onto it. A new object or screen is an entry in models.json; nothing changes here.
// The address says what is shown, so that a link leads there: ?board=5w (25w without it), &build=light (full), &case
// (the case; case=bottom or case=lid a half of it), &screen=ft8 (receive; off: a dark display), &lang=de.

import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';

const query = new URLSearchParams(location.search);
const DE = (query.get('lang') || navigator.language || '').toLowerCase().startsWith('de');
const NAME = DE ? 'de' : 'en';                          // of the objects and the screens in models.json
const BOARDS = { '25w': '25 W', '5w': '5 W' };
const BUILDS = { full: 'Full', light: 'Light' };
const HALVES = ['bottom', 'lid'];
const TEXT = DE ? {
  views: { slanted: 'Schräg', top: 'Oben', front: 'Vorn' }, view: 'Ansicht', canvas: '3D-Ansicht der Platine',
  board: 'Platine', page: (name) => `OpenShortWave in 3D: ${name}`,
  about: { full: 'Full: alle Teile bestückt.',
           light25w: 'Light: der erste Aufbau, ohne 80 und 40 m, Lautsprecher, internes Mikrofon und Zubehörbuchse.',
           light5w: 'Light: der erste Aufbau, ohne Lautsprecher, internes Mikrofon und Zubehörbuchse.' },
  case: { all: 'Gehäuse', bottom: 'Unterteil', lid: 'Deckel' }, screen: 'Bildschirm', off: 'Aus',
  hint: 'Ziehen dreht, Spreizen oder das Mausrad zoomt, zwei Finger oder die rechte Maustaste verschieben.',
  loading: (name, pct) => `Lade ${name} … ${pct} %`, start: 'Lade …',
  webgl: 'Dieser Browser kann keine 3D-Grafik zeigen (WebGL 2 fehlt).',
  failed: (what, error) => `${what} ließ sich nicht laden: ${error}`,
  source: (commit, date) => `Stand ${date}, Commit ${commit}`,
} : {
  views: { slanted: 'Slanted', top: 'Top', front: 'Front' }, view: 'View', canvas: '3D view of the board',
  board: 'Board', page: (name) => `OpenShortWave in 3D: ${name}`,
  about: { full: 'Full: every part fitted.',
           light25w: 'Light: the first build, without 80 and 40 m, loudspeaker, internal microphone, accessory port.',
           light5w: 'Light: the first build, without loudspeaker, internal microphone and accessory port.' },
  case: { all: 'Case', bottom: 'Bottom', lid: 'Lid' }, screen: 'Screen', off: 'Off',
  hint: 'Drag to turn, pinch or scroll to zoom, drag with two fingers or the right button to move.',
  loading: (name, pct) => `Loading ${name} … ${pct} %`, start: 'Loading …',
  webgl: 'This browser cannot show 3D graphics (no WebGL 2).',
  failed: (what, error) => `Could not load ${what}: ${error}`,
  source: (commit, date) => `As of ${date}, commit ${commit}`,
};
// directions from the centre of the objects to the camera: from the front left as the picture in the README, from
// above with the back edge at the top, and straight onto the front edge
const VIEWS = {
  slanted: new THREE.Vector3(-0.30, 0.50, 0.81),
  top: new THREE.Vector3(0, 1, 1e-4),
  front: new THREE.Vector3(0, 0, 1),
};
const REPO = 'https://github.com/TechnikWeber/OpenShortWave';

const half = query.get('case');                         // null without the case, '' with the whole one
const state = {                                         // what is shown: the address, then the buttons
  board: Object.hasOwn(BOARDS, query.get('board')) ? query.get('board') : '25w',
  build: Object.hasOwn(BUILDS, query.get('build')) ? query.get('build') : 'full',
  bottom: half !== null && half !== 'lid', lid: half !== null && half !== 'bottom',
  screen: query.get('screen'),                          // null: the first one
};

const $ = (id) => document.getElementById(id);
const status = $('status');
const say = (text, bad = false) => { status.textContent = text; status.classList.toggle('bad', bad); };

function button(text, pressed, click) {
  const b = document.createElement('button');
  b.textContent = text;
  b.setAttribute('aria-pressed', pressed);
  b.addEventListener('click', click);
  return b;
}

document.documentElement.lang = NAME;
$('hint').textContent = TEXT.hint;
$('view').setAttribute('aria-label', TEXT.canvas);
$('boards').setAttribute('aria-label', TEXT.board);
$('views').setAttribute('aria-label', TEXT.view);
$('case').setAttribute('aria-label', TEXT.case.all);
$('screens').setAttribute('aria-label', TEXT.screen);
say(TEXT.start);

// ------------------------------------------------------------------------------------------------------- the scene
let renderer;
try {
  renderer = new THREE.WebGLRenderer({ canvas: $('view'), antialias: true, alpha: true });
} catch (e) {
  say(TEXT.webgl, true);
  throw e;
}
renderer.setPixelRatio(Math.min(window.devicePixelRatio, 2));
renderer.toneMapping = THREE.NeutralToneMapping;

const scene = new THREE.Scene();
scene.environment = new THREE.PMREMGenerator(renderer).fromScene(new RoomEnvironment(), 0.04).texture;
scene.environmentIntensity = 0.9;
const sun = new THREE.DirectionalLight(0xffffff, 1.2);
sun.position.set(-0.4, 1, 0.6);
scene.add(sun);

const camera = new THREE.PerspectiveCamera(35, 1, 0.001, 10);
const controls = new OrbitControls(camera, renderer.domElement);
controls.enableDamping = true;
controls.dampingFactor = 0.12;
controls.screenSpacePanning = true;

let dirty = true;
let tween = null;

// the part of the window that the panel leaves free, beside it or below it, whichever shows a board larger
function room() {
  const w = renderer.domElement.clientWidth, h = renderer.domElement.clientHeight;
  const p = $('panel').getBoundingClientRect(), foot = $('foot').getBoundingClientRect();
  const beside = { x: p.right, y: 0, w: w - p.right, h };
  const below = { x: 0, y: p.bottom, w, h: foot.top - p.bottom };
  const size = (r) => Math.min(r.w, 1.7 * r.h);
  const r = size(beside) > size(below) ? beside : below;
  return size(r) > 150 ? r : { x: 0, y: 0, w, h };
}

function resize() {                      // the picture fills the window, its middle lies in the middle of the free part
  const w = renderer.domElement.clientWidth, h = renderer.domElement.clientHeight, r = room();
  renderer.setSize(w, h, false);
  camera.aspect = w / h;
  camera.setViewOffset(w, h, w / 2 - (r.x + r.w / 2), h / 2 - (r.y + r.h / 2), w, h);
  dirty = true;
}

renderer.setAnimationLoop((now) => {
  if (tween) {
    const t = Math.min(1, (now - tween.start) / tween.time);
    const s = t < 0.5 ? 4 * t * t * t : 1 - (-2 * t + 2) ** 3 / 2;
    camera.position.lerpVectors(tween.from, tween.to, s);
    controls.target.lerpVectors(tween.fromTarget, tween.toTarget, s);
    if (t === 1) tween = null;
    dirty = true;
  }
  if (controls.update() || dirty) {
    renderer.render(scene, camera);
    dirty = false;
  }
});

// ------------------------------------------------------------------------------------------------------- the views
let shown = null;                        // the board that is shown, an entry of boards
let view = 'slanted';                    // null: the user has turned it

function bounds() {
  const box = new THREE.Box3();
  for (const o of shown?.objects ?? []) if (o.group?.visible) box.expandByObject(o.group);
  return box;
}

// the camera on the given side of the visible objects, just far enough away to show all of them in the free part
function frame(direction) {
  const box = bounds();
  if (box.isEmpty()) return null;
  const centre = box.getCenter(new THREE.Vector3());
  const basis = new THREE.Matrix4().lookAt(direction, new THREE.Vector3(), camera.up);
  const right = new THREE.Vector3(), up = new THREE.Vector3(), back = new THREE.Vector3();
  basis.extractBasis(right, up, back);
  const r = room(), scale = Math.tan(THREE.MathUtils.degToRad(camera.fov / 2)) / renderer.domElement.clientHeight;
  const tanV = scale * r.h, tanH = scale * r.w;
  let distance = 0;
  for (let i = 0; i < 8; i++) {
    const corner = new THREE.Vector3(i & 1 ? box.max.x : box.min.x, i & 2 ? box.max.y : box.min.y,
                                     i & 4 ? box.max.z : box.min.z).sub(centre);
    const depth = corner.dot(back);
    distance = Math.max(distance, depth + Math.abs(corner.dot(right)) / tanH, depth + Math.abs(corner.dot(up)) / tanV);
  }
  const size = box.getSize(new THREE.Vector3()).length();
  camera.near = size / 200;
  camera.far = size * 20;
  camera.updateProjectionMatrix();
  controls.minDistance = size * 0.05;
  controls.maxDistance = size * 5;
  return { target: centre, position: centre.clone().addScaledVector(back, distance * 1.08) };
}

function look(name, animate = true) {
  view = name;
  for (const b of $('views').children) b.setAttribute('aria-pressed', b.dataset.view === name);
  const f = name && frame(VIEWS[name]);
  if (!f) return;
  if (animate) {
    tween = { start: performance.now(), time: 600, from: camera.position.clone(), to: f.position,
              fromTarget: controls.target.clone(), toTarget: f.target };
  } else {
    camera.position.copy(f.position);
    controls.target.copy(f.target);
    dirty = true;
  }
}
for (const name of Object.keys(VIEWS)) {
  const b = button(TEXT.views[name], name === view, () => look(name));
  b.dataset.view = name;
  $('views').append(b);
}
controls.addEventListener('start', () => {        // the user turns the view: no button applies any more
  tween = null;
  look(null);
});
const watcher = new ResizeObserver(() => {
  resize();
  if (view) look(view, false);
});
for (const e of [renderer.domElement, $('panel')]) watcher.observe(e);
resize();

// ----------------------------------------------------------------------------------------------------- the objects
// the file as bytes; export3d.py compresses it with gzip, which the browser undoes here unless the server already did
async function fetchModel(url, size, progress) {
  const response = await fetch(url);
  if (!response.ok) throw new Error(`HTTP ${response.status}`);
  const reader = response.body.getReader();
  const chunks = [];
  let got = 0;
  for (;;) {
    const { done, value } = await reader.read();
    if (done) break;
    chunks.push(value);
    got += value.length;
    if (size) progress(Math.min(1, got / size));
  }
  let blob = new Blob(chunks);
  const magic = new Uint8Array(await blob.slice(0, 2).arrayBuffer());
  if (magic[0] === 0x1f && magic[1] === 0x8b) {
    blob = await new Response(blob.stream().pipeThrough(new DecompressionStream('gzip'))).blob();
  }
  return blob.arrayBuffer();
}

const wanted = (o) => (!o.build || o.build === state.build) && (!o.case || state[o.case]);

const loader = new GLTFLoader();
function load(o) {
  o.loading ??= (async () => {
    const progress = (part) => {
      if (o.board === shown) say(TEXT.loading(o[NAME], Math.round(100 * part)));
    };
    const bytes = await fetchModel(`${o.board.path}/${o.file}?v=${o.board.version}`, o.bytes, progress);
    const gltf = await loader.parseAsync(bytes, '');
    o.group = gltf.scene;
    o.group.visible = wanted(o);
    o.board.root.add(o.group);
    if (o.screen) addScreen(o);
    dirty = true;
  })().catch((e) => {
    o.loading = null;                                   // the next try loads it again
    if (o.board === shown) say(TEXT.failed(o.file, e.message), true);
    throw e;
  });
  return o.loading;
}

// ------------------------------------------------------------------------------------------------------ the screen
// a rectangle just above the glass of the display with a screen of the firmware; it glows by itself, so the lights of
// the scene do not change it
const textures = new Map();
const nameOf = (image) => image.file.replace(/^.*\/|\.\w+$/g, '');      // ui/ft8.png: ft8

function addScreen(o) {
  const [bl, br, fr, fl] = o.screen.corners;            // back left, back right, front right, front left
  const lift = 0.00003;                                 // 0.03 mm above the glass
  const pos = [fl, fr, br, bl].flatMap(([x, y, z]) => [x, y + lift, z]);
  const geometry = new THREE.BufferGeometry();
  geometry.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  geometry.setAttribute('uv', new THREE.Float32BufferAttribute([0, 0, 1, 0, 1, 1, 0, 1], 2));   // the top at the back
  geometry.setIndex([0, 1, 2, 0, 2, 3]);
  o.board.glass = new THREE.Mesh(geometry, new THREE.MeshBasicMaterial({ toneMapped: false, side: THREE.DoubleSide }));
  o.board.glass.visible = false;
  o.group.add(o.board.glass);
  showScreen();
}

// the screen of the state on the display of the board that is shown
async function showScreen() {
  const b = shown, images = b?.screens;
  if (!images) return;
  const image = state.screen === 'off' ? null : images.find((i) => nameOf(i) === state.screen) ?? images[0];
  const name = image ? nameOf(image) : 'off';
  for (const c of $('screens').querySelectorAll('button')) {
    c.setAttribute('aria-pressed', c.dataset.screen === name);
    if (c.dataset.screen === name) c.scrollIntoView({ block: 'nearest', inline: 'center' });    // on a phone, in its line
  }
  if (!b.glass) return;                                 // the display is not loaded yet
  if (!image) {                                         // off: the dark glass of the model shows
    b.glass.visible = false;
    dirty = true;
    return;
  }
  const file = `${b.path}/${image.file}?v=${b.version}`;
  if (!textures.has(file)) {
    textures.set(file, new THREE.TextureLoader().loadAsync(file).then((t) => {
      t.colorSpace = THREE.SRGBColorSpace;
      t.anisotropy = renderer.capabilities.getMaxAnisotropy();
      return t;
    }));
  }
  const last = b.picked = Symbol();
  try {
    const map = await textures.get(file);
    if (b.picked !== last) return;                      // another one was chosen meanwhile
    b.glass.material.map = map;
    b.glass.material.needsUpdate = true;
    b.glass.visible = true;
    dirty = true;
  } catch (e) {
    textures.delete(file);
    say(TEXT.failed(image.file, e.message ?? 'HTTP'), true);
  }
}

function screenButtons(images) {                        // once: both boards have the same screens
  if ($('screens').childElementCount) return;
  const label = document.createElement('span');
  label.textContent = TEXT.screen;
  $('screens').append(label);
  for (const [name, text] of [...images.map((i) => [nameOf(i), i[NAME]]), ['off', TEXT.off]]) {
    const b = button(text, false, () => {
      state.screen = name;
      address();
      showScreen();
    });
    b.dataset.screen = name;
    $('screens').append(b);
  }
}

// ------------------------------------------------------------------------------------------------------ the boards
const boards = new Map();                // the boards seen so far, by their key in BOARDS
let turn = 0;                            // counts the changes, so that a slow download does not undo a later one
let framed = false;                      // the camera has found its first place

// the list of a board's objects
async function open(b) {
  const response = await fetch(`${b.path}/models.json`, { cache: 'no-cache' });
  if (!response.ok) throw new Error(`HTTP ${response.status}`);
  const list = await response.json();
  b.title = `${BOARDS[b.key]} v${list.revision.replace(/-draft$/, '')}`;
  b.version = list.commit || list.date;
  if (list.commit) {
    b.source = document.createElement('a');
    b.source.href = `${REPO}/commit/${list.commit}`;
    b.source.textContent = TEXT.source(list.commit, list.date);
  }
  b.objects = list.objects.map((o) => Object.assign(o, { board: b }));
  b.screens = b.objects.find((o) => o.screen)?.screen.images;
}

function address() {
  const url = new URL(location.href), q = url.searchParams;
  const put = (key, value) => (value === null ? q.delete(key) : q.set(key, value));
  put('board', state.board === '25w' ? null : state.board);
  put('build', state.build === 'full' ? null : state.build);
  put('case', state.bottom && state.lid ? '' : state.bottom ? 'bottom' : state.lid ? 'lid' : null);
  put('screen', state.screen);
  history.replaceState(null, '', url.href.replace(/([?&]case)=(?=&|$)/, '$1'));
}

// show what the state says: the buttons, the board, its objects; load what is missing
async function apply() {
  const now = ++turn, { board, build } = state;
  for (const b of $('boards').children) {
    b.setAttribute('aria-pressed', b.dataset.board === board && b.dataset.build === build);
  }
  $('about').textContent = TEXT.about[build] ?? TEXT.about[build + board];
  for (const h of HALVES) $(h).checked = state[h];
  $('all').checked = state.bottom && state.lid;
  $('all').indeterminate = state.bottom !== state.lid;
  document.title = TEXT.page(`${BOARDS[board]} ${BUILDS[build]}`);

  if (!boards.has(board)) {
    boards.set(board, { key: board, path: `models/${board}`, objects: [], root: new THREE.Group() });
    scene.add(boards.get(board).root);
  }
  const b = boards.get(board);
  shown = b;
  for (const other of boards.values()) other.root.visible = other === b;
  dirty = true;
  say(TEXT.start);
  try {
    b.opening ??= open(b).catch((e) => { b.opening = null; throw new Error(TEXT.failed('models.json', e.message)); });
    await b.opening;
  } catch (e) {
    if (now === turn) say(e.message, true);
    return;
  }
  if (now !== turn) return;
  $('title').textContent = b.title;
  $('source').replaceChildren(...(b.source ? [' ', b.source] : []));
  for (const o of b.objects) if (o.group) o.group.visible = wanted(o);
  screenButtons(b.screens);
  showScreen();
  dirty = true;
  try {                                  // one after the other, so that the progress makes sense
    for (const o of b.objects) {
      if (wanted(o)) await load(o);
      if (now !== turn) return;
    }
  } catch {
    return;
  }
  say('');
  if (view) look(view, framed);          // the board in its case is larger; a view that the user has turned stays
  framed = true;
}

function change(what) {
  Object.assign(state, what);
  address();
  apply();
}

for (const [board, watts] of Object.entries(BOARDS)) {
  for (const [build, name] of Object.entries(BUILDS)) {
    const b = button(`${watts} ${name}`, false, () => change({ board, build }));
    b.dataset.board = board;
    b.dataset.build = build;
    $('boards').append(b);
  }
}
for (const part of ['all', ...HALVES]) {                // the case and its halves
  const label = document.createElement('label'), box = document.createElement('input');
  box.type = 'checkbox';
  box.id = part;
  box.addEventListener('change', () => change(part === 'all' ? { bottom: box.checked, lid: box.checked }
                                                             : { [part]: box.checked }));
  label.append(box, TEXT.case[part]);
  $('case').append(label);
}
apply();
