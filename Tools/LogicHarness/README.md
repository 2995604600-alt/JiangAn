# 逻辑层验证替身

**这个目录解决一个问题：仓库编译不了，但逻辑层要能验。**

## 原理

`Life.cpp` 只依赖引擎的一小部分：`FString`、`TArray`、`FMath`、`FFileHelper`、`FPaths`、`IFileManager`、`FCString`、`FGuid`、`FVector2D`。

这里给这些类型提供**最小替身**（`shim/`），让 `Life.cpp` 能脱离 UE 编译并运行。

**替身不是 UE 的替代品。** 它只保证 `Life.cpp` 用到的那部分行为一致，不能用来跑游戏。

## 用法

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

=== ALL PASS ===
```

退出码 0。

## 覆盖范围

| 测试 | 覆盖 |
|---|---|
| `FLife::Test()` | 恢复建议、跑腿委托、开摊、修车、经济锚点、小票、存档兼容 |
| `FLife::RecoveryTest()` | 存档写入流程、五态恢复 |

**不覆盖**：渲染、输入、3D 场景、音频。那些要等补齐缺失文件后在 UE 里验。

## 重写时怎么用

1. 新系统写完，把对应的断言加进 `test_main.cpp`
2. 跑 `./build.sh`，返回 0 才算过
3. 断言的数字来自 `Docs/重写基准.md`，不要自己编
