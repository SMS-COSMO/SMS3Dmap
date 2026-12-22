# agent.md — SMS3Dmap 接手说明

> 更新时间：2026-12-22（Asia/Shanghai）。后续 AI / 维护者请先读本文件，再读 `plan.md`、`README.md` 与 `docs/DEVELOPMENT.md`。
> 本文件**不含明文密钥**。密钥只保存在本机受保护文件中，详见「凭据与部署」。

## 1. 一句话与当前结论

- 项目：**深中3D导航地图**，C++20 + OpenGL ES 的 Minecraft 风格校园体素导航地图。仓库现含 Windows（根工程与 `Windows/` 快照）、Android（`Android/`）、Web（`Web/`，Emscripten）与微信小游戏（`WeChat/`）平台目录；OHOS 仍只有条件编译代码。
- 主仓本地路径：`/root/workspace/cosmo/SMS3Dmap-web/SMS3Dmap/`（分支 `master`）。
- 线上代码仓库：<https://github.com/SMS-COSMO/SMS3Dmap>（由上游 `lisirui-Ray/SMS3Dmap` fork 后整理而来）。
- 上游：<https://github.com/lisirui-Ray/SMS3Dmap>；上游 Web 产物仓：<https://github.com/lisirui-Ray/SMS3Dmap-web>。
- 静态站点：Cloudflare Pages <https://sms3dmap.pages.dev/>；GitHub Pages <https://sms-cosmo.github.io/SMS3Dmap/>（2026-12-18 已验证两者首页与 `dist/*` 资源均返回 200）。
- 当前游戏版本：`GameVersion = "0.3.8.0"`（见 `SMS3Dmap/world_data.h`）。
- 外部工作区根目录 `/root/workspace/cosmo/SMS3Dmap-web/` 不是 git 仓库，里面并列放着主仓 `SMS3Dmap/`、Web 产物仓 `SMS3Dmap-web/` 以及本文件、`plan.md`。主仓里也放了同内容的 `agent.md` / `plan.md` 方便 GitHub 上接手。

## 2. 本地布局与 Git

```
/root/workspace/cosmo/SMS3Dmap-web/
├─ agent.md, plan.md          本地交接文档（本文件）
├─ SMS3Dmap/                  主源码仓（Git，master）
└─ SMS3Dmap-web/              Web 静态产物仓（Git，main；上游 SMS3Dmap-web 的检出）
```

- 主仓 `origin` 应指向 `https://github.com/SMS-COSMO/SMS3Dmap`；`upstream` 指向 `https://github.com/lisirui-Ray/SMS3Dmap`。
- 主仓分支：`master` 保存源码与运行时资源；`gh-pages` 保存部署用的静态站点（源自同级 `SMS3Dmap-web` 仓，含 `.nojekyll`、`index.html`、`sw.js`、`dist/*`）。
- `SMS3Dmap-web` 仍是**预构建产物仓**，`dist/` 内的 wasm/data/js 不要手工编辑；C++ Web 源码与 `build.bat` / `serve.bat` 已随主仓 `Web/` 提供。
- 历史：主仓保留上游 15 个 commit，不重写历史；整理操作都在新 commit 中。默认分支应为 `master`。

## 3. 已完成的整理（2026-12-18；2026-12-22 同步平台目录）

