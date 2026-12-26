# 逻辑层验证替身

同一次构建运行旧版 `FLife` 回归和 R1 核心层测试。测试在独立临时目录读写存档，不使用项目的 `Saved/`。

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
JA1-JA6 -> JA7: PASS
Save recovery: PASS

=== ALL PASS ===
```

退出码 0。

## 覆盖范围

| 测试 | 覆盖 |
|---|---|
| `FLife::Test()` | 恢复建议、跑腿委托、开摊、修车、经济锚点、小票、存档兼容 |
| `FLife::RecoveryTest()` | 存档写入流程、五态恢复 |
| `test_core.cpp` | 12 张表的读取、错误输入、事件订阅与取消、换日与季节、各版存档往返、坏档与写入失败 |

**不覆盖**：渲染、输入、3D 场景、音频。那些要等补齐缺失文件后在 UE 里验。

## 重写时怎么用

1. 新系统写完，把对应的断言加进 `test_main.cpp`
2. 跑 `./build.sh`，返回 0 才算过
3. 断言的数字来自 `Docs/重写基准.md`，不要自己编
