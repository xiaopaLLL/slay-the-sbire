#include "core/Card.h"

#include <utility>

#include "core/BattleState.h"
#include "core/Effect.h"

namespace ember {

Card::Card(CardDef def) : def_(std::move(def)) {}

bool Card::canPlay(const BattleState& state) const {
    return state.energy() >= def_.cost;
}

void Card::play(BattleState& state,
                const std::string& sourceId,
                const std::string& targetId) const {
    for (const auto& effect : def_.effects) {
        effect->apply(state, sourceId, targetId);
    }
}

std::string Card::description() const {
    std::string text;
    for (const auto& effect : def_.effects) {
        if (!text.empty()) {
            text += "，";
        }
        text += effect->describe();
    }
    return text;
}

}  // namespace ember
