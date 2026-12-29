# 江岸谋生记 · 第一日开发记录

## 当前状态快照（2026-12-26 仓库核对）

> 本节由 2026-12-26 的仓库核对生成，只描述现状，不改变下方历史记录。

**仓库性质**：本仓库是源码与设计文档快照，不含引擎本地的 `Content` 资源目录、`ArtSource/` 美术管线，也不含任何 `.uasset`、`.jam`、`.glb`。下方日志中出现的 `Content/Street/*`、`ArtSource/*.py`、`../../work/*.log`、`outputs/Win64-*` 均不在本仓库内。

**当前无法编译**：`River.h` 与 `NeighborPose.cpp` 直接引用的 `TownStage.h`、`Chongqing.h` 及其 `.cpp` 不在仓库中；另缺 `Studio`、`PhotoStage`、`TravelerSkin` 三组文件。补齐这些文件前无法构建 `JiangAnEditor`。

**当前不可用的内容**（依赖 2026-12-26 已删除的人物资产）：

- 人物近景、环绕观察、眨眼、微笑与口型（依赖 `Portrait.jmf` 与已删模型）
- 山城社区换装（服装库已删）
- 江岸照相馆三单委托（`PhotoStage` 缺失）
- 九位街坊、16 位职业人物与群演的模型外观

**仍可验证**：`FLife` 经济与生存规则、各打工小游戏的结算逻辑、存档读写与 JA1–JA6 兼容、`FUnload` 等纯逻辑自测（16 个 `Test()`）。

**当时的接入计划**（历史目录 Content/Street/ 未入库）：等待新一批 3D 模型产出 → 按当时的街区资源契约（`*.png`、`Canal.jam`、`Portrait.jmf`）接入 → 重写 `TownStage` / `Chongqing` 加载层。`Portrait.jmf` 的硬约束见 `NeighborPose.cpp`：魔数 `0x31464d4a`、必须正好 2 张脸、每张脸 3–1000000 顶点、每组 ≥200 顶点且索引严格递增、偏移量 <3。

**阅读提示**：以下为 2026-12-22 起的开发日志，按时间正序追加，**最新在最底部**。12-24 及之前的条目描述的是资产清理前的状态。

## 2026-12-22 01:28 北京时间

已建立 UE 5.9.0 C++ 工程。当前版本为横向街景原型，使用 Entry、RiverMode 和原生 Canvas HUD。Play.cmd 调用本机编辑器运行。A/D、左右方向键或鼠标点击街景移动，停靠后按 1、2 或点击下方行动卡。E 也能执行第一项。行动后写入 Saved/JiangAn.dat，重启恢复经济、时间与状态，位置回到劳务市场。

原创角色及街景位于 Content/Street。六个地点包括江边、旅社、面馆、劳务市场、修车铺、快递站。Life.cpp 独立处理经济与生存规则。手艺达到 5 且攒够 600 元可以开摊。零资源时可借宿、捡瓶、吃面、散心。

## 已验证

- 本机 VS 2022 和 Windows SDK 26100 编译 JiangAnEditor 成功。启动增强输入错误已修复。
- UE 离屏渲染测试正常退出。Saved/Logs/JiangAn.log 记录 RIVER LIFE TEST PASS，覆盖开摊条件、8 天工作开摊、独立测试存档往返、资源全空后恢复。测试模式不会覆盖玩家存档。
- RIVER TEXTURES 1672 1024。检查了 Saved/Screenshots/WindowsEditor 下 RiverStart.png 和 RiverEnd.png。7 点 60 元，搬货后 11 点 156 元，体力 54、饱腹 47、心情 62。移动至 X=946 后显示修车菜单。Day01.png 为当次结果。
- Verify.py 汇总本次构建与离屏命令供后续复测。原始命令及 python Verify.py 整体回归均已通过。标准缓存和临时锁需要本机权限。内存 16 GB，并发上限建议 4。

## 下一轮

先跑 Verify.py，保留稳定版本。验证真实按键及鼠标，当前离屏测试通过代码调用行动、设置移动目标，未模拟键鼠。角色当前是静态侧身立绘平移，优先增加独立步行动画帧、优化边缘采样及接地阴影。处理存档损坏提示、行动条件预览、菜单反馈。分拣目前是即时结算，补上互动小游戏。逐步加入人物关系、支线事件和经营深度。尽早做 Win64 打包和启动验证，12 月 28 日回归与整理验收。每轮追加实际结果与遗留问题，保留原型和用户修改。


## 2026-12-22 08:45 · 步行、街坊和日结

已实现 Walk.png 待机及八帧步行，按位移切帧和左右翻转。Neighbors.png 六人对话、每日两选一、交情加薪折扣。JA2 保存交情与上次互动日期，兼容读取 JA1。快递五件分筐和码头三次落货在 Work.cpp 结算。玩法详见试玩说明.md。

本机 python outputs/JiangAn/Verify.py 已通过。UE 离屏渲染 1280×720，检查了 RiverStart、Meet、Sort、Dock 实机截图。日志 frames=511 表示待机和八帧均触发，bond=2 cash=332 hour=18 portraits=1。通过旧存档读取、交情往返、同一天防重复及跨天重置。测试使用代码调用，小游戏完美成绩由测试注入，未走实际键鼠。测试直接打开不同地点面板，因此截图背景地点可能与面板不符。

后续优先测真实键鼠、取消和非满分结算，调整码头连续按键节奏，丰富 NPC 熟悉后的对话及委托，及早打包 Win64。旧计划因无法访问本地环境暂停，已创建本机 Codex heartbeat 接续，勿重复创建。

## 2026-12-22 09:00 · 旧渡口与 Win64 独立版

运行 outputs/Win64/JiangAn.exe。已制作并测试 ZIP 完整性，outputs/JiangAn-Win64.zip 不含 Saved。保留已验证版本和玩家存档，后续构建先用独立候选目录。UE 5.9 Build.bat JiangAn Win64 Development 成功。RunUAT BuildCookRun 烘焙成功，初次阶段因还未链接目标缺少 receipt，链接后使用 -skipcook -stage -pak -iostore -archive -prereqs -nodebuginfo 成功。该版本归档目录直接包含 JiangAn.exe，不再嵌套 Windows。

新增 J 六章复航委托、B 摊位账本、天气和客流、JA3 向后兼容读取。实际运行 python outputs/JiangAn/VerifyPackage.py 通过，Win64 输出 8 张截图，独立版日志 RIVER LIFE TEST PASS。测试使用代码推进剧情、开摊、进货调价升级、断货和存档，截屏局使用测试状态展示天气和账本。未验证其他电脑、窗口下真实键鼠。下一步加经营盈亏拆分与实时任务提示，改善动态光照、NPC 日程与人物委托分支，验证真实输入和非完美结算。测试代码依赖 Development 包，正式发行前另做 Shipping。

## 2026-12-22 10:47 北京时间 · 本地自动开发

核对无并发构建。本轮修改 UE 编辑器工程，保留 09:00 独立版与 ZIP 不变。街道上方显示当前委托人、地点和阶段，点击提示自动走过去。街坊增加熟识和复航后的台词。账本根据 JA3 已有数据拆出营业额、进货及工具费用，初始 6 件免费。码头每次落货后指针从边缘重新开始，修复连点刷奖金。退出账本不再误报时间和收入不变。

python Verify.py 已完成，退出码 0，JiangAn smoke test passed。RIVER PARTIAL TEST PASS 覆盖两种取消、分拣 3/5、码头 1/3，现金 60→108→212，时间 7→9→13。RIVER LIFE TEST PASS 覆盖营业额 248、配件 60、工具 180、净额 8 及存档恢复。八张新截图通过检查，已目视核对 Market.png。仍为内部输入，尚未模拟实际键鼠。VerifyPackage.py 可传入候选独立版目录，指定目录时增加部分结算断言。

下一步以 UE 输入层模拟按键验证接委托、走路、落货和交差；完善 NPC 日程、订单差异和独立候选打包。后续若新增赠品、损耗或折扣进货，改为存储实际支出并做 JA3 迁移。

## 2026-12-22 12:44 北京时间 · 忙时短工与输入回归

本机无冲突构建。新增六位街坊的一小时忙时工作，按 F 再选 3，每份工作有独立时段、工资、体力和饱腹效果。交情和天气改变工资，复用当天互动与 JA3 存档。街头招工标记、鼠标悬停反馈、试玩说明已更新。Life 测试覆盖六处时段边界、防重复接班及零饱腹端面恢复。

python Verify.py 返回 0，九张截图生成，目视核对 Shift.png。新增 KeyTest.cpp 通过 UE PlayerController 输入事件走完整个第一章，按 J 和 1 接单，按表盘位置用空格落货，交差后长按 A 走到面馆，F 和 3 接午班。RIVER INPUT TEST PASS story=3 cash=226 hour=12 X=458.4 panel=0。覆盖 UE 输入路由，未测试物理键鼠及系统窗口焦点。Win64 编译、复用 cooked 内容打包到 work/Win64Shift、python VerifyPackage.py ../../work/Win64Shift 全通过。独立候选版复制到 outputs/Win64-1222-1244，去除测试 Saved。原 Win64 与 ZIP 保留。下轮以此为基线，优先改善连续步态和街景动态、深化顾客订单和经营选择，加入鼠标交互验证。请避免为每轮建立冗余副本，仅在里程碑保留稳定版。

## 2026-12-22 14:57 北京时间 · 顾客工单与精修诊断

无并发构建。新增三种出摊选择，普通交车、精修诊断和街坊价。顾客与故障由营业进度、时段、工具决定。精修增加工具与交情奖励，街坊折扣可提升交情和心情。先对副本试结算，拒绝超时或体力不足订单不会消耗库存或推进委托。面馆新增动态蒸汽，人物接地阴影随步态伸缩。试玩说明已更新。

本机 python Verify.py 退出 0，11 张截图，已目视检查 Order.png。UE PlayerController 模拟左键配合离屏虚拟坐标点击出摊、精修和链条检查，RIVER ORDER TEST PASS cash=225 profit=165 stock=3 panel=0。Life 测试覆盖全部选项、错误诊断和拒单回滚。键盘剧情、部分工资、存读档复测通过。鼠标坐标是测试注入，未验证实体指针与窗口缩放。

保留 12:44 的 Win64 候选版，本轮仅更新 UE 工程。下轮优先改进步态脚底打滑和转身、接单后街坊反馈、经营账单历史；下一次打包时在 VerifyPackage.py 候选目录分支加入 RIVER ORDER TEST PASS 和两张新截图断言，保留旧版本兼容性。

## 2026-12-22 16:44 北京时间 · 经营明细与顾客回访

本机无并发构建。新增 B → H 最近五笔流水，只读查看交车、进货和工具升级，近三天有记录的顾客会评价维修结果。JA4 保存流水并兼容 JA1–3，旧版不能读新存档。调整移动时脚步相位、轻微起伏和转身重置，步态仍需动态目测。初次编译发现重复插入的加载逻辑，修正后编译通过。

python Verify.py 返回 0，12 张离屏截图，目视检查 Receipts.png。输入回归验证精修 165 元、进货 -60 元、流水页按 1 不误购。逻辑测试覆盖五笔截断、JA3 升级、非法顾客编号拒绝及恢复。Win64 独立候选 work/Win64History 编译打包成功，python VerifyPackage.py ../../work/Win64History --history 通过。outputs/JiangAn-Win64-1222-1644.zip 含说明与运行文件，不含 Saved，44 个文件 CRC 校验通过，原版未改。

下一步关注异常存档保护与备份、完善首次开局引导，步态可按时序采样帧检查。暂不重复输出大压缩包，保留重要里程碑。后续候选用 --history 启用全部断言。

## 2026-12-22 18:52 北京时间 · 存档恢复与首次引导

检查无正在运行的 UE 或编译进程。统一 Commit，写入前轮换可读主档为 .bak，先验证草稿再替换临时文件和主档。主档缺失或无法解析时尝试 .tmp、.bak，损坏主档在替换前另存 .unreadable-唯一编号。持续显示保存失败提示。新增开局指南、街道 F1 和按钮入口，可跳转委托或退出自由探索。更新试玩说明。

python Verify.py 退出 0，13 张离屏截图，通过 RIVER RECOVERY TEST PASS 与 RIVER GUIDE TEST PASS。独立随机测试目录验证首次保存、主档损坏回退、临时进度优先、恢复后备份未覆盖、全部损坏时不改内存进度。UE 输入测试从空档进指南，接下第一单并用 F1 重开、Q 退出，未扣钱和时间。已目视核对 Guide.png，未实测物理断电或磁盘耗尽。本轮只更新编辑器项目，保留已发布压缩包。VerifyPackage.py 候选目录 --guide 已包含 --history 和本轮测试断言。

下一轮建议完善夜班装车或派单的互动玩法，强化不同工种差异，优化低体力时的引导，下一里程碑重新打包测试。不要在真实存档做故障模拟。

## 2026-12-22 19:14 北京时间 · 夜班装车与独立夜景

本轮按用户要求立即开发，保留两小时本机任务。新增夜班版独立目录 outputs/Win64-Night 和可移植压缩包 outputs/JiangAn-Win64-Night.zip（44 项，377187860 字节，CRC 验证通过，排除 Saved）。旧版本未覆盖，未迁移任何旧存档。新增 Content/Street/Night.png、Yard.png，19 点切换夜景，改用透明蒸汽；快递站 17–20 点按 2，分两侧各装三箱，退格撤回、空格确认，底薪加 0/8/18/30 元。VanLoad.cpp 与 NightShift.cpp 管理货单、满仓、撤回与显式发车。低状态提示 R 自动走向合适的恢复点。StreetAudio.cpp 合成装箱、撤回、匹配和发薪短音，M 切换本次游戏音效。

本机 python Verify.py 及 python VerifyPackage.py ../Win64-Night --night 均通过，包含 17 张截图、360 个时段货单求解、撤销、取消、奖金、重复发车、临时档及备份恢复，独立版日志无 Error。模拟输入从 19:00 到 22:00，基础 75 加 30，总现金 165，R 导航不扣钱。夜景及装车截图已目视核对，修复早期蒸汽过亮。音效只校验样本数据，测试开关 -nosound 未实听，实体键鼠与其他机器未验证。保留 JA4 格式。下轮优先完善街头派单与更多街区玩法，结合真实订单与街坊交情。继续用 --night 测试新候选，避免每轮都做压缩包。

## 2026-12-22 19:40 北京时间 · 南桥集市与街头派单

本轮按用户要求立即继续。新增 outputs/Win64-Market/JiangAn.exe、outputs/JiangAn-Win64-Market.zip（383922232 字节，44 项）与试玩说明。保留所有上一版目录和存档，未自动导入存档，数据仍为 JA4。工程内 MarketRun.png 与 MarketLights.png 是本轮独立版截图。原有每两小时的本地任务不变。

G 或右侧按钮在江湾街与南桥集市间往返，四个地点共八项行动。兰姨的交情影响早餐价，旧渡口六章后解锁检票，陈伯的交情影响工资。19 点更换灯火，两个街区共用人物行走、天气和状态栏。南桥集市由 Market.cpp、Market.h、MarketHUD.cpp 和两张 Content/Street/Market 开头的场景图组成。自由逛街不耗时，选行动才计时。重启后从劳务市场接续，进行中的跑腿和位置不保存。

劳务市场 07 至 18 点按 2 接三单。按路程与投递行为计时，站立不扣时间，120 分钟截止。错投加 5 分钟，每单用 8 分钟，全部送到奖 10 元，105 分内零错投改奖 18 元并加许师傅交情。超时按送达数每单 9 元，结算推进两小时。中途 Q 取消不扣状态。完工后显示用时、错投、许师傅的评价及总收入。

验证通过。UE 5.9 编辑器 python Verify.py，Win64 Development 独立包 python VerifyPackage.py ../Win64-Market --market，ZIP 完整解压的独立临时副本另加 --16x10。两份独立版分别为 1280×720 和 1440×900，每次核对 21 张新截图，均无 Error 日志。压缩包 CRC 通过，排除 Saved。模拟按键消费、往返、接单和取消，模拟点击店名并按单号交付，8 点至 10 点现金 55 到 105、许师傅交情 1，72 分钟送达。覆盖 30 天各 12 个开工时段共 360 组路线、压线交单、错投、超时、拒接、重复结算和剧情检票。16∶10 使用等比显示、上下留黑。测试为本机离屏模拟输入，音效未实听，未验证其他机器。

南桥场景美术提示词整理。横向正视的中国江畔街市，千禧年代旧街，温暖写实的手绘笔触，地面有薄薄的雨后倒影。从左到右依次为蒸笼早点铺、果蔬摊、褪色招牌的旧书店、渡口售票窗。最右侧露出水面、船和石桥。横向连续的人行道供角色行走，前景不要遮挡。入夜版本保持建筑与店门位置，改为深蓝天色、暖灯泡、灯笼与倒影。

下轮可扩展南桥街坊委托、跑腿后的角色回访和修车摊进货选择。先以 --market 回归，保留 --night 验证旧包。无需修改旧存档或覆盖旧版。

## 2026-12-22 20:10 北京时间 · 流动书车

接续南桥版开发，保持定时任务。最新启动程序为 outputs/Win64-Books/JiangAn.exe。便携包 outputs/JiangAn-Win64-Books.zip 单独发布，保留以前所有版本。未读取或迁移玩家存档。工程内的 书车美术提示词.md 记录本轮内置图像工具生成的 Content/Street/BookCart.png 四格图集。旧书店门前的书车使用 UE Canvas 绘制，车篷随风摆动，书架夜间亮灯。

开局按 Q、G、F 找方嫂，沿着金色引导去果蔬摊和旧书店。BookCart.cpp、BookHUD.cpp、MarketHUD.cpp 实现三章、打工或代班、街坊读者回访，以及每天一次的荐书和合购。亲自工作正常领薪，可在接单后退出直接做对应工作，代班则扣 16 元，不耗时间。完成三章手艺加 1。出车 2 小时，三名读者，收入 24–60 元。合购三件 27 元，八件 52–64 元。每亲自帮忙一次八件装便宜 4 元。回江湾街用 B、H 查看账本和合购记录。

JA5 在旧流水后新增 BookStep、BookHelp、BookDay、Recommended、GroupDay、PartsPaid。旧档按实际消耗与库存逆推旧版固定单价进货成本，JA5 起按付款累计，不混入书车工钱。JA1 至 JA4 仍可读取，JA5 不向旧程序回写。进度自动保存，荐书第三位客人结算前按 Q 放弃无消耗。保留旧版备份和临时文件恢复逻辑。

测试覆盖 8 种代班与自助组合、跨日交差、365 天荐书及答错保底、重复支付拦截、读者回访存档、合购与维修营业额核对，以及从 JA4 迁移成本与拒绝异常 JA5 状态。输入回归使用独立测试数据，初始手艺 4、现金 640，亲自帮忙两次、代班一次后余额 696，荐书三本全对升至 756，开摊后按 56 元合购 8 件，结余 100 元，库存 14，利润 -56 元，营业额 0 元。实际新游戏仍是现金 60 元、手艺 0。

已验证 python Verify.py、python VerifyPackage.py ../Win64-Books --books 和 ZIP 全新解压副本 --books --16x10，1280×720 及 1440×900，均检查 31 张截图生成情况，已目视核对关键画面。压缩包 44 项，386937236 字节，CRC 通过，无 Saved。两次独立运行无 Error 日志。仅本机离屏模拟键鼠，未实听音效、未在其他机器验证。下一轮考虑让经营出现每周需求变化和自主路线选择，并设计更多可持续街坊事件。旧版测试参数仍保留，后续以 --books 为基础回归。

## 2026-12-23 00:15 北京时间 · 默认三维街区版

用户已指定四向三维沙盒、人物和场景独立建模、可采用三渲二。后续以三维版为主。江湾街与南桥集市都已切换为可环绕镜头的三维街道。WASD 四向和斜向移动，Shift 跑步，Z/C 转镜头，滚轮缩放，Home 复位，左键点击地面，Tab 地图选店，T 去委托人。保留 JA5 经济、剧情、打工与经营，独立目录没有搬动旧存档。-Classic 可启动旧版。

TownStage.cpp、TownHUD.cpp、River.cpp 实现三维投影、跟随、遮挡隐藏、避障、对话和输入。ArtSource/ModelWorkshop.py 制作 39 个网格共 152686 个三角形，含 7 个主角部件、10 位街坊和 8 座店铺。运行时从 Content/Street/Canal.jam 读取，结合 Content/Ink/M_Gouache.uasset 显示。ArtSource/CanalModels.glb 为独立静态陈列，已校验文件结构、节点、顶点和法线。详细流程见 ArtSource/README.md。

交付 ../Win64-3D/JiangAn.exe 和 ../JiangAn-Win64-3D.zip。压缩包 44 项共 387836808 字节，CRC 通过，无 Saved。python VerifyTown.py 与 python VerifyTown.py ../Win64-3D 通过。全新解压后先用 VerifyPackage.py 加 --books 参数测试旧版，再以 VerifyTown.py 加 --tall 参数验证三维版。三维覆盖 1280×720 与 1440×900，54 条路径、四向移动、交谈、集市切换、地图导航和三单派送均通过。测试在游戏内耗时 85 分钟，现金由 60 增至 110。后续须同时执行两套回归，原 VerifyPackage.py 单独运行只检查旧版。

本机离屏模拟输入，未实听声音或跨机测试。当前为风格化低多边形外景，没有开放室内，工作和经营仍是平面界面。后续优先增加街坊日程、室内空间和三维作业交互，并保持导航与存档兼容。

## 2026-12-23 00:33 北京时间 · 江湾日常室内工作版

用户明确取消三渲二。后续保持普通三维受光，继续以 Content/Street 下的原图为人物、场景参考。主角和江湾六位街坊从 Hero.png、Neighbors.png 对照轮廓和采样色彩，另四人由同一套结构独立设计。背部、衣褶、肢体和原图不可见的部分按比例补建。人物面部尚简化，未做照片级材质和绑定蒙皮。默认材质为 M_Riverside。ArtSource/Residents.py、Rooms.py 和 ModelWorkshop.py 生成 103 个网格共 244669 个三角面。Traveler.glb 主角 7 个部件共 15175 个面，CanalModels.glb 整套场景。python VerifyModels.py 已检查 GLB 与游戏网格一致性。

TownStage.cpp 驱动十位街坊的分时路线、让行、手势、摆腿和朝向，随时间、天气改变目的地。江湾可在路上按 F 交谈，Tab 地图绿点显示实时位置。时间跟随玩家行动推进，只模拟当前街区。进入建筑时切换至固定镜头的独立室内，安排店主到场，离开后恢复门前位置和视角。门外仍保留快捷操作。当前开放劳务市场的货仓、快递站、面馆。

