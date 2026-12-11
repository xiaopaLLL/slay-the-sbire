# 效果模块

## Effect

`Effect` 是卡牌效果的基类。`CardFactory` 把效果对象按顺序放入 `CardDef::effects`，`Card::play()` 在结算时逐个调用 `apply()`。例如「双斩」在列表里放了两个伤害效果。[卡牌工厂](../Classes/core/CardFactory.cpp#L30) · [卡牌结算](../Classes/core/Card.cpp#L25) · [Effect 定义](../Classes/core/Effect.h#L11)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `~Effect()` | 无 | — | 虚析构函数，可通过基类指针销毁具体效果。 |
| `kind()` | 无 | `EffectKind` | 返回效果种类，供卡牌查询。 |
| `apply()` | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 接收本场状态和出牌相关 ID，由具体效果更新战斗状态。 |
| `describe()` | 无 | `std::string` | 返回效果说明，供卡牌拼接成显示文字。 |

```cpp
class Effect {
public:
    virtual ~Effect() = default;

    virtual EffectKind kind() const = 0;  // 标记效果的类别

    // state 是本场战斗状态，sourceId 和 targetId 分别标识出牌者与目标。
    // 具体效果按需使用这两个 ID，并在 state 中结算结果。
    virtual void apply(BattleState& state, const std::string& sourceId,
                       const std::string& targetId) const = 0;

    virtual std::string describe() const = 0;  // 生成卡牌显示用的效果说明
};
```

## 具体效果

### DamageEffect（伤害）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `DamageEffect(amount)` | `int amount` | 构造 `DamageEffect` 对象 | 保存基础伤害。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Damage`。 |
| [apply](../Classes/core/Effect.cpp#L12) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 找到存活目标后，用基础伤害加上可查到的出牌者力量，再交给 `takeDamage()`。护盾先吸收，剩余伤害扣生命。日志记录实际扣血，有护盾吸收时也记录吸收量。 |
| [describe](../Classes/core/Effect.cpp#L39) | 无 | `std::string` | 显示基础伤害。 |

### BlockEffect（护盾）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `BlockEffect(amount)` | `int amount` | 构造 `BlockEffect` 对象 | 保存护盾值。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Block`。 |
| [apply](../Classes/core/Effect.cpp#L43) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 按 `sourceId` 找到出牌者，调用 `gainBlock()` 增加护盾，再记录日志。 |
| [describe](../Classes/core/Effect.cpp#L51) | 无 | `std::string` | 显示获得的护盾值。 |

### PoisonEffect（施加中毒）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `PoisonEffect(stacks)` | `int stacks` | 构造 `PoisonEffect` 对象 | 保存施加的中毒层数。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Poison`。 |
| [apply](../Classes/core/Effect.cpp#L55) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 按 `targetId` 找到目标，增加其中毒层数并记录日志。中毒发作时由 `Actor::tickPoison()` 按层数直接扣生命，再减一层。[中毒发作](../Classes/core/Actor.cpp#L73) |
| [describe](../Classes/core/Effect.cpp#L63) | 无 | `std::string` | 显示施加的中毒层数。 |

### HealEffect（治疗）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `HealEffect(amount)` | `int amount` | 构造 `HealEffect` 对象 | 保存计划恢复的生命值。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Heal`。 |
| [apply](../Classes/core/Effect.cpp#L67) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 按 `sourceId` 找到出牌者，调用 `heal()` 恢复生命。生命最多回到上限，实际恢复量大于 0 时才记录日志。 |
| [describe](../Classes/core/Effect.cpp#L77) | 无 | `std::string` | 显示计划恢复的生命值。 |

### DetonateEffect（引爆中毒）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `DetonateEffect(maxStacks, damagePerStack)` | `int maxStacks`、`int damagePerStack` | 构造 `DetonateEffect` 对象 | 保存最多消耗的中毒层数和每层伤害。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Detonate`。 |
| [apply](../Classes/core/Effect.cpp#L81) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 若找到存活目标，取当前中毒层数和 `maxStacks` 中较小的值。无层数可消耗时记录失败。否则先扣掉对应层数，再将「消耗层数 × 每层伤害」交给 `takeDamage()`，护盾可吸收这次伤害。 |
| [describe](../Classes/core/Effect.cpp#L101) | 无 | `std::string` | 显示消耗上限和每层伤害。 |

### DrawEffect（抽牌）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `DrawEffect(count)` | `int count` | 构造 `DrawEffect` 对象 | 保存计划抽取的张数。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Draw`。 |
| [apply](../Classes/core/Effect.cpp#L106) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 使用本场牌堆和随机数抽牌，记录实际张数。抽牌堆耗尽时可洗回弃牌堆，手牌满或两堆都空时停止。[抽牌规则](../Classes/core/Deck.cpp#L18) |
| [describe](../Classes/core/Effect.cpp#L112) | 无 | `std::string` | 显示计划抽取的张数。 |
