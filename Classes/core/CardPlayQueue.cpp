#include "core/CardPlayQueue.h"

#include <utility>

namespace sbire {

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

bool CardPlayQueue::popFront(CardPlayEntry& outEntry) {
    if (queue_.empty()) {
        return false;
    }

    outEntry = std::move(queue_.front());
    queue_.pop_front();
    return true;
}

const CardPlayEntry* CardPlayQueue::peekFront() const {
    if (queue_.empty()) {
        return nullptr;
    }
    return &queue_.front();
}

std::vector<CardPlayEntry> CardPlayQueue::clear() {
    std::vector<CardPlayEntry> removed;
    removed.reserve(queue_.size());
    while (!queue_.empty()) {
        removed.push_back(std::move(queue_.front()));
        queue_.pop_front();
    }
    return removed;
}

void CardPlayQueue::reset() {
    queue_.clear();
    nextSequenceId_ = 1;
}

}  // namespace sbire