RoomHUD.cpp 实现 E 进门、Q 返回、1 开工、F 抱起与放下，码头三件每件首投正确奖 8 元，快递五件每件奖 4 元。错投须重放，取消不扣时间和体力。FLife::Apply 统一处理结算和旧渡口委托。JA5 格式未变。餐馆可走到出餐台点餐，室内左键直线步行，遇障碍由方向键接管。后续可以强化衣服、面部和手部结构，为不同职业加入真正的工位动作，补室内寻路和跨场景行程。夜班装车、经营及对话仍有二维界面。

新的独立版是 ../Win64-Indoor/JiangAn.exe，压缩包 ../JiangAn-Win64-Indoor.zip 含 44 项、388459517 字节，CRC 通过且无 Saved。保留旧目录和旧存档。python VerifyTown.py ../Win64-Indoor 已通过，测试路径覆盖 54 条路段、5 种日程、NPC 移动、派单后现金 110、货位错投并取消不扣款、搬货 230、分拣 286、用餐后 278 元。截图 Indoor-OnShift、Indoor-Noodles、Indoor-Newcomer、Indoor-Quay、Indoor-Sorting 均来自打包程序。本机离屏模拟输入，未试听声音或跨机器验证。
最终复测完成。UE 5.9 编辑器版 1280×720、独立版 1280×720、ZIP 临时全新解压副本 1440×900 均通过 VerifyTown.py，检查 16 张截图。全新副本另通过 VerifyPackage.py --books 旧版回归，未生成 JiangAn.dat。ZIP SHA256 为 4DA0B39D6543A14A811C1FDE1A96FD7702FFE0479B6A2D5E866871038942C3C4。

## 2026-12-23 00:57 北京时间 · 修车与客房版

本轮以人物写实度为优先。继续使用原图 Content/Street/Hero.png，保留原文件。ArtSource/Traveler.py 重建主角为单网格 17 关节双骨骼加权蒙皮，29927 顶点、57382 三角面，数据在 Content/Street/Traveler.jsk。TravelerSkin.cpp 实现 CPU 蒙皮、落脚调整、呼吸、负重、弯腰、手掌工具跟随等。MakeTraveler.py 生成 UE 受光材质 M_Traveler，原图投影到面部、背包、夹克、牛仔裤与鞋，按顶点控制粗糙度。V 开关街头近景，Z/C 环绕。单张图的背面和另一侧脸需要补建，近景仍可见部分贴图拉伸、头发和领口简化，手部未做精确 IK 接触。衣服随骨骼变形，未模拟布料动力学。NPC 保持原分件结构。

ArtSource/RigExport.py 从 Traveler.jsk 导出蒙皮和 Idle、Walk、Run、Carry 四段原地预览动画。Traveler.glb 和 CanalModels.glb 均嵌入原图，后者含 106 个网格共 306827 个三角面。VerifyModels.py 与 VerifyRig.py 已通过，核对二进制数据、法线、权重、图像内容、逆绑定矩阵和 33 帧循环动画。更改后先重建模型和两份 GLB，再跑模型验证、编辑器、打包和 ZIP 新解压复测。具体命令见 ArtSource/README.md。

ServiceHUD.cpp、Rooms.py、TownStage.cpp 新增两个固定视角可进入的室内。江湾街现在共开放五处室内。修车铺取工具、长按 F 固定轮轴、到打气筒处长按 F 并在绿区松开。调用 Life.Apply，按学徒或独立补胎结算，首次打气达标加 7 元。旅社整理三张床，逐次取布草并长按 F 换床单，2 小时赚 32 元或 37 元，面板 2 可付费住宿。空闲按 Q 离开，工作中按 Q 取消。门外保留原有经营和快捷选项。保存仍为 JA5，游戏放在新目录，不自动搬动用户旧进度。新测试从独立的 60 元角色开始，过早松手无收入，再试成功 85 元、手艺 1，三床完成后 117 元，取消后返街保持不变。后续可继续加强主角表情、NPC 体型和材质、手部抓握及室内动态客人。
独立版 ../Win64-Workshop/JiangAn.exe 验证通过。../JiangAn-Win64-Workshop.zip 为 389109791 字节，共 44 项，CRC 正常，无 Saved。SHA256 为 6790C6DE3A05A6C2997D7BE8142165C74D8787792DFA5240493DBCE5DDAB7E30。打包后以 1280×720 完成三维回归，全新解压副本先以 1280×720 完成旧版 --books 回归，再以 1440×900 完成三维回归。16:10 副本没有 Error 日志或测试存档。22 个截图文件均已检查生成时间和尺寸，目视核对了关键画面。测试为本机模拟输入、离屏静音运行，未跨机验证。

## 2026-12-23 05:57 北京时间 · 街坊送修与南桥旧书店

本轮接续 01:45 的开发，05:50 重核北京时间与构建状态后补完书店。原工程与原先 Windows 版本保留。未改变 JA5 存档格式。

- ArtSource/Residents.py 细化十位街坊的面部、领口、袖口、鬓发等分件。按 Neighbors.png 中六人的造型重做斗笠和渔网、碎花、肩巾、口袋笔、扳手、帽带与马尾。主角仍是 17 关节的原图投影蒙皮，打气时增加双臂平面逆运动学，让手腕跟随压杆。NPC 仍按分件旋转，细节取自单幅参考图，未做到多角度写实还原。手指未独立绑定，装订与换件动作仍可能与工具有间隙。
- 修车铺内按 2 可接街坊送修，六名顾客中一人走进店里，听症状、判断故障、报价、取件、检修、交车。三种操作为打气试压、两次试刹、依次拼四段车链。增加后轮、曲柄、四段链、刹车线。开摊前能跟班学手艺，之后按常规、精修、街坊价接入同一套配件、销售、利润、交情与流水。完成才提交，取消不收费。顾客代表当班整批订单。
- 南桥旧书店是第六处可进室内。非派单时在门口按 E，按 1 整理三本书，T 自动到长桌和压书机，F 拿放，Z/C 校正金色书脊，按 F 压平，1/2/3 选散文、史地、诗集书架并按 F 上架。每册首次全部正确多 4 元。原有书车委托能同步推进，按 2 读书，按 Q 取消或返回南桥。保留门外快捷操作。
- python Verify.py、python VerifyTown.py 编辑器 1280×720 通过。修车 4212 个经营组合中 2520 个可结算，其余核对拒单不扣费。初测发现预期按低价算，实际默认中价，核对 FLife 后修正测试。三个独立场景起始均为 60 元，精修链条后 225 元、剩 3 件，取消下单无扣款，雨天街坊价修刹车后 136 元，打气跟班后 92 元。书店测试含拿书后取消、一次故意压错、装订三册、领取 42 元、书车委托从 7 到 8、读书和返回正确街区。
- 目视核对书店截图后，缩窄招牌，调整灯笼位置和压书机手柄颜色。重新生成 Canal.jam 与 CanalModels.glb，python VerifyModels.py 和 python VerifyRig.py 通过。全景 117 个网格、383516 个三角面，原主角 GLB 保留。复用原已烘焙的 UE 材质，重新编译 Win64，新的模型数据由 Street 目录随包重新暂存。

06:02 完成独立版与 ZIP 验收。可直接启动 ../Win64-Counter/JiangAn.exe，随包有试玩说明.txt。压缩包 ../JiangAn-Win64-Counter.zip 共 44 项、389631365 字节，SHA256 为 15B6C42A8F609427C32994DF12A76184566C0562E39AB9DEBFF4A0565CFD877B。原有目录与用户存档未迁移。独立版 1280×720 三维回归通过。全新临时目录解压后先执行 1280×720 的 VerifyPackage.py --books --counter，再执行 1440×900 的 VerifyTown.py --tall，均通过。每次三维回归核对 33 张截图的生成时间和尺寸、26 条 PASS 与 3D READY。压缩包 CRC 正常，不含 Saved，测试副本未生成 JiangAn.dat，三维日志无 Error。关键画面见 Counter-Bookshop.png、Counter-BindPress.png、Counter-Intake.png、Counter-Drive.png、Counter-PaidRepair.png 和 Counter-Tailor.png。仅本机离屏静音模拟输入，未试听声音或跨机验证。

新增 ReleaseWindows.py，后续可用 python ReleaseWindows.py 新英文版本名 做全流程构建测试。仅 C++ 或 Street 资源变化时可加 --skip-cook，变更材质、地图后应重烘焙。本次在已完成 UE 编译与归档后使用 python ReleaseWindows.py Counter --verified-build 复测生成 ZIP。下轮先看 Counter-Tailor.png，优先修正主角下颌、颈部和衣领接缝、头发与面部拉伸问题，完善抓握旧书时双手对齐，继续加室内客流与日程互动。保留已通过的 Counter 版本，使用新目录。

## 2026-12-23 07:11 北京时间 · 江湾书友会

本轮 06:56 核对北京时间、上轮记录与构建状态。首要改动是主角头部和手部。ArtSource/Traveler.py 按原 Hero.png 调整下颌、颈部、鬓角、发束、立体虹膜、眼睑、眉弓、嘴角和夹克领。初版正脸眉间出现原图投影暗线，第二版眼周有横向拉伸，后续改为面部网格逐点取色、分开绘制五官。原图保持不变。主角 48388 顶点、91548 三角面，仍为 17 关节。全景 GLB 保留 117 个网格，共 417682 个三角面。
Traveler.jmt 记录 Blink、Smile、Grasp.L、Grasp.R 的顶点位移。与 Traveler.jsk 一起重新生成，导出至两份 GLB。四个预览片段都增加形态键权重轨道。VerifyModels.py 校验游戏与导出文件逐顶点位移、目标关节、索引和四元数，VerifyRig.py 校验各片段时间与循环。UE 运行时在原蒙皮之后叠加骨骼空间位移，待机眨眼，遇到熟人或完成工作微笑。街上按 V，滚轮缩放，M 微笑，Z/C 环绕。没有独立指骨，面部形变仍简化，未实现动态布料。
新增三维店内荐书。完成南桥三章书车委托后，在旧书店按 E 进店，再按 3。根据读者口述需求按 1、2、3 自动找书，F 取书，R 放回重选，T 走到读者身旁，F 递书。六位街坊轮流进店，三人一班，和门外荐书共用每日机会、交情、读后感及结算逻辑。书的位置、朝向和宽度跟随左右掌心，递书后由读者接过并带出门。取消不扣费。首次 3D 回归通过后，按截图修正了接待时的朝向与读者手中的书，增加交接检查。JA5 存档格式不变。
07:20 本轮最终验收完成。python Verify.py 通过。python ReleaseWindows.py Readers --skip-cook 完成模型、骨骼检查，编辑器版回归，Windows 编译、打包、独立程序回归与全新解压副本复测。1280×720 编辑器版及独立程序、1440×900 解压副本均通过 VerifyTown.py，含 30 项 PASS、3D READY 与 38 张截图。独立版和解压副本各通过 VerifyPortrait.py 五张近景，解压副本另通过 VerifyPackage.py --books --counter。测试角色从 60 元开始，取书后撤销未扣时间与名额，重开后故意荐错一本，三位读者中两人增加交情、可收到读后感。测试终值 108 元、9 点，未重复结算。已核对三次手掌间距、交接道具可见和出店清场。全新解压副本的三维日志无 Error，未生成游戏进度。测试均为本机固定时间步、离屏静音模拟输入，未跨机器测试。

独立版 ../Win64-Readers/JiangAn.exe 和说明已就绪。../JiangAn-Win64-Readers.zip 共 44 项、390025688 字节，CRC 正常，无 Saved，SHA256 复核为 218308F35F3C9DF7477D8AB041F825564682646BCECABED0FA2237CD078CEF7F。保留旧版本。预览见 Readers-ThreeQuarter.png、Readers-Blink.png、Readers-Wish.png、Readers-InTransit.png、Readers-BookExchange.png。主角额头和鼻梁的投影条纹已消除，近景眼周过渡与发束仍偏硬，脸部细节比参考图更平滑。店内允许上一位读者离场时先看下一位的需求，三种封面是书架槽位的示意模型。下轮建议提高眼睑、唇线和发际线的自然程度，增加街坊主动进店、用餐和休息的日程，优先把南桥早点铺接入可进入的室内与三维备餐，保留手动打工与门外快捷行动。继续用新版本名打包，勿覆盖 Readers。

## 2026-12-23 08:17 北京时间 · 南桥早市

08:01 读取本机时间、构建进程和上轮记录后开始。新版本使用 Breakfast，保留 Readers 和此前所有构建。使用 D:\ue\UE_5.9。主角按原 Hero.png 的侧脸调整眉弓、眼窝、鼻翼、唇形、下颌和后颈色差，眼睑和上下唇沿头模曲面收边，肩带改为有包边和缝线的扁截面并从原图取材质。没有修改原图。17 关节、56,094 顶点、106,084 个三角面。重新生成 Traveler.jsk、Traveler.jmt、Traveler.glb、Canal.jam 和 CanalModels.glb，全景共 122 个网格，460,330 个三角面。VerifyModels.py 和 VerifyRig.py 通过。首轮 VerifyPortrait.py 的近景确认原先眼睛周围的凸圈已消失，随后按侧面图修正颈后黑斑和肩带，最终效果以独立包截图为准。

增加第七处可进入的室内。南桥早点铺门前按 E，方嫂在柜台后。右桌依次接待三位客人，左桌有街坊自行进门、入座、用餐和离开。煮制时右肩、肘、腕和手指联动，主角向锅里看，汤勺两端跟随手和汤面。馄饨入锅、热气、端盘、放盘和坐姿用餐都有运行时动作。按 1 帮厨或 2 自营，T 在四处工位间移动，选馅、控制火力、加料、上菜。按 3 吃早餐。整班完成后共用 VisitMarket 的状态和委托推进逻辑，帮厨赚 38 至 50 元、自营净赚 21 至 63 元。未结算直接退出不扣费，JA5 存档布局不变。门外快捷行动仍保留。

首次编译遇到 UnrealHeaderTool 不能解析嵌套结构体后连写数组，拆为两个声明已解决。首轮 VerifyTown.py 1280×720 通过，为早点铺增加 4 项 PASS 和 6 张实机截图。检查画面后加大顾客需求、操作指引等字样，修复离店时街坊上身角度残留，增加托盘从手到餐桌的过渡、离开汤锅时降温及结算前余额、时间和体力变化的边界检查。08:17 启动 python ReleaseWindows.py Breakfast --skip-cook，复用未改变的烘焙地图和材质，重新编译游戏、暂存 Street 数据和打包。

08:27 本轮验收完成。可运行 ../Win64-Breakfast/JiangAn.exe，随包有试玩说明.txt。../JiangAn-Win64-Breakfast.zip 共 44 项，390306642 字节，CRC 正常、不含 Saved，独立复核 SHA256 为 6F1B48E87773BD22F01C7D28034A5300B10820BC391D11D72ABC74F48E36A7BD。ReleaseWindows.py 中 python Verify.py 通过，Win64 编译与打包成功。编辑器及独立版 1280×720、临时目录全新解压版 1440×900 的 VerifyTown.py 各跑到 16115 帧，各记录 3D READY、34 项 PASS、44 张截图，三个三维日志均无 Error。独立程序和解压版各通过五张 VerifyPortrait.py 近景，解压版另外通过 VerifyPackage.py --books --counter，测试未写入人物存档。日志见 ../../work/BreakfastRelease.log 和 ../../work/Breakfast16x10.log。

早餐逻辑测了 2 种模式 × 8 种失误组合 × 6 个日期 × 3 档时间步，共 288 组，另测接单资金不足、过时和最后一碗提交前状态变化。离屏模拟键盘在汤锅过热后取消帮厨，时间和现金未变。再选自营，故意选错一次，三碗中两碗一次做对，收入 73 元减去 24 元料钱，现金 60 到 109 元，早上 7 点到 9 点，书车委托 1 到 2。再吃一份早餐后 104 元、10 点，返回南桥原门口。核对了两桌同时入座、三次托盘握距和右桌换客。画面见 Breakfast-ThreeQuarter.png、Breakfast-SideView.png、Breakfast-Kitchen.png、Breakfast-Tray.png、Breakfast-FirstBowl.png 和 Breakfast-BreakfastPaid.png。

目前主角颈后黑斑消失，侧脸后颈还有色差，头发和肩带转角略硬，皮肤和夹克褶皱比原画平滑。仍是单幅侧面图辅助人工参数建模，未达到写实复刻。街坊分件动作和就座路线按室内时序模拟，尚未完整关联街区的日程，客人吃饭时手没有握住餐具。仅本机离屏静音测试，未验证跨机及声效。下轮建议对照 Hero.png 细化发际线、后颈及袖口布纹，完善放盘、包馄饨和就餐手部动作。随后可在南桥果蔬摊增加进货、分级称重与保鲜损耗，使邻居用餐和采购与街道日程相连。请用新版本名独立打包，保留 Breakfast。

## 2026-12-23 10:58 北京时间 · 南桥鲜果开发中

08:54 开始本轮，10:57 恢复时先核对北京时间、上轮记录及构建进程。已新增南桥第八处可进入的室内阿青果蔬行、三单水果挑选称重、帮工和自营、天气与时段损耗、回街抱果箱及回访。主角细化后颈、下颌、短发和袖口，挑选和搬运增加动作。原图未改。已重建 Traveler.jsk、Traveler.jmt、Canal.jam 及两份 GLB，主角 60256 顶点、113768 三角面，全景 130 个网格、504066 三角面。VerifyModels.py 和 VerifyRig.py 通过。修正两处 C4458 后首轮编辑器通过 1056 组交易组合，三次交货、结账和出店可跑通。两项回归标记未通过，逐张检查 Heavy 和 Light 截图后确认重量与秤杆实际倾向正确，测试把 UE Roll 正负和世界高度的方向混淆。已改为直接验证两秤盘高度差，并修正空盘有砝码时的倾向和角色对右盘的遮挡。复测和新打包使用 Orchard，务必等候 ../../work/OrchardRelease.log 完成，保留 Breakfast。

### 2026-12-23 11:10 北京时间 · Orchard 验收完毕

独立程序 ../Win64-Orchard/JiangAn.exe，随包有试玩说明.txt。../JiangAn-Win64-Orchard.zip 共 44 项、390582232 字节，复核 SHA256 为 9641FCC44AE0F73730E0B78CD4FDD0F8EC76FDA41BD47A324BF8574188B0F3FC。旧版和玩家存档保留。python ReleaseWindows.py Orchard --skip-cook 返回 0，复用未改变的已烘焙地图和 UE 材质，重新编译代码、打包 Street 数据。VerifyModels.py、VerifyRig.py、python Verify.py、Win64 构建和归档通过。编辑器和独立程序各通过 1280×720 的 VerifyTown.py，全新临时目录解压后再通过 1440×900 的同一测试。每次 18950 帧、40 项 PASS、3D READY、54 张新截图尺寸和时间校验，三个三维日志均无 Error。独立版和解压版各通过 VerifyPortrait.py 五张人物近景，解压后还通过 VerifyPackage.py --books --counter。ZIP CRC 正常，不含 Saved，回归未写入人物存档。日志见 ../../work/OrchardRelease.log 和 ../../work/Orchard16x10.log。

实测在南桥果蔬摊按 E 进店，1 帮工、2 自营、3 吃蜜橘。T 走向当前工位，1/2/3 挑选大小，R 撤回，F 上秤，1 换小、3 换大，平衡后 F 封箱、T 走到顾客旁、F 交货。覆盖 6 天 × 11 个起始小时 × 2 种经营模式 × 8 种不同的称重失误组合，共 1056 组。核对晚间或资金不足拒单、最后一步条件变化、上限和重复提交。模拟键盘检查超重 120 克后取消，状态不变；改自营后第一单缺 240 克，换大四次，后两单一次称准。结算 108 元扣 36 元，现金 60 到 132 元，时间 7 到 9 点，阿青书车任务 4 到 5，吴姐和陈伯各增加 1 点交情。吃蜜橘后现金 123 元。G 回街核对三位顾客手持之前的果箱，F 与吴姐交谈得到蜜橘反馈，至 12 点回访结束、收益和交情未重复增加。最近一班的回访保留三个游戏小时，仅当前会话有效。长期数值仍走 JA5 存档。

截图见 Orchard-ThreeQuarter.png、Orchard-SideView.png、Orchard-Heavy.png、Orchard-BalancedFruit.png、Orchard-FruitCarry.png、Orchard-FruitExchange.png、Orchard-Groceries.png 和 Orchard-FruitTalk.png。目视确认主角后颈接缝较前版缓和，17 关节，7206 个混合权重顶点。发束、皮肤及外套仍有明显简化，未达到写实还原。街坊仍靠分件动画，举箱和放箱可能有手指间隙，回街先恢复原有位置再抱箱往住处走。未验证异机与音频。下一轮优先改进街坊的头脸、肘腕和抓握，给主角增加包馄饨的双手动作，把用餐、采购与天气和店铺营业时间连起来。可拓展南桥渡口候船厅、售票与三维装船，保留已有六章复航条件。用新目录打包，不覆盖 Orchard。

## 2026-12-23 12:00 北京时间 · 江湾一号开发中

先核对北京时间、上轮记录和编译进程。本轮新增第九处可进入的场地南桥渡口。ArtSource/Pier.py 生成临水候船区、活动舱门、行李箱、江湾一号渡船和吃馄饨用的小勺。Residents.py 将十位街坊的头部、双肘和双腕拆成独立活动部件，增加面部轮廓、耳廓、发束、虹膜、手指和衣袖细节。重新生成 Canal.jam 和 CanalModels.glb。全景共 185 个网格，563426 个三角面。VerifyModels.py 新增逐人核对头、肘、腕的 GLB 父子层级和关节原点。模型和 VerifyRig.py 校验均已通过。主角继续使用 17 关节蒙皮，新增捏馄饨、伸腕和头颈注视。街坊转头、挥手、抱箱、收书和用餐使用新增关节。检查站允许新档直接练习，正式跟班、承包沿用已完成旧渡口六章才开放的限制。

首轮编辑器测试日志 ../../work/PierTown.log。准备使用 python ReleaseWindows.py Ferry --skip-cook 复编及重新归档。保留前版 Orchard。若接手时看到构建正在运行，请查看 ../../work/FerryRelease.log 并等待其完成。

### 2026-12-23 12:29 北京时间 · Ferry 验收完毕

