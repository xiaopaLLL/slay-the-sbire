#pragma once

#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <string>
#include <vector>

namespace sbire {

class Card;

// 出牌通过校验后保存的一条待结算记录。持有卡牌对象，手牌位置变化后仍能取到原来的牌。
struct CardPlayEntry {
    std::uint64_t sequenceId = 0;  // 按入队先后分配的记录编号，0 表示尚未分配。
    std::shared_ptr<Card> card;    // 已从手牌移出的卡牌，队列暂时持有它。
    std::string sourceId;         // 出牌者的本场实例 ID，例如 player。
    std::string targetId;         // 提交出牌时指定的目标实例 ID，可以为空。
};

// 单线程待结算队列。常规出牌从队尾入队、从队首取出，卡牌效果由 BattleEngine 执行。
class CardPlayQueue {
public:
    // 把记录追加到队尾并返回编号。空卡牌返回 0。
    std::uint64_t enqueueBack(std::shared_ptr<Card> card, std::string sourceId,
                              std::string targetId);
    // 把记录插到队首并返回编号，供需要优先处理的记录使用。空卡牌返回 0。
    std::uint64_t enqueueFront(std::shared_ptr<Card> card, std::string sourceId,
                               std::string targetId);

    // 取出队首记录并写入 outEntry。空队列返回 false，保留 outEntry 原值。
    bool popFront(CardPlayEntry& outEntry);
    // 借用队首记录的只读指针，空队列返回 nullptr。记录移出后应停止使用该指针。
    const CardPlayEntry* peekFront() const;

    // 按队首到队尾的顺序交还剩余记录，保留下一个编号。上层可以回收未结算的牌。
    std::vector<CardPlayEntry> clear();
    // 开战时清空队列，把下一个编号设回 1。
    void reset();

    // 检查待结算队列是否为空。
    bool empty() const {
        return queue_.empty();
    }
    // 返回当前排队的记录数量。
    std::size_t size() const {
        return queue_.size();
    }
    // 界面通过只读引用按队列顺序展示待结算牌。
    const std::deque<CardPlayEntry>& entries() const {
        return queue_;
    }

private:
    std::deque<CardPlayEntry> queue_;    // 实际取牌顺序由记录在队列里的位置决定。
    std::uint64_t nextSequenceId_ = 1;  // 队首和队尾入队共用这个编号。
};

}  // namespace sbire
