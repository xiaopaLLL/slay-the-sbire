# BattleScene｜从点一张牌到下一次操作

> **版本说明**　下面涉及 `BattleScene`、`CardPlayQueue` 和动画回调推进结算的段落记录了旧实现。当前单机与联机共用 `BattleEngine::playCard`，页面读取 `CardInfo`，按 `BattleStep` 播放结果。参阅[现行架构](../../../docs/联机/10-单机与联机共用架构.md)。

[场景导读](README.md) · [界面与控件](../ui/README.md) · [规则队列](../core/card-play-queue.md) · [引擎判定](../core/battle-engine.md) · [源码](../../../Classes/scenes/BattleScene.cpp)

**一次成功的点击会先扣能量、移走手牌。牌飞到中央时才执行效果。** 在飞入与飞出之间读取引擎，可能看到一张仍在屏幕上的牌已经进入弃牌堆。这是排查牌数、伤害和动画不同步时最有用的断点。

## 谁创建引擎，谁推进它

[`init`](../../../Classes/scenes/BattleScene.cpp#L26) 要求 `session.phase() == Battle` 且 `hasBattle()` 为真。条件不满足时请求回主菜单并返回失败。开战、洗牌、首轮抽牌都已在[进房时](../run/battle-builder.md#什么时候才开始抽牌)完成。场景借用 `session_` 与 `engine_`，接下来只做 `buildUI → bindEvents → preloadDeckSfx → refresh`。

[`bindEvents`](../../../Classes/scenes/BattleScene.cpp#L63) 绑定五个回调。`canOperate()` 同时检查未转场、引擎没有挂起的结束请求、战斗处于 `PlayerTurn`。动画正在播放时仍可提交下一张合法的牌。

| 输入 | 回调 | 关键条件 |
| --- | --- | --- |
| 点击手牌 | `HandView::onClick → selectCard` | 再点同一张取消。选中仅改 UI，按对象指针区分同名牌 |
| 点击敌方棋子 | `BattleBoardView::onEnemyClick → playCard(id)` | 选中可支付的 `Enemy` 牌时打开选敌，传敌人实例 ID |
| 打出选中 | `BattleHUD::onPlay → playCard()` | 现有自身牌传空目标。需要点敌人的牌禁用此按钮 |
| 结束回合 | `onEndTurn → endTurn` | 清选择，调用引擎后区分立即执行和延迟执行 |
| 主菜单 | `onBack → backToMenu` | 取消待执行的转场、清除显示中的队列并换页，不补交战果 |

## 出牌时序

```mermaid
sequenceDiagram
    participant H as HandView
    participant S as BattleScene
    participant E as BattleEngine
    participant Q as QueueView
    H->>S: 选中 Card 指针
    Note over H,S: 棋子或按钮确认后，重新查当前下标
    S->>E: playCard(index, targetId)
    alt 校验失败
        E-->>S: ok 为假，显示 reason
    else 成功
        E-->>S: 已扣费、离手、排到队尾
        S->>H: takeSelected()
        H-->>S: 原 CardWidget
        S->>Q: enqueue(队尾记录, 控件)
        S->>S: processQueue()
        opt 当前无活动动画且有队首
            S->>Q: playEnter(队首, 回调)
            Q-->>S: 飞入完成，resolveCard()
            S->>E: resolveNextCard()
            E-->>S: 实际牌、目标、胜负与取消数量
            alt 战斗结束且写回成功
                S->>Q: clear()
                S->>S: 刷新并安排离场
            else 战斗继续
                S->>S: refresh()
                S->>Q: playExit(回调)
                Q-->>S: 移除控件，再次 processQueue()
            end
        end
    end
```

1. [`playCard`](../../../Classes/scenes/BattleScene.cpp#L114) 用 `selectedIndex` 重新定位。引擎拒绝时只显示原因，不调用 `takeSelected`。成功后用 `playQueue().entries().back()` 取得刚入队的记录，把原控件交给 `QueueView`。
2. [`processQueue`](../../../Classes/scenes/BattleScene.cpp#L148) 遇到 `transitioning_` 或 `queue_->isPlaying()` 立即返回。空闲时只查看 `peekFront()`，真正的出队在下一步。已有动画时，由原动画飞出完成的回调继续推进。
3. [`resolveCard`](../../../Classes/scenes/BattleScene.cpp#L165) 在飞入完成时调用引擎。只有 `step.resolved && step.card` 才播放音效和玩家动作，朝向取 `step.targetId`。原目标被上一张击倒时，新目标可能不同。战斗继续才进入飞出动画。
4. [`refresh`](../../../Classes/scenes/BattleScene.cpp#L184) 依次更新 HUD、结束按钮、棋盘、手牌与可选目标、队列与日志。`refreshSelection` 只处理选择相关内容，`refreshQueue` 同时更新横幅和日志面板。

## 结束回合的三个时点

| 点按钮时 | 引擎实际做什么 | 场景随后做什么 |
| --- | --- | --- |
| 没有规则队列记录 | `endTurn()` 同步完成玩家收尾与敌方阶段 | [`resolveEndTurn`](../../../Classes/scenes/BattleScene.cpp#L178) 播放表现，检查战果。这也可能发生在最后一张已生效、正在飞出时 |
| 队列还有牌 | 只登记 `pendingEndTurn_`，拒绝后续新牌 | 继续飞牌，最后一次飞出后 `processQueue` 在空队列上再推进一次，读 `endTurnExecuted` |
| 有牌排队，但其中一张已经致胜 | 引擎取消后续记录、清结束请求 | 直接结算并清表现队列，不会再进入敌方行动 |

**敌方动画读取刷新前的棋子快照。** 此时引擎已经结算完行动，可能已规划下一轮意图。`playEnemyActions` 先按画面上一次记录的存活与意图启动动作，再刷新状态。毒死、玩家中途倒下等情况下，动画并非逐条回放规则事件。核对实际伤害和出手顺序请看 [`beginEnemyTurn`](../../../Classes/core/BattleEngine.cpp#L285) 和 `BattleState::log()`。

## 一场战斗怎样只离开一次

[`checkBattleEnd`](../../../Classes/scenes/BattleScene.cpp#L208) 要求引擎已结束并且 `session_->settleBattle()` 成功。然后设置 `transitioning_`、清表现队列和选择、刷新控件。败北等 1.0 秒，胜利等 0.9 秒，`leaveBattle` 依据 `RunPhase` 切到结算页或奖励页。`backToMenu` 通过相同的键 `leaveBattle` 取消定时回调。

若某一环卡住，按顺序检查 `playQueue().size()`、`activeId()`、`hasPendingEndTurn()`、`finished()` 和 `session.phase()`。这些值能区分仍在等动画、等待执行结束回合、已判胜尚未写回、已写回等待转场。
