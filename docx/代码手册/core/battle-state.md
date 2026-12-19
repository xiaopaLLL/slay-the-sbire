# BattleState 模块

[core 入门](README.md) · [手册目录](../README.md#按模块找文档)

`BattleState` 保存**一场战斗的当前数据**。它持有玩家、敌人、牌堆和遗物，也记录能量、随机数生成器、阶段、轮次和日志。想知道某个值存在哪里，先看下面的[函数表](#完整函数表)。想知道谁在什么时候改了它，先看 [Engine 和 State 的分工](README.md#先分清-engine-和-state)，再查[引擎分支图](battle-engine.md#战斗总览)。

本场的 HP 由 `BattleState::player()` 记录。开战时从 `RunState` 复制当前值，图形版在 [BattleScene::checkBattleEnd](../../../Classes/scenes/BattleScene.cpp#L208) 发起检查，两端都由 [GameSession](../run/game-session.md#结果如何回到地图) 调用 [RunState 的统一结算](../run/run-state.md#一次战斗只结算一次)写回生命。出牌队列在 `BattleEngine` 中，查本场总牌数时还需计入已离手、尚未结算的牌。参见[整局与单场的分工](../run/game-session.md#哪些数据能带到下一场)。

## 谁在用这一份战况

引擎拥有这份状态。界面拿到只读引用，效果和遗物拿到可写引用。图的下半部分列出各类数据从哪里读。

```mermaid
flowchart TD
    V(["界面或控制台"]) -->|"state() · 只读"| S["BattleState"]
    E["BattleEngine"] -->|"持有并更新"| S
    E -->|"传入可写引用"| X["卡牌效果与遗物"]
    X -->|"修改"| S
    S --> P["玩家与敌人"]
    S --> D["牌堆与遗物"]
    S --> T["能量、阶段与轮次"]
    S --> R["随机数与日志"]
    P -->|"按实例 ID 查找"| A["findActor()"]
    P -->|"只取存活敌人"| B["aliveEnemies()"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class E,X engine
    class S state
    class V,P,D,T,R,A,B detail
```

[出牌队列](card-play-queue.md)和等待结束回合的标记都留在引擎里。读到 `PlayerTurn` 时，仍要由引擎判断是否允许继续出牌。

## 怎样读取和修改

- **读取和结算共用一份战况。** 界面通过 `engine.state()` 取得 `const BattleState&`。牌效和遗物收到的是可修改的 `BattleState&`。[读取 State](../../../Classes/core/BattleEngine.h#L45) · [结算调用](../../../Classes/core/BattleEngine.cpp#L154)
- **按实例 ID 查找单位。** `findActor()` 先查玩家，再查敌人。`enemy()` 查完整的敌人列表，选择存活目标时用 `aliveEnemies()`。[敌人查询](../../../Classes/core/BattleState.cpp#L34) · [单位查询](../../../Classes/core/BattleState.cpp#L91)
- **阶段和轮次单独保存。** `phase_` 的类型是 `BattlePhase`，初始为 `BattleStart`。`turn_` 的类型是 `int`，初始为 `1`。`setPhase()` 赋值，`nextTurn()` 加一轮。[字段初始值](../../../Classes/core/BattleState.h#L148) · [读写接口](../../../Classes/core/BattleState.h#L115)

## 引用能用到什么时候

`player_` 是直接成员。`Effect::apply` 通过 `findActor` 拿到的指针就指向本场对象，扣血后马上能从 `state()` 读到。[`RunState::settleBattle`](../../../Classes/run/RunState.cpp#L69) 负责将本场生命带回整局。读取 `engine.state()`、`enemy(id)`、`aliveEnemies()` 得到的引用或指针都不延长本场寿命。开新战斗后要重新查询，不能跨场缓存敌人指针。

`const` 还有一层边界。`enemies() const` 返回的 [`const std::vector<std::unique_ptr<Enemy>>&`](../../../Classes/core/BattleState.h#L46) 保护容器和其中的智能指针，解引用后仍可能取得可写的 `Enemy&`。只做查询时优先使用 `const` 版本的 `enemy(id)` 或 `aliveEnemies()`，它们明确返回指向只读敌人的指针。

## 完整函数表

普通版本和 `const` 重载分别列出。`= delete` 保留原声明，用于说明这两个拷贝接口无法调用。[接口声明](../../../Classes/core/BattleState.h#L19)

### 构造与角色信息

| 接口 | 输入 | 输出 | 用途 |
| --- | --- | --- | --- |
| [BattleState](../../../Classes/core/BattleState.h#L22) | `CharacterId character`、`std::string playerName`、`int playerMaxHp`、`int playerHp`、`std::vector<std::unique_ptr<Enemy>> enemies`、`std::vector<std::shared_ptr<Card>> deck`、`std::vector<std::unique_ptr<Relic>> relics`、`std::uint32_t seed` | 构造 `BattleState` 对象 | 建立本场玩家、敌人、牌堆、遗物和随机数。 |
| `BattleState(const BattleState&) = delete` | `const BattleState&` | 构造函数无返回类型 | 删除拷贝构造。 |
| `operator=(const BattleState&) = delete` | `const BattleState&` | `BattleState&`（声明类型） | 删除拷贝赋值。 |
| `character() const` | 无 | `CharacterId` | 读取玩家使用的角色定义 ID。 |
| `playerName() const` | 无 | `const std::string&` | 读取玩家显示名。 |

### 玩家、敌人和目标查询

| 接口 | 输入 | 输出 | 用途 |
| --- | --- | --- | --- |
| `player()` | 无 | `Actor&` | 取得玩家对象，可更新战斗状态。 |
| `player() const` | 无 | `const Actor&` | 读取玩家对象。 |
| `enemies()` | 无 | `std::vector<std::unique_ptr<Enemy>>&` | 访问完整的敌人列表。 |
| `enemies() const` | 无 | `const std::vector<std::unique_ptr<Enemy>>&` | 以 `const` 引用访问完整敌人列表。 |
| [enemy](../../../Classes/core/BattleState.cpp#L34) | `const std::string& id` | `Enemy*` | 按实例 ID 查找敌人，包含已倒下的敌人。找不到时返回 `nullptr`。 |
| [enemy（const）](../../../Classes/core/BattleState.cpp#L44) | `const std::string& id` | `const Enemy*` | 使用相同的查找规则，返回 `const` 指针。 |
| [aliveEnemies](../../../Classes/core/BattleState.cpp#L54) | 无 | `std::vector<Enemy*>` | 按敌人列表顺序返回存活敌人的指针。 |
| [aliveEnemies（const）](../../../Classes/core/BattleState.cpp#L65) | 无 | `std::vector<const Enemy*>` | 按敌人列表顺序返回存活敌人的 `const` 指针。 |
| [allEnemiesDead() const](../../../Classes/core/BattleState.cpp#L76) | 无 | `bool` | 当前没有存活敌人时返回 `true`。 |
| [isEnemy（const）](../../../Classes/core/BattleState.cpp#L86) | `const Actor& actor` | `bool` | 用实例 ID 判断该单位是否在本场敌人列表中。 |
| [findActor](../../../Classes/core/BattleState.cpp#L91) | `const std::string& id` | `Actor*` | 先查玩家，再查敌人。找不到时返回 `nullptr`。 |
| [findActor（const）](../../../Classes/core/BattleState.cpp#L102) | `const std::string& id` | `const Actor*` | 使用相同的查找顺序，返回 `const` 指针。 |
| [actorName（const）](../../../Classes/core/BattleState.cpp#L113) | `const Actor& actor` | `std::string` | 按实例 ID 取显示名，查不到时返回「敌人」。 |

### 牌堆、遗物与能量

| 接口 | 输入 | 输出 | 用途 |
| --- | --- | --- | --- |
| `deck()` | 无 | `Deck&` | 访问牌堆，可抽牌、移牌或弃牌。 |
| `deck() const` | 无 | `const Deck&` | 读取本场牌堆。 |
| `relics()` | 无 | `std::vector<std::unique_ptr<Relic>>&` | 取得遗物列表，供引擎处理遗物回调。 |
| `relics() const` | 无 | `const std::vector<std::unique_ptr<Relic>>&` | 以 `const` 引用访问遗物列表。 |
| `rng()` | 无 | `Rng&` | 访问本场随机数生成器。 |
| `energy() const` | 无 | `int` | 读取当前能量。 |
| `setEnergy()` | `int energy` | `void` | 写入当前能量。 |
| [spendEnergy](../../../Classes/core/BattleState.cpp#L124) | `int amount` | `bool` | 费用非负且能量足够时扣费，返回是否成功。 |

### 阶段、回合与日志

| 接口 | 输入 | 输出 | 用途 |
| --- | --- | --- | --- |
| `phase() const` | 无 | `BattlePhase` | 查看当前阶段。 |
| `setPhase()` | `BattlePhase phase` | `void` | 写入引擎决定的新阶段。 |
| `turn() const` | 无 | `int` | 查看当前是第几轮。 |
| `nextTurn()` | 无 | `void` | 回合编号加 1。 |
| [addLog](../../../Classes/core/BattleState.cpp#L133) | `std::string line` | `void` | 追加一条战斗日志。 |
| `log() const` | 无 | `const std::vector<std::string>&` | 按写入顺序读取日志。 |
