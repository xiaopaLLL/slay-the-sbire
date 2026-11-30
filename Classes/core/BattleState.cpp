#include "core/BattleState.h"

#include <utility>

namespace ember {

BattleState::BattleState() = default;

Actor* BattleState::findActor(const std::string& id) {
    if (player_.id() == id) {
        return &player_;
    }
    if (enemy_.id() == id) {
        return &enemy_;
    }
    return nullptr;
}

const Actor* BattleState::findActor(const std::string& id) const {
    if (player_.id() == id) {
        return &player_;
    }
    if (enemy_.id() == id) {
        return &enemy_;
    }
    return nullptr;
}

bool BattleState::spendEnergy(int amount) {
    if (amount < 0 || energy_ < amount) {
        return false;
    }
    energy_ -= amount;
    return true;
}

void BattleState::addLog(std::string line) {
    log_.push_back(std::move(line));
}

}  // namespace ember
