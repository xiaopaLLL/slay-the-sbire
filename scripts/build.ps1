param(
    [string]$Config = "Release",
    [string]$CocosRoot = $env:COCOS2D_X_ROOT,
    [switch]$Clean
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

if ([string]::IsNullOrWhiteSpace($CocosRoot)) {
    $CocosRoot = "D:\dev\cocos2d-x-3.17.2-full\cocos2d-x-3.17.2"
}

if (-not (Test-Path "$CocosRoot\cocos\CMakeLists.txt")) {
    throw "找不到 Cocos2d-x：$CocosRoot。请先运行 scripts\setup.ps1，或传入 -CocosRoot。"
}

if ($Clean -and (Test-Path "$root\build")) {
    Write-Host "清理 build/ ..." -ForegroundColor Yellow
    Remove-Item "$root\build" -Recurse -Force
}

Write-Host "配置 CMake（Win32 / Visual Studio 18 2026）..." -ForegroundColor Cyan
cmake -S $root -B "$root\build" `
    -G "Visual Studio 18 2026" -A Win32 `
    "-DCOCOS2D_X_ROOT=$CocosRoot"
if ($LASTEXITCODE -ne 0) {
    throw "CMake 配置失败（exit $LASTEXITCODE）"
}

Write-Host "构建 $Config ..." -ForegroundColor Cyan
cmake --build "$root\build" --config $Config --parallel
if ($LASTEXITCODE -ne 0) {
    throw "构建失败（exit $LASTEXITCODE）"
}

Write-Host ""
Write-Host "构建完成。运行：" -ForegroundColor Green
Write-Host "  .\scripts\run.ps1 -Config $Config"
