# 江岸谋生记（JiangAn）

> **AI 协作者请先读 [`AI-START-HERE.md`](AI-START-HERE.md)。**
> 那里写明了每个角色该读什么、负责什么、不能做什么。**不要自行扩展任务范围。**


UE 5.9 的 C++ 生活模拟游戏：在江岸小镇靠打工谋生，管理体力、饱腹、心情与现金，推进旧渡口剧情与两岸社区。

## 设计文档

玩法、剧情与系统设计在 `Docs/` 下，与代码分开维护：

| 目录 | 内容 |
|---|---|
| `Docs/JiangAn-玩法与剧情扩展-20261226/` | 设计文档。从 `00-总目录.md` 读起；数值以 `20-整合验收.md` 的全局参数表为准 |
| `Docs/地图数据-20261226/` | 地图摆放数据（补丁 v2、完整版、校验报告）与合并脚本 |

设计文档描述的系统——房产与摊位复利、100 件商品、五条玩法线、家居与陈列、状态上限成长——**目前尚未在 `Source/` 中实现**。

## 技术栈

- Unreal Engine 5.9.0，纯 C++ 单模块 `JiangAn`，无蓝图
- 全程序化生成：地图用 `/Engine/Maps/Entry`，GameMode 为 `/Script/JiangAn.RiverMode`，场景由 `ProceduralMeshComponent` 在运行时构建，UI 为 `AHUD::DrawHUD` 手绘 Canvas
- 插件：`ProceduralMeshComponent`

## 当前状态（2026-12-26）

本仓库是**源码与设计文档快照**，不是可运行的完整工程：

| 项目 | 状态 |
|---|---|
| `Source/JiangAn/` | **待重写**（按 `Docs/.../33-设计架构.md`），目前只有 `JiangAn.Build.cs` |
| `Legacy/Prototype/Source/JiangAn/` | 旧实现，约 8200 行，**只读参考** |
| `Content/` 资源目录 | **不在仓库中**（`.uasset` / `.jam` / `.glb` 均未纳入） |
| 编译 | **无法编译**：缺 `TownStage`、`Chongqing`、`Studio`、`PhotoStage`、`TravelerSkin` 五组 `.h/.cpp` |
| 逻辑层验证 | **可用**：`cd Tools/LogicHarness && ./build.sh` |
| 人物模型 | 旧模型已于 2026-12-26 清空，新模型待接入 |

### 补齐编译所需文件

`River.h` 与 `NeighborPose.cpp` 直接引用以下头文件，缺失会导致构建失败：

- `TownStage.h` / `TownStage.cpp` —— 三维舞台、场景加载、人物调度
- `Chongqing.h` / `Chongqing.cpp` —— 山城社区（room16）
- `Studio.h` / `Studio.cpp` —— 江岸照相馆
- `PhotoStage.h` / `PhotoStage.cpp` —— 摄影布景与机位
- `TravelerSkin.h` / `TravelerSkin.cpp` —— 主角 CPU 蒙皮

### 运行时美术接入契约

| 路径 | 内容 |
|---|---|
| `Content/Street/*.png` | `street`、`Night`、`Yard`、`MarketDay`、`MarketNight`、`BookCart`、`Neighbors`、`Walk` |
| `Content/Street/Canal.jam` + `CanalModels.glb` | 3D 场景与模型（缺失时自动回落 2D 横版） |
| `Content/Street/Portrait.jmf` | 面部形变数据，魔数 `0x31464d4a`，必须正好 2 张脸 |
| `Saved/Chongqing.dat` | 社区运行时状态（非资产） |

## 目录

```
Source/JiangAn/     游戏源码（待重写）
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
| `试玩说明.md` | 完整玩法手册 |
| `ArtPreviews/MapDesign/地图需求设计文档初版.md` | 地图布局、摆放表、交通、分期 |
| `ArtPreviews/MapDesign/原画清单.md` | 50 张原画逐张说明与建模要点 |

## 运行

需要本机安装 UE 5.9（`Play.cmd` 中写死 `D:\ue\UE_5.9`，按实际路径修改）：

```
Play.cmd
```

首次进入需要等待编译着色器。游戏进度保存在 `Saved/JiangAn.dat`，社区状态在 `Saved/Chongqing.dat`。
