// =============================================================================
// 文件：Classes/core/Deck.cpp
// 职责：牌堆实现。
// 说明：管理抽牌堆、手牌、弃牌堆，处理抽牌、洗回、弃手牌和手牌上限。
// 调用关系：被 BattleState 持有；BattleEngine/Effect 调用抽牌、弃牌和洗牌。
// =============================================================================

#include "core/Deck.h"

#include <algorithm>
#include <utility>

#include "core/BattleTypes.h"
#include "core/Card.h"
#include "core/Rng.h"

namespace sbire {

// BattleState 构造时逐张装入抽牌堆，随后 BattleEngine::start 洗牌。
void Deck::addCard(std::shared_ptr<Card> card) {
    if (card) {
        drawPile_.push_back(std::move(card));
    }
}

//尝试抽 count 张，返回实际抽到的张数。需要重洗时使用 rng。
int Deck::draw(int count, Rng& rng) {
    int drawn = 0;
    for (int i = 0; i < count; ++i) {
        if (hand_.size() >= static_cast<std::size_t>(kMaxHandSize)) {
            break;
        }
        if (drawPile_.empty()) {
            // 还需要抽牌时才重洗，抽牌堆和弃牌堆都空就结束本次抽牌。
            if (discardPile_.empty()) {
                break;
            }
            drawPile_.swap(discardPile_);  // 原抽牌堆已空，交换后弃牌堆为空。
            std::shuffle(drawPile_.begin(), drawPile_.end(), rng.engine());
        }
        entries_.push_back(nextEntry_++);
        hand_.push_back(std::move(drawPile_.back()));  // 取抽牌堆末尾的一张，追加到手牌。
        drawPile_.pop_back();
        ++drawn;
    }
    return drawn;
}

//把全部手牌移入弃牌堆，返回弃掉的张数。
int Deck::discardHand() {
    const int count = static_cast<int>(hand_.size());
    for (auto& card : hand_) {
        discardPile_.push_back(std::move(card));
    }
    entries_.clear();
    hand_.clear();  // 牌已经移入弃牌堆，此处清空手牌列表。
    return count;
}

//洗乱当前抽牌堆
void Deck::shuffle(Rng& rng) {
    std::shuffle(drawPile_.begin(), drawPile_.end(), rng.engine());
}

//按从 0 开始的下标移出一张手牌并返回，余下牌的下标随之更新。下标越界时返回 nullptr。
std::shared_ptr<Card> Deck::takeFromHand(int index) {
    if (index < 0 || index >= static_cast<int>(hand_.size())) {
        return nullptr;
    }
    auto card = hand_[index];
    entries_.erase(entries_.begin() + index);
    hand_.erase(hand_.begin() + index);
    return card;  // 引擎将这张牌入队，并负责后续弃置。
}

void Deck::moveToDiscard(std::shared_ptr<Card> card) {
    if (card) {
        discardPile_.push_back(std::move(card));// 牌效结算完后由引擎调用，弃置到弃牌堆，std::move将card的所有权转移到discardPile_中，避免不必要的拷贝。
    }
}

}  // namespace sbire