本轮可运行 ../Win64-Ferry/JiangAn.exe，压缩包 ../JiangAn-Win64-Ferry.zip 共 44 项，391002858 字节，复核 SHA256 为 F091270850C0F417D666445C4380C151EDFE5FCE3AEE88831214EC80ADAD157E。完整解压后双击 JiangAn.exe。包内含试玩说明.txt，CRC 正常，未包含 Saved。既有版本和存档均保留。此前“开发中”记录中的 185 个网格是初稿，最终把挡住旅客的高位舱牌换成随三扇舱门分别转动的牌子，下移船名避免被标题栏盖住。重新导出 187 个网格，563262 个三角面。把长距离递箱改到闸门附近才接手，增加坐下、放箱和头颈注视。注视对象和相机变量曾重名引发 C2371，已修正并重新通过编译。主角身体仍沿用 Orchard 版蒙皮。

实测先在未复航的南桥渡口拒绝领薪上工，免费练习核票接箱后取消，不扣费、时间或状态。再用六章完成的测试角色承包一班，三张票对应 13、60、27 座，分别送到西、东、中舱。故意核错一次，检查三次携箱握距、正确舱门开启和相邻舱门保持关闭、前两位旅客上船不提前结算、第三人入座后开船。收入 78 加 28 元奖金再扣 30 元成本，净赚 76 元，现金 60 到 136，时间 7 点到 9 点，体力 76，饱腹 63。按 R 休息后 10 点、体力 92，按 Q 返回原渡口。Crossing.cpp 另测 3 种模式 × 6 天 × 14 个起始小时 × 8 种失误组合共 2016 组，含最后一步复航状态、资金、体力变化及重复提交。十位街坊逐人验证头、肘、腕层级、托举高度和掌距。早餐捏合时掌距实测 13.5 厘米，检查馄饨和用餐勺可见。

python ReleaseWindows.py Ferry --skip-cook 返回 0，含 VerifyModels.py、VerifyRig.py、python Verify.py、Win64 编译与打包，复用未改动的已烘焙材质与地图。编辑器和独立程序各通过 1280×720 的 VerifyTown.py，临时目录全新解压副本通过 1440×900 的同一测试。每次 21775 帧、46 条 PASS、3D READY、61 张新截图尺寸及时间核对，三个三维日志无 Error。独立版和解压副本各通过五张 VerifyPortrait.py 近景，解压副本额外通过 VerifyPackage.py --books --counter，回归未写入人物存档。详见 ../../work/FerryRelease.log、../../work/Ferry16x10.log。关键画面 Ferry-Tickets.png、Ferry-Gangway.png、Ferry-PassengerDeck.png、Ferry-Sail.png、Ferry-FoldDough.png、Ferry-Groceries.png 和 Ferry-BookExchange.png。

本机离屏静音测试，未跨机验证。街坊仍是分件转轴，关节弯曲和勺柄长度有简化，手指与箱体可能轻微穿插。渡船在候船区内演出，尚未开放乘船跨区，也未保存航次中间进度。下轮建议做可乘船抵达的对岸小街和岸上任务，使往返条件与旧渡口剧情一致。人物方面优先完善街坊表情、发型和服装纹理，对照原始图片处理近景差异。保留 Ferry 和当前存档，请使用新的英文版本名。

### 2026-12-23 13:20 北京时间 · Eastbank 构建中

本轮新增东岸茶坊 room10，候船区 B 免费试做、G 复航后花 6 元买往返票直达，选茶、取盘、翻炒、看火候起锅、封罐、兰姨验货、当天回街评价。FTeaShift 独立处理复航、费用、误操作、取消与最终结算。主角按 Hero.png 细化脸、肤色、胡茬、鬓发、肩带、衣料磨损，增加炒茶时肩肘腕、躯干和右掌联动。兰姨的头巾、围裙和笑纹参考 Neighbors.png 重建。两份 GLB 和运行时资源已重导，196 个网格，637534 个三角面，17 关节、4 个形态键、5 段动作。

茶坊单测最初因 Tilt 重名编译失败，改用 HostMotion。独立跳帧跑测试曾误入派单校验，现由 TownTest 在 21776 帧直接分流到 TeaTest。兰姨抬腕不足导致验茶检查失败，调整肩肘与罐体大小，补齐镜头右方墙面和地板。python VerifyTea.py 专项通过后更新头巾及围裙纹理。13:20 开始 python ReleaseWindows.py Eastbank --skip-cook，构建过程记录 ../../work/EastbankRelease.log，勿并行启动另一个 UE 构建。前版 Win64-Ferry 保留。

### 2026-12-23 13:35 北京时间 · Eastbank 已验收

本轮可运行 ../Win64-Eastbank/JiangAn.exe。../JiangAn-Win64-Eastbank.zip 共 44 项、391749568 字节，复核 SHA256 为 BCB0FA049C0B87FEE3581CD940760E997F21A3D3E1C2D21857E0471E364DCAE7。解压后双击 JiangAn.exe，说明在包内试玩说明.txt。原版和存档均保留。体验入口为街上 G 到南桥，Tab 地图点渡口，门前 E，候船区 B 试做，按 1 开始。复航后候船区 G 买往返票，茶坊 2 跟班或 3 自营。1 至 3 选茶盘，F 取茶，T 去铁锅，F 开火，绿区 F 出锅，T 去封罐台，F 交货。Q 取消或返航。

主角蒙皮 80592 顶点、7206 个混合权重顶点、152944 个三角面。用 Hero.png 对照侧脸和四分之三近景调整下颌、鼻端、发际、手臂衣料和肩带，画面见 Eastbank-ThreeQuarter.png、Eastbank-SideView.png、Eastbank-Smile.png。兰姨的头巾和围裙按 Neighbors.png 取色，沿柜台走动，验货时手腕带动茶罐，返回街上当日有不同评价，两罐优品的正式工作增加 1 点交情，最高 5。其余截图见 Eastbank-TeaHouse.png、Eastbank-SpringLeaves.png、Eastbank-Roast.png、Eastbank-TeaTasting.png 和 Eastbank-TeaPaid.png。

TeaShift.cpp 通过 3 模式 × 6 天 × 14 时段 × 16 种失误组合共 4032 组，包括复航状态、钱、体力、错茶、过早出锅、过热重炒、中途状态改变及重复结算。实机模拟输入验证未复航拒绝过江、试做不允许领薪、练习开火提前出锅后取消无扣费，完成六章的测试角色 7 点 60 元出发，付 6 元到岸，8 点自营一炉。春芽一次成功，岩茶故意提前起锅再重试，优品 1 罐，净收入 91+20-28=83 元，10 点现金 137，体力 74，饱腹 65，心情 77。验证托盘跟手、木铲握点、第一罐不提前结算、兰姨抬罐、评价隔日失效，免费返航并返回南桥街面。

python ReleaseWindows.py Eastbank --skip-cook 成功退出，包含 VerifyModels.py、VerifyRig.py、python Verify.py 旧玩法烟测、VerifyTown.py、Win64 编译和打包。未改烘焙地图和材质，新的 Street 数据随包发布。编辑器、独立版 1280×720 和临时目录全新解压副本 1440×900 均通过三维 23967 帧测试，每次 51 条 PASS、3D READY、68 张截图时间尺寸核验，三份三维日志无 Error 和 FAIL。独立版及解压副本通过 VerifyPortrait.py 五张近景，解压副本通过 VerifyPackage.py --books --counter。压缩包 CRC 正常、无 Saved，测试未生成存档。记录 ../../work/EastbankRelease.log 和 ../../work/Eastbank16x10.log。

限制与下一步：本机离屏静音测试，未跨机。渡口与茶坊直接切换场景，暂未开放对岸街面和航行操作。旧存档结构未变，当日茶评、室内位置与中途进度不存盘。人物为单视图推断，仍有发束重叠、面部比例和原图差异，兰姨围裙分块感明显，验货时罐子未开盖，木铲根据手和锅的距离动态缩放。建议下一轮把验货改成开盖、闻茶、封口，改用连续曲面织物并增加街坊表情动画。可将对岸扩成包含货栈和茶坊的可步行街区，加入回程带货及订单记账。继续用新英文版本名，保留 Eastbank。

### 2026-12-23 16:20 北京时间 · Freight 打包中

东岸街与顺风货栈已接入，茶坊空闲时按 H 出门，街上 T 找小满、F 问行情或听老周讲操作，1/2 去门口，E 进店，3 去栈桥，E 上船，或 Q 直接返航。试做从候船区按 B 进入，复航后正式上工从候船区按 G。在货栈按 1/2/3 选择回程批次，靠 WASD、Shift 和 F 控制横梁、卷扬小车、磁吸吊头及两箱货物，按 T 辅助对位。按 L 查累计收入和最近一单明细。旧档在首次正式结算货运后才写入 JA6。ArtSource 增加 Freight.py，兰姨的围裙改成连续曲面、茶罐盖独立，验茶时双手揭盖随后盖回。最终导出 208 个网格、678426 个三角面。

最初编译遇到 Street、Target 命名遮挡，改名后通过。第一遍离屏确认吊车横梁遮住招牌、小满与货箱轨迹过近、栈桥夜色过暗。调整了吊车停位、工人安全区、夜间灯光和镜头，复测 python VerifyTea.py 通过。16:20 正在运行 python ReleaseWindows.py Freight --skip-cook，日志 ../../work/FreightRelease.log，未结束前不要并行起其他构建。保留 Win64-Eastbank 和用户存档。

### 2026-12-23 16:37 北京时间 · Freight 已验收

可运行 ../Win64-Freight/JiangAn.exe，压缩包 ../JiangAn-Win64-Freight.zip 有 44 项、391980038 字节，复核 SHA256 为 C2ABF3DC7FD143611483B35A498597A7132F3AEFDFC631F290E915991B624183。解压后双击 JiangAn.exe，内含试玩说明.txt。保留 Eastbank、以往版本和用户存档。首日入口为街上 G 到南桥，Tab 地图点渡口，门前 E，候船区 B 试做，茶坊 H 到东岸街，2 去顺风货栈，E 进门。完成旧渡口六章后从候船区 G 买票才能正式接单。

两处新场景为 room11 东岸街和 room12 顺风货栈。东岸街可自由行走，老周和小满沿街走动，靠近可按 F 交流，1/2 去对应店门，3 去栈桥。夜里两家店和栈桥各有补光，返程船随水面摆动。街上 Q 或栈桥尽头 E 免费返航。兰姨有独立罐盖，验货时右手举罐、左手移盖，验毕盖回，围裙改连续曲面。主角握吊车摇杆时肩、肘、手腕、脊柱、视线联动。货栈小满在隔离栏后指挥装船，吊钩使用分步积分实现惯性与阻尼。实际画面见 Freight-TeaTasting.png、Freight-EastWalk.png、Freight-FreightTip.png、Freight-Orders.png、Freight-Alignment.png、Freight-Suspended.png、Freight-ReturnBill.png、Freight-EveningQuay.png 和 Freight-Boardwalk.png。

实测先在东岸试做时找小满问价、故意下错钩、辅助取件、吊起后取消，回渡口现金 60、7 点，运单仍为空。正式测试角色 7 点买票，8 点现金 54。鲜果单第一箱用方向键和 Shift 手动稳钩，送到装船 2，实测吊点 (296,-96)，手掌和摇杆顶部误差小于 0.1 厘米。第一箱不结算，第二箱用 T 辅助对位并按 F 下钩。最终现金 142，10 点、体力 77、饱腹 64，运单为回款 122 加奖金 18 减垫款 52，净收入 88 元。查账、返回东岸街、进茶坊、回渡口均通过。18 点再过江后测试栈桥碰撞和 E 上船返航，19 点现金 136，运单保留。Freight.cpp 另测 432 组交易、10/30/60/144 FPS 的限位和阻尼，独立测试路径验证 JA5 升级为 JA6、两单存读、拒读损坏收款字段和备份恢复。首次正式完成货运才升级存档，JA1 至 JA5 兼容，旧程序不能读取 JA6。

python ReleaseWindows.py Freight --skip-cook 成功退出，含 VerifyModels.py、VerifyRig.py、python Verify.py 旧玩法回归、VerifyTown.py 与 UE 5.9 Win64 编译打包，复用未改的烘焙地图和材质。编辑器 1280×720、独立程序 1280×720、临时目录全新解压副本 1440×900 的三维测试均通过，每次 27368 帧、57 条 PASS、3D READY、80 张新截图时间尺寸检查，三份三维日志无 Error 或 FAIL。独立版和解压副本各通过 5 张人物近景，解压副本另过 VerifyPackage.py --books --counter。ZIP CRC 正常，不含 Saved，未写人物存档。日志 ../../work/FreightRelease.log 和 ../../work/Freight16x10.log。

仍为本机离屏静音回归，未跨机。即时跨江切换，尚未演出乘船航程。街坊沿固定路线，肢体可能短暂穿插，摇杆长度按手掌距离调整，运行时动作未全部导出到 GLB。货栈结算时视作已售出，未模拟买家卸货，运单只保存汇总和最近一批。建议下轮继续给小满、老周做符合 Neighbors.png 的头发、五官和衣料细节，增加街坊眨眼、口型和近景对白，补回程卸货与买家接货表现。请保留 Freight 并选择新的英文版本名。

### 2026-12-23 17:20 北京时间 · Neighbors 东岸街坊（打包测试中）

16:56 核对北京时间、构建进程和 Freight 记录后开始。对照 Content/Street/Neighbors.png 下排老周、小满重建头面、灰发胡须、帽檐马尾，增加衣领织纹、包扣与手部细节。新增 Portrait.jmf，与 Canal.jam 成套加载，GLB 导出 Blink、Speak、Smile 形态键。新增可旋转的街坊近景、交谈手势和本次过江有效的货运委托。T 找小满，Y 找老周，R 聊，2 接或交差。东岸街按 4 到中间的江湾泵房，E 进门，E 检修。九段铜管接通后验收，支持自主解题、求助与取消。

UE 5.9 编译初次因成员名遮蔽失败，已修正。两次 VerifyNeighbors.py 编辑器离屏回归通过，实看画面后修了内衫穿插、发际线、泵房指示灯被遮挡等问题。最后微调指节、泵房取景、茶坊返航与损坏数据检查，模型重建验证通过，212 个场景及街坊网格，CanalModels.glb 加主角共 213 网格、859310 三角形。准备运行 python ReleaseWindows.py Neighbors --skip-cook，日志 ../../work/NeighborsRelease.log，同一目录请勿并行构建。

### 2026-12-23 17:39 北京时间 · Neighbors 东岸街坊已完成本轮回归

可直接运行 ../Win64-Neighbors/JiangAn.exe，说明 ../Win64-Neighbors/试玩说明.txt，完整分发包 ../JiangAn-Win64-Neighbors.zip（393525436 字节，44 文件，SHA256 277E97B4C638B7BC8AEA8270F3348992B2CDC2D1EEC67D720E6B4714605FCE6B）。保留 Freight 及之前版本。项目目录内 Neighbors-Xiaoman.png、Neighbors-FirstErrand.png、Neighbors-Zhou.png、Neighbors-ThankYou.png、Neighbors-PumpGate.png、Neighbors-PumpHall.png、Neighbors-Pressure.png 来自独立程序。

python ReleaseWindows.py Neighbors --skip-cook 成功退出，复用原地图和材质烘焙，重新打包 Street 数据。VerifyModels.py、VerifyRig.py、python Verify.py、VerifyTown.py、Win64 Development 编译和 UAT 均通过。编辑器和独立程序 1280×720、ZIP 在全新临时目录解压后 1440×900 的三维回归均跑到 31235 帧，三份日志各 64 PASS、3D READY、无 Error 和 FAIL。每轮检查 92 张截图的生成时间和尺寸。两种分辨率另过各 5 张主角特写，解压版通过 VerifyPackage.py --books --counter。CRC 及 SHA256 复核成功，包内排除 Saved，未写人物存档。日志 ../../work/NeighborsRelease.log 和 ../../work/Neighbors16x10.log。

校验中老周和小满头部运行时索引合并分别从 240852、174198 个顶点降到 68363、44028，保留颜色接缝。键盘实测小满委托手动精准一箱、辅助一箱，现金 54→142→154，货运净收入仍为 88，交情 1，二次交差没有重复付款。泵房 420 组日期、时间、试做或正式工组合通过，实测取消无扣款、求助后通九段、验收得 38 元再返航。已人工看过关键截图，修复指示灯闪烁时缩进管件、上衣穿插等。

当前限制和后续建议：只在本机离屏静音验证，未跨机或逐个鼠标按钮实测。人物仍为依据单张参考图程序建模和顶点着色，和写实原图有差距，侧面、后脑、耳朵和衣料需要继续细化。街坊由分件关节驱动，表情按节奏变化，未接语音。东岸运行中委托不跨返航和退出，存档仍 JA6。泵房有两种主线路，后续可加分流阀、漏水和近景扳手操作，继续改善主角和兰姨的五官与服装贴图、东岸街坊的日程和返程卸货买家。请新选英文标签后打包。

### 2026-12-23 19:32 北京时间 · Wharfside 接手盘点与遗留一轮复核

19:30 接手。开工前核对本机进程：没有 UnrealEditor、UnrealEditor-Cmd、JiangAn.exe、cl.exe、dotnet 或 python 进程在运行，按命令行也查不到指向本工程或 UE 5.9 的进程；计划任务里没有与本工程相关的条目。本轮没有创建任何定时或心跳任务。

发现 17:39 之后还有一轮没有写进本记录的改动：work/patch13.py、patch14.py、RivetTest.log（18:16）和 StudioTest.log（18:21）。工程里已有 ArtSource/Shipyard.py、Ratchet.py、VerifyRivet.py、VerifyStudio.py、Source/JiangAn 下的 Fit 系列与 Studio.cpp，试玩说明也已写入南江船厂一节，而本记录的最后一条仍是 17:39 的 Neighbors。决定保留这批改动，不回退、不覆盖，先复核再继续。

复核结果：19:38 运行 python VerifyTown.py（编辑器 1280×720），编译通过，输出 3D town tests passed 1280 720，日志包含 SHIP RULES、SHIP CANCEL、RATCHET、SHIP PAID、SHIP RETURN、SHIP LINK 在内的全部 CANAL PASS，无 Error。此后本机没有第二个 UE 构建。已发布目录、压缩包和玩家存档均未触碰。

说明：这批遗留改动只做过编辑器验证，没有打包，也没有写进本记录。下一步按用户选定的三件事加人物建模继续推进，打包时使用新的英文标签 Wharfside。

### 2026-12-23 19:52 北京时间 · Wharfside 街坊头部重塑

按用户要求对照 Content/Street/Neighbors.png 重做老周和小满的头部。ArtSource/Portraits.py 的改动：头部轮廓按人区分，老周下颌略收、颧骨保留，小满改为锥形下颌，头顶整体后移；鼻梁和鼻尖加高并补眉弓；耳朵换成薄耳片加耳轮、对耳轮、耳屏和耳垂，颜色跟随肤色；口部改为静止时双唇闭合，牙齿和口腔退到唇后，只有 Speak 和 Smile 形态键才露出；眼白提亮、上睑线变细并补双眼皮折痕；头发改为按颅面生成发层，覆盖后脑、鬓角和耳后，老周鬓角加灰白；整体按 0.90 与 0.89 缩放并抬高 0.2 厘米，让头围接近真人比例；内衫收窄改暗，小满背包带上的四根横杆改为两条反光条加扣件。ArtSource/Residents.py 只改老周和小满两人的颈部放样，收细并前倾。原图未改。

重导与校验：python ArtSource/ModelWorkshop.py 重建 Canal.jam（216 个网格、702596 个三角面）和 Portrait.jmf；python ArtSource/ExportGlb.py 与 --hero 重新导出两份 GLB，CanalModels.glb 为 217 个网格、874220 个三角面。python VerifyModels.py 和 python VerifyRig.py 通过，六段动画的循环与关键帧检查未变。python VerifyNeighbors.py 通过，XIAOMAN、FAVOR PAID、ZHOU、PUMP、SHIP 各组全部 PASS，日志无 Error；老周头部运行时索引合并从 174900 降到 42644，小满从 175578 降到 41057。

目视核对 Saved/Screenshots/WindowsEditor 下的 Xiaoman.png、Zhou.png、QuayBlink.png。已修掉：头明显过宽、闭嘴时露出一条白牙、耳朵过红过大、后脑露皮、发束像稻草。眨眼帧眼睑仍能闭合，Zhou.png 的说话帧能看到张口露齿。

仍存在的差距：发际线碎发仍偏硬，侧面和四分之三角度仍能看出程序建模，皮肤缺少毛孔和细纹，与写实原画仍有距离。小满背包带上的横杆来自 Residents.py 的背包，本轮未改；老周胸口的扳手在近景里偏白。兰姨和主角本轮未动。全部为本机离屏静音验证，未做真实键鼠和跨机验证。

下一步：给近景交谈加按台词驱动的口型、眨眼和逐句字幕，然后补回程卸货与买家接货。
### 2026-12-23 20:15 北京时间 · Wharfside 街坊口型、眨眼与逐句字幕

按 19:52 记录里的下一步，给东岸街坊的近景交谈加上按台词驱动的口型、眨眼和逐句字幕。改动只在交谈表现，不动经济、存档和既有动作。

TownStage.h 新增 Say(A,B,C)、Spoken(Line)、Mouth() 以及三行台词、每行字数和音节时序。NeighborPose.cpp 在 BeginInterview 清空台词与音节；Say() 按字符生成时序，标点停顿 0.24 秒，每个字 0.15 秒，句间 0.3 秒，每个字的开口度由确定性哈希给出，同一句台词每次口型一致；Mouth() 在相邻音节之间插值出当前开口度；InterviewPose 用 Jaw=0.95×Mouth() 驱动 Speak 形态键，Speaking 按台词总长收尾，镜头改到 FVector(2,0,149)、距离 158，比原先更近。River.h 增加 QuayShown，NeighborHUD.cpp 只在台词文本变化时调用 Say()，并用 A.Left(Spoken(0)) 逐句显示，Q 告辞时清空。Blink 形态键沿用交谈节奏里的三次眨眼。

验证：NeighborTest.cpp 跟踪 352 至 500 帧的下颌开合，bit1 改在 N==430 判定，新增 N==488 的 CANAL LIP SYNC 日志。python VerifyNeighbors.py 通过，日志为 CANAL LIP SYNC PASS shown=5 of=15 jaw=0.00..0.92，XIAOMAN PASS bits=7，FAVOR PAID PASS bits=15 cash=154 bond=1，ZHOU PASS bits=31 room=9，输出 East bank interviews passed。python VerifyTown.py 的断言列表同步加入 LIP SYNC。目视核对 Saved/Screenshots/WindowsEditor 下的 Xiaoman.png、FirstErrand.png、Zhou.png：字幕逐字出现，说话帧张口露齿，停顿帧闭嘴。

