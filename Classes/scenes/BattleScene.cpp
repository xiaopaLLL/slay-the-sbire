// =============================================================================
// 文件：Classes/scenes/BattleScene.cpp
// 职责：战斗场景实现。
// 说明：创建敌人面板/手牌/日志，处理选牌、目标选择、异步出牌队列和胜负场景切换。
// 调用关系：读取 GameSession::battle()；调用 BattleEngine 的 playCard/resolveNextCard/endTurn。
// =============================================================================

#include "scenes/BattleScene.h"

#include <cstddef>
#include <string>
#include <vector>

#include "core/BattleEngine.h"
#include "core/Card.h"
#include "core/Enemy.h"
#include "core/Relic.h"
#include "run/GameSession.h"
#include "scenes/MainMenuScene.h"
#include "scenes/ResultScene.h"
#include "scenes/RewardScene.h"
#include "services/AudioService.h"
#include "services/GameSettings.h"
#include "ui/Bar.h"
#include "ui/CardWidget.h"
#include "ui/EnemyWidget.h"
#include "ui/Theme.h"

USING_NS_CC;

namespace {

constexpr float kHandSpacing = 124.0f;
constexpr float kHandY = 105.0f;
constexpr float kStageCenterX = sbireui::kWidth / 2.0f;
constexpr float kStageCenterY = 305.0f;
constexpr float kDiscardTargetX = 280.0f;
constexpr float kDiscardTargetY = 48.0f;
constexpr float kCardFlyInDuration = 0.14f;
constexpr float kCardFinishDuration = 0.18f;

Vec2 calcHandCardPosition(int index, int count) {
    const float total = static_cast<float>(count) * kHandSpacing - 6.0f;
    const float startX = sbireui::kWidth / 2.0f - total / 2.0f + 59.0f;
    return Vec2(startX + static_cast<float>(index) * kHandSpacing, kHandY);
}

}  // namespace

// 场景工厂：Director::replaceScene 用它进入战斗。
Scene* BattleScene::createScene() {
    return BattleScene::create();
}

// 场景初始化：从 GameSession 取当前 BattleEngine，构建 UI 并首次刷新。
bool BattleScene::init() {
    if (!Scene::init()) {
        return false;
    }

    session_ = &sbire::GameSession::instance();
    if (!session_->hasBattle()) {
        Director::getInstance()->replaceScene(MainMenuScene::createScene());
        return false;
    }
    engine_ = &session_->battle();// session_->battle() 返回 BattleEngine*，指向当前战斗的引擎实例。

    sbireui::addBackground(this);
    buildUi();
    refresh();
    scheduleUpdate();
    return true;
}

