/*
 * SMS3Dmap 微信小游戏运行时
 * 职责：
 *   1. 创建画布（WebGL2 由 C++ 侧通过 Emscripten 创建）；
 *   2. 把包内资源与用户存档灌入 Emscripten 内存文件系统（MEMFS）；
 *   3. 把触摸 / 软键盘事件转发给 C++ 导出接口；
 *   4. 定期把 MEMFS 里被修改的文件（区块、存档、点位）回写到 wx 用户目录。
 */
const ASSETS = require('./assets.js');

const WXFS = wx.getFileSystemManager();
const USER_ROOT = wx.env.USER_DATA_PATH;

let M = null;          // Emscripten 模块实例
let canvas = null;
let dpr = 1;
let kbOpen = false;
let flushTimer = 0;
const flushed = new Map();   // rel -> MEMFS mtime

function log(...args){ console.log('[sms3d]', ...args); }

// ---------------- 内存文件系统 ----------------
function memMkdirp(FS, path){
    const parts = path.split('/').filter(Boolean);
    let cur = '';
    for(const p of parts){
        cur += '/' + p;
        try{ FS.mkdir(cur); }catch(e){}
    }
}
function memWrite(FS, rel, buf){
    const abs = '/' + rel;
    memMkdirp(FS, abs.slice(0, abs.lastIndexOf('/')));
    FS.writeFile(abs, new Uint8Array(buf));
}
function readPackageFile(src){
    let lastErr = null;
    for(const candidate of [src, '/' + src]){
        try{ return WXFS.readFileSync(candidate); }
        catch(e){ lastErr = e; }
    }
    return null;
}

function loadSubpackage(name){
    return new Promise((resolve) => {
        let settled = false;
        const finish = (err) => {
            if(settled) return;
            settled = true;
            if(err) console.warn('[sms3d] 分包未就绪', name, err);
            else log('分包已就绪', name);
            resolve();
        };
        try{
            wx.loadSubpackage({
                name,
                success: () => finish(),
                fail: (e) => finish((e && (e.errMsg || e.message)) || 'fail'),
            });
            // 兜底：某些基础库在分包已存在时不会回调，避免卡死
            setTimeout(() => finish(), 20000);
        }catch(e){ finish(e && e.message); }
    });
}

async function loadAllSubpackages(){
    const list = (ASSETS && ASSETS.subpackages) || [];
    if(!list.length) return;
    const t0 = Date.now();
    for(const name of list) await loadSubpackage(name);
    log('分包加载完成，用时', Date.now() - t0, 'ms');
}

function copyPackageAssets(FS){
    const stat = {};
    let failed = 0;
    const files = (ASSETS && ASSETS.files) || [];
    for(const entry of files){
        const dst = entry[0], src = entry[1];
        const dir = dst.indexOf('/') >= 0 ? dst.split('/')[0] : '(root)';
        if(!stat[dir]) stat[dir] = { ok: 0, fail: 0 };
        const buf = readPackageFile(src);
        if(buf){
            try{ memWrite(FS, dst, buf); stat[dir].ok++; }
            catch(e){ stat[dir].fail++; failed++; }
        }else{
            stat[dir].fail++;
            failed++;
            if(failed <= 3) console.error('[sms3d] 资源读取失败', src);
        }
    }
    log('包内资源已载入', files.length - failed, '/', files.length);
    for(const dir in stat) log('  资源 ' + dir + ': ok=' + stat[dir].ok + ' fail=' + stat[dir].fail);

    // 字体：多个分包里的片段拼回一个 ttf，写进 MEMFS 供 FreeType 使用
    const fontParts = (ASSETS && ASSETS.font) || [];
    if(fontParts.length){
        const chunks = [];
        let total = 0;
        for(const part of fontParts){
            const buf = readPackageFile(part);
            if(!buf){ console.error('[sms3d] 字体分片缺失', part); return; }
            const u8 = new Uint8Array(buf);
            chunks.push(u8); total += u8.length;
        }
        const font = new Uint8Array(total);
        let off = 0;
        for(const c of chunks){ font.set(c, off); off += c.length; }
        memWrite(FS, 'freetype/simhei.ttf', font);
        log('字体已拼装', total, 'bytes');
    }
}

