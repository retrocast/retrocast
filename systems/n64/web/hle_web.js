/* The page's side of hle_web.c: fast graphics (runtime/hle.h) with WebGL 2. The picture is Module.card's canvas, as rdp_web.js's.
 * An image's first row is at GL's bottom, so the console's coordinates are GL's; `show` turns the picture over. */
Module.hle = (() => {
  const VERTEX = 44, DRAW = 20;                                  // bytes; words
  /* the vertices' parts after the place: a shader declares those it uses */
  const PARTS = {st: [2, 16], shade: [4, 24], prim: [4, 28], env: [4, 32], fog: [4, 36], more: [4, 40]};
  let gl = null, canvas, times, rows, vertices, corners, samplers, shows, images, textures, pipelines, depths, now, shown, copy = new Uint8Array(0);

  /* The core's bytes: of the threads' shared memory, which WebGL does not take, a copy */
  function bytes(at, size) {
    const all = HEAPU8.subarray(at, at + size);
    if (all.buffer instanceof ArrayBuffer) return all;
    if (copy.length < size) copy = new Uint8Array(size);
    copy.set(all);
    return copy.subarray(0, size);
  }

  function program(vertex, fragment) {
    const p = gl.createProgram();
    for (const [kind, text] of [[gl.VERTEX_SHADER, vertex], [gl.FRAGMENT_SHADER, fragment]]) {
      const s = gl.createShader(kind);
      gl.shaderSource(s, '#version 300 es\n' + text), gl.compileShader(s), gl.attachShader(p, s);
    }
    Object.keys(PARTS).forEach((n, i) => gl.bindAttribLocation(p, i + 1, n));
    gl.bindAttribLocation(p, 0, 'at'), gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) console.error('fast graphics:', gl.getProgramInfoLog(p), gl.getAttachedShaders(p).map(s => gl.getShaderInfoLog(s)), fragment);
    return p;
  }

  /* hle_pipeline's bytes as a shader; the inputs' numbers are hle.h's */
  function shaders(b) {
    const COLORS = ['vec3(0)', 'vec3(1)', 'c.rgb', 'texel.rgb', 'prim.rgb', 'shade.rgb', 'env.rgb', 'texel1.rgb'];
    const ALPHAS = ['0.', '1.', 'c.a', 'texel.a', 'prim.a', 'shade.a', 'env.a', 'texel1.a'];
    const step = (at, one) => {
      const [x, y, z, w] = [0, 1, 2, 3].map(k => one(b[at + k]));
      return b[at + 2] ? `(${x} - ${y}) * ${z} + ${w}` : w;
    };
    const color = at => step(at, x => x & 8 ? `vec3(${ALPHAS[x & 7]})` : COLORS[x]), alpha = at => step(at, x => ALPHAS[x]);
    const two = b.slice(0, 4).some(x => x) || b.slice(8, 12).some(x => x);
    const [p, a, m, k] = b.slice(16, 20), of = x => x === 0 ? 'c.rgb' : 'fog.rgb';
    const body = (two ? `c = vec4(${color(0)}, ${alpha(8)});\n` : '') + `c = clamp(vec4(${color(4)}, ${alpha(12)}), 0., 1.);\n` +
      (b[21] === 1 ? 'if (c.a < more.x - .002) discard;\n' : b[21] ? 'if (c.a < fract(sin(dot(gl_FragCoord.xy, vec2(12.9898, 78.233))) * 43758.5453)) discard;\n' : '') +
      (b[22] ? `if (c.a < ${b[22]}. / 8.) discard;\n` : '') +
      (b[20] ? `float a = ${['c.a', 'fog.a', 'shade.a', '0.'][a]};\nc.rgb = ${of(p)} * a + ${of(m)} * ${['(1. - a)', '1.', '1.', '0.'][k]};\n` : '');
    const used = Object.keys(PARTS).filter(n => body.includes(n === 'st' ? 'texel' : n + '.')), second = body.includes('texel1');
    const type = n => `${n === 'st' || n === 'shade' ? 'highp' : 'mediump'} vec${PARTS[n][0]}`;
    /* the RDP's shade is linear on the screen: times w (k) here, and divided there again */
    return [`uniform vec2 size;\nin vec4 at;\nin vec4 more;\n` + used.map(n => `${n === 'more' ? '' : `in vec${PARTS[n][0]} ${n};\n`}out ${type(n)} v_${n};\n`).join('') +
      `out highp float v_k;\nvoid main() {\ngl_Position = vec4(at.xy * size - at.w, at.z * 2. - at.w, at.w);\nv_k = mix(at.w, 1., more.y);\n` +
      used.map(n => `v_${n} = ${n}${n === 'shade' ? ' * v_k' : ''};\n`).join('') + '}',
    `precision mediump float;\nuniform mediump sampler2D picture;\n` + (second ? 'uniform mediump sampler2D picture1;\nuniform highp vec4 st1;\n' : '') + used.map(n => `in ${type(n)} v_${n};\n`).join('') +
      `in highp float v_k;\nout vec4 color;\nvoid main() {\n` + used.map(n => n === 'st' ? 'vec4 texel = texture(picture, v_st);\n' + (second ? 'vec4 texel1 = texture(picture1, v_st * st1.xy + st1.zw);\n' : '') : `vec4 ${n} = v_${n}${n === 'shade' ? ' / v_k' : ''};\n`).join('') +
      `vec4 c = vec4(0);\n${body}color = c;\n}`];
  }

  /* So that each state is set only when it changes */
  const set = (name, value, how) => { if (now[name] !== value) now[name] = value, how(value); };
  const enable = (what, on) => on ? gl.enable(what) : gl.disable(what);
  const useImage = i => set('image', i, () => {
    gl.bindFramebuffer(gl.FRAMEBUFFER, i.framebuffer), gl.viewport(0, 0, i.width * times, i.height * times);
  });
  const useDepth = d => set('depth', d, () => {                  // hle.h: 1 compared, 2 written, 4 a decal
    enable(gl.DEPTH_TEST, d), gl.depthMask(!!(d & 2)), gl.depthFunc(d & 1 ? gl.LESS : gl.ALWAYS), enable(gl.POLYGON_OFFSET_FILL, d & 4), enable(gl.STENCIL_TEST, d & 4);
  });
  /* A decal lies on what is there: on nothing nearer and nothing farther. So first a mark where it is not nearer than that. */
  function decal(depth, first, count) {
    gl.colorMask(false, false, false, false), gl.depthMask(false), gl.depthFunc(gl.GEQUAL), gl.polygonOffset(2, 2);
    gl.stencilFunc(gl.ALWAYS, 1, 1), gl.stencilOp(gl.KEEP, gl.KEEP, gl.REPLACE);
    gl.drawArrays(gl.TRIANGLES, first, count);
    gl.colorMask(true, true, true, true), gl.depthMask(!!(depth & 2)), gl.depthFunc(gl.LEQUAL), gl.polygonOffset(-2, -2);
    gl.stencilFunc(gl.EQUAL, 1, 1), gl.stencilOp(gl.KEEP, gl.ZERO, gl.ZERO);
    gl.drawArrays(gl.TRIANGLES, first, count);
  }
  const useBlend = b => set('blend', b, () => {
    const factors = [gl.ZERO, gl.ONE, gl.SRC_ALPHA, gl.ONE_MINUS_SRC_ALPHA];
    enable(gl.BLEND, b !== 4), gl.blendFunc(factors[b >> 2], factors[b & 3]);
  });
  const useTexture = t => set('texture', t, () => gl.bindTexture(gl.TEXTURE_2D, t));
  const useSampler = s => set('sampler', s, () => gl.bindSampler(0, s));

  /* A whole picture into the canvas, made that size: from a texture, places in it and on the screen as hle_view's */
  function present(width, height, texture, from, to, mixed) {
    if (canvas.width !== width || canvas.height !== height) canvas.width = width, canvas.height = height;
    gl.bindFramebuffer(gl.FRAMEBUFFER, null), now.image = null;
    gl.viewport(0, 0, width, height);
    gl.disable(gl.SCISSOR_TEST), useDepth(0), useBlend(4);
    gl.clearColor(0, 0, 0, 1), gl.clear(gl.COLOR_BUFFER_BIT);
    if (texture) {
      useTexture(texture), useSampler(samplers[2 | 2 << 2 | 16]);
      set('program', shows.program, p => gl.useProgram(p));
      gl.uniform4fv(shows.from, from), gl.uniform4fv(shows.to, to), gl.uniform1i(shows.mixed, mixed);
      gl.bindVertexArray(null), gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4), gl.bindVertexArray(corners);
    }
    gl.enable(gl.SCISSOR_TEST);
    Module.card.fresh = true;
  }

  return {
    open(resolution, lines) {
      const own = canvas = new OffscreenCanvas(320 * resolution, lines * resolution);
      gl = canvas.getContext('webgl2', {alpha: false, depth: false, antialias: false, powerPreference: 'high-performance'});
      if (!gl) return 0;
      /* shortcut: then it is black until the game is opened again */
      canvas.addEventListener('webglcontextlost', () => { if (canvas === own) console.warn('fast graphics: the card is gone'); });
      times = resolution, rows = lines, now = {}, images = [], textures = [], pipelines = [], depths = {}, shown = '';
      vertices = gl.createBuffer(), corners = gl.createVertexArray();
      gl.bindVertexArray(corners), gl.bindBuffer(gl.ARRAY_BUFFER, vertices);
      gl.enableVertexAttribArray(0), gl.vertexAttribPointer(0, 4, gl.FLOAT, false, VERTEX, 0);
      Object.values(PARTS).forEach(([n, at], i) => {
        gl.enableVertexAttribArray(i + 1), gl.vertexAttribPointer(i + 1, n, n === 2 ? gl.FLOAT : gl.UNSIGNED_BYTE, n !== 2, VERTEX, at);
      });
      const wraps = [gl.REPEAT, gl.MIRRORED_REPEAT, gl.CLAMP_TO_EDGE];
      samplers = Array.from({length: 32}, (_, i) => {            // by hle.h's numbers for sampling
        const s = gl.createSampler();
        gl.samplerParameteri(s, gl.TEXTURE_WRAP_S, wraps[i & 3] ?? gl.REPEAT), gl.samplerParameteri(s, gl.TEXTURE_WRAP_T, wraps[i >> 2 & 3] ?? gl.REPEAT);
        for (const f of [gl.TEXTURE_MIN_FILTER, gl.TEXTURE_MAG_FILTER]) gl.samplerParameteri(s, f, i & 16 ? gl.LINEAR : gl.NEAREST);
        return s;
      });
      const show = program('uniform vec4 from, to;\nout highp vec2 st;\nvoid main() {\nvec2 p = vec2(gl_VertexID & 1, gl_VertexID >> 1);\n' +
        'st = mix(from.xy, from.zw, p), p = mix(to.xy, to.zw, p);\ngl_Position = vec4(p.x * 2. - 1., 1. - p.y * 2., 0, 1);\n}',
        'precision mediump float;\nuniform mediump sampler2D picture;\nuniform bool mixed;\nin highp vec2 st;\nout vec4 color;\nvoid main() {\nvec4 c = texture(picture, st);\ncolor = vec4(mixed ? c.bgr : c.rgb, 1);\n}');
      shows = {program: show, picture: gl.createTexture()};
      for (const n of ['from', 'to', 'mixed']) shows[n] = gl.getUniformLocation(show, n);
      gl.enable(gl.SCISSOR_TEST), gl.pixelStorei(gl.UNPACK_ALIGNMENT, 1);
      Module.card.canvas = canvas, Module.card.fresh = false;
      return 1;
    },
    pipeline(id, p) {
      if (pipelines[id]) gl.deleteProgram(pipelines[id].program);
      const made = program(...shaders(Array.from(HEAPU8.subarray(p, p + 23))));
      const at = n => gl.getUniformLocation(made, n);
      pipelines[id] = {program: made, size: at('size'), st1: at('st1')};
      if (pipelines[id].st1) set('program', made, p => gl.useProgram(p)), gl.uniform1i(at('picture1'), 1);
    },
    texture(id, rgba, width, height) {
      if (!textures[id]) textures[id] = gl.createTexture();
      useTexture(textures[id]);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, width, height, 0, gl.RGBA, gl.UNSIGNED_BYTE, bytes(rgba, width * height * 4));
    },
    image(id, width, height) {
      const old = images[id], size = width + ' ' + height, i = {width, height, version: 0, texture: gl.createTexture(), framebuffer: gl.createFramebuffer()};
      if (old) gl.deleteTexture(old.texture), gl.deleteFramebuffer(old.framebuffer);
      images[id] = i;
      useTexture(i.texture), gl.texStorage2D(gl.TEXTURE_2D, 1, gl.RGBA8, width * times, height * times);
      useImage(i), gl.framebufferTexture2D(gl.FRAMEBUFFER, gl.COLOR_ATTACHMENT0, gl.TEXTURE_2D, i.texture, 0);
      const fresh = !depths[size];
      if (fresh) {
        gl.bindRenderbuffer(gl.RENDERBUFFER, depths[size] = gl.createRenderbuffer());
        gl.renderbufferStorage(gl.RENDERBUFFER, gl.DEPTH24_STENCIL8, width * times, height * times);
      }
      gl.framebufferRenderbuffer(gl.FRAMEBUFFER, gl.DEPTH_STENCIL_ATTACHMENT, gl.RENDERBUFFER, depths[size]);
      useDepth(2), gl.scissor(0, 0, width * times, height * times), now.scissor = '', gl.clearColor(0, 0, 0, 1), gl.clearDepth(1);
      gl.clear(gl.COLOR_BUFFER_BIT | (fresh ? gl.DEPTH_BUFFER_BIT | gl.STENCIL_BUFFER_BIT : 0));
    },
    draw(draws, count, v, size) {
      if (size) gl.bufferData(gl.ARRAY_BUFFER, bytes(v, size * VERTEX), gl.STREAM_DRAW);
      for (let at = draws >> 2, end = at + count * DRAW; at < end; at += DRAW) {
        const [kind, image, first, n, pipeline, blend, depth, texture, sampling, x, y, width, height] = HEAPU32.subarray(at, at + 13), to = images[image];
        useImage(to), ++to.version;
        set('scissor', x + ' ' + y + ' ' + width + ' ' + height, () => gl.scissor(x * times, y * times, width * times, height * times));
        if (kind === 1) {
          gl.clearColor((first & 255) / 255, (first >> 8 & 255) / 255, (first >> 16 & 255) / 255, 1), gl.clear(gl.COLOR_BUFFER_BIT);
        } else if (kind === 2) {
          useDepth(2), gl.clearDepth(first / 0x3ffff), gl.clear(gl.DEPTH_BUFFER_BIT);
        } else {
          const p = pipelines[pipeline];
          set('program', p.program, x => gl.useProgram(x));
          if (p.to !== to) p.to = to, gl.uniform2f(p.size, 2 / to.width, 2 / to.height);
          useTexture(textures[texture] ?? null), useSampler(samplers[sampling]), useDepth(depth), useBlend(blend);
          if (p.st1) {                                           // the second texture
            gl.activeTexture(gl.TEXTURE1), gl.bindTexture(gl.TEXTURE_2D, textures[HEAPU32[at + 13]]), gl.bindSampler(1, samplers[HEAPU32[at + 14]]);
            gl.activeTexture(gl.TEXTURE0), gl.uniform4fv(p.st1, HEAPF32.slice(at + 15, at + 19));
          }
          if (depth & 4) decal(depth, first, n), now.depth = null;
          else gl.drawArrays(gl.TRIANGLES, first, n);
        }
      }
    },
    show(id, view) {
      const v = view ? Array.from(HEAPF32.subarray(view >> 2, (view >> 2) + 8)) : null, what = v ? [id, images[id].version, ...v].join() : 'black';
      if (what === shown) return;                                // the last field's again
      shown = what;
      present(320 * times, rows * times, v && images[id].texture, v?.slice(0, 4), v?.slice(4), 0);
    },
    picture(rgb, width, height) {                                // 0x00RRGGBB
      shown = '';
      useTexture(shows.picture);
      gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGBA8, width, height, 0, gl.RGBA, gl.UNSIGNED_BYTE, bytes(rgb, width * height * 4));
      present(width, height, shows.picture, [0, 0, 1, 1], [0, 0, 1, 1], 1);
    },
    close() {
      gl?.getExtension('WEBGL_lose_context')?.loseContext();
      gl = canvas = Module.card.canvas = null;
    },
  };
})();
