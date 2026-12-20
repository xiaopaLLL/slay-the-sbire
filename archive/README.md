# 归档：2026-12-09 完整版（双角色 + 分支地图）

> 本目录保留“回退前”的完整单层版本，便于之后恢复或对照。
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

## 2. 如何恢复

在仓库根目录解压覆盖（会替换当前简化版文件）：

```powershell
Expand-Archive -Path .\archive\2026-12-09-full-version.zip -DestinationPath . -Force
```

然后重新配置/构建：

```powershell
cmake -S . -B build -G "Visual Studio 18 2026" -A Win32 `
  -DCOCOS2D_X_ROOT="D:/dev/cocos2d-x-3.17.2-full/cocos2d-x-3.17.2"
cmake --build build --config Release --parallel
```

> 注意：当前版本已改名为 `slay-the-sbire`，恢复后工程名/窗口标题会回到 `EmberPath`。
> 归档仅用于保留信息，不参与当前构建；`archive/` 不需要加入 CMake 源文件列表。

## 3. 回退原因

课程阶段目标调整为更小的垂直切片：**1 个角色 + 1 层单条直线**，先把最小闭环讲清楚；
完整版功能保留在本压缩包中，后续需要时再恢复。
