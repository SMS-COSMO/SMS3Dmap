# SMS3Dmap iOS 迁移文档

## 1. 迁移结果

已将 Windows 原生 C++/OpenGL 版 **SMS3Dmap（深中3D导航地图）** 迁移为 iOS 原生应用工程。macOS 工程已独立迁移到 `C:\project\macOS\SMS3Dmap`。

- 原项目：`C:\project\Visual_Studio\深中3D导航地图`
- 新项目：`C:\project\ios\SMS3Dmap`
- Xcode 工程：`SMS3Dmap.xcodeproj`
- Windows 构建入口：`build.bat`
- 应用包：`build/SMS3Dmap.app`
- 未签名 IPA：`build/SMS3Dmap-unsigned.ipa`

本次保留原 C++ 体素引擎、A* 导航、中文界面、位置点、设置、小地图和现实定位锚点映射，不使用 WebView 或网页壳。原 Visual Studio 项目及其未提交修改未被改动。

当前已完成源码迁移、资源迁移、Windows 交叉编译链接和应用打包。iOS arm64 已实际编译链接通过。**尚未在 macOS/Xcode、iOS 模拟器或真机上执行运行验收**，因此签名、安装和实际触控/定位效果需要按第 10 节继续验证。

## 2. 目标配置与工具链

| 项目 | 配置 |
| --- | --- |
| Bundle ID | `com.shenzhen.sms3dmap` |
| 显示名称 | 深中3D导航 |
| 版本 | `0.4.0`（build `4`） |
| 最低系统 | iOS 13.0，Info.plist 与 Mach-O 均已校验 |
| Windows 构建架构 | arm64 真机 |
| Xcode 平台 | `iphoneos`、`iphonesimulator` |
| 界面方向 | iPhone/iPad 横屏 |
| 图形 | UIKit/GLKit + `EAGLContext` + OpenGL ES 3.0 |
| iOS SDK | 给定工具链中的 `iPhoneOS16.5.sdk` |
| Windows 编译器 | Zig 0.14.1 官方稳定版，位于项目 `.tools` |
| 给定工具链 | `D:\app\ios-toolchain`（由 `C:\project\temp\ios-toolchain` 迁入） |

