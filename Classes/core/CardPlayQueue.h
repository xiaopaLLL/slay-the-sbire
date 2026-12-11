#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace sbire {

class Card;

// 待结算队列中的单条出牌记录。
// 直接持有 Card 实例而非手牌下标，避免队列结算过程中抽牌/出牌导致索引漂移。
struct CardPlayEntry {
    std::uint64_t sequenceId = 0;
    std::shared_ptr<Card> card;
    std::string sourceId;
    std::string targetId;
};

// 基于 std::deque 的单线程待结算队列。
// 常规玩家出牌从队尾入队（FIFO），并预留队首插队接口供后续遗物/连锁效果复用。
class CardPlayQueue {
public:
    std::uint64_t enqueueBack(std::shared_ptr<Card> card, std::string sourceId,
                              std::string targetId);
    std::uint64_t enqueueFront(std::shared_ptr<Card> card, std::string sourceId,
                               std::string targetId);

    bool popFront(CardPlayEntry& outEntry);
    const CardPlayEntry* peekFront() const;

    // 清空队列并返回所有被移除的条目，方便上层把未结算卡牌回收至弃牌堆。
    std::vector<CardPlayEntry> clear();
    void reset();

    bool empty() const {
        return queue_.empty();
    }
    std::size_t size() const {
        return queue_.size();
    }
    const std::deque<CardPlayEntry>& entries() const {
        return queue_;
    }

private:
    std::deque<CardPlayEntry> queue_;
    std::uint64_t nextSequenceId_ = 1;
};

}  // namespace sbire