// 创建玩家面板、日志、手牌区、按钮和敌人面板。
void BattleScene::buildUi() {
    auto* title = sbireui::makeLabel("", 28, sbireui::kAccent);
    title->setPosition(Vec2(sbireui::kWidth / 2.0f, 692.0f));
    addChild(title);
    titleLabel_ = title;

    auto* backItem = sbireui::makeButton("← 主菜单", 16, CC_CALLBACK_1(BattleScene::onBack, this),
                                         sbireui::kMuted);
    backItem->setPosition(Vec2(70.0f, 692.0f));
    auto* menu = Menu::create();
    menu->setPosition(Vec2::ZERO);
    addChild(menu);
    menu->addChild(backItem);

    // 玩家面板
    auto* playerPanel = sbireui::makePanel(560.0f, 270.0f, sbireui::kPanel);
    playerPanel->setPosition(Vec2(320.0f, 505.0f));
    addChild(playerPanel);

    playerNameLabel_ = sbireui::makeLabel("", 26, sbireui::kText);
    playerNameLabel_->setPosition(Vec2(320.0f, 600.0f));
    addChild(playerNameLabel_);

    playerHpBar_ = sbireui::Bar::create(480.0f, 22.0f, sbireui::kHeal);
    playerHpBar_->setPosition(Vec2(320.0f, 552.0f));
    addChild(playerHpBar_);

    playerHpLabel_ = sbireui::makeLabel("", 15, sbireui::kText);
    playerHpLabel_->setPosition(Vec2(320.0f, 552.0f));
    addChild(playerHpLabel_);

    playerStatusLabel_ = sbireui::makeLabel("", 17, sbireui::kMuted);
    playerStatusLabel_->setPosition(Vec2(320.0f, 508.0f));
    addChild(playerStatusLabel_);

    relicLabel_ = sbireui::makeWrappedLabel("", 14, 500.0f, sbireui::kBlock);
    relicLabel_->setAnchorPoint(Vec2(0.0f, 1.0f));
    relicLabel_->setPosition(Vec2(70.0f, 470.0f));
    addChild(relicLabel_);

    // 待结算队列面板（与右侧战斗日志面板左右对称）
    auto* queuePanel = sbireui::makePanel(560.0f, 145.0f, sbireui::kPanel);
    queuePanel->setPosition(Vec2(320.0f, 292.0f));
    addChild(queuePanel);

    auto* queueTitle = sbireui::makeLabel("待结算队列", 14, sbireui::kAccent);
    queueTitle->setAnchorPoint(Vec2(0.0f, 1.0f));
    queueTitle->setPosition(Vec2(65.0f, 355.0f));
    addChild(queueTitle);

    queueStatusLabel_ = sbireui::makeWrappedLabel("", 13, 510.0f, sbireui::kMuted);
    queueStatusLabel_->setAnchorPoint(Vec2(0.0f, 1.0f));
    queueStatusLabel_->setPosition(Vec2(65.0f, 334.0f));
    addChild(queueStatusLabel_);

    // 战斗日志
    auto* logPanel = sbireui::makePanel(620.0f, 145.0f, sbireui::kPanel);
    logPanel->setPosition(Vec2(930.0f, 292.0f));
    addChild(logPanel);

    auto* logTitle = sbireui::makeLabel("战斗日志", 14, sbireui::kAccent);
    logTitle->setAnchorPoint(Vec2(0.0f, 1.0f));
    logTitle->setPosition(Vec2(645.0f, 355.0f));
    addChild(logTitle);

    logLabel_ = sbireui::makeWrappedLabel("", 12, 585.0f, sbireui::kMuted);
    logLabel_->setAnchorPoint(Vec2(0.0f, 1.0f));
    logLabel_->setPosition(Vec2(645.0f, 336.0f));
    addChild(logLabel_);

    // 手牌区与结算表现层
    handLayer_ = Node::create();
    handLayer_->setPosition(Vec2::ZERO);
    addChild(handLayer_, 10);

    resolveLayer_ = Node::create();
    resolveLayer_->setPosition(Vec2::ZERO);
    addChild(resolveLayer_, 20);

    energyLabel_ = sbireui::makeLabel("", 18, sbireui::kAccent);
    energyLabel_->setAnchorPoint(Vec2(0.0f, 0.0f));
    energyLabel_->setPosition(Vec2(70.0f, 28.0f));
    addChild(energyLabel_);

    pileLabel_ = sbireui::makeLabel("", 14, sbireui::kMuted);
    pileLabel_->setAnchorPoint(Vec2(0.0f, 0.0f));
    pileLabel_->setPosition(Vec2(200.0f, 32.0f));
    addChild(pileLabel_);

    hintLabel_ = sbireui::makeLabel("点击手牌选中，再点敌人或「打出选中」加入结算队列", 15,
                                    sbireui::kMuted);
    hintLabel_->setPosition(Vec2(640.0f, 205.0f));
    addChild(hintLabel_);

    endTurnItem_ = sbireui::makeButton("结束回合", 24, CC_CALLBACK_1(BattleScene::onEndTurn, this));
    endTurnItem_->setPosition(Vec2(1160.0f, 36.0f));
    menu->addChild(endTurnItem_);

    playSelectedItem_ = sbireui::makeButton("打出选中", 22,
                                            CC_CALLBACK_1(BattleScene::onPlaySelected, this),
                                            sbireui::kMuted);
    playSelectedItem_->setPosition(Vec2(1030.0f, 36.0f));
    playSelectedItem_->setEnabled(false);
    menu->addChild(playSelectedItem_);

    buildEnemyWidgets();
}

