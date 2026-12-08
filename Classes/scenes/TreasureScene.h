#pragma once

#include <string>

#include "cocos2d.h"

class TreasureScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();

    bool init() override;

    CREATE_FUNC(TreasureScene);

private:
    void onPickup(Ref* sender);
    void onLeave(Ref* sender);

    std::string relicId_;
    bool picked_ = false;
    cocos2d::Label* infoLabel_ = nullptr;
    cocos2d::MenuItemLabel* pickupItem_ = nullptr;
    cocos2d::MenuItemLabel* leaveItem_ = nullptr;
};
