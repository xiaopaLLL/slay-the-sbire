# BattleState 模块

`BattleState` 保存**一场战斗的当前数据**。它持有玩家、敌人、牌堆和遗物，也记录能量、随机数生成器、阶段、轮次和日志。阶段切换、队列等待和胜负分支统一看引擎文档。[State 成员](../Classes/core/BattleState.h#L139) · [战斗总览](battle-engine.md#战斗总览)

## 怎样读取和修改

- **读取和结算共用一份战况。** 界面通过 `engine.state()` 取得 `const BattleState&`。牌效和遗物收到的是可修改的 `BattleState&`。[读取 State](../Classes/core/BattleEngine.h#L45) · [结算调用](../Classes/core/BattleEngine.cpp#L143)
- **按实例 ID 查找单位。** `findActor()` 先查玩家，再查敌人。`enemy()` 查完整的敌人列表，选择存活目标时用 `aliveEnemies()`。[敌人查询](../Classes/core/BattleState.cpp#L27) · [单位查询](../Classes/core/BattleState.cpp#L84)
- **阶段和轮次单独保存。** `phase_` 的类型是 `BattlePhase`，初始为 `BattleStart`。`turn_` 的类型是 `int`，初始为 `1`。`setPhase()` 赋值，`nextTurn()` 加一轮。[字段初始值](../Classes/core/BattleState.h#L148) · [读写接口](../Classes/core/BattleState.h#L114)

## 完整函数表

普通版本和 `const` 重载分别列出。`= delete` 保留原声明，用于说明这两个拷贝接口无法调用。[接口声明](../Classes/core/BattleState.h#L19)

### 构造与角色信息

| 接口 | 输入 | 输出 | 用途 |
| --- | --- | --- | --- |
| [BattleState](../Classes/core/BattleState.h#L22) | `CharacterId character`、`std::string playerName`、`int playerMaxHp`、`int playerHp`、`std::vector<std::unique_ptr<Enemy>> enemies`、`std::vector<std::shared_ptr<Card>> deck`、`std::vector<std::unique_ptr<Relic>> relics`、`std::uint32_t seed` | 构造 `BattleState` 对象 | 建立本场玩家、敌人、牌堆、遗物和随机数。 |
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
| [enemy](../Classes/core/BattleState.cpp#L27) | `const std::string& id` | `Enemy*` | 按实例 ID 查找敌人，包含已倒下的敌人。找不到时返回 `nullptr`。 |
| [enemy（const）](../Classes/core/BattleState.cpp#L37) | `const std::string& id` | `const Enemy*` | 使用相同的查找规则，返回 `const` 指针。 |
| [aliveEnemies](../Classes/core/BattleState.cpp#L47) | 无 | `std::vector<Enemy*>` | 按敌人列表顺序返回存活敌人的指针。 |
| [aliveEnemies（const）](../Classes/core/BattleState.cpp#L58) | 无 | `std::vector<const Enemy*>` | 按敌人列表顺序返回存活敌人的 `const` 指针。 |
| [allEnemiesDead() const](../Classes/core/BattleState.cpp#L69) | 无 | `bool` | 当前没有存活敌人时返回 `true`。 |
| [isEnemy（const）](../Classes/core/BattleState.cpp#L79) | `const Actor& actor` | `bool` | 用实例 ID 判断该单位是否在本场敌人列表中。 |
| [findActor](../Classes/core/BattleState.cpp#L84) | `const std::string& id` | `Actor*` | 先查玩家，再查敌人。找不到时返回 `nullptr`。 |
| [findActor（const）](../Classes/core/BattleState.cpp#L95) | `const std::string& id` | `const Actor*` | 使用相同的查找顺序，返回 `const` 指针。 |
| [actorName（const）](../Classes/core/BattleState.cpp#L106) | `const Actor& actor` | `std::string` | 按实例 ID 取显示名，查不到时返回「敌人」。 |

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
| [spendEnergy](../Classes/core/BattleState.cpp#L117) | `int amount` | `bool` | 费用非负且能量足够时扣费，返回是否成功。 |

### 阶段、回合与日志

| 接口 | 输入 | 输出 | 用途 |
| --- | --- | --- | --- |
| `phase() const` | 无 | `BattlePhase` | 查看当前阶段。 |
| `setPhase()` | `BattlePhase phase` | `void` | 写入引擎决定的新阶段。 |
| `turn() const` | 无 | `int` | 查看当前是第几轮。 |
| `nextTurn()` | 无 | `void` | 回合编号加 1。 |
| [addLog](../Classes/core/BattleState.cpp#L126) | `std::string line` | `void` | 追加一条战斗日志。 |
| `log() const` | 无 | `const std::vector<std::string>&` | 按写入顺序读取日志。 |
