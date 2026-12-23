# 战斗页面与引擎的调用关系

当前版本的图形入口是 `GameScene` 和 `BattlePage`。操作通过 `IGamePort` 交给本机或房主的 `GameSession`。`BattleEngine::playCard` 完成整张牌的结算，`setEnded` 处理结束或恢复行动。控件按入手编号选牌，按牌种读取 `CardInfo`。

`poll()` 每次交付零至多个 `BattleStep`。手牌使用最新状态，棋盘和日志由 `BattlePlayback` 顺序更新。飞牌完成只更新表现。详见[当前架构和验证入口](联机/10-单机与联机共用架构.md)。

---

## 历史记录 · 原 BattleScene 与 BattleEngine 调用关系

以下保留重构前的时序用于对照。`BattleScene`、`CardPlayQueue` 和由动画推进的旧接口已移除。

[整局模块图](19-当前目录与运行关系.md) · [逐步断点](13-运行时调用链.md) · [出牌时序图](../docx/代码手册/scenes/battle-scene.md#出牌时序) · [控制台怎样推进](../docx/代码手册/run/act-runner.md)

## 1. 调用关系总图

箭头表示主要调用方向。控件在选牌、确认、动画完成时通知场景。场景在这些事件中读取 `state()` 和 `playQueue()`，引擎不反向持有场景。

```mermaid
flowchart TD
    Hand["HandView"] -->|"onClick 选牌"| Scene["BattleScene"]
    Board["BattleBoardView"] -->|"onEnemyClick 确认目标"| Scene
    Hud["BattleHUD"] -->|"onPlay、onEndTurn、onBack"| Scene
    Scene -->|"battle 与 settleBattle"| Session["GameSession"]
    Session -->|"独占 battle_"| Engine["BattleEngine"]
    Scene -->|"playCard、endTurn、resolveNextCard"| Engine
    Engine --> State["BattleState 生命、牌堆、敌人、日志"]
    Engine --> Queue["CardPlayQueue 规则队列"]
    Scene -->|"enqueue、playEnter、playExit"| View["QueueView 动画控件"]
    View -.->|"完成回调"| Scene
    Scene -->|"刷新队列和日志"| Log["BattleLogView"]
    Scene -->|"已结算牌的音效"| Sound["AudioService"]
```

- **`BattleScene`** 是表现层控制器：接收控件回调、提交命令、推进飞牌、刷新界面和切换场景。它借用会话和引擎指针。
- **`BattleEngine`** 是纯规则层：校验出牌、扣能量、把牌放入 `CardPlayQueue`、结算卡牌、推进敌方回合、判断胜负。它不 include `cocos2d.h`，不调用场景。
- **`GameSession`** 跨场景持有 `battle_`（`std::unique_ptr<BattleEngine>`）。`battle()` 返回引擎引用，[`BattleScene::init()`](../Classes/scenes/BattleScene.cpp#L36) 取其地址保存为借用指针。场景销毁后，引擎仍归会话所有。
- **UI 控件**把选牌、选敌和结束请求按[绑定关系](../Classes/scenes/BattleScene.cpp#L63)交给场景。场景用 `refresh()`、`playEnter()`、`playExit()`、`playEnemyActions()` 等接口更新显示。控件还会直接查询设置、资源或只读战况。
- **`BattleState` 和 core 规则对象**由 `BattleEngine` 修改；`BattleScene` 通过 `state()` 与 `playQueue()` 获取只读引用。供棋子比较的新旧显示值另由 `makeUnitViews` 复制。

---

## 2. 一整场战斗：进入 → 玩家回合 → 结算 → 离开

```mermaid
flowchart TD
    Init["进房成功，借用已开战的引擎"] --> Input["等待玩家操作"]
    Input -->|"确认一张牌"| Play{"playCard 成功？"}
    Play -->|"否，显示原因"| Input
    Play -->|"是，接管手牌控件"| Process["processQueue 等待空闲"]
    Process -->|"有队首"| Enter["playEnter 完成后 resolveCard"]
    Enter --> Resolve["resolveNextCard 结算一张"]
    Resolve --> Done{"已分胜负？"}
    Done -->|"否"| Out["刷新并 playExit"]
    Out --> Process
    Process -->|"无队首、无挂起请求"| Input
    Input -->|"点结束回合"| End{"引擎队列为空？"}
    End -->|"否，挂起请求"| Process
    End -->|"是，同步结算"| Turn["执行玩家收尾和敌方阶段"]
    Process -->|"队列清空且有挂起请求"| Turn
    Turn --> A["resolveEndTurn 播放表现"]
    A --> Check{"已分胜负？"}
    Check -->|"否，刷新"| Input
    Check -->|"是"| Settle["首次 settleBattle 成功后安排转场"]
    Done -->|"是，取消余牌"| Settle
    Settle -->|"Reward"| Reward["RewardScene 选牌或跳过"]
    Settle -->|"Victory 或 Defeat"| Result["ResultScene"]
    Reward -->|"若有精英遗物先领取"| Map["会话回 Map，点继续后换页"]
```

图中串起了一次推进的主路径。飞牌期间只要 `canOperate()` 仍为真，就能继续提交下一张，`processQueue()` 遇到正在播放的控件会立即返回。主动返回主菜单另走 `backToMenu()`。

### 2.1 进入战斗

1. `MapScene::onNodeClicked()` 调用 `GameSession::enterNode(nodeId)`。
2. `GameSession::enterNode()` 生成 `Encounter`，调用 `createBattle()`；`createBattle()` 创建 `BattleEngine` 并调用 `BattleEngine::start(setup)`。
3. `GameSession::enterNode()` 成功后把 `phase_` 设为 `RunPhase::Battle`。
4. `MapScene` 调用 `Director::replaceScene(BattleScene::createScene())`。
5. `BattleScene::init()` 检查 `session_->phase() == RunPhase::Battle` 且 `hasBattle()`。通过后按顺序初始化界面。
   - `engine_ = &session_->battle()`；
   - `buildUI()`；
   - `bindEvents()`；
   - `preloadDeckSfx()`；
   - `refresh()` 首次刷新玩家、敌人、手牌、队列和日志。

> 此时 `BattleEngine::start()` 已经执行过：洗牌、触发开战遗物、规划敌人初始意图、开始第一个玩家回合。`BattleScene` 不再调用 `start()`。

### 2.2 玩家回合

`BattleScene::canOperate()` 只在下面条件全部满足时返回 true：

```text
!transitioning_
&& !engine_->hasPendingEndTurn()
&& engine_->state().phase() == BattlePhase::PlayerTurn
```

UI 回调绑定在 `BattleScene::bindEvents()`：

| UI 事件 | 场景入口 |
|---|---|
| `HandView::onClick` | `BattleScene::selectCard(card)` |
| `BattleBoardView::onEnemyClick` | `BattleScene::playCard(enemyId)` |
| `BattleHUD::onPlay` | `BattleScene::playCard()` |
| `BattleHUD::onEndTurn` | `BattleScene::endTurn()` |
| `BattleHUD::onBack` | `BattleScene::backToMenu()` |

`selectCard()` 只做 UI 选择：取消选择、检查能量、设置提示、`refreshSelection()`。它读取引擎状态，不提交出牌命令。

### 2.3 出牌：先入队，再逐张结算

`BattleScene::playCard(targetId)`：

1. `canOperate()` 检查；
2. 用 `hand_->selectedIndex(engine_->state())` 找当前选中牌；
3. 调用 `engine_->playCard(handIndex, targetId)`；
4. 成功后执行：
   - `queue_->enqueue(engine_->playQueue().entries().back(), hand_->takeSelected())`；
   - `processQueue()`；
   - `refresh()`。

`BattleEngine::playCard()` 的职责：

- 校验阶段、手牌下标、能量、目标；
- 移出手牌、扣能量；
- 把 `CardPlayEntry` 放入 `CardPlayQueue`；
- **不执行牌效**，返回 `CommandResult`。

`BattleScene::processQueue()` 的职责：

- 若正在飞牌，直接返回，允许继续入队；
- 取 `engine_->playQueue().peekFront()`；
- 有牌时调用 `queue_->playEnter(*front, [this] { resolveCard(); })`；
- 队列为空但 `hasPendingEndTurn()` 时，调用 `engine_->resolveNextCard()`；若返回 `endTurnExecuted`，转 `resolveEndTurn()`。

`BattleScene::resolveCard()`：

1. 调用 `engine_->resolveNextCard()`，真正结算队首牌；
2. 若返回 `step.resolved && step.card`，播放卡牌音效、玩家动作和提示；
3. `checkBattleEnd()` 成功则直接返回，场景已安排转场。
4. 战斗继续时先 `refresh()`，再调用 `queue_->playExit`，飞出完成回调 `processQueue()`。

`BattleEngine::resolveNextCard()` 内部顺序：

```text
CardPlayQueue::popFront
→ 单敌牌检查原目标，必要时改选首个存活敌人
→ Card::play
→ Effect::apply
→ 触发 CardPlayed 遗物
→ Deck::moveToDiscard
→ 灰烬舞者累加出牌计数，每满三张追加一次全体伤害
→ 刷新敌人意图
→ 检查胜负
```

若牌效已结束战斗，取消余牌并清除挂起请求。否则下次推进时，若队列为空且存在 `pendingEndTurn_`，则执行 `executeEndTurnNow()`，返回 `endTurnExecuted = true`。

### 2.4 结束回合

`BattleScene::endTurn()`：

1. `canOperate()` 检查；
2. 清空手牌选择；
3. 调用 `engine_->endTurn()`；
4. 若 `hasPendingEndTurn()`：提示“待剩余卡牌结算后结束回合”，只 `refresh()`；
5. 否则调用 `resolveEndTurn()`。

`BattleEngine::endTurn()`：

```text
队列为空：
  executeEndTurnNow()
  弃手牌 → TurnEnd 遗物 → 玩家中毒 → 玩家仍存活才进入敌方回合

敌方回合内部：
  先结算所有存活敌人的中毒
  → 逐个跳过倒下的敌人，幸存者各自 clearBlock → executeEnemyIntent
  → 每次行动后 checkBattleEnd，玩家败北就停止
  → 最后再检查胜负，战斗继续才 nextTurn → beginPlayerTurn → refreshEnemyIntents

队列非空：
  pendingEndTurn_ = true
  等 BattleScene 在队列清空后调用 resolveNextCard()
```

`BattleScene::resolveEndTurn()` 在引擎处理完本次结束请求后运行。棋子播放动作时用的是刷新前的意图，实际行动以引擎日志为准。

- `board_->playEnemyActions()`；
- `hud_->showHint("敌人行动完毕")`；
- `checkBattleEnd()`；
- 未结束则 `refresh()`。

### 2.5 胜负与离开

`BattleScene::checkBattleEnd()`：

1. 已 `transitioning_` 则直接返回；
2. `!engine_->finished()` 或 `!session_->settleBattle()` 则返回 false；
3. `transitioning_ = true`；
4. 清空队列、取消手牌选择、`refresh()`；
5. 按 `session_->phase()` 显示“战斗失败”/“战斗胜利”；
6. `scheduleOnce(leaveBattle, lost ? 1.0f : 0.9f)`。

`BattleScene::leaveBattle()`：

| `GameSession::phase()` | 目标场景 |
|---|---|
| `RunPhase::Defeat` | `ResultScene::createScene(false)` |
| `RunPhase::Victory` | `ResultScene::createScene(true)` |
| 其他（`RunPhase::Reward`） | `RewardScene::createScene()` |

`BattleScene::backToMenu()` 是独立出口：

- 设置 `transitioning_ = true`；
- `unschedule("leaveBattle")`；
- `queue_->clear()`；
- `Director::replaceScene(MainMenuScene::createScene())`。

---

## 3. 关键接口与调用方向

| 调用方 | 被调用方 | 接口/动作 | 返回或后果 |
|---|---|---|---|
| `BattleScene::init` | `GameSession` | `phase()`、`hasBattle()`、`battle()` | 校验通过后取得引擎指针 |
| `BattleScene` | `BattleEngine` | `state()`、`playQueue()`、`finished()`、`hasPendingEndTurn()` | 只读查询 |
| `BattleScene::selectCard` | `HandView` / `BattleHUD` | `select()`、`showHint()` | 场景再调自己的 `refreshSelection()`，不改变规则 |
| `BattleScene::playCard` | `BattleEngine` | `playCard(handIndex, targetId)` | `CommandResult`；成功时已入队并扣费 |
| `BattleScene::playCard` | `QueueView` / `HandView` | `enqueue()`、`takeSelected()` | 把牌加入表现队列，移除手牌节点 |
| `BattleScene::processQueue` | `QueueView` | `playEnter(entry, callback)` | 动画完成后回调 `resolveCard` |
| `BattleScene::resolveCard` | `BattleEngine` | `resolveNextCard()` | 返回 `CardPlayStepResult` |
| `BattleScene::resolveCard` | `BattleBoardView` / `BattleHUD` | `playPlayerAction()`、`showHint()` | 表现反馈 |
| `BattleScene::resolveCard` | `QueueView` | `playExit(callback)` | 完成后再次 `processQueue` |
| `BattleScene::endTurn` | `BattleEngine` | `endTurn()` | `CommandResult`；可能挂起 `pendingEndTurn` |
| `BattleScene::processQueue` | `BattleEngine` | `resolveNextCard()` | 队列空时执行挂起的结束回合 |
| `BattleScene::resolveEndTurn` | `BattleBoardView` | `playEnemyActions()` | 播放敌方动作表现 |
| `BattleScene::checkBattleEnd` | `GameSession` | `settleBattle()` | 写回生命、设置 Reward/Victory/Defeat 阶段 |
| `BattleScene::leaveBattle` | `Director` | `replaceScene()` | 进入奖励或结算场景 |
| `BattleScene::backToMenu` | `Director` | `replaceScene(MainMenuScene)` | 放弃本场，回主菜单 |

---

## 4. 异步队列时序

```text
HandView 点击
  → BattleScene::selectCard
  → refreshSelection

HUD「打出选中」/ Board 点击敌人
  → BattleScene::playCard
  → BattleEngine::playCard          // 校验、离手、扣费、入队
  → QueueView::enqueue
  → BattleScene::processQueue
  → QueueView::playEnter             // 飞入动画
  → 回调 BattleScene::resolveCard
  → BattleEngine::resolveNextCard    // 真正结算
  → Card::play → Effect → Relic → Deck → 连击 → 意图与胜负
  → BattleScene::checkBattleEnd     // 战果写回成功时到此返回
  → BattleScene::refresh
  → QueueView::playExit
  → 回调 BattleScene::processQueue   // 下一张或 pendingEndTurn
```

关键边界：

- `BattleEngine::playCard()` 成功不等于牌已结算，只是**入队成功**；
- `BattleScene::processQueue()` 在 `queue_->isPlaying()` 时直接返回。仅在 `canOperate()` 为真时才接受下一张牌。
- 队列为空且 `hasPendingEndTurn()` 时，由 `resolveNextCard()` 执行结束回合；
- `BattleScene` 从不调用 `BattleEngine::flushPlayQueue()`；该接口留给控制台和测试一次跑完队列。

---

## 5. 场景跳转汇总

| 起点 | 条件 | 终点 |
|---|---|---|
| `MapScene` | 战斗/精英/首领节点 | `BattleScene` |
| `BattleScene` | 普通/精英胜利 | `RewardScene` |
| `BattleScene` | Boss 胜利 | `ResultScene(true)` |
| `BattleScene` | 失败 | `ResultScene(false)` |
| `BattleScene` | 点击返回 | `MainMenuScene` |
| `RewardScene` | 选牌和遗物处理完毕，点击继续 | `MapScene` |

战斗结算后由定时器调用 `leaveBattle()`。主动返回走 `backToMenu()`，会取消已安排的离场回调。

---

## 6. 代码位置

- [BattleScene.h](../Classes/scenes/BattleScene.h) · [BattleScene.cpp](../Classes/scenes/BattleScene.cpp)
- [BattleEngine.h](../Classes/core/BattleEngine.h) · [BattleEngine.cpp](../Classes/core/BattleEngine.cpp)
- [GameSession.h](../Classes/run/GameSession.h) · [GameSession.cpp](../Classes/run/GameSession.cpp)
- [BattleBuilder.cpp](../Classes/run/BattleBuilder.cpp)
- [CardPlayQueue.h](../Classes/core/CardPlayQueue.h) · [CardPlayQueue.cpp](../Classes/core/CardPlayQueue.cpp)
- [QueueView.h](../Classes/ui/QueueView.h) · [QueueView.cpp](../Classes/ui/QueueView.cpp)


## 7. 和原图对照

保留[原调用图](images/27-battle-calls.png)与[原战斗流程图](images/27-battle-flow.png)供版本对照。原图里手牌事件写成 `onCardClick`，源码字段是 `onClick`。场景在回调中刷新。普通和精英胜利的第一站是 `Reward`，处理完奖励才是 `Map`。