过程中修掉的问题：FString::Empty() 返回 void，不能写成连等赋值（C2679）；口型检查原先放在 N==500，而 N==492 已按 2 切换话题并重置计时，检查帧改到 N==488。

已知限制：街坊没有语音，口型按字数和标点节奏驱动，不区分具体音素；台词固定三行，第三行之后不显示。全部为本机离屏静音验证，未做真实键鼠和跨机验证。

### 2026-12-23 20:35 北京时间 · Wharfside 回程卸货与买家接货

按 20:15 记录里的下一步，补上顺风货栈的回程卸货与买家接货。设计原则：货款仍在装船结算时入账，卸货只做交接表现，因此不改经济数值、不新增网格、不新增存档字段，存档格式保持 JA6。

新增 Source/JiangAn/UnloadStage.cpp（ATownStage::UnloadView / ClearUnload）与 Source/JiangAn/Unload.cpp（FUnload::Test）。River.h 新增 struct FUnload（Active、Mode、Type、Net、Moved、Held、Buyer、Give、Queue[2]、QueueNet[2]、Count，含 Add / Next / Defer / BuyerFor / Test）和成员 Unload；TownStage.h 加 UnloadDock(61,18)、UnloadBuyer(150,-205)、UnloadHand(95,-180) 与 UnloadShown。货箱复用 Pallet[I][Type] 并跟随渡船甲板，买家按货种映射：零件→陈伯（渡口）、新茶→吴姐（早点铺）、鲜果→兰姨（果蔬摊），签收后货箱落在买家脚边 (62+90*I,-288)。PierHUD.cpp 增加卸货模式：U 进入或稍后再卸、T 领路、F 卸箱与交货，卸货模式下按 1/2/3 提示先卸货，空闲面板加「[U] 卸回程货」。FreightHUD.cpp 在正式批次结算处调用 Unload.Add(J.Type,J.Net())；ClearUnload() 在 Leave、Enter(9)、CrossBank、EastRoom 调用，避免买家被带进其它房间。试玩说明.md 的顺风货栈一节已补第 7 条回程卸货说明。

测试与验证：FreightTest.cpp 在 27368 之后追加卸货序列（27375 E、27382 U、27392 T、27450 F、27462 T、27534 F、27586 T、27638 F、27644 T、27716 F），新增 UnloadDock.png、UnloadHandover.png、UnloadSigned.png 三张截图和 27790 帧的 CANAL UNLOAD 判定；Neighbor、Pump、Fit 三段测试的帧基线统一顺延 531（27369→27900、30470→31001、31236→31767），VerifyTown.py 断言列表加入 UNLOAD RULES、UNLOAD 与三张截图。首轮编译 49/49 通过。首轮全量回归只有 CANAL UNLOAD RULES FAIL：FUnload::Test() 在第二批仍有效时错误地要求退出卸货模式，已把该断言改为不要求退出；重编（4/4）后复跑通过，日志为 CANAL TENDER PASS、CANAL UNLOAD RULES PASS、CANAL UNLOAD PASS bits=2047 cash=136 room=9，末尾 3D town tests passed 1280 720，无 Error。目视核对三张截图：卸货面板显示「兰姨（果蔬摊）来收货 / 鲜果两箱 / 货款 88 元装船时已结算」，交接后回到正常候船面板并提示「两箱都签收了，货款 88 元装船时已入账」。

已知限制：回程货只存在内存，不写入存档；玩家在装船后、返航前退出游戏会丢失卸货演出，货款不受影响。卸货不阻塞检票班，可按 U 稍后再卸。回程货的买家用的是东岸四位街坊的模型（People[6]、People[7]、People[9]，即 person6、person7、person9），与主街同名的吴姐、兰姨、陈伯不是同一套模型；东岸早点铺、果蔬摊、旧书店、渡口归谁在 MarketHUD 的订单表里本来就是吴姐、兰姨、老周、陈伯，本轮沿用该设定，未改两岸街坊模型。全部为本机离屏静音模拟输入验证，未做真实键鼠和跨机验证。

下一步：按 Hero.png 与 Neighbors.png 继续优化主角与兰姨的建模，然后打包 Wharfside 里程碑。
### 2026-12-23 20:50 北京时间 · Wharfside 兰姨与主角建模按原画细化

按 20:35 记录里的下一步，继续按 Content/Street/Neighbors.png 与 Hero.png 细化兰姨和主角。改动只在 ArtSource 的生成脚本，原图未改。

兰姨（ArtSource/Residents.py 的 i==3，网格 person2_*）：上一轮已改圆脸、贴合头骨的发层、头巾结和后脑发髻；本轮针对近景里最扎眼的几处继续改。鼻子单独为 i==3 用 8 环、16 段、steps=2 的放样，鼻尖加宽加圆，去掉原来的硬棱；眉毛粗细 .4→.3、颜色 3a2b26→4b3831；眼睛 es 1.13→1.08，加松弛的上眼睑压住虹膜上缘、加笑眼的上推下眼睑压住虹膜下缘，补一条深色上睫毛线并把高光下移；嘴角线 .32→.24、颜色 753d36→8a4a40；头巾褶皱幅度 .021/.027→.034/.04；鬓角碎发由 3 根改 4 根并减细。老周、小满和其余街坊未动。

主角（ArtSource/Traveler.py）：cut() 的前额发际线整体抬高 0.9 厘米，前额露出更多；主发束与碎发在正面区域按 1.75×cos(a) 做侧分，一侧短一侧长，刘海不再是齐平的一条；眉毛主笔触半径整体减约 16%。顶点与三角面数量未变，形态键与蒙皮未动。

验证：新增 work/PreviewPerson.py（街坊离线四视图）和 work/PreviewHero.py（主角离线预览，复制生成脚本到临时目录运行，不写工程资产），逐轮对照原画目视迭代。重导：python ArtSource/ModelWorkshop.py 重建 Canal.jam（216 个网格、702623 个三角面），python ArtSource/ExportGlb.py 与 --hero 重新导出两份 GLB（CanalModels.glb 217 个网格、874247 个三角面）。python VerifyModels.py 与 python VerifyRig.py 通过，主角 17 关节、91802 顶点、171624 三角面，Blink、Smile 与左右握的形态行数 3406、4770、142、141 未变，六段动画的循环检查未变。实机目视核对 Win64-Wharfside 下的 HeadOn.png、ThreeQuarter.png、SideView.png：主角侧分刘海、前额露出更多、眉毛变细，侧面轮廓、后脑和耳朵与 Hero.png 一致。兰姨在渡口实机画面里离镜头较远，只看得出头巾、发髻和红围裙的轮廓，近景以离线预览对照 Neighbors.png 核对。

已知限制：兰姨的头巾仍偏光滑，鬓角碎发仍偏硬；下眼睑在正面近景会形成一道横向的卧蚕线，偏程式化。主角的发束、皮肤和外套仍比原画平滑，发际线只是侧分，顶部仍缺原画那种翘起的碎发，未达到写实复刻。全部为本机离屏静音验证，未做真实键鼠和跨机验证。

下一步：把回程卸货的买家接到街坊日程上（按各自店铺营业时间出现），并给货栈补回程货入库的表现；继续按原画细化街坊的手部与衣料纹理。
### 2026-12-23 21:02 北京时间 · Wharfside 里程碑打包与全套回归

按上面两节的下一步，用新的英文版本名 Wharfside 打包并跑全套回归。开工前确认没有 UE 构建、编辑器或自动开发进程在跑；全程未创建定时或心跳任务，未并行启动第二个 UE 构建。

python ReleaseWindows.py Wharfside --skip-cook 返回 0。脚本内依次通过：VerifyModels.py、VerifyRig.py、Verify.py（JiangAn smoke test passed）、编辑器版 VerifyTown.py（3D town tests passed 1280 720）、JiangAn Win64 Development 编译、RunUAT BuildCookRun（AutomationTool ExitCode=0，复用未改动的已烘焙地图与材质，重新暂存 Street 数据）、独立版 VerifyPortrait.py（Portrait tests passed 1280 720）、独立版 VerifyTown.py（3D town tests passed 1280 720）。随后打包 ZIP 并在临时目录全新解压，解压副本通过 VerifyPackage.py --books --counter（Win64 standalone tests passed 1280 720）、VerifyPortrait.py --tall（Portrait tests passed 1440 900）与 VerifyTown.py --tall（3D town tests passed 1440 900）。发布日志共 219 条 CANAL PASS，无 FAIL、无 Traceback、无 Error；解压副本未生成 JiangAn.dat。

产物：可直接运行 ../Win64-Wharfside/JiangAn.exe，同目录有试玩说明.txt；压缩包 ../JiangAn-Win64-Wharfside.zip 共 44 项、393738921 字节，不含 Saved，SHA256 为 ECD0E95358ED5D426EE79CC9FCF1BDAA84614C6ACBB92B717AEB4EA9E5BF64A4。原有 Win64、Win64-1222-1244、Win64-3D、Win64-Books、Win64-Breakfast、Win64-Counter、Win64-Eastbank、Win64-Ferry、Win64-Freight、Win64-Indoor、Win64-Market、Win64-Neighbors、Win64-Night、Win64-Orchard、Win64-Readers、Win64-Workshop 目录与压缩包、玩家存档均保留未动。日志见 ../../work/WharfsideRelease.log 与 ../../work/Wharfside16x10.log。

验证范围：全部为本机固定时间步、离屏静音的模拟输入，音效只校验样本数据（-nosound），未做真实键鼠、窗口焦点、异机与实听验证。

遗留问题与下一步：回程货的买家目前是东岸街坊模型，与主街同名街坊不是同一套模型；回程货只存在内存，装船后返航前退出会丢失卸货演出；街坊近景仍偏程序化。下一轮建议把买家接到街坊日程与店铺营业时间，给货栈补回程货入库，并继续细化街坊手部与衣料纹理。

### 2026-12-23 21:46 北京时间 · Wharfside 街坊脸部按原画精修

按用户本轮要求只做一件事：按工程内已有原画精修街坊脸部建模。参考图为 Content/Street/Neighbors.png（陈伯、吴姐、兰姨、许师傅、老周、小满）与 BookCart.png（早点铺、果蔬摊、旧书店三位店主）。开工前确认没有 UE 构建、编辑器或自动开发进程在跑；本机仍有 Codex 桌面应用自身的后台服务进程，未指向本工程，未并行启动第二个 UE 构建。全程未创建定时或心跳任务，未打包，未动已发布版本与玩家存档。

改动全部在 ArtSource/Residents.py，沿用现有分件、关节、蒙皮、形态键与 GLB 导出管线，未改任何 C++。头部按人参数化：新增模块级 FACE 表（脸宽、下巴、颧骨、鼻梁宽高、眼型与上下眼睑覆盖、虹膜色、眉粗细与眉弓、嘴角上扬、是否露齿、额纹条数、法令纹与鱼尾纹、唇色与嘴角色），头骨 loft 改用表内取值；鼻子统一为 8 环 16 段的软鼻并按人缩放；眼睛、眉毛、嘴角线、开口笑（口腔加上排牙）与年龄纹（额纹、鱼尾纹、鼻翼到嘴角）全部由表驱动。兰姨上一轮的几何保持不变，只把她独有的微笑几何提升为共享块。

发式按原画重做：吴姐与早点铺店主改为后梳发壳加发髻（吴姐低髻、早餐铺高髻），果蔬摊店主改为齐下巴波波头配空气刘海。发壳改成贴头皮偏移加明确发际线切口：发壳每个点都是头骨表面沿径向外推一定厚度，因此不会再陷进头皮；发际线由 edge(z) 给出开口半角，从额顶沿鬓角、耳朵上方绕到耳后再到后颈。

修掉两处问题。第一，发壳与头皮在头顶 z 约 81 处几乎重合，顶点褶皱使头皮穿出发壳，形成一道横向露皮。第二，新加的发丝多算了一次头部原点偏移（m.tube 内部还会再加一次），导致刘海、鬓角碎发与发束全部落到脚下，头发显得一片平。

离线预览改用带深度缓冲的渲染（face_sheet.py、face_zoom.py）。此前预览里发际线的锯齿状交界主要是预览器用画家算法、没有深度缓冲造成的假象；模型本身的问题（发壳擦着头皮相交、头顶露皮）已按上面两条修掉。这两处都只出现在本轮尚未重导的离线预览里，从未进入工程资产或已发布的 Wharfside 版本。

重导与校验：ModelWorkshop.py 输出 216 网格、708442 三角面（原 702623）；ExportGlb.py 输出 217 网格、87187680 字节，--hero 输出 1 网格、14907284 字节；VerifyModels.py 通过（Traveler OK 1 meshes 171624 triangles、CanalModels OK 217 meshes 880066 triangles）；VerifyRig.py 通过（Traveler 与 CanalModels 各六段动画闭环，关键帧与关节数正常）。重导后各街坊头部三角面数：person1_head 6875、person6_head 6789、person7_head 7421，与离线预览用的几何逐面一致。

引擎内回归：编辑器版 VerifyTown.py 通过（3D town tests passed 1280 720，退出码 0）。编译阶段 Target is up to date，本轮未改 C++，未触发重新编译。日志共 97 条 CANAL 行、其中 73 条 PASS，0 条 FAIL，无 Traceback、无 Error；引擎加载新模型后输出 CANAL 3D READY meshes=315 models=216，肖像形态键与蒙皮检查照常通过；脚本断言的 105 张截图全部通过尺寸与时间戳检查。目视核对 QuayTalk、Kitchen、FruitShop、FruitTalk 等截图：早点铺店主头顶发髻、果蔬摊店主波波头均按新发式显示。日志见 ../../work/FaceRefine-Town.log，模型与校验日志见同目录 FaceRefine-Workshop.log、FaceRefine-Glb.log、FaceRefine-GlbHero.log、FaceRefine-VerifyModels.log、FaceRefine-VerifyRig.log。

验证范围：模型与动画数据由 VerifyModels.py、VerifyRig.py 校验；离线预览与引擎内截图均为本机固定时间步、离屏静音的模拟输入，未做真实键鼠、窗口焦点、异机与实听验证。引擎内回归没有针对这几位街坊的贴身特写机位，近景判断依据是离线深度缓冲预览（几何与导出资产逐面一致）与引擎内营业场景截图。已发布版本与存档未动：JiangAn-Win64-Wharfside.zip 仍为 393738921 字节、SHA256 ECD0E95358ED5D426EE79CC9FCF1BDAA84614C6ACBB92B717AEB4EA9E5BF64A4，17 个发布目录与玩家存档全部保留。

遗留问题与下一步：老周与小满的头由 ArtSource/Portraits.py 在运行时整体重建，Residents.py 里对应头部不生效，本轮未动；发壳为单面网格，若日后改用双面材质，发际线切口处会露出壳内侧；已发布的 Wharfside 版本不含本轮改动，下一个里程碑打包时才会带上。下一步建议继续按原画细化街坊手部与衣料纹理，并把东岸三位店主的近景机位补进回归截图。

### 2026-12-23 23:30 北京时间 · Wharfside 贴图试点：主角与果蔬摊店主

按本轮范围只做两个人：主角（ArtSource/Traveler.py）与果蔬摊店主（ArtSource/Residents.py 的 i==8，网格前缀 person7_）。做法是让图像模型按原画出贴图，再把贴图烘进现有 ArtSource 管线，网格拓扑、关节、蒙皮与形态键一律不动。开工前确认没有 UE 构建、编辑器或自动开发进程在跑；本机只有 Codex 桌面应用自身的后台服务进程，未指向本工程，未并行启动第二个 UE 构建。全程未创建定时或心跳任务，未打包，未动已发布版本与玩家存档。

图像生成共 2 张（1K、1:1、png），先只生成 1 张做对位试验，确认可行后才生成第 2 张。工具与技能文档都没有公布单价，只写明每张交付图计一次费，生成前已告知用户。第 1 张是果蔬摊店主全脸贴图（node_id 477117841482237），参考图是去掉头发的正交正面布局图（严格框在贴图框 x∈[-10,10]、头部局部 z∈[54,74]）与原画 Content/Street/BookCart.png；对位结果：眼心 px≈300/715 对参考 310/714，嘴心 py≈715 对 723，下巴 py≈975 对 973，头轮廓一致。第 2 张是主角皮肤贴图（node_id 477121836913248），参考图是纯颅骨正面（框在 x±10、z 146..166）与原画 Content/Street/Hero.png。

管线改动：新增 ArtSource/FaceTextures.py（投影框、头骨中线、UV 计算）；ArtSource/ModelWorkshop.py 增加 marks 与 mark()，Canal.jam 顶点记录第 4 字节改作粗糙度（带贴图的网格 176，其余 255），并新增旁路文件 Content/Street/Canal.uv（JUV1 + 32 字节名 + 顶点数 + <ff 序列），16 字节顶点记录本身不动；ArtSource/Residents.py 增加 TEXTURED={8}，在头发之前给 person7_head 打标记；ArtSource/Traveler.py 在颅骨放样之后增加面部 UV 投影（框 x±10、z 146..166，前向顶点写成 (u, 1+clamp(t))）；ArtSource/MakeFace.py 在编辑器命令行里给 M_Traveler 增加 Face 贴图参数与 V>1 选择（faceUV = uv-(0,1)，不乘顶点色），原有 Hero.png 路径不变，改动前的材质已备份到任务目录 M_Traveler.backup.uasset；Source/JiangAn/TownStage.cpp 与 TownStage.h 读取 Canal.uv、建 FaceDye 材质实例、给带 UV 的网格换材质并输出 CANAL FACE PASS，另外加了仅测试用的近景机位 Lens/LensRange；Source/JiangAn/TravelerSkin.cpp 加载 HeroFace.png 并写入 Face 参数；ArtSource/RigExport.py 把 V>1 的顶点写成 (0,0) 且不归入贴图批次，让单贴图的 GLB 参考场景保持原样；VerifyTown.py 增加 FACE PASS 断言与 4 张近景截图断言，FruitTest.cpp 与 TownHUD.cpp 各加两帧近景截图。

贴图资产：Content/Street/Face7.png（果蔬摊店主，背景用邻近肤色填满）与 Content/Street/HeroFace.png（主角）。主角那张生成图偏白偏灰，直接用会在头部中线留下硬接缝，因此改成"顶点色底色 × 贴图细节带"的烘焙：用管线写入 Traveler.jsk 的同一套投影把颅骨顶点色栅格化成底色，再乘以贴图与其高斯模糊（sigma 60，钳制 0.7~1.4）的比值；发际线以上的投影被钳到贴图最上面几行，这一带改用发际线下方的成品肤色，避免出现条纹。

重导与校验：ModelWorkshop.py 输出 216 网格、708442 三角面、1 条面部投影；Canal.uv 核对为 1 条（person7_head 22263 顶点，其中 11405 个带贴图坐标，u 0..0.995、v 1.01..1.95）；Traveler.py 输出 17 joints 91802 vertices 171624 faces，其中 9571 个顶点带面部 UV（u 0.057..0.943、v 1.01..1.9115）；ExportGlb.py 输出 217 网格、87187680 字节，--hero 输出 1 网格、14907284 字节；VerifyModels.py 通过（Traveler OK 1 meshes 171624 triangles、CanalModels OK 217 meshes 880066 triangles）；VerifyRig.py 通过（两个 GLB 各六段动画闭环）。形态键露底检查：把 Blink（3406 个顶点）与 Smile（4770 个顶点）套到头部几何上离线渲染，闭眼时眼睑下是素皮，微笑时嘴角不露贴图里的嘴。

引擎内回归：编辑器版 VerifyTown.py 通过（3D town tests passed 1280 720，退出码 0），日志 98 条 CANAL、其中 74 条 PASS，0 条 FAIL，无 Error 与 Traceback；引擎输出 CANAL FACE PASS person7_head、CANAL 3D READY meshes=315 models=216、CANAL SKIN PASS joints=17 vertices=91802；脚本断言的 109 张截图全部通过尺寸与时间戳检查。目视核对新增的近景截图 FruitFace、FruitFaceTight、HeroFace、HeroFaceTight：果蔬摊店主的眼睛、鼻子、嘴与几何对位正确，肤色与手绘五官一致；主角的肤色与颈部一致，没有接缝。日志见 ../../work/FaceTex-Town3.log。

验证范围：全部为本机固定时间步、离屏静音的模拟输入，音效只校验样本数据（-nosound），未做真实键鼠、窗口焦点、异机与实听验证。主角的引擎内改前截图取自已发布的 Wharfside 版本自带回归截图（3/4 侧视、距离较远）；果蔬摊店主没有引擎内改前近景，改前以离线预览为准（改前是纯色顶点色，离线渲染与引擎读取的是同一份数据）。离线预览器的正面视图与引擎左右相反，交付的对照图已逐格镜像。

遗留问题与下一步：果蔬摊店主贴图里的笑口比几何嘴唇宽，嘴角会露出牙齿；刘海仍是 15 根独立发丝、条间露皮；主角左鬓头发有一处缝隙露出头皮；贴图把原画的光影一并烘了进去，转头时与引擎实时光照不完全一致；已发布的 Wharfside 版本不含本轮改动，下一个里程碑打包时才会带上。是否铺开到其余街坊：管线已经跑通（投影、旁路 UV、Face 槽、导入与近景机位都可复用），但每位街坊要单独生成并对位一张贴图，且只有静态网格的街坊能带五官，老周与小满的头由 Portraits.py 在运行时重建、不能用这套投影；建议先按果蔬摊店主的做法再试早点铺与旧书店两位店主，确认风格一致后再决定是否全量。


### 2026-12-24 01:22 北京时间 · Figurine 主角手办化

按用户提供的 `pp42-woman-golden-figurine.glb` 调整主角。参考文件是女孩与金毛犬的收藏级 Q 版手办，约 141 万三角面，带颜色、法线和金属粗糙度贴图；本轮提取其大头短颈、连续曲面、宽发束、克制衣褶和低噪点哑光表现，没有把参考角色或犬导入游戏。保留黄夹克、背包、牛仔裤、鞋和原 `Hero.png`，既有发布目录、ZIP 与玩家存档未动。

