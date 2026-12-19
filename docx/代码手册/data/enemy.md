# Enemy 怎样决定下一招

[data 导读](README.md) · [组合与难度](../run/encounter.md) · [意图结构](../core/battle-types.md#intent-敌人意图) · [战斗面板](../ui/README.md)

看到一只灰烬狼，先区分三个问题。它在哪一行、和谁同场，由 `EnemyCombinations` 决定。它有多少生命，由模板和本场修正共同决定。它准备撕咬还是破甲，则由 `AshWolf::planIntent` 读取此刻的玩家护盾决定。

## Enemy 接口

[Enemy](../../../Classes/core/Enemy.h) 继承 [Actor](../core/战斗单位actor.md)。所有派生类共用生命、护盾和状态，各自实现 `planIntent(const BattleState&)`。每个对象都保存自己的 `intent_` 和从 0 开始的 `intentIndex_`。

| 读写入口 | 作用 |
| --- | --- |
| `id()`、`templateId()`、`name()` | 分别给战斗查找对象、给资源服务查立绘、给玩家显示名称 |
| `planIntent(state)` → `setIntent(intent)` | 按当前序号和战况生成计划并覆盖旧值，不增加序号 |
| `intent()`、`intentIndex()` | 读取计划和序号，展示层用 `describe(力量)` 生成预览 |
| `advanceIntent()` | 实际执行完才递增。换招不会把循环重置到第 0 步 |

## EnemyLibrary 接口

[工厂声明](../../../Classes/data/EnemyLibrary.h) · [工厂实现](../../../Classes/data/EnemyLibrary.cpp#L480)

- `createEnemy(templateId, actorId, hpBonus, strengthBonus)` 按模板创建 `unique_ptr<Enemy>`。两个修正默认都为 0。生命按基础值加修正后以满血出生，力量仅在正值时叠加。未知模板返回 `nullptr`。
- `enemyName(id)` 将模板翻译成显示名，未知时返回「未知敌人」。`isKnownEnemy(id)` 判断是否登记。
- `normalEnemyIds()` 列出 5 个普通模板。实际出场组合在 [EnemyCombinations.cpp](../../../Classes/run/EnemyCombinations.cpp#L12) 独立登记。只更新这个列表不会增加遭遇。

### `templateId` 和 `actorId`

以普通战抽中困难组合「灰烬狼 + 腐化藤蔓」为例。狼的 `templateId()` 固定为 `ash_wolf`，本场 `id()` 为 `enemy_0`。第二个对象是 `corrupt_vine`、`enemy_1`。狼倒下后列表保留原对象，藤蔓的实例 ID 保持不变。图形版选敌、规则改选和受击动画使用实例 ID，找图使用模板 ID。

### 灰烬狼是怎么创建出来的

[`rollEncounter`](../../../Classes/run/Encounter.cpp) 写出 `{"ash_wolf", 4, 0}`。组装器按位置调用 `createEnemy("ash_wolf", "enemy_0", 4, 0)`，狼的生命为 `44 + 4 = 48`。同样的狼在简单组合里只有 `44 − 8 = 36`。这两个数值都可能出现在普通战。

## 十种敌人的行动规则

表中按 `intentIndex() % 周期` 从左向右读，第一项序号为 0。生命是**加成前**的模板值，攻击是**每段加力量前**的数值。“半血”包含刚好一半。点名称进入派生类。

| 类别与模板 | 基础生命 | 行动循环 | 战况变化 |
| --- | ---: | --- | --- |
| [灰烬狼](../../../Classes/data/EnemyLibrary.cpp#L22) `ash_wolf` | 44 | 攻 7 → 攻 7 → 盾 6 | 玩家盾 ≥ 6，任意一步改攻 9，仍受护盾抵挡 |
| [腐化藤蔓](../../../Classes/data/EnemyLibrary.cpp#L58) `corrupt_vine` | 52 | 毒 3 → 攻 6 → 攻 6 | 自身 ≤ 半血时，施毒改为治疗 8 并加盾 4 |
| [烬猎犬](../../../Classes/data/EnemyLibrary.cpp#L132) `cinder_hound` | 38 | 攻 4×2 → 攻 7 → 盾 4 | 自身 > 半血且玩家盾 ≥ 8 时任意一步改攻 5×2。自身 ≤ 半血时只把末步改成攻 5×2 |
| [灰蛾](../../../Classes/data/EnemyLibrary.cpp#L178) `ash_moth` | 34 | 毒 2 → 盾 6 → 攻 5 | 自身 ≤ 半血施毒改为 4。玩家毒 ≥ 4 则末步改加盾 6 |
| [熔渣哨兵](../../../Classes/data/EnemyLibrary.cpp#L217) `slag_sentinel` | 58 | 盾 12 → 攻 9 → 攻 7 并盾 6 → 盾 12 | 玩家盾 ≥ 10 时第二步改攻 11 |
| [余烬司炉](../../../Classes/data/EnemyLibrary.cpp#L254) `ember_stoker` | 92 | 力量 +2 → 攻 6 → 攻 10 | 自身 ≤ 半血时改为力量 +3 → 攻 8 → 攻 12 |
| [锁链忏悔者](../../../Classes/data/EnemyLibrary.cpp#L287) `chain_penitent` | 105 | 攻 11 → 治疗 8 并盾 6 → 攻 5×2 → 毒 3 | 自身 ≤ 40% 时第二步改为治疗 12 并盾 8 |
| [镜影幽魂](../../../Classes/data/EnemyLibrary.cpp#L331) `mirror_wraith` | 84 | 盾 10 → 攻 7×2 → 反照 → 毒 3 | 反照单段攻 `max(6, 玩家盾)`。玩家盾 ≥ 10 时前两步也改反照。自身 ≤ 半血施毒改为 5 |
| [余烬骑士](../../../Classes/data/EnemyLibrary.cpp#L93) `ember_knight` | 120 | 攻 12 → 力量 +3 → 攻 12 → 盾 10 | 自身 ≤ 半血时两次攻击都改为 16 |
| [噬灯者](../../../Classes/data/EnemyLibrary.cpp#L381) `lamp_eater` | 155 | 按下表选一行，再按序号取一列 | 使用整数百分比 `p = hp * 100 / max(1, maxHp)`，换阶段保留序号 |

| 噬灯者血量 | 0 | 1 | 2 | 3 |
| --- | --- | --- | --- | --- |
| `p > 60` | 攻 8×2 | 毒 4 | 力量 +2 | 攻 12 并盾 8 |
| `30 < p ≤ 60` | 攻 10×2 | 攻 14 并盾 10 | 毒 5 | 攻 16 |
| `p ≤ 30` | 攻 12×2 | 攻 18 | 毒 6 | 攻 18 |

首领遭遇的噬灯者开场为 171 血、1 力量。第一招预览为 `(8 + 1) × 2 = 18`。若此时被打到 104 血，整数百分比为 60，会重算为 `(10 + 1) × 2 = 22`。玩家护盾留到实际扣血时逐段处理。

## 什么时候刷新，什么时候执行

```mermaid
flowchart TD
    P["planIntent 读战况"] --> I["保存意图并展示"]
    I -->|"结算一张牌"| P
    I -->|"结束回合"| T{"敌方中毒后存活？"}
    T -->|"否"| D["跳过"]
    T -->|"是"| A["清旧盾并执行已存意图"]
    A --> N["行动序号加一"]
    N -->|"进入下一轮"| P
```

1. 开战遗物之后、首轮抽牌之前规划一次。每张牌完成牌效、遗物、弃牌和连击后再刷新。进入下一轮时在处理护盾和补牌后刷新。
2. [敌方阶段](../../../Classes/core/BattleEngine.cpp#L268)先结算所有敌人的中毒，随后存活者按原顺序行动。中毒跨过半血线不会立刻重算意图。敌人施给玩家的毒要等下一次玩家收尾才发作。
3. [执行意图](../../../Classes/core/BattleEngine.cpp#L314)时 `Attack` 逐段加力量，`AttackDefend` 只打一次再加盾，`Heal` 可以附带盾。`advanceIntent` 在整个动作后调用一次。

[灰烬狼测试](../../../tests/test_battle.cpp#L159)未带余烬灯，需要两张「防御」才能跨过 6 盾。守灯人正常开战有 5 盾，第一张就触发变招。
