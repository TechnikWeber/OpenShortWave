// The 3D viewer of the two OpenShortWave boards. models/25w/models.json and models/5w/models.json list the objects that
// hardware/tools/schgen/export3d.py exports from KiCad, one GLB file each (gzip compressed), all in the frame of the
// board: x to the right, y up from its bottom, z towards its front edge, in metres. Each object has a check box.
// The display object also gives the corners of its active area and the screens of the planned GUI, which the viewer
// lays onto it; buttons switch between them.
// The page opens with the 25 W board, with ?board=5w in its address with the 5 W board. A board is loaded when it is
// first shown and stays in the memory. After a switch one of the three views shows the whole of the other board; a view
// that the user has turned stays, for comparing the two.
// The parts of the printed case have a row of their own: a button shows or hides all of them, a check box one. They are
// hidden at the start, with ?case in the address shown.

import * as THREE from 'three';
import { OrbitControls } from 'three/addons/controls/OrbitControls.js';
import { GLTFLoader } from 'three/addons/loaders/GLTFLoader.js';
import { RoomEnvironment } from 'three/addons/environments/RoomEnvironment.js';

const query = new URLSearchParams(location.search);
const DE = (query.get('lang') || navigator.language || '').toLowerCase().startsWith('de');
const BOARDS = DE ? { '25w': '25-W-Platine', '5w': '5-W-Platine' } : { '25w': '25 W board', '5w': '5 W board' };
const FIRST = '25w';
const TEXT = DE ? {
  views: { slanted: 'Schräg', top: 'Oben', front: 'Vorn' }, view: 'Ansicht', canvas: '3D-Ansicht der Platine',
  board: 'Platine', page: (name) => `OpenShortWave in 3D: ${name}`,
  screen: 'Bildschirm (Entwurf)', off: 'Aus', case: 'Gehäuse (Entwurf)',
  hint: 'Ziehen dreht, Spreizen oder das Mausrad zoomt, zwei Finger oder die rechte Maustaste verschieben.',
  loading: (name, pct) => `Lade ${name} … ${pct} %`, start: 'Lade …',
  webgl: 'Dieser Browser kann keine 3D-Grafik zeigen (WebGL 2 fehlt).',
  failed: (what, error) => `${what} ließ sich nicht laden: ${error}`,
  source: (commit, date) => `Stand ${date}, Commit ${commit}`,
} : {
  views: { slanted: 'Slanted', top: 'Top', front: 'Front' }, view: 'View', canvas: '3D view of the board',
  board: 'Board', page: (name) => `OpenShortWave in 3D: ${name}`,
  screen: 'Screen (planned)', off: 'Off', case: 'Case (draft)',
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

const $ = (id) => document.getElementById(id);
const status = $('status');
const say = (text, bad = false) => { status.textContent = text; status.classList.toggle('bad', bad); };

document.documentElement.lang = DE ? 'de' : 'en';
$('hint').textContent = TEXT.hint;
$('view').setAttribute('aria-label', TEXT.canvas);
$('boards').setAttribute('aria-label', TEXT.board);
$('views').setAttribute('aria-label', TEXT.view);
for (const b of document.querySelectorAll('[data-view]')) b.textContent = TEXT.views[b.dataset.view];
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
function resize() {
  const w = renderer.domElement.clientWidth, h = renderer.domElement.clientHeight;
  renderer.setSize(w, h, false);
  camera.aspect = w / h;
  camera.updateProjectionMatrix();
  dirty = true;
}
new ResizeObserver(resize).observe(renderer.domElement);
resize();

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
let objects = [];                        // of the board that is shown

function bounds() {
  const box = new THREE.Box3();
  for (const o of objects) if (o.group?.visible) box.expandByObject(o.group);
  if (box.isEmpty()) for (const o of objects) if (o.group) box.expandByObject(o.group);
  return box;
}

// the camera on the given side of the visible objects, just far enough away to show all of them
function frame(direction) {
  const box = bounds();
  if (box.isEmpty()) return null;
  const centre = box.getCenter(new THREE.Vector3());
  const basis = new THREE.Matrix4().lookAt(direction, new THREE.Vector3(), camera.up);
  const right = new THREE.Vector3(), up = new THREE.Vector3(), back = new THREE.Vector3();
  basis.extractBasis(right, up, back);
  const tanV = Math.tan(THREE.MathUtils.degToRad(camera.fov / 2)), tanH = tanV * camera.aspect;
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

let current = 'slanted';
function show(view, animate = true) {
  current = view;
  for (const b of document.querySelectorAll('[data-view]')) b.setAttribute('aria-pressed', b.dataset.view === view);
  const f = frame(VIEWS[view]);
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
for (const b of document.querySelectorAll('[data-view]')) b.addEventListener('click', () => show(b.dataset.view));
controls.addEventListener('start', () => {        // the user turns the view: no button applies any more
  tween = null;
  for (const b of document.querySelectorAll('[data-view]')) b.setAttribute('aria-pressed', false);
});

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

const loader = new GLTFLoader();
function load(o) {
  o.loading ??= (async () => {
    const name = o[DE ? 'de' : 'en'];
    const progress = (part) => { if (o.board === shown) say(TEXT.loading(name, Math.round(100 * part))); };
    const bytes = await fetchModel(`${o.board.path}/${o.file}?v=${o.version}`, o.bytes, progress);
    const gltf = await loader.parseAsync(bytes, '');
    o.group = gltf.scene;
    o.group.visible = o.box.checked;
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
// a rectangle just above the glass of the display with one of the planned screens; it glows by itself, so the lights
// of the scene do not change it
const textures = new Map();
let screenShown = 0;                                    // the same on both boards
function addScreen(o) {
  const [bl, br, fr, fl] = o.screen.corners;            // back left, back right, front right, front left
  const lift = 0.00003;                                 // 0.03 mm above the glass
  const pos = [fl, fr, br, bl].flatMap(([x, y, z]) => [x, y + lift, z]);
  const geometry = new THREE.BufferGeometry();
  geometry.setAttribute('position', new THREE.Float32BufferAttribute(pos, 3));
  geometry.setAttribute('uv', new THREE.Float32BufferAttribute([0, 0, 1, 0, 1, 1, 0, 1], 2));   // the top at the back
  geometry.setIndex([0, 1, 2, 0, 2, 3]);
  const material = new THREE.MeshBasicMaterial({ toneMapped: false, side: THREE.DoubleSide });
  const mesh = new THREE.Mesh(geometry, material);
  o.group.add(mesh);

  const row = document.createElement('div');
  row.className = 'row views';
  row.setAttribute('role', 'group');
  row.setAttribute('aria-label', TEXT.screen);
  const label = document.createElement('span');
  label.textContent = TEXT.screen;
  row.append(label);
  const buttons = [];
  const pick = async (i) => {
    screenShown = i;
    for (const [j, b] of buttons.entries()) b.setAttribute('aria-pressed', i === j);
    if (i === buttons.length - 1) {                     // off: the dark glass of the model shows
      mesh.visible = false;
      dirty = true;
      return;
    }
    const file = new URL(`${o.board.path}/${o.screen.images[i].file}?v=${o.version}`, location.href).href;
    if (!textures.has(file)) {
      textures.set(file, new THREE.TextureLoader().loadAsync(file).then((t) => {
        t.colorSpace = THREE.SRGBColorSpace;
        t.anisotropy = renderer.capabilities.getMaxAnisotropy();
        return t;
      }));
    }
    const map = await textures.get(file);
    if (screenShown !== i) return;                      // another one was chosen meanwhile
    material.map = map;
    material.needsUpdate = true;
    mesh.visible = true;
    dirty = true;
  };
  const tryPick = (i) => pick(i).catch((e) => say(TEXT.failed(o.screen.images[i].file, e.message), true));
  for (const image of [...o.screen.images, { en: TEXT.off, de: TEXT.off }]) {
    const b = document.createElement('button');
    b.textContent = image[DE ? 'de' : 'en'];
    b.setAttribute('aria-pressed', false);
    const i = buttons.length;
    b.addEventListener('click', () => tryPick(i));
    buttons.push(b);
    row.append(b);
  }
  $('screens').append(row);
  o.follow = () => {                                    // only with the display, and with the board it belongs to
    row.hidden = !o.box.checked || o.board !== shown;
    if (!row.hidden) tryPick(screenShown);
  };
  o.follow();
}

// ------------------------------------------------------------------------------------------------------ the boards
const boards = new Map();                // the boards seen so far, by their key in BOARDS
const chosen = new Map();                // check boxes that the user has changed, by file: they count for both boards
let shown = null;

// the list of a board's objects with their check boxes
async function open(b) {
  const response = await fetch(`${b.path}/models.json`, { cache: 'no-cache' });
  if (!response.ok) throw new Error(`HTTP ${response.status}`);
  const list = await response.json();
  b.title = `${list.board.replace(/^OpenShortWave\s+/, '')} v${list.revision}`;
  if (list.commit) {
    b.source = document.createElement('a');
    b.source.href = `${REPO}/commit/${list.commit}`;
    b.source.textContent = TEXT.source(list.commit, list.date);
  }
  for (const o of list.objects) {
    o.board = b;
    o.version = list.commit || list.date;
    if (o.set === 'case' && query.has('case')) o.shown = true;
    const label = document.createElement('label');
    o.box = document.createElement('input');
    o.box.type = 'checkbox';
    label.append(o.box, document.createTextNode(o[DE ? 'de' : 'en']));
    if (o.set === 'case') (b.caseRow ??= caseRow(b)).append(label);
    else b.row.append(label);
    o.box.addEventListener('change', () => { choose(o).catch(() => {}); });
    b.objects.push(o);
  }
}

// a check box was changed: show or hide the object, load it if it is new
async function choose(o) {
  chosen.set(o.file, o.box.checked);
  if (o.group) follow(o);
  else if (o.box.checked) {
    await load(o);
    if (o.board === shown) say('');
  }
  pressCase(o.board);
}

// the row of the case with its button, which shows all its parts, or hides them if all are shown
function caseRow(b) {
  const row = document.createElement('div');
  row.className = 'row';
  b.caseButton = document.createElement('button');
  b.caseButton.textContent = TEXT.case;
  b.caseButton.addEventListener('click', async () => {
    const parts = b.objects.filter((o) => o.set === 'case');
    const on = !parts.every((o) => o.box.checked);
    for (const o of parts) o.box.checked = on;
    pressCase(b);
    const address = new URL(location.href);             // so that a link shows the case too
    if (on) address.searchParams.set('case', ''); else address.searchParams.delete('case');
    history.replaceState(null, '', address);
    try {
      for (const o of parts) await choose(o);
    } catch {
      return;
    }
    const view = document.querySelector('[data-view][aria-pressed=true]');       // it is larger than the board
    if (view && b === shown) show(view.dataset.view);
  });
  row.append(b.caseButton);
  b.rows.append(row);
  return row;
}

function pressCase(b) {
  const parts = b.objects.filter((o) => o.set === 'case');
  b.caseButton?.setAttribute('aria-pressed', parts.every((o) => o.box.checked));
}

function follow(o) {
  if (o.group) o.group.visible = o.box.checked;
  o.follow?.();
  dirty = true;
}

async function showBoard(key) {
  if (!boards.has(key)) {
    const b = { key, path: `models/${key}`, objects: [], root: new THREE.Group(), rows: document.createElement('div'),
                row: document.createElement('div') };
    b.row.className = 'row';
    b.rows.append(b.row);
    $('objects').append(b.rows);
    scene.add(b.root);
    boards.set(key, b);
  }
  const b = boards.get(key);
  shown = b;
  for (const button of $('boards').children) button.setAttribute('aria-pressed', button.dataset.board === key);
  for (const other of boards.values()) {
    other.root.visible = other === b;
    other.rows.hidden = other !== b;
    for (const o of other.objects) if (other !== b) o.follow?.();
  }
  document.title = TEXT.page(BOARDS[key]);
  dirty = true;
  say(TEXT.start);
  try {
    b.opening ??= open(b).catch((e) => { b.opening = null; throw new Error(TEXT.failed('models.json', e.message)); });
    await b.opening;
  } catch (e) {
    if (b === shown) say(e.message, true);
    return;
  }
  if (b !== shown) return;               // the other board was chosen meanwhile
  $('title').textContent = b.title;
  $('source').replaceChildren(...(b.source ? [' ', b.source] : []));
  objects = b.objects;
  for (const o of objects) {
    o.box.checked = chosen.get(o.file) ?? o.shown;
    follow(o);
  }
  pressCase(b);
  // the objects shown at the start, one after the other, so that the progress makes sense
  try {
    for (const o of objects) {
      if (o.box.checked) await load(o);
      if (b !== shown) return;
    }
  } catch {
    return;
  }
  say('');
  if (!framed || document.querySelector('[data-view][aria-pressed=true]')) show(current, framed);
  framed = true;
}
let framed = false;                      // the camera has found its first place

for (const [key, name] of Object.entries(BOARDS)) {
  const button = document.createElement('button');
  button.textContent = name;
  button.dataset.board = key;
  button.addEventListener('click', () => {
    const address = new URL(location.href);             // so that a link leads to the board that is shown
    if (key === FIRST) address.searchParams.delete('board'); else address.searchParams.set('board', key);
    history.replaceState(null, '', address);
    showBoard(key);
  });
  $('boards').append(button);
}
showBoard(Object.hasOwn(BOARDS, query.get('board')) ? query.get('board') : FIRST);
