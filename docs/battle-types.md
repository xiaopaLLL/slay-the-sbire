# BattleTypes 模块

`BattleTypes.h` 定义战斗共用的枚举、数据结构和常量。这里可以查字段、原始 C++ 类型和辅助函数。调用方向和流程分支统一看引擎文档。[BattleTypes.h](../Classes/core/BattleTypes.h) · [战斗总览](battle-engine.md#战斗总览)

## CommandResult 请求回执

`CommandResult` 是 `playCard()` 和 `endTurn()` 的请求回执。[返回回执的条件](battle-engine.md#出牌和结束回合如何受理)

| 成员 | 输入 | 输出或字段类型 | 含义 |
| --- | --- | --- | --- |
| `ok` | 无 | `bool` | 请求是否受理，默认 `false`。 |
| `reason` | 无 | `std::string` | 失败原因，成功时为空。 |
| [success()](../Classes/core/BattleTypes.h#L114) | 无 | `CommandResult` | 构造成功回执。 |
| [fail()](../Classes/core/BattleTypes.h#L117) | `std::string why` | `CommandResult` | 构造失败回执并保存原因。 |

## CardPlayStepResult 单步结果

`CardPlayStepResult` 记录 `resolveNextCard()` 的一次推进结果。`battleEnded` 可以与 `resolved` 或 `endTurnExecuted` 同时为 `true`。[单步推进的分支](battle-engine.md#单步推进的分支) · [结果定义](../Classes/core/BattleTypes.h#L135)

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
| [BattlePhase](../Classes/core/BattleTypes.h#L11) | `BattleStart`、`PlayerTurn`、`EnemyTurn`、`Victory`、`Defeat` | State 保存当前值，Engine 按流程写入，界面和控制台据此读出战况。 |
| [CardPlayQueueState](../Classes/core/BattleTypes.h#L128) | `Idle`、`Resolving`、`PendingEndTurn` | Engine 用待结算队列和结束回合标记算出它。有等待请求时优先返回 `PendingEndTurn`。 |
| [CardType](../Classes/core/BattleTypes.h#L19) | `Attack`、`Skill`、`Power` | 卡牌的分类，界面显示和毒瓶的技能牌判断用到它。 |
| [TargetType](../Classes/core/BattleTypes.h#L25) | `Self`、`Enemy`、`AllEnemies`、`AllAllies`、`None` | 卡牌声明目标范围，当前引擎对 `Enemy` 做单个敌人的实例 ID 校验。 |
| [EffectKind](../Classes/core/BattleTypes.h#L53) | `Damage`、`Block`、`Poison`、`Heal`、`Detonate`、`Draw` | `Effect::kind()` 提供效果类别，控制台用 `Card::hasEffect()` 找带护盾或抽牌效果的牌。 |
| [StatusType](../Classes/core/BattleTypes.h#L33) | `Poison`、`Strength` | `Actor` 按它保存中毒和力量的层数，效果与引擎读取或修改这些层数。 |
| [IntentKind](../Classes/core/BattleTypes.h#L42) | `Attack`、`Defend`、`Buff`、`Debuff`、`AttackDefend`、`Heal`、`Unknown` | 敌人写进 `Intent::kind`，Engine 据此选择要结算的行为。 |
| [RelicTrigger](../Classes/core/BattleTypes.h#L63) | `BattleStart`、`CardPlayed`、`TurnEnd`、`Passive` | 遗物用它标记时机。战斗中引擎按当前事件调用对应的回调，被动效果由对应规则处理。 |
| [CharacterId](../Classes/core/BattleTypes.h#L38) | `LanternKeeper` | 整局进度保存的角色 ID 随开战参数传给 State，引擎据此选择守灯人的护盾规则。 |

## Intent 敌人意图

具体敌人规划 `Intent` 后把它保存在 `Enemy` 里。界面调用 `describe()` 把它显示出来，引擎到敌方阶段按 `kind` 和相应数值执行。攻击预览包含传入的力量，实际扣血由引擎调用 `Actor::takeDamage()` 后得出。[意图的刷新和执行](enemy.md#什么时候刷新什么时候执行) · [执行动作](../Classes/core/BattleEngine.cpp#L282)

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
| [totalDamage() const](../Classes/core/BattleTypes.h#L81) | `int strengthBonus = 0` | `int` | 每段基础伤害加力量，结果为正时乘以段数，否则返回 `0`。用于护盾抵扣前的攻击预览。 |
| [describe() const](../Classes/core/BattleTypes.h#L86) | `int strengthBonus = 0` | `std::string` | 按意图类型生成界面和控制台用的文字。 |

## 回合规则常量

`kEnergyPerTurn`、`kCardsPerTurn`、`kMaxHandSize` 都是 `constexpr int`。玩家回合开始时，Engine 把能量设为 `3`，尝试抽 `5` 张牌。`Deck` 每抽一张前检查手牌数，达到 `10` 张就停。[常量定义](../Classes/core/BattleTypes.h#L122) · [回合开始](../Classes/core/BattleEngine.cpp#L43) · [抽牌上限](../Classes/core/Deck.cpp#L20)
