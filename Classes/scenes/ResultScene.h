#pragma once

#include "cocos2d.h"

class ResultScene : public cocos2d::Scene {
public:
    static ResultScene* createScene(bool victory);

    bool initWithVictory(bool victory);

private:
    void onRestart(Ref* sender);
    void onMenu(Ref* sender);

    bool victory_ = false;
};
