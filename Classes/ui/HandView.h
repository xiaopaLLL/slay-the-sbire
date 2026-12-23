#pragma once

#include <functional>
#include <unordered_map>
#include "cocos2d.h"
#include "play/GameView.h"

namespace sbireui {
class CardWidget;

// 按本次入手编号复用控件。两张同名牌、同一张牌重新入手都不会沿用旧选择。
class HandView final : public cocos2d::Node {
public:
    CREATE_FUNC(HandView);
    std::function<void(int)> onClick;
    void refresh(const sbire::play::GameView& view, int selected, bool active);
    int hit(cocos2d::Vec2 point) const;
    CardWidget* take(int token);

private:
    std::unordered_map<int, CardWidget*> widgets_;
};

}  // namespace sbireui
