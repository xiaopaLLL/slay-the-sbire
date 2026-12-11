#pragma once

#include <memory>
#include <vector>

namespace sbire {

class Card;
class Rng;

// 抽牌堆 / 手牌 / 弃牌堆。
// 抽牌堆耗尽时把弃牌堆洗回；两边都空或手牌已满则停止抽牌。
class Deck {
public:
    void addCard(std::shared_ptr<Card> card);

    // 返回实际抽到的张数。
    int draw(int count, Rng& rng);
    int discardHand();
    void shuffle(Rng& rng);

    bool empty() const {
        return drawPile_.empty();
    }
    int handSize() const {
        return static_cast<int>(hand_.size());
    }
    int drawPileSize() const {
        return static_cast<int>(drawPile_.size());
    }
    int discardPileSize() const {
        return static_cast<int>(discardPile_.size());
    }
    int totalSize() const {
        return drawPileSize() + handSize() + discardPileSize();
    }

    const std::vector<std::shared_ptr<Card>>& hand() const {
        return hand_;
    }
    std::shared_ptr<Card> takeFromHand(int index);

    void moveToDiscard(std::shared_ptr<Card> card);

private:
    std::vector<std::shared_ptr<Card>> drawPile_;
    std::vector<std::shared_ptr<Card>> hand_;
    std::vector<std::shared_ptr<Card>> discardPile_;
};

}  // namespace sbire
