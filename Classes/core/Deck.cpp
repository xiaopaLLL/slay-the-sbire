#include "core/Deck.h"

#include <algorithm>
#include <utility>

#include "core/Card.h"
#include "core/Rng.h"

namespace ember {

void Deck::addCard(std::shared_ptr<Card> card) {
    if (card) {
        drawPile_.push_back(std::move(card));
    }
}

void Deck::draw(int count, Rng& rng) {
    for (int i = 0; i < count; ++i) {
        if (drawPile_.empty()) {
            // 牌堆耗尽：把弃牌堆洗回抽牌堆；两边都空则停止抽牌。
            if (discardPile_.empty()) {
                return;
            }
            drawPile_.swap(discardPile_);
            std::shuffle(drawPile_.begin(), drawPile_.end(), rng.engine());
        }
        hand_.push_back(std::move(drawPile_.back()));
        drawPile_.pop_back();
    }
}

void Deck::discardHand() {
    for (auto& card : hand_) {
        discardPile_.push_back(std::move(card));
    }
    hand_.clear();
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

}  // namespace ember
