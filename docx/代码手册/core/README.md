# core 入门｜一场战斗中各个类怎样协作

[手册目录](../README.md#按模块找文档) · [内容定义](../data/README.md) · [整局流程](../run/README.md)

## 单场战斗总图

单机和双人合作共用一个引擎。先按下文了解单机队列，再对照[双人确认顺序](../../../docs/联机/09-代码与消息.md#先从一次出牌读起)。合作模式按座位选择玩家，所有存活玩家都结束后才换轮。

**`BattleEngine` 决定下一步，`BattleState` 保存本场战况。** 先记住三件事。开战时引擎拿到一份全新的状态。打牌时先入队，牌效留到出队时执行。只有收到结束请求、处理完待结算牌且战斗仍在继续，才会换回合。

[看对象归属](#先分清-engine-和-state) · [追一张牌的目标](#出牌从受理到生效) · [查一次伤害](#扣血和判定胜负由谁负责) · [查最后一张牌与结束请求](#结束回合与出牌队列怎样衔接)

### 从开战到一张牌生效

[BattleBuilder](../run/battle-builder.md) 根据整局进度和遭遇造出本场对象。组装失败时留在原来的地图位置。成功后，沿图中「出牌」这一支往下读。每次推进最多结算一张牌。

```mermaid
flowchart TD
    Start["BattleEngine::start 建立 BattleState"] --> First["洗牌，触发开战遗物"]
    First --> Begin["准备首轮能量和手牌，刷新敌人意图"]
    Begin --> Input{"玩家请求"}
    Input -->|"出牌"| Gate{"通过出牌校验？"}
    Gate -->|"否"| Bad["返回原因，手牌和能量不变"]
    Gate -->|"是"| Queue["离手、扣费、加入队尾"]
    Queue -->|"推进一步"| Card["取队首，确认实际目标"]
    Card --> Apply["执行各项效果，再调用出牌遗物"]
    Apply --> Check["弃牌，检查连击，刷新意图"]
    Check --> Result{"分出胜负？"}
    Result -->|"是"| Done["取消余牌与结束请求，交回整局"]
    Result -->|"否"| Wait["等待下次推进或玩家操作"]
    Input -->|"结束回合"| Turn["有牌先登记，空队列直接收尾"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef boundary fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class Start,Begin,Card,Check engine
    class First,Queue state
    class Apply,Turn rule
    class Gate,Input,Result detail
    class Bad,Done,Wait boundary
```

图中「推进一步」是一次 [`resolveNextCard()`](battle-engine.md#单步推进的分支)。图形版由飞入动画触发，控制台在出牌成功后立即推进。等待中的牌还未生效，后面可以继续排队。若已经登记结束请求，只能继续结算。

### 从玩家收尾到下一轮

有待办时，[最后一张牌出队](#结束回合与出牌队列怎样衔接)和执行结束请求分属两次调用。真正进入 `executeEndTurnNow` 后，下面整段流程在一次调用中完成。

```mermaid
flowchart TD
    Close["切到 EnemyTurn，弃置剩余手牌"] --> Relic["触发回合结束遗物"]
    Relic --> Tick["玩家中毒扣血并减一层"]
    Tick --> Alive{"玩家存活？"}
    Alive -->|"否"| Defeat(["Defeat · 败北"])
    Alive -->|"是"| Poison["第一遍，存活敌人统一结算中毒"]
    Poison --> More{"第二遍，还有活敌待行动？"}
    More -->|"有"| Act["清该敌旧盾，执行已保存的意图"]
    Act --> Survive{"玩家存活？"}
    Survive -->|"否"| Defeat
    Survive -->|"是"| More
    More -->|"没有"| Done{"敌人全灭？"}
    Done -->|"是"| Victory(["Victory · 胜利"])
    Done -->|"否"| Next["轮次加一，回到 PlayerTurn"]
    Next --> Open["处理余盾，恢复能量，抽牌，刷新意图"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef boundary fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class Close,Act,Next engine
    class Tick,Poison,Open state
    class Relic rule
    class Alive,More,Survive,Done detail
    class Defeat,Victory boundary
```

把[灰蛾战的第 2 回合](../../../docs/16-图形界面操作说明.md#实战复盘为什么护盾没挡住-2-点伤害)代入。灰烬舞者带着 2 毒和 2 盾结束回合。玩家中毒后还有 60 血，灰蛾没有中毒，便按计划获得 6 盾。下一轮开始，舞者的旧盾才被清空。若一场战斗在图中提前结束，[`GameSession::settleBattle`](../run/game-session.md#结果如何回到地图)会把战果交给 `RunState`。

### 一场战斗怎样推进

**提交请求和推进战斗是两件事。** 界面或控制台提交出牌、结束回合的请求，再按需调用 `resolveNextCard()` 推进一次。想同时看队列和回合的分支，参阅[引擎总览](battle-engine.md#战斗总览)。

- **能否接收新请求？** 引擎只在玩家阶段接收请求。已登记结束回合时，仍能推进队列，但不能继续出牌或重复请求结束。出牌还要[校验手牌、能量和目标](battle-engine.md#出牌和结束回合如何受理)，失败时不会扣费或移牌。
- **队列为空会自动换回合吗？** 只有收到结束请求才会收尾。没有待办时，推进不会改变战况。队列里还有牌时，只要没登记结束请求，仍可继续提交合法的出牌请求。[看等待标记怎样变化](#结束回合与出牌队列怎样衔接)
- **引擎先检查哪一方？** 每次[检查胜负](../../../Classes/core/BattleEngine.cpp#L456)都先查敌人是否全灭。全灭就判胜，否则再看玩家是否倒下。双方都还有存活单位时，战斗继续。

**敌人行动可能中途停止。** 引擎在[玩家回合收尾后](../../../Classes/core/BattleEngine.cpp#L276)和[每名敌人行动后](../../../Classes/core/BattleEngine.cpp#L311)检查胜负。玩家倒下，剩余敌人就不再行动。进入敌方阶段后，[先统一结算敌方中毒](../../../Classes/core/BattleEngine.cpp#L288)，再遍历存活敌人。若最后一名敌人被毒死，这一轮玩家不会再挨打。

双方仍有存活单位时，引擎才[进入下一轮](../../../Classes/core/BattleEngine.cpp#L322)，处理[玩家护盾](../data/角色character模块.md#守灯人的护盾怎样保留)、恢复能量、让 `Deck` [补充手牌](deck.md#开战和抽牌)，再让存活的 `Enemy` [重新规划意图](../data/enemy.md#什么时候刷新什么时候执行)。

## 按总图查专题

| 图中的类或系统 | 它们怎样配合 | 继续看 |
| --- | --- | --- |
| `RunState`、`Encounter`、`data` | `BattleBuilder` 按整局进度和遭遇配置创建本场对象，`createBattle` 检查内容完整后把开战参数交给新引擎。 | [组装战斗](../run/battle-builder.md#从三个输入得到一份开战参数) · [内容定义](../data/README.md) |
| `BattleEngine`、`BattleState` | 引擎持有战况和出牌队列，界面与控制台通过引擎提交操作、读取结果。 | [对象归属图](#先分清-engine-和-state) · [引擎分支图](battle-engine.md#战斗总览) |
| `Deck`、`CardPlayQueue` | 出牌请求通过后，队列暂存已离手的牌。引擎取出并结算后，再把牌交回弃牌堆。 | [牌堆流转](deck.md#三堆牌怎样流转) · [谁取队首](card-play-queue.md#队首由谁取走) · [等待结束回合](#结束回合与出牌队列怎样衔接) |
| `Card`、`Effect` | 卡牌决定效果顺序。效果通过本场战况找到单位或牌堆，执行各自的规则。 | [出牌时序](#出牌从受理到生效) · [卡牌定义](../data/卡牌card模块.md#card) · [效果循环](效果effect.md#effect) |
| `Relic`、`BattleState` | 引擎在开战、牌效完成和玩家回合结束时分发事件，遗物按获得顺序响应。 | [遗物回调](../data/遗物模块relic.md#引擎如何选择回调) |
| `Enemy`、`Actor` | 敌人根据战况选择意图，引擎在敌方阶段执行。玩家和敌人共用单位的生命、护盾和状态规则。 | [伤害判定](#扣血和判定胜负由谁负责) · [意图刷新与执行](../data/enemy.md#什么时候刷新什么时候执行) · [单位关系](战斗单位actor.md#玩家和敌人怎样共用一套接口) |
| `BattleState`、`RunState` | 引擎把胜负写进本场阶段，图形版与控制台都通过 `GameSession` 把结果交回整局。 | [胜负分支](battle-engine.md#结束回合与胜负分支) · [战后写回](../run/run-state.md#一次战斗只结算一次) |

## 先分清 Engine 和 State

[回到总图](#单场战斗总图) · 这张图只看**对象归属**。实线表示持有或记录，虚线表示继承。`Deck` 和 `CardPlayQueue` 都指向 `Card`，因为一张牌从手中移入队列后，持有它的对象变了。

```mermaid
flowchart TD
    Engine["BattleEngine · 调度战斗"] -->|"持有"| Queue["CardPlayQueue · 出牌队列"]
    Engine -->|"创建并持有"| State["BattleState · 本场战况"]
    Engine -->|"记录"| Wait["结束回合的等待标记"]

    State -->|"持有"| Deck["Deck · 牌堆"]
    State -->|"按获得顺序保存"| Relic["Relic · 遗物"]
    State -->|"保存敌人列表"| Enemy["Enemy · 敌人"]
    State -->|"直接保存玩家"| Actor["Actor · 战斗单位"]
    Enemy -.->|"继承"| Actor

    Queue -->|"暂存已离手的牌"| Card["Card · 卡牌"]
    Deck -->|"保存各堆中的牌"| Card
    Card -->|"按顺序组合"| Effect["Effect · 卡牌效果"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class Engine engine
    class State,Actor,Deck state
    class Card,Effect,Relic,Enemy rule
    class Queue,Wait detail
```

`BattleState` 保存本场的 `Enemy` 和 `Relic`。`BattleEngine` 负责让敌人规划意图，也负责触发遗物回调。敌人规划时读取战况，遗物回调和卡牌效果可以修改战况。

**队列、等待标记和本回合连击计数都留在引擎里。** 即使 `BattleState` 里仍是 `PlayerTurn`，引擎也可能已经受理了结束回合请求，正在等队列清空。

读取 `engine.state()` 前，先确认本场已成功开战。[start()](../../../Classes/core/BattleEngine.cpp#L16) 收到空敌人列表时会直接返回。新引擎此时还没有战况，已有战况的引擎则保留原状。

| 要确认的事 | 从哪里读 |
| --- | --- |
| 当前阶段和轮次 | `engine.state().phase()`、`engine.state().turn()` |
| 玩家、敌人、牌堆和能量 | `engine.state()` 返回本场战况的只读引用 |
| 还有哪些牌在排队 | `engine.playQueue()` |
| 是否有等待执行的结束回合请求 | `engine.hasPendingEndTurn()` |

[引擎持有的成员](../../../Classes/core/BattleEngine.h#L92) · [战斗状态里的成员](../../../Classes/core/BattleState.h#L139)

## 出牌从受理到生效

[回到总图](#单场战斗总图) · **为什么提交时选中的敌人和最终受伤的敌人可能不同？** 这张时序图跟踪同一张牌的目标 ID。入队到出队之间，排在前面的牌可能改变战况。

```mermaid
sequenceDiagram
    participant E as BattleEngine
    participant Q as CardPlayQueue
    participant S as BattleState
    participant C as Card 与 Effect
    participant R as Relic
    E->>S: 从手牌取出卡牌并扣费
    E->>Q: 保存这张牌和原目标 ID
    Note over E,Q: 受理成功，等待这张牌到达队首
    E->>Q: 取出队首记录
    Q-->>E: 卡牌和原目标 ID
    opt 需要单体敌人目标
        E->>S: 查询原目标
        S-->>E: 返回单位或空指针
        alt 原目标存活
            E->>E: 沿用原目标 ID
        else 原目标失效
            E->>S: 查询存活敌人
            S-->>E: 返回按原顺序排列的列表
            E->>E: 有候选时改选首个存活敌人
        end
    end
    E->>C: 传入本场战况与本次目标 ID
    C->>S: 各项效果按顺序读写战况
    E->>R: 传入同一张牌与本次目标 ID
    R->>S: 按遗物规则读写战况
    E->>S: 将这张牌移入弃牌堆
    opt 灰烬舞者本回合结算张数为 3 的倍数
        E->>S: 每名存活敌人分别承受 3 点普通伤害
    end
    E->>S: 刷新意图并检查胜负
```

- **提交时**，单体敌人牌选中了无效或已倒下的目标，引擎会[拒绝出牌](../../../Classes/core/BattleEngine.cpp#L99)。[请求回执](battle-types.md#commandresult-请求回执)中的 `ok` 只说明请求是否通过。
- **出队时**，如果原目标已失效，引擎会按列表顺序[改选第一个存活的敌人](../../../Classes/core/BattleEngine.cpp#L140)。同一张牌的多项效果和出牌遗物共用这次选定的 ID。要看实际目标，读 [CardPlayStepResult](battle-types.md#cardplaystepresult-单步结果) 的 `targetId`。
- **若前一张牌已经结束战斗**，引擎[取消并弃掉剩余牌](../../../Classes/core/BattleEngine.cpp#L185)，这些牌不会再改选目标、执行牌效或触发出牌遗物。

[连续两张牌指定同一目标的测试](../../../tests/test_battle.cpp#L504) · [一张牌怎样执行多项效果](效果effect.md#effect)

## 扣血和判定胜负由谁负责

[回到总图](#单场战斗总图) · **一次伤害先改变一个单位，战斗是否结束由引擎另行检查。** 卡牌的伤害效果和敌人的攻击都调用 [Actor::takeDamage](../../../Classes/core/Actor.cpp#L23)。这里把一次伤害展开，直到能确定该单位还活着还是已经倒下。

```mermaid
flowchart TD
    Hit["卡牌或敌人造成普通伤害"] --> Hurt["Actor · 接收伤害"]
    Burst["引爆 · 先消耗中毒层数"] --> Hurt
    Tick["中毒发作 · 按当前层数"] --> Hurt
    Hurt --> Valid{"伤害有效？"}
    Valid -->|"已倒下或伤害非正"| None(["生命和护盾不变"])
    Valid -->|"目标存活且伤害为正"| Bypass{"无视护盾？"}
    Bypass -->|"中毒发作"| Loss["扣除生命，最低为零"]
    Bypass -->|"普通伤害或引爆"| Block["先消耗护盾"]
    Block -->|"全部抵消"| Absorb(["只扣护盾"])
    Block -->|"还有剩余伤害"| Loss
    Loss --> Alive{"生命归零？"}
    Alive -->|"是"| Down(["单位倒下"])
    Alive -->|"否"| Up(["单位存活"])

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef boundary fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class Hurt engine
    class Block,Loss state
    class Hit,Burst,Tick rule
    class Valid,Bypass,Alive detail
    class None,Absorb,Down,Up boundary
```

[中毒发作](../../../Classes/core/Actor.cpp#L89)按当前层数扣血，保留护盾，随后层数减一。[引爆](../../../Classes/core/Effect.cpp#L94)先消耗层数，再把伤害交给护盾抵扣。具体数值可以对照 [Actor 的受伤示例](战斗单位actor.md#受伤结算示例)。

**同一张牌有多项效果时，某一项把敌人的生命降到零，接下来会怎样？** `Card` 继续按顺序调用其余效果，各效果自行判断能否作用于目标。引擎触发出牌遗物、弃牌、检查[灰烬舞者连击](battle-engine.md#第三张牌怎样触发连击)并刷新敌人意图，随后才做这张牌的[胜负检查](../../../Classes/core/BattleEngine.cpp#L181)。

## 结束回合与出牌队列怎样衔接

[回到总图](#单场战斗总图) · **最后一张牌结算完，为什么轮次还没变？** 需要同时看队列和结束请求。下表中每行记录一次调用返回后的状态，假设战斗仍在继续。

| 调用返回后 | 还有牌排队 | 正在等待结束回合 | 此时的阶段和轮次 |
| --- | --- | --- | --- |
| 队列有牌时，`endTurn()` 受理请求 | 是 | 是 | 本轮玩家阶段，拒绝新请求 |
| `resolveNextCard()` 结算了最后一张牌 | 否 | 是 | 仍是本轮玩家阶段 |
| 再调用一次 `resolveNextCard()`，执行已登记的请求 | 否 | 否 | 敌方行动完毕，进入下一轮玩家阶段 |

如果提交 `endTurn()` 时队列本来就空，引擎会[当次执行收尾](../../../Classes/core/BattleEngine.cpp#L255)。表中后两行对应两次 `resolveNextCard()` 调用。结算最后一张牌的那次返回 `resolved = true`，下一次执行等待请求才返回 `endTurnExecuted = true`。

[图形版](../../../Classes/scenes/BattleScene.cpp#L148)由飞入、飞出完成回调分步推进，队列空了还会[检查等待请求](../../../Classes/scenes/BattleScene.cpp#L154)。[控制台](../../../Classes/run/ActRunner.cpp#L167)通常用 `flushPlayQueue()` 连续推进。两端共用相同的结算规则。

[登记请求](../../../Classes/core/BattleEngine.cpp#L248) · [执行等待请求](../../../Classes/core/BattleEngine.cpp#L192) · [对照测试](../../../tests/test_battle.cpp#L424)

## 后续加功能时怎样查

先在[总图](#单场战斗总图)里找出**谁触发、谁执行、谁保存结果**，再从[专题索引](#按总图查专题)进入对应的类。如果改动会影响结算顺序，还要检查[队列中途分出胜负](../../../tests/test_battle.cpp#L386)和[结束回合等待队列清空](../../../tests/test_battle.cpp#L424)这两条路径。具体内容的定义见 [data 导读](../data/README.md)。
