/* The page's side of rdp_web.c: the scaled pass's shaders with WebGPU. Module.card, for play.js:
 *   wanted    a game was opened that could use a card, and prepare() has not run
 *   prepare() gets one, once; true: open the game again and it is used
 *   canvas    where the open game's picture is, or null; fresh: since play.js cleared it. Read it in the
 *             task that ran the frame: later it is empty */
Module.card = (() => {
  const ENTRIES = ['spans', 'draw', 'cells', 'filters', 'scan'];
  /* the buffers, in the order of rdp_web.c's sizes, and what each entry binds after its uniforms: rdp.hlsl's METAL numbers */
  const NAMES = ['ram', 'spans', 'bins', 'jobs', 'lines', 'states', 'tables', 'cells', 'list', 'filtered', 'picture'];
  const BINDS = {spans: ['jobs', 'lines', 'spans'], draw: ['jobs', 'spans', 'bins', 'states', 'tables', 'ram'], cells: ['cells', 'ram'],
    filters: ['list', 'ram', 'filtered'], scan: ['list', 'filtered', 'tables', 'picture']};
  const UNIFORMS = {draw: 48, cells: 32, show: 96};
  let device = null, failed = false, pipelines, buffers = {}, groups, context;

  const lose = why => { if (!failed) console.warn('graphics card:', why); failed = true; };
  const write = (name, at, size) => device.queue.writeBuffer(buffers[name], 0, HEAPU8, at, size);
  const dispatch = (pass, entry, x, y) => { pass.setPipeline(pipelines[entry]), pass.setBindGroup(0, groups[entry]), pass.dispatchWorkgroups(x, y); };
  function submit(work) {
    const c = device.createCommandEncoder();
    work(c);
    device.queue.submit([c.finish()]);
    return failed ? 0 : 1;                                       // an error comes later: with the next one
  }

  const card = {
    wanted: false, canvas: null, fresh: false, tried: false,
    async prepare() {
      card.wanted = false, card.tried = true;
      try {
        const adapter = await navigator.gpu?.requestAdapter({powerPreference: 'high-performance'});
        if (!adapter) return false;
        const most = name => Math.min(adapter.limits[name], 256 << 20);  // the plane at 4x
        const d = await adapter.requestDevice({requiredLimits: {maxBufferSize: most('maxBufferSize'), maxStorageBufferBindingSize: most('maxStorageBufferBindingSize')}});
        d.lost.then(e => lose(e.message));
        d.onuncapturederror = e => lose(e.error.message);
        const made = await Promise.all(ENTRIES.map(async entry => {
          const r = await fetch(`shaders/n64/${entry}.wgsl`);
          if (!r.ok) throw new Error(`${entry}.wgsl: ${r.status}`);
          return [entry, await d.createComputePipelineAsync({layout: 'auto', compute: {module: d.createShaderModule({code: await r.text()}), entryPoint: entry}})];
        }));
        pipelines = Object.fromEntries(made), device = d;
        return true;
      } catch (e) {
        console.warn('graphics card:', e);
        return false;
      }
    },
    open(log2, sizes, tables) {
      card.wanted = !card.tried && typeof navigator !== 'undefined' && !!navigator.gpu;
      const size = NAMES.map((n, i) => HEAPU32[(sizes >> 2) + i]);
      if (!device || failed || size[0] > device.limits.maxStorageBufferBindingSize || size[0] > device.limits.maxBufferSize) return 0;
      const usage = GPUBufferUsage.STORAGE | GPUBufferUsage.COPY_DST | GPUBufferUsage.COPY_SRC;
      NAMES.forEach((n, i) => { buffers[n] = device.createBuffer({size: size[i], usage}); });  // zeros
      for (const n in UNIFORMS) buffers[n + '_uniforms'] = device.createBuffer({size: UNIFORMS[n], usage: GPUBufferUsage.UNIFORM | GPUBufferUsage.COPY_DST});
      const uniforms = {spans: 'draw', draw: 'draw', cells: 'cells', filters: 'show', scan: 'show'};
      groups = Object.fromEntries(ENTRIES.map(e => [e, device.createBindGroup({layout: pipelines[e].getBindGroupLayout(0),
        entries: [uniforms[e] + '_uniforms', ...BINDS[e]].map((n, binding) => ({binding, resource: {buffer: buffers[n]}}))})]));
      write('tables', tables, size[NAMES.indexOf('tables')]);
      card.canvas = new OffscreenCanvas(640 << log2, 240 << log2), card.fresh = false;
      context = card.canvas.getContext('webgpu');
      context.configure({device, format: 'bgra8unorm', alphaMode: 'opaque', usage: GPUTextureUsage.COPY_DST | GPUTextureUsage.RENDER_ATTACHMENT});
      return 1;
    },
    cells(uniforms, cells, size, count) {
      write('cells_uniforms', uniforms, UNIFORMS.cells), write('cells', cells, size);
      return submit(c => { const p = c.beginComputePass(); dispatch(p, 'cells', count, 1), p.end(); });
    },
    draw(uniforms, up, sizes, spans, x, y) {
      write('draw_uniforms', uniforms, UNIFORMS.draw);
      ['bins', 'jobs', 'lines', 'states'].forEach((n, i) => { write(n, up, sizes[i]), up += sizes[i]; });
      return submit(c => { const p = c.beginComputePass(); dispatch(p, 'spans', spans, 1), dispatch(p, 'draw', x, y), p.end(); });
    },
    show(uniforms, list, size, filters, slots, width, height) {
      if (card.canvas.width !== width || card.canvas.height !== height) card.canvas.width = width, card.canvas.height = height;
      card.fresh = true;
      const texture = context.getCurrentTexture();
      if (!uniforms) return submit(c => c.beginRenderPass({colorAttachments: [{view: texture.createView(), loadOp: 'clear', storeOp: 'store'}]}).end());
      write('show_uniforms', uniforms, UNIFORMS.show);
      if (size) write('list', list, size);
      return submit(c => {
        const p = c.beginComputePass();
        if (slots) dispatch(p, 'filters', filters, slots);
        dispatch(p, 'scan', Math.ceil(width / 8), Math.ceil(height / 8)), p.end();
        c.copyBufferToTexture({buffer: buffers.picture, bytesPerRow: width * 4}, {texture}, [width, height]);
      });
    },
    close() {
      for (const n in buffers) buffers[n].destroy();
      buffers = {}, groups = context = card.canvas = null;
    },
  };
  return card;
})();
