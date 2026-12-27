# 深中 3D 导航 · B10

[未签名 IPA](build/SMS3Dmap-B10-unsigned.ipa)　[27 秒漫游](proof/Campus-B10.mp4)　[16 个机位对比 B9](proof/index.html)　[iPhone 截图](build/visual/phone-final.png)　[真机记录](build/iphone-tuned.log)

## 直接使用

已通过 Sideloadly 将连接的 iPhone 从 B7 覆盖更新到 B10，并安装本轮调优后的 B10。当前手机上已签名。上面的 IPA 用于以后重新签名，版本为 0.4.0，构建号 10，支持 arm64 和 iOS 13.0 以上。没有卸载其他应用。

- 在地图右上角轻点一次“搜索”打开输入法。点键盘“完成”可收起键盘查看结果。点搜索页左下角的齿轮可调整画质。
- iOS 13.4 及以上支持外接键盘。空格起跳，WASD 或方向键移动，飞行时按住空格上升，按 Shift 下降。访客模式可选“双击跳跃时飞行”。iOS 13.0 至 13.3 只接入了空格快捷键。输入文字时暂停游戏按键。
- 建议保持“增强画质”开启，“平滑边缘”关闭。后者允许使用 4 倍多重采样去锯齿，会增加负载，帧率吃紧时自动暂停。
- 在电脑上打开对比页，拖动中线、切换日夜或点“只看 B10”。重点看[北侧宿舍](proof/dorm3-b10-smooth.png)、[庭院林荫](proof/woods-b10-smooth.png)、[教室桌椅](proof/chair-b10-smooth.png)、[宿舍床铺](proof/bed-b10-smooth.png)和[图书馆](proof/reading-b10-smooth.png)。对比图和视频在 Windows 上用包内模型、材质和绘图程序生成。视频为 1600 × 900、30 帧、810 帧画面，单独提供了手机原始截图。

## 真机结果

2026-12-26 在 iPhone13,4、iOS 27.2.1 上验证。游戏目标为每秒 60 帧。每段约 3 秒，统计实际完成绘制的回调间隔，排除搜索页和长时间暂停。合计帧率按总帧数和各段用时折算，不能代表所有场景的屏幕呈现帧率。

| 最终版增强画质 | 时长 | 绘制帧数 | 平均帧率 | 各段平均范围 | 超过 25 毫秒的帧 | 最长间隔 |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| 20 段全计 | 60.10 秒 | 3,588 | 59.70 | 55.79～59.99 | 11 | 39.9 毫秒 |
| 第 2～20 段 | 57.08 秒 | 3,420 | 59.91 | 59.85～59.99 | 0 | 22.5 毫秒 |

首段从收起键盘回到地图开始，平均 55.79 帧。后续主要停留在夜景道路。未覆盖长时间发热、全校连续快速转向或全部机型。此次检查时未见 B10 崩溃报告，应用进程仍在运行。

[第一轮](build/iphone-first.log)约 60 秒均值 58.75 帧，最低一段 53.88 帧。根据这次实测，在这台机型上默认直接采用约 106 万像素的 3D 画面，重负载时可进一步降至约 79.5 万像素。文字、触控和小地图保留原分辨率。两轮机位和操作不同，不能直接算作同场景的提升值。

- [输入记录](build/iphone-tuned.log)前两行来自本次真机开发测试。通过游戏按键接口模拟一次空格按下和松开，升高 1.074 个地图单位后落地。模拟一次搜索控件点击，iOS 返回键盘遮挡高度 657 像素，输入期间游戏拒绝空格跳跃。未接实体键盘实按，也未测试所有中文输入法。开发测试只在显式设置进程环境变量 `SMS_VERIFY_B10_INPUT=1` 后启动，正常使用时不触发。
- [电脑回归](build/export.log)使用原地图出生点和原角色碰撞代码，检查了短按、长按、二次起跳、移动、输入中禁用、松键复位以及高负载、温度保护和恢复。
- 每次启动最多记录 20 段帧率到应用文档目录的 `log.txt`，统计行不记录输入文本和位置。用 `python tools/visual/check_iphone.py` 可复算本次结果。也可在命令末尾追加一份完整的最终版日志路径。
- B7 存档于更新前备份至 `build/device-backup-B7`。安装 B10 调优版前再次备份到 `build/device-backup-pre-tune`。最终验证时，玩家文件、地点、定位锚点和 732 个区块与第二份备份逐一相同。备份仅保留在本机，未打进安装包。