function copyUserTree(FS, absDir, relBase){
    let names = [];
    try{ names = WXFS.readdirSync(absDir); }catch(e){ return; }
    for(const name of names){
        const abs = absDir + '/' + name;
        const rel = relBase ? relBase + '/' + name : name;
        let st = null;
        try{ st = WXFS.statSync(abs); }catch(e){ continue; }
        if(st.isDirectory()) copyUserTree(FS, abs, rel);
        else{
            try{ memWrite(FS, rel, WXFS.readFileSync(abs)); }
            catch(e){ console.error('[sms3d] 存档读取失败', rel); }
        }
    }
}

// ---------------- 回写用户目录 ----------------
function walkMem(absDir, relBase, out){
    let names = [];
    try{ names = M.FS.readdir(absDir); }catch(e){ return; }
    for(const n of names){
        if(n === '.' || n === '..') continue;
        const abs = absDir + '/' + n;
        const rel = relBase ? relBase + '/' + n : n;
        let st = null;
        try{ st = M.FS.stat(abs); }catch(e){ continue; }
        if(M.FS.isDir(st.mode)) walkMem(abs, rel, out);
        else out.push([rel, st.mtime]);
    }
}
function flushUserDir(){
    if(!M || !M.FS) return;
    const files = [];
    walkMem('/user', '', files);
    const seen = new Set();
    for(const [rel, mtime] of files){
        seen.add(rel);
        if(flushed.get(rel) === mtime) continue;
        try{
            const data = M.FS.readFile('/' + rel);
            const dst = USER_ROOT + '/' + rel;
            try{ WXFS.mkdirSync(dst.slice(0, dst.lastIndexOf('/')), true); }catch(e){}
            WXFS.writeFileSync(dst, data.buffer);
            flushed.set(rel, mtime);
        }catch(e){ console.error('[sms3d] 存档写入失败', rel, e && e.message); }
    }
    for(const rel of Array.from(flushed.keys())){
        if(seen.has(rel)) continue;
        try{ WXFS.unlinkSync(USER_ROOT + '/' + rel); }catch(e){}
        flushed.delete(rel);
    }
}

// ---------------- 输入 ----------------
let touchDebug = 0;
function sendTouches(action, list){
    if(!M){
        if(touchDebug < 3){ touchDebug++; console.warn('[sms3d] 触摸早于 wasm 就绪，已丢弃'); }
        return;
    }
    for(const t of (list || [])){
        const x = (t.clientX !== undefined ? t.clientX : t.pageX) | 0;
        const y = (t.clientY !== undefined ? t.clientY : t.pageY) | 0;
        if(touchDebug < 10){
            touchDebug++;
            log('touch action=' + action + ' id=' + t.identifier + ' raw=(' + x + ',' + y + ') dpr=' + dpr);
        }
        try{ M._web_touch(action, t.identifier | 0, x * dpr, y * dpr); }
        catch(e){ console.error('[sms3d] touch 失败', e && e.message); }
    }
}
let inputBound = false;
function bindInput(){
    if(inputBound) return;
    inputBound = true;
    log('bindInput: onTouchStart=' + (typeof wx.onTouchStart) + ' onTouchMove=' + (typeof wx.onTouchMove));

    const wrap = (action) => (e) => {
        const list = (e && (e.changedTouches || e.touches)) || [];
        if(touchDebug < 12){
            touchDebug++;
            log('rawTouch action=' + action + ' n=' + list.length +
                ' first=' + (list[0] ? (list[0].clientX + ',' + list[0].clientY + ' id=' + list[0].identifier) : 'none'));
        }
        sendTouches(action, list);
    };
    try{ wx.onTouchStart(wrap(0)); }catch(e){ console.error('[sms3d] onTouchStart 注册失败', e && e.message); }
    try{ wx.onTouchMove(wrap(1)); }catch(e){ console.error('[sms3d] onTouchMove 注册失败', e && e.message); }
    try{ wx.onTouchEnd(wrap(2)); }catch(e){ console.error('[sms3d] onTouchEnd 注册失败', e && e.message); }
    try{ wx.onTouchCancel(wrap(3)); }catch(e){ console.error('[sms3d] onTouchCancel 注册失败', e && e.message); }

    try{
        wx.onKeyboardInput(res => {
            if(!kbOpen || !M) return;
            M.ccall('web_text_input', 'null', ['string'], [res.value || '']);
        });
        wx.onKeyboardConfirm(() => {
            if(!kbOpen || !M) return;
            M.ccall('web_text_submit', 'null', []);
        });
        wx.onKeyboardComplete(() => {
            if(!kbOpen || !M) return;
            kbOpen = false;
            M.ccall('web_text_cancel', 'null', []);
        });
    }catch(e){ console.warn('[sms3d] 键盘事件注册失败', e && e.message); }
    try{ wx.onWindowResize(onResize); }catch(e){}
}

