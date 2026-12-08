# 环境自检：不自动安装，只检查并打印下一步命令。
# 用法：powershell -ExecutionPolicy Bypass -File .\scripts\setup.ps1

$ErrorActionPreference = "Continue"

function Write-Check([string]$Name, [bool]$Ok, [string]$Detail) {
    $mark = if ($Ok) { "[OK]  " } else { "[MISS]" }
    Write-Host ("{0} {1,-24} {2}" -f $mark, $Name, $Detail)
}

Write-Host "=== slay-the-sbire 环境自检 ===" -ForegroundColor Cyan
Write-Host ""

# 1. Visual Studio
$vswhere = "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe"
$vsPath = $null
if (Test-Path $vswhere) {
    $vsPath = & $vswhere -latest -products * `
        -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 `
        -property installationPath 2>$null
}
$vsDetail = if ($vsPath) { $vsPath } else { "未找到，请安装 C++ 桌面开发工作负载" }
Write-Check "Visual Studio C++" ([bool]$vsPath) $vsDetail

# 2. CMake
$cmake = Get-Command cmake -ErrorAction SilentlyContinue
$cmakeVersion = if ($cmake) { (& cmake --version | Select-Object -First 1) } else { "未安装" }
Write-Check "CMake" ([bool]$cmake) $cmakeVersion

# 3. Git
$git = Get-Command git -ErrorAction SilentlyContinue
$gitVersion = if ($git) { (& git --version) } else { "未安装" }
Write-Check "Git" ([bool]$git) $gitVersion

# 4. Python（仅工具脚本需要，不参与游戏运行）
$python = Get-Command python -ErrorAction SilentlyContinue
$pyVersion = if ($python) { (& python --version 2>&1) } else { "未安装（可选）" }
Write-Check "Python" ([bool]$python) $pyVersion

# 5. Cocos2d-x
$cocosRoot = $env:COCOS2D_X_ROOT
if ([string]::IsNullOrWhiteSpace($cocosRoot)) {
    $cocosRoot = "D:\dev\cocos2d-x-3.17.2-full\cocos2d-x-3.17.2"
}
$cocosOk = (Test-Path "$cocosRoot\cocos\CMakeLists.txt") -and
           (Test-Path "$cocosRoot\external\CMakeLists.txt")
Write-Check "Cocos2d-x 3.17.2" $cocosOk $cocosRoot
if (-not $cocosOk) {
    Write-Host "      请下载官方完整包并解压到无空格、无中文的路径：" -ForegroundColor Yellow
    Write-Host "      https://download.cocos.com/Cocos2D-X/cocos2d-x-3.17.2.zip" -ForegroundColor Yellow
    Write-Host "      然后设置：`$env:COCOS2D_X_ROOT = 'D:\dev\cocos2d-x-3.17.2-full\cocos2d-x-3.17.2'" -ForegroundColor Yellow
}

# 6. Git 身份
$userName = & git config --global user.name 2>$null
$userEmail = & git config --global user.email 2>$null
$nameDetail = if ($userName) { $userName } else { "未设置：git config --global user.name `"你的名字`"" }
$emailDetail = if ($userEmail) { $userEmail } else { "未设置：git config --global user.email `"你的邮箱`"" }
Write-Check "Git user.name" ([bool]$userName) $nameDetail
Write-Check "Git user.email" ([bool]$userEmail) $emailDetail

Write-Host ""
if ($vsPath -and $cmake -and $git -and $cocosOk) {
    Write-Host "核心环境就绪。下一步：" -ForegroundColor Green
    Write-Host "  .\scripts\build.ps1"
    Write-Host "  .\scripts\run.ps1"
} else {
    Write-Host "还有缺失项，请按上面的提示补齐后重新运行本脚本。" -ForegroundColor Yellow
}
