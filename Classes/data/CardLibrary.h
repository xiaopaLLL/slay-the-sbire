#pragma once

#include <memory>
#include <string>
#include <vector>

#include "core/BattleTypes.h"

namespace ember {

class Card;
class Rng;

// 内容库：给关卡流程提供初始牌组和战后奖励候选。
// 当前底层是 CardFactory 的硬编码；以后替换成 JSON 的 CardRepository。
class CardLibrary {
public:
    static std::shared_ptr<Card> create(const std::string& id);
    static std::vector<std::string> startingDeck(CharacterId character);
    static std::vector<std::string> rewardChoices(Rng& rng, CharacterId character, int count);
    static std::vector<std::string> rewardPool(CharacterId character);
    static std::vector<std::string> allCardIds();
};

}  // namespace ember
