#pragma once

#include <string>

#include "cocos2d.h"

class MainMenuScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();

    bool init() override;

    CREATE_FUNC(MainMenuScene);

private:
    void rebuildScene();
    void playMascotVoice(const std::string& soundPath, bool rightMascot);
    void onSettings(Ref* sender);
    void onQuit(Ref* sender);

    cocos2d::Node* content_ = nullptr;
    cocos2d::Sprite* leftMascot_ = nullptr;
    cocos2d::Sprite* rightMascot_ = nullptr;
    int laughFrame_ = 0;
    int shiranuiFrame_ = 0;
    int voiceToggle_ = 0;
    bool settingsOpen_ = false;
};
