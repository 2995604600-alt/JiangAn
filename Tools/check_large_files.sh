#!/usr/bin/env bash
# 拦截大文件：任何超过 LIMIT_MB 的文件禁止进仓库。
# 用法：
#   ./Tools/check_large_files.sh          检查已暂存的文件
#   ./Tools/check_large_files.sh --all    检查整个工作区
set -u
LIMIT_MB=10
LIMIT=$((LIMIT_MB * 1024 * 1024))
cd "$(dirname "$0")/.."

if [ "${1:-}" = "--all" ]; then
    MAPFILE=()
    while IFS= read -r -d '' F; do MAPFILE+=("$F"); done < <(find . -path ./.git -prune -o -type f -print0)
else
    MAPFILE=()
    while IFS= read -r F; do MAPFILE+=("$F"); done < <(git diff --cached --name-only --diff-filter=ACM)
fi

BAD=0
[ ${#MAPFILE[@]} -eq 0 ] && { echo "大文件检查通过（无暂存文件）"; exit 0; }
for F in ${MAPFILE[@]+"${MAPFILE[@]}"}; do
    [ -f "$F" ] || continue
    SIZE=$(stat -c%s "$F" 2>/dev/null || echo 0)
    if [ "$SIZE" -gt "$LIMIT" ]; then
        MB=$(awk -v s="$SIZE" 'BEGIN{printf "%.1f", s/1048576}')
        printf '✗ %s  %s MB（上限 %s MB）\n' "$F" "$MB" "$LIMIT_MB"
        BAD=1
    fi
done

if [ "$BAD" -ne 0 ]; then
    cat <<'MSG'

提交被拦截：有文件超过上限。

美术资产（.glb / .uasset / 高清贴图）不要进仓库，
放到 C:\Users\mooni\Documents\kimi\Workspaces\3D资产素材库\glb
仓库里只放预览图（< 200 KB）和 模型清单.json。

详见 Docs/交接/03-Kimi.md
MSG
    exit 1
fi

echo "大文件检查通过（上限 ${LIMIT_MB} MB）"
exit 0
