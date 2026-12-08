#pragma once

#include <memory>
#include <string>
#include <vector>

namespace ember {

class Card;

// 卡牌工厂：当前用 C++ 硬编码内容，接口与将来的 JSON 版本保持一致。
// 放在 core 里，BattleEngine 不依赖 data 层。
std::shared_ptr<Card> createCard(const std::string& id);
bool isKnownCard(const std::string& id);
std::vector<std::string> allCardIds();

}  // namespace ember