// 按敌人数量选择 1/2/3/4+ 布局，为每个敌人创建 EnemyWidget。
void BattleScene::buildEnemyWidgets() {
    const auto& enemies = engine_->state().enemies();
    const int count = static_cast<int>(enemies.size());
    if (count == 0) {
        return;
    }

    struct Layout {
        float x;
        float y;
        float width;
        float height;
    };
    std::vector<Layout> layouts;

    if (count == 1) {
        layouts.push_back({930.0f, 505.0f, 600.0f, 250.0f});
    } else if (count == 2) {
        layouts.push_back({790.0f, 505.0f, 290.0f, 250.0f});
        layouts.push_back({1090.0f, 505.0f, 290.0f, 250.0f});
    } else if (count == 3) {
        layouts.push_back({720.0f, 505.0f, 190.0f, 250.0f});
        layouts.push_back({930.0f, 505.0f, 190.0f, 250.0f});
        layouts.push_back({1140.0f, 505.0f, 190.0f, 250.0f});
    } else {
        const int rows = (count + 1) / 2;
        const float gap = 10.0f;
        const float height = (250.0f - gap * static_cast<float>(rows - 1)) /
                             static_cast<float>(rows);
        for (int i = 0; i < count; ++i) {
            const int row = i / 2;
            const int col = i % 2;
            layouts.push_back({790.0f + static_cast<float>(col) * 300.0f,
                               630.0f - static_cast<float>(row) * (height + gap) - height / 2.0f,
                               290.0f, height});
        }
    }

    for (int i = 0; i < count && i < static_cast<int>(layouts.size()); ++i) {
        const auto& enemy = enemies[static_cast<std::size_t>(i)];
        if (!enemy) {
            continue;
        }
        const Layout& layout = layouts[static_cast<std::size_t>(i)];
        auto* widget = sbireui::EnemyWidget::create(
            *enemy, layout.width, layout.height, [this](const std::string& id) {
                scheduleOnce([this, id](float) { onEnemyClicked(id); }, 0.0f, "enemy-click");
            });
        if (widget == nullptr) {
            continue;
        }
        widget->setPosition(Vec2(layout.x, layout.y));
        addChild(widget);
        enemyWidgets_.push_back(widget);
    }
}

// 每帧驱动异步出牌：FlyingIn 计时 → resolveNextCard() → 下一张/结束回合。
void BattleScene::update(float dt) {
    if (engine_ == nullptr || !engine_->started()) {
        return;
    }

    // 将触摸回调里的点击延迟到帧循环开头处理，避免在 CardWidget 回调中同步销毁手牌控件。
    if (pendingClickIndex_ >= 0) {
        const int clicked = pendingClickIndex_;
        pendingClickIndex_ = -1;
        selectCardAt(clicked);
    }

    const float animScale = sbireui::GameSettings::instance().battleAnimationScale();
    const float flyInDuration = kCardFlyInDuration * animScale;
    const float finishDuration = kCardFinishDuration * animScale;

    if (visualState_ == ResolveVisualState::Finishing) {
        resolveTimer_ += dt;
        if (resolveTimer_ >= finishDuration) {
            clearActiveCardVisual();
            visualState_ = ResolveVisualState::Idle;
            resolveTimer_ = 0.0f;
            refreshQueuePanel();
        }
        return;
    }

    if (transitioning_ || engine_->finished()) {
        return;
    }

    if (visualState_ == ResolveVisualState::FlyingIn) {
        resolveTimer_ += dt;
        if (resolveTimer_ >= flyInDuration) {
            const auto step = engine_->resolveNextCard();
            if (step.battleEnded) {
                queuedStartPositions_.clear();
            }
            if (step.resolved && step.card) {
                sbireui::AudioService::instance().playCardSfx(*step.card);
                showHint("已结算「" + step.card->name() + "」");
            }
            refresh();
            checkOutcome();
            finishActiveCardVisual();
            visualState_ = ResolveVisualState::Finishing;
            resolveTimer_ = 0.0f;
        }
        return;
    }

    // Idle：从引擎待结算队列拉取下一张牌开始飞入表现，或在队列清空后衔接挂起的结束回合。
    if (engine_->hasPendingPlays()) {
        const auto* front = engine_->playQueue().peekFront();
        if (front != nullptr && front->card != nullptr) {
            Vec2 startPos(kStageCenterX, kHandY);
            if (!queuedStartPositions_.empty()) {
                startPos = queuedStartPositions_.front();
                queuedStartPositions_.pop_front();
            }
            beginResolveVisual(*front->card, startPos);
            visualState_ = ResolveVisualState::FlyingIn;
            resolveTimer_ = 0.0f;
            refreshQueuePanel();
        }
        return;
    }

    if (engine_->hasPendingEndTurn()) {
        const auto step = engine_->resolveNextCard();
        if (step.endTurnExecuted) {
            showHint("敌人行动完毕");
            refresh();
            checkOutcome();
        }
    }
}

