#pragma once

#include "cocos2d.h"

class MapScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();

    bool init() override;
    void onExit() override;

    CREATE_FUNC(MapScene);

private:
    void onNodeClicked(int nodeId);
    void onBack(Ref* sender);
    void updateScrollPosition();
    bool isNodeVisible(int nodeId) const;

    cocos2d::Node* mapLayer_ = nullptr;
    cocos2d::LayerColor* scrollThumb_ = nullptr;
    cocos2d::EventListenerMouse* mouseListener_ = nullptr;

    float scrollOffset_ = 0.0f;
    float maxScroll_ = 0.0f;
    float viewportBottom_ = 100.0f;
    float viewportTop_ = 560.0f;
    float rowGap_ = 74.0f;
    float baseY_ = 40.0f;
    float mapLeft_ = 100.0f;
    float mapWidth_ = 1080.0f;
    bool deckOpen_ = false;
};