给定的 Zig 0.17.1 在同时链接 UIKit/Foundation 时出现 Mach-O lazy binding `Overflow`。Windows 构建因此优先使用项目内 Zig 0.14.1，但仍使用给定工具链中的 iPhoneOS SDK、头文件和系统库。安装脚本从 [Zig 官方下载索引](https://ziglang.org/download/index.json) 获取地址并校验 SHA-256。macOS 构建不依赖 Zig，使用 Xcode 自带 Apple 工具链。

## 3. 迁移架构

```text
UIKit 应用生命周期
  AppDelegate / GameViewController
             |
       GLKView + EAGLContext
             |
       SMS3DBridge.h（C ABI）
             |
  共享 C++ 引擎（Shared/）
  渲染 / 导航 / 区块 / 点位 / 设置
             |
  FreeType / LZ4 / LZMA / iconv / OpenGL ES
```

iOS 原生层只负责平台能力，核心规则仍由原引擎处理：

| Windows 原实现 | iOS 实现 |
| --- | --- |
| Win32 窗口与消息循环 | `AppDelegate`、`GLKViewController` |
| EGL display/surface/context | `GLKView`、`EAGLContext`、drawable framebuffer |
| OpenGL ES 3.1/3.2 优化路径 | OpenGL ES 3.0 `TriVBO` 回退路径 |
| 鼠标、WASD 和虚拟移动端控件 | Retina 像素映射、多点触控、现有虚拟摇杆和按钮 |
| Win32 IME | 隐藏 `UITextField`、中文输入、光标和键盘高度同步 |
| Windows 当前目录资源 | Bundle 内只读 `Resources/` |
| Windows 可写地图和配置 | 应用沙盒 `Documents/` |
| Android/移动端定位预留 | `CLLocationManager`，仅“使用 App 期间”权限 |
| `ShellExecute` 打开链接 | `UIApplication.openURL` |
| Windows 剪贴板 | `UIPasteboard` |
| 文件分享 | `UIActivityViewController` |
| 文件导入 | `UIDocumentPickerViewController`，支持多选、UTF-8 和 GB18030 |
| FreeType Windows 静态库 | FreeType 2.14.3 源码交叉编译，保留 SDF 中文字形逻辑 |
| Windows 校徽图标 | iPhone/iPad/App Store 全套不透明 PNG 图标与 Asset Catalog |

## 4. 工程目录

```text
SMS3Dmap/
├─ SMS3Dmap.xcodeproj/
│  ├─ project.pbxproj              Xcode 工程与 52 个编译源文件
│  └─ xcshareddata/xcschemes/      共享 SMS3Dmap Scheme
├─ iOS/
│  ├─ main.m                       UIApplicationMain
│  ├─ AppDelegate.h/.m             应用入口与横屏设置
│  ├─ GameViewController.h/.mm     GL 生命周期、触控、键盘、前后台
│  ├─ PlatformBridge.mm            定位、剪贴板、链接、导入、分享
│  ├─ SMS3DBridge.h                原生层与 C++ 引擎的 C 接口
│  ├─ Info.plist                   Bundle、横屏、定位、Files 配置
│  └─ Assets.xcassets/             AppIcon Asset Catalog
├─ Shared/                         已转 UTF-8 的共享 C++ 引擎
├─ Resources/                      随包发布的只读资源
│  ├─ region/                      地图区块
│  ├─ shaders/                     GLSL 着色器
│  ├─ textures/                    方块和 UI 材质
│  ├─ freetype/simhei.ttf          中文字体
│  ├─ location.txt                 初始位置点
│  ├─ location_anchors.json        经纬度映射锚点
│  └─ preload_chars.txt            字形预加载表
├─ Vendor/freetype/                FreeType 2.14.3 源码与许可证
├─ tools/
│  ├─ build_ios.py                 Windows 全量构建与打包
│  ├─ install_zig_0_14_1.py        下载并校验稳定版 Zig
│  ├─ prepare_sdk_overlay.py       还原 SDK 文本符号链接
│  ├─ sync_from_windows.py         同步上游源码/资源并应用 iOS 补丁
│  ├─ patches/ios-engine.patch     可重复应用的 Apple 平台引擎适配
│  ├─ generate_xcodeproj.py        重建 Xcode 工程和共享 Scheme
│  ├─ generate_icons.ps1           重建各尺寸图标
│  └─ AppIconSource.png            原校徽图标源文件
├─ build.bat                       Windows 构建入口
├─ build/                          构建输出，已被 .gitignore 忽略
├─ .tools/                         本地 Zig，已被 .gitignore 忽略
└─ MIGRATION.md                    本文档
```

## 5. Windows 构建

### 5.1 首次准备

需要：

- Python 3；
- Git（同步源码时用于应用补丁）；
- 给定的 iOS 工具链及 `iPhoneOS16.5.sdk`。

在工程目录执行：

```bat
cd /d C:\project\ios\SMS3Dmap
python tools\install_zig_0_14_1.py
```

### 5.2 Release 构建

```bat
build.bat
```

默认执行 Release 全量构建：准备 SDK 覆盖层、编译 52 个源文件、链接 arm64 应用、复制资源与图标、校验 Mach-O 和最低系统版本，最后生成 `.app` 与未签名 `.ipa`。

其他命令：

```bat
rem Debug 构建
build.bat --configuration Debug

rem 仅编译，不链接和打包
build.bat --configuration Debug --compile-only

rem 降低并发以减少内存占用
build.bat --jobs 2
```

### 5.3 输出与签名限制

- `build/SMS3Dmap.app`：完整应用 Bundle；
- `build/SMS3Dmap-unsigned.ipa`：便于后续签名和分发的压缩包；
- `build/sdk-overlay`：自动还原的 SDK 链接文件，不修改原 SDK；
- 编译中间文件：默认位于工具链 `cache/local/SMS3Dmap-<配置>`。

**Windows 产物未签名，不能当作已签名安装包直接安装。** 真机、TestFlight 或 App Store 发布仍需 Apple 开发者签名。

## 6. Xcode 构建与签名

将整个工程复制到 macOS，`.tools` 和 `build` 可不复制。用 Xcode 打开：

```text
SMS3Dmap.xcodeproj
```

然后：

1. 选择 `SMS3Dmap` target → **Signing & Capabilities**。
2. 选择开发团队（Development Team），按需修改 Bundle Identifier。
3. 选择 `SMS3Dmap` Scheme 和连接的 iPhone/iPad。
4. 首次定位时允许“使用 App 期间”的位置权限。
5. 运行、 Archive，或在 Xcode 中完成签名后导出 IPA。

也可在配置好签名后使用命令行：

```bash
xcodebuild \
  -project SMS3Dmap.xcodeproj \
  -scheme SMS3Dmap \
  -configuration Release \
  -sdk iphoneos \
  -destination 'generic/platform=iOS' \
  DEVELOPMENT_TEAM='你的 Team ID'
```

Xcode 使用 Apple SDK 和编译器，FreeType 源码直接参与 target 编译，不需要额外安装 FreeType。`Resources` 文件夹引用和 `Assets.xcassets` 已加入资源构建阶段。

> 当前环境是 Windows，未实际执行上述 `xcodebuild` 命令或 Apple 签名流程。

## 7. 资源与持久化

应用启动后，原生层向引擎传入两个目录：

| 目录 | 内容与权限 |
| --- | --- |
| `NSBundle.mainBundle.resourcePath/Resources` | 官方地图、材质、字体、初始点位；只读 |
| `NSDocumentDirectory` | 可写区块、玩家设置、位置点、定位锚点和日志；持久化 |

首次启动或 `data_version != GameVersion` 时：

1. 将 Bundle 中的 `region/` 同步到 Documents；
2. 将官方位置点写入 Documents，并合并不存在于官方表中的旧自定义点位；
3. 首次复制 `location_anchors.json`；
4. 全部成功后才更新 `data_version`，失败会在下次启动重试。

**未把 Windows 当前玩家的 `player_data.json` 个人状态打进安装包。** iOS 首次运行由引擎默认值生成存档；原项目的地图区块、位置点和定位锚点已迁移。`font.ttf` 未使用，也未随包分发。

`Info.plist` 已开启 `UIFileSharingEnabled` 和 `LSSupportsOpeningDocumentsInPlace`，可通过 Files/iTunes 文件共享备份 Documents。切到后台时会保存玩家设置和区块，并清理触控状态。

## 8. 后续同步与维护

### 8.1 从 Windows 原项目同步

修改原项目后执行：

```bat
python tools\sync_from_windows.py
```

脚本会：

1. 将源码头文件、C/C++ 文件和文本资源自动转换为 UTF-8；
2. 复制共享代码、地图、材质、点位、锚点和字体；
3. 删除不应分发的个人存档和未使用字体；
4. 用 `git apply` 自动应用 `tools/patches/ios-engine.patch` 中的 Apple 平台适配。

**同步会覆盖 `Shared/` 中对应的上游文件及 `Resources/` 中同名资源。** 如果直接修改过这些文件，请先备份。`iOS/` 原生代码、`Vendor/` 和补丁文件不会被覆盖。补丁已验证能从原始 Windows 文件完整还原当前引擎。

### 8.2 修改 iOS 源文件清单后

```bat
python tools\generate_xcodeproj.py
```

该命令同步更新 `project.pbxproj` 和共享 Scheme。仅修改已有源码内容时无需重新生成工程。

### 8.3 更新图标后

替换 `tools/AppIconSource.png`，然后执行：

```bat
powershell -NoProfile -ExecutionPolicy Bypass -File tools\generate_icons.ps1
```

## 9. 已完成的验证

| 验证项 | 结果 |
| --- | --- |
| Release 全量构建 | 52 个源文件全部编译并链接通过 |
| 可执行文件格式 | 64 位 arm64 Mach-O |
| 最低系统 | Mach-O 与 Info.plist 均为 iOS 13.0 |
| 系统依赖 | UIKit、Foundation、GLKit、OpenGLES、CoreLocation、libc++、iconv、zlib 等均已链接 |
| 资源 | 821 个资源文件随包，必需目录和字体检查通过 |
| IPA | 837 个条目，ZIP 完整性检查通过 |
| 图标 | 18 项 Asset Catalog 引用及像素尺寸检查通过 |
| 上游同步 | iOS 补丁往返还原验证通过 |
| Xcode 结构 | target、源文件、资源引用、共享 Scheme 和路径检查通过 |
| 原项目状态 | 未新增任何修改，保留原有 3 个未提交文件 |

## 10. 真机/模拟器验收清单

以下项目尚未在当前 Windows 环境实际运行，发布前应逐项检查：

- [ ] 首次启动能完成区块同步，地图、透明材质、中文和小地图正常显示；
- [ ] 再次启动不重复同步，玩家位置与设置能恢复；
- [ ] 单指旋转视角、虚拟摇杆、跳跃、长按和多点触控正常；
- [ ] 搜索位置点、A* 路径、自动行走和取消导航正常；
- [ ] 中文键盘、指令提交、光标移动和键盘高度正常；
- [ ] 剪贴板导入、系统文件多选导入、点位文本及文件分享正常；
- [ ] 定位授权后，现实位置能正确映射到校园坐标；
- [ ] 横竖切换限制、刘海安全区、后台恢复和触摸状态清理正常；
- [ ] 后台或退出后区块与设置不丢失；
- [ ] 在目标最低版本 iOS 设备上检查 libc++ 与系统 API 可用性。

## 11. 注意事项

- OpenGL ES 在 iOS 12 起被 Apple 标记为弃用，但在目标 SDK 中仍可用。此次为保留原渲染器而选择它；长期维护可另评估 Metal 后端，本次未改写渲染架构。
- Windows 构建只生成 arm64 真机包；模拟器配置保留在 Xcode 工程中，但未验证模拟器运行。
- 未进行 Apple 签名、TestFlight、App Store 审核或隐私清单验证。
- 定位只在本机用于锚点映射，没有新增网络上传；没有申请后台定位权限。
- 如果移动工程后同步脚本的默认上游路径不再适用，可执行 `python tools\sync_from_windows.py --source "新的 Visual Studio 解决方案目录"`。
- 如果 SDK 出现 `pthread.h`、`libSystem.tbd` 或 `libiconv.tbd` 无法解析，重新运行构建即可自动重建覆盖层；不要直接修改给定 SDK。