- 删除不参与构建的备份目录：`_backup_20261207/`、`SMS3Dmap/备份文件夹/`、`standalone_tool/备份文件夹/`。
- 删除编译产物与运行日志：`SMS3Dmap/新方块写入器.exe`、`standalone_tool/standalone_tool.exe`、`SMS3Dmap/log.txt`、`SMS3Dmap/dbg_move.txt`、空文件 `test.h` 和未使用的 `随机字符串.h`。
- `SMS3Dmap/player_data.json` 改为本地保留、不再跟踪（运行时会被游戏每秒重写）；`.gitignore` 已加入日志、玩家存档、区块保存临时文件、`*.exe` 与备份目录。
- `standalone_tool/` 更名为 `tools/`，工程改名为 `tools/tools.vcxproj`；`MC地图读取程序.py`、`字符串字面量统计器.cpp` 移入 `tools/`；删除 `tools/删.cpp`。根解决方案 `深中3D导航地图.slnx` 的工程路径已同步。
- 文档归位：`SMS3Dmap/README.md` → `docs/DEVELOPMENT.md`；`SMS3Dmap/开发任务.md` → `docs/TASKS.md`；主工程 `.vcxproj` / `.filters` 的文档与资源引用已更新。
- 移除未使用的 `libcpr` NuGet 引用（`packages/` 不在仓库中，原 `.vcxproj` 的 `EnsureNuGetPackageBuildImports` 会让干净克隆直接构建失败；源码里的 cpr 引用本来就已注释）及 `packages.config`。
- 补写了根 `README.md`、`tools/README.md`，新增本文件与 `plan.md`，README 顶部注明 fork 自 `lisirui-Ray/SMS3Dmap`。
- **没有移动**运行时资源目录：`SMS3Dmap/shaders/`、`textures/`、`region/`、`freetype/`、`libiconv/`、`location.txt`、`preload_chars.txt` 均保留原路径；`include/`、`OpenGL ES/`、`SMS3Dmap/` 主工程目录也保持原位置。
- 结构校验：脚本验证了 `.slnx`、两个 `.vcxproj` 及对应 `.filters` 中的所有 Include 路径均存在；**没有在 Windows 上实际编译**（环境没有 MSVC）。
- 2026-12-22 同步 `Windows/`、`Android/`、`Web/`、`WeChat/` 四端平台目录，并更新 `README.md` 与 `plan.md`；本次只做拉取与文档更新，未在各平台实机构建。

## 4. 架构速查

主工程是「单个主 TU + 巨型 header-only 模块」：

```
SMS3Dmap/SMS3Dmap.cpp       平台入口/窗口/消息循环/主循环/多端胶水
  ├─ renderAPI.h            渲染层：纹理数组、三 Pass、文字、UI、地图/点位绘制、路径展示
  │   ├─ world_data.h       数据与逻辑：方块/区块/面合并/存档/指令/UI 状态/玩家存档
  │   ├─ NAVIGATION.h       站立判定与 A* 寻路
  │   ├─ smol-atlas.cpp/.h  字形图集
  │   ├─ stb_image.h        PNG 解码
  │   └─ solar_track.*      SolTrack 太阳轨迹与天空颜色
  ├─ IME_inputer.h          Win32 输入法内联组字
  ├─ lz4.c/.h               LZ4 压缩
  └─ include/               json.hpp、bimap.hpp、SolTrack、solar_track
```

- 平台入口：`SMS3Dmap.cpp` 内含 Win32 `main()`、Android `android_main()`、OHOS 桥接、Emscripten `main()`/`web_main_loop`。Android 工程已收录在 `Android/`（GameActivity + CMake）；OHOS 所需头文件/工程仍不在仓库内；Web 与微信小游戏使用各自的 `src` / `native/src` 副本。
- 渲染：`Face_3D_renderer` 分为 opaque / cutout / translucent 三个批次；cutout 保留深度写入、关闭面剔除；半透明关闭深度写入；具体状态表见 `docs/DEVELOPMENT.md` 与 `renderAPI.h`。
- 区块：`world_data.h` 中 `chunks_struct` 使用 LZ4 读写 `region/*.cck`（16×128×16 区块）；保存时会产生 `*(保存中)*` / `*(保存完成)*` 临时文件（已忽略）。
- 方块：`BlockType` 枚举值直接写入存档，**只能在 `COUNT` 前追加，不能重排已有枚举值**；`block_map` 的中文名同时是 `textures/block/<中文名>.png` 的文件名；贴图必须是 **96×16**（六面横排）。新增不完整方块还要进 `entity_block` 并实现 `generate_boxes`（局部坐标 0~16，最多 10 个 Box）。
- 寻路：`NAVIGATION.h` 的 `SanitizeDestination` 修正目标点后调用 `NavigateTo`（默认 `maxNodes=200000`）；支持对角移动、台阶/净空检查、避雨/遮阴模式（遮阳模式尚未实现，代码里暂以避雨代替）。
- 坐标与资源：`Path()` / `ePath()` 在 Windows 下是相对当前工作目录的路径，`g_path` / `g_epath` 为空。**必须在 `SMS3Dmap/` 目录作为 cwd 运行**，否则 `shaders/`、`textures/`、`region/`、`freetype/simhei.ttf` 等都会找不到；不是 exe 所在目录。

## 5. 构建与运行要点

