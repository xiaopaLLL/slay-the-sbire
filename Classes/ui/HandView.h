#pragma once

#include <functional>
#include <unordered_map>
#include "cocos2d.h"

namespace sbire {
class BattleState;
class Card;
}

namespace sbireui {
class CardWidget;

// 手牌以实例区分，同名的两张牌也有各自的控件。
class HandView : public cocos2d::Node {
public:
    CREATE_FUNC(HandView);
    std::function<void(const sbire::Card*)> onClick;

    void refresh(const sbire::BattleState& state, bool canPlay);
    void refreshForSeat(const sbire::BattleState& state, int seat, bool canPlay);
    void select(const sbire::Card* card) { selected_ = card; }
    const sbire::Card* selected() const { return selected_; }
    int selectedIndex(const sbire::BattleState& state) const;
    int selectedIndexForSeat(const sbire::BattleState& state, int seat) const;

    // 出牌成功后把原控件交给队列，保留它在屏幕上的位置。
    CardWidget* takeSelected();

private:
    const sbire::Card* selected_ = nullptr;
    std::unordered_map<const sbire::Card*, CardWidget*> widgets_;
};
}  // namespace sbireui
