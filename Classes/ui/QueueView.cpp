#include "ui/QueueView.h"

#include "data/CardLibrary.h"
#include "services/GameSettings.h"
#include "ui/CardWidget.h"
#include "ui/Theme.h"

namespace sbireui {
using namespace cocos2d;
namespace {
constexpr float kQueueCenterX = 530.0f;      // 位于棋盘上，右侧留给队列与日志
constexpr float kQueueCenterY = 426.0f;      // 舞台视觉中心
constexpr float kQueueSlotOffsetX = 106.0f;  // 队列第 1 张等待卡相对中央激活卡的偏移
constexpr float kQueueSlotSpacingX = 74.0f;  // 后续排队卡的水平间隔
constexpr float kQueueBannerY = 318.0f;      // 半透明队列提示胶囊位置

constexpr GLubyte kActiveCardOpacity = 192;  // 中央激活卡半透明（清晰可见且透出背后棋子）
constexpr float kActiveCardScale = 0.96f;

constexpr float kDiscardTargetX = 250.0f;
constexpr float kDiscardTargetY = 34.0f;
constexpr float kCardFlyInDuration = 0.20f;
constexpr float kCardFinishDuration = 0.20f;
constexpr float kQueueSlideDuration = 0.14f;

float duration(float seconds) {
    return std::max(0.04f, seconds * GameSettings::instance().battleAnimationScale());
}
}  // namespace

bool QueueView::init() {
    if (!Node::init())
        return false;
    // 中央半透明队列提示胶囊（仅在播放时显示）
    constexpr float kBannerW = 248.0f;
    constexpr float kBannerH = 26.0f;
    queueBannerRoot_ = Node::create();
    queueBannerRoot_->setPosition(Vec2(kQueueCenterX, kQueueBannerY));
    queueBannerRoot_->setCascadeOpacityEnabled(true);
    queueBannerRoot_->setVisible(false);
    addChild(queueBannerRoot_, 120);

    auto* bannerBorder =
        LayerColor::create(Color4B(238, 176, 88, 125), kBannerW + 2.0f, kBannerH + 2.0f);
    bannerBorder->setIgnoreAnchorPointForPosition(false);
    bannerBorder->setAnchorPoint(Vec2(0.5f, 0.5f));
    queueBannerRoot_->addChild(bannerBorder, 0);

    auto* bannerBg = LayerColor::create(Color4B(18, 15, 26, 155), kBannerW, kBannerH);
    bannerBg->setIgnoreAnchorPointForPosition(false);
    bannerBg->setAnchorPoint(Vec2(0.5f, 0.5f));
    queueBannerRoot_->addChild(bannerBg, 1);

    queueBannerLabel_ = sbireui::makeLabel("", 12, Color4B(244, 214, 154, 235));
    queueBannerRoot_->addChild(queueBannerLabel_, 2);
    return true;
}

void QueueView::enqueue(int seq, CardWidget* widget) {
    // 半透明牌不拦截其背后的敌人和手牌。
    getEventDispatcher()->removeEventListenersForTarget(widget);
    widget->setPlayable(true);
    widget->setCascadeOpacityEnabled(true);
    widget->setOpacity(152);
    addChild(widget);
    cards_[seq] = widget;
}

void QueueView::refresh(const std::deque<sbire::play::BattleStep>& queue) {
    int waiting = 0;
    // 多人连续出牌时压缩间隔，保持在棋盘与日志的分界线以内。
    const float spacing =
        std::min(kQueueSlotSpacingX, 244.0f / std::max(1, static_cast<int>(cards_.size()) - 1));
    for (const auto& entry : queue) {
        const auto it = cards_.find(entry.seq);
        if (it == cards_.end())
            continue;  // 回合操作与当前正在飞行的牌没有等待控件。
        auto* node = it->second;
        int i = waiting++;
        // 层级随排队位置变化。仅当位置改变时才播放递补动画。
        const int z = 50 - i;
        if (node->getLocalZOrder() == z && spacing == spacing_)
            continue;
        node->setLocalZOrder(z);
        float t = duration(kQueueSlideDuration);
        const float idx = static_cast<float>(i);
        const Vec2 targetPos(kQueueCenterX + kQueueSlotOffsetX + idx * spacing,
                             kQueueCenterY - 8.0f - std::min(idx, 7.0f) * 3.0f);
        const float targetScale = std::max(0.62f, 0.78f - idx * 0.05f);
        const GLubyte targetOpacity = static_cast<GLubyte>(std::max(96, 152 - i * 16));
        node->stopAllActions();
        node->runAction(Spawn::create(EaseCubicActionOut::create(MoveTo::create(t, targetPos)),
                                      ScaleTo::create(t, targetScale),
                                      FadeTo::create(t, targetOpacity), nullptr));
    }

    spacing_ = spacing;
    queueBannerRoot_->setVisible(active_ || waiting);
    std::string text;
    if (active_)
        text = "出牌：「" + activeName_ + "」";
    if (waiting)
        text += "  排队 " + std::to_string(waiting);
    queueBannerLabel_->setString(text);
}

bool QueueView::playEnter(const sbire::play::BattleStep& step, std::function<void()> impact) {
    const auto it = cards_.find(step.seq);
    if (it == cards_.end() || !step.card())
        return false;
    const auto* event = step.card();
    const auto* info = sbire::CardLibrary::info(event->cardId);
    activeName_ = (event->handToken ? "" : "队友 · ") + (info ? info->name : event->cardId);
    active_ = it->second;
    cards_.erase(it);
    active_->stopAllActions();
    active_->setLocalZOrder(80);
    float t = duration(kCardFlyInDuration);
    auto* enter = Spawn::create(
        EaseCubicActionOut::create(MoveTo::create(t, Vec2(kQueueCenterX, kQueueCenterY))),
        ScaleTo::create(t, kActiveCardScale), FadeTo::create(t, kActiveCardOpacity), nullptr);
    active_->runAction(Sequence::create(enter, CallFunc::create([this, impact] {
                                            impact();
                                            playExit();
                                        }),
                                        nullptr));
    return true;
}

void QueueView::playExit() {
    float t = duration(kCardFinishDuration);
    auto* exit = Spawn::create(
        EaseCubicActionIn::create(MoveTo::create(t, Vec2(kDiscardTargetX, kDiscardTargetY))),
        ScaleTo::create(t, 0.42f), FadeOut::create(t), nullptr);
    active_->runAction(Sequence::create(exit, CallFunc::create([this]() {
                                            active_->removeFromParent();
                                            active_ = nullptr;
                                            activeName_.clear();
                                            queueBannerRoot_->setVisible(false);
                                        }),
                                        nullptr));
}

}  // namespace sbireui
