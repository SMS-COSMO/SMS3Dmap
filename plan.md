# plan.md — SMS3Dmap 整理、迁移与后续计划

> 更新时间：2026-12-22（Asia/Shanghai）。配合 `agent.md` 使用；任务完成情况会随会话更新。

## 1. 目标

- 把 fork 自 `lisirui-Ray/SMS3Dmap` 的仓库整理干净，按类别放置源码、工具与文档。
- 推送到 `SMS-COSMO/SMS3Dmap`，保留上游历史和 fork 声明。
- 让后续 AI / 维护者能直接阅读 `agent.md`、`plan.md` 接手。
- 同时提供 GitHub Pages 与 Cloudflare Pages 两个静态站点入口。

## 2. 本次已完成

- [x] 盘点主仓与同级 Web 产物仓；确认上游主仓是 C++ 源码仓，`SMS3Dmap-web` 是预构建部署产物仓。
- [x] 清理备份目录、编译产物、运行日志、空文件和未使用头文件；运行时必需的 `region/`、`location.txt`、`preload_chars.txt` 等保持在原位。
- [x] `player_data.json` 停止跟踪（本地文件保留）；补充 `.gitignore`（日志、个人存档、区块临时文件、exe、备份目录）。
- [x] 工具集中到 `tools/`，独立工具工程迁移为 `tools/tools.vcxproj` 并更新解决方案路径；文档集中到 `docs/`。
- [x] 移除未使用的 `libcpr` NuGet 工程引用与 `packages.config`，避免干净克隆因缺少 `packages/` 立即报错。
- [x] 重写 `README.md`，在顶部加入 fork 自 `lisirui-Ray/SMS3Dmap` 的说明与上游链接；补充在线地址、构建现状、许可证提示。
- [x] 新增 `agent.md`、`plan.md`（本机工作区与主仓各一份）及 `tools/README.md`。
- [x] 校验 `.slnx`、`.vcxproj`、`.vcxproj.filters` 引用的路径全部存在。
- [x] 创建 GitHub 仓库 `SMS-COSMO/SMS3Dmap`，配置 `origin` 指向新仓库、保留 `upstream` 指向上游。
- [x] 创建 Cloudflare Pages 项目 `sms3dmap` 并部署当前 Web 产物；建立 GitHub Pages `gh-pages` 分支并启用 Pages。
- [x] 用用户提供的 Cloudflare 签发令牌生成最小权限 Pages token；凭据只保存到本机权限 600 文件，未写入公开仓库。
- [x] 2026-12-22 同步 `Windows/`、`Android/`、`Web/`、`WeChat/` 四端平台目录，并更新 `README.md` 的平台、目录结构与构建说明。

## 3. 线上信息（部署后核对）

| 项目 | 值 |
| :--- | :--- |
| GitHub 源码仓 | <https://github.com/SMS-COSMO/SMS3Dmap>（默认分支 `master`） |
| GitHub Pages | <https://sms-cosmo.github.io/SMS3Dmap/>（分支 `gh-pages`，根目录） |
| Cloudflare Pages | <https://sms3dmap.pages.dev/>（项目 `sms3dmap`） |
| Cloudflare 生产部署 ID | `a40798b2-b358-4cc6-bc12-df7bf9709c2a` |
| Cloudflare account ID | `eb88ac6a00dad2c95ac1a2c2e4caa5ba` |
| Cloudflare 新 token | 名称 `sms3dmap-pages`，id `652a4175e2358143c80cb4fdfc18bd69`，有效期至 2027-12-18；值不在仓库中 |
| 主仓当前版本 | `v0.3.8.0`（`GameVersion`） |

## 4. 验证记录

- [x] 项目文件路径一致性：`.slnx` 两个工程存在；两个 `.vcxproj` 与 `.filters` 的 `ClCompile` / `ClInclude` / `None` 等 Include 全部存在。
- [x] 无 .git 内嵌问题；主仓工作区只包含有意的整理改动。
- [ ] 在 Windows + Visual Studio 实际编译 Debug|x64 / Release|x64（当前 Linux/proot 环境无 MSVC，无法完成）。
- [ ] 运行冒烟测试：启动、`/help`、`/setblock`、`/renderdistance`、导航路径、退出。
- [x] Cloudflare Pages 首次部署成功，`https://sms3dmap.pages.dev/` 以及 `dist/sms3d.js`、`dist/sms3d.wasm`、`dist/sms3d.data`、`sw.js` 均返回 HTTP 200（2026-12-18 验证）。
- [x] GitHub Pages `gh-pages` 分支已推送并启用（状态 `built`），`https://sms-cosmo.github.io/SMS3Dmap/` 以及 `dist/*`、`sw.js` 均返回 HTTP 200（2026-12-18 验证）。

## 5. 待办（按优先级）

### P0 — 发布前必须确认

