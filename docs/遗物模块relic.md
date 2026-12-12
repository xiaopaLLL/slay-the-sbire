# 遗物模块

## Relic

`Relic` 是遗物的基类。具体遗物提供 ID、名称、说明及触发类型，并重写需要的回调。战斗引擎在对应时机按遗物获得顺序调用回调。[Relic.h](../Classes/core/Relic.h#L14) · [回调分发](../Classes/core/BattleEngine.cpp#L350)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `~Relic()` | 无 | — | 虚析构函数，可通过基类指针销毁具体遗物。 |
| `id()` | 无 | `std::string` | 返回用于查找和保存的遗物 ID。 |
| `name()` | 无 | `std::string` | 返回遗物的显示名。 |
| `description()` | 无 | `std::string` | 返回遗物的效果说明。 |
| `trigger()` | 无 | `RelicTrigger` | 返回遗物标记的触发类型。 |
| `onBattleStart()` | `BattleState& state` | `void` | 开战回调，在首次抽牌前调用。 |
| `onCardPlayed()` | `BattleState& state`、`const Card& card`、`const std::string& targetId` | `void` | 出牌回调，在卡牌效果结算后、该牌进入弃牌堆前调用。 |
| `onTurnEnd()` | `BattleState& state` | `void` | 回合结束回调，在弃置手牌后、结算玩家中毒前调用。 |

```cpp
class Relic {
public:
    virtual ~Relic() = default;

    virtual std::string id() const = 0;  // 遗物 ID，用于遗物查询和整局记录
    virtual std::string name() const = 0;  // 显示名
    virtual std::string description() const = 0;  // 效果说明
    virtual RelicTrigger trigger() const = 0;  // 遗物标记的触发类型

    // 基类回调默认是空实现，参数名写在注释里供阅读，具体遗物按需重写。

    // 开战时调用，在敌人规划初始意图和玩家首次抽牌之前。
    virtual void onBattleStart(BattleState& /*state*/) {}

    // 卡牌效果结算后、该牌进入弃牌堆前调用。
    // card 是打出的牌，targetId 是本次结算传入的目标 ID，可以为空。
    virtual void onCardPlayed(BattleState& /*state*/, const Card& /*card*/,
                              const std::string& /*targetId*/) {}

    // 玩家结束回合时调用，在弃置手牌之后、结算玩家中毒之前。
    virtual void onTurnEnd(BattleState& /*state*/) {}
};
```

## 具体遗物

### EmberLamp（余烬灯）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `id()` | 无 | `std::string` | 返回 `ember_lamp`，也是守灯人配置的初始遗物 ID。 |
| `name()` | 无 | `std::string` | 返回「余烬灯」。 |
| `description()` | 无 | `std::string` | 返回「战斗开始时获得 5 点护盾。」 |
| `trigger()` | 无 | `RelicTrigger` | 返回 `RelicTrigger::BattleStart`。 |
| [onBattleStart](../Classes/data/RelicLibrary.cpp#L29) | `BattleState& state` | `void` | 开战时给玩家加 5 点护盾并记录日志。这 5 点护盾在玩家首回合开始时完整保留。 |

### PoisonVial（毒瓶）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `id()` | 无 | `std::string` | 返回 `poison_vial`。 |
| `name()` | 无 | `std::string` | 返回「毒瓶」。 |
| `description()` | 无 | `std::string` | 返回「每打出一张技能牌，对目标额外施加 1 层中毒。」 |
| `trigger()` | 无 | `RelicTrigger` | 返回 `RelicTrigger::CardPlayed`。 |
| [onCardPlayed](../Classes/data/RelicLibrary.cpp#L50) | `BattleState& state`、`const Card& card`、`const std::string& targetId` | `void` | 技能牌结算后施加 1 层中毒。目标无效、是玩家自身或已倒下时，改选第一名存活敌人。没有存活敌人时跳过。 |

### ClockworkHeart（发条心脏）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `id()` | 无 | `std::string` | 返回 `clockwork_heart`。 |
| `name()` | 无 | `std::string` | 返回「发条心脏」。 |
| `description()` | 无 | `std::string` | 返回「回合结束时抽 1 张牌。」 |
| `trigger()` | 无 | `RelicTrigger` | 返回 `RelicTrigger::TurnEnd`。 |
| [onTurnEnd](../Classes/data/RelicLibrary.cpp#L84) | `BattleState& state` | `void` | 玩家结束回合并弃置手牌后，尝试抽 1 张牌。抽到的牌留在手中，日志记录实际抽牌数。 |

### AshCharm（灰烬护符）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `id()` | 无 | `std::string` | 返回 `ash_charm`。 |
| `name()` | 无 | `std::string` | 返回「灰烬护符」。 |
| `description()` | 无 | `std::string` | 返回「获得时：最大生命 +8。」 |
| `trigger()` | 无 | `RelicTrigger` | 返回 `RelicTrigger::Passive`。 |
| [relicMaxHpBonus](../Classes/data/RelicLibrary.cpp#L144) | `const std::string& id` | `int` | 遗物库对 `ash_charm` 返回 `8`。获得时由 `RunState::addRelic()` 应用加成，当前生命和最大生命各增加 8 点。[获得遗物](../Classes/run/RunState.cpp#L51) |

## RelicLibrary

遗物库提供创建遗物、查询 ID 和读取整局加成的函数。[RelicLibrary.h](../Classes/data/RelicLibrary.h#L11)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [createRelic](../Classes/data/RelicLibrary.cpp#L108) | `const std::string& id` | `std::unique_ptr<Relic>` | 按 ID 创建遗物对象，未知 ID 返回 `nullptr`。 |
| [allRelicIds](../Classes/data/RelicLibrary.cpp#L124) | 无 | `std::vector<std::string>` | 返回全部已登记的遗物 ID。 |
| [isKnownRelic](../Classes/data/RelicLibrary.cpp#L128) | `const std::string& id` | `bool` | 判断 ID 是否已登记。 |
| [relicName](../Classes/data/RelicLibrary.cpp#L137) | `const std::string& id` | `std::string` | 返回遗物的显示名，未知 ID 返回「未知遗物」。 |
| [relicMaxHpBonus](../Classes/data/RelicLibrary.cpp#L144) | `const std::string& id` | `int` | 查询获得遗物时增加的生命上限。「灰烬护符」返回 8，其余返回 0。 |

```cpp
std::unique_ptr<Relic> createRelic(const std::string& id);
std::vector<std::string> allRelicIds();
bool isKnownRelic(const std::string& id);
std::string relicName(const std::string& id);
int relicMaxHpBonus(const std::string& id);
```

## 对外使用

- `RunState` 保存整局拥有的遗物 ID，初始遗物来自 `CharacterDef::startingRelic`。开战时，`BattleBuilder` 用 `createRelic(id)` 为本场战斗创建遗物对象。[开局初始化](../Classes/run/RunState.cpp#L17) · [战斗组装](../Classes/run/BattleBuilder.cpp#L37)