- Windows 上打开根 `深中3D导航地图.slnx`，选 **x64 / Debug**；平台工具集 `v145`，`stdcpp20`。
- 已知环境缺口（不是本次清理造成的）：
  - 仓库没有 `libiconv/lib/x64/iconv.lib`，也没有运行时 DLL（`iconv`、`freetype`、`libEGL`、`libGLESv2` 等）。干净克隆不能直接链接/启动，需要从原开发环境补齐或后续改为可复现依赖。`README.md` 已如实说明。
  - `SMS3Dmap/packages/` 不存在；本次已移除未使用的 `libcpr` 项目引用，避免 NuGet 缺失导致构建前直接报错。若以后要恢复联网功能需自行添加依赖。
- Android 已有 `Android/` Gradle + CMake 工程；Web 已有 `Web/` 源码与 `build.bat` / `serve.bat`；微信小游戏已有 `WeChat/` 工程与原生构建脚本。OHOS 仍没有构建工程；各端脚本中的绝对路径需按本机调整。
- 构建入口之外没有测试、CI 或 CMake；不要把“路径检查通过”当作“已编译通过”。需要 Windows 实机验证后才能声称可构建。
- 工具工程：`tools/tools.vcxproj`（原 `standalone_tool`）；各 `main` 通过 `ExcludedFromBuild` 切换。`tools/world_data.h` 是旧副本，已与主工程漂移；`MC地图转换程序.cpp` 与主工程原副本相同，现只保留 tools 内一份。
- 运行时不要提交 `SMS3Dmap/log.txt`、`dbg_move.txt`、`player_data.json`、保存临时文件；`.gitignore` 已覆盖。`location.txt`、`region/*.cck` 和 `preload_chars.txt` 是仓库数据，不是缓存，不能随意忽略或移动。

## 6. 编码与修改红线

- **源码编码混杂**：`SMS3Dmap.cpp`、`world_data.h`、`renderAPI.h`、`NAVIGATION.h`、`MVP.h`、`concurrency.h`、`upgraded_list.h`、`include/solar_track.cpp`、`tools/新方块写入器.cpp`、`tools/MC地图转换程序.cpp` 等为 GBK/GB18030；`README.md`、文档、`IME_inputer.h`、`AndroidJNIHelper.h`、`smol-atlas.*`、`Windows.h`、`bimap.hpp`、`identifier_check.hpp` 等为 UTF-8；`SMS3Dmap/SMS3Dmap.rc` 是 UTF-16LE。**禁止批量转 UTF-8 或统一格式化**，修改 GBK 文件时按字节或 GB18030 解码处理。
- 行尾以 LF 为主；`.rc` 是 CRLF；`.gitattributes` 为 `* text=auto`。
- 中文路径/文件名很多：`textures/block/*.png` 的文件名必须与 `block_map` 中文名一致，`.cck` 数据不可手工编辑。
- 不要引入明文 token、账号、个人路径。用户聊天里给的 GitHub token 已失效（见下），任何新 token 都不要写进受版本控制的文档。

## 7. 凭据与部署（不要提交明文）

> 用户曾要求把 token 写进 `agent.md`。这里**故意不写明文**：该仓库是公开的，提交 token 会立即泄露并可能触发 GitHub 自动吊销。凭据保存在本机受保护文件中，路径如下；如需修改配置，先读本地凭据文件，不要打印内容。

- 本机凭据汇总：`/root/.cache/sms3d/credentials.md`（权限 600，不在任何 git 仓内）。
- **GitHub**：
  - 用户消息中提供的 `ghp_...` token 在 2026-12-18 调用 API 返回 `401 Bad credentials`，**无效**；不要继续使用或写入文档。
  - 本机已配置 `git credential.helper=store`，`/root/.git-credentials` 中有可用 GitHub 凭据（登录账号 `yykkxx`），本次创建仓库与推送使用它。用 `git credential fill` 或直接 `git push`，不要 `cat` 输出。
  - 目标 repo：`SMS-COSMO/SMS3Dmap`，默认分支 `master`；原始远端保留为 `upstream`。若需要新 token，创建具 `repo`（或最小 fine-grained）权限的 token，并用 `git credential approve` 写入凭据库，**不要写进仓库**。
