# 从地图房间到一场遭遇

[run 导读](README.md) · [房间生成](run-map.md) · [敌人模板](../data/enemy.md) · [组装战斗](battle-builder.md)

`MapNode` 只记录房间类型、位置和连边等地图信息。战斗节点真正被选择时，[`GameSession::enterNode`](../../../Classes/run/GameSession.cpp#L43) 才用节点的 `type` 和 `row` 抽取本场遭遇。同一张地图上走了不同路线，后面的战斗可能遇到不同敌人。

```mermaid
flowchart TD
    Node["节点类型与行号"] --> Pool["EnemyCombinations 选普通、精英或首领池"]
    Pool --> Tag["确定目标难度并筛选组合"]
    Tag --> Roll["按组合权重抽一次"]
    Roll --> Spawn["rollEncounter 复制模板顺序，计算修正"]
    Spawn --> Build["BattleBuilder 按位置分配实例 ID"]
    Build --> Create["EnemyLibrary 创建敌人"]
```

## 三类战斗的生成规则

[组合表](../../../Classes/run/EnemyCombinations.cpp#L12)固定了成员和前后顺序。表中顿号隔开不同候选，加号表示同一组合里的两名敌人。没有二次抽人数、洗站位或从 `normalEnemyIds()` 临时拼队的步骤。

| 池 | `DifficultyTag` | 组合 | 每名敌人生命修正 | 初始力量 |
| --- | --- | --- | ---: | ---: |
| 普通 | 1 Easy | 灰烬狼、烬猎犬、灰蛾 | −8 | 0 |
| 普通 | 2 Normal | 腐化藤蔓、熔渣哨兵、烬猎犬 + 灰蛾 | −2 | 0 |
| 普通 | 3 Hard | 灰烬狼 + 腐化藤蔓、熔渣哨兵 + 烬猎犬、熔渣哨兵 + 灰蛾 | +4 | 0 |
| 精英 | 4 Elite | 余烬司炉、锁链忏悔者、镜影幽魂 | +10 | 1 |
| 首领 | 5 Boss | 余烬骑士、噬灯者 | +16 | 1 |

### 怎样算出双敌概率

[`targetTag`](../../../Classes/run/EnemyCombinations.cpp#L34) 给普通战定目标档。`selectRandom` 在对应池内给每个同档组合 2 份权重，高一档的组合 1 份。精英和首领只选各自档。下表概率以**已经进入该类战斗**为条件，默认地图第 9 行是宝箱、第 15 行是营火。

| 节点 | 可选档位与总权重 | 双敌概率 |
| --- | --- | ---: |
| 普通，行号 ≤ 4 | Easy 三组各 2，Normal 三组各 1，共 9 | 1/9 |
| 普通，行号 5–9 | Normal 三组各 2，Hard 三组各 1，共 9 | (2 + 3)/9 = 5/9 |
| 普通，行号 ≥ 10 | Hard 三组各 2，共 6 | 1 |
| 精英 | Elite 三组等概率 | 0 |
| 首领 | Boss 两组等概率 | 0 |

例如第 6 行普通战中，烬猎犬 + 灰蛾占 2/9，灰烬狼 + 腐化藤蔓占 1/9。两组都是双敌，前者每名敌人减 2 血，后者各加 4 血。

[抽样实现](../../../Classes/run/EnemyCombinations.cpp#L55)在 `[0, 总权重 − 1]` 抽整数，按表序逐项扣权重，首次小于 0 就返回那一项的指针。若指定池非空而目标范围没有候选，会取难度距离最近的所有组合等概率抽取。指针借自组合表，`rollEncounter` 在局部组合表离开作用域前把成员复制到 `Encounter`。

### 修正值在哪里生效

[`rollEncounter(type, row, rng)`](../../../Classes/run/Encounter.cpp) 按**抽中组合**的标签写入 `difficulty`。每个 [EnemySpawn](../../../Classes/run/Encounter.h) 复制一个模板 ID 和同一对修正值。`hpBonus = -8 + (tag - 1) * 6`，标签 ≥ 4 时 `strengthBonus = 1`，其余为 0。名称按成员用 ` + ` 拼接，精英战再加「精英·」前缀。

[`makeBattleSetup`](../../../Classes/run/BattleBuilder.cpp#L51) 把修正传给 [`createEnemy`](../../../Classes/data/EnemyLibrary.cpp#L480)。比如困难狼藤的初始生命是 `44 + 4 = 48` 和 `52 + 4 = 56`，两个首领候选分别为 136 和 171。战斗中的受伤不会反写出生配置。

## 哪个 ID 用来选目标

| 值 | 示例 | 作用 |
| --- | --- | --- |
| `MapNode::id` | 当前节点编号 | 进入房间、[防止重复结算](run-state.md#一次战斗只结算一次) |
| `EnemySpawn::id` → `Enemy::templateId()` | `ash_wolf` | 选择具体派生类，定位模板立绘 |
| `Actor::id()` | `enemy_0` | 提交本场目标，查询战斗对象和受击棋子 |

同种敌人可以共用模板。本场站位也影响[毒瓶的默认目标](game-session.md#一张防御如何改变战况)和[队列改选](../core/README.md#出牌从受理到生效)。

## 谁保留这份配置

`GameSession` 保存成功进入的遭遇。`settleBattle()` 会先看战败，再看 `boss`，其余胜利才抽卡，`elite` 额外准备遗物。非战斗节点直接调用 `rollEncounter` 得到空遭遇，空池、无选中项或成员为空也如此。正式创建战斗还会[检查是否漏造对象](battle-builder.md#最容易漏掉的失败路径)。

改池后对照 [testEncounters](../../../tests/test_run.cpp#L224)、[模板测试](../../../tests/test_battle.cpp#L579)和本页的概率表。用种子抽样可以观察分布，精确概率取决于候选数与权重。
