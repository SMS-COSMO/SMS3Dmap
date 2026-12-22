# 同步部署到 GitHub Pages

线上地址：<https://lisirui-ray.github.io/SMS3Dmap-web/>
发布仓库：<https://github.com/lisirui-Ray/SMS3Dmap-web>（`main` 分支根目录）
本地发布副本：`C:\project\web\SMS3Dmap-web`

## 一键脚本

在项目目录运行：

```bat
deploy_github.bat
```

它会：

1. 运行 `build.bat` 重新构建 `dist/`（如果只想发布现有 dist，运行 `deploy_github.bat --skip-build`）；
2. 读取 `index.html`、`sw.js` 和 `dist/sms3d.js/.wasm/.data`，按内容哈希生成新的 Service Worker 缓存版本，写入发布副本的 `index.html` 和 `sw.js`；
3. 克隆或更新 `C:\project\web\SMS3Dmap-web` 到 `origin/main`；
4. 只复制发布所需文件：`index.html`、`sw.js`、`dist/*`、`.nojekyll`；
5. 提交并推送到 `main`，由 GitHub Pages 自动发布。

其他用法：

```bat
deploy_github.bat --skip-build        # 不重新编译，直接发布当前 dist
deploy_github.bat --no-push           # 只在本机生成提交，不推送
```

脚本源码：[tools/deploy_github.py](tools/deploy_github.py)。

## 认证与网络

- 推送使用系统 Git 凭据管理器。本机已经保存了 `lisirui-Ray` 的 GitHub 凭据，脚本可直接推送；如果凭据过期，第一次 `git push` 会弹出登录窗口，登录一次即可。
- 需要能访问 GitHub；当前环境通过本机 Clash/V2Ray 类代理访问。脚本在未设置代理环境变量时，会自动探测本机常见代理端口（7897、7890、10809、10808、1080、2080），找到后自动用于 `git fetch/push`；如果外部已经设置了 `HTTPS_PROXY` 等变量则沿用外部配置。
- 即使 Clash 正在运行，如果浏览器/系统没开全局 TUN，直连 GitHub 也可能 Connection reset；现在脚本会自动走本地代理，不需要手动设置代理。
- 如果发布副本不存在，脚本会自动执行 `git clone`，无需手工创建。

## 注意

- 发布副本 `SMS3Dmap-web` 只放构建产物，不要在里面手工改文件：脚本每次会先 `git reset --hard origin/main` 再用新产物覆盖。
- 缓存版本由内容哈希自动决定，不需要再手动改 `sms3d-web-vN`。
- 推送后 GitHub Pages 通常需要 1–2 分钟完成部署；期间线上仍可能短暂返回旧资源。
- `sw.js`、`index.html` 放在仓库根目录，`.nojekyll` 用于避免 Jekyll 处理发布目录。
- 目前只发布运行产物，不发布 `src/`、`assets/`、`build/`、`tools/`。如需版本管理源码，需要单独处理。

## 最近一次部署

- 缓存版本：`sms3d-web-cca0e31dbaee`
- 提交：`a82578b Deploy web build sms3d-web-cca0e31dbaee`
- 内容：修复全屏模式下软键盘弹出时输入栏被遮挡的问题。新增 `syncTextPanelPosition()`，监听 `visualViewport` 的 resize/scroll 与输入框 focus/blur，用 `innerHeight - visualViewport.height - visualViewport.offsetTop` 计算遮挡高度并把输入栏整体上移；在显示键盘、全屏状态变化、窗口/方向变化时也会重新计算。同时在 viewport meta 中添加 `interactive-widget=resizes-content`，支持该特性的浏览器会直接按软键盘缩小布局视口。
- 上线后验证：线上版本 `sms3d-web-cca0e31dbaee`，`index.html` 已包含 `syncTextPanelPosition`、`visualViewport` 监听以及 `interactive-widget=resizes-content`。
- 说明：此前 `sms3d-web-01c9b8107044` 已将 Windows 官方点位同步到 173 个，并使 `build.bat` 每次构建前自动同步 Windows 官方数据。
