# run 入门｜从开新局到通关，谁在推进流程

[手册目录](../README.md#按模块找文档) · [core 入门](../core/README.md) · [data 入门](../data/README.md)

## 整局流程总图

**`RunMap` 记录走到了哪里，`RunState` 记录下一场能带走什么。** 图形版由 `GameSession` 配合各个场景推进，控制台由 `ActRunner` 负责循环。两端共用地图生成、战斗和结算规则，各自持有独立的地图和进度。

第一次读，先找 **「节点类型？」** 这个菱形。起点、营火和宝箱处理完就能继续选路。遇到战斗节点，先由 `core` 判定胜负，再由 `run` 写回战果，根据胜负和房间类型决定领奖、通关或结束挑战。

```mermaid
flowchart TD
    GUI(["GameSession · 图形版"]) --> Start["初始化 RunState 和地图"]
    CLI(["ActRunner · 控制台"]) --> Start
    Start --> Map["RunMap · 列出可达节点"]
    Map -->|"选定并标记访问"| Room{"节点类型？"}
    Room -->|"起点"| Back["返回地图"]
    Room -->|"营火"| Rest["处理休息"]
    Room -->|"宝箱"| Chest["处理遗物"]
    Room -->|"普通、精英或首领战"| Encounter["Encounter · 生成遭遇"]

    Encounter --> Builder["BattleBuilder · 组装战斗"]
    State["RunState · 整局进度"] -.->|"生命、牌组、遗物"| Builder
    Builder -->|"BattleSetup"| Engine["BattleEngine · 单场战斗"]
    Engine -->|"入口提交战果"| Settle["RunState · 写回战果"]
    Settle --> Outcome{"玩家获胜？"}
    Outcome -->|"否"| Loss(["挑战结束"])
    Outcome -->|"是"| Boss{"首领战？"}
    Boss -->|"是"| Win(["通关"])
    Boss -->|"否"| Rewards["选牌或跳过，处理精英遗物"]

    Rewards --> Back
    Rest --> Back
    Chest --> Back
    Back --> Map

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef boundary fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class GUI,CLI,Builder,Engine engine
    class State,Map,Settle,Back state
    class Encounter,Rest,Chest,Rewards rule
    class Start,Room,Outcome,Boss detail
    class Win,Loss boundary
```

实线表示正常流程的先后顺序，虚线表示组装战斗时读取的进度。图中读取和写回的 `RunState` 是同一份进度。每次进入战斗都会新建 `BattleEngine`，整局进度则一直保留到重开。

## 沿着一场战斗读代码

| 读到哪一步 | 要弄清的问题 | 接着看 |
| --- | --- | --- |
| 选择节点 | 地图上有很多节点，哪些现在可选？进入后什么会立刻改变？ | [RunMap · 路线和访问标记](run-map.md) |
| 确定对手 | 房间类型如何影响敌人组合与属性？ | [Encounter · 遭遇生成](encounter.md) |
| 准备开战 | 玩家进度、敌人配置和随机种子怎样合成一场战斗？ | [BattleBuilder · 组装开战参数](battle-builder.md) |
| 进行战斗 | 谁处理出牌、换回合和胜负判定？ | [core · 单场战斗总图](../core/README.md#单场战斗总图) |
| 写回进度 | 生命何时同步？怎样避免重复记胜？哪些奖励能带走？ | [RunState · 结算和持有内容](run-state.md) |

跟一次地图点击，读 [GameSession 和场景](game-session.md)。想用断点走完整局，从 [ActRunner](act-runner.md) 的 `run()` 开始。

## 进入节点、结算和领奖分别改了什么

| 时点 | 谁写入了什么 | 容易误读的地方 |
| --- | --- | --- |
| 成功进入节点 | `RunMap::enter` 更新位置，标记已访问 | 走进首领房间时，尚未判定通关 |
| 首次接受战果 | `RunState::settleBattle` 写回生命，胜利才增加胜场 | 返回 `true` 也可能是败北。要读战斗阶段才能判断胜负 |
| 领取奖励 | `RunState::addCard` 或 `addRelic` 成功后更新持有列表 | 仅生成候选不会改变牌组或遗物。跳过选牌时仍可能获得精英遗物 |

排查“下一场数据不对”时，先对照 [上一场的结算](run-state.md#一次战斗只结算一次)和[下一场的组装](battle-builder.md#从三个输入得到一份开战参数)。两次调用之间还能发生领奖、休息和开宝箱，这些操作直接改变整局进度。

## 图形版和控制台哪些地方不同

| 环节 | [图形版 · GameSession 与场景](game-session.md) | [控制台 · ActRunner](act-runner.md) |
| --- | --- | --- |
| 选路 | 在地图上点击可见且可达的节点 | 手动按列表序号选，自动取首项 |
| 出牌 | 场景根据玩家操作传入目标，动画推进队列 | 手动和自动都由程序选敌，成功出牌后立即结算队列 |
| 营火与宝箱 | 可以不休息、不拾取，直接离开 | 自动休息。宝箱有候选时选取一件 |
| 精英遗物 | 预抽至多一件，选牌或跳过后发放 | 提供至多两件候选，手动选一件或自动取首项 |

调整两端共同的规则时，先查[选路到结算](#沿着一场战斗读代码)用到的共享模块。若只有一端表现异常，优先对照它传入的目标、调用时机和领奖分支。
