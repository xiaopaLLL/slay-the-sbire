#pragma once

#include "cocos2d.h"
#include "play/GameView.h"

namespace sbireui {
class BattleHUD final : public cocos2d::Node {
public:
    CREATE_FUNC(BattleHUD);
    std::function<void()> leave;
    void refresh(const sbire::play::GameView& displayed, const sbire::play::GameView& latest);
};
}  // namespace sbireui
