#include "run/RunState.h"

#include <algorithm>
#include <string>
#include <vector>

#include "data/CardLibrary.h"
#include "data/CharacterLibrary.h"
#include "data/RelicLibrary.h"

namespace sbire {

RunState::RunState() {
    startNewRun(CharacterId::LanternKeeper);
}

void RunState::startNewRun(CharacterId character) {
    const CharacterDef& def = characterDef(character);
    character_ = character;
    maxHp_ = def.maxHp;
    hp_ = maxHp_;
    deck_ = def.startingDeck;
    relics_.clear();
    cardsAdded_ = 0;
    battlesWon_ = 0;

    if (!def.startingRelic.empty()) {
        addRelic(def.startingRelic);
    }
}

void RunState::setHp(int hp) {
    hp_ = std::max(0, std::min(hp, maxHp_));
}

void RunState::heal(int amount) {
    if (amount > 0) {
        hp_ = std::min(maxHp_, hp_ + amount);
    }
}

bool RunState::addCard(const std::string& id) {
    if (!CardLibrary::create(id)) {
        return false;
    }
    deck_.push_back(id);
    ++cardsAdded_;
    return true;
}

bool RunState::addRelic(const std::string& id) {
    if (!isKnownRelic(id) || hasRelic(id)) {
        return false;
    }

    relics_.push_back(id);
    const int bonus = relicMaxHpBonus(id);
    if (bonus > 0) {
        maxHp_ += bonus;
        hp_ += bonus;
    }
    return true;
}

bool RunState::hasRelic(const std::string& id) const {
    return std::find(relics_.begin(), relics_.end(), id) != relics_.end();
}

}  // namespace sbire
