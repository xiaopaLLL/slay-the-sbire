# data 入门｜角色、卡牌、敌人和遗物从哪里来

[手册目录](../README.md#按模块找文档) · [core 入门](../core/README.md) · [run 流程](../run/README.md)

**`data` 提供内容定义，`run` 决定这一局带着什么、这一战遇到谁，`core` 负责战斗结算。** 查一个数值时，先分清它是角色的初始配置、某项内容的效果，还是所有单位共用的规则。

[四个内容库怎么查](#四个内容库怎么查) · [开战和出牌各加 5 点护盾，分别在哪改？](#两个-5-分别从哪里来)

两名[角色](角色character模块.md)各带 10 张牌出发。25 种[卡牌](卡牌card模块.md#具体卡牌)中有 2 种只在守灯人的初始牌组里，另外 23 种分属两个奖励池。[遗物](遗物模块relic.md#具体遗物)共有 5 件，按本局是否已持有过滤。[10 个敌人模板](enemy.md#十种敌人的行动规则)通过 [14 种组合](../run/encounter.md)进入战斗。

## 四个内容库怎样接入战斗

橙色节点代表 `data` 的四个内容库。角色库在开新局时提供初始配置，另外三个库在组装战斗时把 ID 转成卡牌、敌人和遗物对象。

```mermaid
flowchart TD
    Character["CharacterLibrary · 角色"] -->|"新局初始值"| Run["RunState · 本局进度"]
    Run -->|"角色、生命、牌组和遗物"| Build["BattleBuilder · 组装战斗"]
    Encounter["Encounter · 本场遭遇"] -->|"敌人模板与加成"| Build

    Build -->|"逐张读取卡牌 ID"| Cards["CardLibrary · 卡牌"]
    Cards -->|"委托创建"| Factory["core · CardFactory"]
    Build -->|"按模板创建"| Enemies["EnemyLibrary · 敌人"]
    Build -->|"按获得顺序创建"| Relics["RelicLibrary · 遗物"]

    Factory -->|"Card"| Setup["BattleSetup · 开战参数"]
    Enemies -->|"Enemy"| Setup
    Relics -->|"Relic"| Setup
    Build -->|"玩家参数与种子"| Setup
    Setup -->|"流程层传入"| Engine["BattleEngine · 开战"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    class Character,Cards,Enemies,Relics rule
    class Run,Encounter,Setup state
    class Build,Factory,Engine engine
```

**一局冒险里，牌组按 ID 保存，每场战斗再逐张创建卡牌。** 例如，守灯人的[初始牌组](../../../Classes/data/CharacterLibrary.cpp#L27)里有 3 个 `defend`。[RunState](../../../Classes/run/RunState.cpp#L25) 保留这 3 条记录，[BattleBuilder](../run/battle-builder.md#从三个输入得到一份开战参数) 在开战时据此创建 3 张独立的「防御」。第一轮能拿到几张，由 [Deck 的洗牌与抽牌](../core/deck.md#开战和抽牌)决定。

## 四个内容库怎么查

| 专题 | 在 `data` 里查什么 | 相关规则在哪里 |
| --- | --- | --- |
| [角色](角色character模块.md) | [CharacterLibrary.cpp](../../../Classes/data/CharacterLibrary.cpp#L20) 定义初始生命上限、牌组、遗物和机制说明 | 守灯人每轮[保留多少护盾](角色character模块.md#守灯人的护盾怎样保留)由战斗引擎计算 |
| [卡牌](卡牌card模块.md) | [CardLibrary.cpp](../../../Classes/data/CardLibrary.cpp#L23) 提供按 ID 创建卡牌的入口，管理[战后奖励池](../../../Classes/data/CardLibrary.cpp#L33) | 每种牌的费用、目标和效果组合在 [core/CardFactory.cpp](../../../Classes/core/CardFactory.cpp#L41) |
| [敌人](enemy.md) | [EnemyLibrary.cpp](../../../Classes/data/EnemyLibrary.cpp#L22) 定义基础生命、行动循环和变招条件 | [Encounter](../run/encounter.md#三类战斗的生成规则) 决定出场组合和属性加成，[BattleEngine](../core/README.md#一场战斗怎样推进) 决定何时执行意图 |
| [遗物](遗物模块relic.md) | [RelicLibrary.cpp](../../../Classes/data/RelicLibrary.cpp#L21) 定义遗物的战斗效果和[获得时的生命加成](../../../Classes/data/RelicLibrary.cpp#L182) | 获得时的加成由 [RunState](../../../Classes/run/RunState.cpp#L101) 应用，战斗中的[遗物回调](遗物模块relic.md#引擎如何选择回调)由引擎触发 |

**初始牌组和战后奖励池分开配置。** 目前奖励池里没有 `defend`。增加守灯人开局携带的「防御」张数，不会让这张牌出现在战后奖励里。

## 两个 5 分别从哪里来

守灯人每场开战时都会从初始遗物[余烬灯](../../../Classes/data/RelicLibrary.cpp#L36)获得 5 点护盾。打出一张 1 费的[「防御」](../../../Classes/core/CardFactory.cpp#L46)后，卡牌的 `BlockEffect(5)` 再加 5 点。两处数值独立定义，最终都由 [Actor::gainBlock](../../../Classes/core/Actor.cpp#L41) 更新同一名玩家的护盾。

```mermaid
flowchart TD
    Lamp["余烬灯 · 开战回调"] -->|"加 5 点"| Shield["Actor · 玩家当前护盾"]
    Defend["防御 · 牌效结算"] -->|"加 5 点"| Shield
    Shield -->|"灰烬狼规划意图时读取"| Check{"护盾至少 6 点？"}
    Check -->|"否"| Normal["按当前序号选招"]
    Check -->|"是"| Override["改用「破甲」"]
    Normal --> Intent["Enemy · 保存下次行动"]
    Override --> Intent

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class Lamp,Defend rule
    class Shield,Intent state
    class Normal,Override engine
    class Check detail
```

**为什么打出「防御」，灰烬狼也换招了？** 如果首轮护盾从 5 点升到 10 点，就跨过了灰烬狼[至少 6 点护盾的变招门槛](../../../Classes/data/EnemyLibrary.cpp#L46)。[引擎刷新意图](../../../Classes/core/BattleEngine.cpp#L181)时，灰烬狼会把「撕咬」换成「破甲」。此时只更新行动计划，真正的攻击要等到敌方阶段。

只调整「防御」的加盾量，改 `CardFactory.cpp` 里的 `BlockEffect(5)` 即可。改动 `Actor::gainBlock` 会影响余烬灯和其他调用它的加盾效果。
