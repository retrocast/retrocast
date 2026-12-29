/* The page around web_main.c: files, settings, picture, sound, input and pacing. */
'use strict';
const $ = id => document.getElementById(id);
const DIR = '/games/', INI = 'retrocast.ini';
/* by PAD_* bit, as sdl3_main.c's defaults: player 1's keys, player 2's and every pad's buttons (the standard layout's
 * indices). A B Select Start Up Down Left Right X Y L R, C up down left right (-1: the right stick only) */
const CONTROLS = () => [
  ['KeyX', 'KeyZ', 'ShiftRight', 'Enter', 'ArrowUp', 'ArrowDown', 'ArrowLeft', 'ArrowRight', 'KeyS', 'KeyA', 'KeyQ', 'KeyW',
    'KeyI', 'KeyK', 'KeyJ', 'KeyL'],
  Array(16).fill(''),
  [1, 0, 8, 9, 12, 13, 14, 15, 3, 2, 4, 5, -1, -1, -1, -1],
];
const PAD_NAMES = ['South', 'East', 'West', 'North', 'L1', 'R1', 'L2', 'R2', 'Back', 'Start', 'Left stick', 'Right stick', 'Up', 'Down', 'Left', 'Right'];
const KEY_F6 = 0x4000003F;
const DEMO = 'Tobu Tobu Girl.gb';

let M, db, ctx;
let running = false, paused = false, busy = false;
let fps, rate, channels;
let waiting = null;          // a game that did not open: tried again when its BIOS comes
let waited = [];             // and the files picked with it
const picked = new Set();    // files the player gave
let started;                 // when the game was opened: a newer file in DIR is one it wrote
const held = new Set();
let current = {name: '', id: ''};  // the open game's file and system
let controls = CONTROLS();

const text = (name, types = [], args = []) => M.ccall(name, 'string', types, args);
/* threads' memory is shared, and pictures and sound are not taken from that: a copy */
const own = view => view.buffer instanceof ArrayBuffer ? view : view.slice();
const rows = name => text(name).split('\x1e').slice(0, -1).map(r => r.split('\x1f'));

/* ---- visits and the systems played, on the project's own site only: not a copy on another server, and never a
 * game's name. GoatCounter's counting request (its count.js), without its script or cookies ---- */
const COUNTED = location.hostname === 'retrocast.github.io' && !navigator.webdriver;
function count(path, title, event) {
  if (!COUNTED) return;
  const about = {p: path, t: title, r: event ? '' : document.referrer, s: screen.width, b: 0, rnd: Math.random().toString(36).slice(2, 7)};
  if (event) about.e = true;
  navigator.sendBeacon?.('https://retrocast.goatcounter.com/count?' + new URLSearchParams(about));
}

/* ---- files: DIR in memory; saves, states, settings and BIOS files also in IndexedDB, by name ---- */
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
/* A disc's track or whole image, read as the game asks for it and never loaded whole. The part after the one asked for is fetched
 * ahead, so music and long loads go on without a wait; a jump elsewhere waits for its part. */
const PART = 1 << 17, PARTS = 32;  // bytes, and how many are kept
function onDemand(file) {
  const parts = new Map(), coming = new Set();
  const slice = i => file.slice(i * PART, (i + 1) * PART);
  const put = (i, bytes) => {
    parts.delete(i), parts.set(i, bytes);  // the newest is last
    if (parts.size > PARTS) parts.delete(parts.keys().next().value);
    return bytes;
  };
  const ahead = i => {
    if (i * PART >= file.size || parts.has(i) || coming.has(i)) return;
    coming.add(i);
    slice(i).arrayBuffer().then(b => { if (!parts.has(i)) put(i, new Uint8Array(b)); }, () => {}).finally(() => coming.delete(i));
  };
  return (stream, to, offset, length, position) => {
    const end = Math.min(position + length, file.size);
    for (let at = position; at < end;) {
      const i = Math.floor(at / PART), bytes = put(i, parts.get(i) ?? readNow(slice(i))).subarray(at - i * PART, end - i * PART);
      to.set(bytes, offset + at - position);
      at += bytes.length;
      ahead(i + 1);
    }
    return Math.max(end - position, 0);
  };
}
/* A blob's bytes at once: the emulated drive cannot wait for a promise, and outside a worker only this request can.
 * It gives text: a byte a character, in the low 8 bits; the space keeps the first bytes from being taken for a BOM. */
