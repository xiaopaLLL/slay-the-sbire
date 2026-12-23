#pragma once

#include <string>
#include <vector>

#include "core/BattleTypes.h"

namespace sbire {

// 角色定义：初始生命、初始牌组、专属机制、初始遗物与稳定资源键。
struct CharacterDef {
    CharacterId id = CharacterId::LanternKeeper; // 角色标识，默认是守灯人
    std::string resourceKey; // 稳定资源键（如 "lantern_keeper"），供贴图等表现层查找
    std::string name;   // 显示名
    std::string subtitle; // 角色副标题
    int maxHp = 70;  // 开局生命上限
    std::string mechanicName;  // 专属机制名称
    std::string mechanicText; // 专属机制的展示说明
    std::vector<std::string> startingDeck; // 按张记录的卡牌 ID
    std::vector<std::string> rewardPool;
    std::string startingRelic; // 开局获得的遗物 ID
};

const std::vector<CharacterDef>& allCharacters();
bool isKnownCharacter(CharacterId id);
const CharacterDef& characterDef(CharacterId id);
std::string characterResourceKey(CharacterId id);

}  // namespace sbire
