SMS3Dmap 开发者指南
===================

> 本文由原仓库 `SMS3Dmap/README.md` 迁移至 `docs/DEVELOPMENT.md`。
> 文中部分行号会随代码演进过期，遇到不一致时以当前源码为准；接手前请先读根目录的 `agent.md` 与 `plan.md`。

---
## 一、Visual Studio
### 技术规格与依赖
| 项目 | 说明 |
| :--- | :--- |
| 语言标准 | C++20（`LanguageStandard` = `stdcpp20`） |
| 平台 / 工具集 | Windows x64，平台工具集 `v145`。若本机 Visual Studio 较旧，需在 项目属性→常规→平台工具集 中改选本机已安装的版本 |
| 图形 API | OpenGL ES，通过 EGL 渲染到 Win32 窗口 |
| 附加依赖项 | `iconv.lib;freetype.lib;libEGL.lib;libGLESv2.lib` |
| 运行时要求 | 上述库的 DLL 必须与 `SMS3Dmap.exe` 位于同一目录（`x64\Debug`） |
| 相对路径起点 | `深中3D导航地图\SMS3Dmap` |

### 项目文件夹架构：
```
深中3D导航地图（仓库根目录）
├─ 深中3D导航地图.slnx：Visual Studio解决方案文件
├─ docs：开发文档（本文件、任务清单）
├─ tools：独立离线工具工程（地图转换、方块写入、字面量统计）
├─ include：公共头文件（json.hpp、solar_track、SolTrack 太阳轨迹算法等）
├─ OpenGL ES：OpenGL ES / EGL 相关的头文件（include）和库文件（lib）
├─ SMS3Dmap：主工程（游戏本体）
│    ├─ freetype：字体渲染库
│    ├─ libiconv：编码转换库
│    ├─ region：世界地图方块数据
│    ├─ shaders：着色器代码文件
│    ├─ textures：材质包
│    ├─ SMS3Dmap.vcxproj：主工程文件
│    ├─ SMS3Dmap.cpp：程序入口、Win32 窗口与消息循环、渲染主循环
│    ├─ world_data.h：方块/区块/世界数据、指令解析与执行
│    ├─ renderAPI.h：图元绘制 API 与渲染状态约定
│    ├─ NAVIGATION.h：可站立判定与 A* 寻路
│    ├─ IME_inputer.h：输入法内联组字支持
│    ├─ MVP.h：向量等数学结构与工具函数
│    ├─ smol-atlas.cpp/.h：字符图集构建
│    ├─ lz4.c/.h：LZ4 压缩
│    ├─ stb_image.h：图片解码
│    └─ 其它.h和.cpp文件（Windows.h、资源文件等）
```
### Visual Studio基本功能
* 视图->解决方案资源管理器：查看项目文件夹架构。在其中：
	* 添加文件：
		1. 右键某个筛选器（如“源文件”）->“添加”
		2. 选择“新建项”新建文件或“现有项”向项目添加已有的文件
	* 切换运行cpp：
		1. 对所有不需要的带main的cpp，选中->右键->属性->在生成中排除->右边箭头下拉选择“是”
		2. 需要运行的cpp的“在生成中排除”为“否”（默认）
* 代码注释机制：
	* 高级注释：登录后，在某个函数或代码块上方输入三条斜杠（///），会自动生成一个注释模板，包含函数逐参数和返回值的说明。如果有登录，则会自动填充内容
	* 查看注释：将鼠标悬停在函数或变量上，可以查看其注释内容。
