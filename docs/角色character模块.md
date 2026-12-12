# 角色模块

## CharacterDef

`CharacterDef` 保存角色的初始配置和展示文字。当前角色库登记了守灯人，初始生命上限为 70，初始遗物为「余烬灯」。[定义](../Classes/data/CharacterLibrary.h#L11) · [守灯人配置](../Classes/data/CharacterLibrary.cpp#L8)

| 字段 | 类型 | 用途 |
| --- | --- | --- |
| `id` | `CharacterId` | 用于查找角色定义和识别当前角色。 |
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

角色库通过两个函数提供对角色定义的只读查询。[CharacterLibrary.h](../Classes/data/CharacterLibrary.h#L22)

| 接口 | 输入 | 输出 | 功能 |
| --- | --- | --- | --- |
| [allCharacters](../Classes/data/CharacterLibrary.cpp#L27) | 无 | `const std::vector<CharacterDef>&` | 返回全部角色定义。 |
| [characterDef](../Classes/data/CharacterLibrary.cpp#L31) | `CharacterId id` | `const CharacterDef&` | 按 ID 查找角色，找不到时返回角色库第一项。 |

```cpp
const std::vector<CharacterDef>& allCharacters();
const CharacterDef& characterDef(CharacterId id);
```

## 对外使用

- 开局时，`RunState::startNewRun()` 读取角色定义，用 `maxHp` 设置当前和最大生命，复制 `startingDeck`，再加入 `startingRelic`。[RunState.cpp](../Classes/run/RunState.cpp#L17)
- `CardLibrary::startingDeck(CharacterId character)` 读取同一份 `startingDeck` 并返回 `std::vector<std::string>`。[CardLibrary.cpp](../Classes/data/CardLibrary.cpp#L19) · [卡牌模块](卡牌模块.md)
- `mechanicText` 用于展示「守灯」的说明。保留一半护盾的规则由 `BattleEngine::beginPlayerTurn()` 执行，从第二回合开始生效。[BattleEngine.cpp](../Classes/core/BattleEngine.cpp#L43)
