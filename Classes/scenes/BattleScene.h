#pragma once

#include <deque>
#include <string>
#include <vector>

#include "cocos2d.h"

namespace sbire {
class GameSession;
class BattleEngine;
class Card;
}  // namespace sbire

namespace sbireui {
class Bar;
class EnemyWidget;
}  // namespace sbireui

class BattleScene : public cocos2d::Scene {
public:
    static cocos2d::Scene* createScene();

    bool init() override;
    void update(float dt) override;

    CREATE_FUNC(BattleScene);

private:
    // 仅描述画面。能否继续出牌还要看引擎阶段与挂起的结束回合请求。
    enum class ResolveVisualState {
        Idle,       // 下一帧检查队首或结束回合请求。
        FlyingIn,   // 正在展示队首，尚未扣血或加盾。
        Finishing,  // 这一张已出队，等待画面退场。
    };

    void buildUi();
    void buildEnemyWidgets();
    void refresh();
    void refreshHand();
    void refreshQueuePanel();
    void refreshEnemyWidgets();
    void onCardClicked(int index);
    void selectCardAt(int index);
    void onPlaySelected(Ref* sender);
    void playSelectedCard(const std::string& targetId);
    void onEnemyClicked(const std::string& enemyId);
    void updateSelectionUi();
    void updateTargeting();
    void clearSelection();
    bool selectedCardNeedsTarget() const;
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
    std::vector<sbireui::EnemyWidget*> enemyWidgets_;
    sbireui::Bar* playerHpBar_ = nullptr;
    cocos2d::MenuItemLabel* playSelectedItem_ = nullptr;
    cocos2d::MenuItemLabel* endTurnItem_ = nullptr;

    bool transitioning_ = false;
    int pendingClickIndex_ = -1;
    int selectedCardIndex_ = -1;
    ResolveVisualState visualState_ = ResolveVisualState::Idle;
    float resolveTimer_ = 0.0f;
    std::string activeCardName_;
    // 按成功入队顺序记录手牌坐标，开始飞入就取走一个，长度可能与引擎队列不同。
    std::deque<cocos2d::Vec2> queuedStartPositions_;
};
