#pragma once

#include <memory>
#include <string>
#include <vector>

namespace sbire {

class Card;

// CardFactory 定义具体牌种，CardLibrary 用这些接口取牌并为关卡提供奖励候选。

// 按 ID 创建一个新的 Card 对象，未知 ID 返回 nullptr。
std::shared_ptr<Card> createCard(const std::string& id);

// 通过创建结果判断 ID 是否对应一个已定义的牌种。
bool isKnownCard(const std::string& id);

// 返回全部牌种的 ID，包括初始牌和奖励牌。
std::vector<std::string> allCardIds();

}  // namespace sbire
