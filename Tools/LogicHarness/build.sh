#!/usr/bin/env bash
# 编译并运行逻辑层测试（无需 UE）
set -e
cd "$(dirname "$0")"
OUT="${TMPDIR:-/tmp}/life_test"
g++ -std=c++17 -I shim -I ../../Legacy/Prototype/Source/JiangAn \
    ../../Legacy/Prototype/Source/JiangAn/Life.cpp test_main.cpp -o "$OUT"
cd "${TMPDIR:-/tmp}"
rm -rf Saved
"$OUT"
