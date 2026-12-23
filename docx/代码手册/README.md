# 代码手册｜一局游戏是怎样跑起来的

> **版本说明**　下面涉及 `BattleScene`、`CardPlayQueue` 和动画回调推进结算的段落记录了旧实现。当前单机与联机共用 `BattleEngine::playCard`，页面读取 `CardInfo`，按 `BattleStep` 播放结果。参阅[现行架构](../../docs/联机/10-单机与联机共用架构.md)。

玩家在地图上选路，进入房间，可能遇到一场战斗，也可能在营火休息、从宝箱领取遗物。打赢普通战或精英战后，玩家可以选牌，再回到地图继续前进。击败首领就通关，战败则结束本局。

**一局游戏可以包含多场战斗。** `run` 把这些战斗串成一局，`core` 负责打完其中一场，`data` 提供角色、卡牌、敌人和遗物。

本手册从 `core` 的单场规则读起，沿着一张牌追到场景和战后进度。单机基线为 `feat/console-act` 的 `369275b`。后续联机改动参见[调用链与消息](../../docs/联机/09-代码与消息.md)。如果上次读到 `core` 和 `data`，可先看[上次手册之后的改动与实测](源码复核.md)，再按下表接着读。

[项目首页](../../README.md) · [操作与实战截图](../../docs/16-图形界面操作说明.md) · [项目文档目录](../../docs/README.md) · [源码接口速查](../../docs/20-类接口与调用关系表.md)

## 界面、规则和引擎怎样配合

- **[前端和后端是怎样连起来的](前后端如何连接.md)**　沿着灰烬舞者打出「舞步」的过程，追踪点击、入队、结算、刷新与战后领奖。文末有可以独立编译的无窗口示例。
- **[Cocos2d-x 给这个项目提供了什么](Cocos2d-x提供了什么.md)**　从程序入口和战斗截图认识场景树、输入分发、动作回调、节点寿命与资源加载，对照项目和引擎两边的源码。

## 按模块找文档

