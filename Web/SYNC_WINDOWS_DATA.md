# 把 Windows 端数据同步到网页版

适用场景：在 Windows 工程（默认 `C:\project\Visual_Studio\深中3D导航地图\SMS3Dmap`）里更新了 `location.txt`、`location_anchors.json`、`region/`、`shaders/`、`textures/` 等官方数据后，把新数据发布到网页。

## 构建时自动同步（推荐）

`build.bat` 在打包资源前会自动调用 [tools/sync_windows_assets.py](tools/sync_windows_assets.py)，把 Windows 工程里的官方数据复制到 `assets/`，因此直接执行：

```bat
deploy_github.bat
```

即可完成“同步 Windows 官方数据 → 重新打包 LZMA 资源 → 编译 wasm → 计算缓存版本 → 推送到 GitHub Pages”。之前需要先手动执行 `sync_windows_assets.bat`，容易在只更新 C++ 或直接构建时漏掉点位数据，现已改为自动同步。

也可以只同步、先检查：

```bat
sync_windows_assets.bat
:: 检查 assets/ 改动后再执行发布
deploy_github.bat
```

注意：`deploy_github.bat --skip-build` 不会重新打包，**同步数据后不能跳过构建**，否则 `dist/sms3d.data` 里仍是旧数据。

## 同步哪些文件

- `location.txt`、`location_anchors.json`、`preload_chars.txt`；
- `region/`、`shaders/`、`textures/`（按目录镜像：新增/更新/删除都会同步）；
- 字体：Windows 的完整 `freetype/simhei.ttf` 会同步到 `tools/fonts/simhei-full.ttf`，随后自动运行 `tools/subset_font.py` 重新生成 `assets/freetype/simhei.ttf` 常用字子集（需要 fontTools）。

**不会同步 `player_data.json`**：Windows 的 `player_data.json` 是玩家当前存档。网页版不再内置任何玩家存档，也不从 Windows 继承；新用户首次运行时会由程序自行创建自己的 `player_data.json`。脚本只会打印提示。

Windows 工程路径不同时，可以指定：

```bat
sync_windows_assets.bat --source "D:\path\to\Windows\SMS3Dmap"
```

## 官方数据更新如何到达老用户

以前网页端用 `GameVersion` 判断是否需要重同步，改了数据但没改版本号时，老用户不会更新。现在改为：

- `tools/pack_assets.py` 对官方数据内容计算 SHA-256，生成 `/bundle/data_version.txt`（形如 `data-9d8e6e1dca3bbe2f`）并打进资源包；
- 网页端 `Init()` 比较用户本地保存的 `data_version` 与该哈希；不一致时自动重新同步 `region/`，并用“新官方 `location.txt` + 用户自建点位”的方式合并；
- 因此以后只需同步数据并部署，**不需要手工修改 `GameVersion`**；数据没变时不会重复同步。

## 行为说明

- 数据更新会覆盖网页用户本地 `region/` 中的区块修改（与 Android 版本升级行为一致）；
- 网页用户在页面内自建的点位会保留，并追加到新官方点位表之后；
- 网页版不再携带 `player_data.json` 资源；新用户首次运行时由 C++ 默认值创建，之后完全由用户自己的修改和浏览器持久化决定。
- 如果同时更新了 Windows/C++ 源码，需要另外同步 `src/` 并重新构建；本脚本只同步数据资源。

## 最近一次同步

- `build.bat` 已接入自动同步，构建前自动从 Windows 工程同步官方数据；
- `assets/location.txt` 已从 Windows 工程同步（173 个官方点位，补入 6 个新点位）；
- 自动数据版本：`data-ce80b4ef5518b9a5`；
- 已发布缓存版本：`sms3d-web-01c9b8107044`（提交 `c284dc4`）。
