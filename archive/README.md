# 归档：2026-12-09 完整版（双角色 + 分支地图）

> 本目录保留当时回退前的历史版本。当前 [`369275b`](../docs/12-当前实现与答辩口径.md) 已采用灰烬舞者、15 行房间和新的内容库。此处的焚香师、地图规模和测试数量都属于压缩包内的旧工程。
> 归档内容：`Classes/`、`Resources/`、`tests/`、`docs/`、`scripts/`、`proj.win32/`、`CMakeLists.txt`、`CMakePresets.json`、`README.md` 及格式配置。
> 归档时间：2026-12-09

## 1. 这一版包含什么

- 2 个可玩角色：守灯人、焚香师
- 13 张卡牌、4 件遗物、3 个敌人（含首领）与状态依赖意图
- 5 行 11 节点的分支地图（普通战 / 精英 / 营火 / 宝箱 / 首领）
- 战后三选一加卡、精英遗物、通关/失败结算
- 图形界面 + 控制台双入口
- `core_tests` 14 项 + `run_tests` 6 组
- 文档：规则说明、当前实现、单层流程、图形界面操作、AI 记录、截图

## 2. 单独解压查看

在仓库根目录的 PowerShell 中，先选一个空闲目录。旧工程的名称为 `EmberPath`，请让它的源码和构建缓存与当前项目分开。

```powershell
$dest = Join-Path (Get-Location) 'build/archive-20261209'
if (Test-Path -LiteralPath $dest) { throw '目标目录已存在，请换一个新目录' }
Expand-Archive -LiteralPath '.\archive\2026-12-09-full-version.zip' -DestinationPath $dest
```

如需编译旧版，使用解压目录中的 `CMakeLists.txt`，另选输出目录。下面是 VS 2022 示例，先按本机情况调整引擎路径。

```powershell
$engine = 'D:/cocos_3172/cocos2d-x-3.17.2'
$out = Join-Path $dest 'build'
cmake -S $dest -B $out -G "Visual Studio 17 2022" -A Win32 "-DCOCOS2D_X_ROOT=$engine"
cmake --build $out --config Release --parallel 2
```

[当前工程的构建方法](../README.md#构建与启动)与此归档相互独立。上面的命令只是旧版参考，本轮构建验证使用的是现行工程。

## 3. 当时为什么回退

2026-12-09 的阶段目标是先讲清单角色、单路线的一局流程，团队因此保留了回退前的压缩包。此后主工程已经重新实现角色选择和分支地图。演示当前代码无需解压。
