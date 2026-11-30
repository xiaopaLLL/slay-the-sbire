#pragma once

#include "cocos2d.h"

#include "core/BattleEngine.h"

class BattleScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();

    bool init() override;

    CREATE_FUNC(BattleScene);

private:
    void refresh();
    void onPlayFirst(Ref* sender);
    void onEndTurn(Ref* sender);
    void onBack(Ref* sender);

    ember::BattleEngine engine_;
    cocos2d::Label* enemyLabel_ = nullptr;
    cocos2d::Label* playerLabel_ = nullptr;
    cocos2d::Label* handLabel_ = nullptr;
    cocos2d::Label* statusLabel_ = nullptr;
};
