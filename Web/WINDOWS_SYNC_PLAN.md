# Windows 端代码同步方案（已执行替换）

## 执行状态（2026-12-17）

- 已将 Windows 的 `SMS3Dmap/SMS3Dmap.cpp`、`renderAPI.h`、`world_data.h` 原文件移至 `备份文件夹/网页版同步前备份_20261217_234105/`。
- 新代码已按 GBK（CRLF，无 BOM）写入 Windows 工程；网页源码仍为 UTF-8。
- 网页端 `build.bat` 使用 `-DSMS_WEB=1`；微信小游戏构建必须增加 `-DSMS_WECHAT_GAME=1`。
- 验证：网页端构建通过、无头浏览器运行到 `ready` 且 `web_debug_state` 正常；`SMS_WECHAT_GAME` 分支 Emscripten 语法检查通过；Windows Debug|x64 MSBuild 构建通过（0 error）。
- 未上传 GitHub。

## 0. 结论

- Windows 工程实际位置：`C:\project\Visual_Studio\深中3D导航地图\SMS3Dmap`。
- 网页工程：`C:\project\web\SMS3Dmap`。
- 对比（忽略换行符/编码）后，核心源码中真正有差异的只有 3 个文件：
  - `SMS3Dmap/SMS3Dmap.cpp`
  - `SMS3Dmap/renderAPI.h`
  - `SMS3Dmap/world_data.h`
- 其余核心文件已经一致：`concurrency.h`、`NAVIGATION.h`、`MVP.h`、`upgraded_list.h`、`smol-atlas.cpp/.h`、`lz4.c/.h`、`stb_image.h`，以及 `include/` 下的 `bimap.hpp`、`json.hpp`、`solar_track.cpp/.hpp`、`SolTrack.c/.h`。
- 网页版源码是 Windows 源码的超集：Web 修改基本都是 `__EMSCRIPTEN__` 分支或平台条件编译，Windows 现有代码没有被删掉。把这三个文件同步回 Windows 时，Windows 的编译结果基本不变。
- 本轮在网页端额外做了一个宏隔离：`renderAPI.h` 的 `Click_UI::Draw()` 中，`pad=min(window_width,window_height)/100;` 现在被 `#if defined(__EMSCRIPTEN__)` 包住；非 Emscripten 仍保持 `pad=window_height/100;`。这样同步回 Windows 不会改变 Windows UI 尺寸。
- 本轮未修改任何 Windows 文件，也未上传 GitHub。网页端已重新运行 `build.bat` 验证编译通过。

## 1. 需要同步到 Windows 的文件与内容

### 1.1 `SMS3Dmap/SMS3Dmap.cpp`

同步整个文件即可（Windows 现有平台代码都还在），差异全部为 Web/输入适配：

- 顶部两个条件：
  - `#ifdef _WIN32` → `#if defined(_WIN32)||defined(__EMSCRIPTEN__)`（创造模式点击/放置方块）。
  - 对 Windows 仍为真，Windows 行为不变。
- `#elif defined(__EMSCRIPTEN__)` 大段浏览器入口：
  - 调用 `WebUnpackAssets()`、`WebPrepareData()`；
  - `web_pointer/web_wheel/web_key/web_release_keys/web_open_page/web_page/web_import_result` 等导出；
  - `emscripten_webgl_create_context`、`emscripten_exit_with_live_runtime`、`Module.wxReady`、`web_frame` 驱动；
  - 启动错误写入网页 `fatal` 区域；
  - 公开 `web_debug_state` 中增加 part/info 等。
- 以上 Web 代码都在 `#elif defined(__EMSCRIPTEN__)` 内，Windows 编译不会进入。

### 1.2 `SMS3Dmap/renderAPI.h`

差异功能点：

1. 顶部增加 `#include <algorithm>`（Web 资源遍历排序使用，对 Windows 无害）。
2. `#elif defined(__EMSCRIPTEN__)` 下增加 `loadAsset()`、`loadTextAsset()`、`listAssets()`（从 `/bundle` 读）。
3. 增加 `webDataVersion()`（仅在 `__EMSCRIPTEN__` 编译）：读取 `/bundle/data_version.txt` 内容哈希；
   `Init()` 中官方数据版本判断改为：
   - Emscripten 用 `webDataVersion()`；
   - Android/OHOS/Windows 用 `GameVersion`。