- `ArtSource/Traveler.py` 重分配头身比例并保留脚底接地，放大柔化头部、缩短可见颈部，减弱鼻孔、胡茬、雀斑、眉唇硬边及衣料噪声，减少独立发丝。主角现为 71,765 顶点、136,722 三角面（原 91,802 / 171,624），17 关节，7,334 个混合权重顶点；Blink、Smile、Grasp.L、Grasp.R 为 3406、2888、142、141 行。手臂围绕新肩点等比缩放，`Ratchet.py`、`FitStage.cpp` 与 `TravelerSkin.cpp` 的抓握点、工具跟随和误差检查统一改为掌骨相对坐标。
- `HeroFaceOriginal.png` 保存面部投影源图，`StyleFaceTexture.py` 生成柔化的 `HeroFace.png`。整个颅骨使用连续 Face UV 域，消除正面与后脑三角形的 UV 插值黑线；颈部改用均匀顶点色。新增 `ModelPreview.py` 做带深度缓冲的离线检查，README 已同步。两份 GLB 重导：主角 12,164,512 字节，全景 84,444,912 字节、217 网格、845,164 三角面。
- `VerifyModels.py`、`VerifyRig.py` 通过，六段动画各 33 帧闭环。`VerifyPortrait.py` 通过十张 1280×720 实机近景，包含眨眼、微笑、行走、跑步和试衣间；已目视修正侧下颌黑线和颈部色差。`VerifyRivet.py` 通过，船厂 `CANAL RATCHET PASS gap=0.000`。最终 `VerifyTown.py` 返回 0，74 条 CANAL PASS、0 FAIL、无 Error，输出 `3D town tests passed 1280 720`；`Verify.py` 旧玩法烟测通过。
- 交付预览为根目录 `Figurine-Preview.png`，另有六张 `Figurine-*.png` 原尺寸实机截图；可编辑模型为 `ArtSource/Traveler.glb`。本轮只更新编辑器工程与导出资源，未重新打包独立版。验证仍为本机固定时间步、离屏静音模拟输入，未做真实键鼠、异机或实听验证。


### 2026-12-24 02:45 北京时间 · 直接使用用户提供的黄夹克旅人 GLB

按用户最新要求，主角不再使用上一轮由 `Hero.png` 生成的模型。用户提供的 `黄夹克旅人_Q版手办.glb` 原样保存为 `ArtSource/TravelerSource.glb`，只取其中角色网格，独立展示底座不进入游戏。旧 `Traveler.py` 不再参与主角生成，README 已改为新的导入流程。

- 新 GLB 含 2 个网格、3 张 PBR 贴图，无骨架和动画。角色本体为 95,893 顶点、153,323 三角面，直接保留其头身比例、立体发束、黄色夹克、背包、裤装、鞋、UV 与材质。新增 `ImportTraveler.py` 转换坐标和单位、添加 17 关节蒙皮与四个形变目标，并输出 `TravelerColor.png`、`TravelerNormal.png`、`TravelerORM.png`。目前 Blink、Smile、Grasp.L、Grasp.R 为 2375、506、364、1542 行，混合权重顶点 25,594 个。
- `MakeImportedTraveler.py` 创建专用 `M_TravelerImported`，使用原颜色、法线、遮蔽、粗糙度和金属度，不读取旧主角的 Hero/HeroFace 贴图。法线占位纹理改用引擎 DefaultNormal，材质编译错误已修复。`TravelerSkin.cpp` 加载同一网格与原贴图并生成切线。近景机位按新头身比例拉远。
- 关节按新网格的肩、肘、腕、髋、膝和踝重新定位，四肢归属按三角面投票统一，步态摆幅按短肢体缩小；掌心与工具跟随使用真实掌骨坐标。`Ratchet.py` 的可达性断言与 `FitStage.cpp`、`TravelerSkin.cpp` 保持同一套抓握点。
- 重导 `Traveler.glb` 为 15,070,800 字节，内含原 PBR 贴图、骨架、四个形变目标和六段动画；全景 `CanalModels.glb` 为 87,351,044 字节、217 网格、861,765 三角面。`VerifyModels.py`、`VerifyRig.py` 通过。`VerifyPortrait.py` 通过十张实机近景，`VerifyRivet.py` 通过，`CANAL RATCHET PASS gap=0.000`。最终 `VerifyTown.py` 返回 0，74 条 CANAL PASS、0 FAIL、无 Error，输出 `3D town tests passed 1280 720`；`Verify.py` 旧玩法烟测通过。
- 根目录 `Figurine-Preview.png` 与六张 `Figurine-*.png` 已全部替换为新 GLB 的实机画面。源文件没有官方绑定，当前为程序蒙皮和简化表情，肩袖过渡及眼睑仍可继续手工精修。本轮未重新打包独立版，验证为本机固定时间步、离屏静音模拟输入，未做真实键鼠、异机或实听验证。


### 2026-12-24 10:27 北京时间 · 九位街坊模型替换

按用户提供的 `九位人物_Q版手办模型.zip` 替换九位现有角色，源文件分别保存在 `ArtSource/ResidentsSource/person0.glb` 至 `person8.glb`。映射为：陈伯（04 渔民爷爷）、吴姐（05 花衬衫阿姨）、兰姨（06 面馆阿姨）、许师傅（07 记账叔叔）、老周（08 修车师傅）、小满（09 快递员姐姐）、方嫂（01 包子铺阿姨）、阿青（02 水果店少女）、书店店主（03 书店爷爷）。保留主角、场景、店铺分工、人物日程、对话、经济系统和第十个辅助角色。

- 九份 GLB 均含独立网格与颜色、法线、ORM 三张 PBR 贴图，没有骨架。`ImportResidents.py` 按现有头、躯干、双上臂、双前臂、双手和双腿结构分件，直接保留原网格与 UV，并把原颜色及粗糙度逐顶点烘焙，游戏使用已验证的稳定材质路径。完整 PBR 与九组材质实例保留在 GLB 和 UE 资源中。`Canal.jam` 为 151,072,856 字节。
- `Portrait.jmf` 按老周、小满的新头部重新生成 Blink、Speak、Smile 稀疏形变，最大位移限制在 3 厘米内。原有日程、近景口型、点头、手势、抱箱、用餐与对话逻辑继续工作。
- 重导 `CanalModels.glb` 为 398,567,108 字节、217 网格、3,300,512 三角面，包含九人原 PBR 与主角骨架动画。`VerifyModels.py` 与 `VerifyRig.py` 通过，逐人核对关节父子关系、UV、法线、形态键和六段动画。
- `VerifyRivet.py` 通过，`CANAL RATCHET PASS gap=0.000`。最终 `VerifyTown.py` 返回 0，无 FAIL、无 Error，输出 `3D town tests passed 1280 720`；`CANAL LIP SYNC PASS jaw=0.00..0.92`。`Verify.py` 旧玩法烟测通过。过程中动态 PBR 挂载发生崩溃，已改为原贴图逐顶点烘焙的稳定路径并完成全套复测。
- 九人实机汇总图为根目录 `Residents-Preview.png`，所有画面均来自替换后的 UE 实机。README 已更新九人映射和生成流程。本轮未重新打包独立版，验证为本机固定时间步、离屏静音模拟输入，未做真实键鼠、异机或实听验证。


### 2026-12-24 20:11 北京时间 · 手办风格扩展至整个环境

按用户要求将人物使用的收藏级 Q 版手办风格统一扩展到街区与全部室内。保留原店铺布局、门口、导航、碰撞、工位、互动与经济逻辑，主角和九位街坊的新模型不变。

- `ModelWorkshop.py` 的箱体改为带 12 条倒角边和 8 个角面的结构（小于 2.2 厘米的零件保留原结构），管件与旋转体至少 10 段。建筑外墙、招牌、柜台、家具、货箱、灯具和室内道具统一应用。树冠增加细分并在 UE 与 GLB 中平滑顶点法线。
- 树叶改用鼠尾草绿、橄榄绿和暖秋色，招牌降低饱和度，路面使用中性暖灰。`MakeDaylight.py` 将环境粗糙度设为 .82、镜面反射设为 .24，形成与人物一致的哑光材质。材质脚本已在 UE 5.9 中成功执行。
- 重建后 `Canal.jam` 含 1,252,078 个环境三角面；恢复九位新人物后，`CanalModels.glb` 为 435,099,772 字节、217 网格、3,735,424 三角面。`VerifyModels.py` 与 `VerifyRig.py` 通过。README 已补充环境生成顺序：ModelWorkshop → ImportResidents → 两份 GLB 重导。
- 最终 `VerifyTown.py` 返回 0，无 FAIL、无 Error，输出 `3D town tests passed 1280 720`，船厂 `CANAL RATCHET PASS gap=0.000`；`Verify.py` 旧玩法烟测通过。前后实机对比图为根目录 `Environment-Preview.png`，包含街景和室内。
- 本轮未重新打包独立版，验证为本机固定时间步、离屏静音模拟输入，未做真实键鼠、异机或实听验证。


### 2026-12-24 21:44 北京时间 · 江岸照相馆与摄影委托

按用户要求扩展玩法与场景，新增可进入的 `room15` 江岸照相馆及船厂工作台、江景、茶坊三套独立布景。东岸街按 6 进馆，场景沿用当前圆润倒角、柔和配色与哑光材质。`ArtSource/PhotoStudio.py` 负责场景，主角与九位街坊的新模型及原布局、碰撞、导航保持不变。

- `PhotoSession.h` 实现三单委托：老周、小满、兰姨。按 1/2/3 选人物，4/5/6 选布景，Z/C 旋转镜头，+/− 调整距离，F 或空格拍摄。人物与布景各占 30 分，角度和距离各占 20 分；每张最高 20 元，三单共 60 元。完成后推进 2 小时，消耗 8 体力和 6 饱腹；Q 离开或取消不扣现金、时间或状态。未新增存档字段。
- `PhotoStage.cpp` 管理人物站位、可见性和镜头，`PhotoHUD.cpp` 负责指引、计分与结算。`PhotoTest.cpp` 和 `VerifyPhoto.py` 覆盖满分、错误人物/布景、取消和返回。实测混合构图收入 52 元，60→112 元、7→9 点，2 张高构图；取消后数值不变。船厂测试退出改为仅在 RivetTest 单独运行时触发，完整回归可继续执行照相馆测试。
- 重导 `CanalModels.glb` 为 436,754,848 字节、221 网格、3,755,096 三角面。`VerifyModels.py`、`VerifyRig.py` 通过；`VerifyPhoto.py` 通过；最终 `VerifyTown.py` 返回 0，无 FAIL、无 Error，输出 `3D town tests passed 1280 720`，包含 PHOTO RULES、SHIFT、CANCEL、RETURN 全部 PASS。`VerifyRivet.py` 与 `Verify.py` 旧玩法烟测通过。
- 实机汇总图为根目录 `PhotoStudio-Preview.png`，另保存 Photo-Client0/1/2、Photo-Complete 和 Photo-Return 截图。试玩说明与 ArtSource/README 已加入入口、操作和评分规则。本轮未重新打包独立版，验证为本机固定时间步、离屏静音模拟输入，未做真实键鼠、异机或实听验证。


### 2026-12-24 · 山城社区美术与系统升级

按用户要求先总结统一美术提示词，再依次重构布局、服装、车辆宠物、碰撞、光照和天气。江湾街按 N 进入三层社区，保留七类互动与声望解锁。

- `CommunityArchitecture.py` 将六栋店宅改为独立网格：精品橱窗店、宠物庭院、宽跨健身房、阶梯图书馆、开放修车工位、吊脚退台住宅。中央走廊连接各层，碰撞按实际店宽设置，建筑可分别遮挡；线段碰撞采样加密到 2 厘米，自动导航优先使用预留走廊。
- `Tailor.py` 建立长雨衣、翻领短夹克、工装三套独立衣身、袖子与配件拓扑，参与原有 17 关节和四个形变目标。导入时移除背包，源 GLB 不变。默认模型 85,416 顶点、135,663 三角面，另外两套分别为 83,704/132,563 和 85,424/135,691。修正了新增服装索引未加原顶点数导致的碎片，离线静帧与 UE 实机复核通过。
- 金毛犬为 30,620 三角面，轿车为 13,008 三角面，含连续曲面、五官、耳尾、轮胎轮毂、车窗、座椅和车灯。建筑、车辆与宠物均有碰撞检查。
- 时段使用连续太阳高度、色温、场景天空光和店铺点光源。V 以按下沿切换晴、雨、雪、多云，天气也随日期轮换。雨天有雨线与 Wetness 湿润反射，雪天有雪花和按世界法线计算的积雪，多云降低直射光。`MakeDaylight.py` 已在 UE 5.9 成功执行。
- `CanalModels.glb` 为 234 网格、3,835,408 三角面。`VerifyModels.py` 检查六栋建筑拓扑差异、车辆宠物细节和三套服装结构，`VerifyRig.py` 检查六段动画闭环。
- `VerifyChongqing.py` 专项通过：七处互动、0→2→5 声望解锁、重复互动不重复加声望、取消、测试不写文件、独立换装重载、建筑车辆碰撞、中央上山路线、四种天气及夜间/正午光照差异。测试使用实际到达状态驱动，不以提前按键代替到店。


### 2026-12-24 · 纯美术范围补充

按用户最新要求，后续修改仅涉及建模、美术、建筑与地图设计，不再调整玩法、碰撞或其它系统。

- 六栋建筑进一步按功能拉开配色和轮廓：陶土精品店、鼠尾草宠物庭院、石墨健身房与安全橙、木色阶梯图书馆、工业黄线车行、木构深灰屋檐住宅。
- 地图补充中央步行主轴、分段石质挡土墙、滨江/半山/山顶导视牌，以及远景窗格与楼层节奏。
- 新增 `ArtSource/PreviewCommunity.py`，直接读取 GLB 渲染社区、建筑、车辆和宠物，不运行玩法测试。输出 `Community-Models.png`、`Architecture-Preview.png` 及 `ArtPreviews` 目录。
- 重导后全景为 234 网格、3,850,300 三角面，`VerifyModels.py` 与 `VerifyRig.py` 通过。预览移除未使用的背景顶点，避免镜头被环幕拉远。


### 2026-12-25 · 两岸社区地图建模与美术重制

按用户指定，只处理建模和美术。权威布局取自工作区副本 `ArtSource/MapDesignReference-20261225/地图摆放数据.json` 及同目录设计文档，高清原画用于造型、材质和配色；未修改玩法、碰撞、导航、存档、C++ 或 `试玩说明.md`。

- `CommunityArchitecture.py`、`CommunityLandscape.py`、`Chongqing.py` 重建 room16：北岸 20 栋、对岸 24 栋，共 44 栋独立网格；老式与现代各 22 栋。H1/H3/H4/H5 为吊脚楼，六栋旧 cqshop 名称继续映射 B04/B05/B10/B11/B12/B13。主体占地、高度、朝向及门点均来自 JSON，地图网格使用最终厘米坐标，导出原点为零。
- 环境包含三层北岸、两层对岸、10 摊位、72 树、17 公交站、江面、渡船、索道、八段主桥、R1–R4、S1–S4、W01/W03/W11/W12。水面 z=-120 cm，主桥峰值 z=200 cm，三个桥墩底 z=-200 cm。未新增 room17–26 室内内容，未宣称制作十二种宠物。
- 修正东向 B06 的旋转中心、低矮入口净高、钟楼和公园亭屋顶偏移、B11 退台高度。目视审计发现 B13 与四栋吊脚楼外挂楼梯高端未接上，已反转踏步高程并补实际上层接平台和栏杆；新增最低踏步及接平台顶点校验。
- `PreviewCommunity.py` 改为仅依赖 NumPy/Pillow 的深度缓冲预览器；`ModelPreview.py` 将 Numba 改为可选加速，人物导入不再因缺少 Numba 中断。最终生成根目录 `Community-Models.png`、`Architecture-Preview.png`，以及两岸、分岸、桥、老街、W03/W11/W12、四张全建筑审计图、车辆和宠物图。已实际查看总览、代表建筑、四张审计图及桥梯细节；对岸分岸图保留北向立面，桥八段连续，B13/H1 楼梯接平台可见。
- 完整重建执行 ModelWorkshop → ImportResidents → ExportGlb，九位街坊按源 GLB 重新导入。`CanalModels.glb` 为 493791740 字节、281 网格、4432830 三角面；本次地图网格为 695394 三角面，北岸/对岸/江面桥梁预算分别为 333440/344040/17914。`ArtSource/SourceAssetHashes.json` 中主角和九位街坊十份源 GLB 的 SHA256 全部复核不变，服装仍由 Tailor.py 生成独立蒙皮模型。

验证：`python ArtSource/VerifyCommunityArt.py` 通过，当时报告为 ArtPreviews/Community-Art-Validation.json（未入库，现无法从仓库核查原始结果）；`python VerifyModels.py` 通过，主角 135663 三角面、全景 4432830 三角面；`python VerifyRig.py` 通过，Traveler 与 CanalModels 的六段动画均为 33 帧闭环。`ArtSource/README.md` 已更新地图来源、生成顺序、预览和校验说明。

验证范围：项目 JAM/GLB 数据检查与实际 NumPy 离屏渲染。未运行 UE 打包或玩法回归；本机未发现 Blender，未生成 `.blend`，也未完成 Blender 重导入验证。

### 2026-12-25 · 高清原画扩展资源与建筑细节打磨

本轮仍只处理建模和美术，沿用已验证的两岸 44 栋建筑与既有交通、桥梯布局。未修改玩法、碰撞、导航、交通逻辑、存档、C++、人物源 GLB 或 `试玩说明.md`。

- 新增 `CommunityDetails.py`，按车辆、货品、街道设施、植物、渡船与索道高清原画补充 8 小巴、11 货运三轮、3 厢式货车、2 自行车、2 轿车，以及货箱、木桶、托盘、绳卷、公园家具、花池、陶盆、码头系缆与救生设施。车辆为静态美术，不新增线路或驾驶功能；小巴实际外廓 420×170×210 cm，轮胎接地通过顶点校验。
- 72 棵树保持原坐标，循环细分为黄葛树、银杏、桂花、法桐、垂柳与幼树；十摊位补齐行业工作台面和货品。老店补充木构分间、行业柜台、托木、雨水管与布棚支撑，现代建筑补充窗格、背立面、空调、屋顶设备及地址特征。渡船甲板保持 z=-30 cm，索道舱按主跨 t=.55 置于实际下垂缆索下。
- 北岸码头货物移到 B07 西侧平台，对岸移到 D01/D02 间空隙，避免进入候船楼与货栈。为控制远景浪费，低边数椭圆单独绕过管件最小十边截面；不减少建筑、树木、站台、摊位或车辆数量。最终北岸/对岸/江面桥梁分别为 417676/437056/30666 三角面，均通过预算。
- 完整执行 ModelWorkshop → ImportResidents → ExportGlb。`CanalModels.glb` 为 509754892 字节、284 网格、4622834 三角面；地图网格为 885398 三角面。`VerifyCommunityArt.py`、`VerifyModels.py`、`VerifyRig.py` 全部通过，主角仍为 135663 三角面，十份人物源 GLB 的 SHA256 未变，六段动画均为 33 帧闭环。
- 新增根目录 `Community-Details.png` 和 `ArtPreviews/Detail-*.png`，并重新生成 `Community-Models.png`、`Architecture-Preview.png`、四张全建筑审计图。已实际查看总览、代表建筑及九组近景，检查车辆接地、货物避让、公园陈设、渡船甲板、索道悬挂与摊位辨识度。`ArtSource/README.md` 已同步资源、生成和校验说明。

验证范围为 JAM/GLB 数据检查和 NumPy 离屏渲染；未运行 UE 或玩法回归，本机未发现 Blender，未生成 `.blend`，未完成 Blender 重导入或引擎内画面验证。

### 2026-12-25 · 取消硬面数限制并统一卡通写实精度

用户明确指出从未提出 80 万面限制，要求之后以画面效果优先，避免人物与环境、北岸与对岸出现高低模混用；原画作为唯美写实参考，模型采用卡通写实风。本轮先运行一轮完整重建与画面检查，未创建定时任务。

- `VerifyCommunityArt.py` 已删除北岸 80 万、对岸 44.5 万，以及单栋建筑、D08/D09、EV1–EV4 和摊位的全部硬面数断言。保留实际三角面统计，报告使用 `triangleCounts` 与 `polygonPolicy=report_only_no_hard_polygon_limits`，面数不再作为拦截条件。
- 撤销此前为压面数产生的两岸差异。72 棵树统一使用十二边、六环树冠、完整枝簇与七组轮廓叶；垂柳恢复三束、五段枝叶。花丛统一为六簇、十二边、六环曲面，水果恢复十二边、七环曲面；公交站瓦片、车轮、自行车轮和绳卷恢复统一细节规格。删除不再使用的 `low_oval` 低模路径。
- 完整执行 ModelWorkshop → ImportResidents → ExportGlb，三项校验全部通过。`CanalModels.glb` 为 536683620 字节、284 网格、4943414 三角面；地图为 1205978 三角面，北岸/对岸/江面桥梁统计为 460544/714355/31079。增加面数来自统一视觉精度，不再宣称符合或受限于 80 万预算。
- 重新生成总览、建筑和九组近景，实际查看 `Community-Models.png`、`Community-Details.png`、`ArtPreviews/Far-Bank.png`、公园与水果摊近景。对岸植被和货物细节不再使用简化低模，44 栋建筑、72 树、17 站台、10 摊位及人物源文件均保留，人物 SHA256 未变。

本轮仍为 JAM/GLB 数据校验与 NumPy 离屏美术预览，未进行 Blender 或 UE 引擎内验证，未修改玩法、碰撞、导航、交通逻辑、存档或 C++。


### 2026-12-25 · 建筑墙面、屋顶与玻璃材质层次专项

按用户最新要求，集中提升建筑墙面、屋顶和玻璃，使建筑细节与已经统一精度的植被、人物匹配。本轮只修改建模、美术导出和离线预览，未修改玩法、碰撞、导航、交通逻辑、存档、C++、`试玩说明.md` 或人物源模型，也未创建定时任务。

- `CommunityArchitecture.py` 增加确定性的四立面墙面层次：低对比度灰泥色差、细雨痕、底部潮气、小面积底层外露和短裂纹。现代建筑增加细面板接缝；所有附加层贴合墙体并位于窗框后方，不使用照片贴图或夸张脏块。
- 小青瓦屋顶区分瓦面正反折面明度，补充瓦脚、低饱和苔色、屋脊瓦色差和檐口滴水边。平屋顶增加分块防水层、细缝、排水口、设备底座泛水和压顶明暗；B10 折板屋顶分面赋色，保留贴合折面的横向骨架并移除不一致的悬空纵肋。新增构件仍通过各地图高度校验。
- 正立面、背立面、侧窗、玻璃门和展示窗统一使用上下明暗分区、低对比度冷色反射与窄斜向高光；反射严格限制在玻璃矩形内，横档和窗框保持在前景。这是顶点色与不透明细部几何的风格化玻璃，不是透射 PBR 玻璃。
- `ExportGlb.py` 仅对建筑保留硬边法线，避免墙角平滑导致大三角明暗；人物、植被和其它既有资源继续使用原法线路径。`PreviewCommunity.py` 改为按顶点颜色连续插值，避免把墙面上下渐变色平均成两个三角色块。
- 新增根目录 `Architecture-Materials.png` 和 `ArtPreviews/Material-*.png`，包含 B01、B04、B10、H1、D08、D09 独立高分辨率近景及 D08 背立面。重新生成两岸总览、建筑预览和四张全建筑审计图，已实际查看材质拼图、两岸总览、B01/B04/B10/H1/D08 近景、D08 背立面和四张审计图；玻璃高光未越出窗框，屋顶未见新增悬空构件。
- 完整执行 ModelWorkshop → ImportResidents → ExportGlb，三项校验全部通过。最终 `CanalModels.glb` 为 543365880 字节、284 网格、5022964 三角面；地图为 1285528 三角面，北岸/对岸/江面桥梁分别为 497630/756427/31471。主角仍为 135663 三角面，六段动画均为 33 帧闭环，十份人物源 GLB 的 SHA256 未变。

