#!/usr/bin/env bash
# 编译并运行逻辑层测试（无需 UE）
set -euo pipefail
cd "$(dirname "$0")"
root=$(cd ../.. && pwd)
work=$(mktemp -d "${TMPDIR:-/tmp}/jiang-an.XXXXXXXX")
trap 'rm -rf -- "$work"' EXIT
includes=("$PWD/shim" "$root/Legacy/Prototype/Source/JiangAn" "$root/Source/JiangAn")
sources=("${includes[1]}/Life.cpp" "${includes[2]}"/Core/*.cpp "${includes[2]}"/Systems/*.cpp "$PWD"/test_*.cpp)
if [[ ${1:-} == --r4-routes ]]; then
    sources=("${includes[2]}"/Core/*.cpp "${includes[2]}"/Systems/*.cpp "$root/Tools/QA/r4_routes.cpp")
fi
if [[ -n ${RAPIDJSON_INCLUDE:-} ]]; then
    includes+=("$RAPIDJSON_INCLUDE")
elif [[ -n ${UE_ROOT:-} || -d /d/ue/UE_5.9 ]]; then
    includes+=("${UE_ROOT:-/d/ue/UE_5.9}/Engine/Source/ThirdParty/RapidJSON/1.1.0")
fi

if [[ ${OS:-} == Windows_NT && -z ${CXX:-} ]]; then
    driver=$(cygpath -w "$PWD/compile-msvc.cmd")
    for dir in "${includes[@]}"; do printf '/I"%s"\n' "$(cygpath -m "$dir")"; done >"$work/sources.rsp"
    for src in "${sources[@]}"; do printf '"%s"\n' "$(cygpath -m "$src")"; done >>"$work/sources.rsp"
    cd "$work"
    MSYS2_ARG_CONV_EXCL='*' cmd.exe /d /c call "$driver"
else
    "${CXX:-g++}" -std=c++17 "${includes[@]/#/-I}" "${sources[@]}" -o "$work/life_test"
    cd "$work"
fi
./life_test "$root/Data" "${R2_REPORT:-r2-daily.csv}"
