# SMS3Dmap 网页端项目框架

> 用途：跨平台统一会话中的 Web 端框架说明。只描述项目结构、模块分工和运行流程；构建、部署和同步细节见末尾的关联文档。

## 1. 定位与技术栈

- **浏览器端 3D 校园导航**：地图、碰撞、UI、搜索、A* 等核心逻辑与 Windows 端共享同一套 C++，不是 JS 重写。
- **编译与渲染**：C++20 → Emscripten → WebAssembly；图形接口为 WebGL 2。
- **前端外壳**：原生 `HTML + CSS + JavaScript`，无前端框架、无打包器、无后端服务。
- **部署形态**：静态站点，运行产物发布到 GitHub Pages：<https://lisirui-ray.github.io/SMS3Dmap-web/>。
- **工程根目录**：`C:\project\web\SMS3Dmap`。

## 2. 目录结构

```text
C:\project\web\SMS3Dmap\
├─ index.html          # 页面外壳、UI、JS↔C++ 桥接、输入法/全屏逻辑
├─ pre.js              # Emscripten 启动前钩子：挂载 IDBFS
├─ sw.js               # Service Worker：离线缓存
├─ build.bat           # 构建入口
├─ serve.bat           # 本地 HTTP 预览入口
├─ sync_windows_assets.bat
├─ deploy_github.bat   # 发布入口
├─ src\                # 共享 C++/C 源码的 UTF-8 副本（含 Web 分支）
│  ├─ SMS3Dmap.cpp     # Emscripten 入口、web_* 导出、浏览器适配
│  ├─ renderAPI.h      # 渲染与 UI 绘制、WebGL 2 适配
│  ├─ world_data.h     # 数据结构、游戏逻辑、设置、指令
│  ├─ NAVIGATION.h     # 寻路/导航
│  ├─ smol-atlas.*、solar_track.*、SolTrack.*、lz4.*
│  ├─ third_party\lzma\LzmaDec.c
│  └─ ...
├─ assets\             # 官方数据资源
│  ├─ location.txt、location_anchors.json、preload_chars.txt
│  ├─ region\、shaders\、textures\
│  └─ freetype\simhei.ttf（子集字体）
├─ tools\
│  ├─ sync_windows_assets.py   # Windows 官方数据 → assets/
│  ├─ pack_assets.py           # assets/ → build/web-assets.lzma
│  ├─ subset_font.py           # 生成字体子集
│  └─ deploy_github.py         # 版本哈希、发布与推送
├─ build\              # 中间产物（web-assets.lzma、.o）
├─ dist\               # 发布产物：sms3d.js、sms3d.wasm、sms3d.data
└─ *.md                # 说明文档
```

相关外部目录：

| 路径 | 角色 |
|---|---|
| `C:\project\Visual_Studio\深中3D导航地图\SMS3Dmap` | Windows 端工程：共享 C++ 和官方数据的源 |
| `C:\project\web\SMS3Dmap-web` | GitHub Pages 发布副本，只放构建产物，不手改 |
| `C:\project\web\.tools\emsdk` | Emscripten / Node / Python 工具链 |
| `C:\project\WeChatProjects\SMS3Dmap` | 微信小游戏工程，独立维护 |

## 3. 模块分工

| 模块 | 职责 |
|---|---|
| `index.html` | 顶栏与各页面 UI、加载进度、设置/导航对话框、WebGL `canvas`、输入框、全屏/横屏、Pointer/键盘/文本事件，把事件转成 C++ 的 `web_*` 调用。 |
| `pre.js` | 在 Emscripten `preRun` 把 IDBFS 挂载到 `/sms3d-data`，提供 `Module.webPersist`（带重入保护的 IndexedDB 同步）。 |
| `sw.js` | 线上 Service Worker：缓存页面壳和带版本参数的 dist 资源，支持离线；localhost 会自动注销 SW 并清缓存。 |
| `src/SMS3Dmap.cpp` | 共享 C++ 主入口；在 `SMS_WEB` 分支实现浏览器入口、资源解压、数据初始化、键盘/触摸/页面/文本等 `web_*` 导出。 |
| `src/renderAPI.h` | 共享渲染与 UI；Web 端走 WebGL 2（原 ES 3.1/3.2 的持久缓冲区能力使用 TriVBO 回退路径）。 |
| `src/world_data.h` | 共享数据模型与游戏逻辑：地图数据、玩家与设置、指令解析、交互规则等。 |
| 其余 `src/` | 导航寻路、太阳轨迹、LZ4/LZMA 解压、字体/图集等共享支撑代码。 |
| `assets/` | 只放官方数据与生成资源；不放玩家存档 `player_data.json`。 |
| `tools/` 与批处理 | 构建链：同步、压缩、字体子集、版本哈希、发布。 |

Web 专属适配**不是单独的源码目录**，而是连同共享代码放在 `src/` 中，通过 `SMS_WEB` / `__EMSCRIPTEN__` 条件编译区分；微信小游戏使用独立的 `SMS_WECHAT_GAME` 分支。

## 4. 启动与运行流程

