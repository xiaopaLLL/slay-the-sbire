#pragma once

#include <functional>

#include "cocos2d.h"
#include "core/BattleTypes.h"

namespace sbire {
struct CardInfo;
}

namespace sbireui {

// 手牌 / 奖励卡的可点击卡片控件。
class CardWidget : public cocos2d::Node {
public:
    using Callback = std::function<void()>;

    static CardWidget* create(const sbire::CardInfo& card, bool playable, Callback onClick);

    void setSelected(bool selected);
    void setPlayable(bool playable);
    void setOnClick(Callback onClick);

private:
    bool initWith(const sbire::CardInfo& card, bool playable, Callback onClick);
    void refreshVisual();
    void refreshPlayableVisual();

    sbire::CardType cardType_ = sbire::CardType::Attack;
    cocos2d::LayerColor* border_ = nullptr;
    cocos2d::LayerColor* background_ = nullptr;
    cocos2d::LayerColor* disabledOverlay_ = nullptr;
    cocos2d::Sprite* artworkSprite_ = nullptr;
    cocos2d::Label* nameLabel_ = nullptr;
    cocos2d::Label* descriptionLabel_ = nullptr;
    bool playable_ = false;
    bool selected_ = false;
    bool pressed_ = false;
    Callback onClick_;
};

}  // namespace sbireui
