# GPT · 角色交接

> 先读 `AI-START-HERE.md`，再读本文。**只做本文列出的任务。**

## 一、现状

**决定：现有代码废弃，按 `33-设计架构` 重写。**

理由：仓库本来就编译不过（缺 5 组文件），183 处 HUD 直接访问 `FLife` 字段，重构成本不比重写低。

**前提已解决**：逻辑层可脱离 UE 验证。

```bash
cd Tools/LogicHarness && ./build.sh
```

返回 0 表示逻辑正确。**重写的每一批都要靠它验收。**

## 二、必读文件

| 顺序 | 文件 | 为什么 |
|---|---|---|
| 1 | `AI-START-HERE.md` | 铁律 |
| 2 | **`Docs/重写基准.md`** | **验收依据，断言数字全在这** |
| 3 | `Docs/JiangAn-玩法与剧情扩展-20261226/33-设计架构.md` | **实现规格，照这个写** |
| 4 | `Data/schema.json` | 数据表字段 |
| 5 | `Legacy/Prototype/Source/JiangAn/Life.cpp` | 旧实现，只读参考 |

**不要照 35 份设计文档重写。** 那些是设计意图，不是实现规格。实现规格只有 `33-设计架构` 一份。

## 三、任务

**目录由你自己建。** `Source/JiangAn/Core/`、`Systems/`、`Data/`、`UI/` 都不存在，开工时自己 `mkdir`。

### R1 核心层

```
Source/JiangAn/Core/
├── DataTable.h/.cpp      加载 Data/*.json
├── EventBus.h/.cpp       系统间通信
├── SaveSystem.h/.cpp     分块 + 版本迁移
└── Calendar.h/.cpp       天数、小时、季节
Source/JiangAn/Data/
└── Rows.h                FItemRow、FFurnitureRow…
```

**约束**：`DataTable` 启动加载 12 张表，运行时只读；`EventBus` 不依赖任何系统；`SaveSystem` 支持 JA1–JA6 读取。

**验收**：能加载 12 张表，条数与 `Data/schema.json` 的 expectedCount 一致。

### R2 状态与经济

**产出**：`Systems/VitalsSystem.h/.cpp`、`Systems/EconomySystem.h/.cpp`

**约束**：`FStat { Value, Cap }`；**饱腹固定 100，代码里显式 `return` 防止误加成长**；体力/精力/心情上限 100→150；每周成长上限体力 +6、精力 +4，跨周清零；**乘数全部来自数据表，代码里不写魔法数字**。

### R3 商品、资产、家居

**产出**：`ItemSystem`（100 件商品、背包、储物）、`AssetSystem`（房产、车、宠物、出租）、`HomeSystem`（装修、家具、陈列、来访）

**验收**：100 件商品都能加载、使用、装备；三处住宅可购可进入；20 件家具可购买、可摆放。

### R4 玩法、关系、剧情

**产出**：`ActivitySystem`（烹饪/种植/钓鱼/采集/修理）、`RelationSystem`（25 人好感、恋心、交情）、`StorySystem`（章节、支线、结局）

**约束**：关系用 `TMap<FName, FBond>`，不要写死数组；五条玩法线来自 `Data/gameplay.json`；结局解锁条件见 `06` 与 `21`。

### R5 补齐表现层（可选）

`TownStage`、`Chongqing`、`Studio`、`PhotoStage`、`TravelerSkin` 五组。先写能编译的最小实现，编译通过后再逐个填。

## 四、不要做

- ❌ **不改数值**。`重写基准` 里的锚点一个都不能动
- ❌ **不改设计文档**
- ❌ **不改 `Data/` 的表结构**，要改先提方案
- ❌ **不做美术**。模型、贴图、图标是 Kimi 的
- ❌ **不做 UI 视觉设计**。UI 规范是 GLM 的 `35-UI规范`
- ❌ **不跳批次**。R1 没验收不要开始 R2

## 五、提交规范

```
R1: 核心层——数据表加载、事件总线、存档

- 新增 Source/JiangAn/Core/ 下 8 个文件
- DataTable 能加载 12 张表，条数与 schema 一致
- 验证：cd Tools/LogicHarness && ./build.sh 返回 0
- 未做：R2 状态与经济
```

## 六、当前状态

| 任务 | 状态 |
|---|---|
| 验证替身 | ✅ 已完成（`Tools/LogicHarness`） |
| R1 核心层 | **待开工** |
| R2–R4 | 等 R1 |
| R5 表现层 | 等 R4 |
