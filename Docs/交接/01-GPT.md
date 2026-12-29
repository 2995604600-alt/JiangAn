# GPT · 项目总监与主程序

先读 `AI-START-HERE.md` 和 [分工与交接](../JiangAn-玩法与剧情扩展-20261226/34-分工与交接.md)。负责排期、职责冲突处理、主程序、正式数据接口、集成、回归和发布验收。用户决定数值取舍与开工批次。

**当前执行**　按 34 前两节推进 UE5.9 小街区和完整一天。原 P1、R1、R2 留作证据，R3-A 至 R3-D 已通过[统一验收](../../Tools/QA/R3-验收.md)。试玩 05 反馈已处理。R4 与 R5 接口编译已通过[统一验收](../../Tools/QA/R4-验收.md)。下一步在小街区验证连续游玩和独立运行，正式模型按 K7 单独验收。

## 一、P1 · 已复核验收证据

R1 已通过原定交接验收并合入。后补的 `36` 和 `37` 已核对，详见 [P1 报告](../../Tools/QA/P1-验收复核.md)。下列流程用于后续独立复核。**本节为原 P1 阶段记录。**

1. 依据 `36` 的 R1-1 至 R1-41 和 `37` 的 T-SAV-001 至 T-SAV-015，对照当前核心层与 `Tools/LogicHarness/`，记录每项证据、验证版本及未覆盖行为。
2. 先独立核对，再汇总用户转交的 GLM D1 和 MiniMax M6。区分原型断言与新系统测试。针对初始现金和体力、开摊成本构成、声望乘数、存档范围与季长，列出需用户决定的事项及影响。未收到外部结果时保留待复核标记。
3. 交付一份带优先级的复核报告，逐条列出证据、差异、责任人和下一步。在用户明确同意前，不启动下一批次。

## 二、实施与维护范围

- 按 `33-设计架构.md` 实现分层，参考 `Docs/重写基准.md`、`20-整合验收.md` 及 `36`、`37`。发现冲突先列出处，不擅改原型锚点或正式设计。
- 负责 `Source/JiangAn/`、`Tools/LogicHarness/` 和 `Data/` 正式表与 schema 的一致性。表结构变更先提方案。MiniMax 负责独立工具及校验脚本，GPT 复核其结果。
- 维护分工、角色交接与进度记录。受用户指定时，可代提交用户转来的 GLM 文档，核对版本和范围后单独提交。不得替 GLM 宣称实测。
- 原 Kimi 后续美术职责全部移交 MiniMax。GPT 复核外置资产版本、独立骨架与蒙皮证据、清单、预览及 UE 实测，负责最终验收。新代码不改写 `Legacy/Prototype/`。

## 三、开发批次

### R1 核心层（已合入）

```
Source/JiangAn/Core/
├── DataTable.h/.cpp      加载 Data/*.json
├── EventBus.h/.cpp       系统间通信
├── SaveSystem.h/.cpp     分块 + 版本迁移
└── Calendar.h/.cpp       天数、小时、季节
Source/JiangAn/Data/
└── Rows.h                FItemRow、FFurnitureRow…
```

**约束**：启动加载 12 张只读表和独立规则配置。`EventBus` 不依赖任何系统。R2 后 `SaveSystem` 读取 JA1–JA9，写入 JA9。

**验收**：能加载 12 张表，条数与 `Data/schema.json` 的 expectedCount 一致。

### R2 状态与经济（已验收）

**产出**：`Systems/VitalsSystem.h/.cpp`、`Systems/EconomySystem.h/.cpp`

**约束**：`FStat { Value, Cap }`；**饱腹固定 100，代码里显式 `return` 防止误加成长**；体力/精力/心情上限 100→150；每周成长上限体力 +6、精力 +4，跨周清零；**乘数全部来自数据表，代码里不写魔法数字**。

开局、迁移、可执行断言及 90 天模拟详见 [R2 验收](../../Tools/QA/R2-验收.md)。用户确认的规则收录在 `20`。标准路线第 60 天尝试支付首付。房产与装修仅模拟支出。

### R3 商品、资产、家居

**产出**：`ItemSystem`（100 件商品、背包、储物）、`AssetSystem`（房产、车、宠物、出租）、`HomeSystem`（装修、家具、陈列、来访）

**验收**：100 件商品都能加载、使用、装备；三处住宅可购可进入；20 件家具可购买、可摆放。

### R4 玩法、关系、剧情

**产出**：`ActivitySystem`（烹饪/种植/钓鱼/采集/修理）、`RelationSystem`（25 人好感、恋心、交情）、`StorySystem`（章节、支线、结局）

**约束**：关系用 `TMap<FName, FBond>`，不要写死数组；五条玩法和配方来自 `Data/gameplay.json`，人物及事件来自配套的 `Data/relations.json`。结局解锁条件见 `06` 与 `21`。

### R5 补齐表现层（开发中）

`TownStage`、`Chongqing`、`Studio`、`PhotoStage`、`TravelerSkin` 五组。先写能编译的最小实现，编译通过后再逐个填。

负责 UE 交互接入、整合测试和目标机性能复核。正式模型验收依赖 MiniMax 提交的 K7 批量导入和返修复测记录。资产验证与玩法接入分开。

## 四、验收与提交

逻辑改动必须运行 `cd Tools/LogicHarness && ./build.sh`，返回 0。数据改动另跑 `python Data/validate_tables.py`。涉及 UE 构建或接入时验证 `JiangAnEditor Win64 Development` 与对应场景。按批次和用例编号报告通过、失败、未执行或待裁定项。一次提交只包含一个任务，记录路径、结果与未做内容。
