/* The page's side of hle_web.c: fast graphics (runtime/hle.h) with WebGL 2. The picture is Module.card's canvas, as rdp_web.js's.
 * An image's first row is at GL's bottom, so the console's coordinates are GL's; `show` turns the picture over. */
Module.hle = (() => {
  const VERTEX = 44, DRAW = 22, PIPELINE = 36;                   // bytes; words; bytes
  const PARTS = {at: [4, 0], st: [2, 16], shade: [4, 24], prim: [4, 28], env: [4, 32], fog: [4, 36], more: [4, 40]};  // a vertex's: how many, from which byte
  /* `w`'s vectors: a combiner's step has 27, three for each of its inputs' colour and alpha, and three for a colour made of an alpha */
  const STEP = 27, BLEND = 2 * STEP, FLAGS = BLEND + 6, WEIGHTS = FLAGS + 3;
  let gl = null, canvas, clamps, times, rows, vertices, corners, samplers, programs, blank, shows, paints, images, textures, pipelines, depths, small, now, shown, copy = new Uint8Array(0);

  /* The core's bytes: of the threads' shared memory, which WebGL does not take, a copy */
  function bytes(at, size) {
    const all = HEAPU8.subarray(at, at + size);
    if (all.buffer instanceof ArrayBuffer) return all;
    if (copy.length < size) copy = new Uint8Array(size);
    copy.set(all);
    return copy.subarray(0, size);
  }

  /* All of a list's at once: a browser may make them side by side */
  function link(shaders) {
    const made = shaders.map(texts => {
      const p = gl.createProgram();
      texts.forEach((text, i) => {
        const s = gl.createShader(i ? gl.FRAGMENT_SHADER : gl.VERTEX_SHADER);
        gl.shaderSource(s, '#version 300 es\n' + text), gl.compileShader(s), gl.attachShader(p, s);
      });
      Object.keys(PARTS).forEach((n, i) => gl.bindAttribLocation(p, i, n));
      gl.linkProgram(p);
      return p;
    });
    for (const p of made) if (!gl.getProgramParameter(p, gl.LINK_STATUS)) console.error('fast graphics:', gl.getProgramInfoLog(p), gl.getAttachedShaders(p).map(s => gl.getShaderInfoLog(s)));
    return made;
  }

  /* The RDP's shade is linear on the screen: times w (k) here, and divided by it there */
  const CORNER = `uniform vec2 size;
uniform highp float nearer;                    // added to the depth: a decal's, for what is far
in vec4 at, shade, prim, env, fog, more;
in vec2 st;
out highp vec2 v_st;
out highp vec4 v_shade;
out highp float v_k;
out mediump vec4 v_prim, v_env, v_fog, v_more;
void main() {
  highp float z = at.z / at.w, much = nearer * (z < .5 ? 16. : z < .75 ? 8. : z < .875 ? 4. : 1.);  // as rdp.c's depth_test
  gl_Position = vec4(at.xy * size - at.w, (at.z + much * at.w) * 2. - at.w, at.w);
  v_k = at.w;
  v_st = st, v_shade = shade * v_k, v_prim = prim, v_env = env, v_fog = fog, v_more = more;
}`;

  /* One shader for all that the combiner and the blender can do: their inputs are sums, and `w` says how much of what.
   * So none is made while a game plays, which stops it for a tenth of a second on some phones. */
  const PIXEL = `precision mediump float;
uniform mediump sampler2D picture, picture1;
uniform vec4 w[${WEIGHTS}];
uniform highp vec4 st1, lod;
uniform highp float seed;                      // another for each draw's noise
in highp vec2 v_st;
in highp vec4 v_shade;
in highp float v_k;
in vec4 v_prim, v_env, v_fog, v_more;
out vec4 color;
vec4 numbers;                                  // 1, the levels' fraction, the primitive's, noise
const float LESS = 255. / 256., MOST = 31. / 32.;  // the RDP multiplies by 256ths, and its blender by 32nds, of which 255 are too few
vec3 rgb(mat4 m, int i) { return (m * w[i]).rgb + v_prim.rgb * w[i + 1].x + v_env.rgb * w[i + 1].y + dot(numbers, w[i + 2]); }
float alpha(vec4 m, int i) { return dot(m, w[i]) + v_prim.a * w[i + 1].x + v_env.a * w[i + 1].y + dot(numbers, w[i + 2]); }
vec4 step_of(int i, vec4 c, vec4 texel, vec4 texel1, vec4 shade) {
  mat4 m = mat4(c, texel, texel1, shade);
  vec4 a = vec4(c.a, texel.a, texel1.a, shade.a);
  return vec4((rgb(m, i) - rgb(m, i + 6)) * (rgb(m, i + 12) + alpha(a, i + 24)) * LESS + rgb(m, i + 18),
              (alpha(a, i + 3) - alpha(a, i + 9)) * alpha(a, i + 15) * LESS + alpha(a, i + 21));
}
/* As rdp.c's: new for each draw, or a shape that grows through it would show a pattern that stands still (Kirby 64) */
float grain(highp uint x, highp uint y, highp uint p) {
  for (int i = 0; i < 3; ++i) {
    highp uint a = (x >> 8 ^ y) * 1103515245u, b = (y >> 8 ^ p) * 1103515245u, c = (p >> 8 ^ x) * 1103515245u;
    x = a, y = b, p = c;
  }
  return float(x >> 16 & 255u) / 256.;
}
void main() {
  vec4 shade = v_shade / v_k, texel1 = vec4(0), c = vec4(0), flags = w[${FLAGS}], texel;
  float noise = flags.w > 0. ? grain(uint(gl_FragCoord.x), uint(gl_FragCoord.y), uint(seed)) : 0.;
  numbers = vec4(1. / LESS, 0, v_more.y, noise);
  highp vec2 at = v_st - .5 * v_more.z * (dFdx(v_st) + dFdy(v_st)), at1 = at * st1.xy + st1.zw;  // a corner's (hle_vertex), or its middle's
#ifdef LOD
  highp vec2 x = abs(dFdx(v_st)) * lod.xy, y = abs(dFdy(v_st)) * lod.xy;
  highp float far = floor(max(max(x.x, x.y), max(y.x, y.y)));    // 32nds of a texel to the next pixel
  vec4 kind = w[${FLAGS + 2}];                 // levels, detail, sharpen
  bool near = far < 32., own = kind.y + kind.z > 0.;
  float level = near ? 0. : floor(log2(far / 32.) + .0005);
  bool last = near ? lod.z == 0. : level >= lod.z;
  numbers.y = far >= 16384. || last && !own ? 1. : near ? own ? max(far, lod.w) / 32. - kind.z : 0. : far / 32. / exp2(level) - 1.;
  if (last) level = lod.z;
  if (kind.x > 0.) {
    texel = near && kind.y > 0. ? textureLod(picture, at, 0.) : textureLod(picture1, at1, level);
    texel1 = textureLod(picture1, at1, last || near && kind.z == 0. ? level : level + 1.);
  } else
#endif
  {
    texel = textureLod(picture, at, 0.);
    if (flags.y > 0.) texel1 = textureLod(picture1, at1, 0.);
  }
  if (flags.x > 0.) c = step_of(0, c, texel, texel1, shade);
  c = step_of(${STEP}, c, texel, texel1, shade);
  c = clamp(c + 4. * step(c, vec4(-.504)) - 4. * step(1.504, c), 0., 1.);  // 9 bits of the RDP's: hle.hlsl
#ifdef DROPS
  vec4 least = w[${FLAGS + 1}];                // of alpha: the vertices', a number, noise
  float grit = least.w < 1. ? .002 : .0157;    // alpha's dither, 0 to 7 of 255, comes before the test: here its mean
  if (c.a < max(v_more.x * least.x - grit, least.y) || c.a < noise * least.z) discard;
#endif
  vec4 o = vec4(c.rgb, 0);                     // and how much of the image's colour
  for (int i = ${BLEND}; i < ${FLAGS}; i += 3) {
    float whole = i > ${BLEND} && c.a > .998 ? 1. : c.a * (i > ${BLEND} ? w[${FLAGS + 1}].w : MOST);
    float a = dot(vec4(whole, v_fog.a * MOST, shade.a * MOST, 1), w[i + 2]), b = (1. - a) * w[i].w + w[i + 1].w;
    o = (o * w[i].x + vec4(v_fog.rgb * w[i].z, w[i].y)) * a + (o * w[i + 1].x + vec4(v_fog.rgb * w[i + 1].z, w[i + 1].y)) * b;
  }
  /* The 32nd of the image that is left behind an opaque pixel: 16 bits cut it off without dithering, but a bright pixel needs it to stay bright */
  if (o.a < w[${FLAGS + 2}].w) o.a *= min(o.r, min(o.g, o.b));
  color = vec4(o.rgb * flags.z, 1. - o.a);
}`;

  /* hle_pipeline's bytes as `w`, and what the page itself has to know of them */
  function weights(at) {
    const b = HEAPU8.slice(at, at + PIPELINE), w = new Float32Array(WEIGHTS * 4);
    const [two, blends, second, test, cut, lod, bits, dither] = b.subarray(24, 32), [k4, k5] = new Int16Array(b.buffer, 32, 2);
    let noise = test === 2;
    for (let i = 0; i < 16; ++i) {                               // the inputs a to d: a step's colour, the other's; their alphas
      const x = b[i], step = (i >> 2 & 1) * STEP, from = (step + (i & 3) * 6 + (i >> 3) * 3) * 4;
      if (x < 12) w[from + x] = 1, noise ||= x === 11;
      else if (x < 14) w[from + 8] = (x === 12 ? k4 : k5) / 256;
      else if (x < 32) w[(step + 24) * 4 + x - 16] = 1;
    }
    for (let i = 0; i < 2; ++i) {
      const [p, a, m, k] = b.subarray(16 + i * 4), from = (BLEND + i * 3) * 4;
      w[from + Math.min(p, 2)] = w[from + 4 + Math.min(m, 2)] = 1;
      if (a !== 3) w[from + 8 + Math.min(a, 3)] = 1;
      if (k !== 3) w[from + (k ? 7 : 3)] = 1;
    }
    w.set([two, second, bits === 1 ? 255 / 248 : 1, noise, test === 1, cut / 8, test === 2, dither ? 1 : 31 / 32, lod & 2, lod & 4, lod & 8 ? 1 : 0, bits === 2 ? .04 : 0], FLAGS * 4);
    return {w, blends, second, lod, noise, program: programs[(test || cut ? 1 : 0) | (lod ? 2 : 0)]};
  }

  /* So that each state is set only when it changes */
  const set = (name, value, how) => { if (now[name] !== value) now[name] = value, how(value); };
  const enable = (what, on) => on ? gl.enable(what) : gl.disable(what);
  const useImage = i => set('image', i, () => {
    gl.bindFramebuffer(gl.FRAMEBUFFER, i.framebuffer), gl.viewport(0, 0, i.width * times, i.height * times);
  });
  const useDepth = d => set('depth', d, () => {                  // hle.h: 1 compared, 2 written, 4 a decal, 8 not cut
    enable(gl.DEPTH_TEST, d & 7), gl.depthMask(!!(d & 2)), gl.depthFunc(d & 1 ? gl.LESS : gl.ALWAYS), enable(gl.POLYGON_OFFSET_FILL, d & 4), enable(gl.STENCIL_TEST, d & 4);
    if (clamps) enable(clamps.DEPTH_CLAMP_EXT, d & 8);
  });
  /* A decal lies on what is there: on nothing nearer and nothing farther. So first a mark where it is not nearer than that: a new
   * number for each draw, as its triangles may lie on each other. As for the RDP, up to 2^-15 of the depth, 16 times
   * that near the eye, and more where it is steep (from one of the console's pixels to the next), is no difference. */
  function decal(by, depth, first, count, marks) {
    if (++marks.last > 255) marks.last = 1, gl.disable(gl.SCISSOR_TEST), gl.clear(gl.STENCIL_BUFFER_BIT), gl.enable(gl.SCISSOR_TEST);
    gl.colorMask(false, false, false, false), gl.depthMask(false), gl.depthFunc(gl.GEQUAL), gl.polygonOffset(2 * times, 0), gl.uniform1f(by.nearer, 1 / 32768);
    gl.stencilFunc(gl.ALWAYS, marks.last, 255), gl.stencilOp(gl.KEEP, gl.KEEP, gl.REPLACE);
    gl.drawArrays(gl.TRIANGLES, first, count);
    gl.colorMask(true, true, true, true), gl.depthMask(!!(depth & 2)), gl.depthFunc(gl.LEQUAL), gl.polygonOffset(-2 * times, 0), gl.uniform1f(by.nearer, -1 / 32768);
    gl.stencilFunc(gl.EQUAL, marks.last, 255), gl.stencilOp(gl.KEEP, gl.KEEP, gl.KEEP);
    gl.drawArrays(gl.TRIANGLES, first, count);
    gl.uniform1f(by.nearer, 0);
  }
  const useBlend = b => set('blend', b, () => enable(gl.BLEND, b));
  const useProgram = p => set('program', p, () => gl.useProgram(p));
  const useTexture = t => set('texture', t, () => gl.bindTexture(gl.TEXTURE_2D, t));
  const useSampler = s => set('sampler', s, () => gl.bindSampler(0, s));

  function usePipeline(p, to) {
    const by = p.program;
    useProgram(by.program), useBlend(p.blends);
    if (by.to !== to) by.to = to, gl.uniform2f(by.size, 2 / to.width, 2 / to.height);
    if (by.now !== p) by.now = p, gl.uniform4fv(by.w, p.w);
  }

  /* A part of the texture (hle_view's `from`) on a part of what is drawn to, by a program of two such places; its first row is at GL's top */
  function cover(by, sampler, from, to) {
    useProgram(by.program), useSampler(samplers[sampler]), useDepth(0), useBlend(0);
    gl.uniform4fv(by.from, from), gl.uniform4fv(by.to, to);
    gl.bindVertexArray(null), gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4), gl.bindVertexArray(corners);
  }

  /* A whole picture into the canvas, made that size: from a texture, the rest as hle_view's; how: its gamma, or 2: red and blue the other way round;
   * row: how high one is, for the VI reads on into the next one, or starts in the one before; behind the last it is black (Star Wars Racer) */
  function present(width, height, texture, from, to, white, how, row = 0) {
    if (canvas.width !== width || canvas.height !== height) canvas.width = width, canvas.height = height;
    gl.bindFramebuffer(gl.FRAMEBUFFER, null), now.image = null;
    gl.viewport(0, 0, width, height);
    gl.disable(gl.SCISSOR_TEST), gl.clearColor(0, 0, 0, 1), gl.clear(gl.COLOR_BUFFER_BIT);
    if (texture) {
      useTexture(texture), useProgram(shows.program);
      gl.uniform1f(shows.white, white), gl.uniform1f(shows.row, row), gl.uniform1i(shows.how, how);
      cover(shows, 2 | 2 << 2 | 16, from, to);
    }
    gl.enable(gl.SCISSOR_TEST);
  }

  const card = {
    open(resolution, lines) {
      const own = canvas = new OffscreenCanvas(320 * resolution, lines * resolution);
      gl = canvas.getContext('webgl2', {alpha: false, depth: false, antialias: false, powerPreference: 'high-performance'});
      if (!gl) return 0;
      /* A phone may take the card away while another page is in front. When it is there again, all is made anew (hle_web_back) */
      card.back = false;
      canvas.addEventListener('webglcontextlost', e => e.preventDefault());
      canvas.addEventListener('webglcontextrestored', () => { if (canvas === own) card.back = true; });
      clamps = gl.getExtension('EXT_depth_clamp');
      times = resolution, rows = lines, now = {}, images = [], textures = [], pipelines = [], depths = {}, small = null, shown = '';
      vertices = gl.createBuffer(), corners = gl.createVertexArray();
      gl.bindVertexArray(corners), gl.bindBuffer(gl.ARRAY_BUFFER, vertices);
      Object.values(PARTS).forEach(([n, at], i) => {
        const floats = at < 24;
        gl.enableVertexAttribArray(i), gl.vertexAttribPointer(i, n, floats ? gl.FLOAT : gl.UNSIGNED_BYTE, !floats, VERTEX, at);
      });
      const wraps = [gl.REPEAT, gl.MIRRORED_REPEAT, gl.CLAMP_TO_EDGE];
      samplers = Array.from({length: 32}, (_, i) => {            // by hle.h's numbers for sampling
        const s = gl.createSampler();
        gl.samplerParameteri(s, gl.TEXTURE_WRAP_S, wraps[i & 3] ?? gl.REPEAT), gl.samplerParameteri(s, gl.TEXTURE_WRAP_T, wraps[i >> 2 & 3] ?? gl.REPEAT);
        gl.samplerParameteri(s, gl.TEXTURE_MAG_FILTER, i & 16 ? gl.LINEAR : gl.NEAREST);
        gl.samplerParameteri(s, gl.TEXTURE_MIN_FILTER, i & 16 ? gl.LINEAR_MIPMAP_NEAREST : gl.NEAREST_MIPMAP_NEAREST);
        return s;
      });
      const show = ['uniform vec4 from, to;\nout highp vec2 st;\nvoid main() {\nvec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1);\n' +
        'st = mix(from.xy, from.zw, p), p = mix(to.xy, to.zw, p);\ngl_Position = vec4(p.x * 2. - 1., 1. - p.y * 2., 0, 1);\n}',
        'precision mediump float;\nuniform mediump sampler2D picture;\nuniform float white;\nuniform highp float row;\nuniform int how;\nin highp vec2 st;\nout vec4 color;\nvoid main() {\n' +
        'highp float over = floor(st.x);\nvec4 c = texture(picture, st + vec2(-over, over * row)) * (st.y < 1. + row ? white : 0.);\ncolor = vec4(how == 0 ? c.rgb : how == 2 ? c.bgr : sqrt(c.rgb + (how == 3 ? .002 : 0.)), 1);\n}'];
      const paint = [show[0], 'precision mediump float;\nuniform mediump sampler2D picture;\nin highp vec2 st;\nout vec4 color;\nvoid main() {\n' +
        'vec4 c = texture(picture, st);\nif (c.a < .25) discard;\ncolor = vec4(c.rgb, step(.75, c.a));\n}'];
      const made = link([...['', '#define DROPS\n', '#define LOD\n', '#define DROPS\n#define LOD\n'].map(kind => [CORNER, kind + PIXEL]), paint, show]);
      const places = (p, names) => Object.fromEntries([['program', p], ...names.map(n => [n, gl.getUniformLocation(p, n)])]);
      shows = {...places(made.pop(), ['from', 'to', 'white', 'row', 'how']), picture: gl.createTexture()}, paints = places(made.pop(), ['from', 'to']);
      programs = made.map(p => places(p, ['size', 'nearer', 'w', 'st1', 'lod', 'seed', 'picture1']));
      gl.enable(gl.SCISSOR_TEST), gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1), gl.blendFunc(gl.ONE, gl.ONE_MINUS_SRC_ALPHA);

      /* Some cards finish a program only when it first draws, for each way to blend: here, not in the game */
      blank = gl.createTexture();
      for (const unit of [gl.TEXTURE1, gl.TEXTURE0]) gl.activeTexture(unit), gl.bindTexture(gl.TEXTURE_2D, blank);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, 1, 1, 0, gl.RGBA, gl.UNSIGNED_BYTE, new Uint8Array(4)), gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAX_LEVEL, 0);
      now.texture = blank;
      gl.bufferData(gl.ARRAY_BUFFER, 3 * VERTEX, gl.STREAM_DRAW);
      card.image(0, 1, 1), useTexture(blank);                    // not the image's own, or nothing is drawn
      for (const program of programs) {
        useProgram(program.program), gl.uniform1i(program.picture1, 1);
        for (const blends of [0, 1]) useBlend(blends), useDepth(3), gl.drawArrays(gl.TRIANGLES, 0, 3), decal(program, 7, 0, 3, images[0].marks), now.depth = null;
      }
      cover(paints, 2 | 2 << 2, [0, 0, 1, 1], [0, 1, 1, 0]), present(canvas.width, canvas.height, blank, [0, 0, 1, 1], [0, 0, 1, 1], 1, 0);
      gl.finish();
      Module.card.canvas = canvas, Module.card.fresh = false;
      return 1;
    },
    pipeline(id, at) { pipelines[id] = weights(at); },
    texture(id, level, levels, rgba, width, height) {
      if (!textures[id]) textures[id] = gl.createTexture();
      useTexture(textures[id]);
      if (!level) gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAX_LEVEL, levels - 1);
      gl.texImage2D(gl.TEXTURE_2D, level, gl.RGBA8, width, height, 0, gl.RGBA, gl.UNSIGNED_BYTE, bytes(rgba, width * height * 4));
    },
    image(id, width, height) {
      const old = images[id], size = width + ' ' + height, fresh = !depths[size], depth = depths[size] ??= {buffer: gl.createRenderbuffer(), last: 0};
      const i = {width, height, version: 0, texture: gl.createTexture(), framebuffer: gl.createFramebuffer(), marks: depth};
      if (old) gl.deleteTexture(old.texture), gl.deleteFramebuffer(old.framebuffer);
      images[id] = i;
      useTexture(i.texture), gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8, width * times, height * times);
      useImage(i), gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, i.texture, 0);
      if (fresh) gl.bindRenderbuffer(gl.RENDERBUFFER, depth.buffer), gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH24_STENCIL8, width * times, height * times);
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_STENCIL_ATTACHMENT, gl.RENDERBUFFER, depth.buffer);
      useDepth(2), gl.scissor(0, 0, width * times, height * times), now.scissor = '', gl.clearColor(0, 0, 0, 1), gl.clearDepth(1);
      gl.clear(gl.COLOR_BUFFER_BIT | (fresh ? gl.DEPTH_BUFFER_BIT | gl.STENCIL_BUFFER_BIT : 0));
    },
    /* What waits for the card, which costs a phone some milliseconds; in the console's pixels */
    read(id, to) {
      const {width, height, framebuffer} = images[id], size = width * height * 4;
      if (card.back || gl.isContextLost()) return HEAPU8.fill(0, to, to + size);
      gl.bindFramebuffer(gl.READ_FRAMEBUFFER, framebuffer), now.image = null;
      if (times > 1) {
        small ??= {texture: gl.createTexture(), framebuffer: gl.createFramebuffer()};
        useTexture(small.texture), gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, width, height, 0, gl.RGBA, gl.UNSIGNED_BYTE, null);
        gl.bindFramebuffer(gl.DRAW_FRAMEBUFFER, small.framebuffer), gl.framebufferTexture2D(gl.DRAW_FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, small.texture, 0);
        gl.disable(gl.SCISSOR_TEST), gl.blitFramebuffer(0, 0, width * times, height * times, 0, 0, width, height, gl.COLOR_BUFFER_BIT, gl.LINEAR), gl.enable(gl.SCISSOR_TEST);
        gl.bindFramebuffer(gl.READ_FRAMEBUFFER, small.framebuffer);
      }
      const shared = !(HEAPU8.buffer instanceof ArrayBuffer), pixels = shared ? new Uint8Array(size) : HEAPU8.subarray(to, to + size);
      gl.readPixels(0, 0, width, height, gl.RGBA, gl.UNSIGNED_BYTE, pixels);
      if (shared) HEAPU8.set(pixels, to);
    },
    draw(draws, count, v, size) {
      if (size) gl.bufferData(gl.ARRAY_BUFFER, bytes(v, size * VERTEX), gl.STREAM_DRAW);
      for (let at = draws >> 2, end = at + count * DRAW; at < end; at += DRAW) {
        const [kind, image, first, n, pipeline, depth, texture, sampling, x, y, width, height, texture1, sampling1] = HEAPU32.subarray(at, at + 14), to = images[image];
        useImage(to), ++to.version;
        set('scissor', x + ' ' + y + ' ' + width + ' ' + height, () => gl.scissor(x * times, y * times, width * times, height * times));
        if (kind === 1) {
          gl.clearColor((first & 255) / 255, (first >> 8 & 255) / 255, (first >> 16 & 255) / 255, first >>> 31), gl.clear(gl.COLOR_BUFFER_BIT);
        } else if (kind === 2) {
          useDepth(2), gl.clearDepth(first / 0x3ffff), gl.clear(gl.DEPTH_BUFFER_BIT);
        } else if (kind === 3) {
          useTexture(textures[2048]), cover(paints, 2 | 2 << 2, [0, 0, 1, 1], [0, 1, 1, 0]);  // HLE_TEXTURES
        } else {
          const p = pipelines[pipeline];
          usePipeline(p, to);
          useTexture(textures[texture] ?? blank), useSampler(samplers[sampling]), useDepth(depth);
          if (p.second) {
            gl.activeTexture(gl.TEXTURE1), gl.bindTexture(gl.TEXTURE_2D, textures[texture1]), gl.bindSampler(1, samplers[sampling1]);
            gl.activeTexture(gl.TEXTURE0), gl.uniform4fv(p.program.st1, HEAPF32.slice(at + 14, at + 18));
          }
          if (p.noise) gl.uniform1f(p.program.seed, to.version & 0xffff);
          if (p.lod) {                                           // the console's pixels are what is measured
            const [s, t, last, least] = HEAPF32.subarray(at + 18, at + 22);
            gl.uniform4f(p.program.lod, s * times, t * times, last, least);
          }
          if (depth & 4) decal(p.program, depth, first, n, to.marks), now.depth = null;
          else gl.drawArrays(gl.TRIANGLES, first, n);
        }
      }
    },
    show(id, view) {
      const v = view ? Array.from(HEAPF32.subarray(view >> 2, (view >> 2) + 9)) : null, gamma = view ? HEAPU32[(view >> 2) + 9] : 0;
      const what = v ? [id, images[id].version, gamma, ...v].join() : 'black';
      if (what === shown) return;                                // the last field's again
      shown = what;
      present(320 * times, rows * times, v && images[id].texture, v?.slice(0, 4), v?.slice(4, 8), v?.[8], gamma, v ? 1 / images[id].height : 0);
      Module.card.fresh = true;
    },
    picture(rgb, width, height) {                                // 0x00RRGGBB
      shown = '';
      useTexture(shows.picture);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, width, height, 0, gl.RGBA, gl.UNSIGNED_BYTE, bytes(rgb, width * height * 4));
      gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAX_LEVEL, 0);
      present(width, height, shows.picture, [0, 0, 1, 1], [0, 0, 1, 1], 1, 2);
      Module.card.fresh = true;
    },
    close() {
      gl?.getExtension('WEBGL_lose_context')?.loseContext();
      gl = canvas = Module.card.canvas = null;
    },
  };
  return card;
})();
