#include "ui/BattleLogView.h"

#include <algorithm>
#include "ui/GameWidgets.h"

namespace sbireui {
using namespace cocos2d;
using namespace widgets;
using sbire::play::Stage;
using std::to_string;

namespace {
constexpr float kBoardWidth = 946;
constexpr float kSideX = 1113;
}  // namespace

bool BattleLogView::init() {
    if (!Node::init())
        return false;
    auto* mouse = EventListenerMouse::create();
    mouse->onMouseScroll = [this](Event* event) {
        const auto* scroll = static_cast<EventMouse*>(event);
        if (!logOpen_ || scroll->getCursorX() < kBoardWidth || scroll->getCursorY() < 228 ||
            scroll->getCursorY() > 624)
            return;
        const int limit = std::max(0, static_cast<int>(entries_.size()) - 1);
        logOffset_ = std::clamp(logOffset_ + (scroll->getScrollY() < 0 ? 3 : -3), 0, limit);
        refreshPanel();
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(mouse, this);
    return true;
}

void BattleLogView::refresh(const sbire::play::GameView& v) {
    // 每个 BattlePage 只服务一场战斗。只追加已播到的行，保留滚动中的阅读位置。
    if (v.log.size() > entries_.size()) {
        const auto added = v.log.size() - entries_.size();
        if (logOffset_ > 0)
            logOffset_ += static_cast<int>(added);
        entries_.insert(entries_.end(), v.log.begin() + entries_.size(), v.log.end());
    }
    incoming_ = 0;
    for (const auto& enemy : v.enemies) incoming_ += enemy.incoming;
    detail_ = v.team() ? "双方结束后，敌人才会行动" : "结束回合后，敌人按意图行动";
    summary_ = v.team() ? v.notice : "连续出牌时，棋盘和战斗日志按出牌顺序更新。";
    refreshPanel();
}

void BattleLogView::refreshPanel() {
    this->removeAllChildren();
    panel(this, kSideX, 426, 334, 394, kPanel);
    panel(this, kBoardWidth, 426, 2, 394, kCardBorder);
    button(
        this, kSideX, 594, 290, logOpen_ ? "战斗日志  ·  切换到战况" : "当前战况  ·  切换到日志",
        [this] {
            logOpen_ = !logOpen_;
            logOffset_ = 0;
            scheduleOnce([this](float) { refreshPanel(); }, 0, "log");
        },
        kBlock, 35, 16);
    if (!logOpen_) {
        line(this, kSideX, 534, "每名存活玩家承受", 19, kAccent);
        line(this, kSideX, 485, to_string(incoming_) + " 点攻击", 26, kDanger);
        paragraph(this, kSideX, 424, 282, "以上为当前意图的总伤害，护盾各自抵扣，中毒单独结算。",
                  16, kText);
        paragraph(this, kSideX, 338, 282, summary_, 16, kMuted);
        line(this, kSideX, 266, detail_, 16, kAccent);
        return;
    }

    // 从最新一行向上排，按真实换行高度裁切，滚轮查看较早的记录。
    const int end = static_cast<int>(entries_.size()) - logOffset_;
    float bottom = 257;
    for (int i = end - 1; i >= 0; --i) {
        auto* entry = makeWrappedLabel(entries_[i], 14, 300, i == end - 1 ? kAccent : kText);
        const float h = entry->getContentSize().height;
        if (bottom + h > 564)
            break;
        entry->setAnchorPoint(Vec2::ZERO);
        entry->setPosition(kBoardWidth + 18, bottom);
        this->addChild(entry);
        bottom += h + 4;
    }
    const std::string hint =
        logOffset_ ? "滚动中  ·  距最新 " + to_string(logOffset_) + " 条" : "滚轮查看最近记录";
    line(this, kSideX, 242, hint, 13, kMuted);
}

}  // namespace sbireui
