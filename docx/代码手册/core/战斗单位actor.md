# Actor 模块

[core 入门](README.md) · [手册目录](../README.md#按模块找文档)

## Actor 是什么

`Actor` 是**本场战斗中的一个单位**的基础对象。它记录这个单位的实例 ID、当前生命、最大生命、护盾，以及中毒、力量等状态的层数。[Actor.h](../../../Classes/core/Actor.h#L12)

- **玩家**的战斗对象是 `BattlePlayer::actor`。单机实例 ID 是 `player`，合作模式用 `player_0` 和 `player_1`。每个座位的牌堆和能量由自己的 `BattlePlayer` 持有。[创建玩家](../../../Classes/core/BattleState.cpp#L29) · [战斗状态字段](../../../Classes/core/BattleState.h#L34)
- **敌人**用 `Enemy` 表示。`Enemy` 继承 `Actor`，因此有同样的生命、护盾和状态接口，并额外保存敌人名称和下一步意图。组装战斗时，敌人会得到 `enemy_0`、`enemy_1` 这样的实例 ID。[Enemy.h](../../../Classes/core/Enemy.h#L15) · [敌人组装](../../../Classes/run/BattleBuilder.cpp#L57)

`CharacterDef` 记录守灯人的开局配置，比如 70 点最大生命、初始牌组和初始遗物。`Actor` 记录开战后这个单位的实际状态。比如守灯人带着 48 点生命进入一场战斗，`BattleState` 就用整局进度里的当前生命 48 和最大生命构建玩家的 `Actor`。受击时由这个 `Actor` 结算护盾吸收和生命损失。[角色模块](../data/角色character模块.md) · [传入整局生命](../../../Classes/run/BattleBuilder.cpp#L28) · [构造战斗状态](../../../Classes/core/BattleState.cpp#L25)

### 玩家和敌人怎样共用一套接口

`BattleState` 保存一到两个 `BattlePlayer`，另存一组指向敌人的指针。`Enemy` 公开继承 `Actor`，因此找到敌人后也能通过 `Actor*` 使用同一套受伤、治疗和状态接口。

```mermaid
flowchart TD
    S["BattleState"] -->|"按座位保存"| P["BattlePlayer · actor"]
    S -->|"逐个持有"| E["enemies_ · Enemy 对象"]
    Q(["findActor(id)"]) -->|"匹配玩家 ID"| P
    Q -->|"否则按敌人 ID 查找"| E
    P --> A["Actor 指针"]
    E -->|"沿继承关系转换"| A
    A --> H["生命与护盾"]
    A --> T["状态层数"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class Q,A engine
    class S,H,T state
    class P,E detail
```

图中只画出查找成功的路径。两个位置都没找到时，`findActor()` 返回 `nullptr`。

## Actor 接口

需要作用于战斗单位的卡牌效果，通过 `BattleState::findActor()` 按 `player` 或 `enemy_0` 这样的实例 ID 找到出牌者或目标，再调用下面的接口。[按 ID 查找单位](../../../Classes/core/BattleState.cpp#L140) · [效果模块](效果effect.md)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [Actor](../../../Classes/core/Actor.cpp#L16) | `std::string id`、`int maxHp`、`int currentHp = -1` | 构造 `Actor` 对象 | `currentHp` 为负数时以满血开始，否则把初始生命限制在 0 到 `maxHp`。 |
| `~Actor()` | 无 | — | 虚析构函数，支持通过基类指针销毁派生对象。 |
| `id()` | 无 | `const std::string&` | 读取本场战斗中的实例 ID。 |
| `hp()`、`maxHp()`、`block()` | 无 | `int` | 分别读取当前生命、最大生命和护盾。 |
| `alive()` | 无 | `bool` | 当前生命大于 0 时返回 `true`。 |
| [takeDamage](../../../Classes/core/Actor.cpp#L23) | `int amount`、`bool ignoreBlock = false` | `int` | 普通伤害先消耗护盾，再扣生命。`ignoreBlock` 为 `true` 时直接扣生命。返回实际扣除的生命。 |
| [gainBlock](../../../Classes/core/Actor.cpp#L41) | `int amount` | `void` | 将正数护盾值累加到当前护盾。 |
| [setBlock](../../../Classes/core/Actor.cpp#L47) | `int block` | `void` | 设置护盾值，最低为 0。 |
| [clearBlock](../../../Classes/core/Actor.cpp#L52) | 无 | `void` | 把护盾清零。 |
| [heal](../../../Classes/core/Actor.cpp#L57) | `int amount` | `int` | 为存活单位恢复生命，最多回到最大生命。返回实际恢复量。 |
| [addStatus](../../../Classes/core/Actor.cpp#L67) | `StatusType type`、`int stacks` | `void` | 给指定状态增加正数层数。 |
| [status](../../../Classes/core/Actor.cpp#L75) | `StatusType type` | `int` | 读取指定状态的层数，缺少该状态时返回 0。 |
| [setStatus](../../../Classes/core/Actor.cpp#L80) | `StatusType type`、`int stacks` | `void` | 将指定状态设为给定层数。层数小于或等于 0 时移除该状态。 |
| [tickPoison](../../../Classes/core/Actor.cpp#L89) | 无 | `void` | 按当前中毒层数直接扣生命，再将中毒减少 1 层。 |
| [setHp](../../../Classes/core/Actor.cpp#L98)（`protected`） | `int hp` | `void` | 供内部或派生类直接设置生命，将值限制在 0 到最大生命。 |

```cpp
class Actor {
public:
    // 默认满血，也可以传入本局剩余的生命。
    Actor(std::string id, int maxHp, int currentHp = -1);

    virtual ~Actor() = default;

    const std::string& id() const {
        return id_;
    }
    int hp() const {
        return hp_;
    }
    int maxHp() const {
        return maxHp_;
    }
    int block() const {
        return block_;
    }
    bool alive() const {
        return hp_ > 0;
    }

    // 返回实际扣除的生命，ignoreBlock 用于中毒等直接扣血的情况。
    int takeDamage(int amount, bool ignoreBlock = false);
    void gainBlock(int amount);
    void setBlock(int block);
    void clearBlock();

    // 返回实际恢复的生命值。
    int heal(int amount);

    // 通过状态类型读写层数，例如中毒和力量。
    void addStatus(StatusType type, int stacks);
    int status(StatusType type) const;
    void setStatus(StatusType type, int stacks);

    // 先扣除中毒伤害，再减少一层中毒。
    void tickPoison();

protected:
    void setHp(int hp);

    std::string id_;  // 本场战斗中的实例标识
    int hp_ = 0;  // 当前生命
    int maxHp_ = 0;  // 生命上限
    int block_ = 0;  // 当前护盾
    std::unordered_map<StatusType, int> statuses_;  // 状态类型与层数的对应关系
};
```

## 受伤结算示例

`takeDamage()` 返回实际损失的生命。下图假设单位还活着、传入伤害为正，其他情况直接返回 0。

```mermaid
flowchart TD
    A["普通伤害或引爆"] -->|"ignoreBlock 为假"| B["先用护盾抵扣"]
    B -->|"剩余伤害"| H["扣除生命，最低到 0"]
    P["中毒发作"] -->|"ignoreBlock 为真"| H
    H --> R(["返回实际扣血量"])

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef pending fill:#fff3dc,stroke:#b57c29,stroke-width:1.5px,color:#583b12
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    classDef outcome fill:#f1ecfa,stroke:#8164ad,stroke-width:1.5px,color:#432d68
    class B engine
    class H state
    class P pending
    class A detail
    class R outcome
```

`tickPoison()` 在扣血返回后还会把中毒层数减一。引爆消耗中毒层数产生的伤害仍要先过护盾。

- **普通伤害。** 目标有 12 点生命和 5 点护盾。`DamageEffect` 将算好的 8 点伤害传给 `takeDamage(8)`，护盾吸收 5 点，生命减少 3 点。调用返回 `3`，目标剩余 9 点生命、0 点护盾。[伤害效果](../../../Classes/core/Effect.cpp#L20) · [Actor::takeDamage](../../../Classes/core/Actor.cpp#L23)
- **中毒发作。** 同样从 12 点生命和 5 点护盾开始，目标有 3 层中毒。`tickPoison()` 以 `ignoreBlock = true` 扣除 3 点生命，再把中毒设为 2 层。结算后是 9 点生命、5 点护盾。[Actor::tickPoison](../../../Classes/core/Actor.cpp#L89)