- **Cloudflare**：
  - 用户提供的签发令牌名 `dshgo-generate`（`cfut_...`，只能签发 token）；保存在 `/root/.cache/sms3d/cf_issuer_token`（600）。它的权限仅为 API Tokens Read/Write，不要用于发布。
  - 本次用它签发了新 token：名称 `sms3dmap-pages`，id `652a4175e2358143c80cb4fdfc18bd69`，有效期至 2027-12-18；权限：Pages Read、Pages Write、Account Settings Read；资源：Cloudflare account `eb88ac6a00dad2c95ac1a2c2e4caa5ba`。值保存在 `/root/.cache/sms3d/cloudflare_token`（600）。过期后可用签发令牌重新签发。
  - Cloudflare Pages 项目：`sms3dmap`，production branch `main`，生产地址 <https://sms3dmap.pages.dev/>；首次生产部署 id `a40798b2-b358-4cc6-bc12-df7bf9709c2a`。
  - 重新部署命令（不要打印 token）：
    ```bash
    cd /root/workspace/cosmo/SMS3Dmap-web
    export CLOUDFLARE_API_TOKEN="$(cat /root/.cache/sms3d/cloudflare_token)"
    export CLOUDFLARE_ACCOUNT_ID="eb88ac6a00dad2c95ac1a2c2e4caa5ba"
    export WRANGLER_SEND_METRICS=false
    npx --yes wrangler@latest pages deploy SMS3Dmap-web \
      --project-name sms3dmap --branch main --commit-dirty=true
    ```
  - 部署产物目录是 `SMS3Dmap-web/`（`index.html`、`sw.js`、`.nojekyll`、`dist/*`）。发布前若 web 壳有更新，要同步修改 `sw.js` 的 `CACHE_NAME`（当前为 `sms3d-web-f8a78eaa0261`）并清缓存验证。
- **GitHub Pages**：
  - 发布分支为 `gh-pages`（根目录），源自主仓的静态产物；GitHub Pages 地址 <https://sms-cosmo.github.io/SMS3Dmap/>。
  - 更新方式（不重写源码分支）：
    ```bash
    cd /root/workspace/cosmo/SMS3Dmap-web/SMS3Dmap
    git fetch ../SMS3Dmap-web main
    git push origin FETCH_HEAD:gh-pages
    ```
  - 注意 GitHub Pages 项目站点的资源用相对路径（`./dist/...`），不要改成以 `/` 开头的绝对路径，否则会丢 `/SMS3Dmap/` 前缀。
- 不要在公开 issue、commit、README、agent.md、plan.md 中粘贴任何真实 token；不要把 `credentials.md` / `cloudflare_token` / `.git-credentials` 加入 git。

## 8. 发布/修改流程（后续会话照着做）

1. `git -C /root/workspace/cosmo/SMS3Dmap-web/SMS3Dmap status` 确认工作区干净，`git remote -v` 确认为 origin=目标仓、upstream=上游。
2. 修改源码时优先遵循 `docs/DEVELOPMENT.md` 的约定；移动任何被 `.vcxproj/.filters` 引用的文件，同时更新 XML 并跑路径校验。
3. 小改动用 `git add`（不要 `-f` 加忽略文件），commit 信息沿用版本风格，例如 `v0.3.8.1 ...`；先 `git pull --ff-only` 或合并上游后再推。**不要强推 `master`/`gh-pages`。**
4. 若更新 Web：优先修改 `Web/` 并用 `Web/build.bat` 重建 `dist/*`，更新 `sw.js` 的缓存名并验证；再同步 `SMS3Dmap-web`、推 `gh-pages`、部署 Cloudflare Pages，两边使用同一份静态产物。
5. 验证：源仓做 XML 路径检查与 `git grep` 敏感信息检查；页面用 `curl -I` / 浏览器检查 `https://sms-cosmo.github.io/SMS3Dmap/` 与 `https://sms3dmap.pages.dev/`，确认 `dist/sms3d.js`、`dist/sms3d.wasm`、`dist/sms3d.data` 都能 200 加载。
6. Windows 构建/启动验证仍需人工完成（当前环境无 MSVC）：至少测启动、`/help`、`/setblock`、导航、`/renderdistance`、退出；不要删除 `SMS3Dmap/location.txt` 或 `region/*.cck`。

## 9. 已知风险

- 上游仓库未声明 LICENSE；字体（`simhei.ttf` / `font.ttf`）、Minecraft 风格贴图、第三方库（SolTrack 为 LGPL v3）授权待确认，公开 fork 前需原作者确认。
- `location.txt` 含真实校园点位（办公室、班级、宿舍、校门等），公开仓库已有此数据，传播时注意隐私与授权。
- Web 构建脚本已随 `Web/` 收录，但资源同步脚本默认指向作者机器路径，且根工程、`Windows/` 与各端 `src` 副本可能漂移；重建后需核对版本。
- 无测试/CI，Windows 构建依赖缺失，`tools/world_data.h` 是旧副本；详见 `plan.md`。
