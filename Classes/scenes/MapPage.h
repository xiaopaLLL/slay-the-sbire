#pragma once

#include <functional>

#include "cocos2d.h"
#include "play/GameView.h"

class MapPage final : public cocos2d::Node {
public:
    CREATE_FUNC(MapPage);
    void render(const sbire::play::GameView& view, bool enabled, std::function<void(int)> vote);

private:
    void updateScrollPosition();
    cocos2d::Node* mapLayer_ = nullptr;
    cocos2d::LayerColor* scrollThumb_ = nullptr;
    float maxScroll_ = 0;
    float scrollOffset_ = 0;
};
