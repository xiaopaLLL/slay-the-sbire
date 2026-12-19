# BattleTypes 模块

[core 入门](README.md) · [手册目录](../README.md#按模块找文档)

`BattleTypes.h` 定义战斗共用的枚举、数据结构和常量。这里可以查字段、原始 C++ 类型和辅助函数。完整调用顺序见引擎文档。[BattleTypes.h](../../../Classes/core/BattleTypes.h) · [引擎分支图](battle-engine.md#战斗总览)

**先看调用了哪个函数，再读返回字段。** `playCard()` 和 `endTurn()` 共用一种回执，`resolveNextCard()` 会报告这一步实际做了什么。

```mermaid
flowchart TD
    P["playCard()"] --> C["CommandResult"]
    T["endTurn()"] --> C
    C -->|"拒绝"| R["读取 reason"]
    C -->|"受理"| O["ok 为真"]
    S["resolveNextCard()"] --> A["CardPlayStepResult"]
    A --> M["有无结算牌或结束回合"]
    A --> F["是否终局、取消了几张"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef outcome fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class P,T,S engine
    class C,A state
    class O pending
    class R,M detail
    class F outcome
```

`endTurn()` 可以当场执行，也可以登记等待。它的回执只说明受理结果。`endTurnExecuted` 专门记录由单步推进执行的那次收尾。

## CommandResult 请求回执

`CommandResult` 是 `playCard()` 和 `endTurn()` 的请求回执。[返回回执的条件](battle-engine.md#出牌和结束回合如何受理)

| 成员 | 输入 | 输出或字段类型 | 含义 |
| --- | --- | --- | --- |
| `ok` | 无 | `bool` | 请求是否受理，默认 `false`。 |
| `reason` | 无 | `std::string` | 失败原因，成功时为空。 |
| [success()](../../../Classes/core/BattleTypes.h#L115) | 无 | `CommandResult` | 构造成功回执。 |
| [fail()](../../../Classes/core/BattleTypes.h#L118) | `std::string why` | `CommandResult` | 构造失败回执并保存原因。 |

## CardPlayStepResult 单步结果

`CardPlayStepResult` 记录 `resolveNextCard()` 的一次推进结果。`battleEnded` 可以与 `resolved` 或 `endTurnExecuted` 同时为 `true`。[单步推进的分支](battle-engine.md#单步推进的分支) · [结果定义](../../../Classes/core/BattleTypes.h#L136)

| 字段 | 原始 C++ 类型 | 默认值 | 含义 |
| --- | --- | --- | --- |
| `resolved` | `bool` | `false` | 本次调用结算了一张牌。 |
| `card` | `std::shared_ptr<Card>` | 空指针 | 本次结算的卡牌。 |
| `targetId` | `std::string` | 空字符串 | 传给本次牌效的目标 ID，可能经过改选。 |
| `endTurnExecuted` | `bool` | `false` | 本次执行了之前登记的结束回合。 |
| `battleEnded` | `bool` | `false` | 本次推进返回时已处于胜利或失败阶段。 |
| `cancelledCount` | `int` | `0` | 本次因战斗结束取消的待结算记录数。 |

## 共用枚举

| 类型 | 枚举值 | 谁使用它 |
| --- | --- | --- |
| [BattlePhase](../../../Classes/core/BattleTypes.h#L11) | `BattleStart`、`PlayerTurn`、`EnemyTurn`、`Victory`、`Defeat` | State 保存当前值，Engine 按流程写入，界面和控制台据此读出战况。 |
| [CardPlayQueueState](../../../Classes/core/BattleTypes.h#L129) | `Idle`、`Resolving`、`PendingEndTurn` | Engine 用待结算队列和结束回合标记算出它。有等待请求时优先返回 `PendingEndTurn`。 |
| [CardType](../../../Classes/core/BattleTypes.h#L19) | `Attack`、`Skill`、`Power` | 卡牌的分类，界面显示和毒瓶的技能牌判断用到它。 |
| [TargetType](../../../Classes/core/BattleTypes.h#L25) | `Self`、`Enemy`、`AllEnemies`、`AllAllies`、`None` | 卡牌声明目标范围，当前引擎对 `Enemy` 做单个敌人的实例 ID 校验。 |
| [EffectKind](../../../Classes/core/BattleTypes.h#L54) | `Damage`、`Block`、`Poison`、`Heal`、`Detonate`、`Draw` | `Effect::kind()` 提供效果类别，控制台用 `Card::hasEffect()` 找带护盾或抽牌效果的牌。 |
| [StatusType](../../../Classes/core/BattleTypes.h#L33) | `Poison`、`Strength` | `Actor` 按它保存中毒和力量的层数，效果与引擎读取或修改这些层数。 |
| [IntentKind](../../../Classes/core/BattleTypes.h#L43) | `Attack`、`Defend`、`Buff`、`Debuff`、`AttackDefend`、`Heal`、`Unknown` | 敌人写进 `Intent::kind`，Engine 据此选择要结算的行为。 |
| [RelicTrigger](../../../Classes/core/BattleTypes.h#L64) | `BattleStart`、`CardPlayed`、`TurnEnd`、`Passive` | 遗物用它标记时机。战斗中引擎按当前事件调用对应的回调，被动效果由对应规则处理。 |
| [CharacterId](../../../Classes/core/BattleTypes.h#L38) | `LanternKeeper`、`AshDancer` | 开战时传入 State。引擎在回合开始处理护盾，在牌结算后处理连击。 |

## Intent 敌人意图

具体敌人规划 `Intent` 后把它保存在 `Enemy` 里。界面调用 `describe()` 把它显示出来，引擎到敌方阶段按 `kind` 和相应数值执行。攻击预览包含传入的力量，实际扣血由引擎调用 `Actor::takeDamage()` 后得出。[意图的刷新和执行](../data/enemy.md#什么时候刷新什么时候执行) · [执行动作](../../../Classes/core/BattleEngine.cpp#L329)

```cpp
// Intent 的数据字段
IntentKind kind = IntentKind::Unknown;
int damage = 0;  // 单段基础伤害
int hits = 1;
int block = 0;
int poison = 0;
int strength = 0;
int heal = 0;
std::string label;
```

| 接口 | 输入 | 输出 | 用途 |
| --- | --- | --- | --- |
| [totalDamage() const](../../../Classes/core/BattleTypes.h#L82) | `int strengthBonus = 0` | `int` | 每段基础伤害加力量，结果为正时乘以段数，否则返回 `0`。用于护盾抵扣前的攻击预览。 |
| [describe() const](../../../Classes/core/BattleTypes.h#L87) | `int strengthBonus = 0` | `std::string` | 按意图类型生成界面和控制台用的文字。 |

## 回合规则常量

`kEnergyPerTurn`、`kCardsPerTurn`、`kMaxHandSize` 都是 `constexpr int`。玩家回合开始时，Engine 把能量设为 `3`，尝试抽 `5` 张牌。`Deck` 每抽一张前检查手牌数，达到 `10` 张就停。[常量定义](../../../Classes/core/BattleTypes.h#L124) · [回合开始](../../../Classes/core/BattleEngine.cpp#L49) · [抽牌上限](../../../Classes/core/Deck.cpp#L30)
