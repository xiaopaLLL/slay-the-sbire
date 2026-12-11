#pragma once

#include <string>
#include <vector>

#include "core/BattleTypes.h"

namespace sbire {

// 角色定义：初始生命、初始牌组、专属机制、初始遗物。
struct CharacterDef {
    CharacterId id = CharacterId::LanternKeeper; // 角色标识，默认是守灯人
    std::string name;   // 显示名
    std::string subtitle; // 角色副标题
    int maxHp = 70;  // 开局生命上限
    std::string mechanicName;  // 专属机制名称
    std::string mechanicText; // 专属机制的展示说明
    std::vector<std::string> startingDeck; // 按张记录的卡牌 ID
    std::string startingRelic; // 开局获得的遗物 ID
};

const std::vector<CharacterDef>& allCharacters();
const CharacterDef& characterDef(CharacterId id);

}  // namespace sbire
