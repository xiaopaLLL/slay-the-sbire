#include "ui/BattlePage.h"

#include <algorithm>
#include <utility>

#include "data/CardLibrary.h"
#include "services/AudioService.h"
#include "services/GameSettings.h"
#include "ui/BattleBoardView.h"
#include "ui/BattleHUD.h"
#include "ui/BattleLogView.h"
#include "ui/CardWidget.h"
#include "ui/GameWidgets.h"
#include "ui/HandView.h"
#include "ui/QueueView.h"
#include "ui/UnitViewData.h"

namespace sbireui {
using namespace cocos2d;
using namespace widgets;
using sbire::play::Stage;
using View = sbire::play::GameView;
using std::to_string;

namespace {
constexpr float kBoardWidth = 946;
constexpr float kBoardBottom = 228;
constexpr float kBoardHeight = 396;

const sbire::CardInfo* findCard(const View& v, int token, bool requirePlayable = false) {
    for (const auto& card : v.hand) {
        if (card.token == token && (!requirePlayable || card.playable))
            return sbire::CardLibrary::info(card.id);
    }
    return nullptr;
}
}  // namespace

bool BattlePage::init() {
    if (!Node::init())
        return false;
    board_ = BattleBoardView::create(kBoardWidth, kBoardHeight);
    board_->setPosition(0, kBoardBottom);
    board_->onEnemyClick = [this](const std::string& id) { play(id); };
    addChild(board_);
    hud_ = BattleHUD::create();
    hud_->leave = [this] { leave(); };
    addChild(hud_);
    hand_ = HandView::create();
    hand_->onClick = [this](int token) { selectCard(token); };
    addChild(hand_);
    log_ = BattleLogView::create();
    addChild(log_);
    controls_ = Node::create();
    addChild(controls_);
    preview_ = Node::create();
    addChild(preview_);
    queue_ = QueueView::create();
    addChild(queue_);
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](Event* event) {
        auto* move = static_cast<EventMouse*>(event);
        hover(Vec2(move->getCursorX(), move->getCursorY()));
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    return true;
}

void BattlePage::start(const View& v, bool pending, const std::string& message) {
    latest_ = v;
    pending_ = pending;
    message_ = message;
    playback_.start(v);
    refreshBoard();
    showPreview(v.preview);
    refreshControls();
}

void BattlePage::refreshBoard() {
    const auto& displayed = playback_.displayed();
    board_->refresh(makeUnitViews(displayed));
    hud_->refresh(displayed, latest_);
    log_->refresh(displayed);
}

// 收到确认时先取走对应手牌，再刷新手牌区。队友只公开已经打出的牌种。
void BattlePage::attachCard(const sbire::play::BattleStep& step) {
    const auto* event = step.card();
    if (!event)
        return;
    auto* widget = event->handToken ? hand_->take(event->handToken) : nullptr;
    if (!widget) {
        const auto* info = sbire::CardLibrary::info(event->cardId);
        if (!info)
            return;
        widget = CardWidget::create(*info, true, nullptr);
        if (!widget)
            return;
        widget->setPosition(board_->getPosition() + board_->allyPosition(event->sourceId));
        widget->setScale(0.5f);
    }
    queue_->enqueue(step.seq, widget);
}

// 飞牌抵达后才更新血条、日志和音效。此函数没有规则入口。
void BattlePage::showFront() {
    const auto& step = playback_.waiting().front();
    for (const auto& event : step.events) {
        if (event.kind == sbire::BattleEventKind::Enemy) {
            board_->playEnemyAction(event);
            const bool aggressive = event.intent == sbire::IntentKind::Attack ||
                                    event.intent == sbire::IntentKind::AttackDefend ||
                                    event.intent == sbire::IntentKind::Debuff;
            AudioService::instance().playSound(aggressive ? "audio/sfx/enemy_attack.mp3"
                                                          : "audio/sfx/laugh_short.wav");
        } else if (event.kind == sbire::BattleEventKind::Card) {
            if (const auto* info = sbire::CardLibrary::info(event.cardId)) {
                const auto target = event.targets.empty() ? "" : event.targets.front();
                board_->playPlayerAction(info->target, target, event.sourceId);
                AudioService::instance().playCardSfx(*info);
            }
        }
    }
    const float seconds =
        step.stage != Stage::Battle ? 0.9f : (!step.card() && !step.events.empty() ? 0.36f : 0.0f);
    pause_ = seconds * GameSettings::instance().battleAnimationScale();
    playback_.advance();
    refreshBoard();
    controlsDirty_ = true;
}

bool BattlePage::acceptingInput() const {
    return latest_.stage == Stage::Battle && !pending_ &&
           latest_.turn == playback_.displayed().turn;
}

bool BattlePage::present(const View& v, sbire::play::PortUpdate& update, float dt) {
    const auto& waiting = playback_.waiting();
    // 在同一帧可能先收到队友的一步，再收到本人回执。按版本顺序全部保留。
    for (auto& step : update.steps)
        if (playback_.push(std::move(step)))
            attachCard(waiting.back());

    if (v.revision != latest_.revision) {
        if (!v.canAct() || !findCard(v, selected_, true))
            selected_ = -1;
        if (v.turn != latest_.turn || !findCard(v, hovered_))
            hovered_ = -1;
        latest_ = v;
        if (v.stage == Stage::Loading ||
            (v.stage == Stage::Battle && playback_.displayed().stage == Stage::Loading)) {
            // 没有携带出牌的载入更新只重置开场画面。
            playback_.start(v);
            refreshBoard();
        } else {
            hud_->refresh(playback_.displayed(), latest_);
        }
        showPreview(v.preview);
        controlsDirty_ = true;
    } else if (v.preview != latest_.preview) {
        latest_.preview = v.preview;
        showPreview(v.preview);
    }
    if (update.pending != pending_ || update.message != message_) {
        pending_ = update.pending;
        message_ = update.message;
        controlsDirty_ = true;
    }

    pause_ = std::max(0.0f, pause_ - dt);
    if (!queue_->isPlaying() && pause_ <= 0 && !waiting.empty()) {
        // 缺少控件时也能继续播放，不能因为一张卡的显示资源而卡住战果页。
        if (!waiting.front().card() || !queue_->playEnter(waiting.front(), [this] { showFront(); }))
            showFront();
        controlsDirty_ = true;
    }
    if (controlsDirty_) {
        queue_->refresh(waiting);
        refreshControls();
    }
    return !waiting.empty() || queue_->isPlaying() || pause_ > 0;
}

void BattlePage::selectCard(int token) {
    if (!latest_.canAct() || !acceptingInput())
        return;
    if (!findCard(latest_, token, true))
        return;
    selected_ = selected_ == token ? -1 : token;
    controlsDirty_ = true;
}

void BattlePage::play(const std::string& target) {
    if (!latest_.canAct() || !acceptingInput())
        return;
    const auto card = findCard(latest_, selected_);
    if (!card || (card->target == sbire::TargetType::Enemy) != !target.empty())
        return;
    submit(sbire::GameAction{sbire::PlayCard{selected_, target}});
}

void BattlePage::hover(Vec2 point) {
    if (!latest_.team() || latest_.stage != Stage::Battle || latest_.me().hp <= 0 ||
        latest_.turn != playback_.displayed().turn)
        return;
    const int token = hand_->hit(hand_->convertToNodeSpace(point));
    if (hovered_ == token)
        return;
    hovered_ = token;
    submit(sbire::play::Preview{token});
}

void BattlePage::clearHover() {
    if (hovered_ >= 0)
        submit(sbire::play::Preview{-1});
    hovered_ = -1;
}

void BattlePage::showPreview(const std::string& id) {
    preview_->removeAllChildren();
    if (id.empty() || latest_.other().hp <= 0)
        return;
    const auto card = sbire::CardLibrary::info(id);
    if (!card)
        return;
    // 预览没有输入监听器，不能被选中或阻挡目标点击。
    const float x = board_->allyPosition(latest_.other().instanceId).x;
    panel(preview_, x, 553, 231, 108, kBlock);
    panel(preview_, x, 553, 228, 105, kPanel);
    line(preview_, x, 583, "队友悬停  ·  " + card->name + "   " + to_string(card->cost) + " 费", 16,
         kBlock, 212);
    paragraph(preview_, x, 542, 208, card->description, 15, kText);
}

void BattlePage::refreshControls() {
    controlsDirty_ = false;
    controls_->removeAllChildren();
    const auto& p = latest_.me();
    const bool loading = latest_.stage == Stage::Loading;
    const bool active = latest_.canAct() && acceptingInput();
    const auto selected = findCard(latest_, selected_);
    const bool targeting = selected && selected->target == sbire::TargetType::Enemy;
    board_->setEnemyTargeting(active && targeting);
    hand_->refresh(latest_, selected_, active);
    if (!loading && latest_.stage != Stage::Battle) {
        // 末击播完前不显示奖励、胜负或已经救援的血量。
        line(controls_, 528, 209, "正在播放已确认的行动", 16, kText);
        return;
    }
    std::string hint = latest_.team()
                           ? "悬停给队友看牌  ·  选牌后点敌人或「打出选中」"
                           : "点击选牌，再点敌人或「打出选中」";
    if (selected) {
        hint = "已选「" + selected->name + "」  ·  " +
               (targeting ? "点击高亮的敌人出牌" : "点击「打出选中」确认") + "  ·  再点取消";
    }
    if (p.ended)
        hint = "等待队友结束回合";
    if (p.hp <= 0)
        hint = "已倒下，本场旁观";
    if (!message_.empty())
        hint = message_;
    if (pending_)
        hint = "等待房主确认";
    if (!loading && latest_.turn != playback_.displayed().turn)
        hint = "正在播放上一回合行动";
    if (loading)
        hint = "载入中";
    panel(controls_, 528, 209, 1020, 28, Color4B(18, 14, 30, 190));
    line(controls_, 528, 209, hint, 15, message_.empty() ? kAccent : kDanger, 1000);
    panel(controls_, 1161, 114, 214, 212, Color4B(22, 18, 36, 205));
    line(controls_, 1161, 195,
         "能量 " + to_string(p.energy) + " / " + to_string(sbire::kEnergyPerTurn), 22, kAccent);
    line(controls_, 1161, 163, "抽牌 " + to_string(p.draw) + "    弃牌 " + to_string(p.discard),
         15, kMuted);
    button(controls_, 1161, 111, 182, targeting ? "点选敌人" : "打出选中",
           active && selected && !targeting ? Click([this] { play({}); }) : Click{}, kBlock, 43,
           18);
    const sbire::GameAction action =
        p.ended ? sbire::GameAction{sbire::ResumeTurn{}} : sbire::GameAction{sbire::EndTurn{}};
    const bool enabled = p.hp > 0 && acceptingInput();
    button(controls_, 1161, 49, 182,
           p.hp <= 0 ? "旁观中"
           : p.ended ? "继续行动"
                     : "结束回合",
           enabled ? Click([this, action] { submit(action); }) : Click{}, kAccent, 44, 18);
}

}  // namespace sbireui
