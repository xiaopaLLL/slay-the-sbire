# BattleScene 与 BattleEngine 调用关系

> 版式参照 [docs/19-当前目录与运行关系.md](19-当前目录与运行关系.md) 的图文结构。  
> 本文只整理图形版一整场战斗里 `BattleScene` 与 `BattleEngine` 的调用、返回和跳转；控制台版由 `ActRunner` 直接调用同一个引擎，不在本文展开。

---

## 1. 调用关系总图

箭头表示调用、查询或状态流向。`BattleEngine` 不反向持有 `BattleScene`，场景通过轮询 `state()` 和 `playQueue()` 取得战况。

![BattleScene 与 BattleEngine 的调用关系](images/27-battle-calls.png)

- **`BattleScene`** 是表现层控制器：负责接收 UI 点击、启动/结束回合、驱动异步飞牌队列、刷新界面和切换场景。它只持有 `BattleEngine*`，不拥有引擎。
- **`BattleEngine`** 是纯规则层：校验出牌、扣能量、把牌放入 `CardPlayQueue`、结算卡牌、推进敌方回合、判断胜负。它不 include `cocos2d.h`，不调用场景。
- **`GameSession`** 跨场景持有 `battle_`（`std::unique_ptr<BattleEngine>`）。`BattleScene::init()` 通过 `session_->battle()` 取得裸指针；`BattleScene` 销毁后，引擎仍归 `GameSession` 所有。
- **UI 视图**只和 `BattleScene` 交互：点击通过回调回到场景，场景再调用它们的 `refresh()`、`playEnter()`、`playExit()`、`playEnemyActions()` 等表现接口。
- **`BattleState` 和 core 规则对象**由 `BattleEngine` 修改；`BattleScene` 只读取 `state()` 的只读快照和 `playQueue()` 的只读队列。

---

## 2. 一整场战斗：进入 → 玩家回合 → 结算 → 离开

![一整场战斗的调用与状态跳转](images/27-battle-flow.png)

### 2.1 进入战斗

1. `MapScene::onNodeClicked()` 调用 `GameSession::enterNode(nodeId)`。
2. `GameSession::enterNode()` 生成 `Encounter`，调用 `createBattle()`；`createBattle()` 创建 `BattleEngine` 并调用 `BattleEngine::start(setup)`。
3. `GameSession::enterNode()` 成功后把 `phase_` 设为 `RunPhase::Battle`。
4. `MapScene` 调用 `Director::replaceScene(BattleScene::createScene())`。
5. `BattleScene::init()` 检查 `session_->phase() == Battle` 且 `hasBattle()`，再执行：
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

`selectCard()` 只做 UI 选择：取消选择、检查能量、设置提示、`refreshSelection()`。它**不调用引擎**。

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
3. `checkBattleEnd()`；
4. `refresh()`；
5. `queue_->playExit([this] { processQueue(); })` 启动下一张牌。

`BattleEngine::resolveNextCard()` 内部顺序：

```text
CardPlayQueue::popFront
→ Card::play
→ Effect::apply
→ 触发 CardPlayed 遗物
→ Deck::moveToDiscard
→ 刷新敌人意图
→ 检查胜负
```

若队列为空且存在 `pendingEndTurn_`，则执行 `executeEndTurnNow()`，返回 `endTurnExecuted = true`。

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
  弃手牌 → TurnEnd 遗物 → 玩家中毒 → 敌方回合

敌方回合内部：
  先结算所有存活敌人的中毒
  → 每个敌人 clearBlock
  → executeEnemyIntent
  → checkBattleEnd
  → 全部存活则 nextTurn + beginPlayerTurn

队列非空：
  pendingEndTurn_ = true
  等 BattleScene 在队列清空后调用 resolveNextCard()
```

`BattleScene::resolveEndTurn()`：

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
| `BattleScene::selectCard` | `HandView` / `BattleHUD` | `select()`、`showHint()`、`refreshSelection()` | 只改表现，不改变规则 |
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
  → Card::play → Effect → Relic → Deck
  → BattleScene::refresh
  → QueueView::playExit
  → 回调 BattleScene::processQueue   // 下一张或 pendingEndTurn
```

关键边界：

- `BattleEngine::playCard()` 成功不等于牌已结算，只是**入队成功**；
- `BattleScene::processQueue()` 在 `queue_->isPlaying()` 时直接返回，但允许继续 `playCard` 入队；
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
| `RewardScene` | 选牌/遗物完成 | `MapScene` |

`BattleScene` 的出口统一走 `leaveBattle()`；主动返回走 `backToMenu()`，不经过结算定时器。

---

## 6. 代码位置

- [BattleScene.h](../Classes/scenes/BattleScene.h) · [BattleScene.cpp](../Classes/scenes/BattleScene.cpp)
- [BattleEngine.h](../Classes/core/BattleEngine.h) · [BattleEngine.cpp](../Classes/core/BattleEngine.cpp)
- [GameSession.h](../Classes/run/GameSession.h) · [GameSession.cpp](../Classes/run/GameSession.cpp)
- [BattleBuilder.cpp](../Classes/run/BattleBuilder.cpp)
- [CardPlayQueue.h](../Classes/core/CardPlayQueue.h) · [CardPlayQueue.cpp](../Classes/core/CardPlayQueue.cpp)
- [QueueView.h](../Classes/ui/QueueView.h) · [QueueView.cpp](../Classes/ui/QueueView.cpp)