* 调试模式。Visual Studio的调试模式十分强大：
	* 进入方式：
		1. 上方“本地 Windows 调试器”。进入后，如果不按“暂停”，会正常运行到程序结束或当报错时停在报错的语句处
		2. 在代码某处右键->“运行到光标处”
	* 逐步运行：逐语句（F11）/逐过程（F10）。功能与Dev C++一致。
	* 查看与修改变量的值
		* 将鼠标悬停在当前作用域内的变量上，会浮现出变量的值。**支持嵌套**查看（多维数组等）的子元素。
		* 对于像a[1][2]这样的变量，如果只想查看a[1][2]，可以用鼠标划过选中“a[1][2]”，就只会浮现出a[1][2]而不是a的值
		* 点击浮现出的变量值可以**直接修改**变量当前的值
	* 自动修复：
		登录后，调试模式下，当代码报错，停在报错的语句处并弹出报错提示时，可点击选择使用Copilot修复，然后等待即可。Copilot会自己调用调试程序找出错误并**自动**更正代码（这需要一两分钟）
	* 定位报错代码：
		（无需登录）调试模式下，当代码报错，停在报错的语句处并弹出报错提示时，可点击选择显示调用堆栈，随后便可看到发生错误的函数名等信息
	* 断点：
		1. 条件断点‌：仅在满足指定表达式或命中次数时触发。
		2. 操作断点（跟踪点）‌：命中时可向输出窗口打印信息，并可选择是否继续执行，适合记录变量状态而不中断程序。
		3. 数据断点‌：当指定变量的值发生变化时暂停，用于追踪意外修改。
		4. 函数断点‌：通过函数名设置断点，无需定位到具体行。
		5. 临时断点‌：命中一次后自动移除。
		6. 依赖断点‌：仅在其他断点先命中后才激活。
* Copilot AI
	* 该功能需在Visual Studio登录Github使用：
		1. 在首次登录Visual Studio时选择使用Github而不是Microsoft登录
		2. 点击右上角的头像登录Github
	* 该功能包括：
		* 完全免费：代码自动补全
			* 当你写一行语句写到一半时，会自动弹出剩下的语句，按Tab即可接受。甚至一次性自动弹出十来行代码都是很常见的
			* 当你在代码附近键入//时，会自动弹出注释内容，按Tab即可接受
			* 当你：//+想要写的函数/部分代码+回车  时，Copilot会尝试理解并帮你写
			* 当你某个部分发生小的语法错误，Copilot会帮你修正
		* 有非常大的免费额度：代码错误分析与自动编写
			* 在编译报错栏选中错误并右键，点击“修复”（如果有的话），Copilot会修复并重新编译
			* 将鼠标悬停在代码被划红色波浪线（语法错误）的部分，点击“可能的修复程序”
			* 调试模式下，当代码报错，停在报错的语句处并弹出报错提示时，可点击选择“使用 Copilot 分析”，然后等待即可。Copilot会自己调用调试程序找出错误并自动更正代码（这需要一两分钟）
### 相对路径与添加外部库
#### 关于相对路径
下文所提的路径，如要使用相对路径，则其起点为：
~~~
深中3D导航地图\SMS3Dmap
~~~
如果使用绝对路径，则移动项目到其他地方，或给路径上的任一文件夹改名后，项目无法运行
#### 添加带有include，lib，dll的外部库（比如fretype）的步骤：
* 1. 将外部库移动至 深中3D导航地图\SMS3Dmap 中
* 2. 在解决方案资源管理器中选中项目并右键->属性：
	* 1. VC++目录：
		* 1. 包含目录->[右边的向下箭头->编辑->文件夹图标（新行）]（以下简称为新建）->输入外部库include文件夹的路径
		* 2. 库目录->新建->输入外部库lib文件夹的路径
	* 2. 连接器->输入->附加依赖项->新建->输入外部库的lib的名称
* 3. 将外部库的dll复制到 深中3D导航地图\x64\Debug中，即与.exe同一目录
* 4. 使用#include<>包含外部库的头文件
---
## 二、绘制代码插入位置
绘制各种图元所需要的配置：