## 画面变化和取舍

| 部位 | 本次处理 |
| --- | --- |
| 远景 | 按楼体实际方向重建斜向宿舍立面，补 634 组窗、181 组外围窗、18 段连续坡屋顶、4 栋远楼、81 处屋面设备和局部楼梯底板。增加远山层次、玻璃反射和距离雾。 |
| 树木 | 582 棵树的树干和分枝加上根部过渡。近处使用 56,412 组叶簇，远处切换为 12,939 组简化叶簇。增强模式下避免切回原来的方块树叶。草地按距离和设备负载控制草叶数量。 |
| 家具 | 课桌椅、床架、床垫、书架等共 30,855 个部件复用圆角模型，按 358 组分区显示。木材按长边调整纹理，织物和金属使用不同的高光。 |
| 光影和性能 | 重算树影与接触阴影，保留夜间窗光。主建筑模型分 1,034 个区域，共 496,954 个三角面，顶点数据为 23,853,792 字节。另有家具实例数据 493,680 字节。原地图、植被和实际重复绘制的家具不计入主建筑面数。 |

沿用[上一版的实景依据和素材说明](../CampusLab/README.md)，新模型按原地图布局和照片能辨认的结构补全。未测绘的窗数、屋顶设备、家具布局和远山轮廓含推定。部分架空连廊、边坡与远处楼段仍有棱角。树影为预计算，玻璃和水面使用近似反射。家具只改变视觉，部分可穿过，导航与碰撞仍以原地图为准。整体仍有距离写实 3A 游戏的差距。

## 检查与复现

- [构建](build/Release.log)和两个安装包结构测试通过。14 个系统依赖、857 个资源、873 个文件，地图数据放在 MapData。最终调优只改变应用可执行文件，全部预览使用的资源与最终包逐字节相同。
- [几何检查](build/geometry.log)核对 B9 和 B10 的全部 732 个原始区块。两种高度的主要通道、12 个拱门、两处楼梯入口、图书馆和食堂过道、64 间教室中间过道与 168 个宿舍门口通过抽样检查。
- [图形测试](build/smoke.log)从 IPA 编译链接 16 组绘图程序。检查三档缩放和恢复、草地与室内可见性、三轮开关、七种缺文件回退和四档视距。日志中的 fallback 来自故意缺文件的测试。
- [页面测试](build/page.log)覆盖 96 张对比图、昼夜切换、拖动和窄屏布局。[动画测试](build/motion.log)比较树叶、草地、水面和静止教室。视频通过完整解码，抽查了 9 个镜头的首、中、尾帧。

在 VistaLab 下构建现有资源，复用上级目录的 .tools。原 B9 保留在同级 CampusLab。

```powershell
.\build.bat
python tools/test_ipa_layout.py -v
python tools/verify_ipa.py
python tools/visual/check_architecture.py --ipa
python tools/visual/smoke.py
```

修改模型后，先依次运行以下命令，再重新构建。依赖 Visual Studio C++ Build Tools、Edge 的 ANGLE、Git for Windows 的 zlib、numpy、scipy、pillow、shapely 2.1 以上和 fonttools。

```powershell
python tools/visual/export.py
python tools/visual/architecture.py
python tools/visual/grove.py
python tools/visual/bake.py
python tools/visual/night.py
```

生成预览还需要同级 B9 安装包、FFmpeg 和 Playwright 的 Chromium。

```powershell
.\tools\visual\proof.ps1
python tools/visual/preview.py --ipa --width 1600 --smooth --film proof/Campus-B10.mp4
python tools/visual/test_proof.py
python tools/visual/test_motion.py
```

IPA 的 SHA-256 校验值为 `12d0e000438f219bfc2ceb44ce605222ea2000d9e7caa9d4714655bb233eedf7`。