function showKeyboard(){
    if(kbOpen || !M) return;
    kbOpen = true;
    let text = '';
    try{ text = M.ccall('web_get_text', 'string', []); }catch(e){}
    wx.showKeyboard({
        defaultValue: text,
        maxLength: 200,
        multiple: false,
        confirmHold: true,
        confirmType: 'done',
    });
}
function hideKeyboard(){
    kbOpen = false;
    try{ wx.hideKeyboard({}); }catch(e){}
}
function onResize(res){
    if(!M) return;
    const sys = wx.getSystemInfoSync();
    const w = Math.floor(sys.windowWidth * dpr);
    const h = Math.floor(sys.windowHeight * dpr);
    canvas.width = w;
    canvas.height = h;
    try{ M._web_resize(w, h); }catch(e){ console.error('[sms3d] resize 失败', e && e.message); }
    log('resize', w, h);
}

// ---------------- WASM 适配 ----------------
// 微信小游戏没有标准 WebAssembly，只有 WXWebAssembly；且 3.18 实测它只接受
// 「包内路径字符串」，传 ArrayBuffer 会报 "first argument must be a string"。
const WASM_PACKAGE_PATH = 'wasm/sms3dmap.wasm';

function installWebAssemblyShim(){
    if(typeof globalThis !== 'undefined' && globalThis.WebAssembly) return;
    if(typeof WXWebAssembly === 'undefined'){
        console.error('[sms3d] 当前运行环境既没有 WebAssembly 也没有 WXWebAssembly');
        return;
    }
    const adapt = (r) => (r && r.instance) ? r : { instance: r, module: null };

    async function instantiateByPath(imports){
        let lastError = null;
        for(const path of [WASM_PACKAGE_PATH, '/' + WASM_PACKAGE_PATH]){
            try{ return adapt(await WXWebAssembly.instantiate(path, imports)); }
            catch(e){ lastError = e; }
        }
        throw lastError || new Error('WXWebAssembly.instantiate 失败');
    }

    const Shim = {
        async instantiate(source, imports){
            if(typeof source === 'string') return adapt(await WXWebAssembly.instantiate(source, imports));
            return instantiateByPath(imports);
        },
        async compile(source){
            return WXWebAssembly.compile(typeof source === 'string' ? source : WASM_PACKAGE_PATH);
        },
        validate: () => true,
        RuntimeError: WXWebAssembly.RuntimeError || class RuntimeError extends Error {},
        CompileError: WXWebAssembly.CompileError || class CompileError extends Error {},
        LinkError: WXWebAssembly.LinkError || class LinkError extends Error {},
        Module: WXWebAssembly.Module,
        Instance: WXWebAssembly.Instance,
        Memory: WXWebAssembly.Memory,
        Table: WXWebAssembly.Table,
        Global: WXWebAssembly.Global,
    };
    try{ globalThis.WebAssembly = Shim; }catch(e){}
    try{ if(typeof GLOBAL_OBJ !== 'undefined') GLOBAL_OBJ.WebAssembly = Shim; }catch(e){}
    log('已安装 WebAssembly → WXWebAssembly 适配层（路径模式）');
}

