# BattleEngine 模块

## 战斗总览

```mermaid
graph TD
    CLIENT["界面 / 控制台"] -->|调用| ENGINE["BattleEngine"]
    TYPES["BattleTypes.h"] -. 提供共用类型 .-> ENGINE
    ENGINE -->|持有并读写| STATE["BattleState<br/>phase、turn、单位、牌堆、能量"]
    ENGINE -->|持有| QUEUE["playQueue_ 和 pendingEndTurn_<br/>queueState() 返回 CardPlayQueueState"]

    ENGINE --> START["start()"]
    START -->|有敌人条目| INIT["创建 State → setPhase(PlayerTurn) → beginPlayerTurn()"]
    START -->|敌人列表为空| STOP["直接返回"]

    ENGINE --> PLAY["playCard()"]
    PLAY -->|校验通过| ENQUEUE["takeFromHand() → spendEnergy() → enqueueBack()<br/>返回 CommandResult"]
    ENGINE --> END_TURN{"endTurn() 受理后<br/>待结算队列为空？"}
    END_TURN -->|空：当次调用| MERGE["executeEndTurnNow()"]
    END_TURN -->|有牌：登记等待| WAIT["pendingEndTurn_ = true<br/>phase 保持 PlayerTurn，先返回 CommandResult"]

    ENQUEUE -->|调用方推进| STEP{"resolveNextCard()<br/>按分支返回 CardPlayStepResult"}
    WAIT -->|调用方推进| STEP
    STEP -->|战斗已结束| CANCEL["cancelPendingPlays()<br/>清除等待标记"]
    STEP -->|队列有牌| RESOLVE["popFront() → Card::play() → triggerRelics(CardPlayed, …)<br/>moveToDiscard() → refreshEnemyIntents() → checkBattleEnd()"]
    RESOLVE -->|分出胜负| CANCEL
    RESOLVE -->|战斗继续：下次推进| STEP
    STEP -->|队列空、仍在 PlayerTurn、有等待请求| CLEAR["pendingEndTurn_ = false"]
    STEP -->|尚未开战或暂无操作| DEFAULT_STEP["返回默认单步结果"]
    CLEAR --> MERGE

    MERGE --> CLOSE["setPhase(EnemyTurn) → discardHand() → triggerRelics(TurnEnd)<br/>结算玩家中毒 → checkBattleEnd()"]
    CLOSE -->|玩家败北| FINISH["战斗结束：Victory 或 Defeat"]
    CLOSE -->|阶段为非 Defeat| ENEMY["beginEnemyTurn()<br/>逐个 executeEnemyIntent() 并检查胜负<br/>敌方中毒 → checkBattleEnd()"]
    ENEMY -->|分出胜负| FINISH
    ENEMY -->|仍在 EnemyTurn| NEXT["nextTurn() → setPhase(PlayerTurn)<br/>beginPlayerTurn() → refreshEnemyIntents()"]
    CANCEL --> FINISH

    classDef engine fill:#eaf2ff,stroke:#456796,color:#172739
    classDef merge fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    class ENGINE,STEP,END_TURN engine
    class MERGE merge
```