| 图元类型 | 深度测试 | 深度写入| 面剔除 |
| :---: | :---: | :---: | :---: |
| 三维非透明图元 | 开启 | 开启 | 当绘制的是方块面时开启 |
| 三维 cutout 图元（镂空贴图） | 开启 | 开启 | 禁用 |
| 三维透明图元 | 开启 | 禁用 | 禁用 |
| 二维图元 | 禁用 | 禁用 | 禁用 |
* 注：对各种配置的解释：
	* 深度测试(GL_DEPTH_TEST)：由玩家视线引出的同一条射线中，离玩家较近的像素会覆盖离玩家较远的像素，以实现正确的遮挡关系。
	* 深度写入(glDepthMask)：将像素的深度值写入深度缓冲区，以便后续像素进行深度测试。
	* 面剔除(GL_CULL_FACE)：只绘制在玩家视角中按逆时针绘制的面，以提高性能。方块面的底层实现逻辑保证其在面向玩家时按逆时针绘制，在背向玩家时按顺时针绘制。
> renderAPI.h
```C++
void Draw(){
	glEnable(GL_DEPTH_TEST);//启用深度测试
	glDepthMask(GL_TRUE);//启用深度写入
	F3r.draw(){
		glEnable(GL_CULL_FACE);//启用面剔除
		（绘制非透明方块面）
		glDepthMask(GL_FALSE);//禁用深度写入
		glDisable(GL_CULL_FACE);//禁用面剔除
		（绘制透明方块面）
		glDepthMask(GL_TRUE);//启用深度写入
	}

	（此处可绘制三维非透明图元）

	glDepthMask(GL_FALSE);//禁用深度写入

	（此处可绘制三维透明图元）

	glDisable(GL_DEPTH_TEST);//禁用深度测试

	（此处可绘制二维图元）
}
```
### 方块面的三类批次与 cutout 机制
材质包的贴图 alpha 分布决定了每个方块属于哪一类，**不需要手工分类**（见 renderAPI.h 约 210-290 行的自动归类逻辑）：

| 类别 | alpha 特征 | 存放到 |
| :---: | :--- | :--- |
| 不透明 | 全部为 255 | `cutout_block` / `translucent_block` 之外的普通集合 |
| cutout | 仅含 0 与 255，且确实存在透明像素 | `cutout_block` 集合 |
| 半透明 | 含 0/255 之外的中间值 | `translucent_block` 集合 |

面数据在 `Face_3D_renderer` 中分三个批次存放：`m_batchOpaque` / `m_batchCutout` / `m_batchTranslucent`。`F3r.draw()` 内按三个 Pass 绘制：

| Pass | 内容 | 深度测试 | 深度写入 | 面剔除 | 着色器 mode |
| :---: | :--- | :---: | :---: | :---: | :---: |
| 1 | 不透明 | 开启 | 开启 | 开启 | 0（直接绘制） |
| 2 | cutout | 开启 | 开启 | 禁用 | 1（丢弃 alpha=0 的像素） |
| 3 | 半透明 | 开启 | 禁用 | 禁用 | 2（完整绘制） |

* cutout 必须**保留深度写入**、只**禁用面剔除**：它靠丢弃透明像素得到镂空轮廓，但轮廓仍要正确遮挡后面的东西。若把 cutout 当成半透明处理（关深度写入），会出现后面的方块透过镂空处错误遮挡前方物体的“透底”现象。
* 三个 Pass 每帧都显式重置状态（旧代码曾因 `GL_CULL_FACE` 未恢复导致状态泄漏）。
* 新增一个方块后，只要 shaders/纹理正确，它会自动落入对应批次；只有需要改变归类规则时才动这里的判断。
---
## 三、常用内建结构体、变量、函数和枚举
### 以下详见MVP.h：
* 内建函数：
	* 已知坐标差求距离：Distance
* 内建结构体：
	* 三维整数向量：ivec3
	* 三维浮点向量：vec3
	* 四维浮点向量：vec4
### 以下详见Windows.h：
* 当需要使用#include<windows.h>时，请换为使用#include"Windows.h"，以避免与系统头文件冲突。
	* 注：windows.h中也定义了byte，与std::byte冲突，因此需要使用自定义的Windows.h来避免冲突。
### 以下详见world_data.h：
* 内建结构体：
	* 方块类型枚举：BlockType
	* 单个方块：Block
	* 单个区块：Chunk
	* 单个地图点位：Location
