#pragma once

#include <memory>
#include <vector>

namespace ember {

class Card;
class Rng;

class Deck {
public:
    void addCard(std::shared_ptr<Card> card);
    void draw(int count, Rng& rng);
    void discardHand();
    void shuffle(Rng& rng);

    bool empty() const { return drawPile_.empty(); }
    int handSize() const { return static_cast<int>(hand_.size()); }
    int drawPileSize() const { return static_cast<int>(drawPile_.size()); }
    int discardPileSize() const { return static_cast<int>(discardPile_.size()); }

    const std::vector<std::shared_ptr<Card>>& hand() const { return hand_; }
    std::shared_ptr<Card> takeFromHand(int index);

    void moveToDiscard(std::shared_ptr<Card> card);

private:
    std::vector<std::shared_ptr<Card>> drawPile_;
    std::vector<std::shared_ptr<Card>> hand_;
    std::vector<std::shared_ptr<Card>> discardPile_;
};

}  // namespace ember