**两条路都在 `executeEndTurnNow()` 汇合。** 队列起初为空，由 `endTurn()` 当次调用执行。队列起初有牌，最后一张结算后若战斗继续，由下一次 `resolveNextCard()` 调用执行。[立即执行](../Classes/core/BattleEngine.cpp#L198) · [等待后执行](../Classes/core/BattleEngine.cpp#L162)

## phase、turn 和 State 的变化规则

**`phase` 是阶段，`turn` 是轮次。** 两个值都在 State，Engine 用 `setPhase()` 切阶段，用 `nextTurn()` 增加轮次。`n` 表示当前这一轮，同一轮包含玩家阶段和敌方阶段。[阶段和回合的读写](../Classes/core/BattleState.h#L114)

| 条件 | State 的 `phase` | State 的 `turn` |
| --- | --- | --- |
| `start()` 创建新战斗 | `BattleStart → PlayerTurn` | 初始化为 `1` |
| 出牌入队、登记结束回合，或结算一张牌后战斗继续 | `PlayerTurn` | 当轮 `n` |
| 实际执行结束回合 | `PlayerTurn → EnemyTurn` | 当轮 `n` |
| 敌人行动和中毒处理完，战斗继续 | `EnemyTurn → PlayerTurn` | `n → n + 1` |
| 判定胜负 | 从当前阶段进入 `Victory` 或 `Defeat` | 停在当轮 `n` |

`start()` 先检查敌人列表。列表为空就直接返回。有敌人条目时，引擎用 `BattleSetup` 创建 State 并重置队列与等待标记，洗牌后写入 `PlayerTurn`。随后触发开战遗物、刷新敌人意图，再开始首轮的能量恢复和抽牌。[BattleSetup 声明](../Classes/core/BattleEngine.h#L17) · [开战分支](../Classes/core/BattleEngine.cpp#L9)

`queueState()` 返回 `CardPlayQueueState`。已有结束回合请求时优先返回 `PendingEndTurn`，其余情况下有牌就返回 `Resolving`，未开战或没有待处理操作时返回 `Idle`。这个值和 `state().phase()` 可以同时读取。[队列状态的计算](../Classes/core/BattleEngine.cpp#L405)

## 出牌和结束回合如何受理

`playCard()` 和 `endTurn()` 共用两个前置条件。必须已开战并处于 `PlayerTurn`，同时 `pendingEndTurn_` 必须为 `false`。条件未通过就返回失败的 `CommandResult`。[出牌入口](../Classes/core/BattleEngine.cpp#L67) · [结束回合入口](../Classes/core/BattleEngine.cpp#L189) · [回执字段](battle-types.md#commandresult-请求回执)

- **`playCard()`** 继续校验手牌下标、该位置的卡牌、能量和单体敌人目标。任一项失败就返回原因。通过后从 State 移牌、扣费，再放入 Engine 的队列并返回成功。[校验与入队](../Classes/core/BattleEngine.cpp#L76)
- **`endTurn()`** 在队列为空时立即执行回合收尾。在队列有牌时只登记请求并写入日志，下一步仍由队列里的牌优先处理。两种情况都返回成功。[受理结束回合](../Classes/core/BattleEngine.cpp#L198)

## 单步推进的分支

`resolveNextCard()` 从上到下判断，命中一项就处理并返回。返回值中的字段属于这一次调用。[单步推进源码](../Classes/core/BattleEngine.cpp#L107) · [单步结果字段](battle-types.md#cardplaystepresult-单步结果)

| 条件 | 执行与返回 |
| --- | --- |
| 尚未开战或没有 State | 返回默认结果。 |
| 战斗已结束 | 取消剩余待结算牌，清除等待请求，返回 `battleEnded = true` 和取消数量。 |
| 队列有牌 | 取出队首，按实际目标执行牌效和遗物，弃牌、刷新敌人意图并检查胜负。有效牌返回 `resolved = true`、`card` 和 `targetId`。 |
| 队列为空，仍在 `PlayerTurn` 且有结束回合请求 | 清除标记并执行结束回合，返回 `endTurnExecuted = true`，同时检查是否已分出胜负。 |
| 其余情况 | 返回默认结果。 |

结算单体敌人牌时，原目标失效且仍有存活敌人，就按 State 中的顺序选第一个存活敌人。单步结算若分出胜负，同时返回 `battleEnded = true`，取消剩余牌并清除等待请求。若最后一张牌结算后战斗继续，有等待请求时由**下一次**单步推进执行结束回合。[目标重选](../Classes/core/BattleEngine.cpp#L127) · [结算后的分支](../Classes/core/BattleEngine.cpp#L149)

## 结束回合与胜负分支

1. **先做玩家收尾。** `executeEndTurnNow()` 切到 `EnemyTurn`，依次弃掉剩余手牌、触发回合结束遗物、处理玩家中毒，再检查胜负。玩家败北时在这里停止。[玩家收尾](../Classes/core/BattleEngine.cpp#L210)
2. **再处理敌方行动。** 存活敌人按列表顺序执行各自的意图，每次行动后检查胜负，玩家败北时停止。全部行动结束后统一结算存活敌人的中毒，再检查胜负。[敌人依次行动](../Classes/core/BattleEngine.cpp#L237)
3. **战斗继续才进入下一轮。** 结束判定优先检查敌人是否全倒下，再检查玩家是否倒下。敌方结算后若仍在 `EnemyTurn`，Engine 才加一轮、切回 `PlayerTurn`，处理护盾、能量、抽牌并刷新敌人意图。[继续战斗](../Classes/core/BattleEngine.cpp#L270) · [胜负判定](../Classes/core/BattleEngine.cpp#L390)

战斗继续时，同一次 `executeEndTurnNow()` 可以先切到 `EnemyTurn`，再切回下一轮的 `PlayerTurn`。[进入敌方阶段](../Classes/core/BattleEngine.cpp#L210) · [切回玩家阶段](../Classes/core/BattleEngine.cpp#L275)

## 完整函数表

标有「内部」的是 `private` 函数。返回类型的字段和含义可以查 [BattleTypes](battle-types.md)。[接口声明](../Classes/core/BattleEngine.h#L30)

### 开战与读取状态

| 接口 | 输入 | 输出 | 在流程中的用途 |
| --- | --- | --- | --- |
| [start](../Classes/core/BattleEngine.cpp#L9) | `BattleSetup setup` | `void` | 敌人列表为空时直接返回。否则创建 State，重置队列和等待请求，开启第一轮。 |
| [beginPlayerTurn](../Classes/core/BattleEngine.cpp#L43)（内部） | 无 | `void` | 按回合与角色规则处理玩家护盾，再恢复能量并抽牌。 |
| [started() const](../Classes/core/BattleEngine.h#L67) | 无 | `bool` | 检查开战标记和本场 State 是否都已建立。 |
| [state() const](../Classes/core/BattleEngine.h#L45) | 无 | `const BattleState&` | 开战后读取引擎持有的那份战况。 |

### 出牌与查看队列

| 接口 | 输入 | 输出 | 在流程中的用途 |
| --- | --- | --- | --- |
| [playCard](../Classes/core/BattleEngine.cpp#L67) | `int handIndex`、`const std::string& targetId` | `CommandResult` | 校验阶段、手牌、费用和目标。通过后移出手牌、扣费并入队。 |
| [playQueue() const](../Classes/core/BattleEngine.h#L49) | 无 | `const CardPlayQueue&` | 读取待结算牌及其顺序。 |
| [hasPendingPlays() const](../Classes/core/BattleEngine.h#L53) | 无 | `bool` | 检查队列里是否还有牌。 |
| [queueState() const](../Classes/core/BattleEngine.cpp#L405) | 无 | `CardPlayQueueState` | 返回 `Idle`、`Resolving` 或 `PendingEndTurn`。等待结束回合时优先报告 `PendingEndTurn`。 |

### 逐张结算与检查胜负

| 接口 | 输入 | 输出 | 在流程中的用途 |
| --- | --- | --- | --- |
| [resolveNextCard](../Classes/core/BattleEngine.cpp#L107) | 无 | `CardPlayStepResult` | 结算队首的一张牌。队列为空时可执行等待中的结束回合。战斗结束时清理剩余牌。 |
| [flushPlayQueue](../Classes/core/BattleEngine.cpp#L174) | 无 | `int` | 反复调用 `resolveNextCard()` 直到处理完或无法推进，返回实际结算的牌数。 |
| [hasPendingWork() const](../Classes/core/BattleEngine.h#L61) | 无 | `bool` | 检查是否还有待结算的牌或等待执行的结束回合。 |
| [triggerRelics](../Classes/core/BattleEngine.cpp#L350)（内部） | `RelicTrigger trigger`、`const Card* card = nullptr`、`const std::string& targetId = {}` | `void` | 按获得顺序触发开战、出牌或回合结束的遗物回调，出牌回调传入卡牌和实际目标 ID。 |
| [refreshEnemyIntents](../Classes/core/BattleEngine.cpp#L338)（内部） | 无 | `void` | 用当前的 State 让所有存活敌人重新规划意图。 |
| [cancelPendingPlays](../Classes/core/BattleEngine.cpp#L375)（内部） | `const std::string& reasonLog` | `int` | 清空待结算队列，将其中的牌放进 State 的弃牌堆，写明原因并返回取消张数。 |
| [checkBattleEnd](../Classes/core/BattleEngine.cpp#L390)（内部） | 无 | `void` | 先查敌人是否全部倒下，再查玩家是否倒下。分出胜负时更新 State 的 `phase`。 |
| [finished() const](../Classes/core/BattleEngine.cpp#L419) | 无 | `bool` | 检查已开战的战斗是否进入 `Victory` 或 `Defeat`。 |

### 结束回合与敌方行动

| 接口 | 输入 | 输出 | 在流程中的用途 |
| --- | --- | --- | --- |
| [endTurn](../Classes/core/BattleEngine.cpp#L189) | 无 | `CommandResult` | 受理结束回合请求。队列空时立即执行，有牌时登记等待标记。 |
| [hasPendingEndTurn() const](../Classes/core/BattleEngine.h#L57) | 无 | `bool` | 读取是否已有等待执行的结束回合请求。 |
| [executeEndTurnNow](../Classes/core/BattleEngine.cpp#L210)（内部） | 无 | `void` | 切到 `EnemyTurn`，弃手牌，触发回合结束遗物，结算玩家中毒并检查胜负。 |
| [beginEnemyTurn](../Classes/core/BattleEngine.cpp#L237)（内部） | 无 | `void` | 让存活敌人依次行动，再统一结算敌方中毒。战斗继续时进入下一轮。 |
| [executeEnemyIntent](../Classes/core/BattleEngine.cpp#L282)（内部） | `Enemy& enemy` | `void` | 结算一名敌人当前的意图，再推进它的行动序号。 |