* 内建枚举（用途见各行右侧标注）：
	* 方块朝向：Facing
	* 游戏模式：gamemode（visitor / creative / spectator）
	* 状态效果：Effect
	* 文本编码方案：Encoding
	* 界面配置项：Config（颜色、图标等）
	* 页面/界面状态：Page
* 内建变量：
	* 页面状态：stage
	* y坐标向下偏移：Ydelta。y坐标最小值为-Ydelta
	* 窗口宽度：window_width
	* 窗口高度：window_height
	* 窗口宽高比：aspect
	* 移动速度（单位：m/s）：speed
	* 移动速度（单位：m/帧）：SPEED
	* 所有地图点位：locations
* 内建函数：
	* 将int/float转换为string：i_s/f_s
	* 判断任一容器中是否包含某一值：contains(c,val)
	* 判断某一值是否在闭区间内：contains(val,min,max)
	* 将一个值限制在闭区间内：clamp(val,min,max)
	* 读取单个方块：chunks(x,y,z)
	* 写入单个方块：chunks.write(x,y,z,block,是否自动调用面合并)
	* 读取单个区块：chunks[chunk_pos]
	* 保存世界：chunks.save();
	* 为整个区块计算面合并：ChunksFaces.recal_chunk(chunk_pos)；ChunksFaces.recal_chunk(block_x,block_z)
	* 为单个方块计算面合并：ChunksFaces.add_block(x,y,z)
	* 获取指向的方块：point_block
	* 将 BlockType 转化为对应的string（即获取方块名称）：to_str

注：当只对世界数据进行操作而不需要渲染，请在生成中排除SMS3Dmap.cpp并在你自己的.cpp的开头使用以下代码：
~~~
#define NO_RENDER
#include"world_data.h"
~~~
### 以下详见renderAPI.h：
二维图元的坐标原点为屏幕中心，x轴正方向为水平向右，y轴正方向为竖直向上，其长度分别为屏幕宽度、屏幕高度。长度单位为像素<br>
三维图元的长度单位为米
* 内建枚举：
	* Primitive。包含目前可绘制的所有图元类型：text_2D、lines_2D、lines_3D、polygon_2D、polygon_3D、rectangle_2D、rounded_rectangle_2D
