/* The page around web_main.c: files, picture, sound, input and pacing. */
'use strict';
const $ = id => document.getElementById(id);
const DIR = '/games/';
/* player 1's keys and every pad's buttons (the standard layout's indices) by PAD_* bit, as sdl3_main.c's defaults:
 * A B Select Start Up Down Left Right X Y L R */
const KEYS = ['KeyX', 'KeyZ', 'ShiftRight', 'Enter', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'KeyS', 'KeyA', 'KeyQ', 'KeyW'];
const PADS = [1, 0, 8, 9, 12, 13, 14, 15, 3, 2, 4, 5];
const KEY_F6 = 0x4000003F;

let M, db, ctx;
let running = false, paused = false, busy = false;
let fps, rate, channels;
let waiting = null;          // a game that did not open: tried again when its BIOS comes
const picked = new Set();    // files the player gave
let started;                 // when the game was opened: a newer file in DIR is one it wrote
const held = new Set();

const text = (name, types = [], args = []) => M.ccall(name, 'string', types, args);

/* ---- files: DIR in memory; saves, states and BIOS files also in IndexedDB, by name ---- */
const request = r => new Promise((ok, no) => { r.onsuccess = () => ok(r.result); r.onerror = () => no(r.error); });
async function openStorage() {
  const r = indexedDB.open('retrocast', 1);
  r.onupgradeneeded = () => r.result.createObjectStore('files');
  db = await request(r);
  const store = db.transaction('files').objectStore('files');
  const [names, files] = await Promise.all([request(store.getAllKeys()), request(store.getAll())]);
  names.forEach((name, i) => M.FS.writeFile(DIR + name, files[i]));
}
function keep(names) {
  if (!db || !names.length) return;
  const t = db.transaction('files', 'readwrite');
  for (const name of names) t.objectStore('files').put(M.FS.readFile(DIR + name), name);
  t.onabort = () => say('Could not store the saves in this browser: ' + t.error);
}
const written = () => M.FS.readdir(DIR).filter(n => n !== '.' && n !== '..' && !picked.has(n) && M.FS.stat(DIR + n).mtime >= started);

/* ---- opening ---- */
const askSystem = name => new Promise(ok => {
  $('ask').onclose = () => ok($('ask').returnValue === 'ok' ? $('which').value : null);
  $('ask').returnValue = '';
  $('ask').setAttribute('aria-label', name);
  $('ask').showModal();
});

async function openFiles(files) {
  if (busy || !M || !files.length) return;
  busy = true;
  sound();  // now, while the browser still counts this as the player's click
  try {
    stop();
    const names = [];
    for (const f of files) {
      M.FS.writeFile(DIR + f.name, new Uint8Array(await f.arrayBuffer()));
      picked.add(f.name), names.push(f.name);
    }
    if (waiting && !names.includes(waiting)) names.push(waiting);
    let error = '', game = null;
    started = new Date();
    for (const name of names) {
      const why = text('web_open', ['string', 'string'], [DIR + name, '']);
      if (!why) { game = name; break; }
      if (!error || name === waiting) error = why;
    }
    /* one file that no system recognises: ask */
    if (!game && files.length === 1 && M.ccall('web_unclear', 'number', ['string'], [DIR + names[0]])) {
      const id = await askSystem(names[0]);
      if (id) error = text('web_open', ['string', 'string'], [DIR + names[0], id]);
      if (id && !error) game = names[0];
    }
    if (!game) {
      waiting = names[names.length - 1];
      $('error').textContent = error.replaceAll(DIR, '').replace(' (use --system)', '') +
        (/BIOS|\.zip/.test(error) ? '\nHere: open that file too, under the name above. This browser then keeps it.' : '');
      return;
    }
    waiting = null;
    const others = names.filter(n => n !== game);  // its BIOS or parent set: there the next time
    keep(others);
    for (const n of picked) if (n !== game && !others.includes(n)) forget(n);
    start();
  } catch (e) {
    crashed(e);
  } finally {
    busy = false;
  }
}
async function forget(name) {  // an earlier game's file, unless stored
  if (db && await request(db.transaction('files').objectStore('files').count(name))) return;
  if (picked.delete(name)) M.FS.unlink(DIR + name);
}

