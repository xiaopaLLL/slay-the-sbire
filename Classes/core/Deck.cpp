#include "core/Deck.h"

#include <algorithm>
#include <utility>

#include "core/BattleTypes.h"
#include "core/Card.h"
#include "core/Rng.h"

namespace sbire {

void Deck::addCard(std::shared_ptr<Card> card) {
    if (card) {
        drawPile_.push_back(std::move(card));
    }
}

int Deck::draw(int count, Rng& rng) {
    int drawn = 0;
    for (int i = 0; i < count; ++i) {
        if (hand_.size() >= static_cast<std::size_t>(kMaxHandSize)) {
            break;
        }
        if (drawPile_.empty()) {
            // 牌堆耗尽：把弃牌堆洗回抽牌堆；两边都空则停止抽牌。
            if (discardPile_.empty()) {
                break;
            }
            drawPile_.swap(discardPile_);
            std::shuffle(drawPile_.begin(), drawPile_.end(), rng.engine());
        }
        hand_.push_back(std::move(drawPile_.back()));
        drawPile_.pop_back();
        ++drawn;
    }
    return drawn;
}

int Deck::discardHand() {
    const int count = static_cast<int>(hand_.size());
    for (auto& card : hand_) {
        discardPile_.push_back(std::move(card));
    }
    hand_.clear();
    return count;
}

void Deck::shuffle(Rng& rng) {
    std::shuffle(drawPile_.begin(), drawPile_.end(), rng.engine());
}

std::shared_ptr<Card> Deck::takeFromHand(int index) {
    if (index < 0 || index >= static_cast<int>(hand_.size())) {
        return nullptr;
    }
    auto card = hand_[index];
    hand_.erase(hand_.begin() + index);
    return card;
}

void Deck::moveToDiscard(std::shared_ptr<Card> card) {
    if (card) {
        discardPile_.push_back(std::move(card));
    }
}

}  // namespace sbire
