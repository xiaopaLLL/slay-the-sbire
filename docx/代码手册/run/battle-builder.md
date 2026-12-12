# BattleBuilder 如何组装一场战斗

[run 入门](README.md) · [BattleBuilder.h](../../../Classes/run/BattleBuilder.h) · [BattleBuilder.cpp](../../../Classes/run/BattleBuilder.cpp#L24)

**整局保存的是 ID，本场使用的是对象。** `BattleBuilder` 是文件名。两个入口都直接调用函数 `makeBattleSetup`，用整局进度和遭遇配置生成本场所需的对象，再交给 `BattleEngine` 开战。

## 从三个输入得到一份开战参数

```mermaid
flowchart TD
    R["RunState · 本局进度"] --> F["makeBattleSetup()"]
    E["Encounter · 遭遇配置"] --> F
    S["本场种子"] --> F
    F --> P["BattleSetup"]
    P --> B["BattleEngine::start()"]
    B -->|"敌人列表为空"| X(["直接返回，原状态不变"])
    B -->|"有敌人"| T["创建 BattleState 和玩家"]
    T --> Q["初始化战斗，开始首回合"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef outcome fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class F,B,Q engine
    class P,T state
    class R,E,S detail
    class X outcome
```

[makeBattleSetup](../../../Classes/run/BattleBuilder.cpp#L24) 通过只读引用接收 [RunState](run-state.md) 和 [Encounter](encounter.md)。调用方从整局随机数引擎中另取一个种子作为第三个参数。返回的 [BattleSetup](../../../Classes/core/BattleEngine.h#L17) 只服务于这次开战。

| 数据从哪里来 | 组装时做了什么 | 对本场的影响 |
| --- | --- | --- |
| `RunState` 的角色和生命 | [按角色查名字，复制当前生命和上限](../../../Classes/run/BattleBuilder.cpp#L26) | 保留此前受伤、休息和获得遗物后的结果。玩家对象稍后才创建 |
| `run.deck()` | [按张调用 CardLibrary::create](../../../Classes/run/BattleBuilder.cpp#L33) | 每个有效位置都生成独立的牌对象，同名牌保留张数 |
| `run.relics()` | [按获得顺序创建遗物](../../../Classes/run/BattleBuilder.cpp#L49) | 保留回调顺序。获得时已经计入上限的加成不会再次叠加 |
| `encounter.enemies` | [传入模板、修正值和本场实例 ID](../../../Classes/run/BattleBuilder.cpp#L40) | 每个有效位置生成一个敌人，同一模板也能分别选中 |
| 本场种子 | [保存到 setup.seed](../../../Classes/run/BattleBuilder.cpp#L30) | 初始化 `BattleState` 自己的随机数引擎，供洗牌等操作使用 |

## 什么时候才开始抽牌

图形版在 [GameSession::enterNode](../../../Classes/run/GameSession.cpp#L62) 中先保存 `setup`，再调用 `battle_->start(std::move(setup))`。控制台在 [ActRunner::runBattle](../../../Classes/run/ActRunner.cpp#L168) 中把返回值直接交给 `start`。

两端都把本场的牌、敌人和遗物交给引擎。`BattleSetup` 中的敌人和遗物由 `unique_ptr` 持有，转交时会移动所有权。`run.deck()` 和 `run.relics()` 中的 ID 仍留在整局进度里。

[BattleEngine::start](../../../Classes/core/BattleEngine.cpp#L16) 创建 [BattleState](../core/battle-state.md) 后，才会重置队列、洗牌、触发开战遗物、安排敌人意图并开始玩家回合。

| 调试时想看什么 | 在哪里看 |
| --- | --- |
| 本局持有多少张牌 | `run.deck()`，战斗中的抽牌和弃牌不会改变它 |
| 这一次实际创建了多少张 | 把参数交给引擎前看 `setup.deck` |
| 现在手里有几张 | 开战成功后看 [本场牌堆](../core/deck.md) 的 `handSize()` |

## 最容易漏掉的失败路径

三个创建循环都会跳过无法创建的 ID。定位缺牌、缺遗物或缺敌人时，先对照输入列表和各个工厂的返回值。

- **敌人的实例 ID 可能不连续。** 编号来自遭遇列表中的原始位置，跳过无效模板后不会重排。提交目标应读取敌人对象的 `id()`。
- **所有敌人都被跳过时，开战会提前返回。** [空列表分支](../../../Classes/core/BattleEngine.cpp#L17)保留引擎原状。新引擎还没有可读状态，复用的旧引擎则会保留旧战况。
- **两个入口都依赖有效敌人。** 图形版[进入战斗场景](game-session.md#开战前提)时会读取状态，控制台在 `start` 后也会立刻读取。新增敌人时应验证从模板到对象的整条路径。

[testBattleSetup](../../../tests/test_run.cpp#L209) 核对角色、生命、牌数、敌人 ID 和遗物数。参数正确但开局异常，继续看[引擎开战流程](../core/battle-engine.md)。战后进度出现偏差，回到 [RunState 的结算规则](run-state.md#一次战斗只结算一次)。
