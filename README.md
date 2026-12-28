# 江岸谋生记（JiangAn）

> **AI 协作者请先读 [`AI-START-HERE.md`](AI-START-HERE.md)。**
> 当前角色、交付方式和排期见 [分工与交接](Docs/JiangAn-玩法与剧情扩展-20261226/34-分工与交接.md)。


UE 5.9 的 C++ 生活模拟游戏：在江岸小镇靠打工谋生，管理体力、饱腹、心情与现金，推进旧渡口剧情与两岸社区。

## 设计文档

玩法、剧情与系统设计在 `Docs/` 下，与代码分开维护：

| 目录 | 内容 |
|---|---|
| `Docs/JiangAn-玩法与剧情扩展-20261226/` | 设计文档。从 `00-总目录.md` 读起；数值以 `20-整合验收.md` 的全局参数表为准 |
| `Docs/地图数据-20261226/` | 地图摆放数据（补丁 v2、完整版、校验报告）与合并脚本 |

试玩 02 与 03 已由用户完成试玩。状态成长已接入部分场所，R3-A 在现有街区接入商品交易和背包。R3-B 接入三处住宅、长租柜、按揭和按日收租。R3-C 接入房屋装修、家具摆放、陈列与来访。R3-D 接入车辆、驾驶、停车和宠物。五条玩法线待后续。

## 技术栈

- Unreal Engine 5.9.0，纯 C++ 单模块 `JiangAn`，无蓝图
- 全程序化生成：地图用 `/Engine/Maps/Entry`，GameMode 为 `/Script/JiangAn.RiverMode`，街区通过引擎内置网格在运行时搭建，UI 为 `AHUD::DrawHUD` 手绘 Canvas
- 插件：`ProceduralMeshComponent`

## 当前状态 · 滨江步道试玩

首个可玩目标使用引擎自带几何体和临时角色。沿街有货栈、陈伯、兰姨面馆、滨江公园和江湾旅社。试玩 03 可进入半坡健身房和索道书局二楼，使用 R2 的晨练、健身和阅读成长，三槽均可恢复室内位置。两处入口位于试玩街区，未改正式地图坐标。运行方法见下文与[试玩说明](试玩说明.md)。完整两岸地图、正式角色和正式家具模型尚未接入。

试玩 05 为 R3 整合版，附独立的可选体验档。按 Tab 打开背包，街区导览第 8 项是江畔集市。商品表 100 项，书与花按名称区分，图鉴有 108 个选择。以街区内可购买与已接入效果为准。同档测试和未开放内容见 [R3 验收](Tools/QA/R3-验收.md)。

当前版本覆盖 R3-A 至 R3-D。运行 Play.cmd，码头货栈第 3 或 4 项可赚对岸声望，江湾旅社第 3 项可办理长租、储物、购买或进入住宅。使用三套临时室内场景，正式地图坐标保持不变。

在室内点「住宅管理 → 装修与布置」。装修按累计价补差，简装开放本宅储物柜。精装后到家具页买收藏架并点摆放，阁楼第二座在末页。另摆书架、花瓶或相框，在陈列页点空位和背包实物，再确认上架。收回优先放入背包，其次本宅柜子。阁楼部分家具放在二楼。

书和花在索道书局购买。集市暂代办照相馆和电影场次，选电影会等到开场再观影两小时。后续章节的山顶、索道及桥上机位保留锁定。与陈伯交情满 4 并入住定制住宅，可在街上邀请他次日来访。目前用宴请增加交情，来访以次日评价消息和存档标记呈现。

在街上点「车与宠物」或按 V。江畔集市代办购车、出售、买宠和送养。交易需要再次确认，23 点打烊。宠物照料页能摸头、喂食、玩耍和切换跟随。口粮按次支付，连续 3 天没喂会消沉，7 天会走失。

购车后从车行页前往北桥头，在车旁按 E 或点击上车。可用鼠标指定桥头，也可用 W / S 前进倒车、A / D 换道、R 掉头、空格停下。北桥头装货，南桥头交付，使用当天工钱结算机会。按 E 下车，桥头可返回街区。临停后点「找到我的车」可步行找回。驾驶中可存档，读取时原地停稳。当前是临时滨江路线，车辆和宠物用引擎基本形体展示。

