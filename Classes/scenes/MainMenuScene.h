#pragma once

#include "cocos2d.h"

class MainMenuScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();

    bool init() override;

    CREATE_FUNC(MainMenuScene);

private:
    void onStart(Ref* sender);
    void onStartDancer(Ref* sender);
    void onSettings(Ref* sender);
    void onQuit(Ref* sender);

    bool settingsOpen_ = false;
};
