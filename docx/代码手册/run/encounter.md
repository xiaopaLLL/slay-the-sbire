# Encounter 决定这场战斗遇到谁

[run 入门](README.md) · [Encounter.h](../../../Classes/run/Encounter.h#L13) · [Encounter.cpp](../../../Classes/run/Encounter.cpp#L20)

**地图只指定战斗类型。** [rollEncounter](../../../Classes/run/Encounter.cpp#L20) 据此选出敌人模板、排列顺序并记录属性修正。[BattleBuilder](battle-builder.md) 随后把这份配置交给敌人库，创建本场可以受伤、行动的对象。

## 三类战斗的生成规则

[图形版](../../../Classes/run/GameSession.cpp#L57)和[控制台](../../../Classes/run/ActRunner.cpp#L85)先分流起点、营火和宝箱。`rollEncounter` 依赖这个前提。若直接传入非战斗节点，也会落入普通战的生成逻辑。

```mermaid
flowchart TD
    Room{"首领战？"} -->|"是"| Boss["指定首领模板，设置 boss"]
    Room -->|"否"| Pool["EnemyLibrary · 普通敌人列表"]
    Pool --> First["随机选择首个位置"]
    First --> Next["顺序取下一项，末尾回到开头"]
    Next --> Type{"精英战？"}
    Type -->|"是"| Elite["使用精英修正，设置 elite"]
    Type -->|"否"| Normal["使用普通修正"]
    Elite --> Encounter["Encounter · 有序敌人配置"]
    Normal --> Encounter
    Boss --> Encounter

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef rule fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class First,Next engine
    class Encounter state
    class Pool,Elite,Normal,Boss rule
    class Room,Type detail
```

**普通战和精英战共用一份候选列表。** [选敌代码](../../../Classes/run/Encounter.cpp#L32) 只随机一次，第二个下标由 `(first + 1) % normals.size()` 决定。这会直接影响扩充[普通敌人库](../../../Classes/data/EnemyLibrary.cpp#L148)后的组合。

| 普通模板数 | 选敌结果 |
| --- | --- |
| 空列表 | 没有合法的随机下标，生成逻辑也无法对列表长度取余 |
| 一种 | 两个位置使用相同模板 |
| 两种 | 两种模板都会出现，随机决定先后 |
| 更多 | 只出现列表中相邻的组合，首尾也相邻 |

### 修正值在哪里生效

每个 [EnemySpawn](../../../Classes/run/Encounter.h#L13) 保存模板 `id`、生命修正 `hpBonus` 和力量修正 `strengthBonus`。下面列出当前代码中的配置，便于区分改模板和改房间难度的影响范围。

| 战斗类型 | 每名敌人的生命修正 | 力量修正 | 配置位置 |
| --- | --- | --- | --- |
| 普通战 | −8 | 0 | [普通与精英共用分支](../../../Classes/run/Encounter.cpp#L36) |
| 精英战 | +4 | 0 | [按节点类型选择修正](../../../Classes/run/Encounter.cpp#L36) |
| 首领战 | 0 | 0 | [单独指定首领](../../../Classes/run/Encounter.cpp#L23) |

改基础属性或行动逻辑，查[敌人模块](../data/enemy.md)。只想改变某类战斗的难度，先查这里的修正。开战后生命随伤害和治疗变化，`EnemySpawn` 保留原配置。

## 哪个 ID 用来选目标

| 标识 | 回答的问题 | 谁使用它 |
| --- | --- | --- |
| `MapNode::id` | 这一战发生在哪个节点？ | [RunMap](run-map.md) 选路，[RunState](run-state.md) 识别已结算的战斗 |
| `EnemySpawn::id` | 这个位置要创建哪种敌人？ | [createEnemy](../../../Classes/data/EnemyLibrary.cpp#L133) 查找模板 |
| 敌人对象的 `id()` | 本场要对哪个对象操作？ | [组装时](../../../Classes/run/BattleBuilder.cpp#L40)按原始位置分配，供战斗中的选敌和状态查询使用 |

同类敌人可以共享模板 ID。向引擎提交目标时，用本场对象的 `id()`。敌人顺序还会影响[未指定目标时的遗物选择](game-session.md#一张防御如何改变战况)。

## 谁保留这份配置

[Encounter](../../../Classes/run/Encounter.h#L20) 还保存显示名 `name` 和战斗标记。图形版用 `boss` 决定胜利后是否通关，[奖励场景](../../../Classes/scenes/RewardScene.cpp#L45)用 `elite` 决定是否生成遗物。控制台只在当前循环里使用这份配置，战后直接检查地图节点类型。

改动后可用 [testEncounters](../../../tests/test_run.cpp#L190) 核对敌人数量、模板和标记，再检查[组装出的敌人对象](battle-builder.md#从三个输入得到一份开战参数)。
