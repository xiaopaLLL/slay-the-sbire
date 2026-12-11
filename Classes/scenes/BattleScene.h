#pragma once

#include "cocos2d.h"

namespace sbire {
class GameSession;
class BattleEngine;
}  // namespace sbire

namespace sbireui {
class Bar;
}

class BattleScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();

    bool init() override;

    CREATE_FUNC(BattleScene);

private:
    void buildUi();
    void refresh();
    void refreshHand();
    void onCardClicked(int index);
    void selectCardAt(int index);
    void onPlaySelected(Ref* sender);
    void playSelectedCard(const std::string& targetId);
    void updateSelectionUi();
    void onEndTurn(Ref* sender);
    void onBack(Ref* sender);
    void checkOutcome();
    void onVictoryTransition(float dt);
    void onDefeatTransition(float dt);
    void showHint(const std::string& text);

    sbire::GameSession* session_ = nullptr;
    sbire::BattleEngine* engine_ = nullptr;

    cocos2d::Label* titleLabel_ = nullptr;
    cocos2d::Label* enemyNameLabel_ = nullptr;
    cocos2d::Label* enemyHpLabel_ = nullptr;
    cocos2d::Label* enemyStatusLabel_ = nullptr;
    cocos2d::Label* intentLabel_ = nullptr;
    cocos2d::Label* playerNameLabel_ = nullptr;
    cocos2d::Label* playerHpLabel_ = nullptr;
    cocos2d::Label* playerStatusLabel_ = nullptr;
    cocos2d::Label* relicLabel_ = nullptr;
    cocos2d::Label* energyLabel_ = nullptr;
    cocos2d::Label* pileLabel_ = nullptr;
    cocos2d::Label* logLabel_ = nullptr;
    cocos2d::Label* hintLabel_ = nullptr;
    cocos2d::Node* handLayer_ = nullptr;
    sbireui::Bar* enemyHpBar_ = nullptr;
    sbireui::Bar* playerHpBar_ = nullptr;
    cocos2d::MenuItemLabel* playSelectedItem_ = nullptr;
    cocos2d::MenuItemLabel* endTurnItem_ = nullptr;
    bool transitioning_ = false;
    bool pendingUi_ = false;
    int selectedCardIndex_ = -1;
};
