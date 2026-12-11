#pragma once

#include <deque>
#include <string>

#include "cocos2d.h"

namespace sbire {
class GameSession;
class BattleEngine;
class Card;
}  // namespace sbire

namespace sbireui {
class Bar;
}

class BattleScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();

    bool init() override;
    void update(float dt) override;

    CREATE_FUNC(BattleScene);

private:
    enum class ResolveVisualState {
        Idle,
        FlyingIn,
        Finishing,
    };

    void buildUi();
    void refresh();
    void refreshHand();
    void refreshQueuePanel();
    void onCardClicked(int index);
    void playCardAt(int index);
    void beginResolveVisual(const sbire::Card& card, const cocos2d::Vec2& startPos);
    void finishActiveCardVisual();
    void clearActiveCardVisual();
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
    cocos2d::Label* queueStatusLabel_ = nullptr;
    cocos2d::Label* energyLabel_ = nullptr;
    cocos2d::Label* pileLabel_ = nullptr;
    cocos2d::Label* logLabel_ = nullptr;
    cocos2d::Label* hintLabel_ = nullptr;
    cocos2d::Node* handLayer_ = nullptr;
    cocos2d::Node* resolveLayer_ = nullptr;
    cocos2d::Node* activeCardNode_ = nullptr;
    sbireui::Bar* enemyHpBar_ = nullptr;
    sbireui::Bar* playerHpBar_ = nullptr;
    cocos2d::MenuItemLabel* endTurnItem_ = nullptr;

    bool transitioning_ = false;
    int pendingClickIndex_ = -1;
    ResolveVisualState visualState_ = ResolveVisualState::Idle;
    float resolveTimer_ = 0.0f;
    std::string activeCardName_;
    std::deque<cocos2d::Vec2> queuedStartPositions_;
};
