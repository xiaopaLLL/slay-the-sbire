# 代码手册｜一局游戏是怎样跑起来的

玩家在地图上选路，进入房间，可能遇到一场战斗，也可能在营火休息、从宝箱领取遗物。打赢普通战或精英战后，玩家可以选牌，再回到地图继续前进。击败首领就通关，战败则结束本局。

**一局游戏可以包含多场战斗。** `run` 把这些战斗串成一局，`core` 负责打完其中一场，`data` 提供角色、卡牌、敌人和遗物。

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

## 按模块找文档

第一次读，建议先看 **[run 的整局流程总图](run/README.md#整局流程总图)**。读到“组装战斗”时，想知道战斗怎样推进就转到 `core`，想知道具体内容从哪里来就转到 `data`。

| 你想弄清什么 | 从哪篇导读开始 | 可以直接看的专题 |
| --- | --- | --- |
| 地图上能走哪条路，进房间后会遇到谁，战后保留什么 | [run · 整局流程](run/README.md) | [地图](run/run-map.md) · [遭遇](run/encounter.md) · [战后结算](run/run-state.md#一次战斗只结算一次) |
| 一张牌何时生效，敌人何时行动，谁判定胜负 | [core · 单场战斗](core/README.md) | [战斗引擎](core/battle-engine.md) · [出牌队列](core/card-play-queue.md) · [效果](core/效果effect.md) |
| 初始牌组、单张牌的效果和敌人行为在哪里定义 | [data · 内容定义](data/README.md) | [角色](data/角色character模块.md) · [卡牌](data/卡牌card模块.md) · [敌人](data/enemy.md) · [遗物](data/遗物模块relic.md) |

## 玩家操作从哪里进来

图形版和控制台各自持有一份 [GameSession](run/game-session.md)，共用同一套[整局阶段](run/README.md#怎样判断下一步能做什么)。地图上有路可走时，还要等当前房间处理完，才能进入下一站。

- **图形版**从 [AppDelegate](../../Classes/AppDelegate.cpp) 启动。[场景](../../Classes/scenes)接收点击、切换页面，[界面控件](../../Classes/ui)显示手牌和敌人。[GameSession](run/game-session.md) 让不同场景共用同一份地图和进度。
- **控制台**从 [main_console](../../Classes/console/main_console.cpp) 启动。[ActRunner](run/act-runner.md) 读取输入或自动选择，根据会话阶段循环处理选路、战斗和领奖。

找插画、音效和设置，见[资源服务](../../Classes/services)和[资源包](../../Resources/packs)。准备提交改动时，见[改动检查](改动检查.md)。
