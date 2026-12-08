#pragma once

#include "cocos2d.h"

class RestScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();

    bool init() override;

    CREATE_FUNC(RestScene);

private:
    void onRest(Ref* sender);
    void onLeave(Ref* sender);
};