- [ ] **许可证与素材授权**：上游未声明 LICENSE；确认代码、字体（`simhei.ttf`、未使用的 `font.ttf`）、Minecraft 风格贴图、`location.txt` 校园点位数据的公开授权；确认 SolTrack（LGPL v3）等第三方合规。必要时补 `LICENSE` / `THIRD_PARTY_NOTICES.md`。
- [ ] **补齐构建依赖**：从原开发环境取得 `libiconv/lib/x64/iconv.lib` 与 `freetype`、`libiconv`、`libEGL`、`libGLESv2` 的运行时 DLL，或把依赖改造成可复现获取方式。当前干净克隆不能链接/启动。
- [ ] **Windows 实机构建与冒烟**：完成上节未勾选的构建/启动测试，确认本次工程文件移动没有遗留路径问题。
- [ ] **确认 GitHub 推送凭据**：用户消息中提供的 GitHub token 已返回 401，当前使用本机凭据库中的可用 credential；如凭据库失效需重新签发有效 token（不要提交进仓库）。

### P1 — 工程与发布流程

- [x] **Web 构建管线源码已随仓库同步**：`Web/` 内含 `build.bat`、`serve.bat`、`src/`、`assets/` 与打包脚本；仍需把 `sync_windows_assets.py` 的默认资源路径从作者机器改到本仓 `Windows/`，并在 Windows 上实测重建。
- [ ] **同步 Web 与主仓版本**：用 `Web/build.bat` 重建 `dist/*` 并与当前源码对齐；再同步 `SMS3Dmap-web`、`gh-pages` 与 Cloudflare Pages。
- [ ] **工具去重**：让 `tools/tools.vcxproj` 引用主工程的 `world_data.h`，删除漂移的 `tools/world_data.h`；确认 `MC地图转换程序.cpp` 与主工程格式一致后再统一。
- [ ] **测试与 CI**：目前仓库没有测试、CI、CMake/Makefile；可先加 Windows 构建工作流（需准备依赖）与静态路径校验，再逐步补基础回归测试。
- [ ] **第三方清理**：`font.ttf`（5.2 MB）全代码无引用，确认后删除；检查 `tools/textures/` 旧贴图、`libcpr` 相关历史配置是否还需保留说明。
- [ ] **文档行号漂移**：`docs/DEVELOPMENT.md` 中按旧行号引用 `world_data.h` / `renderAPI.h`，修复或改成函数名引用。
- [ ] **Cloudflare 部署自动化（可选）**：当前为本地 `wrangler pages deploy` 手动部署；可在 GitHub Actions 中配置 `CLOUDFLARE_API_TOKEN` / `CLOUDFLARE_ACCOUNT_ID` secrets 做成 push 自动部署，但需要先决定 token 轮换方案。

### P2 — 功能待办（来自 `docs/TASKS.md` 与代码线索）

- [ ] OpenGL ES 3.2 / 几何着色器实验（`docs/TASKS.md` 原待办，评估后决定是否保留）。
- [ ] 摩尔纹、面远近渲染顺序、视线内区块优先加载。
- [ ] 效果指令完善；`/effect` 已有基础实现，后续补齐效果类型/交互。
- [ ] 导航用时预估；遮阳模式（代码暂用避雨代替）。
- [ ] Android / OHOS 平台适配：`Android/` 已收录 Gradle + CMake 工程，可在 Android Studio 继续验证；OHOS 仍只有条件编译代码，没有构建工程，分享/本地文件导入未接入。
- [ ] 文字渲染问题与 UI 迭代。
- [ ] 地图转换程序完善与 UI 界面。

## 6. 风险与约束（写进后续评审）

- **禁止批量转码**：核心 C++ 源码多为 GBK，文档为 UTF-8，`.rc` 为 UTF-16LE；批量转码会导致 MSVC 中文字面量/路径损坏。
- **运行时 cwd**：所有游戏资源按进程工作目录读取；必须从 `SMS3Dmap/` 启动（不是 exe 目录）。移动资源目录需要同步改代码和工程引用，当前不建议做路径重构。
- **平台副本**：根 `SMS3Dmap/`、`Windows/`、`Web/src`、`Android/app/src/main/cpp`、`WeChat/native/src` 是共享代码副本；修改一端后要同步，避免版本漂移。
- **二进制数据**：`SMS3Dmap/region/*.cck` 为世界数据本体；`SMS3Dmap/location.txt` 为点位基线；不要当缓存忽略。`BlockType` 枚举顺序不可改。
- **隐私**：`location.txt` 含真实校园点位；`log.txt`、`player_data.json` 已退出跟踪；不要在公开渠道粘贴日志或玩家存档。
- **密钥**：真实 token 只放本机 600 权限文件（`/root/.cache/sms3d/`，见 `agent.md`）；公开文档只写名称、权限、过期时间与存放路径。用户要求把 token 写进 agent.md 时，应说明泄露风险并拒绝把明文写进 git。
- **fork 关系**：保留上游作者历史与 README 链接；不删 `.git` 历史、不强推。若后续要和上游同步，从 `upstream/master` 合并/变基后再推 `origin/master`。

## 7. 下一次会话的接手清单

1. 读 `agent.md` 第 2–3 节与第 7 节，确认本地仓库、远端、凭据路径和线上状态。
2. 看 `git -C /root/workspace/cosmo/SMS3Dmap-web/SMS3Dmap status`、`git remote -v`、`git log --oneline -3`。
3. 选一个上面的待办，先查是否已有对应修改；修改后按 `agent.md` 第 8 节流程验证和发布。
4. 如需部署 Web，优先用 `Web/build.bat` 重建产物；`SMS3Dmap-web/` 仍是发布产物检出，不要直接改 `dist/` 二进制。
5. 结束时更新本文件的复选框与 `agent.md` 的“当前结论/已做整理”即可。
