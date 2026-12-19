# BattleBuilder 如何组装一场战斗

[run 入门](README.md) · [BattleBuilder.h](../../../Classes/run/BattleBuilder.h) · [BattleBuilder.cpp](../../../Classes/run/BattleBuilder.cpp#L51)

**整局保存的是 ID，本场使用的是对象。** `BattleBuilder` 是文件名。单机的图形版和控制台通过会话调用 [createBattle](../../../Classes/run/BattleBuilder.cpp#L67)。它先用 `makeBattleSetup` 组装对象，再检查能否交给引擎开战。

联机时，[房主会话](../../../Classes/coop/CoopSession.cpp)给 `createBattle` 多传一份队友 `RunState`。组装器以同一份遭遇创建敌人，分别加载两人的角色、生命、牌和遗物，再把两组独立的 `PlayerSetup` 交给引擎。任一方内容不完整，投票不会推进到这个遭遇。详见[双人规则](../../../docs/联机/09-代码与消息.md#为什么同一个角色可以选两次)。

## 从三个输入得到一份开战参数

```mermaid
flowchart TD
    R["RunState · 本局进度"] --> F["makeBattleSetup()"]
    E["Encounter · 遭遇配置"] --> F
    S["本场种子"] --> F
    F --> P["BattleSetup"]
    P --> Check{"敌人非空且对象齐全？"}
    Check -->|"否"| X(["留在原位置"])
    Check -->|"是"| B["新引擎 · start()"]
    B -->|"启动失败"| X
    B -->|"已启动"| T["BattleState 与玩家就绪"]
    T --> Q["会话确认进入战斗节点"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef outcome fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class F,B,Q engine
    class P,T state
    class R,E,S,Check detail
    class X outcome
```

[makeBattleSetup](../../../Classes/run/BattleBuilder.cpp#L51) 通过只读引用接收 [RunState](run-state.md) 和 [Encounter](encounter.md)。调用方从整局随机数引擎中另取一个种子作为第三个参数。返回的 [BattleSetup](../../../Classes/core/BattleEngine.h#L18) 只服务于这次开战。

| 数据从哪里来 | 组装时做了什么 | 对本场的影响 |
| --- | --- | --- |
| `RunState` 的角色和生命 | [按角色查名字，复制当前生命和上限](../../../Classes/run/BattleBuilder.cpp#L25) | 保留此前受伤、休息和获得遗物后的结果。玩家对象稍后才创建 |
| `run.deck()` | [按张调用 CardLibrary::create](../../../Classes/run/BattleBuilder.cpp#L32) | 每个有效位置都生成独立的牌对象，同名牌保留张数 |
| `run.relics()` | [按获得顺序创建遗物](../../../Classes/run/BattleBuilder.cpp#L39) | 保留回调顺序。获得时已经计入上限的加成不会再次叠加 |
| `encounter.enemies` | [传入模板、修正值和本场实例 ID](../../../Classes/run/BattleBuilder.cpp#L55) | 每个有效位置生成一个敌人，同一模板也能分别选中 |
| 本场种子 | [保存到 setup.seed](../../../Classes/run/BattleBuilder.cpp#L29) | 初始化 `BattleState` 自己的随机数引擎，供洗牌等操作使用 |

## 什么时候才开始抽牌

[GameSession::enterNode](../../../Classes/run/GameSession.cpp#L43) 先用临时随机数生成遭遇和本场种子。`createBattle` 准备并启动新引擎。图形版与控制台接手时，本场首个回合已经开始。

两端都把本场的牌、敌人和遗物交给引擎。`BattleSetup` 中的敌人和遗物由 `unique_ptr` 持有，转交时会移动所有权。`run.deck()` 和 `run.relics()` 中的 ID 仍留在整局进度里。

[BattleEngine::start](../../../Classes/core/BattleEngine.cpp#L16) 创建 [BattleState](../core/battle-state.md) 后，才会重置队列、洗牌、触发开战遗物、开始玩家回合并刷新敌人意图。

| 调试时想看什么 | 在哪里看 |
| --- | --- |
| 本局持有多少张牌 | `run.deck()`，战斗中的抽牌和弃牌不会改变它 |
| 这一次实际创建了多少张 | 把参数交给引擎前看 `setup.deck` |
| 现在手里有几张 | 开战成功后看 [本场牌堆](../core/deck.md) 的 `handSize()` |

## 最容易漏掉的失败路径

三个创建循环都会跳过无法创建的 ID。定位缺牌、缺遗物或缺敌人时，先对照输入列表和各个工厂的返回值。

- **敌人的实例 ID 可能不连续。** 编号来自遭遇列表中的原始位置，跳过无效模板后不会重排。提交目标应读取敌人对象的 `id()`。
- **直接调用引擎时，空敌人列表会让开战提前返回。** [空列表分支](../../../Classes/core/BattleEngine.cpp#L17)保留引擎原状。新引擎还没有可读状态，复用的旧引擎则会保留旧战况。
- **正式进房会提前检查。** [createBattle](../../../Classes/run/BattleBuilder.cpp#L67) 要求至少有一名敌人，且敌人、卡牌、遗物的数量都与输入一致。部分模板无效也会拒绝，避免悄悄少一名敌人或少一张牌。失败时 [会话](game-session.md#开战前提) 保留原来的位置、旧引擎和随机数进度。

[testInvalidEncounters](../../../tests/test_run.cpp#L594) 覆盖空遭遇和无效模板。[testBattleSetup](../../../tests/test_run.cpp#L292) 核对角色、生命、牌数、敌人 ID 和遗物数。参数正确但开局异常，继续看[引擎开战流程](../core/battle-engine.md)。战后进度出现偏差，回到 [RunState 的结算规则](run-state.md#一次战斗只结算一次)。
