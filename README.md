# 深中3D导航地图

> **Fork 说明**：本仓库 fork 自 [`lisirui-Ray/SMS3Dmap`](https://github.com/lisirui-Ray/SMS3Dmap)，由 SMS-COSMO 组织维护。项目的原始设计与版权归上游作者及贡献者所有；本仓库在原项目基础上做了仓库整理、构建清理和部署接入。上游原仓库未声明开源许可证，本仓库不新增许可证；再分发或引用前请先确认原作者及第三方资源的授权。

一个用 C++20 与 OpenGL ES 从零实现的 Minecraft 风格 3D 体素校园导航地图，可在校园三维场景中自由行走、编辑方块，并通过 A\* 寻路获取路径指引；同一套代码预留了 Android、OpenHarmony（OHOS）与 Emscripten/WebAssembly（含微信小游戏单线程模式）分支。

## 在线体验

- Cloudflare Pages：<https://sms3dmap.pages.dev/>
- GitHub Pages：<https://sms-cosmo.github.io/SMS3Dmap/>

Web 版是独立构建产物，源码不在主仓中；主仓的 `gh-pages` 分支保存当前发布的静态产物，上游产物仓见 [`lisirui-Ray/SMS3Dmap-web`](https://github.com/lisirui-Ray/SMS3Dmap-web)，部署说明见 `plan.md`。

## 主要功能

- **体素世界渲染**：以区块（Chunk）为单位组织方块数据，逐面构建几何体并做面合并，剔除被完全遮挡的面以减少绘制量。
- **正确的透明方块渲染**：渲染分为不透明、cutout（Alpha 裁剪 + 深度写入）与半透明三个 Pass，避免透明面互相错误遮挡。
- **丰富的方块类型**：支持楼梯、栅栏、地毯等带朝向/形态的方块，楼梯通过方块特殊值（`sv`）描述朝向、上下颠倒与转角形式。
- **第一人称漫游**：WASD 移动、跳跃、潜行，重力与碰撞检测；窗口失去焦点时自动释放按键状态。
- **多种游戏模式**：visitor（访客）、creative（创造）、spectator（旁观）。
- **A\* 导航寻路**：在体素世界中判断可站立与头部余量，对目标点做合法性修正，支持对角移动、上下台阶、避雨/遮阳权重等设置。
- **指令系统与中文输入**：窗口内聊天框支持输入法（IME）内联组字，回车提交指令，`/` 开头自动进入指令输入。
- **字体与 HUD**：freetype + 字符图集（smol-atlas）绘制中文，支持小地图、地点搜索、设置页和导航指引。
- **世界数据压缩**：区块数据使用 LZ4 压缩存储于 `region/*.cck`。
- **多端代码分支**：Windows 主工程完整；Android/OHOS/Emscripten 代码分支在仓库中，但对应平台的完整构建工程不在本仓库内。

## 操作说明

| 按键 | 功能 |
| :--- | :--- |
| `W` / `A` / `S` / `D` | 前后左右移动 |
| `空格` | 跳跃 |
| `Shift` | 疾跑 / 潜行（visitor 模式下降低视线高度） |
| 鼠标移动 | 转动视角 |
| 鼠标左键 / 右键 | 交互（放置 / 破坏方块、界面点击，随页面状态而定） |
| `T` | 打开聊天 / 指令输入框 |
| `/` | 打开输入框并自动输入 `/` |
| `Enter` | 提交输入内容（执行指令） |
| `Esc` | 取消输入 |
| `←` / `→` | 输入框内移动光标 |

### 内置指令

在聊天输入框中输入以下指令（`/` 开头）：

| 指令 | 说明 |
| :--- | :--- |
| `/help [指令]` | 查看指令列表或某条指令的帮助 |
| `/gamemode` `(别名 /mode)` | 切换游戏模式：`visitor`(0) / `creative`(1) / `spectator`(3) |
| `/tp x y z` | 传送到指定坐标 |
| `/kill [@s/@a/@e/@p]` | 返回出生点 |
| `/fill x1 y1 z1 x2 y2 z2 [方块类型] [方块特殊值] [force]` | 填充指定区域的方块 |
| `/setblock x y z [方块类型(中文名/air)] [方块特殊值]` | 在指定位置放置单个方块 |
| `/renderdistance` `(别名 /rd) [距离]` | 设置渲染距离，默认 12 |
| `/effect (give/clear) 效果类型 [等级]` | 给予或清除状态效果 |

## 技术栈

- **语言标准**：C++20
- **图形 API**：OpenGL ES（Windows 通过 EGL：`libEGL`、`libGLESv2` 渲染到 Win32 窗口；Web 通过 WebGL2）
- **窗口与消息**：Win32 API（`WndProc` 消息循环、IME 输入法消息处理）
- **第三方库**：freetype（字体光栅化）、libiconv（编码转换）、LZ4（区块数据压缩）、stb_image（图片解码）、nlohmann/json、SolTrack（太阳轨迹）、bimap 等
- **主要平台**：Windows x64，Visual Studio 工程（平台工具集 `v145`；若使用其他工具集，需在项目属性中调整）

## 目录结构

```
.
├─ 深中3D导航地图.slnx       Visual Studio 解决方案（主工程 + tools）
├─ README.md                 本文件
├─ agent.md                  给后续 AI / 维护者的接手说明
├─ plan.md                   迁移、清理与后续计划
├─ docs/
│  ├─ DEVELOPMENT.md         开发者指南（渲染约定、内建 API、方块规则等）
│  └─ TASKS.md               历史任务清单（部分已过期）
├─ tools/                    离线辅助工具：地图读取/转换、方块写入器、字面量统计
├─ include/                  项目共享头文件（json.hpp、bimap、SolTrack、solar_track 等）
├─ OpenGL ES/                OpenGL ES / EGL 头文件与导入库
└─ SMS3Dmap/                 主工程（游戏本体）与运行时资源
   ├─ SMS3Dmap.vcxproj       主工程文件
   ├─ SMS3Dmap.cpp           入口、平台适配、渲染主循环
   ├─ world_data.h           方块 / 区块 / 世界数据、指令解析与执行
   ├─ renderAPI.h            图元绘制、文字、界面与渲染状态
   ├─ NAVIGATION.h           可站立判定与 A* 寻路
   ├─ shaders/               GLSL 着色器（运行时从相对路径读取）
   ├─ textures/block/        方块贴图，文件名即方块中文名
   ├─ region/                世界区块数据（*.cck）
   ├─ freetype/              字体库与字体资源
   ├─ libiconv/              编码转换库头文件与许可
   ├─ location.txt           初始地图点位数据
   ├─ preload_chars.txt      预加载字符表
   └─ ...                    其它源码、IME/Android 适配与资源
```

`agent.md` 与 `plan.md` 的同一份副本也放在本工作区的上层目录，便于本地后续会话直接读取。

## 构建与运行

1. 用 Visual Studio 打开解决方案 `深中3D导航地图.slnx`。
2. 选择配置 **x64 / Debug**（项目已设置为 C++20、平台工具集 `v145`）。
3. 生成主工程 `SMS3Dmap`。`tools/tools.vcxproj` 是独立的离线工具工程，按需单独生成。
4. 准备第三方运行库：本仓库没有附带 `libiconv/lib/x64` 的导入库，也没有运行时 DLL；需要从原开发环境取得 `iconv.lib`、`freetype.lib`、`libEGL.lib`、`libGLESv2.lib` 对应的库/DLL，并把 DLL 放到 `SMS3Dmap.exe` 同目录（README 传统路径为 `x64\Debug`）。
5. 从 `SMS3Dmap/` 目录启动程序（或把调试工作目录设为该目录）。**所有运行时资源路径都相对于进程当前工作目录，而不是 exe 所在目录**；移动或重命名 `shaders/`、`textures/`、`region/`、`freetype/` 等目录会导致资源加载失败。
6. 按 F5 启动调试或直接运行生成的 `SMS3Dmap.exe`。

> 说明：仓库已移除未被源码引用的 `libcpr` NuGet 引用（上游 `packages/` 目录不在仓库中，继续保留会导致干净克隆构建直接报错）。当前仓库没有自动化单元测试或 Windows CI，改动后请在 Windows 上实际构建与冒烟验证。

## 开发文档与接手

- 详细开发说明（Visual Studio 使用技巧、外部库添加步骤、绘制状态配置、`world_data.h` / `renderAPI.h` 内建结构与函数、方块特殊值规则）见 [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md)。
- 后续 AI / 维护者请先读 [`agent.md`](agent.md) 与 [`plan.md`](plan.md)，其中记录了架构约定、编码陷阱、部署方式和待办事项。

## 世界数据与工具

- `SMS3Dmap/region/` 存放世界方块数据，由程序读取并按区块拼装场景。
- `tools/MC地图读取程序.py` 读取 Minecraft 存档 `.mca` 区域文件（需 `pip install anvil-parser2`，通过 `SMS3D_MC_REGION_DIR` 指定 region 目录）；`tools/MC地图转换程序.cpp` 负责转换到项目世界格式。
- `tools/新方块写入器.cpp` 与 `tools/字符串字面量统计器.cpp` 是离线辅助工具，具体说明见 [`docs/DEVELOPMENT.md`](docs/DEVELOPMENT.md) 与 [`tools/README.md`](tools/README.md)。
- 程序内也可通过 `/setblock`、`/fill` 指令直接编辑场景，保存后写回 `region/`。

## Web 部署

- 线上地址：<https://sms3dmap.pages.dev/>（Cloudflare Pages）与 <https://sms-cosmo.github.io/SMS3Dmap/>（GitHub Pages）。
- 主仓 `master` 只保存 C++ 源码与运行时资源，发布用的静态产物位于 `gh-pages` 分支；同级 `SMS3Dmap-web` 目录是上游部署仓库的本地检出（`index.html`、`sw.js`、`dist/*`）。
- 上游没有把 Web 构建脚本（`build.bat` / `serve.bat` 及 Emscripten 预加载清单）提交进仓库，当前只能部署已有构建产物；重建构建管线是 `plan.md` 中的待办。

## 更新记录

- **v0.3.8.0** — 新增单线程模式以适配微信小游戏端；大幅提高导航路径计算速度。
- **v0.3.7.x** — 小地图、Android 灭屏恢复修复、面合并与天空颜色等迭代（详见上游提交历史）。
- **v0.3.6.9** — 正确的透明方块渲染（引入 cutout 机制）；新增栅栏、地毯及更多楼梯形态；修复 `setblock` 读取 `block.sv`；窗口失焦时自动释放按键。

## 许可证与第三方声明

本仓库是上游 `lisirui-Ray/SMS3Dmap` 的 fork/迁移，未新增许可证；上游 README 声明“暂未指定开源许可证，如需引用或再分发，请联系仓库作者”。请在使用前确认以下事项：

- 上游代码与仓库内字体（`simhei.ttf`、`font.ttf`）、贴图（Minecraft 风格命名与素材）的授权；
- 第三方组件各自的许可证：FreeType、libiconv、LZ4、stb_image、nlohmann/json、SolTrack（LGPL v3）、Khronos EGL/GLES 头文件等；
- `location.txt` 中包含真实校园点位信息，公开传播时请评估隐私与授权。