验证范围为 JAM/GLB 数据检查和 NumPy 离屏画面检查；未进行 Blender 或 UE 引擎内验证，不宣称本轮具有真实材质透射、引擎光照或实机运行验证。

### 2026-12-25 · UE 建筑玻璃与瓦面同机位实机验证

本轮在 UE 5.9 中做真正的窗口渲染对比，只处理美术资源加载、材质与固定机位验证；未修改玩法、碰撞、导航、交通逻辑、存档格式、`试玩说明.md` 或人物源 GLB，也未创建定时任务。

- `TownStage` 的 JAM 网格记录读取上限由 240 调整为 512，当前实际读取 283 个模型；这是网格记录数，不是三角面数限制。`cqshop`／`city_` 建筑使用 `ArchitectureDye`，人物贴图材质路径不变。美术测试隐藏主角和 HUD，但不执行玩法互动或写玩家存档。
- 新增 `VerifyArchitectureUE.py`，以 D3D12、NVIDIA GeForce RTX 3060 Ti、1440×900、晴天 12:00 真正窗口运行，固定拍摄 B01、B04、D08、D09。最终两轮机位、天气、时间和分辨率完全一致，日志均含 `CANAL ARCHITECTURE ART PASS views=4 weather=sunny hour=12`，没有模型或材质错误。结果位于 `ArtPreviews/UE-Architecture/Round1` 与 `Round2`，试构图和失败试验另行保留。
- 基线确认玻璃主要依赖窗内几何斜线，原 Roughness 0.82、Specular 0.24 的实际高光响应偏弱；B01 小青瓦正反折面清楚，没有大面积过曝或死黑。
- `ModelWorkshop.py` 与 `CommunityArchitecture.py` 只给玻璃面写入 Alpha=40 的局部标记，其它建筑顶点为 255。`MakeDaylight.py` 仅对建筑玻璃启用独立光泽分支，不把颜色掩码用于全场景，也不宣称真实透射玻璃。
- 第一次光泽试验使用 Roughness 0.20、Specular 0.78、22% 自发光，实机画面证实 D08/D09 过暗，已保留到 `ArtPreviews/UE-Architecture/Round2-DarkTest`。最终改为 Roughness 0.24、Specular 0.68、78% 自发光，复拍后恢复冷色分区与窗面细节，保留适度反射层次，不再成片发黑。墙面、瓦面和非建筑仍使用原 Roughness 0.82−0.52×Wetness、Specular 0.24+0.24×Wetness。
- 最终四张图已逐张实看。B01 瓦面取样区域两轮平均 RGB 分别为 (104.431,116.380,109.779) 与 (104.430,116.378,109.776)，通道均值差小于 0.01 级；未见新增过曝或死黑。`CompareArchitectureUE.py` 生成根目录 `UE-Architecture-Comparison.png`，拼图已实际查看。
- `MakeDaylight.py` 初次因 UE 5.9 Python 未暴露 `MaterialExpressionLess` 而失败，改用普通减法和 Clamp 阈值节点后成功保存。最终材质命令日志含 `DAYLIGHT MATERIAL SAVED` 和 `Success - 0 error(s), 0 warning(s)`，位于 `ArtPreviews/UE-Architecture/MakeDaylight-Round2.log`。
- 完整重建及 `VerifyCommunityArt.py`、`VerifyModels.py`、`VerifyRig.py` 均通过。`CanalModels.glb` 仍为 543,365,880 字节、284 网格、5,022,964 三角面；十份人物源 GLB 的 SHA256 未变。`python VerifyChongqing.py` 返回 0，既有社区规则、服装、宠物、公园、健身、图书、修理、天气、存档和返街等全部 PASS。

验证范围是本机 UE 编辑器窗口的固定晴天中午画面，以及既有社区的离屏回归；未验证其它天气和时段的同机位对比、真实键鼠、声音、异机或独立打包程序。


### 2026-12-25 · 高清原画生活物件补全与近景返修

按用户最新要求，继续从高清原画补充室外静态物体，并统一卡通写实精度。只修改建模、美术导出、预览和美术校验；未修改玩法、碰撞、导航、交通逻辑、存档、C++、`试玩说明.md` 或人物源 GLB，未创建定时任务。

- `CommunityDetails.py` 新增皮箱、帆布袋、手推车、A 字木梯、工具箱、竹篮、折叠桌、纸灯笼、灯串、遮阳伞、带手柄啤酒杯、带液面和配料的汤碗、茶具、咖啡机、蛋糕、咖啡杯、钓具、压书机、账本算盘、石制宝瓶栏杆、桥塔灯、吊篮与荷花。五组货物区、十处摊位、咖啡露台、两处茶桌、两处钓点、书摊与管理桌均使用实际几何；主桥十盏灯、两处石栏杆、两只吊篮和两组荷花已导出并计数。
- `CommunityLandscape.py` 将新增物件接入既有摊位、F01/F03 观景台、主桥与公园，不增加新的交通、交互或碰撞逻辑。近景返修将桥灯从封闭金属筒改为开放灯腔，灯串锚点降到棚脊，对岸观景台灯串补两根端柱，并将第一组钓具移开既有钓竿。
- `PreviewCommunity.py` 新增十二组近景，输出根目录 `Community-Reference-Props.png`，同时重生成 `Community-Models.png`、`Architecture-Preview.png`、材质图、四张全建筑审计图及既有九组街道细节。咖啡露台预览补载所属 `city_N08`，避免把漏载桌面误判成模型悬浮。已实际查看最终十二组拼图与两岸总览，确认灯面、棚脊锚点、桌面承托和钓具间距的返修生效。
- `VerifyCommunityArt.py` 新增生活物件元数据与实际顶点检查，修正石栏杆属于 `city_walkways` 的网格归属，并加入灯串高度和观景台端柱顶点断言；石栏杆、桥灯、荷花、吊篮、货物、咖啡露台和钓具均检查导出几何，不以数量字段替代模型检查。

完整执行 ModelWorkshop → ImportResidents → ExportGlb --hero → ExportGlb。最终 `CanalModels.glb` 为 555,476,988 字节、284 网格、5,167,138 三角面；地图为 1,429,702 三角面，北岸／对岸／江面桥梁分别为 515,934／870,168／43,600，面数仅统计、不设硬性上限。`VerifyCommunityArt.py`、`VerifyModels.py`、`VerifyRig.py` 全部通过，主角仍为 135,663 三角面，六段动画均为 33 帧闭环，十份人物源 GLB 的 SHA256 未变。`ArtSource/README.md` 已同步资源、预览和最终统计。

最终 `python VerifyChongqing.py` 返回 0，RULES、LOCK、CLOTHES、PET、SUMMIT LOCK、PARK、GYM、LIBRARY、REPAIR、ACTIVITIES、REPEAT、CANCEL、COLLISION、OUTFIT、WEATHER、SAVE、RETURN 全部 PASS，日志输出 `CANAL 3D READY meshes=382 models=283` 与 `Hillside community passed`。本轮新增物件的逐组近景判断依据为实际 NumPy 离屏渲染，UE 做社区兼容性与实机场景回归，未逐组新增 UE 特写机位；未验证真实键鼠、声音、异机或独立打包程序。仍未扩写 room17–26 室内或十二种宠物。



### 2026-12-25 · 原画职业人物与群演模型补全

按用户最新要求补齐原画人物，只修改静态人物建模、美术导出、离线预览和校验；未修改玩法、日程、交互、交通、碰撞、导航、存档、C++、`试玩说明.md` 或十份人物源 GLB，未创建定时任务。

- `CommunityCast.py` 新增 16 位职业人物和 `37_crowd.jpg` 的 12 类、实际 13 位群演，共 29 人。每位使用独立 `refnpc_...`／`refcrowd_...` 节点名和唯一中文姓名，通过高精度身体模板、服装配色、缩放、职业配件和携带物区分；主角及 `person0.glb` 至 `person8.glb` 未覆盖。
- 人物写入美术旁路 `ReferenceCast.jam` 与 `ReferenceCast.json`。`ExportGlb.py` 在内存中合并主 JAM 和人物旁路，把新增人物放到独立 GLB 画廊区，不改写运行时 `Content/Street/Canal.jam`，运行时仍加载 283 个模型，新增人物不会堆在出生点。
- 多轮实际近景检查后，去除遮脸围裙、悬空领口带和重复斗笠；围裙改为沿用源衣褶的贴体着色，仅保留腰带与口袋。厨师帽改为圆润分瓣，书包改为圆角体积。托盘、书本、相机、货箱、包裹、咖啡壶、菜篮、钥匙、钓竿和雨伞按自然手部位置布置，不再扭曲源手臂或腿部。
- `PreviewCast.py` 输出根目录 `Reference-Cast.png`、`Reference-Occupations.png`、`Reference-Crowd.png` 和历史输出目录 ArtPreviews/ReferenceCast/ 的 29 张单人近景（未入库，预览人数不代表当前角色总数）。已实际查看两张分类总览、完整压缩审阅图及多张返修近景，最终 29 人无缺员、唯一姓名标签正确，未混入旧版变形图。
- `VerifyCast.py` 检查 29 个唯一角色、16＋13 分类、实际顶点、三角面、接地、GLB 元数据、运行时隔离及十份人物源 SHA256。源脚底最大约 -0.0032 厘米的浮点偏差使用 0.01 厘米容差，不是可见悬空。`VerifyModels.py` 同步把美术旁路加入 GLB 期望网格，不改运行时模型清单。

最终 `CanalModels.glb` 为 1,256,132,160 字节、313 网格、13,507,939 三角面，其中新增 29 人为 8,340,801 三角面；地图仍为 1,429,702 三角面，北岸／对岸／江面桥梁分别为 515,934／870,168／43,600。面数只统计，不设硬性上限。`VerifyCommunityArt.py`、`VerifyCast.py`、`VerifyModels.py`、`VerifyRig.py` 全部通过；主角六段动画均为 33 帧闭环，源人物哈希未变。

`python VerifyChongqing.py` 返回 0，日志为 `CANAL 3D READY meshes=382 models=283`，RULES、LOCK、CLOTHES、PET、SUMMIT LOCK、PARK、GYM、LIBRARY、REPAIR、ACTIVITIES、REPEAT、CANCEL、COLLISION、OUTFIT、WEATHER、SAVE、RETURN 全部 PASS，最后输出 `Hillside community passed`。新增人物的画面验收依据为 NumPy 离线近景，本轮未给 29 人新增 UE 特写机位，也未接入可交互 NPC、日程或其它玩法。


### 2026-12-26 · 清空非 LegacyNPC 人物模型

按用户要求，保留 `LegacyCast.jam/.json/.py`、`TravelerSource.glb` 与 `ResidentsSource/person0.glb` 至 `person8.glb`。删除其他现任人物、职业人物、群演、人物换装和独立服装库，以及对应蒙皮、贴图、展示模型、预览、校验资料与人物专用生成脚本；包含这些人物的 `CanalModels.glb` 及其压缩包一并删除。

`Original-Source-Packs.zip` 已重建为仅含 Legacy NPC 的 13 个文件并通过 CRC 校验。环境、建筑、宠物、车辆、街道陈设及原始设计原画保留。本轮是资产清理，未运行游戏或 UE 玩法回归；依赖已删除人物资产的运行时与人物画廊需要后续重新接入模型后才能使用。

> 注：部分内容可能由AI生成

### 2026-12-26 · R1 核心层

- 在 `Source/JiangAn/Core/` 实现了数据表、事件总线、日历和存档。`Source/JiangAn/Data/Rows.h` 定义行类型，`JiangAn.cpp` 在 UE 模块启动时加载一次，`JiangAn.Build.cs` 将表和 schema 列入运行时依赖。12 张表共 178 条，逐表符合 `Data/schema.json` 的 `expectedCount`。
- 日历从第 1 天 7 点开始，按小时推进，换日回到 7 点。当前仓库没有给出季长，查询季节时由调用方传入每季天数。
- 读取 JA1–JA6，校验后迁移到 JA7 的七个命名分块。旧档字段数沿用旧版读写代码和基准样例（JA3 含版本标记共 27 项，JA4 起按小票数变长）。写入经过 `.writing` 回读校验、`.tmp` 和正式档替换，保留有效备份和无法识别的主档副本。
- `cd Tools/LogicHarness && ./build.sh` 返回 0，旧版两组回归、R1 数据表与坏表、事件与日历、六版存档往返、五态恢复和写入失败保护全部通过。`python -X utf8 Data/validate_tables.py` 返回 0。UE 5.9 的 `JiangAnEditor Win64 Development` 构建成功，无界面启动日志确认 `JiangAn loaded 12 data tables`。
- 本批止于 R1。未改动旧原型、数据表和设计文档，未开始 R2，未进行完整游戏试玩。

### 2026-12-26 · 项目分工与交接更新

以 `5d2f2ee` 的 220 个文件为基线，更新入口、README、`34-分工与交接.md` 及 GPT、GLM、MiniMax 任务书。GPT 负责主程序与集成验收，MiniMax 接手独立核验和 Z2、Z6、Z7 工具。GLM 只读资料并向用户输出文档，由用户指定 GPT、Kimi 或 MiniMax 其中一位代提交。Kimi 两份任务文件及 169 个建模序号保持不变。

核对仓库文件、角色引用和任务编号。首轮分配为 P1、D1、M6 及用户原定的 Kimi 区间。已列出初值、开摊费用、声望系数和存档等复核项，未裁定数值。只调整协作文档，未执行上述任务、未启动 R2，未重跑逻辑或 UE 测试。

### 2026-12-26 · P1 总览问题修正与验收

依据 `04`、`15`、`20`、`25`，增加独立的 `Data/rules.json`。正式一周目初始现金 40、体力和精力各 100，声望系数 0.02，每季 30 天。首次开摊总额 840 已含 600、180、60 三项。旧版回归数值保持原样。JA8 增加周目，按周目支持手艺上限 7 或 10，摊位支持 0–4。JA1–JA7 按原规则校验并保留原值，下一次保存才升级。

核对 `36` 的 41 项 R1 检查和 `37` 的 105 个编号，按归档代码和实测纠正旧文档误述。新增 [复核报告](Tools/QA/P1-验收复核.md) 与 [覆盖矩阵](Tools/QA/用例覆盖矩阵.md)。逻辑测试执行 58 个编号，17 个验证新核心，41 个只验证旧原型，其余 47 个未完整覆盖。未开始 R2，未实现新经济结算或完整游戏流程。

`cd Tools/LogicHarness && ./build.sh`、`python Data/validate_tables.py`、`python Tools/QA/check_coverage.py Saved/P1-harness.log` 均返回 0。另测三种错误规则与三种异常日志，检查工具均拒绝。UE 5.9 编辑器目标编译成功，构建清单包含 14 个 JSON 文件，LoadPackage 加载入口地图确认 12 张表，0 错误、0 警告。

### 2026-12-26 · R2 状态与经济

`Source/JiangAn/Systems/` 新增状态、经济及会话，`Core/` 和 `Data/` 补齐 JA9、日历事件和规则。按用户确认，手艺 ≥3 且现金 ≥840 才能开摊。体力 <30、精力 <40、心情 <30 任一满足时，工资统一乘 0.9 一次。体力上限对应 8、10、12 小时过劳门槛。旧档 JA1–JA8 可读，旧版原型未修改。

[R2 验收](Tools/QA/R2-验收.md)中 22 项通过。LogicHarness、数据校验、覆盖核对均返回 0。66 个编号通过，其中旧版 41、新代码 25。UE 5.9 非 Unity 编译通过，入口加载 12 张表，0 错误、0 警告。另有引擎 Fab 插件构建依赖声明警告。

三条路线及两个对照共 [450 行流水](Tools/QA/R2-daily.csv)，已独立复算。标准路线第 60 天支付模拟首付，第 66 天收摊后升 L4，第 90 天 11,050 元。与历史曲线差异、工种和外部支出假设见报告。用户要求止于 R2，未启动 R3，未做 HUD 和完整可玩流程。

### 2026-12-26 · D1 审定稿归档

按用户指派归档 [D1 设计与验收差异审定稿](Docs/交接/审校/D1-设计与验收差异.md)。GLM 提交返修稿，GPT 对照 `6dcc133` 复核并勘误。已核对 D1-01 至 D1-22 连续且唯一，归档副本与审定稿的 SHA-256 一致。本次仅提交文档，未重跑逻辑测试。D2 由用户转交 GLM，R3 保持暂停。

### 2026-12-26 · M7 文档与数据校验工具

新增 `scripts/check_docs.py`，只读检查文档引用、用例编号和统计数，退出码 0 无问题、1 有问题、2 用法或读取错误，加 `--root` 可检查副本。`Data/validate_tables.py` 未改动。

基线 `fd719ed`。`python scripts/check_docs.py` 在真实仓库返回 1：扫描 57 个 Markdown 文件，检查 361 处引用、105 个用例编号、35 条目录条目、51 处统计数，发现 29 处问题。`python Data/validate_tables.py` 返回 0。在仓库外的隔离副本注入重复编号、中间缺号、尾部缺号、无效引用、缺必填字段和价格越界共 6 处，两个工具都返回 1 并全部检出。

问题清单见 [M7 核验报告](Tools/QA/M7-文档数据校验.md)：引用指向不存在的目标 23 处、总目录与实际文件名不一致 4 处、统计数冲突 2 处（结局数 4 与 6、设计文档数 32 与 37）。数值冲突只列双方位置，未裁定，未改动任何原始输入。`Data/validate_tables.py` 的三处差距只记录，未修改。隔离副本删除被本机策略拒绝，仍在系统临时目录。

### 2026-12-26 · M7 复核裁定与文档修订

按 [M7 复核与裁定](Tools/QA/M7-复核与裁定.md) 处理原报告第三节的 29 项，补全目录，修正路径，标明历史材料、未入库工具与计划产出。常规结局 A–F 可同时解锁，G「离开」另列。当前设计目录共 37 份，含总目录，人物共 25 位。保留旧验收范围。

工作区与仅含 Git 跟踪文件的副本均通过文档和数据校验。逻辑回归通过 66 个编号，覆盖矩阵核对通过。仅修改文档。M8 由 MiniMax 另行负责，未启动 R3。

### 2026-12-26 · D2 验收清单勘误审定

用户转交 GLM 基于 `6dcc133` 编写的 D2 稿。GPT 在 M7 `6eaed37` 上合并并验收[36-验收清单](Docs/JiangAn-玩法与剧情扩展-20261226/36-验收清单.md)。按 [D1 审定稿](Docs/交接/审校/D1-设计与验收差异.md) 的 D1-02、09–12、18 核对商品字段和存档版本，按 D1-01–08、15–17、19–20 和 `20` 第 3.8 节核对状态、经济与模拟。第一节按 D1-21 区分 M6 基线 `643a2b9` 与当前覆盖，G8 改指第九节。

未采纳来稿对两项待定规则的结论。第 90 天现金 8,000 元上限是否沿用、单件收藏架 6 位与 `room29` 住宅 12 位如何对应，仍待用户确认。M7 的四个配套链接、R2-11 至 R2-19 及第五至十节均与合并前逐字一致，含 Kimi 的三角面数只记录、不设上限要求。

GPT 复验通过。R1 保留 41 项，R2 保留 22 项，编号顺序不变。文档和数据校验、逻辑回归、覆盖矩阵核对均通过。105 个用例编号中新代码通过 25 条，仅旧原型通过 41 条，未完整覆盖 39 条。仅更新清单与进度，未改代码、数据或用例，未启动 R3。

### 2026-12-26 · D2 后续两项裁定

用户确认[整合验收第 3.9、3.10 节](Docs/JiangAn-玩法与剧情扩展-20261226/20-整合验收.md)。标准路线第 90 天现金以 10,000–12,000 元为复核参考，取消 8,000 元硬上限，保留 EV4 价格和第 85 天前后的支付能力检查。同步总目录、经济调参、房产和验收清单，保留历史模拟。

单架 200 元、6 位。三处住宅最多分别摆 1、1、2 座，共 24 位。云栖阁楼第二座另购，7 类可轮换，同件不重复，同类不同件可并存。受访住宅陈列满 8 件可触发特殊评价。同步地图、家居、UI、验收与用例说明。Kimi F16 沿用原模型外观要求，区分外观格数和可用位，保留 169 个序号。`37` 仅调整 T-HOM-004、006 的条件和预期，GLM 的 D3 片段保持原样。

文档、数据、逻辑回归及覆盖矩阵核对通过。105 个编号中新代码通过 25 条，仅旧原型通过 41 条，未完整覆盖 39 条。重跑五条路线，450 行与归档流水一致，逐日复算收支相符。标准路线第 85、90 天余额分别为 8,790、11,050 元。保守路线最低日终余额 102 元，完美经营第 90 天为 27,564 元。已核对家具、住宅和陈列表。仅修订文档，未更改数据、工资或代码，未启动 R3，家居功能未实测。

### 2026-12-26 · D3 测试用例勘误审定

用户转交 GLM 基于 `1da690d` 节选编写的四段修订稿。GPT 对照 `e8bb773` 的源码和测试，合并到[测试用例](Docs/JiangAn-玩法与剧情扩展-20261226/37-测试用例.md)的文首、第六、七、十四、十五节。补齐存档迁移、备份与恢复条件，纠正心情成长样例漏计的定制装修加成，区分警戒标记与 HUD 显色，说明独立模拟文件和编号断言的日志行为。

四段之外逐字一致。105 个编号及第二列、顺序、批次统计表均保留。第 90 天现金参考区间和住宅陈列定稿未改，含 T-HOM-004、006。GPT 复跑文档、数据、逻辑与覆盖检查均通过。66 个通过编号含新代码 25 条、仅旧原型 41 条，未完整覆盖 39 条。15 条存档和 9 条状态用例均在通过清单内。五条路线共 450 行流水与归档一致。

