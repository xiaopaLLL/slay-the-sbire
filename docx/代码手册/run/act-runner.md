# ActRunner 怎样在控制台走完一层

[run 入门](README.md) · [ActRunner.h](../../../Classes/run/ActRunner.h) · [ActRunner.cpp](../../../Classes/run/ActRunner.cpp#L42) · [图形版 GameSession](game-session.md)

**控制台有两层循环。** 外层 `run()` 每次处理一个地图节点，内层 `runBattle()` 每次处理一次出牌或结束回合的操作。内层返回本场是否取胜，外层决定继续选路、发奖励还是结束整局。

## 从控制台走一层

[main_console.cpp](../../../Classes/console/main_console.cpp#L22) 解析参数。默认手动操作，`--auto` 启用自动模式，`--seed` 指定整局种子。[构造函数](../../../Classes/run/ActRunner.cpp#L31)初始化自己的地图、进度和随机数引擎。这里不经过图形版的 `GameSession`。

| 跟到哪里 | 接下来由什么决定 |
| --- | --- |
| [读取可选节点](../../../Classes/run/ActRunner.cpp#L55) | 尚未访问首领且玩家存活时继续选路。没有可选项，或手动选路时输入结束，都会提前退出 |
| [进入节点](../../../Classes/run/ActRunner.cpp#L80) | 手动输入从 1 开始的序号，自动取首项。两者都从 [RunMap 的候选列表](run-map.md) 取出真正的节点 ID |
| [按房间分流](../../../Classes/run/ActRunner.cpp#L85) | 起点直接继续，营火自动恢复，宝箱处理遗物。只有战斗节点才生成 [Encounter](encounter.md) |
| [进入内层循环](../../../Classes/run/ActRunner.cpp#L162) | 用新引擎替换旧引擎，[组装并启动战斗](../../../Classes/run/ActRunner.cpp#L168)，反复处理玩家操作 |
| [回到外层](../../../Classes/run/ActRunner.cpp#L114) | 先提交节点 ID 和战斗状态，再根据本场是否取胜及节点类型决定去向 |

[readChoice](../../../Classes/run/ActRunner.cpp#L404) 遇到越界或无法解析的输入会要求重试。读到输入结束时返回允许的最小值。选路处会额外检查 `eof()` 并放弃本局，出牌和领奖处可能直接采用最小值。

## 手动模式和自动模式怎样出牌

[手动模式](../../../Classes/run/ActRunner.cpp#L214)输入 0 结束回合，输入手牌序号选牌。[自动模式](../../../Classes/run/ActRunner.cpp#L187)调用 `chooseAutoCard()` 取得手牌下标。选好牌后，两种模式都调用 `BattleEngine::playCard`。

```mermaid
flowchart TD
    A["手动输入"] -->|"选择手牌"| P["playCard()"]
    B["自动选牌"] -->|"选到一张"| P
    A -->|"选择 0"| T["endTurn()"]
    B -->|"无牌可选或达到上限"| T
    P -->|"受理"| Q["flushPlayQueue()"]
    P -->|"自动出牌失败"| T
    P -->|"手动出牌失败"| X["显示失败原因"]
    X --> R["重新检查战斗阶段与循环次数"]
    T --> R
    Q --> R

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class P,T,Q engine
    class R state
    class X pending
    class A,B detail
```

**选牌和选敌分开处理。** 两种模式都调用 [firstAliveEnemyId](../../../Classes/run/ActRunner.cpp#L479)，取生命最低的存活敌人，同血量取列表里靠前的一个。手动模式也不能单独输入攻击目标。自身牌同样会带上这个 ID，可能改变[遗物的后续目标](game-session.md#一张防御如何改变战况)。

出牌成功后，`flushPlayQueue()` 会立即推进队列直到结算结束。图形版则由[场景动画](game-session.md#为什么按了结束回合还在出牌)分步推进。

## 自动选牌时，什么时候先防御

[chooseAutoCard](../../../Classes/run/ActRunner.cpp#L429) 汇总存活敌人的攻击和攻防意图，按各自力量计算预计伤害。**当预计伤害大于当前护盾加 2 时，才进入图中的防御分支。** 每次查找都按手牌顺序取第一张符合条件的牌。

```mermaid
flowchart TD
    Risk{"需要防御？"}
    Risk -->|"是"| Block["找能支付的加盾牌"]
    Block -->|"没有"| Draw["找零费抽牌"]
    Risk -->|"否"| Attack["找能支付的攻击牌"]
    Draw -->|"没有"| Attack
    Attack -->|"没有"| Any["找任意能支付的牌"]
    Block -->|"找到"| Pick["返回该牌下标"]
    Draw -->|"找到"| Pick
    Attack -->|"找到"| Pick
    Any -->|"找到"| Pick
    Any -->|"没有"| Stop(["返回 -1，结束回合"])

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef boundary fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class Attack,Any engine
    class Pick state
    class Block,Draw rule
    class Risk detail
    class Stop boundary
```

需要防御却找不到能支付的加盾牌时，程序才优先找零费抽牌。无需防御时直接从攻击牌开始找。**自动选牌只提出选择，能否真正出牌仍由 [BattleEngine](../core/battle-engine.md) 校验。**

另外有两个独立的次数限制。

| 计数 | 在哪里重置 | 达到上限后 |
| --- | --- | --- |
| `playsThisTurn` | 进入新回合 | 自动模式本回合成功出牌 25 次后，下一次决策直接结束回合 |
| `guard` | 进入新战斗 | [内层循环](../../../Classes/run/ActRunner.cpp#L175)最多执行 500 次，手动和自动都受限。出牌被拒也会消耗一次循环 |

## 胜负和奖励

[runBattle 的返回值](../../../Classes/run/ActRunner.cpp#L232)回答“是否胜利”，[RunState::settleBattle](run-state.md#一次战斗只结算一次)的返回值回答“这次是否成功写回”。外层无论输赢都会尝试结算，随后按前一个返回值决定是否继续。

- 正常战败时，剩余生命写回，胜场不变，整局结束。
- 如果到达循环上限时还未分胜负，外层同样打印失败。此时进度层会拒绝结算，排查时要查看实际的 `phase()`。
- [击败首领](../../../Classes/run/ActRunner.cpp#L124)后直接打印通关统计。其他战斗获胜才处理选牌，精英战还会额外处理遗物。

| 奖励入口 | 手动模式 | 自动模式 |
| --- | --- | --- |
| [普通战和精英战的卡牌](../../../Classes/run/ActRunner.cpp#L323) | 从角色奖励池的候选中选一张，输入 0 跳过 | 默认取首张，假定候选非空 |
| [精英战或宝箱的遗物](../../../Classes/run/ActRunner.cpp#L356) | 排除已持有项，提供至多两件，有候选就选一件 | 有候选时取首件 |

[进程退出码](../../../Classes/console/main_console.cpp#L41)为 0 表示通关，1 也可能是战败、放弃或提前退出。比较两端行为时，除了种子，还要对齐路线、出牌顺序、目标和领奖选择。
