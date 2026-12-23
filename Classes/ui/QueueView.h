#pragma once

#include <functional>
#include <unordered_map>
#include "cocos2d.h"
#include "play/BattleStep.h"

namespace sbireui {
class CardWidget;

// 只负责飞牌控件。回调只推进画面，规则在收到这一步时已完成。
class QueueView : public cocos2d::Node {
public:
    CREATE_FUNC(QueueView);
    bool init() override;
    void enqueue(int seq, CardWidget* widget);
    void refresh(const std::deque<sbire::play::BattleStep>& queue);
    // 返回 false 时由页面直接显示该步，不依赖动画资源。
    bool playEnter(const sbire::play::BattleStep& step, std::function<void()> impact);
    bool isPlaying() const {
        return active_ != nullptr;
    }

private:
    void playExit();
    std::unordered_map<int, CardWidget*> cards_;
    CardWidget* active_ = nullptr;
    std::string activeName_;
    float spacing_ = 0;
    cocos2d::Node* queueBannerRoot_ = nullptr;
    cocos2d::Label* queueBannerLabel_ = nullptr;
};
}  // namespace sbireui
