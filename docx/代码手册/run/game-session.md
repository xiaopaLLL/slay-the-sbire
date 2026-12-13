# GameSession 怎样管理一整局游戏

[run 入门](README.md) · [GameSession.h](../../../Classes/run/GameSession.h#L32) · [GameSession.cpp](../../../Classes/run/GameSession.cpp#L16) · [控制台 ActRunner](act-runner.md)

**界面决定怎样呈现选择，会话决定这次选择能否生效。** 图形版的各个场景通过 [instance()](../../../Classes/run/GameSession.cpp#L16) 共用一个会话。[ActRunner](../../../Classes/run/ActRunner.h#L39) 自己持有另一个会话。两者的地图、随机数、战斗和奖励互不影响。

## 跟一次地图点击

[主菜单](../../../Classes/scenes/MainMenuScene.cpp#L68)调用 [startNewRun](../../../Classes/run/GameSession.cpp#L30) 重置进度、地图、引擎和待领奖励。该接口传零时随机开局。控制台[构造会话](../../../Classes/run/GameSession.cpp#L22)时使用指定种子，包括零。

[MapScene](../../../Classes/scenes/MapScene.cpp#L258) 先检查节点可见性。进入房间后，场景根据会话返回的阶段决定接下来显示什么。图中最重要的是 **写入访问标记的时机**。

```mermaid
sequenceDiagram
    participant M as MapScene
    participant G as GameSession
    participant R as RunMap
    participant B as BattleBuilder
    M->>G: enterNode(nodeId)
    G->>R: 在 Map 阶段检查可达性
    alt 阶段或路线不允许
        G-->>M: 拒绝，原房间不变
    else 战斗节点
        G->>B: 用临时随机数生成的遭遇和种子开战
        alt 组装或启动失败
            B-->>G: 返回空指针
            G-->>M: 保留位置、引擎和随机数
        else 开战成功
            B-->>G: 已启动的引擎
            G->>R: enter(nodeId)
            G-->>M: 进入 Battle
        end
    else 起点、营火或宝箱
        G->>R: enter(nodeId)
        G-->>M: 进入 Map、Rest 或 Treasure
    end
```

### 开战前提

[enterNode](../../../Classes/run/GameSession.cpp#L43) 在随机数副本上生成遭遇和本场种子。[createBattle](battle-builder.md#最容易漏掉的失败路径) 检查对象是否齐全，用新引擎开战。只有成功后，才保存这次随机数进度并[标记节点已访问](../../../Classes/run/GameSession.cpp#L79)。

[战斗场景初始化](../../../Classes/scenes/BattleScene.cpp#L62)同时检查 `Battle` 阶段与 `hasBattle()`。结算后仍可能保留已启动的旧引擎供动画读取，所以判断是否还在战斗要看 `phase()`。

## 哪些数据能带到下一场

| 对象 | 里面是什么 | 什么时候更新或失效 |
| --- | --- | --- |
| [RunState](run-state.md) | 角色、生命、卡牌和遗物 ID、统计、已结算节点 | 切换场景保留。新局重置，战斗结束时只接受该节点的首次结算 |
| [RunMap](run-map.md) | 路线、当前位置和访问标记 | 新局生成。进入节点时就更新位置，进入首领房间和击败首领是两个时刻 |
| `rng_` | 整局的随机数引擎 | 决定遭遇顺序、分配本场种子、抽奖励，开新局时重新初始化 |
| [Encounter](encounter.md) | 敌人配置和精英、首领标记 | 本次战斗和战后奖励共用。下次成功进节点或重开时清空 |
| [BattleEngine](../core/battle-engine.md) | 本场 [BattleState](../core/battle-state.md)、出牌队列、挂起的结束回合请求 | 战斗节点创建。进入下一节点或重开会销毁原引擎，手牌、护盾和中毒不带到下一场 |
| `phase_` | 当前能执行的操作 | 开局为 `Map`。`bossDefeated()` 直接判断是否已进入 `Victory` |
| `cardRewards_`、`relicRewards_` | 本次候选 | 确认后清空对应列表。离开宝箱或重开也会清空待领内容 |

`GameSession` 通过 `unique_ptr` 拥有引擎。[BattleScene::init](../../../Classes/scenes/BattleScene.cpp#L56) 取 `&session_->battle()` 借用地址。不要把这个地址或本场对象的引用留给下一场。战后切到奖励场景时旧引擎仍在，领取奖励通过会话更新 `RunState`。

## 为什么按了结束回合还在出牌

[onEndTurn](../../../Classes/scenes/BattleScene.cpp#L686) 向引擎提出结束回合请求。队列为空时直接收尾。有牌时引擎先登记请求，暂停接收新牌，场景继续推进已经入队的牌。

下面只画已受理的结束回合请求。`Idle`、`FlyingIn` 和 `Finishing` 是 [BattleScene::update](../../../Classes/scenes/BattleScene.cpp#L245) 管理的动画状态。引擎负责决定能否继续出牌、还有哪些效果待结算，以及战斗是否结束。

```mermaid
flowchart TD
    A(["onEndTurn()"]) -->|"队列为空，立即执行"| T["执行回合收尾"]
    A -->|"有牌，登记请求"| F["FlyingIn · 开始或继续飞入"]
    F -->|"飞入计时结束"| S["resolveNextCard() · 结算一张"]
    S -->|"已分胜负"| X(["取消余牌和请求，处理战果"])
    S -->|"战斗继续"| V["Finishing · 收起牌面"]
    V -->|"计时结束"| I["Idle · 检查队列"]
    I -->|"还有牌"| F
    I -->|"队列已空，再推进一次"| T
    T --> C["刷新战况并检查胜负"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef outcome fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class S,T,C engine
    class I state
    class F,V pending
    class A detail
    class X outcome
```

[飞入计时结束](../../../Classes/scenes/BattleScene.cpp#L279)时，场景调用 `resolveNextCard()` 结算一张牌，刷新战况并检查胜负。若已经分出胜负，余下的动画只做画面收尾。

**最后一张牌结算完，挂起的回合请求还需要再推进一次。** 如果牌已经打完却没有轮到敌人，先检查动画收起后是否回到 `Idle`，再看[空队列分支](../../../Classes/scenes/BattleScene.cpp#L314)有没有执行。规则层的两个步骤见[单牌结算](../../../Classes/core/BattleEngine.cpp#L153)和[处理挂起请求](../../../Classes/core/BattleEngine.cpp#L170)。

## 结果如何回到地图

[单牌结算](../../../Classes/scenes/BattleScene.cpp#L289)、[延迟结束回合](../../../Classes/scenes/BattleScene.cpp#L319)和[点击结束回合](../../../Classes/scenes/BattleScene.cpp#L705)都可能触发 [checkOutcome](../../../Classes/scenes/BattleScene.cpp#L709)。同一场战斗可以检查多次，只有首次写回成功才会安排转场。

| 谁负责 | 这一步检查什么 |
| --- | --- |
| `BattleScene` | `transitioning_` 保证当前画面只安排一次转场 |
| [GameSession::settleBattle](../../../Classes/run/GameSession.cpp#L98) | 必须处在 `Battle` 且引擎已启动，使用当前节点提交战果 |
| [RunState::settleBattle](run-state.md#一次战斗只结算一次) | 确认已分胜负、节点尚未登记，写回生命并按胜负更新统计 |

写回成功后，败北进入 `Defeat`，击败首领进入 `Victory`，这两种情况都[打开结果页](../../../Classes/scenes/BattleScene.cpp#L730)。其他胜利进入 `Reward`，此时就生成候选。控制台由 [runBattle](../../../Classes/run/ActRunner.cpp#L192) 调用同一个结算入口，回到外层循环再读阶段。

## 候选、领取与防止重复点击

[卡牌和遗物候选](../../../Classes/run/GameSession.h#L62)保存在会话中。打开页面或刷新显示只读列表，确认选择才会消耗整批候选。确认前若要保留名称，先复制 ID。把列表内的引用带到领取之后会失效。

| 阶段 | 允许的选择 | 后续去向 |
| --- | --- | --- |
| `Reward` | [选一张候选牌](../../../Classes/run/GameSession.cpp#L144)或[跳过](../../../Classes/run/GameSession.cpp#L155) | 有精英遗物进入 `RelicReward`，否则返回 `Map` |
| `RelicReward` | [领取一件候选遗物](../../../Classes/run/GameSession.cpp#L164) | 图形版[自动领取](../../../Classes/scenes/RewardScene.cpp#L121)，控制台可以选。领取后回到 `Map` |
| `Treasure` | [拾取](../../../Classes/scenes/TreasureScene.cpp#L85)或[直接离开](../../../Classes/run/GameSession.cpp#L190) | 两条路径都清空候选并返回 `Map`，空宝箱也能离开 |
| `Rest` | [休息一次](../../../Classes/run/GameSession.cpp#L180)或离开 | 只有休息才治疗，满血也能结束房间 |
| `Victory`、`Defeat` | 查看结果，重开新局 | 不能再进入下一节点、休息或领奖 |

[奖励页](../../../Classes/scenes/RewardScene.cpp#L96)的 `chosen_` 和宝箱的 `picked_` 只处理按钮与提示。即使绕过按钮直接调用会话，阶段不对或 ID 不在候选中也会被拒绝。失败不会消耗有效的领取机会。

## 一张防御如何改变战况

「防御」的[加盾效果](../../../Classes/core/Effect.cpp#L52)按出牌者 ID 找玩家。[图形版](../../../Classes/scenes/BattleScene.cpp#L549)和[控制台](../../../Classes/run/ActRunner.cpp#L430)打自身牌时都传空目标。若持有[毒瓶](../../../Classes/data/RelicLibrary.cpp#L57)，它会按敌人列表顺序选择第一名存活敌人。只有单体敌人牌需要入口提供敌人 ID。

## 怎样验证一整局

[阶段与候选校验](../../../tests/test_run.cpp#L388) · [营火、宝箱和精英遗物](../../../tests/test_run.cpp#L432) · [胜负与重开](../../../tests/test_run.cpp#L493) · [两端会话隔离](../../../tests/test_run.cpp#L525)
