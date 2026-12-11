#include "core/Actor.h"

#include <algorithm>
#include <utility>

namespace sbire {

Actor::Actor(std::string id, int maxHp, int currentHp)
    : id_(std::move(id)),
      hp_(currentHp < 0 ? maxHp : std::max(0, std::min(currentHp, maxHp))),
      maxHp_(maxHp) {}

int Actor::takeDamage(int amount, bool ignoreBlock) {
    if (amount <= 0 || hp_ <= 0) {
        return 0;
    }

    int remaining = amount;
    if (!ignoreBlock && block_ > 0) {
        const int absorbed = std::min(block_, remaining);
        block_ -= absorbed;
        remaining -= absorbed;
    }

    const int dealt = std::min(hp_, remaining);
    hp_ -= dealt;
    return dealt;
}

void Actor::gainBlock(int amount) {
    if (amount > 0) {
        block_ += amount;
    }
}

void Actor::setBlock(int block) {
    block_ = std::max(0, block);
}

void Actor::clearBlock() {
    block_ = 0;
}

int Actor::heal(int amount) {
    if (amount <= 0 || hp_ <= 0) {
        return 0;
    }
    const int before = hp_;
    hp_ = std::min(maxHp_, hp_ + amount);
    return hp_ - before;
}

void Actor::addStatus(StatusType type, int stacks) {
    if (stacks <= 0) {
        return;
    }
    statuses_[type] += stacks;
}

int Actor::status(StatusType type) const {
    const auto it = statuses_.find(type);
    return it == statuses_.end() ? 0 : it->second;
}

void Actor::setStatus(StatusType type, int stacks) {
    if (stacks <= 0) {
        statuses_.erase(type);
    } else {
        statuses_[type] = stacks;
    }
}

void Actor::tickPoison() {
    const int poison = status(StatusType::Poison);
    if (poison <= 0) {
        return;
    }
    takeDamage(poison, /*ignoreBlock=*/true);
    setStatus(StatusType::Poison, poison - 1);
}

void Actor::setHp(int hp) {
    hp_ = std::max(0, std::min(hp, maxHp_));
}

}  // namespace sbire
