/* The page's compiler for the RSP (rsp_web.c), without a browser: node systems/n64/web/test.js build-web/sys_n64/n64_web_test.js
 * Random microcode compiled while it runs, with overlays that come and go, must do what the interpreter does. */
'use strict';
const assert = require('assert'), path = require('path');
(async () => {
  const M = await require(path.resolve(process.argv[2]))();
  let made = 0;
  const compile = M.rsp.compile;
  M.rsp.compile = (...a) => { made++, compile(...a); };
  console.warn = (...a) => { throw new Error(a.join(' ')); };
  assert.equal(M._web_begin(), 0);
  const share = async (from, to) => {
    const before = [M._web_interpreted(), M._web_ran()];
    for (let t = from; t < to; t++) {
      assert.equal(M._web_task(t), 0);
      await new Promise(r => setImmediate(r));                   // where a module is taken in
    }
    return (M._web_interpreted() - before[0]) / (M._web_ran() - before[1]);
  };
  await share(0, 1000);
  assert(made >= 3, `${made} modules for 3 overlays`);
  const left = await share(1000, 1500);
  assert(left < .5, `${(left * 100).toFixed(1)}% interpreted`);
  console.log(`ok ${made} modules, ${(left * 100).toFixed(1)}% interpreted`);
  process.exit(0);
})().catch(e => { console.error(e); process.exit(1); });