- 工作、状态、时间和结算接入 [R2](Tools/QA/R2-验收.md)。角色为初到江岸的新客。当前有搬货、对岸交货等班次。陈伯的好感与交情分开记录，完整多轴关系尚未接入。
- `Legacy/Prototype/` 保留只读。下列旧资源契约仅用于追溯，当前街区没有使用旧地图，也不要求导入外置模型。
- 逻辑回归在 `Tools/LogicHarness` 执行 `./build.sh`。开发包加 `-JiangAnSmoke` 会使用独立测试档自动走查并退出，日志应有 `QUAY SMOKE PASS`。该走查不覆盖真实键鼠操作。

### 旧版表现层缺件

下列文件由归档原型引用。它们不阻塞 R1 编译，后续按表现层任务处理。

- `TownStage.h` / `TownStage.cpp` —— 三维舞台、场景加载、人物调度
- `Chongqing.h` / `Chongqing.cpp` —— 山城社区（room16）
- `Studio.h` / `Studio.cpp` —— 江岸照相馆
- `PhotoStage.h` / `PhotoStage.cpp` —— 摄影布景与机位
- `TravelerSkin.h` / `TravelerSkin.cpp` —— 主角 CPU 蒙皮

### 原型运行时美术接入契约

| 路径 | 内容 |
|---|---|
| `Content/Street/*.png` | `street`、`Night`、`Yard`、`MarketDay`、`MarketNight`、`BookCart`、`Neighbors`、`Walk` |
| `Content/Street/Canal.jam` + `CanalModels.glb` | 3D 场景与模型（缺失时自动回落 2D 横版） |
| `Content/Street/Portrait.jmf` | 面部形变数据，魔数 `0x31464d4a`，必须正好 2 张脸 |
| `Saved/Chongqing.dat` | 社区运行时状态（非资产） |

## 目录

```
Source/JiangAn/     游戏源码与街区入口
Legacy/Prototype/   旧实现（只读参考）
Config/             UE 工程配置
Data/               12 张数据表 + schema + 校验脚本
ArtPreviews/        原画与地图设计资料，也是交给建模 AI 的完整输入
  OriginalImage/      50 张 4K 参考原画
  MapDesign/          地图设计文档、摆放数据、俯视布局图、原画清单
Tools/              大文件检查、提交钩子、逻辑层验证替身
Docs/交接/          四个 AI 角色的任务书
Play.cmd            用本机 UE 5.9 编辑器启动游戏
```

## 文档

| 文档 | 用途 |
|---|---|
| `PROGRESS.md` | 开发日志，正文按时间正序、最新在最底部 |
| `试玩说明.md` | 当前控制与旧版手册 |
| `ArtPreviews/MapDesign/地图需求设计文档初版.md` | 地图布局、摆放表、交通、分期 |
| `ArtPreviews/MapDesign/原画清单.md` | 50 张原画逐张说明与建模要点 |

## 运行

Win64 试玩包解压后双击 Windows 目录中的 JiangAn.exe，保留同级目录。开发环境可设置 UE_ROOT 指向 UE 5.9 安装根目录，默认使用 D 盘安装。用 JiangAnEditor Win64 Development 编译后运行 `Play.cmd`。首次进入可能需要编译着色器。

街区在 `Saved/SaveGames/` 存放三个旅程，第一格沿用旧版 `Quay.ja9`。已有进度时先打开存档面板。F5、F9 进入当前槽位的保存、读取确认，过夜成功自动保存。鼠标可操作地点、行动、消息与存读档。

独立包在图形模式下加 `-QuayUITest -QuayCapture` 可用隔离档检查 HUD 按钮区域、地点牌、存读与步行。通过标记为 `QUAY UI PASS`，不替代实体鼠标实测。

在项目根目录用 PowerShell 重建本地试玩包。先设置 `UE_ROOT` 为引擎安装目录，保留引擎编辑器资源的烘焙依赖，避免 Landmass 的资源缺失。重新打包会覆盖暂存区，试玩请使用解压出的独立目录。

```powershell
$project = (Resolve-Path JiangAn.uproject).Path
& "$env:UE_ROOT/Engine/Build/BatchFiles/Build.bat" JiangAnEditor Win64 Development "-Project=$project" -WaitMutex -NoHotReloadFromIDE
if ($LASTEXITCODE -ne 0) { throw "编辑器构建失败" }
& "$env:UE_ROOT/Engine/Build/BatchFiles/RunUAT.bat" BuildCookRun "-project=$project" -nop4 -unattended -nocompileeditor -platform=Win64 -clientconfig=Development -build -cook -stage -pak -package -map=/Engine/Maps/Entry
```
