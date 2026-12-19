#include "ui/CoopBattleView.h"

#include <algorithm>
#include <utility>

#include "core/Card.h"
#include "data/CardLibrary.h"
#include "services/AudioService.h"
#include "services/ResourcePackManager.h"
#include "ui/BattleBoardView.h"
#include "ui/CardWidget.h"
#include "ui/CoopWidgets.h"
#include "ui/UnitViewData.h"

namespace sbireui {
using namespace cocos2d;
using namespace coopui;
using sbire::coop::Op;
using sbire::coop::Stage;
using sbire::coop::View;
using std::to_string;

namespace {
constexpr float kBoardWidth = 946;
constexpr float kBoardBottom = 228;
constexpr float kBoardHeight = 396;
constexpr float kSideX = 1113;

std::string playerId(int i) {
    return "player_" + to_string(i);
}
std::string enemyId(int i) {
    return "enemy_" + to_string(i);
}

std::vector<UnitViewData> teamUnits(const View& v) {
    auto& assets = ResourcePackManager::instance();
    std::vector<UnitViewData> units;
    for (int i = 0; i < sbire::coop::kSeats; ++i) {
        const auto& p = v.players[i];
        UnitViewData data;
        data.id = playerId(i);
        data.name =
            std::string(i == 0 ? "甲" : "乙") + (v.self == i ? "·你 " : " ") + roleName(p.role);
        data.isAlly = true;
        data.hp = p.hp;
        data.maxHp = p.maxHp;
        data.block = p.block;
        data.poison = p.poison;
        data.strength = p.strength;
        data.alive = p.hp > 0;
        data.baseImagePath = assets.resolvePieceBaseImage(true);
        data.standeeImagePath =
            assets.resolveCharacterImage(static_cast<sbire::CharacterId>(p.role));
        units.push_back(std::move(data));
    }
    for (int i = 0; i < static_cast<int>(v.enemies.size()); ++i) {
        const auto& enemy = v.enemies[i];
        UnitViewData data;
        data.id = enemyId(i);
        data.name = enemy.name;
        data.isBoss = enemy.type == "lamp_eater" || enemy.type == "ember_knight";
        data.hp = enemy.hp;
        data.maxHp = enemy.maxHp;
        data.block = enemy.block;
        data.poison = enemy.poison;
        data.strength = enemy.strength;
        data.alive = enemy.hp > 0;
        data.intentText = enemy.intent;
        data.intentKind = enemy.kind;
        data.baseImagePath = assets.resolvePieceBaseImage(false);
        data.standeeImagePath = assets.resolveEnemyImageById(enemy.type);
        units.push_back(std::move(data));
    }
    return units;
}

bool sameHand(const View& a, const View& b) {
    if (a.hand.size() != b.hand.size())
        return false;
    for (std::size_t i = 0; i < a.hand.size(); ++i) {
        if (a.hand[i].token != b.hand[i].token || a.hand[i].id != b.hand[i].id)
            return false;
    }
    return true;
}

std::shared_ptr<sbire::Card> findCard(const View& v, int token) {
    for (const auto& card : v.hand) {
        if (card.token == token)
            return sbire::CardLibrary::create(card.id);
    }
    return nullptr;
}
}  // namespace

bool CoopBattleView::init() {
    if (!Node::init())
        return false;
    board_ = BattleBoardView::create(kBoardWidth, kBoardHeight);
    board_->setPosition(0, kBoardBottom);
    board_->onEnemyClick = [this](const std::string& id) {
        for (int i = 0; i < static_cast<int>(view_.enemies.size()); ++i) {
            if (enemyId(i) == id) {
                play(i);
                break;
            }
        }
    };
    addChild(board_);
    auto layer = [this] {
        auto* node = Node::create();
        addChild(node);
        return node;
    };
    hud_ = layer();
    cards_ = layer();
    log_ = layer();
    controls_ = layer();
    preview_ = layer();
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseMove = [this](Event* event) {
        auto* move = static_cast<EventMouse*>(event);
        hover(Vec2(move->getCursorX(), move->getCursorY()));
    };
    mouse->onMouseScroll = [this](Event* event) {
        const auto* scroll = static_cast<EventMouse*>(event);
        if (!logOpen_ || scroll->getCursorX() < kBoardWidth ||
            scroll->getCursorY() < kBoardBottom || scroll->getCursorY() > 624)
            return;
        const int maxOffset = std::max(0, static_cast<int>(view_.log.size()) - 1);
        logOffset_ = std::clamp(logOffset_ + (scroll->getScrollY() < 0 ? 3 : -3), 0, maxOffset);
        logDirty_ = true;
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    return true;
}

void CoopBattleView::playConfirmed(const View& v) {
    if (v.playedCard.empty()) {
        board_->playEnemyActions();
        return;
    }
    if (auto card = sbire::CardLibrary::create(v.playedCard)) {
        board_->playPlayerAction(card->target(), enemyId(v.target), playerId(v.actor));
        AudioService::instance().playCardSfx(*card);
    }
}

void CoopBattleView::refresh(const View& v, bool pending, const std::string& message) {
    const bool changed = v.revision != view_.revision;
    if (changed) {
        const bool handChanged = !sameHand(v, view_);
        if (!v.canAct() || !findCard(v, selected_))
            selected_ = -1;
        if (v.turn != view_.turn || !findCard(v, hovered_))
            hovered_ = -1;
        if (v.log != view_.log)
            logOffset_ = 0;
        view_ = v;
        board_->refresh(teamUnits(view_));
        if (handChanged)
            refreshHand();
        refreshHud();
        showPreview(v.preview);
        logDirty_ = controlsDirty_ = true;
    } else if (v.preview != view_.preview) {
        view_.preview = v.preview;
        showPreview(v.preview);
    }
    if (pending != pending_ || message != message_) {
        pending_ = pending;
        message_ = message;
        controlsDirty_ = true;
    }
    if (controlsDirty_)
        refreshControls();
    if (logDirty_)
        refreshLog();
}

void CoopBattleView::refreshHand() {
    cards_->removeAllChildren();
    widgets_.clear();
    const auto n = static_cast<int>(view_.hand.size());
    if (n == 0)
        return;
    cards_->setPosition(528, 104);
    cards_->setScale(std::min(1.0f, 1030.0f / (130.0f * n)));
    for (int i = 0; i < n; ++i) {
        const auto& h = view_.hand[i];
        const auto card = sbire::CardLibrary::create(h.id);
        auto* widget =
            CardWidget::create(*card, true, [this, token = h.token] { selectCard(token); });
        widget->setPosition((i - (n - 1) * 0.5f) * 130.0f, 0);
        cards_->addChild(widget);
        widgets_.push_back(widget);
    }
}

void CoopBattleView::selectCard(int token) {
    if (!view_.canAct() || pending_)
        return;
    const auto card = findCard(view_, token);
    if (!card || !card->affordable(view_.me().energy))
        return;
    selected_ = selected_ == token ? -1 : token;
    controlsDirty_ = true;
}

void CoopBattleView::play(int target) {
    if (!view_.canAct() || pending_)
        return;
    const auto card = findCard(view_, selected_);
    if (!card || (card->target() == sbire::TargetType::Enemy) != (target >= 0))
        return;
    submit({Op::Play, selected_, target});
}

void CoopBattleView::hover(Vec2 point) {
    if (view_.stage != Stage::Battle || view_.me().hp <= 0)
        return;
    int token = -1;
    for (std::size_t i = 0; i < widgets_.size(); ++i) {
        if (widgets_[i]->getBoundingBox().containsPoint(cards_->convertToNodeSpace(point))) {
            token = view_.hand[i].token;
            break;
        }
    }
    if (hovered_ == token)
        return;
    hovered_ = token;
    submit({Op::Hover, token});
}

void CoopBattleView::clearHover() {
    if (hovered_ >= 0)
        submit({Op::Hover, -1});
    hovered_ = -1;
}

void CoopBattleView::showPreview(const std::string& id) {
    preview_->removeAllChildren();
    if (id.empty() || view_.other().hp <= 0)
        return;
    const auto card = sbire::CardLibrary::create(id);
    if (!card)
        return;
    // 预览没有输入监听器，不能被选中或阻挡目标点击。
    const float x = board_->allyPosition(playerId(1 - view_.self)).x;
    panel(preview_, x, 553, 231, 108, kBlock);
    panel(preview_, x, 553, 228, 105, kPanel);
    line(preview_, x, 583, "队友悬停  ·  " + card->name() + "   " + to_string(card->cost()) + " 费",
         16, kBlock, 212);
    paragraph(preview_, x, 542, 208, card->description(), 15, kText);
}

void CoopBattleView::refreshHud() {
    hud_->removeAllChildren();
    panel(hud_, 640, 672, 1280, 96);
    panel(hud_, 640, 624, 1280, 2, kCardBorder);
    panel(hud_, 640, 227, 1280, 2, kCardBorder);
    button(hud_, 117, 690, 169, "退出本局", [this] { leave(); }, kMuted, 34, 16);
    const auto turn =
        view_.stage == Stage::Loading ? "载入中" : "第 " + to_string(view_.turn) + " 轮";
    line(hud_, 117, 649, view_.encounter + "  ·  " + turn, 17, kAccent, 218);
    for (int i = 0; i < sbire::coop::kSeats; ++i) {
        float x = 494 + 524.0f * i;
        panel(hud_, x - 258, 673, 1, 66, kCardBorder);
        const auto& p = view_.players[i];
        std::string state = p.ended ? "已结束" : "行动中";
        if (p.hp <= 0)
            state = "已倒下 · 旁观";
        if (view_.stage == Stage::Loading)
            state = p.ready ? "已就绪" : "载入中";
        line(hud_, x, 696,
             seatName(i, view_.self) + "  " + p.name + " · " + roleName(p.role) + "     生命 " +
                 health(p) + "     " + state,
             18, i == view_.self ? kAccent : kText, 482);
        line(hud_, x, 670,
             "盾 " + to_string(p.block) + "   毒 " + to_string(p.poison) + "   力 " +
                 to_string(p.strength) + "      能量 " + to_string(p.energy) + "   手牌 " +
                 to_string(p.handSize) + "   已出 " + to_string(p.played),
             16, kText, 482);
        line(hud_, x, 643, relicList(p), 14, kBlock, 480);
    }
}

void CoopBattleView::refreshControls() {
    controlsDirty_ = false;
    controls_->removeAllChildren();
    const auto& p = view_.me();
    const bool loading = view_.stage == Stage::Loading;
    const bool active = view_.canAct() && !pending_;
    const auto selected = findCard(view_, selected_);
    const bool targeting = selected && selected->target() == sbire::TargetType::Enemy;
    board_->setEnemyTargeting(active && targeting);
    for (std::size_t i = 0; i < widgets_.size(); ++i) {
        auto* w = widgets_[i];
        const auto& h = view_.hand[i];
        auto card = sbire::CardLibrary::create(h.id);
        w->setPlayable(active && card->affordable(p.energy));
        w->setSelected(h.token == selected_);
        w->setLocalZOrder(h.token == selected_ ? 1 : 0);
    }

    std::string hint = "悬停可向队友展示一张牌  ·  点击选牌，再点敌人或「打出选中」";
    if (selected) {
        hint = "已选「" + selected->name() + "」  ·  " +
               (targeting ? "点击高亮的敌人出牌" : "点击「打出选中」确认") + "  ·  再点手牌取消";
    }
    if (p.ended)
        hint = "等待队友行动  ·  队友结束前可继续行动";
    if (p.hp <= 0)
        hint = "你已倒下，本场旁观  ·  若队友赢下非首领战，你将以 1 生命获救";
    if (!message_.empty())
        hint = message_;
    if (pending_)
        hint = "等待房主确认";
    if (loading)
        hint = "等待两边载入战场";
    line(controls_, 528, 209, hint, 16, message_.empty() ? kText : kDanger, 1018);
    line(controls_, 1161, 193,
         "能量 " + to_string(p.energy) + " / " + to_string(sbire::kEnergyPerTurn), 22, kAccent);
    line(controls_, 1161, 161, "抽牌堆 " + to_string(p.draw) + "    弃牌堆 " + to_string(p.discard),
         15, kMuted);
    button(controls_, 1161, 111, 182, targeting ? "点选敌人" : "打出选中",
           active && selected && !targeting ? Click([this] { play(-1); }) : Click{}, kBlock, 43,
           18);
    const auto op = p.ended ? Op::Resume : Op::End;
    button(controls_, 1161, 49, 182,
           p.hp <= 0 ? "旁观中"
           : p.ended ? "继续行动"
                     : "结束我的回合",
           !loading && p.hp > 0 && !pending_ ? Click([this, op] { submit({op}); }) : Click{},
           kAccent, 44, 18);
}

void CoopBattleView::refreshLog() {
    logDirty_ = false;
    log_->removeAllChildren();
    panel(log_, kSideX, 426, 334, 394, kPanel);
    panel(log_, kBoardWidth, 426, 2, 394, kCardBorder);
    button(
        log_, kSideX, 594, 290, logOpen_ ? "战斗日志  ·  切换到战况" : "队伍战况  ·  切换到日志",
        [this] {
            logOpen_ = !logOpen_;
            logOffset_ = 0;
            logDirty_ = true;
        },
        kBlock, 35, 16);
    if (!logOpen_) {
        line(log_, kSideX, 534, "每名存活玩家承受", 19, kAccent);
        int incoming = 0;
        for (const auto& e : view_.enemies) incoming += e.incoming;
        line(log_, kSideX, 485, to_string(incoming) + " 点攻击", 26, kDanger);
        paragraph(log_, kSideX, 424, 282, "以上为当前意图的总伤害，护盾各自抵扣，中毒单独结算。",
                  16, kText);
        paragraph(log_, kSideX, 338, 282, view_.notice, 16, kMuted);
        line(log_, kSideX, 266, "双方结束后，敌人才会行动", 16, kAccent);
        return;
    }

    // 从最新一行向上排，按真实换行高度裁切，滚轮查看较早的记录。
    const int end = static_cast<int>(view_.log.size()) - logOffset_;
    float bottom = 257;
    for (int i = end - 1; i >= 0; --i) {
        auto* entry = makeWrappedLabel(view_.log[i], 14, 300, i == end - 1 ? kAccent : kText);
        const float h = entry->getContentSize().height;
        if (bottom + h > 564)
            break;
        entry->setAnchorPoint(Vec2::ZERO);
        entry->setPosition(kBoardWidth + 18, bottom);
        log_->addChild(entry);
        bottom += h + 4;
    }
    const std::string hint =
        logOffset_ ? "滚动中  ·  距最新 " + to_string(logOffset_) + " 条" : "滚轮查看最近记录";
    line(log_, kSideX, 242, hint, 13, kMuted);
}

}  // namespace sbireui
