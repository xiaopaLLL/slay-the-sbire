#pragma once

#include <string>

#include "cocos2d.h"

class RewardScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();

    bool init() override;

    CREATE_FUNC(RewardScene);

private:
    void chooseCard(const std::string& id);
    void skip(Ref* sender);
    void onContinue(Ref* sender);
    void finishChoice(const std::string& message);
    void grantEliteRelic();

    // 候选与领取资格保存在 GameSession。场景只记录展示结果和按钮状态。
    std::string acquiredRelic_;
    bool chosen_ = false;
    cocos2d::Node* cardLayer_ = nullptr;
    cocos2d::Label* infoLabel_ = nullptr;
    cocos2d::Label* deckInfoLabel_ = nullptr;
    cocos2d::MenuItemLabel* continueItem_ = nullptr;
};