function readNow(blob) {
  const url = URL.createObjectURL(new Blob([' ', blob])), r = new XMLHttpRequest();
  try {
    r.open('GET', url, false);
    r.overrideMimeType('text/plain; charset=x-user-defined');
    r.send();
    if (r.responseText.length !== blob.size + 1) throw new Error('cut short');
    return Uint8Array.from({length: blob.size}, (_, i) => r.responseText.charCodeAt(i + 1));
  } catch (e) {
    console.error(e), say('Could not read the disc. Was its file moved?', 5000);
    throw new M.FS.ErrnoError(29);  // EIO
  } finally { URL.revokeObjectURL(url); }
}
const tracks = new Set();  // the names in DIR that are read so
function addTrack(file) {
  M.FS.writeFile(DIR + file.name, '');
  const node = M.FS.lookupPath(DIR + file.name).node;
  node.usedBytes = file.size;
  node.stream_ops = {...node.stream_ops, read: onDemand(file)};
  tracks.add(file.name), picked.add(file.name);
}
async function forget(name) {  // an earlier game's file, unless stored
  if (db && await request(db.transaction('files').objectStore('files').count(name))) return;
  if (picked.delete(name)) M.FS.unlink(DIR + name), tracks.delete(name);
}

/* ---- opening ---- */
const askSystem = name => new Promise(ok => {
  $('ask').onclose = () => ok($('ask').returnValue === 'ok' ? $('which').value : null);
  $('ask').returnValue = '';
  $('ask').setAttribute('aria-label', name);
  $('ask').showModal();
});
const tryOpen = (name, id = '') => text('web_open', ['string', 'string'], [DIR + name, id]);
const unzip = (name, any) => {
  const names = text('web_unzip', ['string', 'number'], [DIR + name, any]).split('\n').filter(Boolean);
  names.forEach(n => picked.add(n));
  return names;
};

async function openFiles(files) {
  if (busy || !M || !files.length) return;
  busy = true;
  sound();  // now, while the browser still counts this as the player's click
  try {
    stop();
    started = new Date();
    const names = [], sheet = n => /\.(cue|chd)$/i.test(n);  // a disc
    const lists = n => /\.cue$/i.test(n) ? M.FS.readFile(DIR + n, {encoding: 'utf8'}) : '';
    const given = files.some(f => sheet(f.name)), disc = given || sheet(waiting ?? '');
    const missing = !given && disc ? lists(waiting) : '';
    const isTrack = f => /\.bin$/i.test(f.name) && f.size !== 1 << 17 && (given || missing.includes(f.name));  // that size: a Mega CD's BIOS
    if (files.some(f => /\.bin$/i.test(f.name) && !isTrack(f) && f.size > 64 << 20))  // no cartridge is that large
      return void ($('error').textContent = 'A CD game: open its .cue file and all its .bin files together.');
    for (const f of files) {
      if (isTrack(f)) { addTrack(f); continue; }
      if (/\.chd$/i.test(f.name)) { addTrack(f), names.push(f.name); continue; }
      M.FS.writeFile(DIR + f.name, new Uint8Array(await f.arrayBuffer()));
      picked.add(f.name);
      const inside = /\.zip$/i.test(f.name) ? unzip(f.name, 0) : [];
      names.push(...inside.length ? inside : [f.name]);
    }
    if (waiting && !names.includes(waiting)) names.push(waiting);
    let game = null;
    const why = {};
    const attempt = name => { if (!game && !(why[name] = tryOpen(name))) game = name; };
    names.filter(n => !disc || sheet(n)).forEach(attempt);  // a System Card picked with its game would open too
    if (!game && !disc)  // a zip with one file of any name: a game or a BIOS
      for (const zip of names.filter(n => /\.zip$/i.test(n))) for (const n of unzip(zip, 1)) names.push(n), attempt(n);
    const now = [...names];
    if (disc) names.push(...waited.filter(n => !names.includes(n)));  // a System Card given before a missing track
    if (!game) useAsBios(names, why, attempt);
    if (!game && disc && !given) now.filter(n => !sheet(n)).forEach(attempt);  // another game, not the waiting disc's file
    if (!game && !disc && files.length === 1 && M.ccall('web_unclear', 'number', ['string'], [DIR + names[0]])) {
      const id = await askSystem(names[0]);
      if (id && !(why[names[0]] = tryOpen(names[0], id))) game = names[0];
    }
    if (!game) {
      const wants = n => /BIOS|System Card|\.zip/.test(why[n]);
      waiting = names.find(n => n === waiting) || names.find(wants) || names[0];
      $('error').textContent = why[waiting].replaceAll(DIR, '').replace(' (use --system)', '')
        .replace('is not beside it', 'was not opened with it: open the .cue file and all its .bin files together') +
        (wants(waiting) ? '\nHere: open that file too. This browser then keeps it.' : '');
      waited = names;
      return;
    }
    waiting = null, waited = [];
    current = {name: game, id: text('web_id')};
    await withCard();
    count(...game === DEMO ? ['play/demo', 'The free game'] : ['play/' + current.id, current.id], true);
    /* its BIOS or parent sets: there the next time. Other games picked with it are not kept */
    const others = names.filter(n => n !== game && !sheet(n) &&
      (/\.zip$/i.test(n) ? /\.zip$/i.test(game) : /^(syscard3\.pce|bios_CD_[UEJ]\.bin)$/.test(n) || M.FS.stat(DIR + n).size <= 65536));
    keep(others);
    const listed = lists(game);
    for (const n of picked) if (n !== game && !others.includes(n) && !(tracks.has(n) && listed.includes(n))) forget(n);
    start();
  } catch (e) {
    crashed(e);
  } finally {
    busy = false;
  }
}
/* A game that wants its BIOS under a name ("... as coleco.rom"), and another file that could be it: tried as that. */
function useAsBios(names, why, attempt) {
  const late = n => /bios/i.test(n) ? 1 : 0;
  for (const game of [...names].sort((a, b) => late(a) - late(b))) {
    const as = why[game]?.match(/\b(?:(?:coleco|msx|disksys)\.rom|syscard3\.pce|bios_CD_[UEJ]\.bin)/)?.[0];
    if (!as || names.includes(as)) continue;
    for (const n of names.filter(n => n !== game && M.FS.stat(DIR + n).size <= 262144 + 512).sort((a, b) => late(b) - late(a))) {
      M.FS.writeFile(DIR + as, M.FS.readFile(DIR + n));
      attempt(game);
      if (!why[game]) return void names.push(as);
      M.FS.unlink(DIR + as);
    }
  }
}

