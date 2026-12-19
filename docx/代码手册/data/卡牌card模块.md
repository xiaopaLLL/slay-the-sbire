# 卡牌模块

[data 入门](README.md) · [手册目录](../README.md#按模块找文档)

**先看一张牌怎样工作，再看具体牌怎样组合效果。** [Card](#card) 负责读取定义和执行牌效，[工厂](#cardfactory) 决定每种牌的内容，[牌库](#cardlibrary) 管理初始牌组和奖励候选。查某张牌可以直接到[具体卡牌](#具体卡牌)。

```mermaid
flowchart TD
    F["createCard(id)"] -->|"makeCard() 组装"| D["CardDef · 一张牌的定义"]
    C["Card"] -->|"持有"| D
    D --> A["费用、类型与目标"]
    D --> L["有序效果列表"]
    A -->|"读取属性"| E["引擎校验出牌"]
    L -->|"description()"| T["逐项拼接说明"]
    L -->|"play()"| P["依次调用 apply()"]
    P --> S["BattleState · 本场战况"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class F,C,E,P engine
    class D,S state
    class L pending
    class A,T detail
```

卡牌说明与实际结算共用同一份效果列表。`description()` 让每项效果描述自己，`play()` 让每项效果按相同顺序执行。`canPlay()` 只检查能量，完整校验见[引擎的出牌入口](../core/battle-engine.md#出牌和结束回合如何受理)。

## CardDef

`CardDef` 保存一张卡牌的数据。`CardFactory` 按 ID 组装定义，例如「防御」是 1 费技能牌，效果是加 5 点护盾。[CardDef 源码](../../../Classes/core/Card.h#L14) · [卡牌工厂](../../../Classes/core/CardFactory.cpp#L41)

| 字段 | 类型 | 用途 |
| --- | --- | --- |
| `id` | `std::string` | 牌库和整局牌组使用的牌种 ID。 |
| `name` | `std::string` | 卡牌的显示名称。 |
| `cost` | `int` | 打出时消耗的能量。 |
| `type` | `CardType` | 攻击、技能或能力等类型。 |
| `target` | `TargetType` | 自身、敌人等目标类型。 |
| `effects` | `std::vector<std::shared_ptr<Effect>>` | 按结算顺序保存的效果列表。 |
| `imagePath` | `std::string` | 插画相对路径，例如 `images/cards/defend.png`。 |
| `soundPath` | `std::string` | 出牌音效相对路径，例如 `audio/cards/defend.mp3`。 |

```cpp
struct CardDef {
    std::string id;  // 牌库和整局牌组使用的 ID
    std::string name;  // 界面显示名
    int cost = 0;  // 打出时消耗的能量
    CardType type = CardType::Attack;  // 卡牌类型，例如攻击或技能
    TargetType target = TargetType::Enemy;  // 目标类型，例如自身或敌人
    std::vector<std::shared_ptr<Effect>> effects;  // 按列表顺序执行
    std::string imagePath;  // 相对资源包根目录
    std::string soundPath;
};
```

## Card

`Card` 持有一份 `CardDef`，提供属性读取和效果执行接口。[Card 源码](../../../Classes/core/Card.h#L26)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `Card(def)` | `CardDef def` | 构造 `Card` 对象 | 保存传入的卡牌定义。 |
| `id()`、`name()` | 无 | `const std::string&` | 分别读取卡牌的 ID 和显示名。 |
| `cost()` | 无 | `int` | 读取能量费用。 |
| `type()` | 无 | `CardType` | 读取卡牌类型。 |
| `target()` | 无 | `TargetType` | 读取目标类型。 |
| `effects()` | 无 | `const std::vector<std::shared_ptr<Effect>>&` | 读取按结算顺序排列的效果列表。 |
| [imagePath()](../../../Classes/core/Card.h#L49)、[soundPath()](../../../Classes/core/Card.h#L53) | 无 | `const std::string&` | 读取定义中的相对路径。 |
| [hasImage()](../../../Classes/core/Card.h#L56)、[hasSound()](../../../Classes/core/Card.h#L59) | 无 | `bool` | 仅检查对应路径字符串是否非空，文件存在性由资源服务检查。 |
| [hasEffect](../../../Classes/core/Card.cpp#L20) | `EffectKind kind` | `bool` | 判断牌上是否有指定类型的效果。 |
| [canPlay](../../../Classes/core/Card.cpp#L30) | `const BattleState& state` | `bool` | 仅检查能量是否足够。 |
| [play](../../../Classes/core/Card.cpp#L35) | `BattleState& state`、`const std::string& sourceId`、`const std::string& targetId` | `void` | 依次调用每个效果的 `apply()` 更新战斗状态。 |
| [description](../../../Classes/core/Card.cpp#L45) | 无 | `std::string` | 按顺序拼接各个效果的说明。 |
| [typeName](../../../Classes/core/Card.cpp#L57) | 无 | `std::string` | 返回卡牌类型的显示文字。 |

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

    const std::string& imagePath() const {
        return def_.imagePath;
    }
    const std::string& soundPath() const {
        return def_.soundPath;
    }
    bool hasImage() const {
        return !def_.imagePath.empty();
    }
    bool hasSound() const {
        return !def_.soundPath.empty();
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

`createCard()` 根据 ID 选出卡牌。`CardFactory.cpp` 内部的 `makeCard()` 把 ID、名称、费用、类型、目标和效果列表装入 `CardDef`，再用它构造 `Card`。[公开接口](../../../Classes/core/CardFactory.h#L14) · [对象组装](../../../Classes/core/CardFactory.cpp#L23)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [createCard](../../../Classes/core/CardFactory.cpp#L41) | `const std::string& id` | `std::shared_ptr<Card>` | 按 ID 创建卡牌，未知 ID 返回 `nullptr`。 |
| [isKnownCard](../../../Classes/core/CardFactory.cpp#L149) | `const std::string& id` | `bool` | 通过 `createCard()` 的返回值判断 ID 是否有效。 |
| [allCardIds](../../../Classes/core/CardFactory.cpp#L154) | 无 | `std::vector<std::string>` | 返回工厂维护的全部牌种 ID。 |
| [defaultCardImagePath](../../../Classes/core/CardFactory.cpp#L164) | `const std::string& id` | `std::string` | 非空 ID 生成 `images/cards/<id>.png`，空 ID 返回空串。 |
| [defaultCardSoundPath](../../../Classes/core/CardFactory.cpp#L171) | `const std::string& id` | `std::string` | 非空 ID 生成 `audio/cards/<id>.mp3`，空 ID 返回空串。 |

### 插画和音效在哪里加载

工厂内部的 `makeCard()` 为缺省的路径填入默认值，显式传入的非空路径优先。直接用 `Card(def)` 构造时原样保存定义，不会自动补路径。[工厂赋值](../../../Classes/core/CardFactory.cpp#L33) · [构造函数](../../../Classes/core/Card.cpp#L17)

- [CardWidget](../../../Classes/ui/CardWidget.cpp#L138) 创建时调用资源服务查找插画。找不到或创建精灵失败时，在插画区显示卡牌类型。
- [BattleScene::resolveCard](../../../Classes/scenes/BattleScene.cpp#L165) 在单步结果确认已结算且带有卡牌后才调用 [AudioService::playCardSfx](../../../Classes/services/AudioService.cpp#L471)。排队后因战斗结束而取消的牌不会播放出牌音效。
- [ResourcePackManager](../../../Classes/services/ResourcePackManager.cpp#L183) 先查当前包，再查默认包，最后尝试直接按相对路径查找。包内允许替换扩展名。专属音效找不到时还会查卡牌类型的通用音效。[路径测试](../../../tests/test_battle.cpp#L535) 验证路径字符串，实际文件和播放效果要另外检查。

### 具体卡牌

[`createCard`](../../../Classes/core/CardFactory.cpp#L41) 直接构建 25 种牌。[cards.json](../../../Resources/config/cards.json) 是示例文件。下表的“初始”列表示对应角色开局持有的张数，“奖励”列表示该角色战后能否抽到这项候选。两套奖励池交集为空。表中伤害是加力量、扣护盾之前的基础值，箭头表示同一张牌内的执行顺序。

#### 守灯人

| 名称与 ID | 费用 | 类型与目标 | 效果 | 初始 | 奖励 |
| --- | --- | --- | --- | --- | --- |
| 斩击 `strike` | 1 | 攻击 · 单敌 | 伤害 6 | 4 | 否 |
| 防御 `defend` | 1 | 技能 · 自身 | 加盾 5 | 3 | 否 |
| 余烬打击 `ember_strike` | 1 | 攻击 · 单敌 | 伤害 8 | 1 | 是 |
| 灯焰 `ember_veil` | 1 | 技能 · 自身 | 加盾 6 → 治疗 2 | 1 | 是 |
| 盾击 `shield_bash` | 1 | 攻击 · 单敌 | 伤害 5 → 加盾 4 | 1 | 是 |
| 铁壁 `iron_wall` | 2 | 技能 · 自身 | 加盾 12 | — | 是 |
| 重击 `heavy_strike` | 2 | 攻击 · 单敌 | 伤害 14 | — | 是 |
| 包扎 `bandage` | 1 | 技能 · 自身 | 加盾 4 → 治疗 4 | — | 是 |
| 锻护 `forge_guard` | 1 | 技能 · 自身 | 加盾 5 → 抽 1 张 | — | 是 |
| 灯焰迸发 `lantern_flare` | 2 | 攻击 · 单敌 | 伤害 10 → 抽 1 张 | — | 是 |
| 最后灯火 `last_light` | 2 | 攻击 · 单敌 | 伤害 8 → 加盾 8 | — | 是 |
| 复燃 `rekindle` | 1 | 技能 · 自身 | 治疗 5 → 抽 1 张 | — | 是 |
| 灰烬壁垒 `ash_barrier` | 2 | 技能 · 自身 | 加盾 10 → 治疗 3 | — | 是 |

#### 灰烬舞者

| 名称与 ID | 费用 | 类型与目标 | 效果 | 初始 | 奖励 |
| --- | --- | --- | --- | --- | --- |
| 星火 `spark` | 0 | 攻击 · 单敌 | 伤害 3 | 4 | 是 |
| 虚步 `feint` | 0 | 技能 · 自身 | 加盾 2 | 3 | 是 |
| 连斩 `flurry` | 1 | 攻击 · 单敌 | 伤害 3 ×3 | 1 | 是 |
| 疾行 `quick_step` | 0 | 技能 · 自身 | 抽 2 张 | 1 | 是 |
| 舞步 `dance_step` | 0 | 攻击 · 单敌 | 伤害 2 → 抽 1 张 | 1 | 是 |
| 双斩 `twin_strike` | 1 | 攻击 · 单敌 | 伤害 4 ×2 | — | 是 |
| 毒刃 `venom_blade` | 1 | 攻击 · 单敌 | 伤害 3 → 施毒 3 | — | 是 |
| 剧毒 `poison` | 1 | 技能 · 单敌 | 施毒 5 | — | 是 |
| 引爆 `detonate` | 1 | 技能 · 单敌 | 消耗最多 3 层毒，每层造成 4 点可抵挡伤害 | — | 是 |
| 毒雾 `poison_cloud` | 2 | 技能 · 单敌 | 施毒 8 | — | 是 |
| 返场 `encore` | 1 | 技能 · 自身 | 抽 1 张 → 加盾 3 | — | 是 |
| 终舞 `finisher` | 2 | 攻击 · 单敌 | 伤害 5 → 伤害 5 → 抽 1 张 | — | 是 |

拿「盾击」举例，选敌只决定第一项伤害落到哪里。第二项 `BlockEffect` 用 `sourceId` 给自己加盾。「连斩」的三段来自三个 `DamageEffect`，各段分开处理力量、护盾和存活检查。参见[效果循环](../core/效果effect.md#effect)。

## CardLibrary

`CardLibrary` 提供创建卡牌、查询牌库和取得战后奖励候选的入口。[CardLibrary 源码](../../../Classes/data/CardLibrary.h#L16)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [create](../../../Classes/data/CardLibrary.cpp#L23) | `const std::string& id` | `std::shared_ptr<Card>` | 委托 `CardFactory` 创建卡牌，未知 ID 返回 `nullptr`。 |
| [startingDeck](../../../Classes/data/CardLibrary.cpp#L28) | `CharacterId character` | `std::vector<std::string>` | 读取角色的初始牌组 ID，允许重复。 |
| [rewardChoices](../../../Classes/data/CardLibrary.cpp#L45) | `Rng& rng`、`CharacterId character`、`int count` | `std::vector<std::string>` | 洗乱奖励池后截取候选 ID，数量限制在 0 到池大小之间。 |
| [rewardPool](../../../Classes/data/CardLibrary.cpp#L33) | `CharacterId character` | `std::vector<std::string>` | 返回指定角色的战后奖励池 ID。 |
| [allCardIds](../../../Classes/data/CardLibrary.cpp#L61) | 无 | `std::vector<std::string>` | 返回工厂里登记的全部牌种 ID。 |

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

    // 返回可作为战后奖励的卡牌 ID。按角色分别取池。
    static std::vector<std::string> rewardPool(CharacterId character);

    // 返回工厂中登记的全部牌种 ID，包括初始牌和奖励牌。
    static std::vector<std::string> allCardIds();
};
```

### 三选一为什么不会重复

`rewardChoices` 复制当前角色的池，先 `std::shuffle` 再截断到 `[0, pool.size()]` 范围内的数量。当前两个池内部都没有重复 ID，因而同一屏不会出现两张同种牌。不同战斗可以再抽到同一 ID。`RunState::addCard` 只查能否造牌，允许牌组有重复项。只有 [`GameSession::claimCard`](../run/game-session.md) 同时检查阶段和本轮候选。

### 工厂和卡牌库的分工

- **`CardFactory` 定义每种牌并负责创建。** 比如 `defend` 在工厂里定义为 1 费、自身目标、获得 5 点护盾的技能牌。[防御的定义](../../../Classes/core/CardFactory.cpp#L46)
- **`CardLibrary` 组织冒险流程怎么取牌。** 初始牌组从角色定义读取，战后候选从奖励池抽取。它的 `create()` 和 `allCardIds()` 转交工厂，整个项目共用同一批卡牌定义。[牌库实现](../../../Classes/data/CardLibrary.cpp#L23)

## 对外使用

- 守灯人的初始牌组里有 `defend`。开战时，`BattleBuilder` 读取这个 ID 并调用 `CardLibrary::create("defend")`，牌库转给 `createCard("defend")`，工厂再用 `makeCard()` 组装出本场可用的「防御」。[角色配置](../../../Classes/data/CharacterLibrary.cpp#L27) · [战斗组装](../../../Classes/run/BattleBuilder.cpp#L33)
- **提交出牌。** [BattleEngine::playCard](../../../Classes/core/BattleEngine.cpp#L69) 校验后移出手牌、扣费并入队。`CommandResult::ok` 只表示请求受理，此刻「防御」还没加盾。
- **结算牌效。** [resolveNextCard](../../../Classes/core/BattleEngine.cpp#L119) 取出队首，必要时重选敌人，调用 `Card::play()`，触发出牌遗物，再弃牌。图形版在飞入动画的完成回调中推进，控制台用 `flushPlayQueue()` 连续推进。详见[出牌队列](../core/card-play-queue.md)和[防御示例](../run/game-session.md#一张防御如何改变战况)。
