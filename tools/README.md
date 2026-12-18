# tools — 离线辅助工具

本目录由原 `standalone_tool/` 迁移而来，包含 Minecraft 存档读取/转换、方块写入器与字符串字面量统计器。**不要把它们当作游戏主程序运行**；主工程在 `../SMS3Dmap/`。

| 文件 | 用途 | 说明 |
| :--- | :--- | :--- |
| `MC地图读取程序.py` | 读取 Minecraft Java 版的 `.mca` 区域文件，输出方块统计 | 需要 `pip install anvil-parser2`；运行前设置 `SMS3D_MC_REGION_DIR` 指向包含 `r.x.z.mca` 的 region 目录 |
| `MC地图转换程序.cpp` | 把 Minecraft 方块数据转换为本项目的 `region/*.cck` 格式 | 源文件与主仓 `world_data.h` 的旧版本配合；构建前请核对与主工程的版本差异 |
| `新方块写入器.cpp` | 交互式批量添加/改写方块 | 在 `tools/` 目录运行，会自动备份到 `tools/备份文件夹/新增方块前备份/`（已忽略提交）；使用本目录的 `world_data.h` 副本 |
| `字符串字面量统计器.cpp` | 扫描源码字符串并生成 `preload_chars.txt` | 在主工程外离线使用，输出文件位置取决于运行目录 |
| `tools.vcxproj` | 上述 C++ 工具的 Visual Studio 工程 | 由根目录 `深中3D导航地图.slnx` 引用 |
| `textures/` | 方块写入器的可选材质包比较数据 | 不是主工程运行时资源；主工程资源在 `SMS3Dmap/textures/` |
| `world_data.h` | 工具侧的历史 `world_data.h` 副本 | 与主工程 `../SMS3Dmap/world_data.h` 已发生漂移，统一这些副本已列入 `plan.md` |

构建方式：用 Visual Studio 打开根解决方案，切换到 `Debug|x64` 后生成 `tools` 工程。当前工程的各个源文件通过 `ExcludedFromBuild` 控制是否参与生成；切换要运行的 `main` 前请先在项目属性中调整“从生成中排除”设置。

中文文件名/内容在仓库中沿用原有编码（多数 C++ 文件为 GBK/GB18030），修改时不要无脑转成 UTF-8。
