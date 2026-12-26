#pragma once

#include "cocos2d.h"

// 单人选角色场景：复用双人大厅的角色卡与选角条，选定后进入 GameScene::solo。
class SoloSelectScene final : public cocos2d::Scene {
public:
    CREATE_FUNC(SoloSelectScene);
    bool init() override;
    void update(float dt) override;
    void onExit() override;

private:
    void rebuild();
    void selectRole(int role);
    void showDeck();
    void startRun();
    void returnToMenu();

    cocos2d::Node* content_ = nullptr;
    int selectedRole_ = -1;
    bool dirty_ = true;
    bool deckOpen_ = false;
    bool leaving_ = false;
};
