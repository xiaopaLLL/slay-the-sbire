#include "ui/BattleLogView.h"

#include "core/BattleEngine.h"
#include "services/GameSettings.h"
#include "ui/QueueView.h"
#include "ui/Theme.h"

namespace sbireui {
using namespace cocos2d;

namespace {
constexpr float kPanelWidth = 364;
constexpr float kPanelHeight = kHeight - 64;

std::string recentLog(const std::vector<std::string>& log) {
    std::string text;
    const std::size_t start = log.size() > 14 ? log.size() - 14 : 0;
    for (std::size_t i = start; i < log.size(); ++i) {
        if (!text.empty()) text += "\n";
        text += "· " + log[i];
    }
    return text.empty() ? "暂无战斗记录" : text;
}
}  // namespace

bool BattleLogView::init() {
    if (!Node::init()) return false;
    buildButton();
    buildPanel();
    return true;
}

void BattleLogView::buildButton() {
    const Vec2 center(kWidth - 126, kHeight - 32);
    buttonBorder_ = makePanel(220, 42, Color4B(94, 84, 114, 240));
    buttonBorder_->setPosition(center);
    addChild(buttonBorder_);

    buttonBg_ = makePanel(216, 38, Color4B(40, 34, 54, 255));
    buttonBg_->setPosition(center);
    addChild(buttonBg_);
    buttonLabel_ = makeLabel("", 15);
    buttonLabel_->setPosition(center);
    addChild(buttonLabel_);

    auto* touch = EventListenerTouchOneByOne::create();
    touch->setSwallowTouches(true);
    touch->onTouchBegan = [this](Touch* event, Event*) {
        return buttonBg_->getBoundingBox().containsPoint(convertToNodeSpace(event->getLocation()));
    };
    touch->onTouchEnded = [this](Touch* event, Event*) {
        if (buttonBg_->getBoundingBox().containsPoint(convertToNodeSpace(event->getLocation()))) {
            setOpen(!open_);
        }
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, buttonBg_);
}

void BattleLogView::buildPanel() {
    backdrop_ = LayerColor::create(Color4B(8, 6, 14, 120), kWidth, kPanelHeight);
    backdrop_->setOpacity(0);
    backdrop_->setVisible(false);
    addChild(backdrop_);

    panel_ = LayerColor::create(Color4B(30, 25, 42, 250), kPanelWidth, kPanelHeight);
    panel_->setPosition(kWidth, 0);
    panel_->setVisible(false);
    addChild(panel_);
    panel_->addChild(LayerColor::create(Color4B(116, 98, 142, 240), 3, kPanelHeight));

    // 关闭按钮优先处理触摸。其余点击由遮罩拦截，避免点到下面的手牌。
    auto* touch = EventListenerTouchOneByOne::create();
    touch->setSwallowTouches(true);
    touch->onTouchBegan = [this](Touch* event, Event*) {
        return backdrop_->isVisible() && convertToNodeSpace(event->getLocation()).y < kPanelHeight;
    };
    touch->onTouchEnded = [this](Touch* event, Event*) {
        Vec2 point = panel_->convertToNodeSpace(event->getLocation());
        if (open_ && point.x < 0) setOpen(false);
    };
    getEventDispatcher()->addEventListenerWithSceneGraphPriority(touch, backdrop_);

    auto* header = LayerColor::create(Color4B(42, 35, 58, 255), kPanelWidth, 44);
    header->setPosition(0, kPanelHeight - 44);
    panel_->addChild(header);
    auto* title = makeLabel("队列与战斗日志", 16, kAccent);
    title->setAnchorPoint({0, 0.5f});
    title->setPosition(18, 22);
    header->addChild(title);
    auto* close = makeButton("×", 24, [this](Ref*) { setOpen(false); }, kMuted);
    auto* menu = Menu::create(close, nullptr);
    menu->setPosition(kPanelWidth - 24, 22);
    header->addChild(menu);

    auto* divider = LayerColor::create(Color4B(78, 68, 98, 220), kPanelWidth - 32, 2);
    divider->setPosition(16, 412);
    panel_->addChild(divider);

    auto addSection = [this](const std::string& name, float y, int fontSize) {
        auto* label = makeLabel(name, 14, kAccent);
        label->setAnchorPoint({0, 1});
        label->setPosition(18, y);
        panel_->addChild(label);

        auto* content = makeWrappedLabel("", fontSize, kPanelWidth - 36, kMuted);
        content->setAnchorPoint({0, 1});
        content->setPosition(18, y - 24);
        panel_->addChild(content);
        return content;
    };
    queueLabel_ = addSection("待结算队列", 600, 13);
    logLabel_ = addSection("战斗日志（最近记录）", 400, 12);
}

void BattleLogView::setOpen(bool open) {
    open_ = open;
    refreshButton();
    panel_->stopAllActions();
    backdrop_->stopAllActions();
    float t = 0.22f * GameSettings::instance().battleAnimationScale();
    if (open) {
        panel_->setVisible(true);
        backdrop_->setVisible(true);
        panel_->runAction(EaseCubicActionOut::create(MoveTo::create(t, {kWidth - kPanelWidth, 0})));
        backdrop_->runAction(FadeTo::create(t, 120));
    } else {
        panel_->runAction(Sequence::create(EaseCubicActionIn::create(MoveTo::create(t, {kWidth, 0})),
                                           Hide::create(), nullptr));
        backdrop_->runAction(Sequence::create(FadeTo::create(t, 0), Hide::create(), nullptr));
    }
}

void BattleLogView::refresh(const sbire::BattleEngine& engine, const QueueView& queue) {
    pendingEnd_ = engine.hasPendingEndTurn();
    logLabel_->setString(recentLog(engine.state().log()));

    // 飞入时活动牌仍在引擎队首，飞出时它已出队。按序号跳过它，避免重复计数。
    std::string waiting;
    std::size_t count = 0;
    for (const auto& entry : engine.playQueue().entries()) {
        if (entry.sequenceId == queue.activeId()) continue;
        if (count > 0) waiting += " → ";
        waiting += entry.card->name();
        ++count;
    }
    cardCount_ = count + (queue.isPlaying() ? 1 : 0);
    refreshButton();

    if (cardCount_ == 0 && !pendingEnd_) {
        queueLabel_->setString("空闲（选中手牌并确认即可加入队列，按先入先出依次结算）");
        queueLabel_->setTextColor(kMuted);
        return;
    }

    std::string text;
    if (queue.isPlaying()) text = "正在结算：「" + queue.activeName() + "」\n";
    text += "排队等待（" + std::to_string(count) + " 张）：";
    text += waiting.empty() ? "无" : waiting;
    if (pendingEnd_) text += "\n队列末尾：结算完毕后自动结束回合";
    queueLabel_->setString(text);
    queueLabel_->setTextColor(kText);
}

void BattleLogView::refreshButton() {
    const bool busy = cardCount_ > 0 || pendingEnd_;
    std::string label = open_ ? "▸ " : "◂ ";
    if (open_ && !busy) label += "收起";
    label += "队列";
    if (cardCount_ > 0) {
        label += "(" + std::to_string(cardCount_) + (pendingEnd_ ? "·待结)" : ")");
    } else if (pendingEnd_) {
        label += "(待结束)";
    }
    buttonLabel_->setString(label + " · 日志");
    buttonLabel_->setTextColor(busy ? kAccent : kText);
    if (busy) {
        buttonBorder_->setColor(Color3B(kAccent));
        buttonBg_->setColor(Color3B(58, 44, 34));
    } else if (open_) {
        buttonBorder_->setColor(Color3B(kBlock));
        buttonBg_->setColor(Color3B(46, 42, 64));
    } else {
        buttonBorder_->setColor(Color3B(94, 84, 114));
        buttonBg_->setColor(Color3B(40, 34, 54));
    }
}
}  // namespace sbireui
