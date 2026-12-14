#pragma once

#include <string>
#include "cocos2d.h"

namespace sbire {
class GameSession;
class BattleEngine;
class Card;
}

namespace sbireui {
class BattleHUD;
class BattleBoardView;
class HandView;
class QueueView;
class BattleLogView;
}

// 战斗场景连接玩家输入、规则引擎和界面组件。
class BattleScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();
    bool init() override;
    CREATE_FUNC(BattleScene);

private:
    // 初始化
    void buildUI();
    void bindEvents();
    void preloadDeckSfx();

    // 玩家操作
    bool canOperate() const;
    void selectCard(const sbire::Card* card);
    void playCard(const std::string& targetId = "");
    void endTurn();

    // 战斗结算
    void processQueue();
    void resolveCard();
    void resolveEndTurn();

    // 界面刷新
    void refresh();
    void refreshSelection();
    void refreshQueue();

    // 场景切换
    bool checkBattleEnd();
    void leaveBattle();
    void backToMenu();

    // 会话持有引擎，场景只在本场战斗期间使用它。
    sbire::GameSession* session_ = nullptr;
    sbire::BattleEngine* engine_ = nullptr;

    sbireui::BattleHUD* hud_ = nullptr;
    sbireui::BattleBoardView* board_ = nullptr;
    sbireui::HandView* hand_ = nullptr;
    sbireui::QueueView* queue_ = nullptr;
    sbireui::BattleLogView* logView_ = nullptr;
    bool transitioning_ = false;
};
