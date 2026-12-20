#include "ui/CoopBattleView.h"

#include <new>
#include <string>

#include "core/BattleEngine.h"
#include "core/BattleState.h"
#include "core/Card.h"
#include "data/CharacterLibrary.h"
#include "ui/BattleBoardView.h"
#include "ui/BattleHUD.h"
#include "ui/BattleLogView.h"
#include "ui/DeckDialog.h"
#include "ui/HandView.h"
#include "ui/QueueView.h"
#include "ui/Theme.h"
#include "ui/UnitViewData.h"

namespace sbireui {
using namespace cocos2d;

CoopBattleView* CoopBattleView::create(sbire::BattleEngine* engine, int seat, int role,
                                       const std::string& encounterName) {
    auto* view = new (std::nothrow) CoopBattleView();
    if (view && view->initWith(engine, seat, role, encounterName)) {
        view->autorelease();
        return view;
    }
    CC_SAFE_DELETE(view);
    return nullptr;
}

bool CoopBattleView::initWith(sbire::BattleEngine* engine, int seat, int role,
                              const std::string& encounterName) {
    if (!Node::init() || engine == nullptr) {
        return false;
    }
    engine_ = engine;
    seat_ = seat;
    role_ = role;
    encounterName_ = encounterName;

    board_ = BattleBoardView::create(kWidth, 432.0f);
    board_->setPosition(0.0f, 220.0f);
    addChild(board_, 5);

    hud_ = BattleHUD::create();
    addChild(hud_, 15);
    hand_ = HandView::create();
    hud_->addChild(hand_, 1);

    queue_ = QueueView::create();
    addChild(queue_, 35);
    logView_ = BattleLogView::create();
    addChild(logView_, 50);

    hand_->onClick = [this](const sbire::Card* card) { selectCard(card); };
    board_->onEnemyClick = [this](const std::string& id) { playCard(id); };
    hud_->onPlay = [this]() { playCard(); };
    hud_->onEndTurn = [this]() { endTurn(); };
    hud_->onBack = [this]() {
        if (onLeave) {
            onLeave();
        }
    };
    hud_->onDeck = [this]() { showDeck(); };

    refresh();
    return true;
}

bool CoopBattleView::canOperate() const {
    if (engine_ == nullptr || !engine_->started() || pending_) {
        return false;
    }
    if (canSubmit && !canSubmit()) {
        return false;
    }
    const auto& state = engine_->state();
    if (state.phase() != sbire::BattlePhase::PlayerTurn || seat_ < 0 ||
        seat_ >= state.playerCount()) {
        return false;
    }
    const auto& player = state.participant(seat_);
    return player.actor.alive() && !player.ended;
}

void CoopBattleView::selectCard(const sbire::Card* card) {
    if (!canOperate() || card == nullptr) {
        return;
    }
    const auto& player = engine_->state().participant(seat_);
    if (hand_->selected() == card) {
        hand_->select(nullptr);
        hud_->showHint("已取消选择");
    } else if (player.energy < card->cost()) {
        hud_->showHint("能量不足，无法选择这张牌");
        return;
    } else {
        hand_->select(card);
        if (card->target() == sbire::TargetType::Enemy) {
            hud_->showHint("已选中「" + card->name() + "」，点击敌方棋子选择目标");
        } else {
            hud_->showHint("已选中「" + card->name() + "」，点击「打出选中」确认");
        }
    }
    refreshSelection();
}

void CoopBattleView::playCard(const std::string& targetId) {
    if (!canOperate() || hand_->selected() == nullptr) {
        return;
    }
    const auto& state = engine_->state();
    const int handIndex = hand_->selectedIndexForSeat(state, seat_);
    if (handIndex < 0) {
        return;
    }
    const auto& card = state.participant(seat_).deck.hand()[static_cast<std::size_t>(handIndex)];
    if (card && card->target() == sbire::TargetType::Enemy && targetId.empty()) {
        hud_->showHint("请点击敌方棋子选择目标");
        return;
    }
    sbire::coop::Action action;
    action.kind = sbire::coop::ActionKind::PlayCard;
    action.seat = seat_;
    action.handToken = state.participant(seat_).deck.entryAt(handIndex);
    action.targetId = targetId;
    if (onAction) {
        onAction(action);
    }
    hand_->select(nullptr);
    hud_->showHint("已提交出牌");
    refreshSelection();
}

void CoopBattleView::endTurn() {
    if (!canOperate()) {
        return;
    }
    sbire::coop::Action action;
    action.kind = sbire::coop::ActionKind::EndTurn;
    action.seat = seat_;
    if (onAction) {
        onAction(action);
    }
    hand_->select(nullptr);
    hud_->showHint("已提交结束行动");
    refreshSelection();
}

void CoopBattleView::refreshSelection() {
    if (engine_ == nullptr || !engine_->started()) {
        return;
    }
    const auto& state = engine_->state();
    hand_->refreshForSeat(state, seat_, canOperate());
    const auto* card = hand_->selected();
    const bool enough = card && state.participant(seat_).energy >= card->cost();
    const bool ready = canOperate() && enough;
    const bool needsTarget = card && card->target() == sbire::TargetType::Enemy;
    board_->setEnemyTargeting(ready && needsTarget);
    hud_->setPlayEnabled(ready && !needsTarget);
}

void CoopBattleView::refreshQueue() {
    if (engine_ == nullptr) {
        return;
    }
    queue_->refresh(engine_->playQueue(), engine_->hasPendingEndTurn());
    logView_->refresh(*engine_, *queue_);
}

void CoopBattleView::refresh() {
    if (engine_ == nullptr || !engine_->started()) {
        return;
    }
    const auto& state = engine_->state();
    hud_->refreshForSeat(state, seat_, encounterName_);
    board_->refresh(makeUnitViewsForCoop(state, false));
    refreshSelection();
    refreshQueue();

    if (engine_->finished()) {
        hud_->showHint(state.phase() == sbire::BattlePhase::Victory ? "战斗胜利" : "战斗失败");
        hud_->setPlayEnabled(false);
        hud_->setEndTurnEnabled(false);
        return;
    }

    const auto& player = state.participant(seat_);
    if (pending_) {
        hud_->showHint("等待房主确认");
    } else if (!player.actor.alive()) {
        hud_->showHint("已倒下，等待队友");
    } else if (player.ended) {
        hud_->showHint("已结束行动，等待队友");
    } else if (!message_.empty()) {
        hud_->showHint(message_);
    } else {
        hud_->showHint("点击手牌选中，再点敌人棋子或「打出选中」");
    }
    hud_->setEndTurnEnabled(canOperate());
}

void CoopBattleView::setPending(bool pending) {
    if (pending_ == pending) {
        return;
    }
    pending_ = pending;
    refreshSelection();
    hud_->setEndTurnEnabled(canOperate());
    if (engine_ && engine_->started() && !engine_->finished()) {
        if (pending) {
            hud_->showHint("等待房主确认");
        } else if (message_.empty()) {
            hud_->showHint("点击手牌选中，再点敌人棋子或「打出选中」");
        }
    }
}

void CoopBattleView::setMessage(const std::string& message) {
    message_ = message;
    if (hud_ != nullptr && !message.empty() && !engine_->finished()) {
        hud_->showHint(message);
    }
}

void CoopBattleView::showDeck() {
    if (role_ < 0 || role_ > 1) {
        return;
    }
    const auto& character = sbire::characterDef(static_cast<sbire::CharacterId>(role_));
    addChild(DeckDialog::create(character.startingDeck), 100);
}

}  // namespace sbireui
