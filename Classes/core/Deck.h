#pragma once

#include <memory>
#include <vector>

namespace sbire {

class Card;
class Rng;

// 管理本场战斗的抽牌堆、手牌和弃牌堆。
// 抽牌从抽牌堆进入手牌，弃掉的牌可在抽牌堆见底时洗回来继续抽。
class Deck {
public:
    void addCard(std::shared_ptr<Card> card);  // 将有效卡牌放入抽牌堆。

    // 抽牌堆空时尝试重洗弃牌堆，返回实际移入手牌的张数。
    int draw(int count, Rng& rng);
    int discardHand();  // 把剩余手牌全部移入弃牌堆，返回弃掉的张数。
    void shuffle(Rng& rng);  // 打乱当前抽牌堆。

    bool empty() const {  // 查询抽牌堆是否为空。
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
    // 同一副本重洗后再入手也换编号，旧选择不能意外打出新手牌。
    int entryAt(int index) const { return entries_.at(index); }

    // 同一场内席位占低位。即使两人刚抽到同名牌，编号也不能混用。
    int tokenAt(int seat, int index) const { return entryAt(index) * 2 + seat; }
    int handIndex(int seat, int token) const {
        for (int i = 0; i < handSize(); ++i) {
            if (tokenAt(seat, i) == token)
                return i;
        }
        return -1;
    }

    std::shared_ptr<Card> takeFromHand(int index);  // 移出手牌并交给调用方暂存。

    void moveToDiscard(std::shared_ptr<Card> card);  // 将引擎交回的卡牌放入弃牌堆。

private:
    std::vector<int> entries_;
    int nextEntry_ = 1;
    std::vector<std::shared_ptr<Card>> drawPile_;  // 从末尾取牌
    std::vector<std::shared_ptr<Card>> hand_;         // 按当前顺序展示和选择
    std::vector<std::shared_ptr<Card>> discardPile_; // 保存结算完或被弃掉的牌
};

}  // namespace sbire
