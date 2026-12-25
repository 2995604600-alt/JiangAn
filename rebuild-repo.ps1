# rebuild-repo.ps1
# 作用：把 JiangAn 仓库重建成"单提交、无重复资产"的干净仓库。
# 前提：forelseAI/ 已由你手动删除（本脚本只检查，不删除任何目录）。
# 用法：在仓库根目录（含 JiangAn.uproject）执行：
#       powershell -ExecutionPolicy Bypass -File .\rebuild-repo.ps1
#
# 注意：会删除 .git（历史）。历史不可恢复，推送前请确认。

$ErrorActionPreference = "Stop"
Set-Location $PSScriptRoot

if (-not (Test-Path "JiangAn.uproject")) {
    throw "当前目录不是 JiangAn 仓库根目录（缺少 JiangAn.uproject）"
}

# 1) 确认重复目录已删除
if (Test-Path "forelseAI") {
    throw "forelseAI 目录仍然存在，它与 ArtPreviews 完全重复，请先手动删除"
}
Write-Host "[1/3] 确认 forelseAI 已删除"

# 2) 丢弃旧历史
if (Test-Path ".git") {
    Remove-Item -Recurse -Force ".git"
    Write-Host "[2/3] 已删除旧 .git"
} else {
    Write-Host "[2/3] 无 .git"
}

# 3) 重建为单提交仓库并关联远端
git init -b main
if ($LASTEXITCODE -ne 0) { throw "git init 失败" }

git config user.name  "JiangAn"
git config user.email "jiangan@local"

git add -A
git commit -m "JiangAn: UE 5.9 source, design docs and reference art (clean single commit)"
if ($LASTEXITCODE -ne 0) { throw "git commit 失败" }

git remote add origin "https://github.com/2995604600-alt/JiangAn.git"
Write-Host "[3/3] 已生成单提交仓库并关联 origin"

# 核对
$fileCount   = (git ls-files | Measure-Object).Count
$commitCount = git rev-list --count HEAD
$gitSize     = [math]::Round(((Get-ChildItem -Recurse -File -Force .git | Measure-Object -Property Length -Sum).Sum / 1MB), 0)
$dup         = git ls-files | Select-String "forelseAI"

Write-Host ""
Write-Host "核对结果"
Write-Host "  提交数    : $commitCount"
Write-Host "  文件数    : $fileCount"
Write-Host "  .git 体积 : $gitSize MB"
if ($dup) { Write-Host "  forelseAI : 仍在版本库中（异常）" } else { Write-Host "  forelseAI : 未纳入" }

Write-Host ""
Write-Host "确认无误后强制推送："
Write-Host "  git push --force origin main"
Write-Host "  --force 会覆盖 GitHub 上的旧历史，不可撤销"
# 注：部分内容可能由AI生成
