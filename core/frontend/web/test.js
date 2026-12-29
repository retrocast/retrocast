/* The web build without a browser: node core/frontend/web/test.js build/web/retrocast.js GAME [BIOS...]
 * Plays GAME twice, once with web_flush in the middle: the pictures and sound must be the same to the end, and stay
 * the same after a state is saved and loaded. */
'use strict';
const assert = require('assert'), crypto = require('crypto'), fs = require('fs'), path = require('path');
const [build, ...files] = process.argv.slice(2);
/* play.js's longer(): a tone keeps its pitch and its ends, with no jump where the pieces join. */
const source = fs.readFileSync(path.join(__dirname, 'play.js'), 'utf8').match(/^const JOIN[^]*?^}$/m)[0];
const longer = new Function(source + '\nreturn longer;')();
for (const more of [20, 200, 600]) {
  const tone = [440, 660].map(hz => Float32Array.from({length: 800}, (_, i) => Math.sin(i * 2 * Math.PI * hz / 48000)));
  const [a, b] = longer(tone, more), step = 2 * Math.PI * 440 / 48000;
  assert(a.length === b.length && a.length > 800 && a.length <= 800 + Math.max(more, 128) * 2, `${more}: ${a.length} samples`);
  assert(a[0] === tone[0][0] && a.at(-1) === tone[0][799], 'the ends changed');
  for (let i = 1; i < a.length; i++) assert(Math.abs(a[i] - a[i - 1]) < step * 1.1, `a jump at ${i}`);
}
assert.equal(longer([new Float32Array(100)], 50)[0].length, 100);  // too short to join
/* play.js's onDemand(): a disc's track in parts, the same bytes as the file, few parts kept, the next one fetched ahead. */
const reader = fs.readFileSync(path.join(__dirname, 'play.js'), 'utf8').match(/^const PART[^]*?^}$/m)[0];
const track = crypto.randomBytes((5 << 20) + 77);
let waits = 0;
const file = {size: track.length, slice: (a, b) => ({bytes: track.subarray(a, b), arrayBuffer: async () => new Uint8Array(track.subarray(a, b)).buffer})};
const read = new Function('readNow', reader + '\nreturn onDemand;')(blob => (waits++, new Uint8Array(blob.bytes)))(file);
const reads = async () => {
  const at = async (from, n) => {
    const to = new Int8Array(n + 8), got = read(null, to, 8, n, from), want = track.subarray(from, from + n);
    assert(got === want.length && !Buffer.compare(Buffer.from(to.buffer, 8, got), want), `${n} bytes at ${from}`);
    await new Promise(ok => setImmediate(ok));
  };
  for (let from = 0; from < track.length; from += 2352) await at(from, 2352);
  assert.equal(waits, 1, 'reading on waited');
  for (let i = 0; i < 300; i++) await at(crypto.randomInt(track.length), crypto.randomInt(1, 300000));
  await at(track.length, 10), await at(track.length + 5, 10);
};

(async () => {
  await reads();
  const run = async flush => {
    const M = await require(path.resolve(build))();
    const str = (f, types = [], args = []) => M.ccall(f, 'string', types, args);
    M.FS.mkdir('/games');
    for (const f of files) M.FS.writeFile('/games/' + path.basename(f), fs.readFileSync(f));
    assert.equal(str('web_open', ['string', 'string'], ['/games/' + path.basename(files[0]), '']), '');
    const play = (from, to) => {
      const h = crypto.createHash('sha256');
      let sound = 0;
      for (let i = from; i < to; i++) {
        const n = M._web_frame(i % 200 < 6 ? 8 : 0, 0, 0, 0, 0, 0), at = M._web_samples(0) >> 2;
        M._web_draw(0);
        const p = M._web_picture();
        h.update(M.HEAPU8.subarray(p, p + M._web_pic_w() * M._web_pic_h() * 4));
        if (i >= from + 30) h.update(M.HEAPU8.subarray(at * 4, (at + n) * 4));  // the Game Boy's sound settles after a load
        sound += n;
      }
      assert(Math.abs(sound / (to - from) * M._web_fps() / M._web_rate() - 1) < .02, 'the sound does not fit the frame rate');
      assert.equal(str('web_halted'), '');
      return h.digest('hex');
    };
    const before = play(0, 900);
    if (flush) assert.equal(M._web_flush(), 1);
    const after = play(900, 1200);
    assert.equal(str('web_state_save'), 'state saved');
    const on = play(1200, 1400);
    assert.equal(str('web_state_load'), 'state loaded');
    assert.equal(play(1200, 1400), on, 'a loaded state does not go on the same');
    M._web_close();
    return [before, after, on];
  };
  assert.deepEqual(await run(true), await run(false), 'web_flush changed the game');
  console.log('ok', path.basename(files[0]));
})().catch(e => { console.error(path.basename(files[0]), e.message); process.exit(1); });