// 从 BattleState 全量刷新玩家/敌人/手牌/日志/队列面板。
void BattleScene::refresh() {
    const auto& state = engine_->state();

    titleLabel_->setString(session_->encounter().name + " · 第 " + std::to_string(state.turn()) +
                           " 回合");

    playerNameLabel_->setString(state.playerName());
    playerHpLabel_->setString("HP " + std::to_string(state.player().hp()) + "/" +
                              std::to_string(state.player().maxHp()));
    playerHpBar_->setRatio(state.player().maxHp() > 0
                               ? static_cast<float>(state.player().hp()) /
                                     static_cast<float>(state.player().maxHp())
                               : 0.0f);
    playerStatusLabel_->setString("护盾 " + std::to_string(state.player().block()) + "   中毒 " +
                                  std::to_string(state.player().status(sbire::StatusType::Poison)) +
                                  "   回合 " + std::to_string(state.turn()));

    std::string relicText = "遗物：";
    if (state.relics().empty()) {
        relicText += "无";
    }
    for (std::size_t i = 0; i < state.relics().size(); ++i) {
        if (i > 0) {
            relicText += "、";
        }
        relicText += state.relics()[i] ? state.relics()[i]->name() : "?";
    }
    relicLabel_->setString(relicText);

    energyLabel_->setString("能量 " + std::to_string(state.energy()) + "/" +
                            std::to_string(sbire::kEnergyPerTurn));
    pileLabel_->setString("抽牌堆 " + std::to_string(state.deck().drawPileSize()) + "   弃牌堆 " +
                          std::to_string(state.deck().discardPileSize()));

    const auto& log = state.log();
    const int start = log.size() > 6 ? static_cast<int>(log.size()) - 6 : 0;
    std::string logText;
    for (int i = start; i < static_cast<int>(log.size()); ++i) {
        if (!logText.empty()) {
            logText += "\n";
        }
        logText += "· " + log[static_cast<std::size_t>(i)];
    }
    logLabel_->setString(logText);

    refreshQueuePanel();
    refreshEnemyWidgets();
    refreshHand();
    updateSelectionUi();
    updateTargeting();

    if (endTurnItem_ != nullptr) {
        endTurnItem_->setEnabled(state.phase() == sbire::BattlePhase::PlayerTurn &&
                                 !transitioning_ && !engine_->hasPendingEndTurn());
    }

    if (state.phase() == sbire::BattlePhase::Victory) {
        hintLabel_->setString("战斗胜利！");
    } else if (state.phase() == sbire::BattlePhase::Defeat) {
        hintLabel_->setString("战斗失败……");
    }
}

