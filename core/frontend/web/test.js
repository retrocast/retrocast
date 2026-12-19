/* The web build without a browser: node core/frontend/web/test.js build/web/retrocast.js GAME [BIOS...]
 * Plays GAME twice, once with web_flush in the middle: the pictures and sound must be the same to the end, and stay
 * the same after a state is saved and loaded. */
'use strict';
const assert = require('assert'), crypto = require('crypto'), fs = require('fs'), path = require('path');
const [build, ...files] = process.argv.slice(2);
(async () => {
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
