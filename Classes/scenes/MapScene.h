#pragma once

#include "cocos2d.h"

class MapScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();

    bool init() override;

    CREATE_FUNC(MapScene);

private:
    void onNodeClicked(int nodeId);
    void onBack(Ref* sender);
};