// 显示待结算队列和挂起结束回合，解释“先入先出”的异步出牌。
void BattleScene::refreshQueuePanel() {
    if (queueStatusLabel_ == nullptr || engine_ == nullptr) {
        return;
    }

    const auto& entries = engine_->playQueue().entries();
    const bool animating = visualState_ != ResolveVisualState::Idle;
    const bool hasPendingEnd = engine_->hasPendingEndTurn();

    if (!animating && entries.empty() && !hasPendingEnd) {
        queueStatusLabel_->setTextColor(sbireui::kMuted);
        queueStatusLabel_->setString("空闲（选中手牌并确认即可加入队列，按先入先出依次结算）");
        return;
    }

    queueStatusLabel_->setTextColor(sbireui::kText);
    std::string text;

    if (animating && !activeCardName_.empty()) {
        text += "正在结算：「" + activeCardName_ + "」";
    } else if (!entries.empty() && entries.front().card != nullptr) {
        text += "准备结算：「" + entries.front().card->name() + "」";
    } else if (hasPendingEnd) {
        text += "准备执行：结束回合";
    }

    // FlyingIn 阶段队首元素即当前飞入展示的卡牌，其余为等待队列；
    // Finishing 阶段队首已弹出结算，entries 全部为尚未开始的等待卡牌。
    const std::size_t waitStart = (visualState_ == ResolveVisualState::FlyingIn && !entries.empty())
                                      ? 1
                                      : 0;
    const std::size_t waitingCount = entries.size() > waitStart ? entries.size() - waitStart : 0;

    text += "\n排队等待（" + std::to_string(waitingCount) + " 张）：";
    if (waitingCount == 0) {
        text += "无";
    } else {
        for (std::size_t i = waitStart; i < entries.size(); ++i) {
            if (i > waitStart) {
                text += " → ";
            }
            text += entries[i].card ? entries[i].card->name() : "?";
        }
    }

    if (hasPendingEnd) {
        text += "\n队列末尾：结算完毕后自动结束回合";
    }

    queueStatusLabel_->setString(text);
}

void BattleScene::refreshEnemyWidgets() {
    const auto& enemies = engine_->state().enemies();
    for (std::size_t i = 0; i < enemyWidgets_.size() && i < enemies.size(); ++i) {
        if (enemyWidgets_[i] && enemies[i]) {
            enemyWidgets_[i]->refresh(*enemies[i]);
        }
    }
}

void BattleScene::refreshHand() {
    handLayer_->removeAllChildren();

    const auto& state = engine_->state();
    const auto& hand = state.deck().hand();
    const int count = static_cast<int>(hand.size());
    const bool canQueue = state.phase() == sbire::BattlePhase::PlayerTurn && !transitioning_ &&
                          !engine_->hasPendingEndTurn();

    for (int i = 0; i < count; ++i) {
        const auto& card = hand[static_cast<std::size_t>(i)];
        if (!card) {
            continue;
        }

        const bool playable = canQueue && state.energy() >= card->cost();
        auto* widget =
            sbireui::CardWidget::create(*card, playable, [this, i]() { onCardClicked(i); });
        if (widget == nullptr) {
            continue;
        }
        widget->setSelected(i == selectedCardIndex_);
        widget->setPosition(calcHandCardPosition(i, count));
        handLayer_->addChild(widget);
    }
}

// 手牌点击：只记录待处理下标，实际选中在下一帧 selectCardAt() 执行。
void BattleScene::onCardClicked(int index) {
    if (transitioning_ || pendingClickIndex_ >= 0) {
        return;
    }
    pendingClickIndex_ = index;
}

// 选中/取消卡牌；敌人目标卡要求玩家点击 EnemyWidget 选目标。
void BattleScene::selectCardAt(int index) {
    if (transitioning_ || engine_->state().phase() != sbire::BattlePhase::PlayerTurn ||
        engine_->hasPendingEndTurn()) {
        return;
    }

    const auto& hand = engine_->state().deck().hand();
    if (index < 0 || index >= static_cast<int>(hand.size()) ||
        !hand[static_cast<std::size_t>(index)]) {
        return;
    }

    if (selectedCardIndex_ == index) {
        selectedCardIndex_ = -1;
        showHint("已取消选择");
        refresh();
        return;
    }

    const auto& card = hand[static_cast<std::size_t>(index)];
    if (engine_->state().energy() < card->cost()) {
        showHint("能量不足，无法选择这张牌");
        return;
    }

    selectedCardIndex_ = index;
    if (card->target() == sbire::TargetType::Enemy) {
        showHint("已选中「" + card->name() + "」；点击敌人选择目标");
    } else {
        showHint("已选中「" + card->name() + "」：" + card->description() +
                 "；点击「打出选中」确认");
    }
    refresh();
}

bool BattleScene::selectedCardNeedsTarget() const {
    if (selectedCardIndex_ < 0) {
        return false;
    }
    const auto& hand = engine_->state().deck().hand();
    if (selectedCardIndex_ >= static_cast<int>(hand.size())) {
        return false;
    }
    const auto& card = hand[static_cast<std::size_t>(selectedCardIndex_)];
    return card && card->target() == sbire::TargetType::Enemy;
}