/* ---- the game ---- */
function start() {
  fps = M._web_fps(), rate = M._web_rate(), channels = M._web_channels();
  const heading = `${text('web_name')} (${text('web_tag')})`;
  document.title = $('title').textContent = heading;
  $('error').textContent = '';
  $('start').hidden = true, $('play').hidden = false;
  picture = new OffscreenCanvas(M._web_cols(), M._web_lines());
  sound(rate);
  held.clear();
  running = true, last = 0, owed = 0;
  pause(false);
  document.activeElement.blur();  // Enter is Start, not the button just clicked
}
function stop() {
  if (!running) return;
  running = false;
  M._web_close();
  keep(written());
  if (ctx) ctx.suspend();
  $('start').hidden = false, $('play').hidden = true;
  document.title = 'retrocast';
}
function pause(on) {
  paused = on, last = 0;
  $('pause').textContent = on ? 'Resume' : 'Pause';
  if (ctx) on ? ctx.suspend() : ctx.resume();
  if (on) say('Paused', 0); else $('message').hidden = true;
}
function crashed(e) {
  running = false;
  console.error(e);
  $('start').hidden = false, $('play').hidden = true;
  $('open').disabled = true, M = null;  // its memory cannot be trusted any more
  $('error').textContent = `retrocast stopped: ${e.message || e}\nReload the page to go on.`;
}
let messageTimer;
function say(message, ms = 2000) {
  $('message').textContent = message, $('message').hidden = false;
  clearTimeout(messageTimer);
  if (ms) messageTimer = setTimeout(() => { $('message').hidden = true; }, ms);
}

/* ---- input ---- */
function gamepads() {
  const pad = [0, 0, 0, 0], stick = [0, 0, 0, 0];
  KEYS.forEach((k, bit) => { if (held.has(k)) pad[0] |= 1 << bit; });
  [...navigator.getGamepads()].filter(g => g && g.connected).slice(0, 4).forEach((g, p) => {
    PADS.forEach((b, bit) => { if (g.buttons[b]?.pressed) pad[p] |= 1 << bit; });
    const [x = 0, y = 0] = g.axes;
    if (y < -.5) pad[p] |= 1 << 4;
    if (y > .5) pad[p] |= 1 << 5;
    if (x < -.5) pad[p] |= 1 << 6;
    if (x > .5) pad[p] |= 1 << 7;
    const byte = v => Math.abs(v) < .1 ? 0 : Math.round(v * 127) & 255;
    stick[p] = byte(x) | byte(y) << 8;
  });
  return [...pad, stick[0] | stick[1] << 16, stick[2] | stick[3] << 16];
}
function saveState() { say(text('web_state_save')); keep([text('web_state_path').slice(DIR.length)]); }
function loadState() { say(text('web_state_load')); }
addEventListener('keydown', e => {
  if (!running || e.ctrlKey || e.altKey || e.metaKey || $('ask').open) return;
  if (e.code === 'Escape') { if (!e.repeat) pause(!paused); return; }
  if (paused || e.target.closest?.('button')) return;
  if (KEYS.includes(e.code)) held.add(e.code), e.preventDefault();
  if (e.repeat) return;
  if (e.code === 'F2') return e.preventDefault(), saveState();
  if (e.code === 'F4') return e.preventDefault(), loadState();
  const code = e.code === 'F6' ? KEY_F6 : e.key.length === 1 ? e.key.toLowerCase().charCodeAt(0) : 0;
  if (e.code === 'F6') e.preventDefault();
  const did = code && text('web_key', ['number'], [code]);
  if (did) say(did);
});
addEventListener('keyup', e => held.delete(e.code));
addEventListener('blur', () => held.clear());

/* ---- picture: whole-number pixels first, then smoothly to size: sharp, and every column as wide ---- */
let picture, enlarged = new OffscreenCanvas(1, 1);
const screen2d = $('screen').getContext('2d', {alpha: false});
function draw() {
  M._web_draw();
  const cols = picture.width, lines = picture.height, at = M._web_picture();
  picture.getContext('2d').putImageData(new ImageData(new Uint8ClampedArray(M.HEAPU8.buffer, at, cols * lines * 4), cols, lines), 0, 0);
  const c = $('screen'), W = Math.round(c.clientWidth * devicePixelRatio), H = Math.round(c.clientHeight * devicePixelRatio);
  if (!W || !H) return;
  if (c.width !== W || c.height !== H) c.width = W, c.height = H;
  const width = M._web_width(), s = Math.min(W / width, H / lines), w = width * s, h = lines * s;
  const ew = cols * Math.ceil(w / cols), eh = lines * Math.ceil(h / lines);
  if (enlarged.width !== ew || enlarged.height !== eh) enlarged.width = ew, enlarged.height = eh;
  const big = enlarged.getContext('2d', {alpha: false});
  big.imageSmoothingEnabled = false;
  big.drawImage(picture, 0, 0, ew, eh);
  screen2d.fillRect(0, 0, W, H);
  screen2d.drawImage(enlarged, Math.floor((W - w) / 2), Math.floor((H - h) / 2), w, h);
}

