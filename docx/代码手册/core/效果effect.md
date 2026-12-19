# 效果模块

[core 入门](README.md) · [手册目录](../README.md#按模块找文档)

## Effect

一张牌可以有不同的受益者。「盾击」对 `targetId` 造成 5 点基础伤害，再给 `sourceId` 加 4 盾。若这一击已经击倒最后一名敌人，盾仍会加上，随后引擎才判胜。伤害和引爆会检查目标存活，`PoisonEffect` 只检查能否找到对象。因此「毒刃」致死后，倒下的敌人仍可被记上中毒，但不会再参与敌方中毒循环。

**每张实际结算的牌只调用一次 `Card::play()`，每项效果各执行一次 `apply()`。** 先看引擎把什么交给卡牌，再看[六个效果类](#具体效果)各自读写哪份数据。

```mermaid
sequenceDiagram
    participant E as BattleEngine
    participant C as Card
    participant X as Effect
    participant S as BattleState
    E->>C: play()
    loop 按定义顺序取每项效果
        C->>X: apply() · 传入同一组 ID
        X->>S: 查询单位或访问牌堆
        opt 满足本项效果的条件
            X->>S: 修改单位或牌堆
        end
        X-->>C: 本项执行完毕
    end
    C-->>E: 整张牌执行完毕
    E->>E: 分发一次出牌事件
```

`Effect` 是卡牌效果的基类。`CardFactory` 把效果对象按顺序放入 `CardDef::effects`，`Card::play()` 在结算时逐个调用 `apply()`。例如「双斩」在列表里放了两个伤害效果。[卡牌工厂](../../../Classes/core/CardFactory.cpp#L41) · [卡牌结算](../../../Classes/core/Card.cpp#L35) · [Effect 定义](../../../Classes/core/Effect.h#L13)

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

下图第一层列出直接继承 `Effect` 的六个类，同框的两个类使用相同的对象查找方式。`DamageEffect` 同时用到两个 ID，它读取出牌者的力量，再对目标造成伤害。

```mermaid
flowchart TD
    E["Effect"] --> A["BlockEffect · HealEffect"]
    E --> B["DamageEffect"]
    E --> C["PoisonEffect · DetonateEffect"]
    E --> D["DrawEffect"]
    A -->|"加盾或治疗"| S["出牌者 · sourceId"]
    B -->|"力量"| S
    B -->|"伤害"| T["目标 · targetId"]
    C -->|"施毒或引爆"| T
    D -->|"抽牌"| P["本场牌堆 · Deck"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class E engine
    class S,T,P state
    class A,B,C,D detail
```

目标 ID 在同一张牌内保持不变，每项效果读取的战况已经包含前一项的修改。卡牌如何组合见[具体卡牌](../data/卡牌card模块.md#具体卡牌)。

### DamageEffect（伤害）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `DamageEffect(amount)` | `int amount` | 构造 `DamageEffect` 对象 | 保存基础伤害。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Damage`。 |
| [apply](../../../Classes/core/Effect.cpp#L20) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 找到存活目标后，用基础伤害加上可查到的出牌者力量，再交给 `takeDamage()`。护盾先吸收，剩余伤害扣生命。日志记录实际扣血，有护盾吸收时也记录吸收量。 |
| [describe](../../../Classes/core/Effect.cpp#L48) | 无 | `std::string` | 显示基础伤害。 |

### BlockEffect（护盾）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `BlockEffect(amount)` | `int amount` | 构造 `BlockEffect` 对象 | 保存护盾值。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Block`。 |
| [apply](../../../Classes/core/Effect.cpp#L53) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 按 `sourceId` 找到出牌者，调用 `gainBlock()` 增加护盾，再记录日志。 |
| [describe](../../../Classes/core/Effect.cpp#L61) | 无 | `std::string` | 显示获得的护盾值。 |

### PoisonEffect（施加中毒）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `PoisonEffect(stacks)` | `int stacks` | 构造 `PoisonEffect` 对象 | 保存施加的中毒层数。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Poison`。 |
| [apply](../../../Classes/core/Effect.cpp#L66) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 按 `targetId` 找到目标，增加其中毒层数并记录日志。中毒发作时由 `Actor::tickPoison()` 按层数直接扣生命，再减一层。[中毒发作](../../../Classes/core/Actor.cpp#L89) |
| [describe](../../../Classes/core/Effect.cpp#L74) | 无 | `std::string` | 显示施加的中毒层数。 |

### HealEffect（治疗）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `HealEffect(amount)` | `int amount` | 构造 `HealEffect` 对象 | 保存计划恢复的生命值。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Heal`。 |
| [apply](../../../Classes/core/Effect.cpp#L79) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 按 `sourceId` 找到出牌者，调用 `heal()` 恢复生命。生命最多回到上限，实际恢复量大于 0 时才记录日志。 |
| [describe](../../../Classes/core/Effect.cpp#L89) | 无 | `std::string` | 显示计划恢复的生命值。 |

### DetonateEffect（引爆中毒）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `DetonateEffect(maxStacks, damagePerStack)` | `int maxStacks`、`int damagePerStack` | 构造 `DetonateEffect` 对象 | 保存最多消耗的中毒层数和每层伤害。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Detonate`。 |
| [apply](../../../Classes/core/Effect.cpp#L94) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 若找到存活目标，取当前中毒层数和 `maxStacks` 中较小的值。无层数可消耗时记录失败。否则先扣掉对应层数，再将「消耗层数 × 每层伤害」交给 `takeDamage()`，护盾可吸收这次伤害。 |
| [describe](../../../Classes/core/Effect.cpp#L114) | 无 | `std::string` | 显示消耗上限和每层伤害。 |

### DrawEffect（抽牌）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `DrawEffect(count)` | `int count` | 构造 `DrawEffect` 对象 | 保存计划抽取的张数。 |
| `kind()` | 无 | `EffectKind` | 返回 `EffectKind::Draw`。 |
| [apply](../../../Classes/core/Effect.cpp#L120) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 使用本场牌堆和随机数抽牌，记录实际张数。抽牌堆耗尽时可洗回弃牌堆，手牌满或两堆都空时停止。[抽牌规则](../../../Classes/core/Deck.cpp#L27) |
| [describe](../../../Classes/core/Effect.cpp#L126) | 无 | `std::string` | 显示计划抽取的张数。 |