// “打出选中”只处理自己/无目标牌；敌人目标牌必须点敌人。
void BattleScene::onPlaySelected(Ref* /*sender*/) {
    if (transitioning_ || selectedCardIndex_ < 0 || engine_->hasPendingEndTurn()) {
        return;
    }

    if (selectedCardNeedsTarget()) {
        if (engine_->state().aliveEnemies().empty()) {
            showHint("没有可攻击的敌人");
        } else {
            showHint("请点击敌人选择目标");
        }
        return;
    }

    playSelectedCard({});
}

// 调用 BattleEngine::playCard 入队；动画由 update() 逐张结算。
void BattleScene::playSelectedCard(const std::string& targetId) {
    if (transitioning_ || selectedCardIndex_ < 0 || engine_->hasPendingEndTurn()) {
        return;
    }

    const int handIndex = selectedCardIndex_;
    const int handCount = engine_->state().deck().handSize();
    const Vec2 startPos = (handIndex >= 0 && handIndex < handCount)
                              ? calcHandCardPosition(handIndex, handCount)
                              : Vec2(kStageCenterX, kHandY);

    const auto result = engine_->playCard(handIndex, targetId);
    if (!result.ok) {
        showHint("无法出牌：" + result.reason);
        return;
    }

    queuedStartPositions_.push_back(startPos);
    clearSelection();
    showHint("已加入结算队列（待结算 " + std::to_string(engine_->playQueue().size()) + " 张）");
    refresh();
}

// 飞牌表现：创建临时卡牌节点，从手牌位置飞到战场中央。
void BattleScene::beginResolveVisual(const sbire::Card& card, const Vec2& startPos) {
    clearActiveCardVisual();

    activeCardName_ = card.name();
    auto* widget = sbireui::CardWidget::create(card, true, nullptr);
    if (widget == nullptr) {
        return;
    }

    // 表现卡牌仅用于展示，移除其触摸监听，避免阻挡玩家继续点击手牌。
    Director::getInstance()->getEventDispatcher()->removeEventListenersForTarget(widget);
    widget->setCascadeOpacityEnabled(true);
    widget->setPosition(startPos);
    widget->setScale(0.86f);
    resolveLayer_->addChild(widget);
    activeCardNode_ = widget;

    const float flyInDuration =
        kCardFlyInDuration * sbireui::GameSettings::instance().battleAnimationScale();
    auto* flyIn = Spawn::create(EaseCubicActionOut::create(
                                    MoveTo::create(flyInDuration,
                                                   Vec2(kStageCenterX, kStageCenterY))),
                                ScaleTo::create(flyInDuration, 1.08f), nullptr);
    activeCardNode_->runAction(flyIn);
}

// 飞牌结束：销毁临时节点，进入 Finishing 状态。
void BattleScene::finishActiveCardVisual() {
    if (activeCardNode_ == nullptr) {
        return;
    }

    const float finishDuration =
        kCardFinishDuration * sbireui::GameSettings::instance().battleAnimationScale();
    activeCardNode_->stopAllActions();
    auto* exitAnim = Spawn::create(
        EaseCubicActionIn::create(MoveTo::create(finishDuration,
                                                 Vec2(kDiscardTargetX, kDiscardTargetY))),
        ScaleTo::create(finishDuration, 0.45f), FadeOut::create(finishDuration), nullptr);
    activeCardNode_->runAction(exitAnim);
}

void BattleScene::clearActiveCardVisual() {
    if (activeCardNode_ != nullptr) {
        activeCardNode_->removeFromParent();
        activeCardNode_ = nullptr;
    }
    activeCardName_.clear();
}

// 点击敌人：若当前选中的是敌人目标卡，则把 enemyId 传给 playSelectedCard。
void BattleScene::onEnemyClicked(const std::string& enemyId) {
    if (transitioning_ || selectedCardIndex_ < 0 || !selectedCardNeedsTarget() ||
        engine_->hasPendingEndTurn()) {
        return;
    }

    const sbire::Enemy* target = engine_->state().enemy(enemyId);
    if (target == nullptr || !target->alive()) {
        return;
    }

    playSelectedCard(enemyId);
}

