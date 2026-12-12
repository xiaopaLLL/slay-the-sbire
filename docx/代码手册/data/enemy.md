# Enemy 模块

[data 入门](README.md) · [手册目录](../README.md#按模块找文档)

`Enemy` 是战斗中一个敌人的基类。它从 `Actor` 继承实例 ID、生命、护盾和状态，并额外保存**敌人名称、下一步意图、当前行动序号**。`Intent` 是一份行动计划，记录攻击、防御等动作类型和对应数值。具体敌人在 `EnemyLibrary.cpp` 里选择意图，`BattleEngine` 到敌方阶段才执行它。[Enemy.h](../../../Classes/core/Enemy.h#L15) · [Intent 定义](../../../Classes/core/BattleTypes.h#L71) · [敌人创建入口](../../../Classes/data/EnemyLibrary.cpp#L133)

**刷新可以重复发生，行动序号只在执行后前进。** 沿着下面的短回路看同一只存活的敌人，再到[三种敌人的行动规则](#三种敌人的行动规则)看每个派生类怎样选招。

```mermaid
flowchart TD
    A(["开战或新一轮"]) --> P["planIntent() · 规划"]
    P --> I["保存 Intent"]
    I -->|"玩家又结算一张牌"| P
    I -->|"轮到该敌人行动"| E["引擎执行已存意图"]
    E --> N["advanceIntent() · 序号加一"]
    N -->|"存活且战斗继续"| A

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class P,E engine
    class I,N state
    class A detail
```

## Enemy 源码

通用函数的实现直接写在 `Enemy.h` 的类定义里。`planIntent()` 是纯虚函数，三种敌人各自在 `EnemyLibrary.cpp` 里实现自己的规则。[Enemy 基类](../../../Classes/core/Enemy.h#L15) · [具体敌人](../../../Classes/data/EnemyLibrary.cpp#L21)

```cpp
class Enemy : public Actor {
public:
    // id 是这场战斗里的实例 ID，例如 enemy_0。currentHp 默认交给 Actor 按满血初始化。
    Enemy(std::string id, std::string name, int maxHp, int currentHp = -1)
        : Actor(std::move(id), maxHp, currentHp), name_(std::move(name)) {}

    const std::string& name() const {
        return name_;
    }
    const Intent& intent() const {
        return intent_;  // 界面读它来展示，引擎读它来执行。
    }

    // 具体敌人只读战况，重新计算并保存下一次行动。刷新时保留当前序号。
    virtual void planIntent(const BattleState& state) = 0;

    // 引擎执行完这名敌人的动作后，才把序号加 1。
    void advanceIntent() {
        ++intentIndex_;
    }
    int intentIndex() const {
        return intentIndex_;
    }

protected:
    // 供派生类保存本次计划的动作和数值。
    void setIntent(Intent intent) {
        intent_ = std::move(intent);
    }

    std::string name_;
    Intent intent_;         // 当前保存的下一步行动，初始类型是 Unknown。
    int intentIndex_ = 0;   // 每个敌人从 0 开始，分别记录自己的行动序号。
};
```

## Enemy 接口

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| `Enemy` | `std::string id`、`std::string name`、`int maxHp`、`int currentHp = -1` | 构造函数无返回类型 | 供派生类初始化 `Actor` 和敌人的名称。 |
| `name() const` | 无 | `const std::string&` | 读取敌人显示名。 |
| `intent() const` | 无 | `const Intent&` | 读取当前保存的行动计划。 |
| `planIntent()` | `const BattleState& state` | `void` | 派生类根据行动序号和战况计算意图，经 `setIntent()` 保存。 |
| `advanceIntent()` | 无 | `void` | 在本次行动执行后，把该敌人的序号加 1。 |
| `intentIndex() const` | 无 | `int` | 读取当前行动序号，供派生类定位循环中的一步。 |
| `setIntent()`（`protected`） | `Intent intent` | `void` | 供派生类替换当前保存的意图。 |

## EnemyLibrary 接口

敌人库负责按模板创建敌人，也提供模板 ID 和名称的查询。`enemyName()` 和 `isKnownEnemy()` 的 `id` 都指模板 ID。[EnemyLibrary.h](../../../Classes/data/EnemyLibrary.h#L13)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [createEnemy](../../../Classes/data/EnemyLibrary.cpp#L133) | `const std::string& templateId`、`const std::string& actorId`、`int hpBonus = 0`、`int strengthBonus = 0` | `std::unique_ptr<Enemy>` | 按模板创建具体敌人，用 `actorId` 标记实例。`hpBonus` 加到基础最大生命，正数 `strengthBonus` 加到初始力量。未知模板返回 `nullptr`。 |
| [normalEnemyIds](../../../Classes/data/EnemyLibrary.cpp#L148) | 无 | `std::vector<std::string>` | 返回普通敌人的模板 ID 列表，当前依次是 `ash_wolf`、`corrupt_vine`。 |
| [enemyName](../../../Classes/data/EnemyLibrary.cpp#L153) | `const std::string& id` | `std::string` | 按模板 ID 查询显示名，未知 ID 返回「未知敌人」。 |
| [isKnownEnemy](../../../Classes/data/EnemyLibrary.cpp#L166) | `const std::string& id` | `bool` | 检查模板 ID 是否已登记。两种普通敌人和首领的模板 ID 都会返回 `true`。 |

### `templateId` 和 `actorId`

- **`templateId` 决定创建哪一种敌人。** `ash_wolf` 对应灰烬狼，决定构造哪一个 C++ 类，以及它用哪套行动规则。[按模板选择类型](../../../Classes/data/EnemyLibrary.cpp#L133)
- **`actorId` 决定在本场战斗里找到哪一只。** `BattleBuilder` 按遭遇里的位置编号为 `enemy_0`、`enemy_1`。这个 ID 存在敌人的 `Actor` 基类里，`BattleState::enemy()` 用它定位出牌目标。灰烬狼排在第一个就是 `enemy_0`，排在第二个就是 `enemy_1`，两次创建都用 `ash_wolf`。[实例编号](../../../Classes/run/BattleBuilder.cpp#L42) · [保存实例 ID](../../../Classes/core/Actor.cpp#L16) · [查找战斗目标](../../../Classes/core/BattleState.cpp#L34)

### 灰烬狼是怎么创建出来的

1. **遭遇先记录生成参数。** 假设普通战的第一个 `EnemySpawn` 是灰烬狼。它的 `id` 是 `ash_wolf`，`hpBonus` 是 `-8`，`strengthBonus` 是 `0`。[EnemySpawn](../../../Classes/run/Encounter.h#L13) · [普通战生成参数](../../../Classes/run/Encounter.cpp#L36)
2. **组装战斗时创建对象。** `makeBattleSetup()` 根据位置生成 `enemy_0`，调用 `createEnemy("ash_wolf", "enemy_0", -8, 0)`。敌人库构造 `AshWolf`，初始最大生命和当前生命都是 `44 - 8 = 36`，再通过 `std::unique_ptr<Enemy>` 返回这个对象。创建成功后，它被移入 `BattleSetup::enemies`。[组装敌人](../../../Classes/run/BattleBuilder.cpp#L42) · [灰烬狼构造函数](../../../Classes/data/EnemyLibrary.cpp#L23)
3. **开战后交给 State 持有。** `BattleEngine::start()` 把 `BattleSetup::enemies` 移入 `BattleState`。Engine 第一次调用这只敌人的 `planIntent()` 时，实际执行 `AshWolf` 的版本，生成开局意图。[创建 BattleState](../../../Classes/core/BattleEngine.cpp#L32) · [刷新敌人意图](../../../Classes/core/BattleEngine.cpp#L346)

## 三种敌人的行动规则

`Enemy` 继承 `Actor`。下图从共同的基类往下读，每条分支都是一个具体类对 `planIntent()` 的实现。橙色节点标出它会额外检查的条件。

```mermaid
flowchart TD
    B["Enemy · planIntent()"] --> W["AshWolf · 灰烬狼"]
    B --> V["CorruptVine · 腐化藤蔓"]
    B --> K["EmberKnight · 余烬骑士"]
    W -->|"三步循环"| P["玩家护盾达到 6"]
    V -->|"三步循环"| Q["半血及以下且轮到喷毒"]
    K -->|"四步循环"| R["半血及以下且轮到重斩"]
    P -->|"满足时换成破甲"| I["setIntent()"]
    Q -->|"满足时换成再生"| I
    R -->|"满足时换成烈焰斩"| I

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    class B,W,V,K engine
    class I state
    class P,Q,R pending
```

条件未满足时也会调用 `setIntent()`，保存该步原有的动作。

**目前的意图由固定循环和战况条件决定。** 三步循环用 `intentIndex() % 3`，四步循环用 `intentIndex() % 4`。即使从 0 开始的序号一直增长，取余结果也会回到循环开头。普通和精英遭遇中的随机发生在战斗组装前，用来决定灰烬狼和腐化藤蔓谁排在前面。首领遭遇固定为余烬骑士。[意图规则](../../../Classes/data/EnemyLibrary.cpp#L30) · [遭遇生成](../../../Classes/run/Encounter.cpp#L20)

| 敌人 | 模板 ID | 基础行动循环 | 变招条件和效果 |
| --- | --- | --- | --- |
| 灰烬狼 | `ash_wolf` | 撕咬（攻击 7）→ 撕咬（攻击 7）→ 蜷缩（护盾 +6） | 玩家护盾 ≥ 6 时，当前一步改成破甲（攻击 9）。原本轮到蜷缩时也会替换。 |
| 腐化藤蔓 | `corrupt_vine` | 喷毒（玩家中毒 +3 层）→ 鞭打（攻击 6）→ 鞭打（攻击 6） | 自身生命 ≤ 50% 且轮到喷毒时，改成再生（回复 8 生命、护盾 +4）。 |
| 余烬骑士 | `ember_knight` | 重斩（攻击 12）→ 战意（力量 +3）→ 重斩（攻击 12）→ 举盾（护盾 +10） | 自身生命 ≤ 50% 时，两次重斩改成烈焰斩（攻击 16）。战意和举盾照常。 |

表中攻击是基础伤害。引擎执行攻击时加上敌人当前的力量，再由 `Actor::takeDamage()` 处理护盾和生命。灰烬狼的「破甲」也会被护盾抵扣。[攻击结算](../../../Classes/core/BattleEngine.cpp#L290) · [护盾吸收](../../../Classes/core/Actor.cpp#L23)

## 什么时候刷新，什么时候执行

1. **刷新意图。** 开战时，在开战遗物之后、首次抽牌前刷新。玩家每张牌结算完，处理完出牌遗物和弃牌后刷新。进入下一轮时，玩家护盾、能量和抽牌处理完后再刷新。每次都是 Engine 调用存活敌人的 `planIntent()`，在当前序号上重新选动作。[开战刷新](../../../Classes/core/BattleEngine.cpp#L45) · [出牌后刷新](../../../Classes/core/BattleEngine.cpp#L158) · [下一轮刷新](../../../Classes/core/BattleEngine.cpp#L286)
2. **执行意图。** Engine 处理完玩家回合的收尾后，按战场列表顺序让存活敌人行动。每名敌人先清掉上一轮留下的护盾，Engine 再读它之前保存的 `intent()` 并执行，最后调用 `advanceIntent()`。新的意图等进入下一轮时再规划。[敌方行动](../../../Classes/core/BattleEngine.cpp#L245) · [推进序号](../../../Classes/core/BattleEngine.cpp#L342) · [战斗阶段规则](../core/battle-engine.md)

变招测试中玩家**没有装备余烬灯**，开局护盾为 0。第一张防御结算后护盾为 5，灰烬狼仍准备攻击 7。第二张结算后护盾达到 10，意图改为攻击 9 的「破甲」。正常守灯人开局已有 5 点护盾，第一张防御就能触发变招。刷新意图沿用当前行动序号，直到灰烬狼真正行动才前进一步。[灰烬狼变招测试](../../../tests/test_battle.cpp#L159)