4. `Init()` 的资产/区块/点位同步块改为 `#if defined(__ANDROID__)||defined(__OHOS__)||defined(__EMSCRIPTEN__)`，并把原来单独给 Web 的 `region_init.release(3)` 合并进去；
   `location_anchors.json` 首次复制也加入 `__EMSCRIPTEN__`。
5. 字体 LZMA 解压块包在 `#if !defined(__EMSCRIPTEN__)` 中；Windows 仍然保留原有的 `.lzma` 字体支持。
6. `Click_UI::Draw()`：
   - Web 端 `pad=min(window_width,window_height)/100;`（已用 `#if defined(__EMSCRIPTEN__)` 隔离）；
   - Windows/Android/OHOS 保持 `pad=window_height/100;`。
7. 网页端专属 UI 适配（都有 `#elif defined(__EMSCRIPTEN__)` 分支）：
   - “定位”按钮：Web 端发起浏览器 Geolocation，不再走 Windows 的“下载移动端软件”提示；
   - 移动端下载链接：Web 端用 `Module.webOpenUrl` 直接打开；
   - “分享点位”：Web 端第 2 项改为“下载 location.txt 文件”；
   - “导入点位”：Web 端增加异步剪贴板文件选择导入状态 `selecting==4`；
   - “建议/反馈bug”：Web 端新增 `Module.webOpenUrl` 直接打开。

这些分支在 Windows 上仍沿用原来的 `#ifdef _WIN32` / `#else` 代码，不受影响。

### 1.3 `SMS3Dmap/world_data.h`

差异全部为 Web 适配（已用 `__EMSCRIPTEN__` 隔离）：

1. 新增 `webImportText/webImportReady/webImportOk`（`__EMSCRIPTEN__`）。
2. `gps_poll()` 的 Web 分支：不再自动调用 `wxStartLocation`，只按节流读取 `Module.wxLoc`（授权由点击“定位”时发起）。
3. `copyTextToClipboard()` 的 Web 分支：改为调用 `Module.webCopyText`（原来走 `wx.setClipboardData`）。
4. `load_from_local()`、`getTextFromClipboard()` 增加 `#elif defined(__EMSCRIPTEN__) return {};`。
5. `微信小游戏` 注释改为 `网页端`。

Windows 相关代码无变化。

### 1.4 `SMS3Dmap/SMS3Dmap.vcxproj` / 文件编码

当前 Windows 源文件为 GB18030/GBK，网页端源文件为 UTF-8（无 BOM）。要真正共用同一份文件，必须统一编码。推荐方案：

- **最小风险方案**：把这三个共享文件以 **UTF-8 with BOM** 保存，再放进 Windows 工程。MSVC 会按 UTF-8 读取源码，但窄字符串字面量仍按系统执行字符集（中文 Windows 为 GBK）生成，和现有 `default_font=GBK` 的逻辑兼容；不需要改 `.vcxproj`，也不影响其他仍为 GBK 的文件。Emscripten 也接受 UTF-8 BOM。
- 如果希望两边字节完全一致（网页端当前无 BOM），则需把网页端这三个文件也改成 UTF-8 with BOM，或把 Windows 工程逐步整体迁到 UTF-8 并添加 `/source-charset:utf-8`（execution charset 保持 GBK）。
- **不要直接加 `/utf-8`**：`/utf-8` 会把源字符集和执行字符集都设成 UTF-8，Windows 端 `default_font=GBK` 和现有字符串字面量处理可能出问题。
- 换行符目前两边都是 CRLF，无需额外处理。
- 无需新增源文件：`LzmaDec.c`、`third_party/lzma`、FreeType 等 Windows 工程本来就有；Web-only 工具/资源不进 Windows 工程。

## 2. 不同步到 Windows 的网页专属内容

