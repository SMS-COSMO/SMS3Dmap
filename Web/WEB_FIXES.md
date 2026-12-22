# SMS3Dmap 网页版修复记录（P0-P2）

本文记录 2026-12-16 对 `C:\project\web\SMS3Dmap` 的修复内容、实现方式和部署注意点。

## 1. 构建方式

- 工具链固定放在 `C:\project\web\.tools\emsdk`（Emscripten 7.0.5），`build.bat` 会自动使用。
- `build.bat` 现在先运行 `tools\pack_assets.py`，把 `assets/` 压缩成 `build/web-assets.lzma`，再预加载这一个文件到 `/bundle/web-assets.lzma`。
- `pack_assets.py` 使用 Python `lzma` 的 `FORMAT_ALONE + preset=9|PRESET_EXTREME`（最高压缩率）。当前 822 个文件、13,014,339 字节的容器压缩为 4,557,471 字节（35.0%）。
- 压缩包含 `assets/location.txt`、`location_anchors.json`、`region/`、`preload_chars.txt`、`shaders/`、`textures/`、`freetype/`。`player_data.json` 不再作为内置资源，由网页端首次运行/用户操作自行创建。
- C++ 端 `WebUnpackAssets()`（`src/SMS3Dmap.cpp`）用 Windows 同款 LZMA SDK 解码器（`src/third_party/lzma/LzmaDec.c`）解压回 Emscripten 内存文件系统；`renderAPI.h` 中原本被 `__EMSCRIPTEN__` 排除的 LZMA 字体解压分支也已启用。
- 注意：GitHub Pages 之前会对旧 `sms3d.data` 做 gzip（约 5.5MB）；LZMA 压缩后是 4.56MB，下载体积约减少 17%，同时资源解压从 Emscripten 文件包加载改为 C++ LZMA 一次解压。

## 1.1 运行方式（不要直接双击 index.html）

- 浏览器在 `file://` 下禁止 fetch/XHR 读取 WebAssembly 和地图数据，直接双击 `index.html` 会失败。
- 现在 `index.html` 检测到 `file://` 会直接显示明确提示，不再发起 wasm 加载。
- 本地运行请双击 `serve.bat`：它会启动本地 HTTP 服务器（8080 端口）并自动打开 `http://localhost:8080/`。
- 也可以手动执行：`python -m http.server 8080 --directory C:\project\web\SMS3Dmap`，然后访问 `http://localhost:8080/`。
- 部署到 GitHub Pages 等 HTTPS 静态站点后可直接访问。

## 2. 持久化（P0）

- `build.bat` 增加 `-lidbfs.js`。此前只挂载了 `IDBFS` 却没有链接实现，加载时抛异常后静默退化成内存文件系统，导致刷新即丢失；现在 `dist/sms3d.js` 中包含完整的 IDBFS 实现。
- `pre.js` 中 `webPersist` 改为：同步进行中时记录 `pending`，完成后再补一次同步，避免修改恰好落在同步过程中时被丢弃。
- 网页端 `Init()` 现在与 Android 共用同一段数据同步逻辑：`first_run == 0 || data_version != 当前官方数据版本` 时重新同步 `region/`，并用“新数据 + 旧用户自建点位”的方式合并 `location.txt`，最后写入 `data_version` 和 `first_run`。
- 网页端的“当前官方数据版本”不再取 `GameVersion`，而是由 `tools/pack_assets.py` 对数据内容计算哈希并写入 `/bundle/data_version.txt`（例如 `data-9d8e6e1dca3bbe2f`）；数据一变就自动触发老用户重同步，不需要手工改版本号。Android/OHOS 仍使用 `GameVersion`。
- `WebPrepareData()` 只负责保证 `location.txt` 存在；`player_data.json` 不再内置，首次运行由程序按默认值创建并保存；区域文件和版本同步交给 `Init()`。
- 新增 `assets/location_anchors.json` 并打包；首次运行会复制到 `/sms3d-data/location_anchors.json`。
- 已知行为：与 Android 一致，版本升级时官方会覆盖 `region/` 区块文件，用户自建点位会保留。

## 3. 初始化进度与资源显示（P1）

