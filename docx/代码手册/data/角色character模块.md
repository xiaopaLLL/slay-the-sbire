# 角色模块

[data 入门](README.md) · [手册目录](../README.md#按模块找文档)

角色库把一名角色保存为一条 `CharacterDef`。先看这条定义怎样进入一局游戏，再看[守灯人的护盾](#守灯人的护盾怎样保留)和[灰烬舞者的连击](#灰烬舞者怎样计算伤害)。

```mermaid
flowchart TD
    I(["选定 CharacterId"]) --> C["characterDef()"]
    C --> D["CharacterDef · 角色配置"]
    D -->|"名称与机制说明"| V["展示给玩家"]
    D -->|"生命、牌组、初始遗物"| R["RunState · 新局进度"]
    R -->|"本局当前值"| B["makeBattleSetup()"]
    D -->|"角色名"| B
    B -->|"成功开战"| S["BattleState · 本场玩家"]

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class C,B engine
    class D,R,S state
    class I,V detail
```

开局时读取初始值。之后每场战斗从 `RunState` 取当前生命和牌组，角色的机制说明仍从角色库读取。

## CharacterDef

`CharacterDef` 保存角色的初始配置和展示文字。两个角色各有一条定义。[定义](../../../Classes/data/CharacterLibrary.h#L11) · [两份开局配置](../../../Classes/data/CharacterLibrary.cpp#L17)

| 角色与资源键 | 初始生命 | 初始遗物 | 初始牌组（各 10 张） | 战后奖励池 |
| --- | --- | --- | --- | --- |
| 守灯人 `lantern_keeper` | 70 | 余烬灯 | 斩击 ×4、防御 ×3、余烬打击、灯焰、盾击 | 11 种 |
| 灰烬舞者 `ash_dancer` | 62 | 余烬铃 | 星火 ×4、虚步 ×3、连斩、疾行、舞步 | 12 种 |

图形版在[主菜单](../../../Classes/scenes/MainMenuScene.cpp)选角色，控制台用 [`--character dancer`](../../../Classes/console/main_console.cpp)。两端都将 `CharacterId` 交给会话。奖励池见[逐牌对照表](卡牌card模块.md#具体卡牌)。

### 字段与定义

| 字段 | 类型 | 用途 |
| --- | --- | --- |
| `id` | `CharacterId` | 用于查找角色定义和识别当前角色。 |
| `resourceKey` | `std::string` | 查找角色立绘时使用，和界面显示名分开。 |
| `name` | `std::string` | 角色的显示名称。 |
| `subtitle` | `std::string` | 角色副标题，例如「壁垒与余烬」。 |
| `maxHp` | `int` | 新一局开始时的生命上限。 |
| `mechanicName` | `std::string` | 专属机制的名称，例如「守灯」。 |
| `mechanicText` | `std::string` | 专属机制的说明文字。 |
| `startingDeck` | `std::vector<std::string>` | 初始牌组的卡牌 ID。重复 ID 表示多张同种牌。 |
| `startingRelic` | `std::string` | 初始遗物的 ID。 |

```cpp
struct CharacterDef {
    CharacterId id = CharacterId::LanternKeeper;  // 角色标识，默认是守灯人
    std::string resourceKey;
    std::string name;  // 显示名
    std::string subtitle;  // 角色副标题
    int maxHp = 70;  // 开局生命上限
    std::string mechanicName;  // 专属机制名称
    std::string mechanicText;  // 专属机制的展示说明
    std::vector<std::string> startingDeck;  // 按张记录的卡牌 ID
    std::string startingRelic;  // 开局获得的遗物 ID
};
```

## CharacterLibrary

角色库通过三个函数提供对角色定义的只读查询。[CharacterLibrary.h](../../../Classes/data/CharacterLibrary.h#L23)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [allCharacters](../../../Classes/data/CharacterLibrary.cpp#L50) | 无 | `const std::vector<CharacterDef>&` | 返回全部角色定义。 |
| [characterDef](../../../Classes/data/CharacterLibrary.cpp#L55) | `CharacterId id` | `const CharacterDef&` | 按 ID 查找角色，找不到时返回角色库第一项。 |
| [characterResourceKey](../../../Classes/data/CharacterLibrary.cpp#L64) | `CharacterId id` | `std::string` | 返回 `characterDef(id).resourceKey`，交给资源服务查图。 |

```cpp
const std::vector<CharacterDef>& allCharacters();
const CharacterDef& characterDef(CharacterId id);
std::string characterResourceKey(CharacterId id);
```

## 守灯人的护盾怎样保留

下图沿着[开战遗物](遗物模块relic.md#具体遗物)和[玩家回合开始](../../../Classes/core/BattleEngine.cpp#L50)两个时机，追踪同一个玩家的护盾。

```mermaid
flowchart TD
    A(["开战 · 余烬灯加 5 点盾"]) --> T["beginPlayerTurn()"]
    T -->|"首轮"| F["保留全部护盾"]
    T -->|"第 2 轮起"| K["剩余护盾减半，向下取整"]
    F --> S["本轮起始护盾"]
    K --> S
    S --> E["本轮加盾与受击"]
    E -->|"战斗继续，进入下一轮"| T

    classDef engine fill:#eaf2ff,stroke:#456796,stroke-width:2px,color:#172739
    classDef state fill:#e3f3e8,stroke:#2b7351,stroke-width:2px,color:#163522
    classDef detail fill:#f4f6fa,stroke:#93a3b7,color:#263b53
    class T,E engine
    class F,K,S state
    class A detail
```

**余烬灯每场只在开战时加一次盾。** 从第二轮开始，守灯人保留的是上一轮结算后剩余护盾的一半。`mechanicText` 提供展示文字，实际保留量由引擎按角色 ID 计算。

## 灰烬舞者怎样计算伤害

开战时，[余烬铃](遗物模块relic.md#cinderbell余烬铃)给玩家加 1 层力量，每一段 `DamageEffect` 都会读取它。「连斩」每段基础伤害为 3，对单个无盾且血量充足的敌人共造成 `(3 + 1) × 3 = 12` 点伤害。如果它恰好是本回合第三张结算的牌，敌人仍存活，另加 3 点连击伤害，共 15 点。其余存活敌人只承受这 3 点。

[连击计数](../core/battle-engine.md#第三张牌怎样触发连击)属于角色，每回合清零。力量来自遗物，持续到本场结束。守灯人中途拿到余烬铃也能享受多段加成，仍按守灯规则保留护盾。灰烬舞者从第二轮开始清空剩余护盾。

## 对外使用

- 开局时，`RunState::startNewRun()` 读取角色定义，用 `maxHp` 设置当前和最大生命，复制 `startingDeck`，再加入 `startingRelic`。[RunState.cpp](../../../Classes/run/RunState.cpp#L25) · [整局进度](../run/run-state.md)
- `CardLibrary::startingDeck(CharacterId character)` 读取同一份 `startingDeck` 并返回 `std::vector<std::string>`。[CardLibrary.cpp](../../../Classes/data/CardLibrary.cpp#L28) · [卡牌模块](卡牌card模块.md)
- `mechanicText` 用于展示「守灯」的说明。保留一半护盾的规则由 `BattleEngine::beginPlayerTurn()` 执行，从第二回合开始生效。[BattleEngine.cpp](../../../Classes/core/BattleEngine.cpp#L50)
