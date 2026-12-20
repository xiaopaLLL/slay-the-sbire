# scenes｜从主菜单到结算页

[手册目录](../README.md) · [整局状态](../run/README.md) · [战斗场景](battle-scene.md) · [UI 组件](../ui/README.md) · [设置与资源](../services/README.md)

想定位一次点击，先找到哪个场景绑定了回调，再看它向 `GameSession` 提交了什么。场景切换会重新创建控件。地图、牌组和战果能跨场景保留，因为它们属于[图形版的共享会话](../run/game-session.md)。

要跟进一次操作，可对照[从选牌到结算的完整调用链](../前后端如何连接.md)。要追踪窗口为什么能收到点击、动作为什么能回调场景，可读 [Cocos2d-x 的运行机制](../Cocos2d-x提供了什么.md)。

## 应用怎样启动

[`_tWinMain`](../../../proj.win32/main.cpp#L40) 在栈上创建 `AppDelegate`，调用 `Application::getInstance()->run()`。Windows 图标和文件版本来自 [game.rc](../../../proj.win32/game.rc)。[AppDelegate](../../../Classes/AppDelegate.cpp) 负责图形与服务的生命周期。

1. `initGLContextAttrs` 设置颜色、深度和模板缓冲。启动时复用现有 GLView，缺少时创建 1280 × 720 窗口。
2. 先读 `GameSettings`，再初始化 `ResourcePackManager` 和 `AudioService`。帧率统计按设置开关，目标动画间隔为 1/120 秒，实际帧率受设备影响。`SHOW_ALL` 保留完整设计画面。
3. `runWithScene` 进入主菜单。之后各页通过 `Director::replaceScene` 切换。进入后台停止动画并调用 `pauseAll`，回前台恢复。应用析构时调用音频服务的 `shutdown`。各平台音频差异见[音频实现](../services/audio.md)。

## 七个场景与八个整局阶段

```mermaid
flowchart TD
    Menu["MainMenuScene 选择角色"] -->|"startNewRun"| Map["MapScene 选路"]
    Menu -->|"打开与关闭"| Settings["SettingsDialog 覆盖主菜单"]
    Settings --> Menu
    Map -->|"起点"| Map
    Map -->|"营火"| Rest["RestScene"]
    Map -->|"宝箱"| Chest["TreasureScene"]
    Rest -->|"休息或离开"| Map
    Chest -->|"拾取后继续或离开"| Map
    Map -->|"普通、精英、首领"| Fight["BattleScene"]
    Fight -->|"普通或精英胜利"| Reward["RewardScene"]
    Reward -->|"选牌或跳过，处理精英遗物，再继续"| Map
    Fight -->|"战败或首领胜利"| Result["ResultScene"]
    Result -->|"再来一局，守灯人"| Map
    Result -->|"返回主菜单"| Menu
```

**场景和阶段可以不同步。** 图中省略了地图、战斗页直接回主菜单的按钮。主菜单没有对应的 `RunPhase`。精英的 `RelicReward` 在奖励页内部完成。战果写回后，旧战斗场景还会短暂停留。判断某个操作是否合法，应查会话返回值和阶段。

| 场景 | 从哪里读 | 事件和去向 |
| --- | --- | --- |
| [MainMenuScene](../../../Classes/scenes/MainMenuScene.cpp#L75) | 两个开始按钮分别绑定 `onStart` 和 `onStartDancer` | 调 `startNewRun` 选择守灯人或灰烬舞者。`settingsOpen_` 在弹窗期间拦截开始、重复设置和退出，创建失败或关闭时复位 |
| [MapScene](../../../Classes/scenes/MapScene.cpp#L258) | `run()` 的生命、遗物和牌数，`map()` 的节点与可达列表 | 先查可见性，再调 `enterNode(id)`。成功后按 `Map / Battle / Rest / Treasure` 分流。起点刷新地图 |
| [BattleScene](battle-scene.md) | 已经启动的引擎、遭遇名与首领标记 | 卡牌动画回调推动规则。战斗结束后先写回，再按会话阶段转场 |
| [RewardScene](../../../Classes/scenes/RewardScene.cpp#L96) | `cardRewards()` 与 `relicRewards()` | 选牌或跳过后自动处理精英遗物。`finishChoice` 隐藏卡牌、更新数量并启用继续。`onContinue` 只在 `Map` 时换页 |
| [RestScene](../../../Classes/scenes/RestScene.cpp#L76) | `restHealAmount()` 返回实际可恢复值 | `rest()` 恢复一次，`leaveRoom()` 不恢复。成功立即回地图，满血时也可结束 |
| [TreasureScene](../../../Classes/scenes/TreasureScene.cpp#L85) | 复制候选首项到 `relicId_`，空箱禁用拾取 | 拾取后会话已回 `Map`，`picked_` 让「继续前进」只需换页。放弃时走 `leaveRoom()` |
| [ResultScene](../../../Classes/scenes/ResultScene.cpp#L58) | 胜负参数控制标题，`RunState` 提供统计，`deckSummary` 按显示名合并同名牌 | [`onRestart`](../../../Classes/scenes/ResultScene.cpp#L130) 固定重开守灯人。要继续玩灰烬舞者，请从主菜单重新选择 |

## 地图为什么能滚动却不能随便点

[`MapScene::init`](../../../Classes/scenes/MapScene.cpp#L58) 将网格、连线和节点菜单统一放在 `mapLayer_`。标题、进度、遮罩和滚动条留在场景中。实际坐标取自 [MapScene.cpp](../../../Classes/scenes/MapScene.cpp) 顶部常量，头文件中同类的部分成员初值没有参与计算。

- 默认 7 列，横坐标为 `150 + column × 980 / 6`。地图局部纵坐标为 `90 + 74 × row`，屏幕纵坐标需再加 `100 − scrollOffset_`。
- 视口纵向为 100–560。默认首领在第 16 行，内容高 `90 + 16 × 74 + 50 = 1324`，最大偏移为 864。重进地图时以当前行为参考并限制范围，滚轮按 `−scrollY × 48` 改偏移。滚动条只反映进度。`onExit` 移除鼠标监听。
- 菜单项按 `available()` 启用，点击时 [`isNodeVisible`](../../../Classes/scenes/MapScene.cpp#L250) 还要检查节点中心，允许上下各 12 的余量。最后 [`enterNode`](../run/game-session.md#跟一次地图点击) 复查阶段、路线与战斗组装。滚动本身不会写 `visited`。

## 领奖后为什么还要点继续

以精英战为例，`settleBattle` 在切换场景前就准备了卡牌和遗物候选。奖励页为每张候选临时造牌，`CardWidget` 读取其显示信息，点击回调按值捕获 ID，用 `scheduleOnce(..., 0.0f, "reward-card")` 延迟执行。`chooseCard` 与 `skip` 都要先通过会话校验，然后设 `chosen_`，再调用 [`grantEliteRelic`](../../../Classes/scenes/RewardScene.cpp#L121)。

有遗物时，先复制首项再 `claimRelic`，因为成功会清空候选。此时会话已经允许继续选路，界面仍显示本次所得，直到点「继续前进」。若同时排查重复领取和重复记胜，分别看[候选消费](../run/game-session.md#候选领取与防止重复点击)和[战果登记](../run/run-state.md#一次战斗只结算一次)。