/* A system that can draw with the graphics card (WebGPU) asks for it when a game opens, and has it from the next
 * time on: so again, once. */
async function withCard() {
  if (!M.card?.wanted || !await M.card.prepare()) return;
  M._web_close();
  const error = tryOpen(current.name, current.id);
  if (error) throw new Error(error);
}

/* ---- the game ---- */
function start() {
  fps = M._web_fps(), rate = M._web_rate(), channels = M._web_channels();
  controls = loadControls();
  refreshLook(), touchPad();
  $('again').hidden = true;
  document.title = $('title').textContent = `${text('web_name')} (${text('web_tag')})`;
  $('error').textContent = '';
  $('start').hidden = true, $('play').hidden = false;
  sound(rate);
  held.clear();
  running = true, last = 0, owed = 0, ahead = QUEUE, dry = 0, endsAt = 0;
  pause(false);
  document.activeElement.blur();  // Enter is Start, not the button just clicked
}
function showStart() {
  running = false;
  ctx?.suspend().catch(() => {});
  $('start').hidden = false, $('play').hidden = true;
  document.title = 'retrocast';
}
function stop() {
  if (!running) return;
  M._web_close();
  keep(written());
  showStart();
}
/* The open game again from power-on: for the settings it takes only then. */
async function restart() {
  if (busy) return;
  busy = true;
  try {
    stop();
    started = new Date();
    const error = tryOpen(current.name, current.id);
    if (error) return void ($('error').textContent = error);
    await withCard();
    start();
  } catch (e) { crashed(e); } finally { busy = false; }
}
function pause(on) {
  paused = on, last = 0;
  $('pause').textContent = on ? 'Resume' : 'Pause';
  ctx?.[on ? 'suspend' : 'resume']().catch(() => {});
  if (on) say(document.body.classList.contains('touch') ? 'Paused: tap to go on' : 'Paused', 0); else $('message').hidden = true;
}
function crashed(e) {
  console.error(e);
  showStart();
  $('open').disabled = $('demo').disabled = true, M = null;  // its memory cannot be trusted any more
  $('error').textContent = `retrocast stopped: ${e.message || e}\nReload the page to go on.`;
}
let messageTimer;
function say(message, ms = 2000) {
  $('message').textContent = message, $('message').hidden = false;
  clearTimeout(messageTimer);
  if (ms) messageTimer = setTimeout(() => { $('message').hidden = true; }, ms);
}

