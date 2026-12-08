#pragma once

#include <string>
#include <vector>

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

    std::vector<std::string> choices_;
    std::string eliteRelic_;
    std::string acquiredRelic_;
    bool chosen_ = false;
    cocos2d::Node* cardLayer_ = nullptr;
    cocos2d::Label* infoLabel_ = nullptr;
    cocos2d::Label* deckInfoLabel_ = nullptr;
    cocos2d::MenuItemLabel* continueItem_ = nullptr;
};