// ---------------- 浏览器环境桩 ----------------
// 微信小游戏的全局对象是 GameGlobal，globalThis 在部分版本里并不是同一个对象，
// 所以两个对象都要写一遍，否则 Emscripten 里裸引用的 document / requestAnimationFrame 取不到。
const GLOBAL_OBJ = (typeof GameGlobal !== 'undefined' && GameGlobal) ? GameGlobal
    : (typeof globalThis !== 'undefined' ? globalThis : this);

function defineGlobal(name, value){
    try{ if(GLOBAL_OBJ[name] === undefined) GLOBAL_OBJ[name] = value; }catch(e){}
    try{ if(typeof globalThis !== 'undefined' && globalThis !== GLOBAL_OBJ && globalThis[name] === undefined) globalThis[name] = value; }catch(e){}
}

function patchGlobals(){
    installWebAssemblyShim();
    // Emscripten 的判断是 if(globalThis.requestAnimationFrame){ 直接裸调用 requestAnimationFrame() }
    // 微信里这两个名字可能一个不可调用、另一个不存在，所以统一强制覆盖成同一个函数。
    // 真机上运行时自带的 requestAnimationFrame 是页面呈现所必需的，必须原样保留；
    // 只有它「存在但不可调用」（模拟器里出现过）时才用 setTimeout 兜底。
    const nativeRaf = (typeof globalThis !== 'undefined' && typeof globalThis.requestAnimationFrame === 'function')
        ? globalThis.requestAnimationFrame.bind(globalThis)
        : ((typeof GLOBAL_OBJ.requestAnimationFrame === 'function') ? GLOBAL_OBJ.requestAnimationFrame.bind(GLOBAL_OBJ) : null);
    const raf = nativeRaf || ((cb) => setTimeout(() => cb(Date.now()), 16));
    if(!nativeRaf){
        try{ globalThis.requestAnimationFrame = raf; }catch(e){}
        try{ GLOBAL_OBJ.requestAnimationFrame = raf; }catch(e){}
        log('requestAnimationFrame 不可调用，已用 setTimeout 兜底');
    }
    defineGlobal('window', GLOBAL_OBJ);
    if(!GLOBAL_OBJ.performance) GLOBAL_OBJ.performance = { now: () => Date.now() };
    if(!GLOBAL_OBJ.document){
        GLOBAL_OBJ.document = {
            currentScript: null,
            readyState: 'complete',
            querySelector: (s) => (s === '#canvas' || s === 'canvas') ? canvas : null,
            getElementById: (id) => (id === 'canvas') ? canvas : null,
            createElement: () => wx.createCanvas(),
            addEventListener: () => {},
            removeEventListener: () => {},
            body: { appendChild(){}, style: {} },
            documentElement: { style: {}, appendChild(){} },
        };
    }
    canvas.addEventListener = canvas.addEventListener || function(){};
    canvas.removeEventListener = canvas.removeEventListener || function(){};
    canvas.getBoundingClientRect = canvas.getBoundingClientRect || function(){
        return { left: 0, top: 0, right: canvas.width, bottom: canvas.height,
                 width: canvas.width, height: canvas.height };
    };
    log('rAF=' + (typeof GLOBAL_OBJ.requestAnimationFrame) + ' doc=' + (typeof GLOBAL_OBJ.document));
}

