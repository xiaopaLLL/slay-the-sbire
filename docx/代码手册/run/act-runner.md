# ActRunner 怎样在控制台走完一层

[run 入门](README.md) · [ActRunner.h](../../../Classes/run/ActRunner.h) · [ActRunner.cpp](../../../Classes/run/ActRunner.cpp#L21) · [共用的 GameSession](game-session.md)

**控制台外层看整局阶段，内层看战斗阶段。** `run()` 根据 `GameSession::phase()` 决定这一步该选路、打牌还是领奖。进入 `Battle` 后，`runBattle()` 才会循环读取玩家操作。

## 从控制台走一层

默认角色为守灯人，默认种子 `12345`。在控制台程序所在的目录执行以下命令。参数顺序可交换。

```powershell
.\sbire_console.exe --auto --seed 42
.\sbire_console.exe --auto --seed 12345 --character dancer
.\sbire_console.exe --character ash_dancer --seed 42
```

`--character` 只把 `dancer`、`ash`、`ash_dancer` 映射为灰烬舞者，其他值都走守灯人分支。`--seed` 用 `std::stoul` 解析后转成 `uint32_t`，建议传 0 到 4294967295 之间的十进制整数。非数字或越界可能抛出未捕获异常。Windows 入口把控制台输入和输出都设为 UTF-8。

[main_console.cpp](../../../Classes/console/main_console.cpp#L22) 解析参数，默认手动操作，`--auto` 启用自动模式，`--seed` 指定种子。[构造函数](../../../Classes/run/ActRunner.cpp#L16) 创建独立的 `GameSession`，选择遗物时最多展示两件。控制台传入的零也是固定种子。

| 跟到哪里 | 控制台做什么 | 会话负责什么 |
| --- | --- | --- |
| [外层循环](../../../Classes/run/ActRunner.cpp#L21) | 读取当前阶段，处理完成后再读一次 | 保管地图、进度、随机数、引擎与候选 |
| [地图选路](../../../Classes/run/ActRunner.cpp#L76) | 手动选择从 1 开始的序号，自动取首项，查出节点 ID | [检查路线并准备房间](game-session.md#跟一次地图点击)，只有成功后才标记访问 |
| [战斗操作](../../../Classes/run/ActRunner.cpp#L126) | 从会话取得已启动的引擎，反复选牌或结束回合 | [接受战果](../../../Classes/run/GameSession.cpp#L98)，写回进度并转入奖励或终局 |
| 营火、宝箱与奖励 | 自动休息，展示已有候选，提交选择 | [校验阶段和候选](game-session.md#候选领取与防止重复点击)，每次机会只能使用一次 |

[readChoice](../../../Classes/run/ActRunner.cpp#L356) 遇到越界或无法解析的输入会要求重试。读到输入结束时返回允许的最小值。选路处会额外检查 `eof()` 并放弃本局，出牌和领奖处可能直接采用最小值。

地图输出的方括号是节点 ID。若「可选」依次列出 `[12]`、`[6]`，想进 6 号节点应输入 `2`。手牌也按当前显示顺序从 1 编号，出牌后会重排。自动模式每轮首次决策前打印战况，手动模式每次决策前打印，日志只列最近三条。

## 手动模式和自动模式怎样出牌

[手动模式](../../../Classes/run/ActRunner.cpp#L174)输入 0 结束回合，输入手牌序号选牌。[自动模式](../../../Classes/run/ActRunner.cpp#L147)调用 `chooseAutoCard()` 取得手牌下标。选好牌后，两种模式都调用 `BattleEngine::playCard`。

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

**选牌和选敌分开处理。** 手动和自动共用 [targetForCard](../../../Classes/run/ActRunner.cpp#L430)。只有单体敌人牌才选生命最低的存活敌人，同血量取列表里靠前者。现有自身牌与图形版一样传空目标，详见[防御与毒瓶](game-session.md#一张防御如何改变战况)。

出牌成功后，`flushPlayQueue()` 会立即推进队列直到结算结束。图形版则由[场景动画](game-session.md#为什么按了结束回合还在出牌)分步推进。

## 自动选牌时，什么时候先防御

[chooseAutoCard](../../../Classes/run/ActRunner.cpp#L381) 汇总存活敌人的攻击和攻防意图，按各自力量计算预计伤害。**当预计伤害大于当前护盾加 2 时，才进入图中的防御分支。** 每次查找都按手牌顺序取第一张符合条件的牌。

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
| `guard` | 进入新战斗 | [内层循环](../../../Classes/run/ActRunner.cpp#L135)最多执行 500 次，手动和自动都受限。出牌被拒也会消耗一次循环 |

例如玩家有 5 盾，预计敌伤为 7，`7 > 5 + 2` 不成立，优先找攻击牌。预计为 8 时进入防御分支。「盾击」同时包含伤害与护盾，也能被该分支选中。算法按手牌顺序找第一个符合条件的对象，不预测打牌引起的变招、毒伤或连击。

## 胜负和奖励

[runBattle](../../../Classes/run/ActRunner.cpp#L192) 返回 `true` 表示这次战斗成功结算，包括正常败北。外层读取 `RunPhase` 判断下一步。只有整局 `run()` 返回 `true` 才代表通关。

- 正常战败时，剩余生命写回，胜场不变，整局结束。
- 超过循环上限仍未分胜负时，会话拒绝结算，控制台报告流程错误并中止。
- [击败首领](../../../Classes/run/ActRunner.cpp#L103)后直接打印通关统计。其他战斗获胜才处理选牌，精英战还会额外处理遗物。

| 奖励入口 | 手动模式 | 自动模式 |
| --- | --- | --- |
| [普通战和精英战的卡牌](../../../Classes/run/ActRunner.cpp#L285) | 从角色奖励池的候选中选一张，输入 0 跳过 | 取首张，空池时直接跳过 |
| [精英战或宝箱的遗物](../../../Classes/run/ActRunner.cpp#L323) | 从至多两件未持有遗物中选一件，空宝箱直接离开 | 有候选时取首件 |

[进程退出码](../../../Classes/console/main_console.cpp#L49)为 0 表示通关，1 也可能是战败、放弃或提前退出。比较两端行为时，除了种子，还要对齐路线、出牌顺序、目标和领奖选择。