/* ---- input ---- */
let touched = 0;  // the buttons under the fingers
function input() {
  const pad = [touched, 0, 0, 0], stick = [0, 0, 0, 0];
  for (const p of [0, 1]) controls[p].forEach((k, bit) => { if (held.has(k)) pad[p] |= 1 << bit; });
  [...navigator.getGamepads()].filter(g => g && g.connected).slice(0, 4).forEach((g, p) => {
    controls[2].forEach((b, bit) => { if (g.buttons[b]?.pressed) pad[p] |= 1 << bit; });
    const [x = 0, y = 0, cx = 0, cy = 0] = g.axes;
    if (y < -.5) pad[p] |= 1 << 4;
    if (y > .5) pad[p] |= 1 << 5;
    if (x < -.5) pad[p] |= 1 << 6;
    if (x > .5) pad[p] |= 1 << 7;
    if (cy < -.5) pad[p] |= 1 << 12;
    if (cy > .5) pad[p] |= 1 << 13;
    if (cx < -.5) pad[p] |= 1 << 14;
    if (cx > .5) pad[p] |= 1 << 15;
    const byte = v => Math.abs(v) < .1 ? 0 : Math.round(v * 127) & 255;
    stick[p] = byte(x) | byte(y) << 8;
  });
  return [...pad, stick[0] | stick[1] << 16, stick[2] | stick[3] << 16];
}
/* the controls changed in Settings, by system */
const stored = () => { try { return JSON.parse(localStorage.getItem('retrocast-controls')) || {}; } catch { return {}; } };
const loadControls = () => stored()[current.id] || CONTROLS();
function storeControls(value) {
  const all = stored();
  if (value) all[current.id] = value; else delete all[current.id];
  try { localStorage.setItem('retrocast-controls', JSON.stringify(all)); } catch (e) { console.warn(e); }
}
function saveState() { say(text('web_state_save')); keep([text('web_state_path').slice(DIR.length)]); }
function loadState() { say(text('web_state_load')); }
addEventListener('keydown', e => {
  if (!running || e.ctrlKey || e.altKey || e.metaKey || document.querySelector('dialog[open]')) return;
  if (e.code === 'Escape') { if (!e.repeat) pause(!paused); return; }
  if (paused || e.target.closest?.('button')) return;
  if (controls[0].includes(e.code) || controls[1].includes(e.code)) held.add(e.code), e.preventDefault();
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

/* ---- touch: the system's own buttons, placed as on its drawn pad ---- */
function touchPad() {
  $('pills').replaceChildren(), $('faces').replaceChildren();
  touched = 0;
  const buttons = rows('web_buttons').map(([bit, label, at]) => ({bit: +bit, label, at: at ? at.split(' ').map(Number) : null}))
    .filter(b => !(b.bit & 0xF0));  // the directions: #dpad
  const face = b => b.at && !(b.bit & 12) && b.at[3] > b.at[2] * .6;  // not Select, Start or a flat shoulder button
  const add = (box, b) => {
    const e = document.createElement('div');
    e.textContent = b.label.replace(/^(Button|Trigger) /, '').replace(/ \/.*/, ''), e.dataset.bit = b.bit;
    box.append(e);
    return e;
  };
  buttons.filter(b => !face(b)).sort((a, b) => (a.at?.[0] ?? 50) - (b.at?.[0] ?? 50)).forEach(b => add($('pills'), b));
  const faces = buttons.filter(face);
  if (!faces.length) return;
  const x0 = Math.min(...faces.map(b => b.at[0])), x1 = Math.max(...faces.map(b => b.at[0] + b.at[2]));
  const y0 = Math.min(...faces.map(b => b.at[1])), y1 = Math.max(...faces.map(b => b.at[1] + b.at[3]));
  const unit = Math.min(4.8, 180 / (x1 - x0), 190 / (y1 - y0));
  Object.assign($('faces').style, {width: (x1 - x0) * unit + 'px', height: (y1 - y0) * unit + 'px'});
  for (const b of faces) {
    const [x, y, w, h] = b.at;
    Object.assign(add($('faces'), b).style, {left: (x - x0) * unit + 'px', top: (y - y0) * unit + 'px', width: w * unit + 'px', height: h * unit + 'px'});
  }
}
function onTouch(e) {
  e.preventDefault();
  touched = 0;
  for (const t of e.touches) {
    if (t.target.closest?.('#dpad')) {  // eight ways from its middle, also when the finger slides off it
      const b = $('dpad').getBoundingClientRect(), x = t.clientX - b.left - b.width / 2, y = t.clientY - b.top - b.height / 2;
      if (Math.hypot(x, y) < b.width * .1) continue;
      const way = Math.round(Math.atan2(y, x) / (Math.PI / 4)) & 7;  // 0 right, then clockwise
      touched |= [128, 160, 32, 96, 64, 80, 16, 144][way];
    } else touched |= +document.elementFromPoint(t.clientX, t.clientY)?.dataset.bit || 0;
  }
  document.querySelectorAll('#touch [data-bit]').forEach(b => b.classList.toggle('on', !!(touched & b.dataset.bit)));
}
for (const type of ['touchstart', 'touchmove', 'touchend', 'touchcancel']) $('touch').addEventListener(type, onTouch, {passive: false});
$('stage').onclick = () => { if (running && paused) pause(false); };

/* ---- settings ---- */
let look = {shader: 'none', scale: 'fit'};
function refreshLook() {
  const value = key => text('web_value', ['string'], [key]);
  look = {shader: value('shader'), scale: value('scale')};
}
const element = (tag, content, props) => Object.assign(document.createElement(tag), {textContent: content}, props);
function showOptions() {
  const box = $('options');
  box.replaceChildren();
  let section = '';
  for (const [where, key, label, choices, value, live, why, help] of rows('web_settings')) {
    if (where !== section) {
      section = where;
      box.append(element('h3', where === 'retrocast' ? 'Picture' : [...$('which').options].find(o => o.value === current.id).text));
    }
    if (!key) { box.append(element('h4', label)); continue; }
    const list = choices.split('|').map(c => { const [v, ...n] = c.split('='); return [n.join('=') || v, v]; });
    const row = element('label', '', {className: 'row'}), pick = element('select', '', {disabled: list.length < 2});
    pick.append(...list.map(([n, v]) => new Option(n, v)));
    pick.value = value;
    pick.onchange = () => {
      if (!M.ccall('web_set', 'number', ['string', 'string', 'string'], [where, key, pick.value])) $('again').hidden = false;
      keep([INI]);
      refreshLook(), draw();
      const at = [...box.querySelectorAll('select')].indexOf(pick);
      showOptions();  // one setting may change what another can take
      box.querySelectorAll('select')[at]?.focus();
    };
    row.append(element('span', label), pick, element('p', why || help.replaceAll('\n', ' ')));
    box.append(row);
  }
}
let listening = null;  // what a key or a pad's button is wanted for: {which, bit, button, down}
function showControls() {
  const name = code => code.replace(/^(Key|Digit|Arrow)/, '') || '–';
  $('binds').replaceChildren(...rows('web_buttons').map(([mask, label]) => {
    const bit = 31 - Math.clz32(+mask), tr = document.createElement('tr');
    tr.append(element('th', label, {scope: 'row'}));
    ['player 1 key', 'player 2 key', 'gamepad'].forEach((what, which) => {
      const now = controls[which][bit], b = element('button', which === 2 ? now < 0 ? '–' : PAD_NAMES[now] || 'Button ' + now : name(now));
      b.setAttribute('aria-label', `${label}, ${what}: ${b.textContent}`);
      b.onclick = () => {
        if (listening) return;
        listening = {which, bit, button: b, down: padsDown()};
        b.classList.add('wait'), b.textContent = which === 2 ? 'Press a button…' : 'Press a key…';
        if (which === 2) requestAnimationFrame(listenPad);
      };
      const td = document.createElement('td');
      td.append(b), tr.append(td);
    });
    return tr;
  }));
}
const padsDown = () => new Set([...navigator.getGamepads()].filter(Boolean).flatMap(g => g.buttons.flatMap((b, i) => b.pressed ? [i] : [])));
function listenPad() {
  if (listening?.which !== 2) return;
  const down = padsDown(), hit = [...down].find(i => !listening.down.has(i));
  listening.down = down;
  if (hit !== undefined) bind(hit); else requestAnimationFrame(listenPad);
}
function bind(value) {
  const {which, bit} = listening;
  const other = controls[which].indexOf(value);
  if (other >= 0) controls[which][other] = controls[which][bit];  // taken: the two swap
  controls[which][bit] = value;
  storeControls(controls), stopListening();
}
function stopListening() {
  const {which, bit} = listening;
  listening = null;
  showControls();
  $('binds').rows[rows('web_buttons').findIndex(([m]) => +m === 1 << bit)].querySelectorAll('button')[which].focus();
}
$('settings').addEventListener('keydown', e => {
  if (!listening) return;
  e.preventDefault(), e.stopPropagation();
  if (e.code === 'Escape' || listening.which === 2) stopListening();
  else if (e.code) bind(e.code);
});
$('settings').onclose = () => { listening = null; if (running) pause(false); };
function openSettings() { pause(true), showOptions(), showControls(), $('settings').showModal(); }

/* ---- picture: whole-number pixels first, then smoothly to size: sharp, and every column as wide; or a shader ---- */
let picture, enlarged = new OffscreenCanvas(1, 1);
const screen2d = $('screen').getContext('2d', {alpha: false});
function draw() {
  const shader = look.shader !== 'none' && gl.program(look.shader), card = M.card?.canvas;  // the graphics card's picture
  if (!card) M._web_draw(shader ? 1 : 0);
  const cols = card ? card.width : M._web_pic_w(), lines = card ? card.height : M._web_pic_h();
  if (picture?.width !== cols || picture.height !== lines) picture = new OffscreenCanvas(cols, lines);
  if (card?.width && M.card.fresh) picture.getContext('2d').drawImage(card, 0, 0), M.card.fresh = false;  // it is gone after this task
  const pixels = card ? picture : own(new Uint8ClampedArray(M.HEAPU8.buffer, M._web_picture(), cols * lines * 4));
  $('screen').hidden = !!shader, $('shaded').hidden = !shader;
  const c = $(shader ? 'shaded' : 'screen'), W = Math.round(c.clientWidth * devicePixelRatio), H = Math.round(c.clientHeight * devicePixelRatio);
  if (!W || !H) return;
  if (c.width !== W || c.height !== H) c.width = W, c.height = H;
  let sx = W / M._web_width(), sy = H / M._web_lines();
  if (look.scale !== 'stretch') sx = sy = Math.min(sx, sy);
  if (look.scale === 'integer' && sx >= 1) sx = sy = Math.floor(sx);
  const w = Math.round(M._web_width() * sx), h = Math.round(M._web_lines() * sy);
  const x = Math.floor((W - w) / 2), y = Math.floor((H - h) / 2);
  if (shader) return gl.draw(shader, pixels, cols, lines, x, H - y - h, w, h);
  if (!card) picture.getContext('2d').putImageData(new ImageData(pixels, cols, lines), 0, 0);
  const ew = cols * Math.ceil(w / cols), eh = lines * Math.ceil(h / lines);
  if (enlarged.width !== ew || enlarged.height !== eh) enlarged.width = ew, enlarged.height = eh;
  const big = enlarged.getContext('2d', {alpha: false});
  big.imageSmoothingEnabled = false;
  big.drawImage(picture, 0, 0, ew, eh);
  screen2d.fillRect(0, 0, W, H);
  screen2d.drawImage(enlarged, x, y, w, h);
}
/* The window's display shaders (core/frontend/shaders, shader.glsl) in WebGL 2; plain while one loads or if it can't run. */
const gl = {
  programs: {}, g: null,
  program(name) {
    if (!(name in this.programs)) {
      this.programs[name] = null;
      this.load(name).catch(e => { console.warn(e); say('This shader cannot run here: ' + e.message, 4000); });
    }
    return this.programs[name];
  },
  setUp() {
    const g = this.g, T = g.TEXTURE_2D;
    g.bindTexture(T, g.createTexture());
    for (const k of [g.TEXTURE_MIN_FILTER, g.TEXTURE_MAG_FILTER]) g.texParameteri(T, k, g.LINEAR);
    for (const k of [g.TEXTURE_WRAP_S, g.TEXTURE_WRAP_T]) g.texParameteri(T, k, g.CLAMP_TO_EDGE);
    g.bindBufferBase(g.UNIFORM_BUFFER, 0, g.createBuffer());
  },
  start() {
    this.g = $('shaded').getContext('webgl2', {alpha: false, antialias: false});
    if (!this.g) throw new Error('no WebGL 2');
    $('shaded').addEventListener('webglcontextlost', e => { e.preventDefault(), look.shader = 'none'; });
    $('shaded').addEventListener('webglcontextrestored', () => { this.programs = {}, this.setUp(), refreshLook(); });
    this.setUp();
  },
  async load(name) {
    const r = await fetch(`shaders/${name}.glsl`);
    if (!r.ok) throw new Error(`${name}.glsl: ${r.status}`);
    const source = await r.text();
    if (!this.g) this.start();
    const g = this.g, p = g.createProgram();
    const corners = `#version 300 es
out highp vec4 in_var_TEXCOORD0; out highp vec2 in_var_TEXCOORD1;
void main() { vec2 at = vec2(gl_VertexID & 1, gl_VertexID >> 1); in_var_TEXCOORD0 = vec4(1.0);
  in_var_TEXCOORD1 = vec2(at.x, 1.0 - at.y); gl_Position = vec4(at * 2.0 - 1.0, 0.0, 1.0); }`;
    for (const [type, code] of [[g.VERTEX_SHADER, corners], [g.FRAGMENT_SHADER, source]]) {
      const s = g.createShader(type);
      g.shaderSource(s, code), g.compileShader(s), g.attachShader(p, s);
    }
    g.linkProgram(p);
    if (!g.getProgramParameter(p, g.LINK_STATUS))
      throw new Error(g.getAttachedShaders(p).map(s => g.getShaderInfoLog(s)).join('') || g.getProgramInfoLog(p) || 'not linked');
    g.uniformBlockBinding(p, g.getUniformBlockIndex(p, 'type_Context'), 0);
    this.programs[name] = p;
    if (running && paused) draw();
  },
  draw(p, pixels, cols, lines, x, y, w, h) {
    const g = this.g;
    g.clearColor(0, 0, 0, 1), g.clear(g.COLOR_BUFFER_BIT);
    g.viewport(x, y, w, h), g.useProgram(p);
    const data = pixels.buffer ? new Uint8Array(pixels.buffer, pixels.byteOffset, pixels.length) : pixels;  // or a canvas
    g.texImage2D(g.TEXTURE_2D, 0, g.RGBA8, cols, lines, 0, g.RGBA, g.UNSIGNED_BYTE, data);
    g.bufferData(g.UNIFORM_BUFFER, new Float32Array([cols, lines, w / cols, h / lines, 0, 0, 1, 1]), g.DYNAMIC_DRAW);  // the shaders' Context
    g.drawArrays(g.TRIANGLE_STRIP, 0, 4);
  },
};

/* ---- sound: each frame's samples start where the last ended, at the game's own rate, so nothing is resampled here ---- */
const QUEUE = 3, MOST = 8;     // frames ahead: at first, and where it keeps running dry
let ahead = QUEUE, dry = 0;    // frames ahead now; the times it ran dry
let endsAt = 0;   // of the queued sound, in samples
function sound(hz) {
  if (ctx && hz && ctx.sampleRate !== hz) ctx.close().catch(() => {}), ctx = null;
  if (!ctx) {
    endsAt = 0;
    try { ctx = new AudioContext({sampleRate: hz || 48000, latencyHint: 'interactive'}); } catch (e) { console.warn('no sound:', e); ctx = null; }
  }
  ctx?.resume().catch(() => {});  // closed meanwhile: the next one plays
}
/* The sound of a frame made about so many samples longer, its pitch kept: a piece is played twice, joined where the
 * two are most alike. Its first and last samples stay, so it still fits its neighbours. */
const JOIN = 128;
function longer(sound, more) {
  const x = sound[0], n = x.length, at = n - JOIN;
  let back = 0, most = -Infinity;
  for (let b = Math.max(JOIN, more >> 1); b <= Math.min(at, Math.max(JOIN, more) * 2); b++) {
    let same = 0, power = 1e-9;
    for (let i = 0; i < JOIN; i += 4) same += x[at + i] * x[at - b + i], power += x[at - b + i] ** 2;
    same /= Math.sqrt(power);
    if (same > most) most = same, back = b;
  }
  return back ? sound.map(from => {
    const to = new Float32Array(n + back);
    to.set(from.subarray(0, at));
    for (let i = 0; i < JOIN; i++) to[at + i] = from[at + i] + (from[at - back + i] - from[at + i]) * i / JOIN;
    to.set(from.subarray(at - back + JOIN), at + JOIN);
    return to;
  }) : sound;
}
const queued = () => (endsAt / rate - ctx.currentTime) * fps;  // in frames
function queueSound(n) {
  if (!ctx || !n || ctx.state !== 'running' || queued() > 4 * ahead) return;  // that many: its clock stands still or lags
  let sound = Array.from({length: channels}, (_, c) => own(M.HEAPF32.subarray(M._web_samples(c) >> 2, (M._web_samples(c) >> 2) + n)));
  if (queued() < .3) {  // the first, or it ran dry: then on at once, and more ahead from now on
    if (endsAt) dry++, ahead = Math.min(ahead + 1, MOST);
    endsAt = Math.ceil((ctx.currentTime + (endsAt ? 1 : ahead) / fps) * rate);
  }
  const short = ahead - 1 - queued();  // too slow a scene or computer: what there is lasts longer
  if (short > 0) sound = longer(sound, Math.round(n * short / 2)), n = sound[0].length;
  const buffer = ctx.createBuffer(channels, n, rate);
  sound.forEach((samples, c) => buffer.copyToChannel(samples, c));
  const source = ctx.createBufferSource();
  source.buffer = buffer;
  source.connect(ctx.destination);
  source.start(endsAt / rate);
  endsAt += n;
}

/* ---- pacing: the game's rate by the display's clock; a frame more or less when the sound's clock drifts from it,
 * at most every half second: a clock that is plainly wrong must not set the game's speed ---- */
let last = 0, owed = 0, second = 0, frames = 0, nudged = 0;
let ticks = 0, emulating = 0, drawing = 0, slowest = 0;  // the stats', over a second
function tick(now) {
  requestAnimationFrame(tick);
  if (!running || paused) return;
  if (!last) { last = second = now; frames = ticks = emulating = drawing = slowest = 0; return; }
  const due = (now - last) / 1000 * fps;
  ticks++, slowest = Math.max(slowest, now - last);
  last = now;
  let n = 1;
  if (Math.abs(due - 1) > .03) owed += due, n = Math.floor(owed), owed -= n;  // else a display at the game's rate: one each
  if (ctx?.state === 'running' && endsAt && now - nudged > 500) {
    const q = queued();
    if (q > 0 && q < ahead / 2) n++, nudged = now;
    if (q > ahead + 1.5 && n) n--, nudged = now;
  }
  n = Math.min(n, 4);  // too slow a computer: slower, not ever further behind
  try {
    const pads = input();
    const a = performance.now();
    for (let i = 0; i < n; i++) queueSound(M._web_frame(...pads));
    if (!n) return;
    const b = performance.now();
    draw();
    emulating += b - a, drawing += performance.now() - b;
    frames += n;
    const why = text('web_halted');
    if (why) say(why, 0);
  } catch (e) { return crashed(e); }
  if (now - second >= 1000) {
    $('speed').textContent = Math.round(frames * 1e5 / (now - second) / fps) + '%';
    $('stats').textContent = `${(ticks * 1000 / (now - second)).toFixed(0)} Hz, slowest ${slowest.toFixed(0)} ms\n` +
      `emulation ${(emulating / frames).toFixed(1)} ms a frame, drawing ${(drawing / ticks).toFixed(1)} ms\n` +
      (ctx ? `sound ${ctx.state}, ${ctx.sampleRate} Hz, ${queued().toFixed(1)} of ${ahead} frames ahead, ran dry ${dry} times` : 'no sound');
    second = now, frames = ticks = emulating = drawing = slowest = 0;
  }
}

/* ---- the page ---- */
$('open').onclick = $('another').onclick = () => { if (running) pause(true); $('file').click(); };
$('file').onchange = () => { const files = [...$('file').files]; $('file').value = ''; openFiles(files); };
$('demo').onclick = async () => {
  try {
    const r = await fetch('demo/tobu.gb');
    if (!r.ok) throw new Error(r.status);
    openFiles([new File([await r.blob()], DEMO)]);
  } catch (e) { $('error').textContent = 'Could not get the game: ' + e.message; }
};
for (const [id, act] of Object.entries({
  pause: () => pause(!paused), save: saveState, load: loadState, reset: () => M._web_reset(),
  setup: openSettings, full: () => $('play').requestFullscreen(),
})) $(id).onclick = () => { $(id).blur(); act(); };
$('speed').onclick = () => { $('stats').hidden = !$('stats').hidden, $('speed').blur(); };
$('full').hidden = !$('play').requestFullscreen;  // iPhones have none
$('done').onclick = () => $('settings').close();
$('defaults').onclick = () => { controls = CONTROLS(), listening = null, storeControls(null), showControls(); };
$('again').onclick = () => { $('settings').close(), restart(); };
if (matchMedia('(pointer: coarse)').matches) document.body.classList.add('touch');
addEventListener('touchstart', () => document.body.classList.add('touch'), {passive: true});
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

/* ---- the program: with threads where the browser allows them, which it does for a page sent with two headers; the
 * site's server does not send them, so sw.js adds them, from the page's second loading on. Else without ---- */
async function threads() {
  if (navigator.hardwareConcurrency < 4) return false;
  if (!crossOriginIsolated) {
    if (!isSecureContext || !navigator.serviceWorker || sessionStorage.reloaded) return false;  // once: it did not help
  }
  if (!(await fetch('retrocast-threads.js', {method: 'HEAD'})).ok) return false;  // a build without them
  if (crossOriginIsolated) return true;
  await navigator.serviceWorker.register('sw.js');
  await navigator.serviceWorker.ready;
  sessionStorage.reloaded = 1;
  location.reload();
  return new Promise(() => {});
}
async function program(name) {
  await new Promise((ok, no) => document.head.append(element('script', '', {src: name, onload: ok, onerror: () => no(new Error(name + ' did not load'))})));
  return retrocast();
}

(async () => {
  try {
    const why = e => { console.warn('without threads:', e); };
    if (await threads().catch(why)) M = await program('retrocast-threads.js').catch(why);
    $('counted').hidden = !COUNTED;
    count('/play/', 'Play in the browser');  // here: not a second time for the reload
    M ??= await program('retrocast.js');
    M.FS.mkdir(DIR.slice(0, -1));
    await openStorage().catch(e => { console.warn(e); $('error').textContent = 'This browser gives no storage: saves last until the page closes.'; });
    const systems = text('web_systems').trim().split('\n').map(l => l.split('\t'));
    $('systems').textContent = systems.map(s => s[1]).join(' · ');
    $('which').append(...systems.map(([id, name]) => new Option(name, id)));
    $('open').disabled = $('demo').disabled = false;
    requestAnimationFrame(tick);
  } catch (e) { crashed(e); }
})();