// 控制「打出选中」按钮：仅自己/无目标牌可用。
void BattleScene::updateSelectionUi() {
    const auto& state = engine_->state();
    const auto& hand = state.deck().hand();

    if (selectedCardIndex_ >= static_cast<int>(hand.size())) {
        selectedCardIndex_ = -1;
    }

    bool canPlaySelected = false;
    if (selectedCardIndex_ >= 0 && !transitioning_ &&
        state.phase() == sbire::BattlePhase::PlayerTurn && !engine_->hasPendingEndTurn()) {
        const auto& card = hand[static_cast<std::size_t>(selectedCardIndex_)];
        const bool needsTarget = card && card->target() == sbire::TargetType::Enemy;
        // 敌人目标牌必须走“点敌人”流程；「打出选中」只用于自己/无目标牌。
        canPlaySelected = card && !needsTarget && state.energy() >= card->cost();
    }

    if (playSelectedItem_ != nullptr) {
        playSelectedItem_->setEnabled(canPlaySelected);
    }
}

// 敌人目标卡选中时，让所有存活 EnemyWidget 进入可点击高亮状态。
void BattleScene::updateTargeting() {
    const auto& enemies = engine_->state().enemies();
    const bool targeting = selectedCardIndex_ >= 0 && selectedCardNeedsTarget();

    for (std::size_t i = 0; i < enemyWidgets_.size() && i < enemies.size(); ++i) {
        if (enemyWidgets_[i] && enemies[i]) {
            enemyWidgets_[i]->setTargetable(targeting && enemies[i]->alive());
        }
    }
}

// 清除选牌、目标高亮和按钮状态。
void BattleScene::clearSelection() {
    selectedCardIndex_ = -1;
    updateTargeting();
    updateSelectionUi();
}

// 结束回合：先取消选牌，再调用 BattleEngine::endTurn（可能挂起等待队列）。
void BattleScene::onEndTurn(Ref* /*sender*/) {
    if (transitioning_) {
        return;
    }

    clearSelection();

    const auto result = engine_->endTurn();
    if (!result.ok) {
        showHint("无法结束回合：" + result.reason);
        return;
    }

    if (engine_->hasPendingEndTurn()) {
        showHint("已排队：待剩余卡牌结算后结束回合");
    } else {
        showHint("敌人行动完毕");
    }
    refresh();
    checkOutcome();
}

// 胜负检查：胜利/失败后禁用输入，延时切到 RewardScene/ResultScene。
void BattleScene::checkOutcome() {
    const auto phase = engine_->state().phase();
    if (phase == sbire::BattlePhase::Victory && !transitioning_) {
        transitioning_ = true;
        pendingClickIndex_ = -1;
        queuedStartPositions_.clear();
        clearSelection();
        session_->syncBattleHp();
        session_->recordBattleWin();
        refresh();
        hintLabel_->setString("战斗胜利！");
        scheduleOnce(CC_CALLBACK_1(BattleScene::onVictoryTransition, this), 0.9f, "victory");
    } else if (phase == sbire::BattlePhase::Defeat && !transitioning_) {
        transitioning_ = true;
        pendingClickIndex_ = -1;
        queuedStartPositions_.clear();
        clearSelection();
        session_->syncBattleHp();
        refresh();
        hintLabel_->setString("战斗失败……");
        scheduleOnce(CC_CALLBACK_1(BattleScene::onDefeatTransition, this), 1.0f, "defeat");
    }
}

// 胜利场景切换：首领 -> ResultScene(true)，普通/精英 -> RewardScene。
void BattleScene::onVictoryTransition(float /*dt*/) {
    if (session_->encounter().boss) {
        Director::getInstance()->replaceScene(ResultScene::createScene(true));
    } else {
        Director::getInstance()->replaceScene(RewardScene::createScene());
    }
}

// 失败场景切换：ResultScene(false)。
void BattleScene::onDefeatTransition(float /*dt*/) {
    Director::getInstance()->replaceScene(ResultScene::createScene(false));
}

void BattleScene::showHint(const std::string& text) {
    hintLabel_->setString(text);
}

// 主动退出战斗：回主菜单（放弃本局）。
void BattleScene::onBack(Ref* /*sender*/) {
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
