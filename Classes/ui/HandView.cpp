#include "ui/HandView.h"

#include <algorithm>
#include "core/BattleState.h"
#include "core/Card.h"
#include "ui/CardWidget.h"
#include "ui/Theme.h"

namespace sbireui {
using cocos2d::Vec2;
namespace {
constexpr float kBaseHandSpacing = 124.0f;
constexpr float kMaxHandSpan = 860.0f;
constexpr float kHandY = 104.0f;
constexpr float kHandSelectedLift = 16.0f;

float calcHandSpacing(int count) {
    if (count <= 1) {
        return kBaseHandSpacing;
    }
    return std::min(kBaseHandSpacing, kMaxHandSpan / static_cast<float>(count - 1));
}

Vec2 calcHandCardPosition(int index, int count, bool selected = false) {
    const float spacing = calcHandSpacing(count);
    const float span = static_cast<float>(std::max(0, count - 1)) * spacing;
    const float startX = sbireui::kWidth * 0.5f - span * 0.5f;
    return Vec2(startX + static_cast<float>(index) * spacing,
                kHandY + (selected ? kHandSelectedLift : 0.0f));
}

}  // namespace

int HandView::selectedIndex(const sbire::BattleState& state) const {
    return selectedIndexForSeat(state, 0);
}

int HandView::selectedIndexForSeat(const sbire::BattleState& state, int seat) const {
    const auto& hand = state.participant(seat).deck.hand();
    for (int i = 0; i < static_cast<int>(hand.size()); ++i) {
        if (hand[i].get() == selected_) {
            return i;
        }
    }
    return -1;
}

void HandView::refresh(const sbire::BattleState& state, bool canPlay) {
    refreshForSeat(state, 0, canPlay);
}

void HandView::refreshForSeat(const sbire::BattleState& state, int seat, bool canPlay) {
    const auto& player = state.participant(seat);
    const auto& hand = player.deck.hand();
    if (selected_ && selectedIndexForSeat(state, seat) < 0) {
        selected_ = nullptr;
    }

    // 只移除离开手牌的控件，避免结算刷新打断正在进行的点击。
    for (auto it = widgets_.begin(); it != widgets_.end();) {
        const auto* key = it->first;
        bool inHand = std::any_of(hand.begin(), hand.end(), [key](const auto& card) {
            return card.get() == key;
        });
        if (!inHand) {
            it->second->removeFromParent();
            it = widgets_.erase(it);
        } else {
            ++it;
        }
    }

    const int count = static_cast<int>(hand.size());
    for (int i = 0; i < count; ++i) {
        const auto* card = hand[i].get();
        if (!card) continue;
        bool playable = canPlay && player.energy >= card->cost();
        auto*& widget = widgets_[card];
        if (!widget) {
            widget = CardWidget::create(*card, playable, [this, card]() {
                if (onClick) onClick(card);
            });
            addChild(widget);
        }
        bool selected = card == selected_;
        widget->setPlayable(playable);
        widget->setSelected(selected);
        widget->setPosition(calcHandCardPosition(i, count, selected));
        widget->setLocalZOrder(selected ? 100 : i);
    }
}

CardWidget* HandView::takeSelected() {
    auto* widget = widgets_.at(selected_);
    widgets_.erase(selected_);
    selected_ = nullptr;
    // 保持到本帧末尾，让 QueueView 有机会接管节点。
    widget->retain();
    widget->removeFromParent();
    widget->autorelease();
    widget->setOnClick(nullptr);
    widget->setSelected(false);
    return widget;
}
}  // namespace sbireui