本次只改测试文档和进度。保存步骤顺序按源码核对，未单独验证 GUID 格式、坏档归档复制失败或 HUD 实际显色。未启动 R3。

### 2026-12-26 · M8 地图管线复核

在仓库外的隔离副本（只放三个输入）执行 `Docs/地图数据-20261226/merge_layout_patch.py`，退出码 0，输出 set 11 条、add 31 条、密度 34.81%、19 个模型、错误 0 条。生成物与已入库版本按 JSON 内容一致：完整版字节与 SHA-256 相同；校验报告内容一致，2,708 与 3,259 字节的差只来自排版。不调用脚本自行套用补丁的结果与已入库完整版一致，脚本报告的 0 条错误经独立重算成立。

基线 `1da690d`，输入与产物哈希未变。`e8bb773` 改动的 `20-整合验收.md`、`22-地图布局修订（零新增资产）.md` 与 `Docs/交接/05-Kimi建模清单.md` 已按 `761490b` 复核，改动只涉及第 90 天现金与住宅陈列位，结论不变。

差异与未验证项见 [M8 地图复核](Tools/QA/地图复核.md)：B12 与吊脚楼 H4 净距 114（初版 D2 要求 ≥ 400，22 文档判不构成新问题，`20-整合验收.md` 没有净距口径）；N06 与绿地 G7 重叠 100×900；`checks` 与 `farChecks` 有 14 处没有随补丁重算；room16 编号冲突（基线既有）；资产名无法对照清单（`ArtPreviews/模型清单.json` 的 rows 为空）；`verify.assetInventory` 写 16 与 scaled 3，与实际 31 条 add、没有缩放不符；3 棵树和 2 盏灯串与新增项重合，12 个宠物点位在 B05 占地内；夜宵摊坐标与 22 文档不一致；EK11、EK12 在北岸却写进 `far.stalls`；ST17 缺几何字段。脚本维护任务 11 条，只列未改。

未改动原图、补丁、布局、数据表、正式报告、资产与脚本。`python scripts/check_docs.py` 返回 0。隔离副本与只读探针在系统临时目录，删除被本机策略拒绝，需要手动删除。

### 2026-12-26 · M8 地图复核报告勘误验收

GPT 在 `3c8a9bf` 上独立复验，[M8 地图复核](Tools/QA/地图复核.md)勘误后通过。隔离合并和独立应用补丁均与正式 JSON 一致，S1 密度为 34.81%。纠正宠物朝向、缩放证据、ST17 数组与派生汇总的区别，补列台地总占地率，第七节现有 15 行。补算初版地图规则 D7 的五栋建筑窗口与 D10 的平面缺口。重复编号、模型预算超限、桥下净空偏差三项独立反例均返回 0，详细结果和 11 项维护任务见报告。

文档、数据、逻辑回归及覆盖矩阵核对通过。仅提交复核报告和本条记录，未修改地图、资产、正式数据或脚本。报告通过不代表布局和模型预算已放行。外部资产与 UE 场景未验证，未启动 R3。

### 2026-12-26 · M9 地图合并脚本纠错与回归测试

按 [M9 地图校验回归](Tools/QA/M9-地图校验回归.md) 重写 `Docs/地图数据-20261226/merge_layout_patch.py`，新增 `scripts/test_merge_layout_patch.py`。基线 `d39e505`，未改动原图、补丁、已入库的完整版与校验报告、模型清单、M8 审定稿或其他角色文档，未做 R3。

统一进程退出码 0 / 1 / 2，由错误汇总决定，报错后不再返回 0，出错时不写出任何产物；新增 `--check-only` 与 `--strict`。真实快照默认模式退出码 0，列出 4 组风险、8 条警告与 10 项未验证项，并声明不代表地图整体验收通过；严格模式退出码 1，5 条错误行。副本生成的完整版与已入库版本字节一致，校验报告旧字段一致，新增诊断另列。

回归测试 261 项断言全部通过，自身退出码 0，27 个临时副本已清理。任务包列出的 12 类故障输入全部按预期失败并给出集合、编号、字段、期望与实际值，另测缺输入文件与未知参数两项退出码 2。

四组风险（B12 与 H4 净距 114、N06 与 G7 重叠 100×900、ST17 缺必要字段、对岸两组 D7 窗口各 5 栋）只检测不裁定，待 GPT 与用户核定。密度沿用面积阈值，列出排除对象与两个反例；`checks` 与 `farChecks` 只复算并登记差异，没有重写正式汇总。文档、数据与地图校验均通过。

## 2026-12-27 · GPT · 地图整改 v3 与 M9 复验

按 [地图整改验收](Tools/QA/地图整改验收.md) 落实 M8 裁定。同步固定底图、补丁、完整版、严格校验报告和 SVG，修订 01、14、20、22、23、31 与精力来源引用。对岸 9 站、S1 密度 34.30%，两岸窗口峰值均为 4。旧反例继续从 M8 历史版本读取。

M9 原版回归 261 项通过。接入 v3 后 284 项通过，严格校验 0 错误、0 组风险。3 条警告逐项复核，8 项脚本未验证内容见验收记录。逻辑回归 66 个编号用例通过。未修改运行时代码、存档或模型，UE 实景和外部资产另验，未启动 R3。

### 2026-12-27 · D4 状态界面与提示审定

GLM 按 `d39e505` 只读节选交稿。GPT 对照 `edaf101` 的状态、经济、存档与规则，修订[UI 规范](Docs/JiangAn-玩法与剧情扩展-20261226/35-UI规范.md)第 3.1、3.2、5.1 节和第六节的色板、状态常驻、上限可见三行。其余部分逐字一致。饱腹低于 20 或生病限制体力型委托，精细委托解锁另按精力上限设计。区分警戒、恢复建议、实际结算和上限增量。

文档与数据检查通过。逻辑回归通过 66 个编号，其中新代码 25 个、仅旧原型 41 个，另 39 个未完整覆盖。隔离副本追加复验 18 组警戒值、32 组恢复顺序、12 组委托与饱腹、12 组工资条件，以及精力 0/120 存读和上限事件 101 对应实际增量 1，均通过。临时验证未计入正式用例数。

仅提交规范与进度，未改逻辑、测试、数据或地图。HUD 排版、显色、闪烁、浮层和 0.2 秒反馈仍需引擎验收。未启动 R3。

### 2026-12-27 · M10 公交站表与步行距离独立校验

新增 `Tools/QA/check_transit.py` 与 `Tools/QA/test_check_transit.py`，按 [M10 公交站表与步行距离复核](Tools/QA/M10-公交站表与步行距离复核.md) 独立核对两岸 18 站站表、11 站 88 项步行距离、对岸停靠顺序、线路长度与班距。基线 `edaf101`，只读检查，未改动原图、完整版、补丁、站表、设计文档、M9 工具与历史报告、游戏代码或其他角色文档。

18 站站表中 17 站的字段与重算几何全部一致；88 项步行距离全部与表值一致，锚点 ST5 到 B12 的 6058 / 7048 与 ST6 到 B12 的 3288 / 4278 由输入推导复现。`far.route` 闭合后 16 条轴向路段总长复算 65000 cm，由路线推导的 18 条有向停靠序列与 `far.stopOrder` 完全一致，合法调头重复 3 处。ST17 港湾与站台相对 PK2 的水平间隔均为 200 cm。跨江线 L3 停靠点 ST4、ST10、ST9 均可到达，不含 ST17 且折线不经过 ST17。班距复算 136 秒、4 车、34 秒一班，与表内一致。两份输入的公交相关字段零差异。

检查器退出码 1：基线存在一处真实差异，`checks.stopRows[ST4].cap` 与 `stops[ST4].cap` 不一致，源值写明跨江线共用、候车 8 人，站表行仍是旧文本候车 6 人。按规则保留失败结果，未改数据，待裁定。另有 12 条待裁定项：班距按 9 站还是 18 条有向记录计（136 秒 / 34 秒对 199 秒 / 50 秒），以及 5 处 near 目标名称与源对象名称不同。

回归测试 33 组场景、99 项断言全部通过，自身退出码 0，临时副本已清理，两份正式输入 SHA-256 运行前后不变。`Docs/地图数据-20261226/merge_layout_patch.py --check-only --strict`、`scripts/test_merge_layout_patch.py`（284 项断言）、`scripts/check_docs.py` 与 `Data/validate_tables.py` 均返回 0。

核验期间远端新增 `8093329`（D4 状态栏、恢复提示与界面验收标准），只改动 `35-UI规范.md` 与本文件，两份输入未改动，当前版本重跑结果相同。未接手 GLM D4 或 Kimi 的工作，未启动 R3，未进入 UE。

### 2026-12-27 · GPT · M10 公交站表裁定与数据复验

按用户确认修正 ST4 站表为候车 8 人，保留北岸线与跨江线错峰共用 1 个公交位、另设 1 个三轮位。对岸线按 9 站每站每圈双向合计 7 秒估算，维持约 136 秒一圈、34 秒一班。F02、P01、M03 保留步行落点显示名。同步底图、完整版、严格校验报告、20 第 3.11 节和 22 第 4.4 节。

[补充验收](Tools/QA/地图整改验收.md)通过。两份输入均核对 18 站、88 个距离值，公交检查器 0 错误，12 条提示已按裁定核实。地图严格校验、M9 的 284 项断言、文档与数据检查通过，逻辑回归 66 个编号通过。M10 原测试在历史输入上通过，新输入有 9 项旧报错预期失效。临时副本更新预期后 99 项通过，旧差异仍可检出。正式工具待 M11 返修，未做 UE 实测或 R3。

### 2026-12-27 · GPT · GLM D5 四维状态与示范日审定

GLM 原稿经 GPT 修订后通过文档验收。仅合入 `08-核心系统深度设计.md` 第 1.1、1.3 节及第八、第九节各两行。区分警戒、恢复建议和结算。低状态多项只扣一次工资，过劳与生病另行连乘，生病只对工资打五折。保留精细操作、技能经验和好感度等设计目标。

第七节只审计，原文未改。复算 12 行，表列 348 − 58 = 290 元。精力 30 和 28 均低于 40，28 在所有合法上限下都警戒。06:00 起床、恢复截断、工单与摊位费用等仍需核实，示范日未通过玩法验收。D6 交 GLM 只读审校第七节，由用户转交。

GPT 运行 `Tools/LogicHarness/build.sh` 返回 0，66 个编号通过（新代码 25、仅旧原型 41，另 39 未完整覆盖）。临时副本核对 8 种工资组合、10 组工时边界、跨日病期及警戒与恢复建议，均通过。文档、数据与改动范围检查通过。未做 UE 界面实测，未启动 R3。

### 2026-12-27 · GPT · room22 餐厅双层布局定稿

按用户确认将一楼改为 4 桌 16 座，左后楼梯、右后取餐口。二楼保留 3 间包间和酒席厅，采用每间双人桌、酒席厅两张四人圆桌，共 14 座。更新 `14-室内空间设计.md` 第七节、[双层平面图](Docs/JiangAn-玩法与剧情扩展-20261226/room22-餐厅双层平面.svg) 和 `05-Kimi建模清单.md` 第 74 项。保留 N04 外部尺寸与门点、四项交互编号及原有价格和效果。

只读复量现有 `room22.glb`，整体高 320 厘米，未见独立二楼。追加圆桌和四椅静态约 174×183，沿各椅离桌方向拉出 20 厘米后约 202×211。按 220×220 和 120×240 分别留出四人组和双人组空间。两层 9 组外框无重叠，门前 200×300 留空。按 1 厘米网格和半径 45 厘米的圆形占位检查两层各 8 条路线，均可达。图文、文档引用和数据检查通过。Kimi 待按第 74 项返修，未修改 GLB 或模型清单，未做 UE 实测，未启动 R3。

### 2026-12-27 · GPT · MiniMax M11 公交校验返修与验收

以 `60b4ad8` 为基线复核 [M11 报告](Tools/QA/M11-公交校验器返修与复验.md)。MiniMax 九项返修在原 61 组、250 项断言内通过。GPT 另测 275 个结构变体，修正其中 26 次未捕获异常，校正缺失方、矩形与名称判断，排除崖带误覆盖并补测 1 厘米连接道缺口。最终 `Tools/QA/check_transit.py` 和 `Tools/QA/test_check_transit.py` 通过工具验收，共 72 组、322 项断言。历史 `b8f6e64` 仍仅报两条 ST4 容量错误。

正式输入各核对 18 站、88 个方向距离，错误与警告均为 0，合计 12 条说明。两份地图哈希不变。严格只读合并、M9 的 284 项断言、文档和数据检查通过。M12 交 MiniMax 核对北岸与跨江线 L3 线路和计时。未做引擎实测，未启动 R3。

### 2026-12-27 · GPT · GLM D6 第 35 天示范日审定

GLM 交付稿经 GPT 修订后通过文档验收。仅修订 `08-核心系统深度设计.md` 第七节，保留历史表头和 12 行原文，D5 其他条目不变。四项相邻变化和现金累计复算无误。表列差额 290 元，缺少合并工单、结算状态与实际费用，不能确认正式净收入。修正时刻混用、恢复上限与跨日判断。06:00 越出日历范围，精力降至 28 必警戒，原例未达到「一天节奏成立」标准。

GPT 在隔离副本运行 `Tools/LogicHarness/build.sh` 返回 0，66 个编号通过，另核对 84 组精力与结算组合、21 档体力上限下的睡眠和换日。文档、数据和改动范围检查通过。未实测完整示范日或 UE 界面。D7 交 GLM 只读审校消耗、恢复与场所依据，未启动 R3。

### 2026-12-27 · GPT · MiniMax M12 北岸与跨江线计时复核审定

MiniMax 原稿经 GPT 修正后通过静态验收。新增 `Tools/QA/check_route_timing.py`、对应回归及 `Tools/QA/M12-北岸与跨江线线路计时复核.md`。修正同删站、错序、站位偏移漏报及异常输入处理。M12 共 66 组、273 项断言通过，M11 的 72 组、322 项与合并回归 284 项通过。严格只读合并、文档和数据检查通过，两份输入哈希不变。

北岸每向 31100 cm，按中途 7 站估算约 84 秒。L3 每向 13150 cm，另计回转 800 cm。两图合计 0 错误、4 提示，分别涉及回转实际轨迹和整圈 72 秒的推导依据。保留地图与参数，M13 交 MiniMax 只读核对 BR1、引道和 L3 分段。未做 UE 实测，未启动 R3。

### 2026-12-27 · GPT · GLM D7 消耗与恢复场所审定

GLM 稿经 GPT 修正后通过文档验收。仅修订 `08-核心系统深度设计.md` 第 1.2 节和第二节，保留 12 个行为的理论增减、11 条服务及 D5、D6 其他内容。按 `20` 补旅社每日心情 +4，区分状态方法、训练与场所结算。B01 商品绑定、B13 短休资格、咖啡附加效果、健身原设与 R2 的差异均保留说明，未改正式数值或用例。

11 条服务按编号去重为 10 处，55 对未见效果、费用和耗时完全相同。B13 资格待定，不能据此确认两处饱腹恢复可用。第九节前两项只审计。隔离运行 `Tools/LogicHarness/build.sh` 通过 66 个原有编号，另核对吃面与睡眠 72 组、健身 144 组及租房、换日、晨练、读书和封顶边界。文档、数据及范围检查通过。D8 交 GLM 只读审校上限成长曲线与训练时间。未实测 UE 或完整场所交互，未启动 R3。

### 2026-12-27 · GPT · D7 场所与消耗裁定定稿

按用户确认将日常服务写入 `20` 第 3.2、3.12 节，修订 `08` 第 1.2、二、七、九节及关联文档。B01 默认 I01 一碗面 12 元、饱腹 +30。I04 一顿好饭仍属 S22 餐厅。I11 咖啡只补精力，B10 成功训练 1 小时。B14 山顶长租合付 640 元，长租与自住房每日共享一次短休。同步吴姐楼层台词、借宿过场、洗浴含票与恢复互斥、雨天观景、KTV 续时和引导预算。D6 历史表原样保留，早餐与咖啡另作单项复算。

验收核对 12 个行为、11 条代表服务、55 对比较、4 种居住地点和 9 项商品效果。隔离运行 `Tools/LogicHarness/build.sh` 通过 66 个原有编号，额外验证 72 组吃面或睡眠、144 组健身、5 组租金及 6 档手艺伙食与时钟边界。文档、数据和提交范围检查通过。未改 R2 源码、正式数据、地图、用例或 M13 文件。未实测完整场所流程或 UE，未启动 R3。

### 2026-12-27 · GPT · M13 跨江大桥与 L3 分段复核

MiniMax 原稿经修正后验收通过。审定 `Tools/QA/check_bridge_route.py`、`test_check_bridge_route.py` 与 `M13-BR1与L3分段复核.md`。补查站点引用、引道高程、整圈与班距、极端数值和两份输入的关联字段。错车道或桥段重叠时停止相关计时。两份地图均为每向 13150 cm，其中桥区 6200 cm。整段 BR1 限速与仅主桥限速的双向匀速对照为 40.2444 / 35.8 秒。两端直线下界 600 cm、设计回转 800 cm 和整圈 72 秒仍分开记录。

M13 正式输入 0 错误、4 警告（两类问题各两份），61 组 362 项断言通过。M12 66 组 273 项、M11 72 组 322 项、合并回归 284 项及严格只读合并、文档、数据检查通过。两份地图 SHA-256 未变。M14 交 MiniMax 复核桥头斑马线、让行区与停车位。未改正式地图、玩法或前轮工具，未启动 UE 或 R3。

### 2026-12-27 · GPT · M13 跨江线四项裁定定稿

按用户确认修订 `02`、`20` 第 3.11 节、`22` 第 4.4 节及地图初版的现行说明，更新 M12、M13 检查器、测试和报告。L3 每向 13,150 cm，两端回转预留合计 800 cm，整圈 27,100 cm。ST4 按计划周期 72 秒、2 车错峰、班距 36 秒调度。BR1 含引道限速 500 cm/s，X4、X5 入线前 300 cm 开始减速，穿越限速 300 cm/s，遇人停车。双向平面匀速对照 40.2444 秒。四次减速与穿越多约 2.2 秒仅为条件估算。按主桥分段复算将 `02` 的纵坡说明同步为 10.8%。

两份正式输入的 M12、M13 均 0 错误、0 警告。M12 74 组 315 项、M13 69 组 408 项、M11 72 组 322 项及合并回归 284 项断言通过。严格只读合并、文档与数据校验通过，两图 SHA-256 未变。实际回转、站停、让行与班距待引擎验收。未改地图数据、玩法或 M14 交付文件，未启动 UE 或 R3。

### 2026-12-27 · GPT · M14 桥头通行与让行静态复验通过

修订 MiniMax 交付的检查器、回归脚本和复核报告。补查双向逆行、站序及空站表，按行进顺序核算 X4、X5 的四次穿越，每次 300 cm。上行 X5 入口前 300 cm 全在主桥，按第 22 号文档取最低限速、同段只计一次。对岸含 ST17 共 10 条斑马线。PK1 到 ST4、PK2 到 ST17 的港湾与站台水平净距分别为 150、200 cm。

12 条命令均通过。M14 为 0 错误、2 条警告，两份输入各缺一处 PK1 直入坡口证据。M14 回归 60 组 421 项，M13 69 组 408 项，M12 74 组 315 项，M11 72 组 322 项，合并回归 284 项。严格合并只读复验、文档与数据校验通过，两份地图 SHA-256 未变。建议沿用道路绕行，未验证实车直入、动态让行或调度。未启动 UE 或 R3。

### 2026-12-27 · GPT · D10 特殊场景与收藏首摆定稿

按用户裁定，在 `20` 第 3.13 节定稿，联动 `00`、`02`、`03`、`08`、`30`、`31`、`35`、`36`、`37`。看江、日出、夜市共用每日首次有效体验，每次心情上限最多 +2，每周目 10 次。不同收藏内容首次合法摆放 +1，每周目 20 次。实物占位、来访当前计数、周目已奖内容分开核对。保留第 31 号文档 D8、D9 已审校的训练曲线、时间预算和成长排期。第 72 天到 120、第 90 天到 150 为条件算例。

`python -X utf8 scripts/check_docs.py`、`python -X utf8 Data/validate_tables.py` 通过，105 个测试编号保持不变。按正式表复算 8 个日终节点和 7 类陈列加成。临时副本运行 `Tools/LogicHarness/build.sh` 通过原有 66 个编号用例，另核对 3,696 种奖励次数组合、90 天排期、7 个存读节点、149 封顶实加 1 和零增量不计次。原 R2 经济流水一致。

只提交文档。JA9 来源计数不能单独证明同日、同内容去重。实际触发与存读联验未执行，一周目 20 项供给及载体、费用约束交 D11 只读审校。未启动 R3 或 UE。

### 2026-12-27 · GPT · 原 Kimi 的后续美术任务全部移交 MiniMax

更新入口、角色任务书、原画与建模清单、第 34 号分工和第 36 号验收。Kimi 停止接单。MiniMax 承担全部后续制作、维护、返修、独立骨架、蒙皮、预览、清单和 UE 批量验证，原核验职责保留。GPT 最终复核。M15 单独交验，M16–M20 按接收、人物、宠物、全量整理、K7 批量验证推进。

只读对照 13 个区间的外置交付记录，157 个正式 GLB、12 组 UI 主文件的摘要与交付清单一致。仓库总清单仍为空。人物与建筑 N01–N09 重号须按序号分开。26 个人物各有 23 个关节，其中人物序号 2、22 只由 ball_r 驱动。12 只宠物均缺少皮肤绑定。38 个角色独立驱动及全量 UE 检查未验收。仅变更分工与验收文档，未改资产、清单数据、M15 交付或游戏代码，未启动 UE 或 R3。

### 2026-12-27 · GPT · MiniMax M15 两岸站点过街与候车衔接复核修订后通过

每图 23 条横道、253 对矩形，唯一正面积交叠为 ST9.cross 与 X3 的 140×600 cm，二者并集 276,000 cm²。每图 36 个站点端头中，1 个直接相接、3 个受车位影响、14 个需沿步行带绕行、18 个缺证。港湾共边不证明直达站台，水平间隙不代表实际步行距离。

修正缺边界、异常类型、同错双图及单图偏移的诊断，补查跨路配对与站台投影。14 条验收命令通过，M15 回归 32 组 144 项。两图合计 0 错误、20 警告、12 条未验证项，输入摘要未变。保留 M14 的 PK1 提示。只验收工具与报告，未裁定地图整改，未改地图或启动 UE、R3。

