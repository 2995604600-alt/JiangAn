# 逻辑层验证替身

同一次构建运行旧版 `FLife` 回归、R1 核心层、R2 状态与经济测试及 90 天模拟。存档在独立临时目录读写。指定 `R2_REPORT` 绝对路径可保留每日流水。

## 原理

`Life.cpp` 只依赖引擎的一小部分：`FString`、`TArray`、`FMath`、`FFileHelper`、`FPaths`、`IFileManager`、`FCString`、`FGuid`、`FVector2D`。

这里给这些类型提供**最小替身**（`shim/`），让 `Life.cpp` 能脱离 UE 编译并运行。

R1 编译实际的 `Source/JiangAn/Core/*.cpp`，用替身提供引擎类型和文件读取。UE 模块启动与资源打包仍需在引擎中验证。

## 用法

需要 Bash、C++17 编译器和 RapidJSON 1.1 头文件。Linux 可用 g++ 和系统的 `rapidjson-dev`。Windows 默认使用 Git Bash 和 Visual Studio C++ 工具，自动查找 `D:/ue/UE_5.9` 下的 RapidJSON。其他位置可设置 `UE_ROOT` 指向引擎根目录，或设置 `RAPIDJSON_INCLUDE` 指向包含 `rapidjson/document.h` 的目录。

```bash
cd Tools/LogicHarness
./build.sh
```

期望输出：

```
=== FLife 逻辑测试 ===

--- 分项 ---
Test():        PASS
RecoveryTest():PASS

--- R1 ---
 ...各表条数...
DataTable:     PASS
EventBus/Calendar: PASS
JA1-JA8 -> JA9: PASS
Save recovery: PASS
R2 growth, recovery, transactions, migration: PASS
...各路线实测摘要...
PASS T-ECO-001
...其余已执行的编号...

=== ALL PASS ===
```

退出码 0。

## 覆盖范围

| 测试 | 覆盖 |
|---|---|
| `FLife::Test()` | 恢复建议、跑腿委托、开摊、修车、经济锚点、小票、存档兼容 |
| `FLife::RecoveryTest()` | 存档写入流程、五态恢复 |
| `test_core.cpp` | 12 张表的读取、错误输入、事件订阅与取消、换日与季节、各版存档往返、坏档与写入失败 |
| `test_legacy.cpp` | 单独标识旧原型的 41 条行为断言 |
| `test_r2.cpp` | 周成长、警戒、恢复、开摊、结算、升级、过劳、合同、分红与存档续玩 |
| `test_simulation.cpp` | 保守、标准、扩张及两个对照情景，详见 [R2 验收](../QA/R2-验收.md) |

**不覆盖**：渲染、输入、3D 场景、音频。那些要等补齐缺失文件后在 UE 里验。

## 重写时怎么用

在已编译并调用的 `test_*.cpp` 函数中用 `CASE("T-模块-编号", 表达式)` 登记断言。新系统取值查 `20`，旧原型查 `Docs/重写基准.md`。在仓库根目录执行以下命令复查覆盖矩阵。

```bash
set -eo pipefail
mkdir -p Saved
(cd Tools/LogicHarness && R2_REPORT="$PWD/../../Saved/R2-daily.csv" ./build.sh) | tee Saved/R2-harness.log
python -X utf8 Tools/QA/check_coverage.py Saved/R2-harness.log
```

新增用例或断言位置改变时，核实差异后给最后一条命令加 `--write` 更新报告。脚本会拒绝重复编号、缺失的执行结果和未成功结束的日志。
