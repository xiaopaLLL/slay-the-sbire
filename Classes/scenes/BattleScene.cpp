#include "scenes/BattleScene.h"

#include <cstddef>
#include <string>
#include <vector>

#include "core/BattleEngine.h"
#include "core/Card.h"
#include "core/Relic.h"
#include "run/GameSession.h"
#include "scenes/MainMenuScene.h"
#include "scenes/ResultScene.h"
#include "scenes/RewardScene.h"
#include "ui/Bar.h"
#include "ui/CardWidget.h"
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

Scene* BattleScene::createScene() {
    return BattleScene::create();
}

bool BattleScene::init() {
    if (!Scene::init()) {
        return false;
    }

    session_ = &sbire::GameSession::instance();
    if (!session_->hasBattle()) {
        Director::getInstance()->replaceScene(MainMenuScene::createScene());
        return false;
    }
    engine_ = &session_->battle();

    sbireui::addBackground(this);
    buildUi();
    refresh();
    scheduleUpdate();
    return true;
}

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

    // 敌人面板
    auto* enemyPanel = sbireui::makePanel(620.0f, 270.0f, sbireui::kPanel);
    enemyPanel->setPosition(Vec2(930.0f, 505.0f));
    addChild(enemyPanel);

    enemyNameLabel_ = sbireui::makeLabel("", 26, sbireui::kText);
    enemyNameLabel_->setPosition(Vec2(930.0f, 600.0f));
    addChild(enemyNameLabel_);

    enemyHpBar_ = sbireui::Bar::create(540.0f, 22.0f, sbireui::kDanger);
    enemyHpBar_->setPosition(Vec2(930.0f, 552.0f));
    addChild(enemyHpBar_);

    enemyHpLabel_ = sbireui::makeLabel("", 15, sbireui::kText);
    enemyHpLabel_->setPosition(Vec2(930.0f, 552.0f));
    addChild(enemyHpLabel_);

    enemyStatusLabel_ = sbireui::makeLabel("", 17, sbireui::kMuted);
    enemyStatusLabel_->setPosition(Vec2(930.0f, 508.0f));
    addChild(enemyStatusLabel_);

    intentLabel_ = sbireui::makeLabel("", 21, sbireui::kAccent);
    intentLabel_->setPosition(Vec2(930.0f, 455.0f));
    addChild(intentLabel_);

    auto* intentHint = sbireui::makeLabel("敌人意图（行动前可见）", 12, sbireui::kMuted);
    intentHint->setPosition(Vec2(930.0f, 425.0f));
    addChild(intentHint);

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

    hintLabel_ = sbireui::makeLabel("点击手牌加入结算队列；结算期间可继续连打", 15, sbireui::kMuted);
    hintLabel_->setPosition(Vec2(640.0f, 205.0f));
    addChild(hintLabel_);

    endTurnItem_ = sbireui::makeButton("结束回合", 24, CC_CALLBACK_1(BattleScene::onEndTurn, this));
    endTurnItem_->setPosition(Vec2(1160.0f, 36.0f));
    menu->addChild(endTurnItem_);
}

