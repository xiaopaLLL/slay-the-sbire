// =============================================================================
// 文件：Classes/core/CardPlayQueue.cpp
// 职责：异步出牌待结算队列实现。
// 说明：用 deque 保存 CardPlayEntry，支持队尾入队、队首插队、弹出和清空回收。
// 调用关系：由 BattleEngine 持有；BattleScene 通过 playQueue()/peekFront() 驱动飞牌表现。
// =============================================================================

#include "core/CardPlayQueue.h"

#include <utility>

namespace sbire {

// 常规出牌：追加到队尾，FIFO；返回自增 sequenceId 便于调试/排序。
std::uint64_t CardPlayQueue::enqueueBack(std::shared_ptr<Card> card, std::string sourceId,
                                         std::string targetId) {
    if (!card) {
        return 0;
    }

    CardPlayEntry entry;
    entry.sequenceId = nextSequenceId_++;
    entry.card = std::move(card);
    entry.sourceId = std::move(sourceId);
    entry.targetId = std::move(targetId);

    const std::uint64_t id = entry.sequenceId;
    queue_.push_back(std::move(entry));
    return id;
}

// 预留插队接口：遗物/连锁效果需要“下一张立即结算”时使用。
std::uint64_t CardPlayQueue::enqueueFront(std::shared_ptr<Card> card, std::string sourceId,
                                          std::string targetId) {
    if (!card) {
        return 0;
    }

    CardPlayEntry entry;
    entry.sequenceId = nextSequenceId_++;
    entry.card = std::move(card);
    entry.sourceId = std::move(sourceId);
    entry.targetId = std::move(targetId);

    const std::uint64_t id = entry.sequenceId;
    queue_.push_front(std::move(entry));
    return id;
}

// 弹出队首条目；空队列返回 false，调用方据此结束结算。
bool CardPlayQueue::popFront(CardPlayEntry& outEntry) {
    if (queue_.empty()) {
        return false;
    }

    outEntry = std::move(queue_.front());
    queue_.pop_front();
    return true;
}

// 只读队首，不弹出；BattleScene 用它先播放飞牌动画，再调用 resolveNextCard。
const CardPlayEntry* CardPlayQueue::peekFront() const {
    if (queue_.empty()) {
        return nullptr;
    }
    return &queue_.front();
}

// 清空并返回所有条目；BattleEngine 把未结算卡牌回收进弃牌堆。
std::vector<CardPlayEntry> CardPlayQueue::clear() {
    std::vector<CardPlayEntry> removed;
    removed.reserve(queue_.size());
    while (!queue_.empty()) {
        removed.push_back(std::move(queue_.front()));
        queue_.pop_front();
    }
    return removed;
}

// 新战斗开始时重置队列和序号。
void CardPlayQueue::reset() {
    queue_.clear();
    nextSequenceId_ = 1;
}

}  // namespace sbire
