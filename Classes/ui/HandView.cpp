#include "ui/HandView.h"

#include <algorithm>
#include "data/CardLibrary.h"
#include "services/AudioService.h"
#include "ui/CardWidget.h"

namespace sbireui {
using cocos2d::Vec2;
void HandView::refresh(const sbire::play::GameView& view, int selected, bool active) {
    const auto& hand = view.hand;
    // 只移除离开手牌的控件，避免结算刷新打断正在进行的点击。
    for (auto it = widgets_.begin(); it != widgets_.end();) {
        const int key = it->first;
        bool inHand = std::any_of(hand.begin(), hand.end(),
                                  [key](const auto& card) { return card.token == key; });
        if (!inHand) {
            it->second->removeFromParent();
            it = widgets_.erase(it);
        } else {
            ++it;
        }
    }

    const int count = static_cast<int>(hand.size());
    for (int i = 0; i < count; ++i) {
        const auto token = hand[i].token;
        const auto card = sbire::CardLibrary::info(hand[i].id);
        if (!card)
            continue;
        const bool playable = active && hand[i].playable;
        auto*& widget = widgets_[token];
        if (!widget) {
            AudioService::instance().preloadCardSfx(*card, 2);
            widget = CardWidget::create(*card, playable, [this, token] { onClick(token); });
            addChild(widget);
        }
        const bool chosen = token == selected;
        const float spacing = std::min(130.0f, 894.0f / std::max(1, count - 1));
        widget->setPlayable(playable);
        widget->setSelected(chosen);
        widget->setPosition(528 + (i - (count - 1) * 0.5f) * spacing, chosen ? 116.0f : 104.0f);
        widget->setLocalZOrder(chosen ? 100 : i);
    }
}

int HandView::hit(Vec2 point) const {
    int token = -1;
    int highest = -1;
    for (const auto& entry : widgets_) {
        const auto* widget = entry.second;
        if (widget->getLocalZOrder() > highest && widget->getBoundingBox().containsPoint(point)) {
            token = entry.first;
            highest = widget->getLocalZOrder();
        }
    }
    return token;
}

CardWidget* HandView::take(int token) {
    // 多步同帧时某张新抽的牌可能从未创建过手牌控件。
    const auto it = widgets_.find(token);
    if (it == widgets_.end())
        return nullptr;
    auto* widget = it->second;
    widgets_.erase(token);
    // 保持到本帧末尾，让 QueueView 有机会接管节点。
    widget->retain();
    widget->removeFromParent();
    widget->autorelease();
    widget->setOnClick(nullptr);
    widget->setSelected(false);
    return widget;
}
}  // namespace sbireui