// ---------------- 定位（wx.getLocation / onLocationChange） ----------------
// C++ 侧 gps_poll() 通过 Module.wxLoc 读取：{ready,lat,lng,accuracy}
const wxLoc = { ready: false, lat: 0, lng: 0, accuracy: 1e9 };
let locStarted = false;
let locTimer = null;
function locUpdate(res){
    if(!res || typeof res.latitude !== 'number' || typeof res.longitude !== 'number') return;
    wxLoc.ready = true;
    wxLoc.lat = res.latitude;
    wxLoc.lng = res.longitude;
    wxLoc.accuracy = (typeof res.accuracy === 'number') ? res.accuracy : 1e9;
}
function locPollOnce(){
    try{
        wx.getLocation({
            type: 'wgs84',//与 Android 端 LocationManager（WGS-84）及锚点表保持一致
            isHighAccuracy: true,
            highAccuracyExpireTime: 5000,
            success: locUpdate,
            fail: (e) => { log('getLocation fail ' + JSON.stringify(e || {})); },
        });
    }catch(e){ log('getLocation exception ' + (e && e.message)); }
}
function startLocation(){
    if(locStarted) return;
    locStarted = true;
    const begin = () => {
        try{
            if(typeof wx.startLocationUpdate === 'function'){
                wx.startLocationUpdate({
                    success: () => {
                        try{ wx.onLocationChange(locUpdate); log('onLocationChange registered'); }catch(e){}
                    },
                    fail: (e) => { log('startLocationUpdate fail ' + JSON.stringify(e || {})); },
                });
            }
        }catch(e){}
        // 兜底轮询：不支持持续定位或后台更新失败时也能拿到位置
        locPollOnce();
        if(locTimer) clearInterval(locTimer);
        locTimer = setInterval(locPollOnce, 2000);
    };
    const afterPrivacy = () => {
        try{
            wx.authorize({
                scope: 'scope.userLocation',
                success: begin,
                fail: () => { log('userLocation 未授权，仍尝试直接定位'); begin(); },
            });
        }catch(e){ begin(); }
    };
    try{
        if(typeof wx.requirePrivacyAuthorize === 'function'){
            wx.requirePrivacyAuthorize({ success: afterPrivacy, fail: afterPrivacy });
        }else afterPrivacy();
    }catch(e){ afterPrivacy(); }
}

// ---------------- 启动 ----------------
let bootStage = 'boot';
async function start(){
    try{
        const sys = wx.getSystemInfoSync();
        try{ wx.showLoading({ title: '初始化…', mask: true }); }catch(e){}
        setTimeout(() => {
            if(!M){ try{ wx.showModal({ title: '启动超时', content: '最后阶段：' + (bootStage || 'unknown') + '\n请看控制台 [sms3d] 日志', showCancel: false }); }catch(e){} }
        }, 45000);
        dpr = Math.min(sys.pixelRatio || 1, 2);
        canvas = wx.createCanvas();
        canvas.width = Math.floor(sys.windowWidth * dpr);
        canvas.height = Math.floor(sys.windowHeight * dpr);
        patchGlobals();
        log('canvas', canvas.width, canvas.height, 'dpr', dpr);

        bootStage = 'subpackages';
        try{ wx.showLoading({ title: '加载分包…', mask: true }); }catch(e){}
        await loadAllSubpackages();

        bootStage = 'wasm';
        try{ wx.showLoading({ title: '加载资源…', mask: true }); }catch(e){}
        const createEngine = require('../wasm/sms3dmap.js');
        const cfg = {
            canvas,
            print: (t) => log(t),
            printErr: (t) => console.error('[sms3d]', String(t)),
            wasmBinary: WXFS.readFileSync('wasm/sms3dmap.wasm'),
            preRun: [function(){ copyPackageAssets(cfg.FS); copyUserTree(cfg.FS, USER_ROOT, ''); }],
            onAbort: (what) => { console.error('[sms3d] abort:', what); try{ wx.hideLoading(); wx.showModal({ title: '引擎中止', content: String(what).slice(0, 180), showCancel: false }); }catch(e){} },
            wxFatal: (msg) => {
                bootStage = 'fatal';
                try{ wx.hideLoading(); }catch(e){}
                try{ wx.showModal({ title: '启动失败', content: String(msg).slice(0, 200), showCancel: false }); }catch(e){}
            },
            wxBindInput: () => { inputBound = false; bindInput(); log('bindInput from frame 3'); },
            wxLoc,
            wxStartLocation: startLocation,
            wxShowKeyboard: showKeyboard,
            wxHideKeyboard: hideKeyboard,
            wxReady: () => {
                if(flushTimer) return;
                flushTimer = setInterval(flushUserDir, 2000);
                bootStage = 'ready';
                try{ wx.hideLoading(); }catch(e){}
                log('ready');
            },
        };
        createEngine(cfg).then((mod) => {
            M = mod;
            log('wasm runtime ready');
        }).catch((e) => console.error('[sms3d] 引擎启动失败', e));
    }catch(e){
        console.error('[sms3d] 启动异常', e && e.stack || e);
    }
}

module.exports = { start };