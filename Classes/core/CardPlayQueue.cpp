#include "core/CardPlayQueue.h"

#include <utility>

namespace sbire {

// 常规出牌排到现有记录之后。空卡会在分配编号之前返回。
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

// 插队记录用同一套递增编号，但放在最前面，由下次 popFront 先取出。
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

// 把记录移动到调用方提供的变量里，再移除队首。调用方接手卡牌和双方 ID。
bool CardPlayQueue::popFront(CardPlayEntry& outEntry) {
    if (queue_.empty()) {
        return false;
    }

    outEntry = std::move(queue_.front());
    queue_.pop_front();
    return true;
}

// 界面可以先用这个指针读取即将结算的牌，准备动画。
const CardPlayEntry* CardPlayQueue::peekFront() const {
    if (queue_.empty()) {
        return nullptr;
    }
    return &queue_.front();
}

// 从队首依次移出剩余记录，让引擎收回这些尚未结算的牌。
std::vector<CardPlayEntry> CardPlayQueue::clear() {
    std::vector<CardPlayEntry> removed;
    removed.reserve(queue_.size());
    while (!queue_.empty()) {
        removed.push_back(std::move(queue_.front()));
        queue_.pop_front();
    }
    return removed;
}

// 新战斗沿用队列对象，从空队列和编号 1 重新开始。
void CardPlayQueue::reset() {
    queue_.clear();
    nextSequenceId_ = 1;
}

}  // namespace sbire