| 阅读顺序 | 先回答一个问题 | 接着追源码 |
| --- | --- | --- |
| 1 · [core 单场战斗](core/README.md) | 为什么先扣能量，稍后才掉血？ | [引擎](core/battle-engine.md) · [本场状态](core/battle-state.md) · [命令与意图](core/battle-types.md) · [出牌队列](core/card-play-queue.md) · [牌堆](core/deck.md) · [单位](core/战斗单位actor.md) · [效果](core/效果effect.md) · [随机数](core/rng.md) |
| 2 · [data 内容定义](data/README.md) | 同一张牌为什么会打出不同的伤害？ | [两名角色](data/角色character模块.md) · [25 种牌](data/卡牌card模块.md) · [10 种敌人](data/enemy.md) · [5 件遗物](data/遗物模块relic.md) |
| 3 · [run 整局流程](run/README.md) | 进房、判胜、领奖分别改了什么？ | [地图](run/run-map.md) · [遭遇与组合](run/encounter.md) · [开战组装](run/battle-builder.md) · [整局进度](run/run-state.md) · [会话](run/game-session.md) · [控制台](run/act-runner.md) · [两局复盘](run/完整对局复盘.md) |
| 4 · [scenes 场景](scenes/README.md) | 什么时候该刷新，什么时候该换页？ | [应用启动与七个场景](scenes/README.md#应用怎样启动) · [战斗页的回调时序](scenes/battle-scene.md) |
| 5 · [ui 控件](ui/README.md) | 同名牌怎样区分，点敌人时用哪个 ID？ | [手牌与飞牌](ui/cards.md) · [棋盘与选敌](ui/board.md) · [设置弹窗](ui/settings.md) |
| 6 · [services 服务](services/README.md) | 为什么能换卡图，有些牌却只有文字？ | [设置的保存](services/README.md#哪些设置会在下次启动保留) · [资源回退](services/packs.md) · [音效线程](services/audio.md) |
| 联机 · [双人合作](../../docs/联机/README.md) | 两人如何同时出牌与共同通关？ | [运行与验收](../../docs/联机/08-运行与验收.md) · [代码与消息](../../docs/联机/09-代码与消息.md) |
| 7 · [构建与测试](构建与测试.md) | 怎样复现一次战斗或一整局？ | [构建目标](构建与测试.md#选哪个程序) · [测试覆盖范围](构建与测试.md#测试究竟覆盖了什么) · [改动检查](改动检查.md) |

## 沿着「舞步」读一遍

1. 在[开局截图](../../docs/16-图形界面操作说明.md#战斗界面怎么读)找到「舞步」。[角色库](../../Classes/data/CharacterLibrary.cpp#L32)把 `dance_step` 放入初始牌组。[工厂](../../Classes/core/CardFactory.cpp#L133)创建一张零费单敌牌，先造成 2 点伤害，再抽 1 张。
2. 点牌时 [HandView](ui/cards.md) 保存选中对象。点灰蛾后，[BattleScene](scenes/battle-scene.md#出牌时序)重新查当前手牌下标，向引擎提交下标与敌人实例 ID。此时牌已经离手，敌人还没掉血。
3. 飞入完成，[引擎](core/battle-engine.md)取队首，[伤害效果](core/效果effect.md)读到余烬铃给的 1 力量，所以无盾的灰蛾实际掉 3 血。再抽 1 张，处理出牌遗物，弃牌，计算连击并刷新意图。刚打出的这张「舞步」不会被自己抽到。
4. [实战复盘](../../docs/16-图形界面操作说明.md#实战复盘为什么护盾没挡住-2-点伤害)接着看敌人施毒、护盾和下一轮状态。若改在[控制台](run/act-runner.md)出牌，入口会立刻清空待办，无需等待动画。

## 三个模块怎样配合

先找绿色的「准备开战」。往上看，玩家带着什么、对手是谁，都在开战前确定。往下看，蓝色的小循环是一场战斗，左边的大循环把这场的结果带到下一场。

```mermaid
flowchart TD
    Role["data · 角色的开局配置"] -->|"开新局"| Run["run · 整局进度"]
    Run -->|"生命、牌组、遗物"| Setup["run · 准备开战"]
    Room["run · 地图与遭遇"] -->|"决定遇到谁"| Setup
    Library["data · 卡牌、敌人和遗物"] -.->|"按编号创建"| Setup
    Setup --> Engine["core · 出牌与换回合"]
    Engine --> State["core · 更新本场战况"]
    State --> End{"分出胜负了吗？"}
    End -->|"还没有"| Engine
    End -->|"已分胜负"| Result["run · 写回剩余生命"]
    Result -->|"普通战或精英战胜利"| Rewards["run · 处理奖励"]
    Rewards -->|"继续选路"| Run
    Result -->|"战败或击败首领"| Done(["本局结束"])

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef boundary fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class Engine,State engine
    class Run,Room,Setup,Result,Rewards state
    class Role,Library rule
    class End detail
    class Done boundary
```

## 哪些变化会带到下一场

**上一场打出的牌，下一场还能抽到。上一场损失的生命，却不会自动补满。**

- [RunState](run/run-state.md) 保存整局的**牌组清单**。每次开战，[BattleBuilder](run/battle-builder.md) 都根据清单重新创建本场的牌。抽牌和弃牌只改变[本场牌堆](core/deck.md)，战后确认领取的新牌才会加入整局牌组。
- [BattleState](core/battle-state.md) 记录战斗中玩家的**当前生命**。分出胜负后，`GameSession` 把剩余生命写回整局进度。之后如果在营火休息，下一场就从恢复后的生命值开始。

## 玩家操作从哪里进来

- **图形版**从 [Win32 入口](../../proj.win32/main.cpp) 到 [AppDelegate](../../Classes/AppDelegate.cpp)。[各场景](scenes/README.md)共享 `GameSession::instance()`。控件把输入交给场景，场景提交命令并从引擎读回战况。
- **控制台**从 [main_console](../../Classes/console/main_console.cpp) 到 [ActRunner](run/act-runner.md)。它持有独立会话，输入或自动策略决定下一步，按[同一套阶段](run/README.md#怎样判断下一步能做什么)完成整局。

想同时对照两个入口，用[两端行为差异表](run/README.md#图形版和控制台哪些地方不同)。定位一次异常可跟着[运行时断点](../../docs/13-运行时调用链.md)检查，提交前再看[改动检查](改动检查.md)。
