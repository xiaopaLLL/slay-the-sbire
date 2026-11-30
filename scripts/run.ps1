param(
    [string]$Config = "Release"
)

$ErrorActionPreference = "Stop"
$root = Split-Path -Parent $PSScriptRoot

$candidates = @(
    "$root\build\bin\$Config\EmberPath.exe",
    "$root\build\bin\EmberPath\$Config\EmberPath.exe",
    "$root\build\$Config\EmberPath.exe",
    "$root\build\bin\EmberPath.exe"
)

$exe = $candidates | Where-Object { Test-Path $_ } | Select-Object -First 1
if (-not $exe) {
    throw "找不到 EmberPath.exe。请先运行 .\scripts\build.ps1 -Config $Config"
}

Write-Host "启动：$exe" -ForegroundColor Green
Start-Process -FilePath $exe -WorkingDirectory (Split-Path $exe)
