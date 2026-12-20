# BattleEngine 模块

[core 入门](README.md) · [手册目录](../README.md#按模块找文档)

从地图进入战斗、场景何时推进队列、战后如何写回，见 [GameSession 与战斗场景](../run/game-session.md)。

引擎接收出牌或结束回合的请求，按顺序执行效果，再检查胜负。第一次读这段代码，先看[战斗循环](README.md#一场战斗怎样推进)和[出牌从受理到生效](README.md#出牌从受理到生效)。

[出牌校验](#出牌和结束回合如何受理) · [单步结算](#单步推进的分支) · [回合收尾](#结束回合与胜负分支) · [完整分支图](#战斗总览) · [函数表](#完整函数表)

## phase、turn 和 State 的变化规则

同一时刻可以读出两个状态。左边看战斗走到哪个阶段，右边看引擎还有哪些事要处理。图中右侧的判断顺序与 [queueState()](../../../Classes/core/BattleEngine.cpp#L414) 一致。

```mermaid
flowchart TD
    E["已开战的 BattleEngine"] -->|"state().phase()"| S["BattleState · 战斗阶段"]
    E -->|"queueState()"| W{"在等结束回合？"}
    W -->|"是"| P["PendingEndTurn"]
    W -->|"否"| Q{"队列有牌？"}
    Q -->|"有"| R["Resolving"]
    Q -->|"没有"| I["Idle"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class E engine
    class S,I state
    class P,R pending
    class W,Q detail
```

`PlayerTurn` 和 `PendingEndTurn` 能同时成立。此时玩家阶段还没结束，引擎已经停止接收新牌。

**`phase` 是阶段，`turn` 是轮次。** 两个值都在 State，Engine 用 `setPhase()` 切阶段，用 `nextTurn()` 增加轮次。`n` 表示当前这一轮，同一轮包含玩家阶段和敌方阶段。[阶段和回合的读写](../../../Classes/core/BattleState.h#L115)

| 条件 | State 的 `phase` | State 的 `turn` |
| --- | --- | --- |
| `start()` 创建新战斗 | `BattleStart → PlayerTurn` | 初始化为 `1` |
| 出牌入队、登记结束回合，或结算一张牌后战斗继续 | `PlayerTurn` | 当轮 `n` |
| 实际执行结束回合 | `PlayerTurn → EnemyTurn` | 当轮 `n` |
| 敌人行动和中毒处理完，战斗继续 | `EnemyTurn → PlayerTurn` | `n → n + 1` |
| 判定胜负 | 从当前阶段进入 `Victory` 或 `Defeat` | 停在当轮 `n` |

`start()` 先检查敌人列表。列表为空就直接返回，既不会为新引擎创建 State，也不会重置已有战斗。读取 `state()` 前应确认本场已成功建立。有敌人条目时，引擎用 `BattleSetup` 创建 State 并重置队列与等待标记，洗牌后写入 `PlayerTurn`。随后触发开战遗物、刷新敌人意图，再开始首轮的能量恢复和抽牌。[BattleSetup 声明](../../../Classes/core/BattleEngine.h#L17) · [开战分支](../../../Classes/core/BattleEngine.cpp#L16)

`queueState()` 返回 `CardPlayQueueState`。已有结束回合请求时优先返回 `PendingEndTurn`，其余情况下有牌就返回 `Resolving`，未开战或没有待处理操作时返回 `Idle`。这个值和 `state().phase()` 可以同时读取。[队列状态的计算](../../../Classes/core/BattleEngine.cpp#L414)

## 出牌和结束回合如何受理

`playCard()` 和 `endTurn()` 共用两个前置条件。必须已开战并处于 `PlayerTurn`，同时 `pendingEndTurn_` 必须为 `false`。条件未通过就返回失败的 `CommandResult`。[出牌入口](../../../Classes/core/BattleEngine.cpp#L74) · [结束回合入口](../../../Classes/core/BattleEngine.cpp#L197) · [回执字段](battle-types.md#commandresult-请求回执)

- **`playCard()`** 继续校验手牌下标、该位置的卡牌、能量和单体敌人目标。任一项失败就返回原因。通过后从 State 移牌、扣费，再放入 Engine 的队列并返回成功。[校验与入队](../../../Classes/core/BattleEngine.cpp#L83)
- **`endTurn()`** 在队列为空时立即执行回合收尾。在队列有牌时只登记请求并写入日志，下一步仍由队列里的牌优先处理。两种情况都返回成功。[受理结束回合](../../../Classes/core/BattleEngine.cpp#L206)

## 单步推进的分支

`resolveNextCard()` 从上到下判断，命中一项就处理并返回。返回值中的字段属于这一次调用。[单步推进源码](../../../Classes/core/BattleEngine.cpp#L114) · [单步结果字段](battle-types.md#cardplaystepresult-单步结果)

| 条件 | 执行与返回 |
| --- | --- |
| 尚未开战或没有 State | 返回默认结果。 |
| 战斗已结束 | 取消剩余待结算牌，清除等待请求，返回 `battleEnded = true` 和取消数量。 |
| 队列有牌 | 取出队首，按实际目标执行牌效和遗物，弃牌、刷新敌人意图并检查胜负。有效牌返回 `resolved = true`、`card` 和 `targetId`。 |
| 队列为空，仍在 `PlayerTurn` 且有结束回合请求 | 清除标记并执行结束回合，返回 `endTurnExecuted = true`，同时检查是否已分出胜负。 |
| 其余情况 | 返回默认结果。 |

结算单体敌人牌时，原目标失效且仍有存活敌人，就按 State 中的顺序选第一个存活敌人。单步结算若分出胜负，同时返回 `battleEnded = true`，取消剩余牌并清除等待请求。若最后一张牌结算后战斗继续，有等待请求时由**下一次**单步推进执行结束回合。[目标重选](../../../Classes/core/BattleEngine.cpp#L136) · [结算后的分支](../../../Classes/core/BattleEngine.cpp#L158)

## 结束回合与胜负分支

1. **先做玩家收尾。** `executeEndTurnNow()` 切到 `EnemyTurn`，依次弃掉剩余手牌、触发回合结束遗物、处理玩家中毒，再检查胜负。玩家败北时在这里停止。[玩家收尾](../../../Classes/core/BattleEngine.cpp#L218)
2. **再处理敌方行动。** 存活敌人按列表顺序执行各自的意图，每次行动后检查胜负，玩家败北时停止。全部行动结束后统一结算存活敌人的中毒，再检查胜负。[敌人依次行动](../../../Classes/core/BattleEngine.cpp#L245)
3. **战斗继续才进入下一轮。** 结束判定优先检查敌人是否全倒下，再检查玩家是否倒下。敌方结算后若仍在 `EnemyTurn`，Engine 才加一轮、切回 `PlayerTurn`，处理护盾、能量、抽牌并刷新敌人意图。[继续战斗](../../../Classes/core/BattleEngine.cpp#L278) · [胜负判定](../../../Classes/core/BattleEngine.cpp#L399)

战斗继续时，同一次 `executeEndTurnNow()` 可以先切到 `EnemyTurn`，再切回下一轮的 `PlayerTurn`。[进入敌方阶段](../../../Classes/core/BattleEngine.cpp#L218) · [切回玩家阶段](../../../Classes/core/BattleEngine.cpp#L284)

## 战斗总览

从 `PlayerTurn` 往下读。左边是出牌，右边是请求结束回合。图里只画受理成功的操作，拒绝原因在[校验分支](#出牌和结束回合如何受理)。

```mermaid
flowchart TD
    A(["start() · 创建本场状态"]) --> P["PlayerTurn"]
    P -->|"playCard()"| Q["扣费并加入队尾"]
    P -->|"endTurn()"| D{"队列为空？"}
    D -->|"是"| T["executeEndTurnNow()"]
    D -->|"否"| W["登记结束回合请求"]
    Q --> S["resolveNextCard()"]
    W --> S
    S -->|"有牌"| C["结算队首并检查胜负"]
    S -->|"队列空且有请求"| T
    C -->|"继续且仍有待办"| S
    C -->|"继续且无待办"| P
    C -->|"已分胜负"| F(["Victory 或 Defeat"])
    T -->|"已分胜负"| F
    T -->|"敌方阶段后仍继续"| N["轮次加一"]
    N --> P

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef outcome fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class P,S,C engine
    class T,N state
    class Q,W pending
    class A,D detail
    class F outcome
```

图中的回线表示下一步可以走的路径。每次推进都要由调用方再次调用 `resolveNextCard()`，或由 `flushPlayQueue()` 循环调用。`executeEndTurnNow()` 一开始就切到 `EnemyTurn`，内部顺序见[结束回合与胜负分支](#结束回合与胜负分支)。

**两条路都在 `executeEndTurnNow()` 汇合。** 队列起初为空，由 `endTurn()` 当次调用执行。队列起初有牌，最后一张结算后若战斗继续，由下一次 `resolveNextCard()` 调用执行。[立即执行](../../../Classes/core/BattleEngine.cpp#L213) · [等待后执行](../../../Classes/core/BattleEngine.cpp#L170)

## 完整函数表

标有「内部」的是 `private` 函数。返回类型的字段和含义可以查 [BattleTypes](battle-types.md)。[接口声明](../../../Classes/core/BattleEngine.h#L30)

### 开战与读取状态

| 接口 | 输入 | 输出 | 在流程中的用途 |
| --- | --- | --- | --- |
| [start](../../../Classes/core/BattleEngine.cpp#L16) | `BattleSetup setup` | `void` | 敌人列表为空时直接返回。否则创建 State，重置队列和等待请求，开启第一轮。 |
| [beginPlayerTurn](../../../Classes/core/BattleEngine.cpp#L50)（内部） | 无 | `void` | 按回合与角色规则处理玩家护盾，再恢复能量并抽牌。 |
| [started() const](../../../Classes/core/BattleEngine.h#L67) | 无 | `bool` | 检查开战标记和本场 State 是否都已建立。 |
| [state() const](../../../Classes/core/BattleEngine.h#L45) | 无 | `const BattleState&` | 开战后读取引擎持有的那份战况。 |

### 出牌与查看队列

| 接口 | 输入 | 输出 | 在流程中的用途 |
| --- | --- | --- | --- |
| [playCard](../../../Classes/core/BattleEngine.cpp#L74) | `int handIndex`、`const std::string& targetId` | `CommandResult` | 校验阶段、手牌、费用和目标。通过后移出手牌、扣费并入队。 |
| [playQueue() const](../../../Classes/core/BattleEngine.h#L49) | 无 | `const CardPlayQueue&` | 读取待结算牌及其顺序。 |
| [hasPendingPlays() const](../../../Classes/core/BattleEngine.h#L53) | 无 | `bool` | 检查队列里是否还有牌。 |
| [queueState() const](../../../Classes/core/BattleEngine.cpp#L414) | 无 | `CardPlayQueueState` | 返回 `Idle`、`Resolving` 或 `PendingEndTurn`。等待结束回合时优先报告 `PendingEndTurn`。 |

### 逐张结算与检查胜负

| 接口 | 输入 | 输出 | 在流程中的用途 |
| --- | --- | --- | --- |
| [resolveNextCard](../../../Classes/core/BattleEngine.cpp#L114) | 无 | `CardPlayStepResult` | 结算队首的一张牌。队列为空时可执行等待中的结束回合。战斗结束时清理剩余牌。 |
| [flushPlayQueue](../../../Classes/core/BattleEngine.cpp#L182) | 无 | `int` | 反复调用 `resolveNextCard()` 直到处理完或无法推进，返回实际结算的牌数。 |
| [hasPendingWork() const](../../../Classes/core/BattleEngine.h#L61) | 无 | `bool` | 检查是否还有待结算的牌或等待执行的结束回合。 |
| [triggerRelics](../../../Classes/core/BattleEngine.cpp#L359)（内部） | `RelicTrigger trigger`、`const Card* card = nullptr`、`const std::string& targetId = {}` | `void` | 按获得顺序触发开战、出牌或回合结束的遗物回调，出牌回调传入卡牌和实际目标 ID。 |
| [refreshEnemyIntents](../../../Classes/core/BattleEngine.cpp#L346)（内部） | 无 | `void` | 用当前的 State 让所有存活敌人重新规划意图。 |
| [cancelPendingPlays](../../../Classes/core/BattleEngine.cpp#L384)（内部） | `const std::string& reasonLog` | `int` | 清空待结算队列，将其中的牌放进 State 的弃牌堆，写明原因并返回取消张数。 |
| [checkBattleEnd](../../../Classes/core/BattleEngine.cpp#L399)（内部） | 无 | `void` | 先查敌人是否全部倒下，再查玩家是否倒下。分出胜负时更新 State 的 `phase`。 |
| [finished() const](../../../Classes/core/BattleEngine.cpp#L428) | 无 | `bool` | 检查已开战的战斗是否进入 `Victory` 或 `Defeat`。 |

### 结束回合与敌方行动

| 接口 | 输入 | 输出 | 在流程中的用途 |
| --- | --- | --- | --- |
| [endTurn](../../../Classes/core/BattleEngine.cpp#L197) | 无 | `CommandResult` | 受理结束回合请求。队列空时立即执行，有牌时登记等待标记。 |
| [hasPendingEndTurn() const](../../../Classes/core/BattleEngine.h#L57) | 无 | `bool` | 读取是否已有等待执行的结束回合请求。 |
| [executeEndTurnNow](../../../Classes/core/BattleEngine.cpp#L218)（内部） | 无 | `void` | 切到 `EnemyTurn`，弃手牌，触发回合结束遗物，结算玩家中毒并检查胜负。 |
| [beginEnemyTurn](../../../Classes/core/BattleEngine.cpp#L245)（内部） | 无 | `void` | 让存活敌人依次行动，再统一结算敌方中毒。战斗继续时进入下一轮。 |
| [executeEnemyIntent](../../../Classes/core/BattleEngine.cpp#L290)（内部） | `Enemy& enemy` | `void` | 结算一名敌人当前的意图，再推进它的行动序号。 |