void BattleScene::update(float dt) {
    if (engine_ == nullptr || !engine_->started()) {
        return;
    }

    // 将触摸回调里的点击延迟到帧循环开头处理，避免在 CardWidget 回调中同步销毁手牌控件。
    if (pendingClickIndex_ >= 0) {
        const int clicked = pendingClickIndex_;
        pendingClickIndex_ = -1;
        playCardAt(clicked);
    }

    if (visualState_ == ResolveVisualState::Finishing) {
        resolveTimer_ += dt;
        if (resolveTimer_ >= kCardFinishDuration) {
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
        if (resolveTimer_ >= kCardFlyInDuration) {
            const auto step = engine_->resolveNextCard();
            if (step.battleEnded) {
                queuedStartPositions_.clear();
            }
            if (step.resolved && step.card) {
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

void BattleScene::refresh() {
    const auto& state = engine_->state();

    titleLabel_->setString(session_->encounter().name + " · 第 " + std::to_string(state.turn()) +
                           " 回合");

    enemyNameLabel_->setString(state.enemy().name());
    enemyHpLabel_->setString("HP " + std::to_string(state.enemy().hp()) + "/" +
                             std::to_string(state.enemy().maxHp()));
    enemyHpBar_->setRatio(state.enemy().maxHp() > 0 ? static_cast<float>(state.enemy().hp()) /
                                                          static_cast<float>(state.enemy().maxHp())
                                                    : 0.0f);
    enemyStatusLabel_->setString("护盾 " + std::to_string(state.enemy().block()) + "   中毒 " +
                                 std::to_string(state.enemy().status(sbire::StatusType::Poison)) +
                                 "   力量 " +
                                 std::to_string(state.enemy().status(sbire::StatusType::Strength)));
    intentLabel_->setString("意图：" + state.enemy().intent().describe(
                                           state.enemy().status(sbire::StatusType::Strength)));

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
    refreshHand();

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

void BattleScene::refreshQueuePanel() {
    if (queueStatusLabel_ == nullptr || engine_ == nullptr) {
        return;
    }

    const auto& entries = engine_->playQueue().entries();
    const bool animating = visualState_ != ResolveVisualState::Idle;
    const bool hasPendingEnd = engine_->hasPendingEndTurn();

    if (!animating && entries.empty() && !hasPendingEnd) {
        queueStatusLabel_->setTextColor(sbireui::kMuted);
        queueStatusLabel_->setString("空闲（可连续点击手牌加入队列，按先入先出依次结算）");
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
        widget->setPosition(calcHandCardPosition(i, count));
        handLayer_->addChild(widget);
    }
}

void BattleScene::onCardClicked(int index) {
    if (transitioning_ || pendingClickIndex_ >= 0) {
        return;
    }
    pendingClickIndex_ = index;
}

void BattleScene::playCardAt(int index) {
    if (transitioning_ || engine_->state().phase() != sbire::BattlePhase::PlayerTurn) {
        return;
    }

    const int handCount = engine_->state().deck().handSize();
    const Vec2 startPos = (index >= 0 && index < handCount)
                              ? calcHandCardPosition(index, handCount)
                              : Vec2(kStageCenterX, kHandY);

    const auto result = engine_->playCard(index, "enemy");
    if (!result.ok) {
        showHint("无法出牌：" + result.reason);
        return;
    }

    queuedStartPositions_.push_back(startPos);
    showHint("已加入结算队列（待结算 " + std::to_string(engine_->playQueue().size()) + " 张）");
    refresh();
}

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

    auto* flyIn = Spawn::create(EaseCubicActionOut::create(
                                    MoveTo::create(kCardFlyInDuration,
                                                   Vec2(kStageCenterX, kStageCenterY))),
                                ScaleTo::create(kCardFlyInDuration, 1.08f), nullptr);
    activeCardNode_->runAction(flyIn);
}

void BattleScene::finishActiveCardVisual() {
    if (activeCardNode_ == nullptr) {
        return;
    }

    activeCardNode_->stopAllActions();
    auto* exitAnim = Spawn::create(
        EaseCubicActionIn::create(MoveTo::create(kCardFinishDuration,
                                                 Vec2(kDiscardTargetX, kDiscardTargetY))),
        ScaleTo::create(kCardFinishDuration, 0.45f), FadeOut::create(kCardFinishDuration), nullptr);
    activeCardNode_->runAction(exitAnim);
}

void BattleScene::clearActiveCardVisual() {
    if (activeCardNode_ != nullptr) {
        activeCardNode_->removeFromParent();
        activeCardNode_ = nullptr;
    }
    activeCardName_.clear();
}

void BattleScene::onEndTurn(Ref* /*sender*/) {
    if (transitioning_) {
        return;
    }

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

void BattleScene::checkOutcome() {
    const auto phase = engine_->state().phase();
    if (phase == sbire::BattlePhase::Victory && !transitioning_) {
        transitioning_ = true;
        pendingClickIndex_ = -1;
        queuedStartPositions_.clear();
        session_->syncBattleHp();
        session_->recordBattleWin();
        refresh();
        hintLabel_->setString("战斗胜利！");
        scheduleOnce(CC_CALLBACK_1(BattleScene::onVictoryTransition, this), 0.9f, "victory");
    } else if (phase == sbire::BattlePhase::Defeat && !transitioning_) {
        transitioning_ = true;
        pendingClickIndex_ = -1;
        queuedStartPositions_.clear();
        session_->syncBattleHp();
        refresh();
        hintLabel_->setString("战斗失败……");
        scheduleOnce(CC_CALLBACK_1(BattleScene::onDefeatTransition, this), 1.0f, "defeat");
    }
}

void BattleScene::onVictoryTransition(float /*dt*/) {
    if (session_->encounter().boss) {
        Director::getInstance()->replaceScene(ResultScene::createScene(true));
    } else {
        Director::getInstance()->replaceScene(RewardScene::createScene());
    }
}

void BattleScene::onDefeatTransition(float /*dt*/) {
    Director::getInstance()->replaceScene(ResultScene::createScene(false));
}

void BattleScene::showHint(const std::string& text) {
    hintLabel_->setString(text);
}

void BattleScene::onBack(Ref* /*sender*/) {
    Director::getInstance()->replaceScene(MainMenuScene::createScene());
}
