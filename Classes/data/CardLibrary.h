#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/BattleTypes.h"

namespace sbire {

class Card;
class Rng;

// 提供按 ID 创建卡牌、查询牌库和挑选战后奖励的入口。
// 具体卡牌由 CardFactory 定义，初始牌组由 CharacterLibrary 提供。
class CardLibrary {
public:
    // 按 ID 创建一张卡牌。ID 未登记时返回 nullptr。
    static std::shared_ptr<Card> create(const std::string& id);

    // 返回角色的初始牌组 ID 列表。重复 ID 表示同一种牌有多张。
    static std::vector<std::string> startingDeck(CharacterId character);

    // 使用并推进 rng，从奖励池抽取候选 ID。
    // 负数 count 返回空列表，超出池大小时取满整个池。
    static std::vector<std::string> rewardChoices(Rng& rng, CharacterId character, int count);

    // 返回可作为战后奖励的卡牌 ID。当前角色共用同一奖励池。
    static std::vector<std::string> rewardPool(CharacterId character);

    // 返回工厂中登记的全部牌种 ID，包括初始牌和奖励牌。
    static std::vector<std::string> allCardIds();
};

}  // namespace sbire