- `index.html` 的 `setStatus` 把百分比限制在 0..90：GitHub Pages gzip 时，加载器拿到的是压缩后的 `Content-Length` 而接收字节数是解压后的长度，原比值可超过 100%（实测 212%）。
- 新增 `Module.webLoadStatus`，C++ 在 LZMA 解压/载入数据阶段显示 92%/96%，最终由 `wxReady` 置 100%。

## 4. 网页导入/下载等适配（P1）

- `分享点位`：网页端第二个选项改为“下载 location.txt 文件”，由 `Module.webDownloadText` 通过 Blob + `<a download>` 下载。
- `导入点位`：
  - 从剪切板：`Module.webReadClipboard()` 异步读取（`navigator.clipboard.readText()`），结果通过导出函数 `web_import_result(text, ok)` 回传 C++，导入状态 `selecting==4` 轮询消费；
  - 从本地文件：`Module.webPickTextFile()` 创建隐藏 `<input type=file accept=.txt>`，FileReader/`File.text()` 读取后同样回传。
- 单点“导出”保留原有的复制文本行为。
- 浏览器剪贴板/文件选择都需要用户授权，权限被拒绝时会给出错误提示。
- 外部链接：反馈问卷和移动端下载链接在网页端通过 `Module.webOpenUrl()` 直接在新标签页打开；仅当 `window.open` 被 WebView 拦截时才退化为当前页跳转，仍失败才复制到剪切板。

## 5. 浏览器定位（P2）

- `index.html` 实现 `Module.wxStartLocation()`：`navigator.geolocation.watchPosition` 更新 `Module.wxLoc`；失败后清除 watch，允许再次点击重试。
- 网页端“定位”按钮不再直接提示不支持，而是点击后请求定位权限并走原 C++ 的确定位/传送/测试人员锚点逻辑。
- 定位锚点表 `assets/location_anchors.json` 已打入数据包，首次运行复制到持久目录。
- 说明：定位权限只在用户点击“定位”时申请，不在页面加载时自动弹出。

## 6. 横屏与全屏（P2）

- 全屏按钮点击流程：`requestFullscreen()` → 尝试 `screen.orientation.lock('landscape')`；拿到返回值后不直接信任，而是按**实际视口宽高**决定是否启用 CSS 旋转兜底（部分 WebView 的方向锁会 resolve 但不旋转，或稍后才旋转）。
- 新增 `landscapeMode` 与 `reconcileOrientation()`：当且仅当处于“横屏模式”且浏览器仍给出竖屏视口时，才给 `.app` 加 90° CSS 旋转；一旦视口变成横屏（系统/浏览器自动旋转、全屏或方向锁生效），立即撤掉 CSS 旋转，避免两个 90° 叠加成 180° 或方向错误。该校正会在 `resize`、`orientationchange`、`screen.orientation.change`、`fullscreenchange` 及进入全屏后的多个延时点触发。
- `resize()` 与 `point()` 已适配旋转模式：画布尺寸按布局尺寸计算，指针坐标做逆变换，保证横屏下点击/拖动正确。
- 离开全屏/再点一次按钮会恢复竖屏或退出全屏。
- 局限：CSS 兜底旋转方向固定为顺时针 90°；在系统自动旋转关闭、且浏览器完全不给横屏视口的设备上，页面上端会指向设备右侧（需按此方向横持设备），这属于没有方向传感器信息时无法自动判定的限制。

## 7. 资源缓存（P2）

- 新增根目录 `sw.js`（Service Worker），并在 `index.html` 就绪后 2 秒通过 `caches.open` 预热 `dist/sms3d.js`、`dist/sms3d.wasm`、`dist/sms3d.data`。
- 策略：`index.html` 导航请求 network-first；`/dist/` 静态资源 cache-first。
- 缓存版本现在由 [tools/deploy_github.py](tools/deploy_github.py) 按发布内容哈希自动生成，并同时写入 `index.html` 的 `SW_CACHE_NAME` 和 `sw.js` 的 `CACHE_NAME`；不要手工维护这个版本号。
- 部署产物至少包括：`index.html`、`sw.js`、`dist/sms3d.js`、`dist/sms3d.wasm`、`dist/sms3d.data`、`.nojekyll`。`pre.js`、`src/`、`assets/`、`build/` 不需要上传（除非仓库本身需要保留源码）。
- 一键部署见 `DEPLOY_GITHUB.md` 和 `deploy_github.bat`。

