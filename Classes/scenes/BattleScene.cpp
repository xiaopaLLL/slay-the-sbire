#include "scenes/BattleScene.h"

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

    // 手牌区
    handLayer_ = Node::create();
    handLayer_->setPosition(Vec2::ZERO);
    addChild(handLayer_, 10);

    energyLabel_ = sbireui::makeLabel("", 18, sbireui::kAccent);
    energyLabel_->setAnchorPoint(Vec2(0.0f, 0.0f));
    energyLabel_->setPosition(Vec2(70.0f, 28.0f));
    addChild(energyLabel_);

    pileLabel_ = sbireui::makeLabel("", 14, sbireui::kMuted);
    pileLabel_->setAnchorPoint(Vec2(0.0f, 0.0f));
    pileLabel_->setPosition(Vec2(200.0f, 32.0f));
    addChild(pileLabel_);

    hintLabel_ = sbireui::makeLabel("点击手牌选中，再点「打出选中」", 15, sbireui::kMuted);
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

    refreshHand();
    updateSelectionUi();

    if (endTurnItem_ != nullptr) {
        endTurnItem_->setEnabled(state.phase() == sbire::BattlePhase::PlayerTurn &&
                                 !transitioning_);
    }

    if (state.phase() == sbire::BattlePhase::Victory) {
        hintLabel_->setString("战斗胜利！");
    } else if (state.phase() == sbire::BattlePhase::Defeat) {
        hintLabel_->setString("战斗失败……");
    }
}

void BattleScene::refreshHand() {
    handLayer_->removeAllChildren();

    const auto& state = engine_->state();
    const auto& hand = state.deck().hand();
    const int count = static_cast<int>(hand.size());
    const float spacing = 124.0f;
    const float total = static_cast<float>(count) * spacing - 6.0f;
    const float startX = sbireui::kWidth / 2.0f - total / 2.0f + 59.0f;

    for (int i = 0; i < count; ++i) {
        const auto& card = hand[static_cast<std::size_t>(i)];
        if (!card) {
            continue;
        }

        const bool playable = state.phase() == sbire::BattlePhase::PlayerTurn && !transitioning_ &&
                              state.energy() >= card->cost();
        auto* widget =
            sbireui::CardWidget::create(*card, playable, [this, i]() { onCardClicked(i); });
        if (widget == nullptr) {
            continue;
        }
        widget->setSelected(i == selectedCardIndex_);
        widget->setPosition(Vec2(startX + static_cast<float>(i) * spacing, 105.0f));
        handLayer_->addChild(widget);
    }
}

void BattleScene::onCardClicked(int index) {
    if (pendingUi_ || transitioning_) {
        return;
    }
    pendingUi_ = true;

    // 延迟到下一帧：避免在卡牌自己的触摸回调里销毁手牌控件。
    scheduleOnce(
        [this, index](float) {
            pendingUi_ = false;
            selectCardAt(index);
        },
        0.0f, "card-select");
}

void BattleScene::selectCardAt(int index) {
    if (transitioning_ || engine_->state().phase() != sbire::BattlePhase::PlayerTurn) {
        return;
    }

    const auto& hand = engine_->state().deck().hand();
    if (index < 0 || index >= static_cast<int>(hand.size()) || !hand[static_cast<std::size_t>(index)]) {
        return;
    }

    // 再次点击同一张牌 = 取消选择。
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
    showHint("已选中「" + card->name() + "」：" + card->description() +
             "；点击「打出选中」确认");
    refresh();
}

void BattleScene::onPlaySelected(Ref* /*sender*/) {
    if (transitioning_ || selectedCardIndex_ < 0) {
        return;
    }

    const auto& hand = engine_->state().deck().hand();
    if (selectedCardIndex_ >= static_cast<int>(hand.size())) {
        selectedCardIndex_ = -1;
        refresh();
        return;
    }

    const auto card = hand[static_cast<std::size_t>(selectedCardIndex_)];
    if (!card) {
        selectedCardIndex_ = -1;
        refresh();
        return;
    }

    std::string targetId;
    if (card->target() == sbire::TargetType::Enemy) {
        // 当前版本只有一个敌人，自动锁定；多敌人版本会改成点击敌人选择。
        targetId = engine_->state().enemy().id();
    }

    playSelectedCard(targetId);
}

void BattleScene::playSelectedCard(const std::string& targetId) {
    if (transitioning_ || selectedCardIndex_ < 0) {
        return;
    }

    const int handIndex = selectedCardIndex_;
    const auto result = engine_->playCard(handIndex, targetId);
    if (!result.ok) {
        showHint("无法出牌：" + result.reason);
        return;
    }

    selectedCardIndex_ = -1;
    showHint("已打出");
    refresh();
    checkOutcome();
}

void BattleScene::updateSelectionUi() {
    const auto& state = engine_->state();
    const auto& hand = state.deck().hand();

    if (selectedCardIndex_ >= static_cast<int>(hand.size())) {
        selectedCardIndex_ = -1;
    }

    bool canPlaySelected = false;
    if (selectedCardIndex_ >= 0 && !transitioning_ &&
        state.phase() == sbire::BattlePhase::PlayerTurn) {
        const auto& card = hand[static_cast<std::size_t>(selectedCardIndex_)];
        canPlaySelected = card && state.energy() >= card->cost();
    }

    if (playSelectedItem_ != nullptr) {
        playSelectedItem_->setEnabled(canPlaySelected);
    }
}

void BattleScene::onEndTurn(Ref* /*sender*/) {
    if (transitioning_) {
        return;
    }

    selectedCardIndex_ = -1;

    const auto result = engine_->endTurn();
    if (!result.ok) {
        showHint("无法结束回合：" + result.reason);
        return;
    }

    showHint("敌人行动完毕");
    refresh();
    checkOutcome();
}

void BattleScene::checkOutcome() {
    const auto phase = engine_->state().phase();
    if (phase == sbire::BattlePhase::Victory && !transitioning_) {
        transitioning_ = true;
        session_->syncBattleHp();
        session_->recordBattleWin();
        refresh();
        hintLabel_->setString("战斗胜利！");
        scheduleOnce(CC_CALLBACK_1(BattleScene::onVictoryTransition, this), 0.9f, "victory");
    } else if (phase == sbire::BattlePhase::Defeat && !transitioning_) {
        transitioning_ = true;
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
