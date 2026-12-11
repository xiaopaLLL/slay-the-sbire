# 卡牌模块

## CardDef

`CardDef` 保存一张卡牌的数据。`CardFactory` 按 ID 组装定义，例如「防御」是 1 费技能牌，效果是加 5 点护盾。[CardDef 源码](../Classes/core/Card.h#L14) · [卡牌工厂](../Classes/core/CardFactory.cpp#L30)

| 字段 | 类型 | 用途 |
| --- | --- | --- |
| `id` | `std::string` | 牌库和整局牌组使用的牌种 ID。 |
| `name` | `std::string` | 卡牌的显示名称。 |
| `cost` | `int` | 打出时消耗的能量。 |
| `type` | `CardType` | 攻击、技能或能力等类型。 |
| `target` | `TargetType` | 自身、敌人等目标类型。 |
| `effects` | `std::vector<std::shared_ptr<Effect>>` | 按结算顺序保存的效果列表。 |

```cpp
struct CardDef {
    std::string id;  // 牌库和整局牌组使用的 ID
    std::string name;  // 界面显示名
    int cost = 0;  // 打出时消耗的能量
    CardType type = CardType::Attack;  // 卡牌类型，例如攻击或技能
    TargetType target = TargetType::Enemy;  // 目标类型，例如自身或敌人
    std::vector<std::shared_ptr<Effect>> effects;  // 按列表顺序执行
};
```

## Card

`Card` 持有一份 `CardDef`，提供属性读取和效果执行接口。[Card 源码](../Classes/core/Card.h#L24)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `Card(def)` | `CardDef def` | 构造 `Card` 对象 | 保存传入的卡牌定义。 |
| `id()`、`name()` | 无 | `const std::string&` | 分别读取卡牌的 ID 和显示名。 |
| `cost()` | 无 | `int` | 读取能量费用。 |
| `type()` | 无 | `CardType` | 读取卡牌类型。 |
| `target()` | 无 | `TargetType` | 读取目标类型。 |
| `effects()` | 无 | `const std::vector<std::shared_ptr<Effect>>&` | 读取按结算顺序排列的效果列表。 |
| [hasEffect](../Classes/core/Card.cpp#L12) | `EffectKind kind` | `bool` | 判断牌上是否有指定类型的效果。 |
| [canPlay](../Classes/core/Card.cpp#L21) | `const BattleState& state` | `bool` | 仅检查能量是否足够。 |
| [play](../Classes/core/Card.cpp#L25) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 依次调用每个效果的 `apply()` 更新战斗状态。 |
| [description](../Classes/core/Card.cpp#L33) | 无 | `std::string` | 按顺序拼接各个效果的说明。 |
| [typeName](../Classes/core/Card.cpp#L45) | 无 | `std::string` | 返回卡牌类型的显示文字。 |

```cpp
class Card {
public:
    explicit Card(CardDef def);  // 根据定义构造卡牌

    // 读取卡牌定义中的字段。
    const std::string& id() const {
        return def_.id;
    }
    const std::string& name() const {
        return def_.name;
    }
    int cost() const {
        return def_.cost;
    }
    CardType type() const {
        return def_.type;
    }
    TargetType target() const {
        return def_.target;
    }
    const std::vector<std::shared_ptr<Effect>>& effects() const {
        return def_.effects;
    }

    bool hasEffect(EffectKind kind) const;  // 查询指定效果类型

    bool canPlay(const BattleState& state) const;  // 只检查能量是否足够
    // 结算效果。出牌校验、扣费和移牌由战斗引擎负责。
    void play(BattleState& state, const std::string& sourceId, const std::string& targetId) const;

    std::string description() const;  // 卡牌效果说明
    std::string typeName() const;  // 卡牌类型的显示文字

private:
    CardDef def_;
};
```

## CardFactory

`createCard()` 根据 ID 选出卡牌。`CardFactory.cpp` 内部的 `makeCard()` 把 ID、名称、费用、类型、目标和效果列表装入 `CardDef`，再用它构造 `Card`。[公开接口](../Classes/core/CardFactory.h#L14) · [对象组装](../Classes/core/CardFactory.cpp#L15)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [createCard](../Classes/core/CardFactory.cpp#L30) | `const std::string& id` | `std::shared_ptr<Card>` | 按 ID 创建卡牌，未知 ID 返回 `nullptr`。 |
| [isKnownCard](../Classes/core/CardFactory.cpp#L88) | `const std::string& id` | `bool` | 通过 `createCard()` 的返回值判断 ID 是否有效。 |
| [allCardIds](../Classes/core/CardFactory.cpp#L93) | 无 | `std::vector<std::string>` | 返回工厂维护的全部牌种 ID。 |

### 具体卡牌

13 种卡牌按攻击、技能的顺序分组，同类型内保留 `CardFactory.cpp` 的定义顺序。费用以能量点计，组合效果按表内顺序结算。

| ID | 名称 | 费用 | 类型 | 目标 | 效果 |
| --- | --- | --- | --- | --- | --- |
| `strike` | 斩击 | 1 | 攻击 | 单个敌人 | 造成 6 点伤害。 |
| `ember_strike` | 余烬打击 | 1 | 攻击 | 单个敌人 | 造成 8 点伤害。 |
| `heavy_strike` | 重击 | 2 | 攻击 | 单个敌人 | 造成 14 点伤害。 |
| `twin_strike` | 双斩 | 1 | 攻击 | 单个敌人 | 连续两次造成 4 点伤害。 |
| `venom_blade` | 毒刃 | 1 | 攻击 | 单个敌人 | 先造成 3 点伤害，再施加 3 层中毒。 |
| `defend` | 防御 | 1 | 技能 | 自身 | 获得 5 点护盾。 |
| `poison` | 剧毒 | 1 | 技能 | 单个敌人 | 施加 5 层中毒。 |
| `detonate` | 引爆 | 1 | 技能 | 单个敌人 | 消耗目标最多 3 层中毒，每层造成 4 点伤害。 |
| `iron_wall` | 铁壁 | 2 | 技能 | 自身 | 获得 12 点护盾。 |
| `bandage` | 包扎 | 1 | 技能 | 自身 | 先获得 4 点护盾，再恢复 4 点生命。 |
| `ember_veil` | 灯焰 | 1 | 技能 | 自身 | 先获得 6 点护盾，再恢复 2 点生命。 |
| `poison_cloud` | 毒雾 | 2 | 技能 | 单个敌人 | 施加 8 层中毒。 |
| `quick_step` | 疾行 | 0 | 技能 | 自身 | 抽 2 张牌。 |

## CardLibrary

`CardLibrary` 提供创建卡牌、查询牌库和取得战后奖励候选的入口。[CardLibrary 源码](../Classes/data/CardLibrary.h#L16)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [create](../Classes/data/CardLibrary.cpp#L15) | `const std::string& id` | `std::shared_ptr<Card>` | 委托 `CardFactory` 创建卡牌，未知 ID 返回 `nullptr`。 |
| [startingDeck](../Classes/data/CardLibrary.cpp#L19) | `CharacterId character` | `std::vector<std::string>` | 读取角色的初始牌组 ID，允许重复。 |
| [rewardChoices](../Classes/data/CardLibrary.cpp#L29) | `Rng& rng`、`CharacterId character`、`int count` | `std::vector<std::string>` | 洗乱奖励池后截取候选 ID，数量限制在 0 到池大小之间。 |
| [rewardPool](../Classes/data/CardLibrary.cpp#L23) | `CharacterId character` | `std::vector<std::string>` | 返回当前角色共用的战后奖励池 ID。 |
| [allCardIds](../Classes/data/CardLibrary.cpp#L45) | 无 | `std::vector<std::string>` | 返回工厂里登记的全部牌种 ID。 |

```cpp
class CardLibrary {
public:
    // 按 ID 创建一张卡牌。ID 未登记时返回 nullptr。
    static std::shared_ptr<Card> create(const std::string& id);

    // 返回角色的初始牌组 ID 列表。重复 ID 表示同一种牌有多张。
    static std::vector<std::string> startingDeck(CharacterId character);

    // 使用并推进 rng，从奖励池抽取候选 ID。
    // 负数 count 返回空列表，超出池大小时取满整个池。
    static std::vector<std::string> rewardChoices(Rng& rng, CharacterId character, int count);

    // 返回可作为战后奖励的卡牌 ID。当前角色共用同一奖励池。
    static std::vector<std::string> rewardPool(CharacterId character);

    // 返回工厂中登记的全部牌种 ID，包括初始牌和奖励牌。
    static std::vector<std::string> allCardIds();
};
```

### 工厂和卡牌库的分工

- **`CardFactory` 定义每种牌并负责创建。** 比如 `defend` 在工厂里定义为 1 费、自身目标、获得 5 点护盾的技能牌。[防御的定义](../Classes/core/CardFactory.cpp#L35)
- **`CardLibrary` 组织冒险流程怎么取牌。** 初始牌组从角色定义读取，战后候选从奖励池抽取。它的 `create()` 和 `allCardIds()` 转交工厂，整个项目共用同一批卡牌定义。[牌库实现](../Classes/data/CardLibrary.cpp#L15)

## 对外使用

- 守灯人的初始牌组里有 `defend`。开战时，`BattleBuilder` 读取这个 ID 并调用 `CardLibrary::create("defend")`，牌库转给 `createCard("defend")`，工厂再用 `makeCard()` 组装出本场可用的「防御」。[角色配置](../Classes/data/CharacterLibrary.cpp#L17) · [战斗组装](../Classes/run/BattleBuilder.cpp#L24)
- 界面通过 `Card` 读取名称、费用、类型和说明。出牌请求交给 `BattleEngine::playCard(int handIndex, const std::string& targetId)`。引擎负责校验、扣费、调用 `Card::play()` 和弃牌，并返回 `CommandResult`。[出牌入口](../Classes/core/BattleEngine.cpp#L64)
