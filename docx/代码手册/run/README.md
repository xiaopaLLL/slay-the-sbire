# run 入门｜从开新局到通关，谁在推进流程

[手册目录](../README.md#按模块找文档) · [core 入门](../core/README.md) · [data 入门](../data/README.md)

用[两局通关实测](完整对局复盘.md)对照下面的图。守灯人打了 14 场，灰烬舞者打了 12 场，两局都走完了 15 行房间和最后的首领战。

## 整局流程总图

**`RunMap` 记录走到哪里，`RunState` 保存下一场能带走什么，`GameSession` 决定现在能做什么。** 图形版场景和控制台 `ActRunner` 都向会话提交选择。两端用同一套流程，各自持有独立的进度。

先沿地图看哪些选择会触发战斗。选到起点、营火或宝箱时，可以在上半段走完一个房间。若选中战斗房间，接着看第二张图中如何写回生命和领取奖励。

### 选路和进房

```mermaid
flowchart TD
    GUI(["图形版 · 场景"]) --> Start["GameSession 管理一局"]
    CLI(["控制台 · ActRunner"]) --> Start
    Start --> Map["Map 从 RunMap 选路"]
    Map -->|"阶段与连线合法"| Room{"节点类型？"}
    Room -->|"起点"| Back["更新位置，回到选路"]
    Room -->|"营火或宝箱"| Non["Rest 休息或 Treasure 拾取"]
    Non -->|"完成或直接离开"| Back
    Room -->|"普通、精英或首领"| Encounter["抽取组合，生成 Encounter"]
    Encounter --> Builder["BattleBuilder 组装并开战"]
    State["RunState 整局进度"] -.->|"生命、牌组、遗物"| Builder
    Builder -->|"成功"| Engine["Battle 记录位置，进入战斗"]
    Builder -->|"失败"| Reject["留在原位置"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef boundary fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class GUI,CLI,Builder,Engine engine
    class Map,State,Back state
    class Encounter,Non rule
    class Room,Start detail
    class Reject boundary
```

实线是正常调用方向，虚线表示开战时读取整局进度。每次战斗使用新引擎。[`enterNode`](game-session.md#跟一次地图点击) 会先尝试开战，成功后才消耗本局随机数并移动。开战失败时仍能从原位置重选。

### 战果和奖励

```mermaid
flowchart TD
    Engine["BattleEngine 分出胜负"] --> Settle["GameSession 首次接受战果"]
    Settle --> Save["RunState 写回生命，胜利时记一胜"]
    Save --> Outcome{"战果和房间类型"}
    Outcome -->|"战败"| Loss(["Defeat · 战败"])
    Outcome -->|"首领战胜利"| Win(["Victory · 通关"])
    Outcome -->|"普通或精英胜利"| Rewards["Reward 选牌或跳过"]
    Rewards --> Relic{"有精英遗物？"}
    Relic -->|"有"| Extra["RelicReward 领取一件"]
    Relic -->|"没有"| Back["Map 继续选路"]
    Extra --> Back

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef boundary fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class Engine,Settle engine
    class Save,Back state
    class Rewards,Extra rule
    class Outcome,Relic detail
    class Win,Loss boundary
```

精英战胜利时，遗物候选和卡牌候选一起确定。即使跳过卡牌，也要处理可领取的精英遗物。图形版在奖励页自动领取，控制台最多提供两件选一。

## 怎样判断下一步能做什么

[RunPhase](../../../Classes/run/GameSession.h#L18) 表示整局阶段。进入 `Battle` 后，谁的回合、有没有待结算的牌由 [core](../core/README.md) 管理。战斗结束时，[GameSession](game-session.md#结果如何回到地图) 读取战果并切换阶段。

地图可能已经列出了下一站，但只有 `Map` 阶段能前进。同理，已经看到精英遗物的候选，也要完成选牌或跳过后才能领取。

## 沿着一场战斗读代码

| 读到哪一步 | 要弄清的问题 | 接着看 |
| --- | --- | --- |
| 选择节点 | 地图上有很多节点，哪些现在可选？进入后什么会立刻改变？ | [RunMap · 路线和访问标记](run-map.md) |
| 确定对手 | 房间类型与行号怎样影响难度、组队和生命修正？ | [Encounter · 遭遇生成](encounter.md) |
| 准备开战 | 玩家进度、敌人配置和随机种子怎样合成一场战斗？ | [BattleBuilder · 组装开战参数](battle-builder.md) |
| 进行战斗 | 谁处理出牌、换回合和胜负判定？ | [core · 单场战斗总图](../core/README.md#单场战斗总图) |
| 写回进度 | 生命何时同步？怎样避免重复记胜？哪些奖励能带走？ | [RunState · 结算和持有内容](run-state.md) |

想了解一次操作为什么允许或被拒绝，读 [GameSession 与场景](game-session.md)。想用断点走完整局，从 [ActRunner](act-runner.md) 的 `run()` 开始。

[随机种子与复现](../core/rng.md)解释同一张地图为何会遇到不同敌人。[场景导读](../scenes/README.md)按实际按钮追踪这些会话方法。

## 进入节点、结算和领奖分别改了什么

| 时点 | 谁写入了什么 | 容易误读的地方 |
| --- | --- | --- |
| 成功进入节点 | `GameSession` 确认房间可用后，`RunMap` 更新位置和访问标记 | 走进首领房间时，尚未判定通关 |
| 首次接受战果 | `RunState::settleBattle` 写回生命，胜利才增加胜场 | 返回 `true` 也可能是败北。要读战斗阶段才能判断胜负 |
| 领取奖励 | 会话检查阶段和候选，写入 `RunState` 并消耗这次选择机会 | 仅生成候选不会改变牌组或遗物。跳过选牌时仍可能获得精英遗物 |

排查“下一场数据不对”时，先对照 [上一场的结算](run-state.md#一次战斗只结算一次)和[下一场的组装](battle-builder.md#从三个输入得到一份开战参数)。两次调用之间还能发生领奖、休息和开宝箱，这些操作直接改变整局进度。

## 图形版和控制台哪些地方不同

| 环节 | [图形版 · GameSession 与场景](game-session.md) | [控制台 · ActRunner](act-runner.md) |
| --- | --- | --- |
| 开局 | 从两个角色按钮选一个。结果页「再来一局」固定选守灯人 | 默认守灯人，`--character dancer` 切换灰烬舞者 |
| 选路 | 在地图上点击可见且可达的节点 | 手动按列表序号选，自动取首项 |
| 出牌 | 场景根据玩家操作传入目标，动画推进队列 | 单体敌人牌由程序选敌，出牌成功后立即结算队列 |
| 营火与宝箱 | 可以不休息、不拾取，直接离开 | 自动休息。宝箱有候选时选取一件 |
| 精英遗物 | 预抽至多一件，选牌或跳过后发放 | 提供至多两件候选，手动选一件或自动取首项 |

两端打自身牌时都传空目标。调整两端共同的规则时，先查[选路到结算](#沿着一场战斗读代码)用到的共享模块。若只有一端表现异常，优先对照它传入的目标、调用时机和领奖分支。