1. 浏览器加载 `index.html`、Service Worker（线上）以及带 `?v=<版本>` 的 `dist/sms3d.js / .wasm / .data`。
2. `pre.js` 的 `preRun` 挂载 `/sms3d-data` 的 IDBFS，读取浏览器 IndexedDB 存档。
3. C++ 主入口用 LZMA 解码 `/bundle/web-assets.lzma`，把 `assets/` 解压到内存文件系统；`WebPrepareData()` 确保 `location.txt` 存在。
4. `Init()` 比较本地 `data_version` 与官方资源包内的 `/bundle/data_version.txt`；不一致时同步官方 `region/`，并以“新官方点位 + 用户自建点位”的方式合并 `location.txt`。
5. 主循环由 JS 调用 `web_frame`；渲染与游戏状态在 C++ 中。鼠标、触摸、滚轮、键盘分别走 `web_pointer`、`web_touch`、`web_wheel`、`web_key`。
6. 页面切换和输入框通过 `web_open_page`、`web_text_input`、`web_text_submit`、`Module.wxShowKeyboard` 等桥接。C++ 侧发起下载、打开链接、定位、导入时，调用 `Module.*` 的浏览器实现。
7. JS 每 5 秒及页面隐藏时调用 `Module.webPersist()`，经 `FS.syncfs` 写回 IndexedDB。

```text
index.html ──加载──> dist/sms3d.js + sms3d.wasm + sms3d.data
     │                         │
     │ pre.js → IDBFS          └─ /bundle/web-assets.lzma（官方资源包）
     │                         └─ C++ main → Init() → WebGL 2 主循环
     │ web_pointer / web_key / web_text_*        ▲
     └───────────────────────────────────────────┘
                UI 与输入事件
```

## 5. 数据层

- **`/bundle/`**：构建时由 `pack_assets.py` 打进的只读官方资源，包括 `location.txt`、`location_anchors.json`、`region/`、`shaders/`、`textures/`、`freetype/simhei.ttf` 和 `data_version.txt`。
- **`/sms3d-data/`**：浏览器本地的玩家数据，由 IDBFS 持久化到 IndexedDB。包含 `player_data.json`、玩家 `location.txt`、`location_anchors.json`、`region/` 等。
- **`data_version`**：由官方资源内容哈希生成（不是 Win 端 `GameVersion`）；数据改变就触发老用户重同步。官方 `region/` 会覆盖，用户自建点位保留。
- **`player_data.json`**：不内置、不打包、不从 Windows 同步；每个浏览器首次运行按 C++ 默认值创建。存档按 origin 隔离，当前**没有跨平台账号/云存档**。

## 6. 跨平台边界

- `SMS3Dmap.cpp`、`renderAPI.h`、`world_data.h` 等共享 C++ 的源头是 Windows 工程（GBK、CRLF、无 BOM）；Web 的 `src/` 是 UTF-8 副本。共享代码改动应先在 Windows 端完成，再复制 UTF-8 到 Web。
- 官方数据由 Windows 流向 Web：`build.bat` 在打包资源前自动调用 `sync_windows_assets.py`，不需要再手工先跑 `sync_windows_assets.bat`。
- 微信小游戏工程不在 Web 端修改；它使用 `SMS_WECHAT_GAME=1` 构建。Web 使用 `SMS_WEB=1`；`__EMSCRIPTEN__` 只表示两端共用的 Emscripten 特性。
- Web 专属的外壳、字体子集、打包脚本、部署脚本和文档不需要同步回 Windows/微信。

## 7. 构建链路

```text
Windows 官方数据 ──sync_windows_assets.py──> assets/
assets/         ──pack_assets.py──────────> build/web-assets.lzma ─┐
src/ + emsdk    ──em++────────────────────> dist/sms3d.js/.wasm   ─┼─> index.html + pre.js + sw.js
                                                                   └─> dist/sms3d.data
```

- `build.bat`：同步 Windows 数据 → LZMA 打包 → 编译 C/C++ → 生成 `dist/`。
- `serve.bat`：本地 HTTP 预览；不能直接 `file://` 打开 `index.html`。
- `deploy_github.bat`：构建（或 `--skip-build`）→ 计算缓存版本 → 推送发布副本。版本与缓存细节见 [DEPLOY_GITHUB.md](DEPLOY_GITHUB.md)。

## 8. 关联文档

- [DEPLOY_GITHUB.md](DEPLOY_GITHUB.md)：部署、缓存版本与发布记录。
- [SYNC_WINDOWS_DATA.md](SYNC_WINDOWS_DATA.md)：Windows 官方数据的同步范围与老用户更新行为。
- [WEB_FIXES.md](WEB_FIXES.md)：早期网页移植修复与已知限制（历史）。
- [WINDOWS_SYNC_PLAN.md](WINDOWS_SYNC_PLAN.md)：Windows ↔ Web 源码迁移和平台宏方案（历史）。
- [PERFORMANCE_HANDOFF.md](PERFORMANCE_HANDOFF.md)：性能测试与渲染交接（历史）。