- 字体子集：`assets/freetype/simhei.ttf` 的 2.1MB 子集、`tools/subset_font.py`、`tools/fonts/simhei-full.ttf`。Windows 继续使用完整 SimHei。
- 初始资源 LZMA 打包：`tools/pack_assets.py`、`build/web-assets.lzma`、`WebUnpackAssets()`（虽然代码在共享文件内，但被 `__EMSCRIPTEN__` 隔离）、`/bundle/data_version.txt` 内容哈希机制。
- 网页外壳：`index.html`、`pre.js`、`sw.js`、IDBFS/Service Worker/本地代理/部署脚本/`tools/*`、`player_data.json` 资源移除（WebPrepareData 只在 Web 生效，Windows 的存档逻辑不动）。
- 网页版 `SMS3Dmap.cpp` 中的 `Module.wxBindInput/wxShowKeyboard/wxHideKeyboard/web_*` 等 JS 桥接，仅在 Emscripten 目标下编译。

## 2.1 网页端与微信小游戏的宏区分约定

- 网页浏览器版：由网页 `build.bat` 定义 `SMS_WEB=1`（已添加），代码用 `#if defined(SMS_WEB)`。
- 微信小游戏版：由微信小游戏构建在预处理器中定义 `SMS_WECHAT_GAME=1`，代码用 `#if defined(SMS_WECHAT_GAME)`；
  推荐在 `C:\project\WeChatProjects\SMS3Dmap\native\build_engine.bat` 的 `em++` 命令行加上 `-DSMS_WECHAT_GAME=1`（与现有 `-DSMS_NO_THREADS` 并列）。
- `__EMSCRIPTEN__` 只用于两端共享的 Emscripten 特性（单线程、无 iconv、WebGL2 等）；
  浏览器专用和微信小游戏专用代码分别用 `SMS_WEB`、`SMS_WECHAT_GAME` 隔离。
- 两个宏互斥；共享代码中建议加：
  ```cpp
  #if defined(SMS_WEB) && defined(SMS_WECHAT_GAME)
  #error "SMS_WEB and SMS_WECHAT_GAME are mutually exclusive"
  #endif
  #if defined(__EMSCRIPTEN__) && !defined(SMS_WEB) && !defined(SMS_WECHAT_GAME)
  #error "Emscripten build must define SMS_WEB or SMS_WECHAT_GAME"
  #endif
  ```
- Windows 原生构建不定义这两个宏（也不会定义 `__EMSCRIPTEN__`）。
- 后续把网页改动同步回 Windows 时，需要从当前 Windows/微信源码恢复旧的微信 `__EMSCRIPTEN__` 分支并放到 `SMS_WECHAT_GAME` 下；本计划之前列出的浏览器适配代码放到 `SMS_WEB` 下。

## 3. 风险与注意事项

- Windows 仓库当前有未提交改动（`git status` 已显示多个修改文件）。同步前先 commit/stash 或备份，避免覆盖本地修改；建议先只复制这三个文件并做 diff 审查。
- Windows 源码的 `__EMSCRIPTEN__` 分支原来是“微信小游戏”适配（`wx.getLocation`、`wx.setClipboardData`、`web_touch`、`web_main_loop` 等）；网页版把它替换成浏览器适配。如果 Windows 工程还需要用于编译微信小游戏，需要再加一个平台宏（例如 `SMS_WECHAT_GAME`）保留旧的 `wx` 分支，否则只影响 Windows 编译的目标不会暴露问题。
- 同步后用 Windows Debug/Release x64、Win32 重新构建，并测试：启动、中文文字/UI、IME 输入、鼠标点击、创造模式交互、小地图、导航、设置保存、剪贴板复制 location、反馈链接。
- 要长期“同一份核心代码”，建议下一步把公共文件放到一个共享目录，让 `.vcxproj` 和 `build.bat` 都引用它；本轮只做 Web 端准备和报告。

## 4. 对比文件位置

- 临时 UTF-8 转换后的 Windows 源码：工作区 `win_utf8/`（仅分析用）。
- 差异文件：工作区 `diff_renderAPI.h.txt`、`diff_world_data.h.txt`、`diff_SMS3Dmap.cpp.txt`。
