/* The page's side of rsp_web.c: makes a WebAssembly module of the RSP code a game ran, a function per region. An
 * instruction's code is not written here: it is this program's own compiled function for its kind, copied out of our
 * .wasm with the instruction word as a constant. The browser's compiler folds the decoding away.
 * What the functions do, and why, is recomp/rsp_recomp.c's. */
Module.rsp = (() => {
  const I32 = 0x7f, I64 = 0x7e;
  const PARTS = ['pay', 'turn', 'leave', 'link', 'jump', 'halted', 'write', 'read', 'stop', 'taken', 'at'];  // rsp_web.c's
  const PLAIN = 0, BRANCH = 1, JUMP = 2, CALL = 3, RETURN = 4, CALL_REGISTER = 5, COP0 = 6, BREAK = 7;     // rsp_code.h's
  const SHAPE = 7168, TIMED = 20;                                // the sizes of rsp_shape and rsp_timed
  let own = null;                                                // our .wasm, read: a promise
  const spare = [];                                              // the table's runs of slots that no module has now: [first, count]
  let used = [0, 0];

  /* -- reading ------------------------------------------------------------------------------------------------------ */

  function reader(b, at = 0) {
    const r = {b, at,
      u() { let v = 0, s = 0, c; do { c = b[r.at++], v += (c & 127) * 2 ** s, s += 7; } while (c & 128); return v; },
      s() { let v = 0, s = 0, c; do { c = b[r.at++], v |= (c & 127) << s, s += 7; } while (c & 128); return s < 32 && c & 64 ? v | -1 << s : v; },
      skip() { while (b[r.at++] & 128); },
      list(f) { return Array.from({length: r.u()}, f); },
      name() { const n = r.u(); r.at += n; return String.fromCharCode(...b.subarray(r.at - n, r.at)); },
    };
    return r;
  }

  /* The file may be another version by now, whose functions are not ours to run: the linker's --build-id tells */
  async function fetched() {
    const p = read(new Uint8Array(await readAsync(findWasmBinary())));
    if (new Uint8Array(WebAssembly.Module.customSections(wasmModule, 'build_id')[0]).join() !== p.build) throw new Error('the page has a newer version');
    return p;
  }

  /* our functions by number and by their slot in the table */
  function read(bytes) {
    const r = reader(bytes, 8), types = [], funcs = [], bodies = [], slots = [], places = new Map();
    let imported = 0, build;
    const offset = () => { if (bytes[r.at++] !== 0x41) throw new Error('an unknown element segment'); const v = r.s(); r.at++; return v; };
    while (r.at < bytes.length) {
      const id = bytes[r.at++], size = r.u(), end = r.at + size;
      if (id === 0 && r.name() === 'build_id') build = bytes.subarray(r.at, end).join();
      if (id === 1) r.list(() => {
        if (bytes[r.at++] !== 0x60) throw new Error('an unknown type');
        types.push({params: r.list(() => bytes[r.at++]), results: r.list(() => bytes[r.at++])});
      });
      if (id === 2) r.list(() => {
        r.name(), r.name();
        const kind = bytes[r.at++];
        if (kind === 0) funcs.push(r.u()), imported++;
        else if (kind === 3) r.at += 2;
        else {
          if (kind === 1) r.at++;
          const flags = r.u();
          r.skip();
          if (flags & 1) r.skip();
        }
      });
      if (id === 3) r.list(() => funcs.push(r.u()));
      if (id === 9) r.list(() => {
        if (r.u() !== 0) throw new Error('an unknown element segment');
        let at = offset();
        r.list(() => { const f = r.u(); slots[at] = f; if (!places.has(f)) places.set(f, at); at++; });
      });
      if (id === 10) r.list(() => { const n = r.u(); bodies.push([r.at, r.at + n]); r.at += n; });
      r.at = end;
    }
    return {bytes, build, types, slots, places, known: new Map(), type: f => types[funcs[f]], body: f => bodies[f - imported]};
  }

  /* A function's instructions, for copy(): op, its bytes b, and what copy() has to know. Null: it can only be called. */
  function pieces(p, f) {
    if (p.known.has(f)) return p.known.get(f);
    const b = p.bytes, [from, to] = p.body(f), r = reader(b, from), type = p.type(f);
    const locals = [...type.params], out = [], writes = new Set(), set = new Map(), late = new Set();
    r.list(() => { const n = r.u(), t = b[r.at++]; for (let i = 0; i < n; i++) locals.push(t); });
    const frames = [{op: 0x02, writes: new Set()}];
    let good = true, returns = false;
    const goes = label => { if (label === frames.length - 1) returns = true; return label; };
    while (good && r.at < to) {
      const at = r.at, op = b[r.at++], x = {op};
      if (op >= 0x02 && op <= 0x04) {
        if (b[r.at] < 0x40) good = false;                        // a type of its own
        r.at++;
        x.writes = new Set();                                    // the locals written until its end
        frames.push(x);
      } else if (op === 0x0b) {
        const frame = frames.pop();
        frame.ended = true;
        if (frames.length) for (const n of frame.writes) frames.at(-1).writes.add(n);
        else x.last = true;
      } else if (op === 0x05) frames.at(-1).arm = 1;
      else if (op === 0x0c || op === 0x0d) x.label = goes(r.u());
      else if (op === 0x0e) x.labels = r.list(() => goes(r.u())).concat(goes(r.u()));
      else if (op === 0x0f) x.label = goes(frames.length - 1);
      else if (op === 0x10) { x.call = r.u(); if (!p.places.has(x.call)) good = false; }
      else if (op >= 0x20 && op <= 0x22) {
        const n = x.local = r.u(), first = set.get(n);
        /* a local is set before it is read if its first set comes before, in a block that has not ended */
        if (op === 0x20) { if (!first || first.frame.ended || first.arm !== first.frame.arm) late.add(n); }
        else {
          writes.add(n), frames.at(-1).writes.add(n);
          if (!first) set.set(n, {frame: frames.at(-1), arm: frames.at(-1).arm});
        }
      } else if (op >= 0x28 && op <= 0x3e) r.skip(), x.offset = r.u();
      else if (op === 0x41) x.value = r.s();
      else if (op === 0x42) r.skip();
      else if (op === 0x43) r.at += 4;
      else if (op === 0x44) r.at += 8;
      else if (op === 0xfc) {
        const sub = r.u();
        if (sub === 10) r.at += 2;
        else if (sub === 11) r.at++;
        else if (sub > 7) good = false;
      } else if (op === 0xfd) {
        const sub = r.u();
        if (sub < 12 || sub === 92 || sub === 93) r.skip(), r.skip();
        else if (sub < 14) r.at += 16;
        else if (sub >= 21 && sub <= 34) r.at++;
        else if (sub >= 84 && sub <= 91) r.skip(), r.skip(), r.at++;
      } else if (!(op < 2 || op === 0x1a || op === 0x1b || (op >= 0x45 && op <= 0xc4))) good = false;
      x.b = b.subarray(at, r.at);
      out.push(x);
    }
    const is = good ? {locals, out, writes, late, returns, params: type.params.length, result: type.results[0]} : null;
    p.known.set(f, is);
    return is;
  }

  /* -- writing ------------------------------------------------------------------------------------------------------ */

  const u = v => { const o = []; do { const c = v % 128; v = Math.floor(v / 128); o.push(v ? c | 128 : c); } while (v); return o; };
  const s = v => { v |= 0; const o = []; for (;;) { const c = v & 127; v >>= 7; if ((v === 0 && !(c & 64)) || (v === -1 && c & 64)) return o.push(c), o; o.push(c | 128); } };
  const constant = v => Object.assign([0x41, ...s(v)], {value: v | 0});
  const local = n => [0x20, ...u(n)];

  function sink() {
    let b = new Uint8Array(1 << 16), n = 0;
    return {
      put(x) {
        while (n + x.length > b.length) { const more = new Uint8Array(b.length * 2); more.set(b); b = more; }
        b.set(x, n), n += x.length;
      },
      get bytes() { return b.subarray(0, n); },
    };
  }

  /* What an i32 instruction makes of two constants, or one */
  const TWO = {0x46: (a, b) => a === b, 0x47: (a, b) => a !== b, 0x48: (a, b) => a < b, 0x49: (a, b) => a >>> 0 < b >>> 0, 0x4a: (a, b) => a > b,
    0x4b: (a, b) => a >>> 0 > b >>> 0, 0x4c: (a, b) => a <= b, 0x4d: (a, b) => a >>> 0 <= b >>> 0, 0x4e: (a, b) => a >= b, 0x4f: (a, b) => a >>> 0 >= b >>> 0,
    0x6a: (a, b) => a + b, 0x6b: (a, b) => a - b, 0x6c: Math.imul, 0x71: (a, b) => a & b, 0x72: (a, b) => a | b, 0x73: (a, b) => a ^ b,
    0x74: (a, b) => a << b, 0x75: (a, b) => a >> b, 0x76: (a, b) => a >>> b};
  const ONE = {0x45: a => !a, 0xc0: a => a << 24 >> 24, 0xc1: a => a << 16 >> 16};
  const NOTHING = [0x6a, 0x6b, 0x72, 0x73, 0x74, 0x75, 0x76];    // with 0 on the right

  /* Puts a function's instructions into o, with what its constants decide worked out: `map` gives a local's number here, or null for a
   * parameter that stays as it is, args[i]. zero: the address of a word that is always 0. */
  function copy(o, is, args, map, call, zero) {
    let known = new Map(), dead = -1;                            // locals that hold a constant; dead: blocks open in code that never runs
    const on = [], frames = [];                                  // on: constants on top of the stack, not written yet
    const flush = () => { for (const v of on) o.put(constant(v)); on.length = 0; };
    const without = writes => { const m = new Map(known); for (const n of writes) m.delete(n); return m; };
    is.locals.forEach((t, i) => {
      if (i < is.params) { if (map[i] !== null && args[i].value !== undefined) known.set(i, args[i].value); }
      else if (t === I32) known.set(i, 0);
    });
    for (const x of is.out) {
      const op = x.op;
      if (dead >= 0) {
        if (op >= 0x02 && op <= 0x04) dead++;
        else if (op === 0x0b && dead) dead--;
        else if ((op === 0x0b || op === 0x05) && !dead) dead = -1;
        if (dead >= 0 || (op !== 0x0b && op !== 0x05)) continue;
      }
      if (op === 0x41) on.push(x.value);
      else if (op === 0x20) {
        const v = map[x.local] === null ? args[x.local].value : known.get(x.local);
        if (v !== undefined) on.push(v);
        else flush(), o.put(map[x.local] === null ? args[x.local] : local(map[x.local]));
      } else if (op === 0x21 || op === 0x22) {
        if (on.length) {
          const v = on.pop();
          known.set(x.local, v);
          o.put(constant(v)), o.put([0x21, ...u(map[x.local])]);
          if (op === 0x22) on.push(v);
        } else known.delete(x.local), o.put([op, ...u(map[x.local])]);
      } else if (TWO[op] && on.length > 1) { const b = on.pop(), a = on.pop(); on.push(TWO[op](a, b) | 0); }
      else if (ONE[op] && on.length) on.push(ONE[op](on.pop()) | 0);
      else if (on.length && on.at(-1) === 0 && NOTHING.includes(op)) on.pop();
      else if (op === 0x1a && on.length) on.pop();
      else if (op === 0x1b && on.length > 1) {                   // select; what is below may not be a constant
        const which = on.pop(), b = on.pop();
        if (!which) { if (on.length) on.pop(); else o.put([0x1a]); on.push(b); }
      } else if (op === 0x28 && on.length && (on.at(-1) >>> 0) + x.offset === zero) on.pop(), on.push(0);
      else if (op >= 0x02 && op <= 0x04) {
        const v = op === 0x04 ? on.pop() : undefined;
        flush();
        o.put(v === undefined ? x.b : [0x02, x.b[1]]);           // a decided `if`: a block with the arm that runs
        const before = without(x.writes);
        frames.push({after: before, arm: known, v});
        if (op === 0x03) known = before;
        if (v === 0) dead = 0;
      } else if (op === 0x05) {
        const f = frames.at(-1);
        flush();
        known = new Map(f.arm);
        if (f.v === undefined) o.put(x.b);
        else if (f.v) dead = 0;
      } else if (op === 0x0b) {
        flush();
        if (!x.last) o.put(x.b), known = frames.pop().after;
        else if (is.returns) o.put(x.b);
      } else if (op === 0x0c || op === 0x0f) flush(), o.put([0x0c, ...u(x.label)]), dead = 0;
      else if (op === 0x0d && on.length) { if (on.pop()) flush(), o.put([0x0c, ...u(x.label)]), dead = 0; }
      else if (op === 0x0e && on.length) { const v = on.pop() >>> 0; flush(), o.put([0x0c, ...u(x.labels[Math.min(v, x.labels.length - 1)])]), dead = 0; }
      else {
        flush();
        o.put(x.call === undefined ? x.b : [0x10, ...u(call(x.call))]);
        if (op === 0x00 || op === 0x0e) dead = 0;
      }
    }
  }

  /* A region's function: (n, until) -> bool */
  function region(p, part, imports, shape, time, address, machine, zero) {
    const word = new Uint32Array(shape.buffer, shape.byteOffset, 1024);
    const flow = shape.subarray(4096, 5120), head = shape.subarray(5120, 6144), count = shape.subarray(6144, 7168);
    const o = sink(), types = [I32, I32, I32], UNTIL = 1, TO = 2, TAKEN = 3, T = 4;  // the locals, their types from TO on; T: the stretch's rsp_timed
    const pools = new Map();                                     // more, for the copied functions: by type
    const inline = (f, args) => {                                // args: code that leaves the value; it may be run several times
      const is = pieces(p, f);
      if (!is) {
        args.forEach(o.put);
        o.put([0x10, ...u(imports.of(f))]);
        return;
      }
      const taken = new Map(), map = is.locals.map((t, i) => {
        if (i < is.params && !is.writes.has(i)) return null;
        const n = taken.get(t) ?? 0, pool = pools.get(t) ?? pools.set(t, []).get(t);
        taken.set(t, n + 1);
        if (pool.length === n) pool.push(types.push(t) + 1);
        return pool[n];
      });
      map.forEach((n, i) => {
        if (n === null || (i >= is.params && !is.late.has(i))) return;
        const t = is.locals[i];
        o.put(i < is.params ? args[i] : t === I32 ? [0x41, 0] : t === I64 ? [0x42, 0] : t === 0x7d ? [0x43, 0, 0, 0, 0] : t === 0x7c ? [0x44, 0, 0, 0, 0, 0, 0, 0, 0]
          : [0xfd, 12, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0]);
        o.put([0x21, ...u(n)]);
      });
      if (is.returns) o.put([0x02, is.result ?? 0x40]);
      copy(o, is, args, map, imports.of, zero);
    };
    const n = constant(machine);                                 // there is one: its registers' places are constants
    const leave = to => { inline(part.leave, [n, to]); o.put([0x41, 0, 0x0f]); };
    const plain = w => { if (w && w >>> 26 !== 1) inline(p.slots[_rsp_web_kind(w)], [n, constant(w)]); };
    const cop0 = w => {
      const rs = w >>> 21 & 31;
      if (rs === 4 || rs === 0) inline(rs ? part.write : part.read, [n, constant(w >>> 11 & 15), constant(w >>> 16 & 31)]);
    };
    const slot = w => flow_of(w) === COP0 ? cop0(w) : plain(w);
    const flow_of = w => w >>> 26 === 0x10 ? COP0 : PLAIN;       // only for a delay slot: rsp_slot
    const halts = w => w >>> 26 === 0x10 && (w >>> 21 & 31) === 4;

    const labels = [], entry = [], start = [];                   // entry: past the stretch's pay; start: before it
    for (let i = 0; i < 1024; i++) {
      if (!count[i]) continue;
      if (head[i]) start[i] = labels.push(i) - 1;
      entry[i] = labels.push(i) - 1;
    }
    if (!labels.length) return {types, code: new Uint8Array([0x41, 1, 0x0b])};
    let closed = 0, inner = 0;                                   // blocks closed, and ifs open here
    const loop = () => labels.length - closed + inner;
    const go = (to, from) => {
      to &= 1023;
      if (!count[to] || !head[to]) leave(constant(to * 4));
      else if (to > from) o.put([0x0c, ...u(start[to] - closed + inner)]);
      else o.put([...constant(to), 0x21, TO, 0x0c, ...u(loop())]);
    };
    const when = (code, then) => { o.put(code), o.put([0x04, 0x40]), inner++, then(), inner--, o.put([0x0b]); };
    const timed = i => constant(time + i * TIMED);
    const pay = (t, at, many) => { inline(part.pay, [n, t, at, many, local(UNTIL)]); o.put([0x04, 0x40, 0x41, 1, 0x0f, 0x0b]), o.put(t), o.put([0x21, T]); };
    const halt = to => { inline(part.halted, [n]); when([], () => leave(to)); };

    inline(part.at, [n]);
    o.put([0x21, TO, 0x03, 0x40]);
    for (const _ of labels) o.put([0x02, 0x40]);
    const to = local(TO), many = [...to, 0x2d, 0, ...u(address + 6144)], pc = [...to, 0x41, 2, 0x74];
    when([...many, 0x45], () => leave(pc));
    pay([...to, ...constant(TIMED), 0x6c, ...constant(time), 0x6a], pc, many);
    const first = count.findIndex(c => c), last = count.findLastIndex(c => c);
    o.put([...to, ...constant(first), 0x6b, 0x0e, ...u(last - first)]);
    for (let i = first; i <= last; i++) o.put(u(entry[i] ?? 0));  // what is not run from has left above

    for (let i = first; i <= last; i++) {
      if (!count[i]) continue;
      if (head[i]) {
        o.put([0x0b]), closed++;
        pay(timed(i), constant(4 * i), constant(count[i]));
      }
      o.put([0x0b]), closed++;
      const w = word[i], rt = w >>> 16 & 31, link = 4 * i + 8 & 0xfff, there = i + 1 + (w << 16 >> 16) & 1023;
      if (flow[i] === PLAIN) {
        plain(w);
        if (count[i] === 1) go(i + 1, i);
      } else if (flow[i] === COP0) {
        cop0(w);
        if (halts(w)) halt(constant(4 * i + 4 & 0xffc));
        go(i + 1, i);
      } else if (flow[i] === BREAK) {
        inline(part.stop, [n]);
        leave(constant(4 * i + 4 & 0xffc));
      } else if (flow[i] === BRANCH) {
        inline(part.taken, [n, constant(w)]);
        o.put([0x21, TAKEN]);
        if (w >>> 26 === 1 && rt & 16) inline(part.link, [n, constant(31), constant(link)]);
        slot(word[i + 1]);
        when(local(TAKEN), () => {
          inline(part.turn, [n, local(T), constant(there & 1)]);
          if (halts(word[i + 1])) halt(constant(4 * there));
          go(there, i);
        });
        if (halts(word[i + 1])) halt(constant(4 * i + 8 & 0xffc));
        go(i + 2, i);
      } else if (flow[i] === JUMP || flow[i] === CALL) {
        if (flow[i] === CALL) inline(part.link, [n, constant(31), constant(link)]);
        slot(word[i + 1]);
        inline(part.turn, [n, local(T), constant(w & 1)]);
        if (halts(word[i + 1])) halt(constant(4 * (w & 1023)));
        go(w, i);
      } else {
        inline(part.jump, [n, constant(w >>> 21 & 31)]);
        o.put([0x21, TAKEN]);
        if (flow[i] === CALL_REGISTER && w >>> 11 & 31) inline(part.link, [n, constant(w >>> 11 & 31), constant(link)]);
        slot(word[i + 1]);
        inline(part.turn, [n, local(T), [...local(TAKEN), 0x41, 2, 0x76, 0x41, 1, 0x71]]);
        if (halts(word[i + 1])) leave(local(TAKEN));
        else o.put([...local(TAKEN), 0x41, 2, 0x76, 0x21, TO, 0x0c, ...u(loop())]);
      }
    }
    o.put([0x0b, 0x00, 0x0b]);
    return {types, code: o.bytes};
  }

  /* The regions as one module, its bytes and what it imports from the table */
  async function assemble(p, parts, shapes, time, address, machine, zero) {
    const part = Object.fromEntries(PARTS.map((name, i) => [name, p.slots[parts[i]]])), numbers = new Map();
    const imports = {of(f) { if (!numbers.has(f)) numbers.set(f, numbers.size); return numbers.get(f); }};
    const many = shapes.length / SHAPE, codes = [];
    let since = performance.now();
    for (let k = 0; k < many; k++) {
      const is = region(p, part, imports, shapes.subarray(k * SHAPE, (k + 1) * SHAPE), time + k * 1024 * TIMED, address + k * SHAPE, machine, zero);
      if (performance.now() - since > 4) await new Promise(r => setTimeout(r, 0)), since = performance.now();  // the game goes on in between
      codes.push([[...u(is.types.length), ...is.types.flatMap(t => [1, t])], is.code]);
    }
    const o = sink(), section = (id, content) => { o.put([id, ...u(content.length)]), o.put(content); };
    const name = x => [...u(x.length), ...[...x].map(c => c.charCodeAt(0))], functions = [...numbers.keys()];
    const type = t => [0x60, ...u(t.params.length), ...t.params, ...u(t.results.length), ...t.results];
    const least = u(HEAPU8.length / 65536);                      // so an address in it needs no check
    const memory = wasmMemory.buffer instanceof ArrayBuffer ? [0, ...least] : [3, ...least, ...u(32768)];  // -sMAXIMUM_MEMORY's pages
    o.put([0, 0x61, 0x73, 0x6d, 1, 0, 0, 0]);
    section(1, [...u(functions.length + 1), ...type({params: [I32, I64], results: [I32]}), ...functions.flatMap(f => type(p.type(f)))]);
    section(2, [...u(functions.length + 1), ...name('e'), ...name('m'), 2, ...memory, ...functions.flatMap((f, i) => [...name('e'), ...name('f' + i), 0, ...u(i + 1)])]);
    section(3, [...u(many), ...Array(many).fill(0)]);
    section(7, [...u(many), ...codes.flatMap((c, k) => [...name('r' + k), 0, ...u(functions.length + k)])]);
    const code = sink();
    code.put(u(many));
    for (const [locals, body] of codes) code.put(u(locals.length + body.length)), code.put(locals), code.put(body);
    section(10, code.bytes);
    const e = {m: wasmMemory};
    functions.forEach((f, i) => { e['f' + i] = wasmTable.get(p.places.get(f)); });
    return {bytes: o.bytes, e, many};
  }

  return {
    compile(id, regions, shape, time, parts, machine, zero) {
      const shapes = HEAPU8.slice(shape, shape + regions * SHAPE), slots = HEAPU32.slice(parts >> 2, (parts >> 2) + PARTS.length);
      (async () => {
        own ??= fetched();
        const {bytes, e, many} = await assemble(await own, slots, shapes, time, shape, machine, zero);
        const {instance} = await WebAssembly.instantiate(bytes, {e});
        let i = spare.findIndex(([, n]) => n >= many);
        const run = i < 0 ? [wasmTable.grow(many), many] : spare.splice(i, 1)[0];
        for (let k = 0; k < many; k++) wasmTable.set(run[0] + k, instance.exports['r' + k]);
        const old = _rsp_web_ready(id, run[0]) ? used : run;
        if (old === used) used = run;
        if (old[1]) spare.push(old);
      })().catch(e => { console.warn('RSP code:', e); _rsp_web_ready(id, 0); });
    },
  };
})();
