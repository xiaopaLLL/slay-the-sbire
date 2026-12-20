# 遗物模块

[data 入门](README.md) · [手册目录](../README.md#按模块找文档)

遗物可以在两个时机改变数值。获得时由 `RunState` 处理整局加成，开战后由引擎分发战斗事件。先看[回调如何选择](#引擎如何选择回调)，再对照[五个派生类](#具体遗物)。

```mermaid
flowchart TD
    A(["获得遗物"]) --> R["RunState · addRelic()"]
    R -->|"合法且未持有"| I["保存遗物 ID"]
    I -->|"获得时"| H["查询并应用生命加成"]
    I -->|"每次开战"| F["createRelic()"]
    F --> S["BattleState · 本场遗物"]
    E["引擎发出战斗事件"] --> T["triggerRelics()"]
    S -->|"按获得顺序遍历"| T
    T --> C["调用对应的虚函数"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class R,F,E,T,C engine
    class I,H,S state
    class A detail
```

## Relic

`Relic` 是遗物的基类。具体遗物提供 ID、名称、说明及触发类型，并重写需要的回调。战斗引擎在对应时机按遗物获得顺序调用回调。[Relic.h](../../../Classes/core/Relic.h#L15) · [回调分发](../../../Classes/core/BattleEngine.cpp#L416)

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
    virtual void onBattleStart(BattleState& /*state*/, BattlePlayer& /*owner*/) {}

    // 卡牌效果结算后、该牌进入弃牌堆前调用。
    // card 是打出的牌，targetId 是本次结算传入的目标 ID，可以为空。
    virtual void onCardPlayed(BattleState& /*state*/, BattlePlayer& /*owner*/,
                              const Card& /*card*/,
                              const std::string& /*targetId*/) {}

    // 玩家结束回合时调用，在弃置手牌之后、结算玩家中毒之前。
    virtual void onTurnEnd(BattleState& /*state*/, BattlePlayer& /*owner*/) {}
};
```

## 引擎如何选择回调

[BattleEngine::triggerRelics](../../../Classes/core/BattleEngine.cpp#L416) 按获得顺序遍历持有者的遗物。回调通过 `BattlePlayer& owner` 读写本人状态，甲的发条心脏只给甲抽牌。引擎用传入的事件选择同名回调。它没有调用 `relic->trigger()` 做筛选。新增战斗遗物时要重写对应的虚函数，只改 `trigger()` 的返回值不会让效果生效。获得时立即生效的「灰烬护符」由 `RunState::addRelic()` 单独处理。

## 具体遗物

下图第一层是 `Relic` 的五个直接派生类。沿着每个类往下看，能找到触发时机和最终修改的状态。灰烬护符的加成由整局进度单独处理。

```mermaid
flowchart TD
    R["Relic"] --> A["EmberLamp"]
    R --> B["PoisonVial"]
    R --> C["ClockworkHeart"]
    R --> D["AshCharm"]
    R --> Bell["CinderBell"]
    Bell -->|"开战"| Power["余烬铃 · 加力量"]
    Power --> S
    A -->|"开战"| L["余烬灯 · 加盾"]
    B -->|"技能牌结算后"| V["毒瓶 · 施毒"]
    C -->|"回合收尾"| H["发条心脏 · 抽牌"]
    D -->|"获得时"| M["灰烬护符 · 提升生命"]
    L --> S["BattleState"]
    V --> S
    H --> S
    M --> U["RunState"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class R,A,B,C,D,Bell engine
    class S,U state
    class M pending
    class L,V,H,Power detail
```

### EmberLamp（余烬灯）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `id()` | 无 | `std::string` | 返回 `ember_lamp`，也是守灯人配置的初始遗物 ID。 |
| `name()` | 无 | `std::string` | 返回「余烬灯」。 |
| `description()` | 无 | `std::string` | 返回「战斗开始时获得 5 点护盾。」 |
| `trigger()` | 无 | `RelicTrigger` | 返回 `RelicTrigger::BattleStart`。 |
| [onBattleStart](../../../Classes/data/RelicLibrary.cpp#L36) | `BattleState& state` | `void` | 开战时给玩家加 5 点护盾并记录日志。这 5 点护盾在玩家首回合开始时完整保留。 |

### CinderBell（余烬铃）

[`CinderBell`](../../../Classes/data/RelicLibrary.cpp#L116) 的 ID 是 `cinder_bell`，灰烬舞者初始持有。`trigger()` 为 `BattleStart`，`onBattleStart` 给玩家加 1 层力量。每段 `DamageEffect` 都读取来源力量。引爆与连击直接调用 `takeDamage`，不享受这层加成。

### PoisonVial（毒瓶）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `id()` | 无 | `std::string` | 返回 `poison_vial`。 |
| `name()` | 无 | `std::string` | 返回「毒瓶」。 |
| `description()` | 无 | `std::string` | 返回「每打出一张技能牌，对目标额外施加 1 层中毒。」 |
| `trigger()` | 无 | `RelicTrigger` | 返回 `RelicTrigger::CardPlayed`。 |
| [onCardPlayed](../../../Classes/data/RelicLibrary.cpp#L57) | `BattleState& state`、`const Card& card`、`const std::string& targetId` | `void` | 技能牌结算后施加 1 层中毒。目标无效、是玩家自身或已倒下时，改选第一名存活敌人。没有存活敌人时跳过。 |

「防御」按出牌者 ID 加盾，但毒瓶读取的是出牌时传入的目标。两端打自身牌时都传空目标，毒瓶会选择列表里第一名存活敌人。只有单体敌人牌才由入口提供目标。见[图形版和控制台的目标规则](../run/game-session.md#一张防御如何改变战况)。

### ClockworkHeart（发条心脏）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `id()` | 无 | `std::string` | 返回 `clockwork_heart`。 |
| `name()` | 无 | `std::string` | 返回「发条心脏」。 |
| `description()` | 无 | `std::string` | 返回「回合结束时抽 1 张牌。」 |
| `trigger()` | 无 | `RelicTrigger` | 返回 `RelicTrigger::TurnEnd`。 |
| [onTurnEnd](../../../Classes/data/RelicLibrary.cpp#L93) | `BattleState& state` | `void` | 玩家结束回合并弃置手牌后，尝试抽 1 张牌。抽到的牌留在手中，日志记录实际抽牌数。 |

### AshCharm（灰烬护符）

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `id()` | 无 | `std::string` | 返回 `ash_charm`。 |
| `name()` | 无 | `std::string` | 返回「灰烬护符」。 |
| `description()` | 无 | `std::string` | 返回「获得时：最大生命 +8。」 |
| `trigger()` | 无 | `RelicTrigger` | 返回 `RelicTrigger::Passive`。 |
| [relicMaxHpBonus](../../../Classes/data/RelicLibrary.cpp#L182) | `const std::string& id` | `int` | 遗物库对 `ash_charm` 返回 `8`。获得时由 `RunState::addRelic()` 应用加成，当前生命和最大生命各增加 8 点。[获得遗物](../../../Classes/run/RunState.cpp#L106) |

## RelicLibrary

遗物库提供创建遗物、查询 ID 和读取整局加成的函数。[RelicLibrary.h](../../../Classes/data/RelicLibrary.h#L12)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [createRelic](../../../Classes/data/RelicLibrary.cpp#L140) | `const std::string& id` | `std::unique_ptr<Relic>` | 按 ID 创建遗物对象，未知 ID 返回 `nullptr`。 |
| [allRelicIds](../../../Classes/data/RelicLibrary.cpp#L160) | 无 | `std::vector<std::string>` | 返回全部已登记的遗物 ID。 |
| [isKnownRelic](../../../Classes/data/RelicLibrary.cpp#L164) | `const std::string& id` | `bool` | 判断 ID 是否已登记。 |
| [relicName](../../../Classes/data/RelicLibrary.cpp#L174) | `const std::string& id` | `std::string` | 返回遗物的显示名，未知 ID 返回「未知遗物」。 |
| [relicMaxHpBonus](../../../Classes/data/RelicLibrary.cpp#L182) | `const std::string& id` | `int` | 查询获得遗物时增加的生命上限。「灰烬护符」返回 8，其余返回 0。 |

```cpp
std::unique_ptr<Relic> createRelic(const std::string& id);
std::vector<std::string> allRelicIds();
bool isKnownRelic(const std::string& id);
std::string relicName(const std::string& id);
int relicMaxHpBonus(const std::string& id);
```

## 对外使用

[`GameSession::prepareRelics`](../../../Classes/run/GameSession.cpp) 从全部五件中剔除已持有 ID 后洗牌。初始遗物没有专属限制，另一名角色仍可能获得它。精英胜利时即准备遗物，但要先选牌或跳过，才能调用 `claimRelic`。宝箱可以直接离开。

- `RunState` 保存整局拥有的遗物 ID，初始遗物来自 `CharacterDef::startingRelic`。开战时，`BattleBuilder` 用 `createRelic(id)` 为本场战斗创建遗物对象。[开局初始化](../../../Classes/run/RunState.cpp#L25) · [战斗组装](../../../Classes/run/BattleBuilder.cpp#L40)
