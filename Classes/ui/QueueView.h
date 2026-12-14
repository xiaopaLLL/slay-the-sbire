#pragma once

#include <functional>
#include <unordered_map>
#include "cocos2d.h"
#include "core/CardPlayQueue.h"

namespace sbireui {
class CardWidget;

// 规则队列决定顺序。这里仅保存序号对应的节点和正在飞行的卡牌。
class QueueView : public cocos2d::Node {
public:
    CREATE_FUNC(QueueView);
    bool init() override;
    void enqueue(const sbire::CardPlayEntry& entry, CardWidget* widget);
    void refresh(const sbire::CardPlayQueue& queue, bool pendingEnd);
    void playEnter(const sbire::CardPlayEntry& entry, std::function<void()> done);
    void playExit(std::function<void()> done);
    void clear();

    bool isPlaying() const { return active_ != nullptr; }
    std::uint64_t activeId() const { return activeId_; }
    const std::string& activeName() const { return activeName_; }

private:
    std::unordered_map<std::uint64_t, CardWidget*> cards_;
    CardWidget* active_ = nullptr;
    std::uint64_t activeId_ = 0;
    std::string activeName_;
    cocos2d::Node* queueBannerRoot_ = nullptr;
    cocos2d::Label* queueBannerLabel_ = nullptr;
};
}  // namespace sbireui