### 2026-12-27 · GPT · M15 四项地图整改定稿

X3 引用 ST9.cross，两岸与桥头合计 22 条实体。东移 V1、W3，分层统一下车点尺寸，ST5、ST6 返程中心贴路调整。更新 ST9、ST5、ST6 站表。登记 36 个连接端与 W01 接入区，移出 ST12 站台内树点。同步底图、严格合并产物、SVG 及第 20、22 号文档。公交线路、站点中心、班次不变。

M15 回归 37 组 250 项，M14 回归 61 组 425 项，14 条验收命令通过。保留 PK1 坡口提示，导航与动态遮挡另验。详见 [地图整改验收](Tools/QA/地图整改验收.md)。未启动 UE、R3，未混入美术和收藏审校稿。

### 2026-12-27 · GPT · M16 美术资产只读接收盘点通过

归档 MiniMax 的[复核报告](Tools/QA/M16-美术资产接收复核.md)和[逐项对账表](Tools/QA/M16-资产对账.csv)。189 行中 169 项正式文件的摘要与大小一致，另列 16 个非正式文件及 4 张天气分图。复查正式序号、预览、12 组人物绑定矩阵及宠物候选源。序号 74 按场景实例比清单多 288 面，保留原值待查。

M17 交 MiniMax 逐人核对 26 人独立绑定，优先处理 2、22 仅右脚掌有正权重的问题。12 只宠物待 M18。未改动模型、正式清单或逻辑，未执行 Blender 姿势测试、UE 导入或 R3。

### 2026-12-27 · GPT · D11 一周目收藏供给与首摆可达性审校通过

单独归档 GLM 返修、GPT 复核的 [D11 审定稿](Docs/交接/审校/D11-一周目收藏供给与首摆可达性审校.md)。核对 90 天标准流水、10 个节点和 3 种购买顺序。分批购置下，第 85 天期初 7,768 元、日终 8,300 元，均未计新增夜市、取物和误工费用。仍按实际时点核验 8,000 元支付能力。

当前材料缺少逐件取得、留存和同档首摆证明。四鱼、四书及六个照片主题即使全部成立也只计 14 项。D12 交 GLM 只读推演补足供给的候选方案、开销和排期。未将候选文字写入正式设计，未改数值、数据或代码，未启动 R3。

### 2026-12-28 · GPT · D11 收藏供给定稿并冻结

按用户决定更新 20 第 3.14 节、30 第 4.2 节、31 第 4.2 节及对应场所、界面和验收描述。6 个照片主题、4 部影片、6 种花、4 个自购书名组成 20 项，鱼、娃娃、纪念品可替换。复算 90 天流水与 8 次腾位。D12 的 8,105–8,150 元对应第 85 天日终五笔夜市，期初四笔仅 7,585–7,621 元。第 90 天含一次额外索道为 8,134–8,179 元。未改表或启动 R3。机位、排片、到场和存读留给后续实机验证，不再扩写审校稿。

### 2026-12-28 · GPT · 滨江步道本地 Win64 试玩

工程里程碑及派工见 [34 前两节](Docs/JiangAn-玩法与剧情扩展-20261226/34-分工与交接.md)。本地与远程只见 main。原 Content 和五组旧表现层源码未恢复，使用 Entry、RiverMode 和引擎内置形状。M17 自检 9 人通过、17 人未通过，陈伯另有可见拉伸。未签收正式资产，未进 K7 或 R3。

- M0 已在 UE 5.9.0 构建编辑器和 Win64 Development，加载 12 表。M1 用 D3D12 离屏检查清晨和夜间中文界面，远处面馆标记与右上栏部分重叠，留待实玩调整。
- M2–M3 通过当前街区的自动路线。解压副本使用引擎模拟按键，空档起步、步行到五处、重复领薪拦截、手动存取、23 点返回、取消再确认过夜。两次退出重启后分别为第 2 天 104 元、第 3 天 152 元，陈伯好感 2、4。另验零现金零饱腹时借宿、派单、买面。逻辑回归 66 项通过。
- M4 已生成本机可启动包，用户确认已试玩。连续两天的人工操作、异常操作及其他目标机的验证范围尚未确认。暂用旧原型班价、单街坊好感和独立 Quay.ja9 档，未接全城和正式角色。证据在本地 Saved 下的 QuayPalette.log、QuayDay1.log 至 QuayDay3.log，试玩目录 JiangAn-Playable。

### 2026-12-28 · GPT · 试玩 02 · 鼠标和独立面板

按试玩反馈新增鼠标行走、地点牌、可选行动、消息回看和三个独立存档位。右键或 Q 返回，保存、覆盖和读取需要确认。旅社先写入次日进度，失败则留在当天。UE5.9 编辑器及 Win64 解压副本的 HUD 点击测试走到次日 104 元，旧测试档在第一格取消覆盖、另存第三格后字节一致。按键测试采用 1–3 读取、4–6 保存。实体鼠标、其他目标机仍待体验，陈伯在部分角度会被右侧栏遮挡。

### 2026-12-28 · GPT · 试玩 03 · 训练与室内

用户已完成试玩 02，反馈没有问题。第三版在滨江步道开放 B10 半坡健身房、B11 书局二楼和 P01 晨练，复用 R2 状态、每周次数和成长额度。两处建筑用试玩街区的临时入口，固定室内视角，打开行动栏时镜头让出右侧。正式地图未改，晨练不另加时段限制。训练按行动结算，暂无专项动作。

UE5.9 编辑器和 Win64 解压包走完首日及次日训练。周内体力和精力上限从 100 升至 106、104，额度耗尽后未再消耗时间与状态。第二版测试档在新版书局保存、重启后续读，保留原槽。独立目录及压缩包在本机 Saved，压缩包无存档。未接入 M17 资产，未开启 R3。

用户已完成试玩 03，反馈没有问题。合并提交试玩 02、03 的街区工程和使用说明，试玩包与存档仅保留本地。

### 2026-12-28 · GPT · M17 第二轮复核（试玩 02 期间）

M17 第二轮两套 GLB 与源文件摘要一致，候选各有 22 根正权重骨。主角迈步计数改善，侧视下摆疑似分离。陈伯正式版单骨问题已核实，候选抬臂黑膜仍在。只复修这两处，见 [MiniMax 交接](Docs/交接/04-MiniMax.md)。未切换正式引用、未导入 K7、未启动 R3。

### 2026-12-28 · GPT · R3-A 商品与背包开发预览

试玩 02、03 已推送 27469a7。用户要求 R3 全部开发完成后统一验收。当前仅 R3-A，本地试玩 04 不作阶段签收，未开 R3-B。

- Source/JiangAn/Systems/ItemSystem 与 QuayMarket、QuayHUD 接入五类商品、书花分项、装备替换、凭证、满包保护和 JA9 持久化。使用集市临时柜台。27 与 Data/items.json 的 I20 旧价按 20 第 3.2 节、28 同步为 45 元。衣鞋手外另设随身位，E12 加 2 格且不突破 12 格。工作服的效率折算为搬货工资加成，与既有倍率合并后取整。未列耗时的已开放即用消费暂按半小时。
- 开发自检运行 Data/validate_tables.py、Tools/LogicHarness/build.sh（含 test_items.cpp）、UE5.9 编辑器编译与隔离 HUD 路线。独立 Win64 由第四版 ZIP 解压，读取第三版书局测试档，104 元购书后 96 元，另存第三槽再读取，原测试档字节未变。日志在本机 Saved/Quay4Harness.log、Quay4Run.log、Quay4Stage.log、Quay4Upgrade.log。
- 未接入住宅储物、其他未开放场所、完整委托、钓鱼与加工。T-ITM-003、005 仅检查商品侧接口，T-ITM-008 随住宅储物接入，R3 全阶段统一验收。未替换正式美术资产。

### 2026-12-28 · GPT · R3-B 住宅、贷款与储物开发自检

- 按用户裁定，一周目三套住宅可出租，东岸别墅留到二周目。月租从次日按 30 天分摊，各房单独记余数。购房满 30 天首次还款，先收租再按 27、28、29 顺序还款。余额不足保留欠期，每次换日整期重试，也可手动补交，不加罚息。
- 在旅社吴姐处临时代办长租、购房与管理。码头临时送货班补东岸声望入口。三处住宅可走入、搬家、休息和过夜，云栖阁楼可上二楼。长租柜到期只取不存。自有住宅毛坯不开放简装柜，未启动 R3-C。
- 本机 UE5.9 编辑器编译通过。隔离测试预置 12000 元、东岸声望 2，实机通过送货达标、长租、柜内存书、按揭和全款购房、退住转租、过夜及读档，次日回到阁楼二楼，结余 2326 元。此路线不代表自然开局购房速度。Tools/LogicHarness/build.sh 共 79 个编号通过，覆盖 90 日租金、欠期和补交。日志见 Saved/Quay5Editor.log、Quay5Harness.log、Quay5Run.log。
- 本地试玩包 04 仍为 R3-A。R3 统一验收待开发完成，未另做分段签收。

### 2026-12-28 · GPT · M17 两名角色改为 UE 联合排查

- 复核 MiniMax 第二轮定向返修第 11–15 节。两套 round2fix 源文件与 GLB 摘要匹配，主角下摆长条和手侧碎片、陈伯右腋大片黑膜已改善。停止独立批量返修，暂不签收，不覆盖外置正式版，不替换游戏占位角色。
- 本机 Saved/M17Probe 独立项目试导两套候选。各自生成骨骼网格、独立骨架（23 骨，源文件有 22 根带正权重）、物理资产、材质和三张纹理。原件高度 1.70 / 1.72 厘米，另试主角仅调整父子层级仍异常。UnitSource 副本统一骨架单位、同步换算逆绑定矩阵，几何与权重未改。重导实测高度 170 / 172 厘米，未复现手臂物理体缩放警告。复现入口见本机 normalize.py、verify_bind.py 和 unit.json。
- UE5.9 无画面模式对 LOD0 用 ComputeSkinnedPositions 做站姿、主角两相迈步、陈伯左右各抬臂 60 度的 CPU 蒙皮对照。校正后手腕与两侧袖下抽查的同位点分别相距 12.48、22.90、21.77 厘米，仅用于定位，不能等同画面可见裂口宽度。陈伯右侧还出现三角面最长边由 0.15 拉到 21.78 厘米。定位点与下一步见 [MiniMax 交接](Docs/交接/04-MiniMax.md)，本机保留 AltSkin.log、measure.py、seams.txt。未做正式动画、渲染或 K7 批量验收。

### 2026-12-28 · GPT · R3-C 家居开发启动

- 已推送 R3-A/B 集成 d758778、分工与 M17 交接 d60b961，核对 origin/main 一致。未上传本地包、二进制模型、独立诊断工程或未签收的 M17 三份原稿。本节记录其后的本地工作。
- HomeSystem、QuayDecor 和住宅、背包界面已连通。三宅按差价升级，20 件家具按户购置与收放，定制可切换四种配色。柜子分户，摆好衣柜增至 40 格。每座收藏架按 6 位结算，阁楼第二座另购，陈列移走实物，首摆按内容记录，撤下优先背包再本宅柜。收载体前需先收回相关物品。
- 暂用引擎基本形体和固定位置，阁楼部分家具在二楼。静态心情按当前住处换日结算，进门奖励每日一次，床和窗帘计入睡眠体力。陈伯宴请沿用 40 元与交情 +2，暂用半小时、每日一次。来访只取一条符合条件的评价，依次优先满八件、鱼、画、书架、基础评价，交情最高 5。来访先用消息与标记，未做上门演出。影院暂设 10、13、16、19 点两厅轮映，集市代办。后三处照片等待章节信号。鱼、娃娃、纪念品仅有陈列接口和测试样品。烹饪和保鲜预留接口，夜间未单设环境扣心情。未开 R4。
- Tools/LogicHarness/build.sh 86 个编号通过，含 T-HOM-001 至 007。第 70–90 天同档测试预置现金、对岸声望和章节完成标记，每天经 JA9 保存重读，20 项首次摆放、8 件入柜、12 件在架。另付精装 2000、家具与定制补差 2670、电影书花 182 元。未模拟自然开局或交通开支。
- JiangAnEditor Win64 Development 编译通过。-QuayDecorTest -QuayCapture 用独立槽位，预置 18000 元、对岸声望 3、交情 4、书与牛奶，全款买入并入住阁楼后走 HUD，拍照、观影、装修、摆放、储物、邀请陈伯、过夜及读档。次日 07:00 余 9045 元，心情上限 113。日志在本地 Saved/Quay6Harness.log、Quay6Editor.log、Quay6Run.log。R3 仍在开发，未分段签收，车辆、宠物与完整供给联验待后续。

### 2026-12-28 · GPT · R3-D 车辆与宠物开发启动

- 本地在 R3-C 之上接入江畔集市车行、宠物店、实物预览、照料、两桥间的临时滨江路线。9 车型、12 种宠物读取现表。车钥匙使用 V04，停车、行驶方向、载货、维修、宠物等候点和照料状态随 JA9 保存。按 V 或点击车与宠物，详见 README。第 23 天前提示开销，不硬锁购买。
- 试行口径为一车一宠。维护按 23 与 cars.json 的 1–14 元逐日收取，停车照收，不足时保留欠费并停驶，可补交。宠物心情按品种加亲密档，橘猫另加 1，喂食时扣口粮。自驾送货暂用 4 小时体力委托，超过 2 箱每箱另加 5 元，边牧耗时按半小时取整。高档车声望先按明确车型购入加成处理。上述口径待统一核定，未改设计表。
- UE5.9 JiangAnEditor Win64 Development 编译通过。-QuayTravelTest 预置第 23 天 5000 元，买紧凑型 SUV 和柯基，摸头、喂食和玩耍，北桥头装 4 箱，坡道保存、下车再读档，南桥头交货到账 72 元。旅社过夜后重读为第 24 天 4315 元，车停南端，宠物饱食度 70、亲密度 2。从北端步行找车，开回北端后模拟倒车、换道和撞墩，扣 20 元并复读验证当日停驶。独立测试槽与玩家档分开。-QuayUITest 原街区路线通过，次日 37 元，背包 1/10。Tools/LogicHarness/build.sh 通过 88 个编号。日志在 Saved/Quay7Editor.log、Quay7Run.log、Quay7UI.log、Quay7Harness.log。
- 当前使用临时车道、拦车墩与引擎基本形体。正式地图、EV4、交通参与者碰撞、天气、仓储损耗与约会特性尚未联动。暂不等绑定模型。下一步从新档串跑 R3 各系统，重点查每天只结一次工钱、住处按揭与用车养宠同时扣款、旧档兼容和收藏供给。未启动 R4，未分段签收、打包或推送。

### 2026-12-28 · GPT · R3 规则定稿与统一验收

- 用户确认同时一车一宠、逐车每日维护 1–14 元、陪伴按品种加亲密度档并计橘猫额外 1 点、成功交货超出 2 箱每箱加 5 元。15、20、23、37 同步，36 与覆盖矩阵记录本次结果。规则定稿与工程实现分开提交。
- [R3 统一验收](Tools/QA/R3-验收.md)通过 17 项和 23 个 R3 用例。逻辑合计通过 88 个编号。同档 40 元开局按条件排期跑到第 90 天，20 项首摆、8 件入柜、12 件在架，月供扣 400 元，余额 7392 元。章节、交情和特殊场景条件为测试输入。
- 编辑器和 Win64 Development 已编译。首次烘焙使用 -SkipCookingEditorContent 导致 Landmass 缺材质，取消该参数后全量烘焙通过。试玩 05 解压副本通过家居与车宠连续三天、往返运输和碰撞、住宅和原街区背包四条路线。复读试玩 04 测试档和独立体验档均通过。试玩包在本地 Saved，不上传。三份未签收 M17 原稿未纳入本批。M4 人工试玩待反馈，未做 R4。

### 2026-12-29 · GPT · 试玩 05 反馈与 R4 开发中

- 进健身房和书局、完成室内训练或读完背包书籍时只记日志，训练失败原因显示在操作面板。UE5.9 的原街区走查从 40 元开局到次日进入第二章，连续训练、额度和读档通过。已发出的试玩 05 包不变。
- G 打开生活面板，按表选择烹饪、种植、钓鱼、采集或修理。用户确认每次分别消耗体力 2、1、0、8、6，用时 30、30、60、120、60 分钟。制药 30 分钟暂沿用采集线体力值。红烧肉材料合计 23 元，只扣材料。12 张主表保留，人物配置独立加载，存档延用 JA9。
- N 打开街坊，菜单里可查看「这一章」。按 11、12 录入 25 人、125 节支线和 380 句对话，17 的江雪单列二周目标记。接入聊天、帮忙、宴请、旧渡口任务、开摊分支及主动选择结局。A 采用 20、21 确认的购房加管家交情 3，C 要求手艺 8，一周目上限仍为 7。
- 开发回归共通过 105 个编号。逻辑路线从 40 元开始，每夜存读档，第 28 天手艺 3、修理结算后余额 1940 元，沈师傅五节完成，寄信可选，取消后保留现金。该路线在逻辑层执行，未在 UE 内连续跑 28 天。UE 独立测试槽走查烹饪、进食、钓鱼、聊天、帮忙、取消离开和读档。开发日志在本地 Saved/R4Editor.log、R4Training.log、R4Activity.log、R4Harness.log。
- 联调临时处理包括沿用旧渡口学徒和人物事件涨手艺、帮忙复用旧版一小时和体力 5、街区现有站点代接场所、鱼饵按候选鱼轮换。对岸交货只计到访，不据此开放索道与桥上照片。仍须接入技能加权与钓鱼概率、旧竿和江团、实际场所事件与恋心推进、后三章分支和二周目条件。尚未统一验收 R4，未启动 R5，未打包或推送。

### 2026-12-29 · GPT · R5 表现层启动

- 按 01 与 36 的顺序，先编译五组最小实现，再接入现有 UE 小街区。TownStage 管理场景，Chongqing 接入原有时间和天气光照，TravelerSkin 用内置几何和分关节动作，Studio、PhotoStage 负责取景。正式角色与宠物未替换，K7 未签收。临时旅人侧面可见肩带上端略离衣服。
- 街区按 P，或在菜单、集市照相馆点「旅人留影」。鼠标可换景、切姿势、旋转、缩放、保存、返回。键盘 1–3 切船厂、江景、茶坊，K 切站立、走、跑，H 侧身，Z/C 转镜头，滚轮缩放，F 或空格保存 PNG 到 Saved/Screenshots 下的平台目录。沿用原照相馆的背包收藏照和章节条件，留影仅导出图片。
- UE5.9 编辑器与游戏目标 Win64 Development 编译链接通过。用 -QuayStageTest 在独立槽按按钮走查三景四姿势和镜头调节，检查出片、回菜单、回街区、角色位置与镜头复原，以及首日 7 时、40 元和空背包保持不变。已目检 1280 × 720 取景界面及无界面原片。本地日志为 Saved/R5Workspace.log、R5FinalGame.log、R5Photo.log。
- 街区走查到第 2 天，健身和读书后体力上限 106、精力上限 104。另一独立槽完成烹饪、进食、钓鱼、聊天、帮忙、取消结局和存读档。Saved/R5Street.log 与 R5Activity.log 都有通过标记。三条离屏走查均以 0 退出，沙箱限制 UE 写入 MachineId，未改系统权限。
- R4 余项仍按上一节联调，未统一验收。R5 尚未做目标机性能复核与独立包试玩。

### 2026-12-29 · GPT · R4 / R5 东翼钓场与街区联调

- 滨江公园办钓鱼证，G 选玩法或 N 选街坊，自动走到站点后可直接继续原操作。V → 步行至南桥头 → 东翼钓场。渔具亭和八处钓位按 02 设置，点钓位自动走，F 或鼠标下竿、绿区起竿。桥头退出后可存读档。钓场场景沿用临时几何角色。
- 29 已记录钓率和东翼首条鱼敬重 +2 的定稿。绿区宽度体现读书加成。普通饵和单竿活虾分开结算，普通饵一次扣一次用量。换日按 05 各季降雨比例和游戏日确定雨天，昨天的雨先结算种植，暂未接入完整天气效果。清晨鲤鱼窗口暂取 7–10 点，傍晚 17–20 点，夜钓从 18 点开始。
- 逻辑回归 105 个编号通过。40 元新档按每日码头打工、夜钓卖鱼、聊天、付房费及存读档，第 29 天好感 80，领旧竿，换日后仍持有，现金 1785 元。另测空竿、每日首条鱼、日上限、读档防重复、雨天活虾和江团不占图鉴。
- UE5.9 离屏独立槽预置钓鱼证、雨夜、高好感和固定随机种子。从南桥头进场，买票、租竿、购饵、钓鲶鱼、完成五节、还竿退押金、卖鲶鱼、旧竿钓江团、返回和存读档通过。原街区与生活路线也通过。见本地 Saved/PierHarness.log、PierRoute.log、PierStreet.log、PierActivity.log。29 天路线只在逻辑层执行。
- R4 仍需联调其他角色的场所事件、恋心、技能加权、后段章节与二周目。当前未统一验收或打包。

### 2026-12-29 · GPT · R4 与 R5 统一验收

- [统一验收未通过](Tools/QA/R4-验收.md)。R5 五组接口和 Win64 双目标构建通过，六条 UE 离屏路线通过。R4 通过 8/12，正常档可恢复，未提交或打包。
- 105 个用例编号的现有断言通过。独立运行 `bash Tools/LogicHarness/build.sh --r4-routes` 复现夜市提前结算、第九章跳步、小满还款不加恋心、异常过江计数未拒绝。先修后段章节、人物事件和读档校验，接通结局提示及二周目接手路径，并将残留常量按原值读表。

### 2026-12-30 · GPT · R4 / R5 统一复验

- [复验通过](Tools/QA/R4-验收.md)。R4 12 项与 R5 工程 6 项通过。修复夜市收摊、章节跳步、机位、人物事件、剧情存档和结局入口。用户定稿为 EK7/EK8 不另收租，结局 D 按四类 47 项，首次对应工作敬重 +2 共用单日上限。入口在菜单的「这一章」与「沿江行程」。
- 原有 105 个编号、30 项专项补测、编辑器和 Win64 游戏构建、七条离屏路线通过。40 元新档选择离开，从二周目手艺 0 开始，逻辑实测第 24 天确认接手并读档成功。UE 按钮走查另用独立测试槽，跨周目原档保留。见本机 Saved/Fix*.log。
- 下一步优先在已接入场景验证连续游玩、Win64 打包独立启动和跨日读档。关注站点交互向三维表现过渡。K7 正式资产、性能未签收。暂停重复模型报告，不上传试玩包。
