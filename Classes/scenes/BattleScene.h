#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <string>
#include <unordered_map>
#include <vector>

#include "cocos2d.h"
#include "core/BattleTypes.h"

namespace sbire {
class GameSession;
class BattleEngine;
class Card;
}  // namespace sbire

namespace sbireui {
class Bar;
class BattleBoardView;
class CardWidget;
}  // namespace sbireui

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

    struct UnitCombatSnapshot {
        std::string id;
        int hp = 0;
        int block = 0;
        int poison = 0;
        bool alive = true;
        sbire::IntentKind intentKind = sbire::IntentKind::Unknown;
    };

    struct BattleAnimationSnapshot {
        UnitCombatSnapshot player;
        std::vector<UnitCombatSnapshot> enemies;
    };

    struct QueuedCardVisual {
        std::uint64_t sequenceId = 0;
        std::string cardName;
        cocos2d::Node* node = nullptr;
    };

    void buildUi();
    void buildTopBar();
    void buildBattleStage();
    void buildBottomHandArea();
    void buildSideDrawer();

    void refresh();
    void refreshTopBar();
    void refreshBoard();
    void refreshHand();
    void refreshHandSelectionVisuals();
    void refreshLogLabel(bool force = false);
    void refreshQueuePanel();
    void refreshDrawerButton();

    // 舞台中央半透明结算队列（参考杀戮尖塔 2 居中半透明队列表现）
    void preloadDeckSfx();
    void syncCenterQueueVisuals(const cocos2d::Vec2* newCardStartPos = nullptr,
                                cocos2d::Node* recycledCardNode = nullptr);
    void layoutCenterQueueVisuals(bool animated);
    void clearCenterQueueVisuals();
    void promoteFrontQueueVisual();
    void finishActiveCardVisual();
    void clearActiveCardVisual();

    void toggleDrawer();
    void setDrawerOpen(bool open, bool animated = true);

    BattleAnimationSnapshot captureAnimationSnapshot() const;
    void triggerCardResolveAnimations(const sbire::Card& card, const std::string& targetId,
                                      const BattleAnimationSnapshot& before);
    void triggerEnemyTurnAnimations(const BattleAnimationSnapshot& before);

    int findHandIndexByCard(const sbire::Card* card) const;
    void onCardClicked(const sbire::Card* card);
    void selectCardByPtr(const sbire::Card* card);
    void onPlaySelected(cocos2d::Ref* sender);
    void playSelectedCard(const std::string& targetId);
    void onEnemyClicked(const std::string& enemyId);
    void updateSelectionUi();
    void updateTargeting();
    void clearSelection();
    bool selectedCardNeedsTarget() const;
    void onEndTurn(cocos2d::Ref* sender);
    void onBack(cocos2d::Ref* sender);
    void checkOutcome();
    void onVictoryTransition(float dt);
    void onDefeatTransition(float dt);
    void showHint(const std::string& text);

    sbire::GameSession* session_ = nullptr;
    sbire::BattleEngine* engine_ = nullptr;
    std::uint32_t boardLayoutSeed_ = 1337u;

    // 顶部信息栏控件
    cocos2d::Label* titleLabel_ = nullptr;
    cocos2d::Label* playerNameLabel_ = nullptr;
    cocos2d::Label* playerHpLabel_ = nullptr;
    cocos2d::Label* playerStatusLabel_ = nullptr;
    cocos2d::Label* relicLabel_ = nullptr;
    sbireui::Bar* playerHpBar_ = nullptr;
    cocos2d::LayerColor* drawerToggleBorder_ = nullptr;
    cocos2d::LayerColor* drawerToggleBg_ = nullptr;
    cocos2d::Label* drawerToggleLabel_ = nullptr;

    // 中部 2.5D 战棋舞台
    sbireui::BattleBoardView* boardView_ = nullptr;

    // 右侧弹出式「队列 / 日志」抽屉
    cocos2d::LayerColor* drawerBackdrop_ = nullptr;
    cocos2d::Node* drawerPanel_ = nullptr;
    cocos2d::Label* queueStatusLabel_ = nullptr;
    cocos2d::Label* logLabel_ = nullptr;
    bool drawerOpen_ = false;
    std::size_t lastRenderedLogSize_ = 0;

    // 底部手牌区（按卡牌实例指针复用 CardWidget，避免异步结算时重建手牌吞掉点击）
    cocos2d::Label* energyLabel_ = nullptr;
    cocos2d::Label* pileLabel_ = nullptr;
    cocos2d::Label* hintLabel_ = nullptr;
    cocos2d::Node* handLayer_ = nullptr;
    std::unordered_map<const sbire::Card*, sbireui::CardWidget*> handWidgets_;
    cocos2d::MenuItemLabel* playSelectedItem_ = nullptr;
    cocos2d::MenuItemLabel* endTurnItem_ = nullptr;

    // 舞台中央半透明结算队列表现层（全穿透，不拦截背后棋子与手牌触摸）
    cocos2d::Node* resolveLayer_ = nullptr;
    cocos2d::Node* queueBannerRoot_ = nullptr;
    cocos2d::Label* queueBannerLabel_ = nullptr;
    cocos2d::Node* activeCardNode_ = nullptr;
    std::deque<QueuedCardVisual> queuedCardVisuals_;

    bool transitioning_ = false;
    const sbire::Card* pendingClickCard_ = nullptr;
    std::string pendingEnemyClickId_;
    const sbire::Card* selectedCardPtr_ = nullptr;
    int selectedCardIndex_ = -1;
    ResolveVisualState visualState_ = ResolveVisualState::Idle;
    float resolveTimer_ = 0.0f;
    std::string activeCardName_;
    std::uint64_t activeSequenceId_ = 0;
};
