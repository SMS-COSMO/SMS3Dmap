# SMS3Dmap macOS 迁移文档

## 1. 工程说明

macOS 工程已独立到：

```text
C:\project\macOS\SMS3Dmap
```

原 Windows 项目：`C:\project\Visual_Studio\深中3D导航地图`。本工程自行持有共享 C++ 源码、地图资源、FreeType 源码、构建工具、MacOSX SDK 和 Xcode 工程，不引用其他应用工程目录。

- Bundle ID：`com.shenzhen.sms3dmap.macos`
- 最低系统：macOS 12.0
- 图形：AppKit `NSOpenGLView` + OpenGL 3.2 Core
- 数据目录：`~/Library/Application Support/com.shenzhen.sms3dmap.macos`
- 平台宏：`SMS_MACOS`

## 2. 目录

```text
SMS3Dmap/
├─ SMS3Dmap-macOS.xcodeproj/   独立 Xcode 工程与共享 Scheme
├─ macOS/                     AppKit 宿主、系统服务、Info.plist、图标和权限
├─ Shared/                    本工程自己的 C++ 引擎副本
├─ Resources/                 区块、材质、字体、点位和定位锚点
├─ Vendor/freetype/           FreeType 2.14.3 源码与许可证
├─ tools/
│  ├─ sources.py              引擎与 FreeType 源文件清单
│  ├─ build_macos.py          Windows 交叉编译与打包
│  ├─ generate_macos_xcodeproj.py
│  ├─ install_macos_sdk.py
│  ├─ install_zig_0_14_1.py
│  ├─ sync_from_windows.py
│  ├─ prepare_sdk_overlay.py
│  ├─ generate_icons.ps1
│  └─ patches/ios-engine.patch
├─ .tools/                    本工程自己的 Zig 与 MacOSX SDK
├─ build/                     应用和编译辅助文件
└─ build_macos.bat            Windows 构建入口
```

补丁文件名保留为 `ios-engine.patch`，但它是本工程独立维护的 Apple 平台引擎补丁，不表示对其他工程目录的依赖。

## 3. 原生实现

| 文件 | 用途 |
| --- | --- |
| `macOS/main.m` / `MacAppDelegate.mm` | `NSApplication`、窗口与生命周期 |
| `macOS/MacOpenGLView.mm` | OpenGL 上下文、帧循环、Retina、键鼠和中文输入 |
| `macOS/PlatformBridge.mm` | 剪贴板、链接、文件面板、系统分享和 CoreLocation |
| `macOS/SMS3DBridge.h` | 通用生命周期、渲染、文本和系统能力接口 |
| `macOS/MacBridge.h` | 桌面键鼠扩展接口 |
| `macOS/Info.plist` | Bundle 和定位权限 |
| `macOS/SMS3Dmap.entitlements` | App Sandbox、用户选择文件和定位权限 |

macOS 按桌面端处理：WASD、空格、Shift、T、`/`、鼠标左右键、拖动和滚轮可用，不显示虚拟摇杆。窗口失焦时释放按键并保存。

引擎使用 TriVBO；加载 GLSL 时把 `#version 300 es` 转为桌面 `#version 150` 并移除 ES 精度声明。没有引入 ANGLE 或额外运行时库。

## 4. 在 macOS 上构建

打开 `SMS3Dmap-macOS.xcodeproj`，选择 `SMS3Dmap-macOS` Scheme，在 Signing & Capabilities 中选择开发团队后运行或 Archive。

也可执行：

```bash
xcodebuild \
  -project SMS3Dmap-macOS.xcodeproj \
  -scheme SMS3Dmap-macOS \
  -configuration Release \
  -sdk macosx \
  -destination 'generic/platform=macOS' \
  DEVELOPMENT_TEAM='你的 Team ID'
```

Xcode 使用 Mac 自带 SDK 和 Apple libc++，不需要 `.tools`。Windows 交叉编译的 Zig 全局缓存/中间产物位于 `D:\app\ios-toolchain\cache`（与 iOS 共用外部工具链缓存；SDK 与 Zig 0.14.1 仍来自本工程的 `.tools`）。源文件清单变化后运行：

```bat
python tools\generate_macos_xcodeproj.py
```

## 5. Windows 交叉编译

首次准备：

```bat
python tools\install_zig_0_14_1.py
python tools\install_macos_sdk.py
```

MacOSX 11.3 SDK 来自 [phracker/MacOSX-SDKs](https://github.com/phracker/MacOSX-SDKs)，安装脚本校验 SHA-256 并还原框架目录链接。

构建命令：

```bat
build_macos.bat --arch arm64
build_macos.bat --arch x86_64
```

输出：

```text
build/macOS-arm64/SMS3Dmap-macOS.app
build/macOS-x86_64/SMS3Dmap-macOS.app
```

这些应用未签名，也不包含 Xcode `actool` 编译的 Asset Catalog；正式分发和图标编译应通过 Xcode 完成。

## 6. 资源与数据

Bundle 中的 `Resources/` 只读。首次启动或数据版本变化时，官方区块、点位和定位锚点同步到 Application Support，后续修改只写可写目录。

- 点位导入：`NSOpenPanel` 多选，支持 UTF-8/GB18030；
- 分享：`NSSharingServicePicker`；
- 外部链接：`NSWorkspace`；
- 剪贴板：`NSPasteboard`；
- 定位：CoreLocation，只在本机进行锚点映射。

文件面板模态显示期间暂停重复绘制，避免嵌套事件循环重入渲染。

## 7. 同步 Windows 原项目

```bat
python tools\sync_from_windows.py
```

脚本更新本工程自己的 `Shared/` 和 `Resources/`，然后应用本工程 `tools/patches/` 中的补丁。`macOS/`、`Vendor/`、SDK 和 Xcode 工程不会被覆盖。自定义修改共享文件前应先备份。

## 8. 已完成的验证

- macOS arm64 Debug、Release：52 个源文件全部编译链接通过；
- macOS x86_64 Release：52 个源文件全部编译链接通过；
- 两种应用均为最低 macOS 12.0，各含 821 个资源文件；
- 已确认链接 Cocoa、OpenGL、CoreLocation，没有链接 UIKit；
- 独立 Xcode target、共享 Scheme、10 项图标引用和尺寸检查通过；
- `build_macos.bat` 已实际执行验证。

## 9. 尚未完成的验收

当前未在真实 macOS 系统上运行。仍需验证着色器编译、IME 组字、滚轮方向、定位授权、文件沙盒、不同 DPI 的鼠标坐标以及 Apple 签名。OpenGL 已被 Apple 标记为弃用，本实现选择它是为了复用现有渲染器并避免新增 ANGLE 依赖。