/* ---- sound: each frame's samples start where the last ended, at the game's own rate, so nothing is resampled here ---- */
const QUEUE = 3;  // frames ahead
let endsAt = 0;   // of the queued sound, in samples
function sound(hz) {
  if (ctx && hz && ctx.sampleRate !== hz) ctx.close(), ctx = null;
  if (!ctx) {
    endsAt = 0;
    try { ctx = new AudioContext({sampleRate: hz || 48000, latencyHint: 'interactive'}); } catch (e) { console.warn('no sound:', e); ctx = null; }
  }
  ctx?.resume();
}
const queued = () => (endsAt / rate - ctx.currentTime) * fps;  // in frames
function queueSound(n) {
  if (!ctx || !n || ctx.state !== 'running') return;
  const buffer = ctx.createBuffer(channels, n, rate);
  for (let c = 0; c < channels; c++) {
    const at = M._web_samples(c) >> 2;
    buffer.copyToChannel(M.HEAPF32.subarray(at, at + n), c);
  }
  if (queued() < .3) endsAt = Math.ceil((ctx.currentTime + QUEUE / fps) * rate);  // the first, or it ran dry
  const source = ctx.createBufferSource();
  source.buffer = buffer;
  source.connect(ctx.destination);
  source.start(endsAt / rate);
  endsAt += n;
}

/* ---- pacing: the game's rate by the display's clock; a frame more or less when the sound's clock drifts from it ---- */
let last = 0, owed = 0, second = 0, frames = 0;
function tick(now) {
  requestAnimationFrame(tick);
  if (!running || paused) return;
  if (!last) { last = second = now; frames = 0; return; }
  const due = (now - last) / 1000 * fps;
  last = now;
  let n = 1;
  if (Math.abs(due - 1) > .03) owed += due, n = Math.floor(owed), owed -= n;  // else a display at the game's rate: one each
  if (ctx?.state === 'running' && endsAt) {
    const q = queued();
    if (q > 0 && q < 1.5) n++;
    if (q > QUEUE + 1.5 && n) n--;
  }
  n = Math.min(n, 4);  // too slow a computer: slower, not ever further behind
  try {
    const input = gamepads();
    for (let i = 0; i < n; i++) queueSound(M._web_frame(...input));
    if (!n) return;
    draw();
    frames += n;
    const why = text('web_halted');
    if (why) say(why, 0);
  } catch (e) { return crashed(e); }
  if (now - second >= 1000) {
    $('speed').textContent = Math.round(frames * 1e5 / (now - second) / fps) + '%';
    second = now, frames = 0;
  }
}

/* ---- the page ---- */
$('open').onclick = $('another').onclick = () => { if (running) pause(true); $('file').click(); };
$('file').onchange = () => { const files = [...$('file').files]; $('file').value = ''; openFiles(files); };
for (const [id, act] of Object.entries({
  pause: () => pause(!paused), save: saveState, load: loadState, reset: () => M._web_reset(),
  full: () => $('stage').requestFullscreen(),
})) $(id).onclick = () => { act(); $(id).blur(); };
addEventListener('dragover', e => { e.preventDefault(); document.body.classList.add('drop'); });
addEventListener('dragleave', () => document.body.classList.remove('drop'));
addEventListener('drop', e => { e.preventDefault(); document.body.classList.remove('drop'); openFiles([...e.dataTransfer.files]); });
/* hidden, or about to close (there may be no other warning): pause, and store the saves */
document.addEventListener('visibilitychange', () => {
  if (!running || !document.hidden) return;
  pause(true);
  try {
    const done = M._web_flush();
    if (done) keep(written());
    if (done < 0) stop(), $('error').textContent = 'The game was closed to store its saves. Open it again to go on.';
  } catch (e) { crashed(e); }
});

(async () => {
  try {
    M = await retrocast();
    M.FS.mkdir(DIR.slice(0, -1));
    await openStorage().catch(e => { console.warn(e); $('error').textContent = 'This browser gives no storage: saves last until the page closes.'; });
    const systems = text('web_systems').trim().split('\n').map(l => l.split('\t'));
    $('systems').textContent = systems.map(s => s[1]).join(' · ');
    $('which').append(...systems.map(([id, name]) => new Option(name, id)));
    $('open').disabled = false;
    requestAnimationFrame(tick);
  } catch (e) { crashed(e); }
})();