* 内建函数：
	* draw(图元类型，参数列表）
	* 获取二维文字的宽度：get_2Dtext_width(字符串,字体大小）
	* 弹出消息框显示字符串：message_box(字符串)

## 四、导航与寻路（NAVIGATION.h）
`NAVIGATION.h` 是一个头文件内实现的、基于格子的 A* 寻路模块，用于从玩家当前位置找到某个地图点位的步行路径。
* 路径类型：`Navigation::Path`，即 `std::vector<ivec3>`，包含起点与终点。
* `Navigation::is_walkable(p)`：格子本身为空气且下方一格非空气。仅表示“能站”，**不检查头顶**，适合快速筛选。
* `Navigation::IsStandableWithHeadroom(p)`：当前格与上方一格均为空气、下方一格非空气（头顶至少 2 格）。这是寻路真正使用的站立条件。
* `Navigation::SanitizeDestination(p)`：先把 `p.y` 限幅到 `[-Ydelta, 128-Ydelta-1]`，再最多向下试 256 层找合法站立点。找到则写回 `p` 并返回 `true`。用于修正玩家点地图时给出的悬空/越界目标点。
* `Navigation::NavigateTo(destination, maxNodes = 200000)`：A* 搜索，返回 `Path`；无路可走时返回空容器。
	* 起点取 `floor(player.x/y/z)`，起点与终点都会先过一遍 `SanitizeDestination`。
	* 启发函数：水平按八向距离计算（对角 √2、直线 1），竖直每格权重 5（与移动代价一致）。
	* 邻居生成：水平四向或八向（由 `stage.settings.allow_diagonal_movement` 开关控制），竖直 `dy ∈ [+1, -1]`，即最多上 1 格、最多下 1 格。
	* 上台阶与下台阶都要求 3 格净空（`has_clearance(...,3)`），避免上/下后顶头。
	* 对角移动额外要求两侧正交格也可站立，防止从两个方块形成的墙角斜穿过去。
	* `maxNodes` 限制单次搜索的展开节点数，防止在复杂地形上卡帧；超出仍未找到就返回空路径。
* 建议用法：先 `SanitizeDestination` 修正用户指定的目标点，再 `NavigateTo` 求解；拿到路径后由调用方负责绘制指引线或做平滑处理。
---
## 五、指令系统
### 目前支持的指令
解析与分发在 `world_data.h` 的 `command_compliter` 及其后的 else-if 链中（约 2916-3016 行）。

| 指令 | 参数 | 说明 |
| :--- | :--- | :--- |
| `/help [指令]` | 可选 | 列出全部指令；带参数时显示该指令的参数说明 |
| `/gamemode`（别名 `/mode`） | `visitor(0)` / `creative(1)` / `spectator(3)` | 切换游戏模式 |
| `/tp` | `x y z` | 传送到指定坐标 |
| `/kill` | `@s` / `@a` / `@e` / `@p` 或留空 | 返回出生点 |
| `/fill` | `x1 y1 z1 x2 y2 z2 [方块类型(中文名/air)] [方块特殊值] [force]` | 填充指定区域 |
| `/setblock` | `x y z [方块类型(中文名/air)] [方块特殊值]` | 在指定位置放置单个方块 |
| `/renderdistance`（别名 `/rd`） | `[距离]`，默认 12 | 设置渲染距离 |
| `/effect` | `(give/clear) 效果类型 [等级]` | 给予或清除状态效果 |

### 输入与执行流程
* 在游戏页面按 `T` 或 `/` 开始输入（按 `/` 会自动预填一个 `/`）。
* `Enter` 提交：文本交给指令解析器执行；解析或执行抛出异常时，用 `stage.world.message.set(e.what(),"指令错误",{Config::confirm,Config::error})` 弹提示，程序不会崩。
* `Esc` 取消输入，丢弃已输入内容。
* `←` / `→` 在输入串中移动光标（同时会移动输入法的组字光标）。

### 新增一条指令的步骤
1. 在 `/help` 的帮助分支里加一条说明，例如：`else if(cmd=="你的指令") stage.world.message.set("参数说明","帮助",{Config::confirm});`
2. 在指令分发链里加处理分支，例如：`else if(command=="/你的指令"){ ... }`（注意分支判断里 `command` 带 `/`，而帮助文本里用不带 `/` 的 `cmd`）。
3. 自行切分并校验参数个数与类型，参数非法时直接 `stage.world.message.set(...,"指令错误",{Config::confirm,Config::error})` 并返回。
4. 修改方块用 `chunks.write(x,y,z,block,是否自动调用面合并)`；批量修改时把“是否自动面合并”传 `false`，最后统一 `recal_chunk`，否则逐块重算面合并会明显拖帧。
5. 需要限制权限时检查 `player.mode`（如仅 creative 可用）。
---
## 六、输入法与按键
### 按键表
| 按键 | 作用 |
| :--- | :--- |
| `W` / `A` / `S` / `D` | 前后左右移动（按住有效） |
| `空格` | 跳跃，初速度 `vy = 8.4 + jump_boost*2` |
| `Shift` | 疾行/潜行，visitor 模式下把视线高度从 1.62 切到 1.27 |
| 鼠标移动 | 转动视角 |
| 鼠标左键 / 右键 | 由 `gp.first_click()` / `gp.second_click()` 分发（点击界面或与世界交互） |
| `T` | 打开聊天/指令输入框 |
| `/` | 打开输入框并预填 `/` |
| `Enter` | 提交输入内容并执行指令 |
| `Esc` | 取消输入 |
| `←` / `→` | 在输入串中移动光标 |

### 输入法与移动互斥
* `stage.input.on` 为真时，`WM_KEYDOWN` 直接 `return 0`，屏蔽移动，避免边输中文边乱跑。
* `IME_inputer.h` 负责组字：`processMessage` 把 `WM_IME_*` 消息并入自身状态，`isActive()` / `getFinalText()` / `cursor` 供主循环绘制组字串与光标。
* `WM_KILLFOCUS`（窗口失焦）时会把所有按键状态强制置 false。否则 Alt+Tab 切换出去时不会收到 `WM_KEYUP`，回来后人物会一直向前走——这是 v0.3.6.9 修复的问题。
---
## 七、添加一个新方块
从零加一种方块，本质上是「登记它叫什么」+「给它一张贴图」+「（可选）告诉程序它长什么样」。三者分别对应下表的三处改动：

| 步骤 | 改哪里 | 是否必需 |
| :--- | :--- | :---: |
| 1. 登记类型 | `world_data.h:88` 的 `BlockType` 枚举 | 必需 |
| 2. 登记中文名 | `world_data.h` 的 `block_map` 表 | 必需 |
| 3. 放贴图 | `SMS3Dmap\textures\中文名.png` | 必需 |
| 4. 建模（非满方块） | `world_data.h:1973` 的 `generate_boxes` | 只有非满方块必需 |
| 5. 登记走 Box 拆解 | `world_data.h:228` 的 `entity_block` | 只有非满方块必需 |

### 1. 在 BlockType 里追加枚举
```cpp
// world_data.h:88
enum class BlockType:uint16_t {
    air=0,
    unknown=1,
    cube,
    // ...
    oak_fence,
    // ↓ 新方块加在这里：已有项之后、COUNT 之前
    cherry_stairs,
    COUNT   // 哨兵，必须永远是最后一项，别动它
};
```
> 为什么一定要加在末尾：`save_chunk` / `save_block`（`world_data.h:1512-1516`）是把 `block.type` 的**原始二进制字节**写进 `region\*.chunk` 的，也就是说**枚举数值就是存档里的方块 id**。若插到中间，所有已有存档的方块会整体错位（楼梯变成栅栏之类），且不会报错。

### 2. 在 block_map 里登记中文名
```cpp
// world_data.h 的 block_map（约 100-211 行）
{BlockType::cherry_stairs,"樱花木楼梯"},
```
`to_str(BlockType)`（`world_data.h:212`）就是查这张表把方块转成中文名，查不到会抛 `out_of_range("不存在的方块种类")`。这个中文名同时决定了：
* `/setblock`、`/fill` 指令里要输入的名字；
* 下一步要用的**贴图文件名**。

### 3. 放入贴图
* 位置：`SMS3Dmap\textures\`，文件名 = 上一步登记的中文名，例如 `樱花木楼梯.png`（目录里已有的都是这种中文命名，如 `橡木栅栏.png`、`平滑石头台阶.png`）。
* 尺寸：**必须正好 96×16**。`LoadTextureArray`（`renderAPI.h:225-298`）把这张图当作「6 个面 × 每面 16×16 像素，横向排列」的一整条来上传，尺寸不对会直接抛 `runtime_error("错误：纹理尺寸不正确，必须为96x16")`，程序启动即崩。
* 只画一个面也行吗：不行。6 个面必须都画在这张 96×16 里（侧面/顶面/底面各自的 16×16 段），否则会出现贴图错位。
* **坑**：贴图缺失**不会**报错，`LoadTextureArray` 会用紫黑棋盘格当兜底。看到某个方块是紫黑格子，就是文件名写错了或中文名和 `block_map` 不一致。

### 4. 透明度无需手工登记
`ClassifyAlpha`（`renderAPI.h:215`）会扫描这张贴图的 alpha 通道自动分类，你不用在代码里写任何标记：
* alpha 全是 255 → 不透明方块，走 Pass 1；
* alpha 只有 0 和 255 且存在 0 → cutout（镂空，如玻璃板、树叶），走 Pass 2；
* alpha 含 0~255 之间的中间值 → 半透明（如水），走 Pass 3。

分类结果会自动填进 `cutout_block` / `translucent_block`（`world_data.h:231-232`），而 `is_clear_block`（`world_data.h:241`）依据这两个集合判断「该方块是否遮挡邻居的面」——所以贴图画对了，面剔除行为也就自动对了。

### 5. 非满方块还要登记 entity_block
```cpp
// world_data.h:228
unordered_set<BlockType>entity_block={BlockType::stairs,BlockType::smooth_stone_slab performance_wait_manager};
```
只有登记进 `entity_block` 的方块才会走「Box 拆解 + 面合并」的路径。**满方块不需要登记**；台阶、楼梯、栅栏这类"只占方块一部分"的方块必须加进去，否则会被当成整块 `16×16×16` 渲染，看起来就是一个大方块。

### 6. 用新方块写入器批量写方块数据
离线工具源码现在位于 `tools/新方块写入器.cpp`（对应 `tools/tools.vcxproj`），用于批量往世界数据里写入新方块（`world_data.h` 中 `clear_block` 的注释提到它曾为兼容该工具而保留）。在 Visual Studio 中编译 `tools/tools.vcxproj`，并在 `tools/` 目录作为工作目录运行；工具会读取同目录的 `world_data.h` 与 `MC地图转换程序.cpp`，写回前自动备份到 `tools/备份文件夹/新增方块前备份/`（该备份目录已被 `.gitignore` 忽略）。

> 运行后按提示输入模式与方块信息即可；日常少量放置直接用游戏内 `/setblock x y z 方块中文名 sv值`。若只是统计字符串字面量，使用 `tools/字符串字面量统计器.cpp`；Minecraft 存档读取脚本是 `tools/MC地图读取程序.py`（需要 `pip install anvil-parser2`，并通过环境变量 `SMS3D_MC_REGION_DIR` 指定 `.mca` 所在 region 目录）。

### 7. 验证
* 启动程序，`/setblock 0 64 0 樱花木楼梯 0`；
* 若报「不存在的方块种类」→ `block_map` 没登记或名字打错；
* 若显示紫黑棋盘 → 贴图文件名与 `block_map` 的中文名不一致；
* 若显示成整块大方块 → 忘了加进 `entity_block`，或 `generate_boxes` 里没有对应分支。
---
## 八、方块建模：generate_boxes
方块"长什么样"不靠模型文件，而靠**把方块拆成若干长方体（Box）**。入口是 `world_data.h:1973` 的 `generate_boxes(BlockType type, uint8_t sv)`。

### 三个核心类型
| 名称 | 位置 | 说明 |
| :--- | :--- | :--- |
| `Box` | `world_data.h:1904` | 一个长方体：`{min, max}` 两个坐标点。坐标是**方块内部坐标 0~16**（16 就等于一个方块边长，不是 1） |
| `BoxList` | `world_data.h:1964` | `Box boxes[MAX_BOXES_PER_BLOCK]` + `uint8_t count`，固定数组，不用 vector 是为了避免每帧动态分配 |
| `MAX_BOXES_PER_BLOCK` | `world_data.h:1961` | 上限 **10**。一个方块最多拆 10 个 Box，超了会写越界 |

### 基本写法
```cpp
BoxList generate_boxes(BlockType type,uint8_t sv) const {
    BoxList list;
    switch(type) {
    // 满方块不需要写任何东西：命中 default 就是整块
    case BlockType::red_carpet:                 // 地毯：只有 1/16 高
        list.count=1;
        list.boxes[0]={{0,0,0},{16,1,16}};
        break;
    default:                                    // 其余方块按完整方块处理
        list.count=1;
        list.boxes[0]={{0,0,0},{16,16,16}};
        break;
    }
    return list;
}
```
要点：**先定 `list.count`，再依次填 `list.boxes[i]`**；坐标 `0~16`，`y` 向上。

### 几何相同的方块用 fallthrough 并列
如果新方块和已有方块几何完全一样（比如另一种木头的楼梯），直接把 `case` 并到已有的 `case` 下面，**不要复制一份几何代码**：
```cpp
case BlockType::stairs:
case BlockType::polished_andesite_stairs:
case BlockType::granite_stairs: {   // 三个方块共用下面这一份几何
    // ...
}
```

### 形态随 sv 变化：解 sv + 旋转
以楼梯为例（`world_data.h:1987-2050`），套路是「**只写一个基准朝向的几何，其余朝向靠旋转得到**」：
1. 解 sv：`dir = sv & 0x03`（朝向）、`half = (sv >> 2) & 0x01`（是否上下颠倒）、`shape = (sv >> 3) & 0x07`（形状）。
2. 以 facing=north 为基准摆底座和上层（`shape` 为 0 时是直梯，1~4 是两种内转角、两种外转角）。
3. 用现成的 `rotate_box_90`（`world_data.h:1996`，绕 Y 轴逆时针转 90°）转 `rotations[]={0,2,3,1}` 里的次数得到 `dir` 对应的朝向。
4. `half==1` 时把 Box 的 `y` 上下翻转（`min.y`/`max.y` 对 16 取补）。

栅栏则是另一种套路：中心柱 1 个 Box，四个方向各 2 个横杆，用 `read_bin(sv,0..3)` 读 sv 的 4 个二进制位判断该方向是否要连（`world_data.h:2058-2070`）。**新增带"连接"语义的方块可以照抄这个模式。**

### 缓存：不用手动清，但要重启
`get_boxes(type, sv)`（`world_data.h:2086`）以 `key = (BlockType << 8) | sv` 做懒加载缓存，只在未命中时调用一次 `generate_boxes`。
* 改了 `generate_boxes` 后**必须重启程序**（缓存是成员变量，运行期间不会失效）；
* 新增方块不用手动清缓存，首次用到时自然生成。

### Box 不只是为了"画小一点"
`cull_face_with_box`（`world_data.h:2104`）会用相邻 Box 在与当前面**共面**时的投影去剔除被遮挡的像素区域。因此：
* Box 边界尽量对齐到整数、**避免不必要的重叠**，否则剔除效果变差、面数变多；
* 相邻方块紧贴时能正确剔除，中间留缝隙反而会多画面。

### 新增一种非满方块的完整步骤
1. 在 `generate_boxes` 的 `switch` 里加 `case BlockType::你的新方块:`（几何与已有方块相同就用 fallthrough 并列）。
2. 决定用几个 Box（≤10），在**方块局部坐标 0~16** 下填 `list.boxes[i]={{x0,y0,z0},{x1,y1,z1}}`，并同步 `list.count`。
3. 形态随 `sv` 变化时，先解 sv，再复用 `rotate_box_90` / `read_bin` 等现成辅助，不要为每个朝向写一份几何。
4. 把该方块加进 `entity_block`（`world_data.h:228`），否则不会走 Box 拆解路径。
5. 编译运行，用 `/setblock x y z 方块中文名 sv值` 逐个 sv 试放，检查朝向与形态。
6. 注意 Box 只决定**几何与遮挡**，不产生碰撞/寻路语义。`NAVIGATION.h` 的 `is_walkable` / `IsStandableWithHeadroom` 只按「是不是空气」判断，细粒度碰撞需另行处理。
---
## 七、方块特殊值说明
### 楼梯
sv=0b....'....右往左第1-2位为朝向，第3位为是否上下颠倒，第4位为是否为转角形式。
（栅栏、地毯等其它带形态的方块同样通过 sv 描述形态，具体位定义见下文补充。）

以下俯视图中，上北下南左西右东；sv的第三位均为0，左表头表示第1-2位；`.`表示下沉半格，`*`表示正常

|  | 正常形式 | 转角形式|
| :---: | :---: | :---: |
| **0** | `* *`<br>`. .` | `* *`<br>`* .` | 
| **1** | `. .`<br>`* *` | `. *`<br>`* *` |
| **2** | `* .`<br>`* .` | `* .`<br>`* *` |
| **3** | `. *`<br>`. *` | `* *`<br>`. *` |
