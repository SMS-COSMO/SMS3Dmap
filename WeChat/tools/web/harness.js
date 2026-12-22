/* 浏览器端冒烟测试：用标准 WebAssembly + WebGL2 跑同一份 wasm，
   目的是在没有微信开发者工具登录的情况下，验证引擎运行时（GL/资源/F3r）是否正常。 */
(async function(){
  const canvas = document.getElementById('canvas');
  const log = (...a) => console.log('[h]', ...a);

  function mkdirp(FS, abs){
    const parts = abs.split('/').filter(Boolean);
    let cur = '';
    for(const p of parts){ cur += '/' + p; try{ FS.mkdir(cur); }catch(e){} }
  }

  let manifest = { files: [], font: [] };
  try{ manifest = await (await fetch('assets.json')).json(); }
  catch(e){ log('assets.json 加载失败', e.message); }

  async function fetchBytes(url){
    for(const u of ['/' + url, url]){
      try{ const r = await fetch(u); if(r.ok) return new Uint8Array(await r.arrayBuffer()); }catch(e){}
    }
    return null;
  }

  const preloaded = [];
  for(const [dst, src] of manifest.files){
    const data = await fetchBytes(src);
    if(data) preloaded.push([dst, data]);
    else console.error('[h] asset fetch fail', src);
  }
  const fontParts = [];
  for(const p of (manifest.font || [])){
    const data = await fetchBytes(p);
    if(data) fontParts.push(data);
  }
  log('preloaded assets', preloaded.length, '/', manifest.files.length, 'font parts', fontParts.length);

  let wasmBinary = null;
  try{ wasmBinary = await (await fetch('/wasm/sms3dmap.wasm')).arrayBuffer(); }
  catch(e){ log('wasm 读取失败', e.message); }
  log('wasm bytes', wasmBinary ? wasmBinary.byteLength : 0);

  const Module = {
    canvas,
    wasmBinary,
    print: (t) => console.log('[out]', String(t)),
    printErr: (t) => console.error('[err]', String(t)),
    onAbort: (w) => console.error('[abort]', String(w)),
    preRun: [function(){
      const FS = Module.FS;
      let ok = 0;
      for(const [dst, data] of preloaded){
        const abs = '/' + dst;
        mkdirp(FS, abs.slice(0, abs.lastIndexOf('/')));
        try{ FS.writeFile(abs, data); ok++; }catch(e){ console.error('[h] write fail', dst, e.message); }
      }
      log('MEMFS assets', ok);
      if(fontParts.length){
        let total = 0;
        for(const c of fontParts) total += c.length;
        const font = new Uint8Array(total);
        let off = 0;
        for(const c of fontParts){ font.set(c, off); off += c.length; }
        mkdirp(FS, '/freetype');
        FS.writeFile('/freetype/simhei.ttf', font);
        log('MEMFS font', total);
      }
    }],
  };

  const t0 = Date.now();
  try{
    await createSMS3D(Module);
    log('module resolved in', Date.now() - t0, 'ms');
  }catch(e){
    console.error('[h] createSMS3D threw name=' + (e && e.name) + ' msg=' + (e && e.message));
    console.error('[h] stack=' + (e && e.stack));
  }
  setInterval(() => {
    let state = '';
    try{ state = Module.ccall('web_debug_state', 'string', []); }catch(e){ state = 'ERR ' + e.message; }
    console.log('[h] alive', Math.round((Date.now()-t0)/1000) + 's ' + state);
  }, 5000);
})();