## 8. 验证记录

使用本地 HTTP 服务（no-store）和无头 Edge 通过 CDP 验证：

- 首次加载约 2.2s 内就绪；LZMA 解包后 `/freetype/simhei.ttf` 9,753,388 字节（子集化后为 2,095,584 字节），734 个 region 文件，location 248 个。
- `Module.persistenceAvailable === true`，`typeof IDBFS === 'object'`。
- 写入 `location.txt` 自定义点位、`player_data.json` 的 `data_version` 后调用 `webPersist`，刷新（关闭服务器后由 Service Worker 离线提供）仍保留；同时 `data_version` 被 Init 同步回 `0.3.8.0`，自定义点位保留（`locations=249`）。
- 断网后重载仍可用，Service Worker 缓存中包含 index、js、wasm、data 五项。
- 进度百分比 `100000/50000` 的输入被夹到 90%。
- 通过 CDP 切换 390x844/844x390 视口验证：竖屏请求横屏时加 CSS 旋转，视口变为横屏后自动撤销；转回竖屏再次启用；退出按钮清除旋转模式。对应提交 `5e4277c`（缓存版本 `sms3d-web-fdd7a605ed70`）。
- 数据哈希版本验证：将旧 `data_version` 改回 `0.3.8.0` 并加入自建点位，刷新后自动重同步为 `data-9d8e6e1dca3bbe2f`，官方点位更新为 167 个，自建点位保留（locations=168）。
- 剪切板/文件选择桥接函数能回传文本到 `web_import_result`；下载函数能生成正确的 blob 文件名。
- geolocation 桥接、CSS 横屏切换及旋转后的指针坐标已测试。

## 9. 已知限制

- 与 Android 一致，数据版本升级会覆盖 `region/` 区块文件；用户自建点位保留。
- IDBFS 每次同步会遍历 `/sms3d-data` 下所有文件，文件很多时（734 个区块）在低端设备上可能产生明显耗时；当前每 5 秒同步一次。
- Service Worker 缓存版本由 `tools/deploy_github.py` 自动计算；如手工部署，仍需自行保证 `index.html` 与 `sw.js` 的缓存版本一致。
- 本地开发（localhost / 127.0.0.1）不再注册 Service Worker，并会自动注销旧的 Service Worker、清理 Cache Storage，避免 `build.bat` 重建后被本地缓存的旧 `dist` 误导；线上 GitHub Pages 仍正常使用 Service Worker 缓存。
- 微信内置浏览器如果限制了定位/剪贴板权限或强制竖屏，会走对应的降级/失败提示；CSS 旋转模式会把输入框一起旋转。

## 10. 字体子集化

- 完整字体移至 `tools/fonts/simhei-full.ttf`，只作为生成源，不再进入资源包。
- `tools/subset_font.py` 使用 fontTools 生成 `assets/freetype/simhei.ttf`，字符集 = 完整 GB2312（7445 个字符，含 6763 汉字及符号/标点/假名等）+ 项目源码、`preload_chars.txt`、`location.txt`、`index.html` 中出现的字符 + ASCII 可打印字符；实际 cmap 7541 个字符。
- 子集字体 2,095,584 字节（原 9,753,388 字节，21.5%）；单独 LZMA 后 1,027,872 字节（原 4,308,533 字节）。
- `dist/sms3d.data` 从 4,557,471 字节降至 1,277,621 字节（约减少 72%）。
- 生成命令：`python -m pip install fonttools` 后执行 `python tools/subset_font.py`；`sync_windows_assets.bat` 检测到 Windows 完整字体变化时也会自动重建子集。
- 覆盖限制：不在 GB2312 且不在当前项目/点位/源码字符集中的生僻字不会包含在子集内；如未来需要更大字符集，可修改 `tools/subset_font.py` 的字符集后重新生成。
