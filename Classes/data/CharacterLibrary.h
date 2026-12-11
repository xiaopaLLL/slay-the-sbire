#pragma once

#include <string>
#include <vector>

#include "core/BattleTypes.h"

namespace sbire {

// 角色定义：初始生命、初始牌组、专属机制、初始遗物。
struct CharacterDef {
    CharacterId id = CharacterId::LanternKeeper;
    std::string name;
    std::string subtitle;
    int maxHp = 70;
    std::string mechanicName;
    std::string mechanicText;
    std::vector<std::string> startingDeck;
    std::string startingRelic;
};

const std::vector<CharacterDef>& allCharacters();
const CharacterDef& characterDef(CharacterId id);

}  // namespace sbire
