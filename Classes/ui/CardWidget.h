#pragma once

#include <functional>

#include "cocos2d.h"

namespace sbire {
class Card;
}

namespace sbireui {

// 手牌 / 奖励卡的可点击卡片控件。
class CardWidget : public cocos2d::Node {
public:
    using Callback = std::function<void()>;

    static CardWidget* create(const sbire::Card& card, bool playable, Callback onClick);

    void setSelected(bool selected);

private:
    bool initWith(const sbire::Card& card, bool playable, Callback onClick);
    void refreshVisual();

    cocos2d::LayerColor* border_ = nullptr;
    cocos2d::Sprite* artworkSprite_ = nullptr;
    bool playable_ = false;
    bool selected_ = false;
    Callback onClick_;
};

}  // namespace sbireui
